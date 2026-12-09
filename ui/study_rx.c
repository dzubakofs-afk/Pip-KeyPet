#include "study_rx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int study_parse_image(const char *s, int max_edge, int *w, int *h, int *slot, int *which, int *total)
{
    int ww, hh, sl = 0, wh = 1, tot = 1, got;
    if (!s || max_edge < 1) return -1;
    while (*s == ' ' || *s == '\t') s++;
    if (*s != 'I' && *s != 'i') return -1;
    got = sscanf(s + 1, "%d %d %d %d %d", &ww, &hh, &sl, &wh, &tot);
    if (got < 2 || ww < 1 || hh < 1 || ww > max_edge || hh > max_edge) return -1;
    if (got < 3) sl = 0;
    if (sl < 0 || sl >= STUDY_SLOTS) return -1;
    if (got < 5) wh = 1, tot = 1;
    if (wh < 1) wh = 1;
    if (tot < wh) tot = wh;
    if (w) *w = ww;
    if (h) *h = hh;
    if (slot) *slot = sl;
    if (which) *which = wh;
    if (total) *total = tot;
    return 0;
}

size_t study_slot_off(size_t part_size, int slot)
{
    size_t bytes, off;
    if (slot < 0 || slot >= STUDY_SLOTS) return 0;
    bytes = (size_t)(slot + 1) * STUDY_SLOT_BYTES;
    if (part_size < bytes + 128 * 1024) return 0;
    off = (part_size - bytes) & ~(size_t)4095;
    return off >= 128 * 1024 ? off : 0;
}

static const char *skip_sp(const char *s)
{
    if (!s) return "";
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    return s;
}

static unsigned utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    unsigned cp;
    if (!*s) return 0;
    if (*s < 0x80) { *ps = (const char *)(s + 1); return *s; }
    if ((*s & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        cp = ((s[0] & 31) << 6) | (s[1] & 63);
        *ps = (const char *)(s + 2);
        return cp;
    }
    if ((*s & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        cp = ((s[0] & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63);
        *ps = (const char *)(s + 3);
        return cp;
    }
    *ps = (const char *)(s + 1);
    return *s;
}

static unsigned cp_lower(unsigned cp)
{
    if (cp >= 'A' && cp <= 'Z') return cp + 32;
    if (cp >= 0x410 && cp <= 0x42F) return cp + 0x20; /* А..Я → а..я */
    if (cp == 0x401) return 0x451;                    /* Ё → ё */
    return cp;
}

/* tag is lowercase UTF-8, including the colon. On a match *rest is the first byte after it. */
static int starts_tag(const char *s, const char *tag, const char **rest)
{
    while (*tag) {
        unsigned got, want;
        const char *n;
        if (!*s) return 0;
        n = s;
        got = cp_lower(utf8_next(&n));
        want = utf8_next(&tag);
        if (got != want) return 0;
        s = n;
    }
    *rest = s;
    return 1;
}

static const char *match_tag(const char *s, int *append)
{
    static const char *with_plus[] = {"учёба+:", "учеба+:", "study+:", NULL};
    static const char *plain[] = {"учёба:", "учеба:", "study:", NULL};
    const char **t;
    const char *rest = NULL;
    s = skip_sp(s);
    for (t = with_plus; *t; t++)
        if (starts_tag(s, *t, &rest)) { *append = 1; return skip_sp(rest); }
    for (t = plain; *t; t++)
        if (starts_tag(s, *t, &rest)) { *append = 0; return skip_sp(rest); }
    return NULL;
}

static void rtrim(char *s)
{
    int n = (int)strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}

static int add_piece(char *dst, int cap, int n, const char *s)
{
    if (!s || !*s || cap < 2) return n;
    if (n && n < cap - 1) dst[n++] = '\n';
    while (*s && n < cap - 1) dst[n++] = *s++;
    dst[n] = 0;
    return n;
}

int study_from_notify(const char *title, const char *body, char *dst, int cap, int *append)
{
    int title_add = 0, body_add = 0;
    const char *tr, *br;
    char *piece;
    int n = 0;
    if (!dst || cap < 2) return -1;
    dst[0] = 0;
    tr = match_tag(title, &title_add);
    br = match_tag(body, &body_add);
    if (!tr && !br) return -1;
    if (append) *append = tr ? title_add : body_add;
    if (tr) {
        piece = malloc(strlen(tr) + 1);
        if (!piece) return -1;
        memcpy(piece, tr, strlen(tr) + 1);
        rtrim(piece);
        n = add_piece(dst, cap, 0, piece);
        free(piece);
        if (br) {
            piece = malloc(strlen(br) + 1);
            if (!piece) return n;
            memcpy(piece, br, strlen(br) + 1);
            rtrim(piece);
            n = add_piece(dst, cap, n, piece);
            free(piece);
        } else if (body && *skip_sp(body)) {
            piece = malloc(strlen(body) + 1);
            if (!piece) return n;
            memcpy(piece, skip_sp(body), strlen(skip_sp(body)) + 1);
            rtrim(piece);
            n = add_piece(dst, cap, n, piece);
            free(piece);
        }
    } else {
        piece = malloc(strlen(br) + 1);
        if (!piece) return -1;
        memcpy(piece, br, strlen(br) + 1);
        rtrim(piece);
        n = add_piece(dst, cap, 0, piece);
        free(piece);
    }
    return n;
}
