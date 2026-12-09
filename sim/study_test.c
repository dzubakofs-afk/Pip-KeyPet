/* The panel's «Учёба» upload, against the same parser the firmware uses.
   Both wire forms: "study +<hex> <b64>" (current panel) and "study + <hex> <b64>" (the one that
   used to decode the offset as base64 and answer @U bad on a short first chunk). */
#include "study_rx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FAIL: " __VA_ARGS__); fputc('\n', stderr); exit(1); } } while (0)

static void b64enc(const uint8_t *in, int n, char *out)
{
    static const char tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int i = 0, o = 0;
    while (i + 3 <= n) {
        unsigned v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];
        out[o++] = tab[(v >> 18) & 63];
        out[o++] = tab[(v >> 12) & 63];
        out[o++] = tab[(v >> 6) & 63];
        out[o++] = tab[v & 63];
        i += 3;
    }
    if (i < n) {
        unsigned v = in[i] << 16;
        if (i + 1 < n) v |= in[i + 1] << 8;
        out[o++] = tab[(v >> 18) & 63];
        out[o++] = tab[(v >> 12) & 63];
        out[o++] = i + 1 < n ? tab[(v >> 6) & 63] : '=';
        out[o++] = '=';
    }
    out[o] = 0;
}

/* spaced: the old panel put a space after '+'. chunk is the raw size (48, or 192 on USB / 108 on BLE). */
static void upload(const uint8_t *data, int len, int spaced, int chunk, const char *what)
{
    uint8_t *buf = calloc(1, (size_t)len + 16);
    int got = 0;
    CHECK(buf, "%s: no memory", what);
    for (int off = 0; off < len; off += chunk) {
        int n = len - off < chunk ? len - off : chunk;
        char b64[400], line[480];
        unsigned o = 0;
        int d;
        b64enc(data + off, n, b64);
        snprintf(line, sizeof line, spaced ? "+ %x %s\r" : "+%x %s\r", off, b64);
        d = study_take_chunk(line, buf, len, &o);
        CHECK(d == n && (int)o == off, "%s %s chunk %d off %d: decoded %d (wanted %d)", what, spaced ? "spaced" : "tight", chunk, off, d, n);
        if (off + d > got) got = off + d;
    }
    CHECK(got == len && memcmp(buf, data, (size_t)len) == 0, "%s %s: payload differs", what, spaced ? "spaced" : "tight");
    free(buf);
}

static void both(const uint8_t *data, int len, const char *what)
{
    upload(data, len, 0, 48, what);
    upload(data, len, 1, 48, what);
}

