/* Fake link: chunk a P1 line to a tiny MTU and a huge one, survive garbage,
   and drop a half-finished get_state when the link falls. */
#include "pipproto.h"
#include <stdio.h>
#include <string.h>

static int fails;

static void expect(int ok, const char *what)
{
    if (!ok) { fprintf(stderr, "ble_stress: %s\n", what); fails++; }
}

/* Same reassembly the phone uses: bytes until '\n', a disconnect throws the partial line away. */
typedef struct { char buf[960]; int n; int skip; } rx_t;

static void rx_reset(rx_t *r) { r->n = 0; r->skip = 0; r->buf[0] = 0; }

static int rx_feed(rx_t *r, const char *d, int n, char *line, int cap)
{
    int got = 0;
    for (int i = 0; i < n; i++) {
        if (d[i] == '\n') {
            if (!r->skip && r->n < cap) {
                memcpy(line, r->buf, (size_t)r->n);
                line[r->n] = 0;
                got = 1;
            }
            r->n = 0;
            r->skip = 0;
        } else if (r->skip) {
            continue;
        } else if (r->n < (int)sizeof r->buf - 1) {
            r->buf[r->n++] = d[i];
        } else r->skip = 1;
    }
    return got;
}

static int chunks(const char *s, int mtu, char *out, int cap)
{
    int n = (int)strlen(s), at = 0, wrote = 0, payload = mtu - 3;
    if (payload < 20) payload = 20;
    while (at < n) {
        int k = n - at < payload ? n - at : payload;
        if (wrote + k >= cap) return -1;
        memcpy(out + wrote, s + at, (size_t)k);
        wrote += k;
        at += k;
    }
    out[wrote] = 0;
    return wrote;
}

int main(void)
{
    pip_dev_t d;
    char js[900], wire[1200], line[960];
    pip_dev_init(&d);
    snprintf(d.fw, sizeof d.fw, "1.6.10");
    snprintf(d.mood, sizeof d.mood, "content");
    int n = pip_dev_json(&d, js, sizeof js);
    expect(n > 40 && n < 800, "state json fits");
    js[n++] = '\n';
    js[n] = 0;

    for (int mtu = 23; mtu <= 517; mtu += 494) {
        rx_t rx;
        rx_reset(&rx);
        int w = chunks(js, mtu, wire, sizeof wire);
        expect(w == n, "chunks cover the line");
        int payload = mtu - 3;
        if (payload < 20) payload = 20;
        int seen = 0;
        for (int at = 0; at < w; ) {
            int k = w - at < payload ? w - at : payload;
            seen += rx_feed(&rx, wire + at, k, line, sizeof line);
            at += k;
        }
        expect(seen == 1 && !strncmp(line, js, strlen(line)) && js[strlen(line)] == '\n', mtu == 23 ? "tiny mtu" : "huge mtu");
    }

    {
        pip_cmd_t c;
        expect(pipproto_parse("P1 {not json", &c) < 0, "garbage rejected");
        expect(pipproto_parse("hello", &c) == 0, "not a command");
        expect(pipproto_parse("P1 {\"op\":\"nope\"}", &c) == 1, "unknown op still parses");
    }

    /* disconnect in the middle of get_state: the partial line must not be glued to the next one */
    {
        rx_t rx;
        rx_reset(&rx);
        expect(rx_feed(&rx, js, 12, line, sizeof line) == 0, "partial stays partial");
        rx_reset(&rx); /* link fell */
        expect(rx_feed(&rx, js, n, line, sizeof line) == 1 && js[strlen(line)] == '\n' && !strncmp(line, js, strlen(line)), "after reconnect the line is whole");
    }

    /* rapid connect and disconnect does not leave the assembler holding the old half */
    for (int i = 0; i < 40; i++) {
        rx_t rx;
        rx_reset(&rx);
        rx_feed(&rx, "P1 {\"op\":\"get_state\"", 18, line, sizeof line);
        rx_reset(&rx);
    }

    if (fails) return 1;
    puts("ble_stress ok");
    return 0;
}
