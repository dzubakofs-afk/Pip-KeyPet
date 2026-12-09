#include "study_rx.h"
#include <stdlib.h>

static int b64dec(const char *s, uint8_t *out, int cap)
{
    int n = 0, val = 0, bits = 0;
    for (; *s; s++) {
        int v = *s >= 'A' && *s <= 'Z' ? *s - 'A' : *s >= 'a' && *s <= 'z' ? *s - 'a' + 26
                : *s >= '0' && *s <= '9' ? *s - '0' + 52 : *s == '+' ? 62 : *s == '/' ? 63 : -1;
        if (v < 0) continue;
        val = (val << 6) | v, bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (n >= cap) return -1;
            out[n++] = (uint8_t)((val >> bits) & 255);
        }
    }
    return n;
}

int study_take_chunk(const char *s, uint8_t *dst, int expect, unsigned *off_out)
{
    char *end = NULL;
    unsigned long off;
    int n;
    if (!s || !dst || expect < 0 || *s != '+') return -1;
    s++;
    while (*s == ' ' || *s == '\t') s++;
    off = strtoul(s, &end, 16);
    if (end == s || off > (unsigned long)expect) return -1;
    s = end;
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) return (int)off == expect ? 0 : -1;
    if ((int)off == expect) return -1;
    n = b64dec(s, dst + (size_t)off, expect - (int)off);
    if (n < 0) return -1;
    if (off_out) *off_out = (unsigned)off;
    return n;
}