int main(void)
{
    /* Привет */
    static const uint8_t hi[] = {0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8, 0xD0, 0xB2, 0xD0, 0xB5, 0xD1, 0x82};
    uint8_t *buf = malloc(233 * 233 * 2);
    int lens[] = {1, 47, 48, 49, 100, 3000};
    CHECK(buf, "photo buffer");
    both(hi, (int)sizeof hi, "привет");
    for (int i = 0; i < (int)(sizeof lens / sizeof lens[0]); i++) {
        for (int k = 0; k < lens[i]; k++) buf[k] = (uint8_t)((k * 37 + 11) & 255);
        char name[32];
        snprintf(name, sizeof name, "%d bytes", lens[i]);
        both(buf, lens[i], name);
    }
    for (int i = 0; i < 96 * 96; i++) {
        buf[i * 2] = (uint8_t)(i * 3);
        buf[i * 2 + 1] = (uint8_t)(i * 5 + 1);
    }
    both(buf, 96 * 96 * 2, "96x96");
    for (int i = 0; i < 233 * 233; i++) {
        int x = i % 233, y = i / 233;
        int r = (30 + y / 2) & 255, g = (80 + x / 3) & 255, b = (40 + ((x * y) >> 8)) & 255;
        if ((x - 170) * (x - 170) + (y - 60) * (y - 60) < 500) r = 240, g = 200, b = 40;
        buf[i * 2] = (uint8_t)(((r >> 3) << 3) | (g >> 5));
        buf[i * 2 + 1] = (uint8_t)(((g & 28) << 3) | (b >> 3));
    }
    upload(buf, 233 * 233 * 2, 0, 192, "233 usb");
    upload(buf, 233 * 233 * 2, 1, 192, "233 usb spaced");
    upload(buf, 233 * 233 * 2, 0, 108, "233 ble");
    free(buf);
    {
        char dst[64];
        int add = 0, n;
        n = study_from_notify("Учёба: привет", "мир", dst, sizeof dst, &add);
        CHECK(n == (int)strlen("привет\nмир") && !add && !strcmp(dst, "привет\nмир"), "title tag join: '%s' add %d", dst, add);
        n = study_from_notify("  STUDY:  Hello ", "", dst, sizeof dst, &add);
        CHECK(n == 5 && !add && !strcmp(dst, "Hello"), "study case: '%s'", dst);
        n = study_from_notify("Почта", "  учеба: тест  ", dst, sizeof dst, &add);
        CHECK(n == (int)strlen("тест") && !add && !strcmp(dst, "тест"), "body tag: '%s'", dst);
        n = study_from_notify("учёба+:", "ещё строка", dst, sizeof dst, &add);
        CHECK(add == 1 && !strcmp(dst, "ещё строка"), "append: '%s' add %d", dst, add);
        n = study_from_notify("Учеба: список", NULL, dst, sizeof dst, &add);
        CHECK(!add && !strcmp(dst, "список"), "ye: '%s'", dst);
        n = study_from_notify("Telegram", "обычное", dst, sizeof dst, &add);
        CHECK(n < 0, "not a study note (%d)", n);
    }
    {
        size_t part = 0x17E0000, prev = 0;
        CHECK(study_slot_off(part, 0) == part - 128 * 1024, "slot 0 is the old single-photo tail");
        CHECK(study_slot_off(part, 7) == part - 8 * 128 * 1024, "slot 7");
        CHECK(study_slot_off(part, 8) == 0 && study_slot_off(part, -1) == 0, "slot range");
        for (int i = 0; i < 8; i++) {
            size_t off = study_slot_off(part, i);
            CHECK(off >= 128 * 1024, "slot %d touches the logs at %zu", i, off);
            if (i) CHECK(off + 128 * 1024 == prev, "slot %d is not flush with the next", i);
            prev = off;
        }
    }
    {
        int w, h, slot, which, total;
        CHECK(study_parse_image("I 233 233 0 1 2", 233, &w, &h, &slot, &which, &total) == 0, "header 0");
        CHECK(w == 233 && h == 233 && slot == 0 && which == 1 && total == 2, "slot 0 fields %d %d %d", slot, which, total);
        CHECK(study_parse_image(" I 233 233 1 2 2", 233, &w, &h, &slot, &which, &total) == 0 && slot == 1 && which == 2 && total == 2, "slot 1");
        CHECK(study_parse_image("I 233 233", 233, &w, &h, &slot, &which, &total) == 0 && slot == 0, "old panel is slot 0");
        CHECK(study_parse_image("I 233 233 8 1 1", 233, &w, &h, &slot, &which, &total) != 0, "slot 8 rejected");
        /* USB 192 and BLE 108 lines must fit the firmware buffers (320 and 160, with a NUL). */
        int expect = 233 * 233 * 2;
        for (int raw = 108; raw <= 192; raw += 84) {
            int limit = raw == 108 ? 159 : 319, maxl = 0;
            for (int off = 0; off < expect; off += raw) {
                int n = expect - off < raw ? expect - off : raw;
                char hex[16];
                int L = 8 + snprintf(hex, sizeof hex, "%x", off) + ((n + 2) / 3) * 4; /* "study +"<hex>" "<b64> */
                if (L > maxl) maxl = L;
            }
            CHECK(maxl <= limit, "%s line %d exceeds %d", raw == 108 ? "ble" : "usb", maxl, limit);
        }
    }
    {
        /* two different photos, the wire path (USB and BLE chunk sizes), then the flash slots */
        enum { PART = 0x17E0000, TAIL = 8 * 128 * 1024, EDGE = 233 };
        int len = EDGE * EDGE * 2;
        uint8_t *a = malloc((size_t)len), *b = malloc((size_t)len), *flash = calloc(1, TAIL);
        size_t base = (size_t)PART - TAIL;
        CHECK(a && b && flash, "album buffers");
        for (int i = 0; i < len; i++) a[i] = (uint8_t)(i * 3 + 1), b[i] = (uint8_t)(255 - (i * 5));
        CHECK(memcmp(a, b, (size_t)len) != 0, "patterns differ");
        for (int pass = 0; pass < 2; pass++) {
            int raw = pass ? 108 : 192;
            const uint8_t *src[2] = {a, b};
            uint8_t *gotb[2];
            gotb[0] = calloc(1, (size_t)len + 16);
            gotb[1] = calloc(1, (size_t)len + 16);
            CHECK(gotb[0] && gotb[1], "rx buffers");
            for (int slot = 0; slot < 2; slot++) {
                int got = 0;
                for (int off = 0; off < len; off += raw) {
                    int n = len - off < raw ? len - off : raw;
                    char b64[400], line[480];
                    unsigned o = 0;
                    int d;
                    b64enc(src[slot] + off, n, b64);
                    snprintf(line, sizeof line, "+%x %s", off, b64);
                    d = study_take_chunk(line, gotb[slot], len, &o);
                    CHECK(d == n, "album chunk slot %d", slot);
                    if (off + d > got) got = off + d;
                }
                CHECK(got == len && memcmp(gotb[slot], src[slot], (size_t)len) == 0, "album %s slot %d reassembled", pass ? "ble" : "usb", slot);
            }
            CHECK(memcmp(gotb[0], gotb[1], (size_t)len) != 0, "reassembled payloads differ");
            /* the same bytes study_save writes: 16-byte header + payload, padded, erased per slot */
            for (int slot = 0; slot < 2; slot++) {
                typedef struct { char magic[4]; uint8_t kind, pad; uint16_t w, h; uint32_t len; } hdr_t;
                size_t n = sizeof(hdr_t) + (size_t)len, wr = (n + 15) & ~15u, erase = (wr + 4095) & ~(size_t)4095;
                size_t off = study_slot_off(PART, slot);
                uint8_t *blob = calloc(1, wr);
                hdr_t *hdr;
                CHECK(blob && off && erase <= 128 * 1024 && off >= base && off + erase <= (size_t)PART, "slot %d fits", slot);
                if (slot) CHECK(off + erase <= study_slot_off(PART, slot - 1), "erase of slot %d reaches the next", slot);
                hdr = (hdr_t *)blob;
                hdr->kind = 2;
                hdr->w = EDGE;
                hdr->h = EDGE;
                hdr->len = (uint32_t)len;
                memcpy(hdr->magic, "Stu1", 4);
                memcpy(blob + sizeof *hdr, gotb[slot], (size_t)len);
                memset(flash + (off - base), 0xFF, erase);
                memcpy(flash + (off - base), blob, wr);
                free(blob);
            }
            for (int slot = 0; slot < 2; slot++) {
                typedef struct { char magic[4]; uint8_t kind, pad; uint16_t w, h; uint32_t len; } hdr_t;
                size_t off = study_slot_off(PART, slot);
                hdr_t hdr;
                memcpy(&hdr, flash + (off - base), sizeof hdr);
                CHECK(!memcmp(hdr.magic, "Stu1", 4) && hdr.kind == 2 && hdr.len == (uint32_t)len, "slot %d header", slot);
                CHECK(memcmp(flash + (off - base) + sizeof hdr, src[slot], (size_t)len) == 0, "slot %d payload", slot);
            }
            CHECK(memcmp(flash + (study_slot_off(PART, 0) - base) + 16, flash + (study_slot_off(PART, 1) - base) + 16, (size_t)len) != 0,
                  "slots 0 and 1 hold different photos");
            free(gotb[0]);
            free(gotb[1]);
        }
        free(a);
        free(b);
        free(flash);
    }
    puts("study_test ok");
    return 0;
}
