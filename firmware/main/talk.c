/* Push-to-talk: the mic goes to the phone as IMA ADPCM, the reply comes back the same way.
   Every audio buffer lives in PSRAM. Internal RAM only holds the small state. */
#include "talk.h"
#include "adpcm.h"
#include "board.h"
#include "pip.h"
#include "shell.h"
#include "voice.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include <string.h>

static const char *TAG = "ptt";

#define RATE 16000
#define MAX_MS 15000
#define THINK_MS 12000
#define JITTER_BYTES 4000 /* 500 ms of ADPCM at 64 kbit/s */
#define PREFILL 3200      /* 400 ms before the speaker starts */

enum { ST_IDLE, ST_LISTEN, ST_THINK, ST_TALK, ST_ERR };

static int state;
static int64_t state_at, listen_at;
static uint32_t up_bytes, down_bytes, underruns;
static uint16_t up_seq;
static adpcm_t enc, dec;
static uint8_t *jitter;
static int j_r, j_w, j_n;
static bool down_end, primed;
static int16_t pcm_hold[2];
static int pcm_have;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static char reply_mood[16], reply_gest[8];
static unsigned sid;

const char *ptt_state(void)
{
    switch (state) {
    case ST_LISTEN: return "listen";
    case ST_THINK: return "think";
    case ST_TALK: return "talk";
    case ST_ERR: return "err";
    default: return "idle";
    }
}

void ptt_btn(const char *src, const char *edge, int held_ms, const char *result)
{
    ESP_LOGI(TAG, "ptt btn %s src=%s held=%d state=%s result=%s",
             edge ? edge : "?", src ? src : "?", held_ms, ptt_state(), result ? result : "?");
}

void ble_audio_send(const uint8_t *pkt, int n);

static void face(int mood, float secs, const char *name)
{
    ui_lock();
    pip_react(mood, secs, name);
    pip_talking(state == ST_TALK);
    ui_unlock();
}

void ptt_prelude(void)
{
    if (!pip_display_on()) pip_wake();
    if (state == ST_LISTEN) return;
    face(PIP_CURIOUS, 1.2f, "ready");
}

static void enter(int st)
{
    state = st;
    state_at = esp_timer_get_time();
    if (st == ST_LISTEN) face(PIP_CURIOUS, 20.0f, "listen");
    else if (st == ST_THINK) face(PIP_PUZZLED, 22.0f, "think");
    else if (st == ST_TALK) face(PIP_HAPPY, 30.0f, "talk");
    else if (st == ST_ERR) {
        face(PIP_SAD, 2.5f, "talkerr");
        voice_say_why(VOICE_SAD, "talk-fail");
    } else {
        ui_lock();
        pip_talking(false);
        ui_unlock();
    }
}

static void note_up(void)
{
    char line[96];
    snprintf(line, sizeof line, "{\"v\":1,\"t\":\"ptt\",\"ev\":\"start\",\"sid\":%u}\n", sid);
    ble_nus_send(line);
}

static void note_cancel(void)
{
    char line[96];
    snprintf(line, sizeof line, "{\"v\":1,\"t\":\"ptt\",\"ev\":\"cancel\",\"sid\":%u}\n", sid);
    ble_nus_send(line);
    ESP_LOGI(TAG, "ptt cancel sid=%u", sid);
}

static int16_t talk_last;
static uint32_t talk_peak;
static bool talk_logged;

static void hush(void)
{
    portENTER_CRITICAL(&mux);
    j_r = j_w = j_n = 0;
    down_end = false;
    primed = false;
    pcm_have = 0;
    talk_last = 0;
    adpcm_reset(&dec);
    portEXIT_CRITICAL(&mux);
    ui_lock();
    pip_talking(false);
    ui_unlock();
}

static void note_stop(void)
{
    int ms = (int)((esp_timer_get_time() - listen_at) / 1000);
    char line[120];
    snprintf(line, sizeof line, "{\"v\":1,\"t\":\"ptt\",\"ev\":\"stop\",\"sid\":%u,\"bytes\":%u,\"ms\":%d}\n", sid, (unsigned)up_bytes, ms);
    ble_nus_send(line);
    ESP_LOGI(TAG, "ptt stop bytes=%u ms=%d", (unsigned)up_bytes, ms);
}

