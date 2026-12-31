#include "pipproto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *skip(const char *s)
{
    while (*s == ' ' || *s == '\t' || *s == '\r') s++;
    return s;
}

int pipproto_is(const char *line)
{
    line = skip(line ? line : "");
    return line[0] == 'P' && line[1] == '1' && line[2] == ' ';
}

static const char *find_key(const char *json, const char *key)
{
    char pat[24];
    const char *p;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    p = skip(p);
    if (*p != ':') return NULL;
    return skip(p + 1);
}

static int take_int(const char *json, const char *key, int *out)
{
    const char *p = find_key(json, key);
    char *end;
    long v;
    if (!p || (*p != '-' && (*p < '0' || *p > '9'))) return 0;
    v = strtol(p, &end, 10);
    if (end == p) return 0;
    *out = (int)v;
    return 1;
}

static int take_str(const char *json, const char *key, char *dst, size_t n)
{
    const char *p = find_key(json, key);
    size_t k = 0;
    if (!p || *p != '"' || n == 0) return 0;
    for (p++; *p && *p != '"' && k + 1 < n; p++) {
        if (*p == '\\' && p[1]) p++;
        dst[k++] = *p;
    }
    dst[k] = 0;
    return 1;
}

int pipproto_parse(const char *line, pip_cmd_t *c)
{
    const char *json;
    int v;
    if (!c) return 0;
    memset(c, 0, sizeof *c);
    c->link = -1;
    if (!pipproto_is(line)) return 0;
    json = skip(line);
    json = strchr(json, '{');
    if (!json) return -1;
    if (!take_str(json, "op", c->op, sizeof c->op) || !c->op[0]) return -1;
    if (take_int(json, "bright", &v)) c->bright = v, c->fields |= PIPF_BRIGHT;
    if (take_int(json, "power", &v)) c->power = v, c->fields |= PIPF_POWER;
    if (take_int(json, "theme", &v)) c->theme = v, c->fields |= PIPF_THEME;
    if (take_int(json, "menu", &v)) c->menu = v, c->fields |= PIPF_MENU;
    if (take_int(json, "eco", &v)) c->eco = v, c->fields |= PIPF_ECO;
    if (take_int(json, "chime", &v)) c->chime = v, c->fields |= PIPF_CHIME;
    if (take_int(json, "privacy", &v)) c->privacy = v, c->fields |= PIPF_PRIVACY;
    if (take_int(json, "vol", &v)) c->vol = v, c->fields |= PIPF_VOL;
    if (take_int(json, "mute", &v)) c->mute = v, c->fields |= PIPF_MUTE;
    if (take_int(json, "pttsnd", &v)) c->pttsnd = v, c->fields |= PIPF_PTTSND;
    if (take_int(json, "click", &v)) c->click = v, c->fields |= PIPF_CLICK;
    if (take_int(json, "unix", &v)) c->unix_s = v, c->fields |= PIPF_TIME;
    if (take_int(json, "tz", &v)) c->tz = v, c->fields |= PIPF_TIME;
    if (take_int(json, "temp", &v)) c->temp_k = v, c->fields |= PIPF_WEATHER;
    if (take_int(json, "code", &v)) c->code = v, c->fields |= PIPF_WEATHER;
    if (take_int(json, "hum", &v)) c->hum = v, c->fields |= PIPF_WEATHER;
    if (take_int(json, "hi", &v)) c->hi_k = v, c->fields |= PIPF_WEATHER;
    if (take_int(json, "lo", &v)) c->lo_k = v, c->fields |= PIPF_WEATHER;
    if (take_int(json, "i", &v)) c->link = v, c->fields |= PIPF_LINK;
    if (take_str(json, "id", c->id, sizeof c->id)) c->fields |= PIPF_OPEN;
    if (take_str(json, "txt", c->txt, sizeof c->txt)) c->fields |= PIPF_WEATHER;
    if (take_str(json, "loc", c->loc, sizeof c->loc)) c->fields |= PIPF_WEATHER;
    if (take_str(json, "app", c->app, sizeof c->app)) c->fields |= PIPF_NOTIFY;
    if (take_str(json, "title", c->title, sizeof c->title)) c->fields |= PIPF_NOTIFY;
    if (take_str(json, "body", c->body, sizeof c->body)) c->fields |= PIPF_NOTIFY;
    if (take_str(json, "url", c->url, sizeof c->url)) c->fields |= PIPF_LINK;
    take_int(json, "on", &c->on);
    take_str(json, "mood", c->mood, sizeof c->mood);
    take_str(json, "gest", c->gest, sizeof c->gest);
    return 1;
}

