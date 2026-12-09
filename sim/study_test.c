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

/* spaced: the old panel put a space after '+'. The chunk is what follows "study ". */
static void upload(const uint8_t *data, int len, int spaced, const char *what)
{
    uint8_t *buf = calloc(1, (size_t)len + 16);
    int got = 0;
    CHECK(buf, "%s: no memory", what);
    for (int off = 0; off < len; off += 48) {
        int n = len - off < 48 ? len - off : 48;
        char b64[80], line[160];
        unsigned o = 0;
        int d;
        b64enc(data + off, n, b64);
        snprintf(line, sizeof line, spaced ? "+ %x %s\r" : "+%x %s\r", off, b64);
        d = study_take_chunk(line, buf, len, &o);
        CHECK(d == n && (int)o == off, "%s %s off %d: decoded %d (wanted %d)", what, spaced ? "spaced" : "tight", off, d, n);
        if (off + d > got) got = off + d;
    }
    CHECK(got == len && memcmp(buf, data, (size_t)len) == 0, "%s %s: payload differs", what, spaced ? "spaced" : "tight");
    free(buf);
}

static void both(const uint8_t *data, int len, const char *what)
{
    upload(data, len, 0, what);
    upload(data, len, 1, what);
}

int main(void)
{
    /* Привет */
    static const uint8_t hi[] = {0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8, 0xD0, 0xB2, 0xD0, 0xB5, 0xD1, 0x82};
    uint8_t *buf = malloc(96 * 96 * 2);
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
    free(buf);
    puts("study_test ok");
    return 0;
}
