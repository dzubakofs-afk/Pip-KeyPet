#include "gbjson.h"
#include <string.h>

static int hexv(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int hex4(const char *p)
{
    int i, h = 0, v;
    for (i = 0; i < 4; i++) {
        v = hexv((unsigned char)p[i]);
        if (v < 0) return -1;
        h = (h << 4) | v;
    }
    return h;
}

/* 0 if the code point does not fit. Otherwise the new length. */
static int utf8_put(char *dst, int n, int cap, unsigned cp)
{
    int need;
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    need = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (n + need >= cap) return 0;
    if (need == 1) dst[n++] = (char)cp;
    else if (need == 2) {
        dst[n++] = (char)(0xC0 | cp >> 6);
        dst[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (need == 3) {
        dst[n++] = (char)(0xE0 | cp >> 12);
        dst[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
        dst[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        dst[n++] = (char)(0xF0 | cp >> 18);
        dst[n++] = (char)(0x80 | (cp >> 12 & 0x3F));
        dst[n++] = (char)(0x80 | (cp >> 6 & 0x3F));
        dst[n++] = (char)(0x80 | (cp & 0x3F));
    }
    return n;
}

int gb_utf8_fit(char *dst, int cap, const char *src)
{
    int n = 0;
    if (!dst || cap < 1) return 0;
    dst[0] = 0;
    if (!src) return 0;
    while (*src && n < cap - 1) {
        const unsigned char *s = (const unsigned char *)src;
        int need = *s < 0x80 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : (*s & 0xF8) == 0xF0 ? 4 : 1;
        int i;
        if (n + need >= cap) break;
        for (i = 1; i < need; i++)
            if ((s[i] & 0xC0) != 0x80) { need = 1; break; }
        for (i = 0; i < need; i++) dst[n++] = (char)*src++;
    }
    dst[n] = 0;
    return n;
}

int gb_json_str(const char *p, char *dst, int cap)
{
    int n = 0;
    if (!dst || cap < 1) return 0;
    dst[0] = 0;
    if (!p) return 0;
    if (!strncmp(p, "atob(\"", 6)) p += 6; /* the bytes are already the text */
    else if (*p != '"') return 0;
    else p++;
    while (*p && *p != '"') {
        unsigned cp;
        int nn;
        if (*p != '\\') {
            if (n + 1 >= cap) break;
            dst[n++] = *p++;
            continue;
        }
        if (!*++p) break;
        if (*p == 'u') {
            int h = hex4(p + 1);
            if (h < 0) break;
            p += 5;
            cp = (unsigned)h;
            if (cp >= 0xD800 && cp <= 0xDBFF && p[0] == '\\' && p[1] == 'u') {
                int lo = hex4(p + 2);
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000u + ((cp - 0xD800u) << 10) + (unsigned)(lo - 0xDC00);
                    p += 6;
                }
            }
        } else if (*p == 'x') {
            int a = hexv((unsigned char)p[1]), b = hexv((unsigned char)p[2]);
            if (a < 0 || b < 0) break;
            cp = (unsigned)(a << 4 | b);
            p += 3;
        } else if (*p == 'b') cp = 0x08, p++;
        else if (*p == 'f') cp = 0x0C, p++;
        else if (*p == 'n') cp = '\n', p++;
        else if (*p == 'r') cp = '\r', p++;
        else if (*p == 't') cp = '\t', p++;
        else cp = (unsigned char)*p++; /* ", \, / and any other escaped byte */
        nn = utf8_put(dst, n, cap, cp);
        if (!nn) break; /* the next glyph does not fit whole */
        n = nn;
    }
    dst[n] = 0;
    return n;
}