void pip_dev_init(pip_dev_t *d)
{
    memset(d, 0, sizeof *d);
    d->bright = 80;
    d->power = 30;
    d->theme = 1;
    d->menu = 2;
    d->chime = 1;
    d->vol = 70;
    d->click = 1;
    d->pttsnd = 1;
    d->privacy = 1;
    d->bat = -1;
    snprintf(d->fw, sizeof d->fw, "1.8.2");
    snprintf(d->mood, sizeof d->mood, "content");
    snprintf(d->crash, sizeof d->crash, "питание");
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int pip_dev_apply(pip_dev_t *d, const pip_cmd_t *c)
{
    if (!d || !c || !c->op[0]) return 0;
    if (!strcmp(c->op, "get_state")) return 1;
    if (!strcmp(c->op, "set")) {
        if (c->fields & PIPF_BRIGHT) d->bright = clamp(c->bright, 10, 100);
        if (c->fields & PIPF_POWER) d->power = c->power < 0 ? 0 : c->power;
        if (c->fields & PIPF_THEME) d->theme = c->theme == 3 ? 3 : 1;
        if (c->fields & PIPF_MENU) d->menu = clamp(c->menu, 0, 3);
        if (c->fields & PIPF_ECO) d->eco = c->eco ? 1 : 0;
        if (c->fields & PIPF_CHIME) d->chime = c->chime ? 1 : 0;
        if (c->fields & PIPF_PRIVACY) d->privacy = clamp(c->privacy, 0, 2);
        if (c->fields & PIPF_VOL) {
            d->vol = clamp(c->vol, 0, 100);
            if (!(c->fields & PIPF_MUTE)) d->mute = 0; /* moving the volume turns sound back on */
        }
        if (c->fields & PIPF_CLICK) d->click = c->click ? 1 : 0;
        if (c->fields & PIPF_MUTE) d->mute = c->mute ? 1 : 0;
        if (c->fields & PIPF_PTTSND) d->pttsnd = c->pttsnd ? 1 : 0;
        return 1;
    }
    if (!strcmp(c->op, "find")) { d->finds++; snprintf(d->react, sizeof d->react, "find"); return 1; }
    if (!strcmp(c->op, "pet")) { d->pets++; snprintf(d->react, sizeof d->react, "pet"); return 1; }
    if (!strcmp(c->op, "open")) { snprintf(d->opened, sizeof d->opened, "%s", c->id); return 1; }
    if (!strcmp(c->op, "weather")) { snprintf(d->loc, sizeof d->loc, "%s", c->loc); return 1; }
    if (!strcmp(c->op, "time") || !strcmp(c->op, "notify") || !strcmp(c->op, "link")) return 1;
    if (!strcmp(c->op, "ptt") || !strcmp(c->op, "say") || !strcmp(c->op, "oops")) return 1;
    if (!strcmp(c->op, "remind") || !strcmp(c->op, "sleep")) return 1;
    if (!strcmp(c->op, "reset")) {
        int snake = d->snake, mine = d->mine, bat = d->bat, chg = d->chg, heap = d->heap, maze = d->maze;
        char mood[24], fw[16], crash[64];
        snprintf(mood, sizeof mood, "%s", d->mood);
        snprintf(fw, sizeof fw, "%s", d->fw);
        snprintf(crash, sizeof crash, "%s", d->crash);
        pip_dev_init(d);
        d->snake = snake; d->mine = mine; d->bat = bat; d->chg = chg; d->heap = heap; d->maze = maze;
        snprintf(d->mood, sizeof d->mood, "%s", mood);
        snprintf(d->fw, sizeof d->fw, "%s", fw);
        snprintf(d->crash, sizeof d->crash, "%s", crash);
        return 1;
    }
    return 0;
}

static int esc(char *dst, size_t n, const char *s)
{
    size_t k = 0;
    if (k + 1 < n) dst[k++] = '"';
    for (; s && *s && k + 3 < n; s++) {
        if (*s == '"' || *s == '\\') dst[k++] = '\\';
        dst[k++] = *s;
    }
    if (k + 1 < n) dst[k++] = '"';
    dst[k] = 0;
    return (int)k;
}

int pip_dev_json(const pip_dev_t *d, char *dst, size_t n)
{
    char loc[96], mood[64], react[48], crash[140], fw[40];
    if (!d || !dst || n < 8) return 0;
    esc(loc, sizeof loc, d->loc);
    esc(mood, sizeof mood, d->mood);
    esc(react, sizeof react, d->react);
    esc(crash, sizeof crash, d->crash);
    esc(fw, sizeof fw, d->fw);
    return snprintf(dst, n,
                    "{\"v\":1,\"t\":\"state\",\"fw\":%s,\"mood\":%s,\"react\":%s,\"bat\":%d,\"chg\":%d,"
                    "\"bright\":%d,\"power\":%d,\"eco\":%d,\"chime\":%d,\"theme\":%d,\"menu\":%d,"
                    "\"privacy\":%d,\"vol\":%d,\"mute\":%d,\"click\":%d,\"pttsnd\":%d,\"snake\":%d,\"mine\":%d,\"maze\":%d,\"tetris\":%d,"
                    "\"heap\":%d,\"steps\":%d,\"up\":%d,\"crash\":%s,\"loc\":%s}",
                    fw, mood, react, d->bat, d->chg, d->bright, d->power, d->eco, d->chime, d->theme, d->menu,
                    d->privacy, d->vol, d->mute, d->click, d->pttsnd, d->snake, d->mine, d->maze, d->tetris, d->heap, d->steps, d->up, crash, loc);
}
