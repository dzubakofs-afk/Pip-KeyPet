/* The debug link over USB: a status line a second and the day's history out, text commands in.
   tools/pipdebug.py talks to it. Lines out start with '@' so they stand out of the log:
     @S {json}          now: mood, why, needs, valence, features, the worst frame of the last 5 s (fw)...
     @H t mood f e fu l w day v asleep why   one history row (a minute each, the last 24 h; kept in flash)
     @N a,b,c           mood names, in order
     @K name value min max   one knob of the mood tree (pet_knobs[]), a line each, then
     @T {json}          the urges [need, line, mood, other face]
   why = [kind, which, value]: the branch of the tree that picked the mood (ui/pet.h pet_mood_why).
   Commands in: mood <i> | auto | react <i> <s> | need <0-4> <v> | day <v> | annoy <v> | urge <i> <line>
                pool <great> <good> <meh> | set <knob> <v> | feat <f> <0|1> | eco <0|1> | os <0|iphone|1|android> | bat [clear] | demo <s> [i ...] | hist | names | tune
                open <app> | home | btn <0|1> | meet | feed | play | sleep | wake | rare [mood] | game <0 won|1 lost|2 record> */
#include "board.h"
#include "esp_pm.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "freertos/semphr.h"
#include <stdarg.h>
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_cache.h"
#include "esp_timer.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mic.h"
#include "pet.h"
#include "pip.h"
#include "profile.h"
#include "phone.h"
#include "study.h"
#include "study_rx.h"
#include "charge.h"
#include "crash.h"
#include "shell.h"
#include "theme.h"
#include "shell.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HIST_N (24 * 60)
typedef struct { int32_t t; uint8_t mood, need[5], why; int8_t day, v; uint8_t asleep, tag[2]; } hist_t; /* 16 bytes */
#define HIST_TAG(h) ((h).tag[0] == 'P' && (h).tag[1] == 'h') /* ours: the partition may hold another firmware's bytes */
_Static_assert(sizeof(hist_t) == 16, "a flash slot");
static hist_t *hist;
static int hist_n, hist_at;

/* In flash: a ring of 16-byte slots at the start of the "storage" partition, a 4 KB sector erased as the ring
   enters it (once every ~4 h: no wear to speak of). After a restart the newest 24 h come back in order. */
#define RING_SECTORS 6
#define RING_SLOTS (RING_SECTORS * 4096 / 16)
static const esp_partition_t *ring;
static int ring_next;