static void send_pkt(uint8_t flags, const uint8_t *payload, int n)
{
    uint8_t pkt[7 + 160];
    if (n > 160) n = 160;
    pkt[0] = 'A';
    pkt[1] = 1;
    pkt[2] = (uint8_t)(up_seq & 0xff);
    pkt[3] = (uint8_t)(up_seq >> 8);
    pkt[4] = flags;
    pkt[5] = (uint8_t)(n & 0xff);
    pkt[6] = (uint8_t)(n >> 8);
    if (n) memcpy(pkt + 7, payload, (size_t)n);
    up_seq++;
    ble_audio_send(pkt, 7 + n);
    up_bytes += (uint32_t)n;
}

void ptt_cancel(const char *why)
{
    if (state != ST_LISTEN) return;
    note_cancel();
    hush();
    enter(ST_IDLE);
    ESP_LOGI(TAG, "ptt cancel why=%s", why && why[0] ? why : "short");
}

void ptt_hold(bool on)
{
    if (on) {
        if (state == ST_LISTEN) return;
        if (!pip_display_on()) pip_wake();
        if (strcmp(shell_where(), "pip")) {
            ESP_LOGI(TAG, "ptt btn hold src=ui held=0 state=%s result=ignored(screen)", ptt_state());
            return;
        }
        if (state == ST_THINK || state == ST_TALK || state == ST_ERR) {
            note_cancel();
            hush();
            enter(ST_IDLE);
        }
        sid++;
        adpcm_reset(&enc);
        up_bytes = 0;
        up_seq = 0;
        listen_at = esp_timer_get_time();
        enter(ST_LISTEN);
        if (voice_ptt_sound()) voice_say_why(VOICE_BEEP, "ptt");
        send_pkt(1, NULL, 0);
        note_up();
        ESP_LOGI(TAG, "ptt start sid=%u", sid);
        board_nudge();
    } else if (state == ST_LISTEN) {
        send_pkt(2, NULL, 0);
        note_stop();
        enter(ST_THINK);
    }
}

bool ptt_busy(void) { return state != ST_IDLE; }

void talk_phone_hold(bool on) { ptt_hold(on); }

bool talk_mic_wanted(void) { return state == ST_LISTEN; }

void talk_mic(const int16_t *pcm, int n)
{
    uint8_t packed[160];
    if (state != ST_LISTEN || !pcm || n < 2) return;
    if (n > 320) n = 320;
    int nb = adpcm_encode(&enc, pcm, n & ~1, packed);
    send_pkt(0, packed, nb);
    if (esp_timer_get_time() - listen_at >= (int64_t)MAX_MS * 1000) ptt_hold(false);
}

void talk_down(const uint8_t *pkt, int n)
{
    if (!pkt || n < 7 || pkt[0] != 'A' || pkt[1] != 2) return;
    int len = pkt[5] | (pkt[6] << 8);
    if (len < 0 || 7 + len > n) return;
    uint8_t flags = pkt[4];
    if (state != ST_THINK && state != ST_TALK) return; /* a cancelled reply must not start talking again */
    if (flags & 1) {
        portENTER_CRITICAL(&mux);
        j_r = j_w = j_n = 0;
        down_end = false;
        primed = false;
        pcm_have = 0;
        down_bytes = 0;
        underruns = 0;
        adpcm_reset(&dec);
        talk_last = 0;
        talk_peak = 0;
        talk_logged = false;
        portEXIT_CRITICAL(&mux);
        if (state == ST_THINK) enter(ST_TALK);
    }
    if (!jitter) return;
    portENTER_CRITICAL(&mux);
    for (int i = 0; i < len && j_n < JITTER_BYTES; i++) {
        jitter[j_w] = pkt[7 + i];
        j_w = (j_w + 1) % JITTER_BYTES;
        j_n++;
    }
    down_bytes += (uint32_t)len;
    if (flags & 2) down_end = true;
    if (!primed && (j_n >= PREFILL || down_end)) primed = true;
    portEXIT_CRITICAL(&mux);
}

bool talk_playing(void) { return state == ST_TALK; }