static void hist_load(void)
{
    if (!(ring = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage"))) return;
    hist_t *all = heap_caps_malloc(RING_SLOTS * sizeof *all, MALLOC_CAP_SPIRAM);
    if (!all || esp_partition_read(ring, 0, all, RING_SLOTS * sizeof *all) != ESP_OK) { free(all); return; }
    int newest = -1;
    for (int i = 0; i < RING_SLOTS; i++)
        if (HIST_TAG(all[i]) && all[i].t > 1735689600 && (newest < 0 || all[i].t > all[newest].t)) newest = i;
    ring_next = newest < 0 ? 0 : (newest + 1) % RING_SLOTS;
    /* the slots before the newest, oldest first, as long as time runs forward */
    int n = 0, start = newest;
    while (newest >= 0 && n + 1 < HIST_N) {
        int prev = (start - 1 + RING_SLOTS) % RING_SLOTS;
        if (n + 1 >= RING_SLOTS || !HIST_TAG(all[prev]) || all[prev].t <= 1735689600 || all[prev].t >= all[start].t) break;
        start = prev, n++;
    }
    if (newest >= 0 && (hist = heap_caps_calloc(HIST_N, sizeof *hist, MALLOC_CAP_SPIRAM)))
        for (int k = 0; k <= n; k++) hist[hist_n++] = all[(start + k) % RING_SLOTS], hist_at = hist_n % HIST_N;
    free(all);
}

static void ring_put(const hist_t *h)
{
    if (!ring || h->t <= 1735689600) return; /* no real time yet: nothing worth keeping */
    if (ring_next % 256 == 0) esp_partition_erase_range(ring, (size_t)ring_next * 16, 4096);
    esp_partition_write(ring, (size_t)ring_next * 16, h, sizeof *h);
    ring_next = (ring_next + 1) % RING_SLOTS;
}
static int demo_s, demo_list[PIP_MOOD_COUNT], demo_n, demo_k;
static int64_t demo_next;

static QueueHandle_t ble_lines; /* commands from the BLE link, run here rather than in the BLE host task */
static TaskHandle_t debug_th;
void debug_nudge(void) { if (debug_th) xTaskNotifyGive(debug_th); }

static SemaphoreHandle_t io_mu;

static int locked_vprintf(const char *fmt, va_list ap) /* a log line must not land inside @S */
{
    if (io_mu) xSemaphoreTake(io_mu, portMAX_DELAY);
    int n = vprintf(fmt, ap);
    if (io_mu) xSemaphoreGive(io_mu);
    return n;
}

static void put(const char *s) /* to USB, and to the page over Bluetooth when it is there */
{
    if (io_mu) xSemaphoreTake(io_mu, portMAX_DELAY);
    fputs(s, stdout), fflush(stdout);
    if (io_mu) xSemaphoreGive(io_mu);
    if (ble_debug_on()) ble_debug_send(s, (int)strlen(s));
}

void debug_line(char *line)
{
    char l[160];
    snprintf(l, sizeof l, "%s", line);
    if (ble_lines) xQueueSend(ble_lines, l, 0);
    board_nudge(); /* a BLE command must not wait out the dark 1.5 s poll */
}

/* ---------- «Учёба» ----------
   Text stays in NVS (a few KB). A photo never does: the 24 KB NVS is for bonds and settings.
   The photo sits in the last 128 KB of storage, past the mood ring and the battery log (they end near 80 KB). */
typedef struct { char magic[4]; uint8_t kind; uint8_t pad; uint16_t w, h; uint32_t len; } study_hdr_t;
_Static_assert(sizeof(study_hdr_t) == 16, "study header");
#define STUDY_PHOTO_MAX (128 * 1024)
#define STUDY_NVS_MAX (sizeof(study_hdr_t) + 96u * 96u * 2u) /* text, or a 96² photo an older build left here */

static int study_nvs_text(char *dst, int cap);

/* study.c fills the photo on whichever task called it. LVGL draws on core 0. Write the
   PSRAM lines back before that, or the glass keeps the previous photo at the same address. */
void study_cache_flush(const void *p, size_t n)
{
    if (p && n) esp_cache_msync((void *)p, n, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_INVALIDATE | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}
static struct { uint8_t *buf; int expect, got, kind, w, h, slot, which, total, pct; } rx;
static int view_slot = -1, view_text;

static bool study_blob_ok(const study_hdr_t *hdr)
{
    if (memcmp(hdr->magic, "Stu1", 4)) return false;
    if (hdr->kind == 1) return hdr->len <= STUDY_TEXT_MAX;
    if (hdr->kind == 2) return hdr->w >= 1 && hdr->w <= STUDY_IMG && hdr->h >= 1 && hdr->h <= STUDY_IMG && hdr->len == (uint32_t)hdr->w * hdr->h * 2;
    return false;
}

static void study_show(const uint8_t *b, const study_hdr_t *hdr)
{
    ui_lock();
    if (hdr->kind == 1) study_text((char *)b, hdr->len);
    else study_image((uint16_t *)b, hdr->w, hdr->h);
    ui_unlock();
}

static const esp_partition_t *study_part(void)
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
}

static size_t study_photo_at(const esp_partition_t *p)
{
    return p ? study_slot_off(p->size, 0) : 0; /* slot 0: where 1.2.0 kept its one photo */
}

static void study_nvs_drop(void)
{
    nvs_handle_t h;
    if (nvs_open("keypet", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_key(h, "study");
    nvs_commit(h);
    nvs_close(h);
}

static void study_slot_drop(int slot)
{
    const esp_partition_t *p = study_part();
    size_t off = p ? study_slot_off(p->size, slot) : 0;
    if (off) esp_partition_erase_range(p, off, 4096); /* header only; the logs stay at the front */
}

static void study_photos_drop(void)
{
    for (int i = 0; i < STUDY_SLOTS; i++) study_slot_drop(i);
}

static void study_erase(void)
{
    study_nvs_drop();
    study_photos_drop();
}

static bool study_save(int kind, const uint8_t *data, int len, int w, int h)
{
    size_t n = sizeof(study_hdr_t) + (size_t)len, wr = (n + 15) & ~15u;
    uint8_t *blob = calloc(1, wr);
    study_hdr_t *hdr;
    if (!blob) return false;
    hdr = (study_hdr_t *)blob;
    *hdr = (study_hdr_t){.kind = (uint8_t)kind, .w = (uint16_t)w, .h = (uint16_t)h, .len = (uint32_t)len};
    memcpy(hdr->magic, "Stu1", 4);
    if (len) memcpy(blob + sizeof *hdr, data, (size_t)len);
    if (kind == 2) {
        const esp_partition_t *p = study_part();
        size_t off = p ? study_slot_off(p->size, rx.slot) : 0, erase = (wr + 4095) & ~(size_t)4095;
        bool ok = false;
        /* text in NVS stays: a note and the album live together */
        if (p && off && erase <= STUDY_PHOTO_MAX &&
            esp_partition_erase_range(p, off, erase) == ESP_OK &&
            esp_partition_write(p, off, blob, wr) == ESP_OK)
            ok = true;
        free(blob);
        return ok;
    }
    {
        nvs_handle_t nv;
        esp_err_t e = nvs_open("keypet", NVS_READWRITE, &nv);
        if (e == ESP_OK) {
            e = nvs_set_blob(nv, "study", blob, n);
            if (e == ESP_OK) e = nvs_commit(nv);
            nvs_close(nv);
        }
        free(blob);
        return e == ESP_OK;
    }
}

static void study_load_tail(void)
{
    const esp_partition_t *p = study_part();
    study_hdr_t hdr;
    size_t off = study_photo_at(p);
    uint8_t *blob;
    if (!off || esp_partition_read(p, off, &hdr, sizeof hdr) != ESP_OK || !study_blob_ok(&hdr)) return;
    blob = malloc(hdr.len + 1);
    if (!blob || esp_partition_read(p, off + sizeof hdr, blob, hdr.len) != ESP_OK) { free(blob); return; }
    blob[hdr.len] = 0;
    study_show(blob, &hdr);
    free(blob);
}

static int slot_ok(int slot, study_hdr_t *hdr)
{
    const esp_partition_t *p = study_part();
    size_t off = p ? study_slot_off(p->size, slot) : 0;
    if (!off || esp_partition_read(p, off, hdr, sizeof *hdr) != ESP_OK) return 0;
    return study_blob_ok(hdr) && hdr->kind == 2;
}

static int has_text(void)
{
    char b[4];
    return study_nvs_text(b, sizeof b) > 0 || b[0];
}

static void show_slot(int slot)
{
    const esp_partition_t *p = study_part();
    study_hdr_t hdr;
    size_t off;
    uint8_t *blob;
    int nphotos = 0, which = 0;
    if (!slot_ok(slot, &hdr) || !p) return;
    off = study_slot_off(p->size, slot);
    blob = malloc(hdr.len);
    if (!blob || esp_partition_read(p, off + sizeof hdr, blob, hdr.len) != ESP_OK) { free(blob); return; }
    for (int i = 0; i < STUDY_SLOTS; i++) {
        study_hdr_t h;
        if (!slot_ok(i, &h)) continue;
        nphotos++;
        if (i == slot) which = nphotos;
    }
    ui_lock();
    study_image((uint16_t *)blob, hdr.w, hdr.h);
    {
        char c[32];
        snprintf(c, sizeof c, "%d/%d", which, nphotos);
        study_caption(c);
    }
    ui_unlock();
    free(blob);
    view_slot = slot;
    view_text = 0;
}

static void show_text_page(void)
{
    char *buf = malloc(STUDY_TEXT_MAX + 1);
    int n, photos = 0;
    if (!buf) return;
    n = study_nvs_text(buf, STUDY_TEXT_MAX + 1);
    for (int i = 0; i < STUDY_SLOTS; i++) {
        study_hdr_t h;
        photos += slot_ok(i, &h);
    }
    ui_lock();
    study_text(buf, (size_t)n);
    study_caption(photos ? "текст" : "");
    ui_unlock();
    free(buf);
    view_text = 1;
}

static void study_turn(int dir)
{
    int list[STUDY_SLOTS + 1], n = 0, cur = 0;
    if (has_text()) list[n++] = -1;
    for (int i = 0; i < STUDY_SLOTS; i++) {
        study_hdr_t h;
        if (slot_ok(i, &h)) list[n++] = i;
    }
    if (n < 2) return;
    for (int i = 0; i < n; i++)
        if ((view_text && list[i] < 0) || (!view_text && list[i] == view_slot)) cur = i;
    cur = (cur + (dir >= 0 ? 1 : -1) + n) % n;
    if (list[cur] < 0) show_text_page();
    else show_slot(list[cur]);
}

static void study_load(void)
{
    nvs_handle_t h;
    study_hdr_t hdr;
    size_t n = 0;
    uint8_t *blob;
    int showed = 0;
    blob = NULL;
    if (nvs_open("keypet", NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_blob(h, "study", NULL, &n) == ESP_OK && n >= sizeof hdr && n <= STUDY_NVS_MAX &&
            (blob = malloc(n + 1)) && nvs_get_blob(h, "study", blob, &n) == ESP_OK) {
            memcpy(&hdr, blob, sizeof hdr);
            if (study_blob_ok(&hdr) && hdr.kind == 1 && sizeof hdr + hdr.len <= n) {
                blob[sizeof hdr + hdr.len] = 0;
                study_show(blob + sizeof hdr, &hdr);
                view_text = 1;
                showed = 1;
            }
            free(blob);
        } else free(blob);
        nvs_close(h);
    }
    if (showed) return;
    for (int i = 0; i < STUDY_SLOTS; i++)
        if (slot_ok(i, &hdr)) { show_slot(i); return; }
}

static int study_nvs_text(char *dst, int cap)
{
    nvs_handle_t h;
    size_t n = 0;
    uint8_t *blob;
    study_hdr_t hdr;
    int len = 0;
    dst[0] = 0;
    if (cap < 2 || nvs_open("keypet", NVS_READONLY, &h) != ESP_OK) return 0;
    if (nvs_get_blob(h, "study", NULL, &n) != ESP_OK || n < sizeof hdr || n > STUDY_NVS_MAX) {
        nvs_close(h);
        return 0;
    }
    blob = malloc(n);
    if (!blob || nvs_get_blob(h, "study", blob, &n) != ESP_OK) { free(blob); nvs_close(h); return 0; }
    nvs_close(h);
    memcpy(&hdr, blob, sizeof hdr);
    if (study_blob_ok(&hdr) && hdr.kind == 1 && sizeof hdr + hdr.len <= n) {
        len = (int)hdr.len < cap - 1 ? (int)hdr.len : cap - 1;
        memcpy(dst, blob + sizeof hdr, (size_t)len);
        dst[len] = 0;
    }
    free(blob);
    return len;
}

typedef struct { char *text; int append; uint32_t id; } study_job_t;
static QueueHandle_t study_q;

/* Called from the NimBLE host. The buffer is adopted; NVS and LVGL happen on the debug task. */
void study_note_post(char *text, int append, uint32_t id)
{
    study_job_t job = {.text = text, .append = append, .id = id};
    if (!study_q) study_q = xQueueCreate(2, sizeof job);
    if (!study_q || xQueueSend(study_q, &job, 0) != pdTRUE) free(text);
}

static void study_job_run(study_job_t *job)
{
    char *buf = malloc(STUDY_TEXT_MAX + 1);
    int n = job->text ? (int)strlen(job->text) : 0;
    int len, old = 0;
    time_t now;
    struct tm tm;
    if (!buf) { free(job->text); return; }
    if (n > STUDY_TEXT_MAX) n = STUDY_TEXT_MAX;
    if (job->append) {
        old = study_nvs_text(buf, STUDY_TEXT_MAX + 1);
        if (old && n && old < STUDY_TEXT_MAX - 1) buf[old++] = '\n';
        if (old > STUDY_TEXT_MAX) old = STUDY_TEXT_MAX;
        if (n > STUDY_TEXT_MAX - old) n = STUDY_TEXT_MAX - old;
        if (n > 0) memcpy(buf + old, job->text, (size_t)n);
        len = old + n;
    } else {
        if (n) memcpy(buf, job->text, (size_t)n);
        len = n;
    }
    buf[len] = 0;
    free(job->text);
    study_save(1, (const uint8_t *)buf, len, 0, 0);
    now = time(NULL);
    localtime_r(&now, &tm);
    ui_lock();
    study_text(buf, (size_t)len);
    phone_note(job->id, "Учёба", "Учёба обновлена", "", tm.tm_hour, tm.tm_min, false);
    ui_unlock();
    free(buf);
}

static void rx_drop(void) { free(rx.buf); rx = (typeof(rx)){0}; }

static void study_progress_set(int pct)
{
    char c[48];
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    snprintf(c, sizeof c, "%d/%d · %d%%", rx.which, rx.total, pct);
    ui_lock();
    study_caption(c);
    ui_unlock();
}

static void study_rx(char *s) /* "study ..." already stripped to the rest; answers @U */
{
    while (*s == ' ') s++;
    if (!strcmp(s, "?")) {
        char a[24];
        snprintf(a, sizeof a, "@U slots %d\n", STUDY_SLOTS);
        put(a);
        return;
    }
    if (!strcmp(s, "clear") || !strncmp(s, "clear ", 6)) {
        int photos = !strcmp(s, "clear") || !strcmp(s, "clear photos");
        int text = !strcmp(s, "clear") || !strcmp(s, "clear text");
        if (strcmp(s, "clear") && strcmp(s, "clear photos") && strcmp(s, "clear text")) { put("@U bad\n"); return; }
        rx_drop();
        if (text) study_nvs_drop();
        if (photos) study_photos_drop();
        if (!strcmp(s, "clear photos") && has_text()) show_text_page();
        else if (!strcmp(s, "clear text")) {
            int slot = -1;
            for (int i = 0; i < STUDY_SLOTS; i++) {
                study_hdr_t h;
                if (slot_ok(i, &h)) { slot = i; break; }
            }
            if (slot >= 0) show_slot(slot);
            else { ui_lock(); study_clear(); view_text = 0; view_slot = -1; ui_unlock(); }
        } else { ui_lock(); study_clear(); view_text = 0; view_slot = -1; ui_unlock(); }
        put("@U ok\n");
        return;
    }
    if (*s == 'T' || *s == 'I') {
        rx_drop();
        int len = 0, w = 0, h = 0, slot = 0, which = 1, total = 1;
        if (*s == 'T') {
            len = atoi(s + 1);
            if (len < 0 || len > STUDY_TEXT_MAX) { put("@U bad\n"); return; }
            rx.kind = 1, rx.expect = len;
        } else if (study_parse_image(s, STUDY_IMG, &w, &h, &slot, &which, &total)) {
            put("@U bad\n");
            return;
        } else {
            rx.kind = 2, rx.w = w, rx.h = h, rx.expect = w * h * 2;
            rx.slot = slot, rx.which = which, rx.total = total, rx.pct = -1;
        }
        if (rx.expect && !(rx.buf = calloc(1, (size_t)rx.expect + 16))) { rx_drop(); put("@U nomem\n"); return; }
        if (rx.kind == 2) {
            ui_lock();
            if (!shell_where() || strcmp(shell_where(), "study")) shell_open("study");
            ui_unlock();
            study_progress_set(0);
        }
        put("@U +\n");
        return;
    }
    if (*s == '+') {
        unsigned off = 0;
        int n;
        /* "+<hex> <b64>" and the older "+ <hex> <b64>": the space after '+' is not the end of the offset.
           Hex digits are themselves base64, so decoding from that space shifts the bytes and a short
           chunk comes back -1 (@U bad). */
        if (!rx.buf) { put("@U bad\n"); return; }
        n = study_take_chunk(s, rx.buf, rx.expect, &off);
        if (n < 0) { put("@U bad\n"); return; }
        if ((int)off + n > rx.got) rx.got = (int)off + n;
        if (rx.kind == 2 && rx.expect > 0) {
            int pct = rx.got * 100 / rx.expect;
            if (pct != rx.pct) { rx.pct = pct; study_progress_set(pct); }
        }
        char a[24];
        snprintf(a, sizeof a, "@U + %x\n", rx.got);
        put(a);
        return;
    }
    if (*s == '.') {
        study_hdr_t hdr;
        bool ok;
        if (!rx.buf || rx.got != rx.expect) { put("@U short\n"); return; }
        /* answer first: this task is also the one that prints @S, and painting waits for LVGL */
        ok = study_save(rx.kind, rx.buf, rx.expect, rx.w, rx.h);
        put(ok ? "@U ok\n" : "@U flash\n");
        if (!ok) { rx_drop(); return; }
        if (rx.kind == 2) show_slot(rx.slot);
        else {
            hdr = (study_hdr_t){.kind = (uint8_t)rx.kind, .w = (uint16_t)rx.w, .h = (uint16_t)rx.h, .len = (uint32_t)rx.expect};
            study_show(rx.buf, &hdr);
            view_text = 1;
        }
        rx_drop();
        return;
    }
    put("@U bad\n");
}

static void status(void)
{
    pip_info_t in;
    pip_get_info(&in);
    pet_t *p = pip_pet();
    pet_why_t w;
    pet_mood_why(p, tz_min, &w);
    bool ch;
    int bat = shell_battery_level(&ch);
    unsigned feat = 0;
    for (int f = 0; f < PIP_F_COUNT; f++) feat |= pip_feature_on(f) << f;
    const char *fw_mood, *fw_react;
    float fw = pip_frame_worst(5, &fw_mood, &fw_react); /* the slowest of Pip's frames lately */
    static char b[1280]; /* static: the task's stack had ~0.5 KB to spare with it there */
    char ble_addr[18] = "";
    extern void ble_addr_text(char *out, int n);
    ble_addr_text(ble_addr, sizeof ble_addr);
    int n = snprintf(b, sizeof b,
             "@S {\"m\":\"%s\",\"mi\":%d,\"r\":\"%s\",\"auto\":%d,\"sl\":%d,\"n\":[%.3f,%.3f,%.3f,%.3f,%.3f],\"day\":%.3f,"
             "\"an\":%.2f,\"v\":%.3f,\"h\":%d,\"why\":[%d,%d,%.3f],\"st\":%d,\"bat\":%d,\"ch\":%d,\"db\":%.0f,\"fms\":%.1f,"
             "\"feat\":%u,\"scr\":\"%s\",\"t\":%lld,\"demo\":%d,\"af\":[%d,%d,%lld],\"rare\":[%d,%lld],\"un\":%.2f,\"wk\":%.1f,"
             "\"wake\":%lld,\"pool\":%d,\"hold\":[%d,%lld],\"fw\":[%.0f,\"%s\",\"%s\"],\"ble\":\"%s\"}\n",
             in.mood, pip_find_mood(in.mood), in.reaction, in.auto_mood, in.asleep, p->food, p->energy, p->fun, p->love, p->walk,
             p->day_mood, p->annoy, pet_valence(p), in.hour, w.kind, w.which, w.value, in.steps, bat, ch, mic_on() ? mic_db() : -1,
             in.frame_ms, feat, shell_where(), (long long)time(NULL), demo_s,
             p->after_mood, p->after_why, (long long)(p->after_until - p->last), p->rare_mood, (long long)(p->rare_at - p->last),
             p->unseen, p->stride, (long long)(p->woke_at ? p->last - p->woke_at : -1), p->pool, p->hold,
             (long long)(p->hold >= 0 ? p->last - p->hold_since : 0), fw, fw_mood, fw_react, ble_addr);
    if (n < 0 || n >= (int)sizeof b) return; /* a cut JSON line is what leaves the panel on dashes */
    put(b);
}

static void hist_add(void)
{
    if (!hist && !(hist = heap_caps_calloc(HIST_N, sizeof *hist, MALLOC_CAP_SPIRAM))) return;
    pip_info_t in;
    pip_get_info(&in);
    pet_t *p = pip_pet();
    pet_why_t w;
    pet_mood_why(p, tz_min, &w);
    hist_t *h = &hist[hist_at];
    *h = (hist_t){(int32_t)time(NULL), (uint8_t)pip_find_mood(in.mood), {0}, (uint8_t)(w.kind * 16 + w.which),
                  (int8_t)(p->day_mood * 100), (int8_t)(pet_valence(p) * 100), p->asleep, {'P', 'h'}};
    const float n[5] = {p->food, p->energy, p->fun, p->love, p->walk};
    for (int i = 0; i < 5; i++) h->need[i] = (uint8_t)(n[i] * 255);
    ring_put(h);
    hist_at = (hist_at + 1) % HIST_N;
    if (hist_n < HIST_N) hist_n++;
}

static void hist_dump(void)
{
    char b[96];
    for (int k = 0; k < hist_n; k++) {
        hist_t *h = &hist[(hist_at - hist_n + k + HIST_N) % HIST_N];
        snprintf(b, sizeof b, "@H %ld %d %d %d %d %d %d %d %d %d %d\n", (long)h->t, h->mood, h->need[0], h->need[1], h->need[2],
                 h->need[3], h->need[4], h->day, h->v, h->asleep, h->why);
        put(b);
        if (k % 32 == 31) vTaskDelay(1); /* let the USB drain */
    }
    put("@H end\n");
}

static void names(void)
{
    static char b[1200];
    int n = snprintf(b, sizeof b, "@N ");
    for (int i = 0; i < PIP_MOOD_COUNT && n < (int)sizeof b - 32; i++) n += snprintf(b + n, sizeof b - n, "%s%s", i ? "," : "", pip_mood_name(i));
    snprintf(b + n, sizeof b - n, "\n");
    put(b);
}

static void tune(void)
{
    char b[400];
    for (int i = 0; i < pet_knob_count; i++) {
        const pet_knob_t *k = &pet_knobs[i];
        snprintf(b, sizeof b, "@K %s %.4g %.4g %.4g\n", k->name, *k->v, k->min, k->max);
        put(b);
    }
    int n = snprintf(b, sizeof b, "@T {\"urges\":[");
    for (int i = 0; i < PET_URGES; i++) {
        const pet_urge_t *u = &pet_tune.urges[i];
        n += snprintf(b + n, sizeof b - n, "%s[%d,%.3f,%d,%d]", i ? "," : "", u->need, u->line, u->mood, u->alt);
    }
    snprintf(b + n, sizeof b - n, "]}\n");
    put(b);
}

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void json_str(char *b, size_t n, const char *s) /* a JSON string, quoted, with " and \\ escaped */
{
    size_t k = 0;
    if (k + 1 < n) b[k++] = '"';
    for (; *s && k + 3 < n; s++) {
        if (*s == '"' || *s == '\\') b[k++] = '\\';
        b[k++] = *s;
    }
    if (k + 1 < n) b[k++] = '"';
    b[k] = 0;
}

static void config(void) /* @C: everything the settings page shows */
{
    static char b[2400], t[600];
    int n = snprintf(b, sizeof b, "@C {\"ver\":\"%s\",\"power\":%d,\"bright\":%d,\"eco\":%d,\"chime\":%d,\"theme\":%d,\"menu\":%d,\"privacy\":%d,\"os\":%d,\"feat\":[",
                     esp_app_get_description()->version, pip_power_after(), settings_brightness(), pip_eco_on(), charge_enabled(), theme_index(),
                     shell_menu_pick(), phone_privacy(), phone_os());
    for (int f = 0; f < PIP_F_COUNT; f++) n += snprintf(b + n, sizeof b - n, "%s%d", f ? "," : "", pip_feature_on(f));
    const char *names[3] = {profile.first, profile.last, profile.org}, *keys[3] = {"first", "last", "org"};
    n += snprintf(b + n, sizeof b - n, "]");
    for (int i = 0; i < 3; i++) json_str(t, sizeof t, names[i]), n += snprintf(b + n, sizeof b - n, ",\"%s\":%s", keys[i], t);
    n += snprintf(b + n, sizeof b - n, ",\"links\":[");
    for (int i = 0; i < PROFILE_LINKS; i++) {
        const profile_link_t *l = &profile.link[i];
        n += snprintf(b + n, sizeof b - n, "%s[", i ? "," : "");
        json_str(t, sizeof t, l->service), n += snprintf(b + n, sizeof b - n, "%s,", t);
        json_str(t, sizeof t, l->handle), n += snprintf(b + n, sizeof b - n, "%s,", t);
        json_str(t, sizeof t, l->url), n += snprintf(b + n, sizeof b - n, "%s]", t);
    }
    json_str(t, sizeof t, pip_crash_text());
    snprintf(b + n, sizeof b - n, "],\"crash\":%s,\"stk\":%d}\n", t, pip_lvgl_stack_free());
    put(b);
}

static void field(char *dst, size_t n, char **s) /* the next "|"-separated field of *s */
{
    char *e = strchr(*s, '|');
    if (e) *e = 0;
    snprintf(dst, n, "%s", *s);
    *s = e ? e + 1 : *s + strlen(*s);
}

static void command(char *line)
{
    if (!strncmp(line, "study", 5) && (line[5] == 0 || line[5] == ' ')) { study_rx(line + 5); return; }
    /* the profile, with spaces in it: name first|last|org, link i service|handle|url (an empty url clears it) */
    if (!strncmp(line, "name ", 5) || !strncmp(line, "link ", 5)) {
        char *s = line + 5;
        ui_lock();
        if (line[0] == 'n') {
            field(profile.first, sizeof profile.first, &s), field(profile.last, sizeof profile.last, &s), field(profile.org, sizeof profile.org, &s);
        } else {
            int i = atoi(s);
            char *sp = strchr(s, ' ');
            if (i >= 0 && i < PROFILE_LINKS) {
                profile_link_t *l = &profile.link[i];
                s = sp ? sp + 1 : s + strlen(s);
                field(l->service, sizeof l->service, &s), field(l->handle, sizeof l->handle, &s), field(l->url, sizeof l->url, &s);
            }
        }
        profile_changed();
        ui_unlock();
        config();
        return;
    }
    char *arg[20];
    int n = 0;
    for (char *t = strtok(line, " \t\r"); t && n < 20; t = strtok(NULL, " \t\r")) arg[n++] = t;
    if (!n) return;
    const char *c = arg[0];
    float a1 = n > 1 ? strtof(arg[1], NULL) : 0, a2 = n > 2 ? strtof(arg[2], NULL) : 0;
    pet_t *p = pip_pet();
    if (!strcmp(c, "hist")) { hist_dump(); return; }
    if (!strcmp(c, "names")) { names(); return; }
    if (!strcmp(c, "tune")) { tune(); return; }
    if (!strcmp(c, "config")) { config(); return; }
    if (!strcmp(c, "forget")) { extern void ble_forget_all(void); ble_forget_all(); put("@F forgotten\n"); return; }
    if (!strcmp(c, "pm")) { esp_pm_dump_locks(stdout); return; } /* who keeps the chip awake */
    if (!strcmp(c, "bat")) { if (n > 1 && !strcmp(arg[1], "clear")) batlog_clear(); batlog_dump(put); return; }
    ui_lock();
    if (!strcmp(c, "mood") && n > 1) pip_set_mood((int)a1);
    else if (!strcmp(c, "auto")) pip_auto(true), demo_s = 0;
    else if (!strcmp(c, "react") && n > 1) pip_react((int)a1, n > 2 ? a2 : 3, pip_mood_name((int)a1));
    else if (!strcmp(c, "need") && n > 2) {
        float *v[5] = {&p->food, &p->energy, &p->fun, &p->love, &p->walk};
        if (a1 >= 0 && a1 < 5) *v[(int)a1] = clamp01(a2);
    } else if (!strcmp(c, "day") && n > 1) p->day_mood = a1 < -1 ? -1 : a1 > 1 ? 1 : a1;
    else if (!strcmp(c, "annoy") && n > 1) p->annoy = a1 < 0 ? 0 : a1;
    else if (!strcmp(c, "urge") && n > 2 && a1 >= 0 && a1 < PET_URGES) pet_tune.urges[(int)a1].line = a2 < 0.01f ? 0.01f : a2;
    else if (!strcmp(c, "pool") && n > 3) pet_tune.great = a1, pet_tune.good = a2, pet_tune.meh = strtof(arg[3], NULL);
    else if (!strcmp(c, "set") && n > 2 && pet_knob(arg[1])) *pet_knob(arg[1]) = a2;
    else if (!strcmp(c, "rare")) pet_rare_now(p, n > 1 ? pip_find_mood(arg[1]) : -1);
    else if (!strcmp(c, "game") && n > 1 && a1 >= 0 && a1 <= 2) pip_game((int)a1);
    else if (!strcmp(c, "feat") && n > 2) pip_feature((int)a1, a2 != 0), settings_save();
    else if (!strcmp(c, "power") && n > 1) pip_power((int)a1), settings_save();      /* seconds to sleep, 0 never */
    else if (!strcmp(c, "eco") && n > 1) pip_eco(a1 != 0), settings_save();              /* energy saving */
    else if (!strcmp(c, "chime") && n > 1) charge_set_enabled(a1 != 0);                 /* charge_set_enabled saves */
    else if (!strcmp(c, "bright") && n > 1) settings_bright((int)a1), settings_save(); /* % */
    else if (!strcmp(c, "privacy") && n > 1) phone_set_privacy((int)a1), settings_save();
    else if (!strcmp(c, "os") && n > 1) /* 0 / iphone, or 1 / android. The link drops so the peer pairs again on the new map */
        phone_set_os(!strcmp(arg[1], "android") || (strcmp(arg[1], "iphone") && a1 == 1.0f) ? PHONE_OS_ANDROID : PHONE_OS_IPHONE), settings_save();
    else if (!strcmp(c, "theme") && n > 1) shell_set_theme((int)a1);                   /* kept by main.c theme_keep */
    else if (!strcmp(c, "menu") && n > 1) shell_choose_menu((int)a1);                  /* 0 соты, 1 карусель, 2 список, 3 кольцо; -1 becomes the theme's menu */
    else if (!strcmp(c, "demo")) {
        demo_s = (int)a1, demo_n = 0, demo_k = 0, demo_next = 0;
        for (int i = 2; i < n && demo_n < PIP_MOOD_COUNT; i++) demo_list[demo_n++] = atoi(arg[i]);
        if (!demo_n) for (int i = 0; i < PIP_MOOD_COUNT; i++) demo_list[demo_n++] = i;
        if (!demo_s) pip_auto(true);
        else shell_home();
    } else if (!strcmp(c, "open") && n > 1) shell_open(arg[1]);
    else if (!strcmp(c, "home")) shell_home();
    else if (!strcmp(c, "btn") && n > 1) shell_button((int)a1), shell_button_up((int)a1); /* a press, let go at once */
    else if (!strcmp(c, "meet")) pip_meet();
    else if (!strcmp(c, "update")) shell_updating(); /* the panel flashes next */
    else if (!strcmp(c, "dev")) pip_dev(n > 1 ? a1 != 0 : !pip_dev_on()); /* the developer overlay */
    else if (!strcmp(c, "feed")) pip_action(PIP_ACT_FEED);
    else if (!strcmp(c, "play")) pip_action(PIP_ACT_PLAY);
    else if (!strcmp(c, "sleep")) pet_event(p, PET_SLEEP);
    else if (!strcmp(c, "wake")) pet_event(p, PET_WAKE);
    ui_unlock();
    if (!strcmp(c, "urge") || !strcmp(c, "pool") || !strcmp(c, "set")) tune();
}

static void debug_task(void *arg)
{
    (void)arg;
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    cfg.rx_buffer_size = 512;
    ble_lines = xQueueCreateWithCaps(8, 160, MALLOC_CAP_SPIRAM); /* internal RAM is the scarce one */
    hist_load();
    study_on_swipe(study_turn);
    study_load();
    io_mu = xSemaphoreCreateMutex();
    esp_log_set_vprintf(locked_vprintf);
    esp_err_t installed = usb_serial_jtag_driver_install(&cfg);
    if (installed != ESP_OK && !usb_serial_jtag_is_driver_installed()) vTaskDelete(NULL);
    usb_serial_jtag_vfs_use_driver(); /* commands arrive even if the console already owns the port */
    static char line[320]; /* a study chunk is ~80 bytes; longer than this is dropped, not parsed in half */
    int len = 0;
    int64_t next_status = 0, next_hist = 0;
    debug_th = xTaskGetCurrentTaskHandle();
    for (;;) {
        uint8_t buf[64];
        /* VBUS or a USB Serial/JTAG host: keep the 50 ms command poll and the 1 s @S dump, even with the glass off.
           Dark and no USB: 1.5 s, no @S, so this task is not a 20 Hz wakeup. BLE commands call board_nudge. */
        bool usb = usb_serial_jtag_is_connected() || board_usb();
        bool quiet = board_dark() && !usb;
        /* sleep until a command, a screen wake, or the poll interval: 50 ms on USB, 1.5 s when dark and alone */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(quiet ? 1500 : 50));
        int r = usb_serial_jtag_read_bytes(buf, sizeof buf, 0);
        for (int i = 0; i < r; i++) {
            if (buf[i] == '\n') {
                if (len < (int)sizeof line) line[len] = 0, command(line);
                len = 0;
            } else if (len < (int)sizeof line - 1) line[len++] = (char)buf[i];
            else len = (int)sizeof line; /* overflow: skip the rest of the line */
        }
        char bl[160];
        study_job_t job;
        while (xQueueReceive(ble_lines, bl, 0)) command(bl);
        while (study_q && xQueueReceive(study_q, &job, 0) == pdTRUE) study_job_run(&job);
        int64_t now = esp_timer_get_time();
        if (!quiet && now >= next_status) next_status = now + 1000000, status();
        if (now >= next_hist && time(NULL) > 1735689600) { next_hist = now + 60000000; ui_lock(), hist_add(), ui_unlock(); }
        if (demo_s && now >= demo_next) { /* the show: one mood after another */
            demo_next = now + (int64_t)demo_s * 1000000;
            ui_lock(), pip_set_mood(demo_list[demo_k++ % demo_n]), ui_unlock();
        }
    }
}

void debug_start(void)
{
    if (xTaskCreate(debug_task, "debug", 8192, NULL, 3, &debug_th) != pdPASS) ESP_LOGE("debug", "task FAILED: debug");
} /* was 4096: painting «Учёба» from here overflowed it and @S stopped */