bool talk_pull(int16_t *out, int n)
{
    if (state != ST_TALK || !out || n <= 0) return false;
    int filled = 0;
    while (filled < n) {
        if (pcm_have) {
            int16_t s = pcm_hold[2 - pcm_have];
            out[filled++] = s;
            talk_last = s;
            pcm_have--;
            continue;
        }
        uint8_t b;
        bool got = false, ended = false, ready = false;
        portENTER_CRITICAL(&mux);
        ready = primed;
        ended = down_end;
        if (ready && j_n > 0) {
            b = jitter[j_r];
            j_r = (j_r + 1) % JITTER_BYTES;
            j_n--;
            got = true;
        }
        portEXIT_CRITICAL(&mux);
        if (!ready) {
            out[filled++] = 0;
            continue;
        }
        if (!got) {
            if (ended) {
                while (filled < n) out[filled++] = 0;
                int peak = 0;
                voice_talk_gain(out, n, &peak);
                if ((uint32_t)peak > talk_peak) talk_peak = (uint32_t)peak;
                {
                    int gain = (int)(voice_volume() * 100.0f + 0.5f);
                    ESP_LOGI(TAG, "talk play gain=%d peak=%u mute=%d", gain, (unsigned)talk_peak, voice_muted() ? 1 : 0);
                    talk_logged = true;
                }
                ESP_LOGI(TAG, "audio down bytes=%u underruns=%u", (unsigned)down_bytes, (unsigned)underruns);
                int mood = reply_mood[0] ? pip_find_mood(reply_mood) : PIP_HAPPY;
                if (mood < 0) mood = PIP_HAPPY;
                enter(ST_IDLE);
                ui_lock();
                pip_react(mood, 2.5f, "reply");
                if (!strcmp(reply_gest, "yes")) pip_react(PIP_YES, 1.6f, "yes");
                else if (!strcmp(reply_gest, "no")) pip_react(PIP_NO, 1.6f, "no");
                ui_unlock();
                reply_mood[0] = reply_gest[0] = 0;
                return false;
            }
            underruns++;
            /* a gap used to drop to zero and click; hold the last sample and ease it down */
            talk_last = (int16_t)(talk_last * 3 / 4);
            out[filled++] = talk_last;
            continue;
        }
        pcm_hold[0] = 0;
        adpcm_decode(&dec, &b, 1, pcm_hold);
        pcm_have = 2;
        talk_last = pcm_hold[1];
    }
    int peak = 0;
    voice_talk_gain(out, n, &peak);
    if ((uint32_t)peak > talk_peak) talk_peak = (uint32_t)peak;
    if (!talk_logged && primed) {
        /* first audible block: the rest of the peak is logged when the stream ends */
        talk_logged = true;
        ESP_LOGI(TAG, "talk play gain=%d peak=%d mute=%d", (int)(voice_volume() * 100.0f + 0.5f), peak, voice_muted() ? 1 : 0);
    }
    return true;
}

void talk_reply(const char *mood, const char *gesture)
{
    snprintf(reply_mood, sizeof reply_mood, "%s", mood ? mood : "");
    snprintf(reply_gest, sizeof reply_gest, "%s", gesture ? gesture : "");
    if (state == ST_THINK) enter(ST_TALK);
}

void talk_fail(void)
{
    if (state == ST_IDLE) return;
    enter(ST_ERR);
    state_at = esp_timer_get_time();
}

void talk_tick(void)
{
    int64_t now = esp_timer_get_time();
    if (state == ST_LISTEN && now - listen_at >= (int64_t)MAX_MS * 1000) ptt_hold(false);
    if (state == ST_THINK && now - state_at >= (int64_t)THINK_MS * 1000) talk_fail();
    if (state == ST_ERR && now - state_at >= 2500000) enter(ST_IDLE);
}

void talk_start(void)
{
    if (!jitter) jitter = heap_caps_malloc(JITTER_BYTES, MALLOC_CAP_SPIRAM);
    if (!jitter) ESP_LOGE(TAG, "no PSRAM for the jitter buffer");
    else ESP_LOGI(TAG, "talk buffers psram jitter=%d internal free %u", JITTER_BYTES,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}
