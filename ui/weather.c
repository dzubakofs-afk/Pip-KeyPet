#include "weather.h"
#include "gbjson.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static weather_disk_t w;
static int64_t now_s;
static void (*on_save)(void);
static void (*on_change)(void);

void weather_clock(int64_t unix_s) { if (unix_s > now_s) now_s = unix_s; }
void weather_on_save(void (*cb)(void)) { on_save = cb; }
void weather_on_change(void (*cb)(void)) { on_change = cb; }
bool weather_has(void) { return w.has; }
const weather_disk_t *weather_get(void) { return &w; }

bool weather_stale(void)
{
    if (!w.has || !w.at || now_s <= w.at) return false;
    return now_s - w.at > 3 * 3600;
}

static int kind_of(int code)
{
    if (code >= 200 && code < 300) return WX_STORM;
    if (code >= 300 && code < 400) return WX_DRIZZLE;
    if (code >= 500 && code < 600) return WX_RAIN;
    if (code >= 600 && code < 700) return WX_SNOW;
    if (code >= 700 && code < 800) return WX_FOG;
    if (code == 800) return WX_CLEAR;
    if (code == 801) return WX_FEW;
    if (code > 801 && code < 900) return WX_CLOUD;
    return WX_NONE;
}

int weather_kind(void) { return w.has ? kind_of(w.code) : WX_NONE; }

static int says_rain(const char *t)
{
    static const char *const w[] = {"rain", "Rain", "drizzle", "Drizzle", "thunder", "Thunder", "shower", "Shower",
                                     "дожд", "Дожд", "морось", "Морось", "ливень", "Ливень", "гроза", "Гроза"};
    unsigned i;
    if (!t || !t[0]) return 0;
    for (i = 0; i < sizeof w / sizeof w[0]; i++)
        if (strstr(t, w[i])) return 1;
    return 0;
}

bool weather_is_rain(void)
{
    int k;
    if (!w.has || weather_stale()) return false;
    k = kind_of(w.code);
    if (k == WX_SNOW) return false; /* 6xx: snow, not rain streaks */
    if (k == WX_STORM || k == WX_DRIZZLE || k == WX_RAIN) return true; /* 2xx, 3xx, 5xx */
    return says_rain(w.txt);
}

int weather_feel(void)
{
    int k;
    if (!w.has || weather_stale()) return FEEL_NONE;
    k = kind_of(w.code);
    if (w.temp_c <= 0 || k == WX_SNOW) return FEEL_FROST;
    if (w.temp_c >= 28) return FEEL_HOT;
    if (k == WX_RAIN || k == WX_DRIZZLE || k == WX_STORM) return FEEL_RAIN;
    if (k == WX_CLEAR) return FEEL_SUN;
    return FEEL_NONE;
}

static const char *field(const char *j, const char *key)
{
    char pat[24];
    const char *p;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    p = strstr(j, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p == ' ') p++;
    if (*p != ':') return NULL;
    while (*++p == ' ') {}
    return p;
}

static int num(const char *p, int *out)
{
    if (!p || *p == '"') return 0;
    *out = atoi(p);
    return 1;
}

/* 3.5 -> 35, so the wind can keep one decimal without a float printf */
static int num10(const char *p, int *out)
{
    int sign = 1, w = 0, f = 0, fd = 0;
    if (!p || *p == '"') return 0;
    if (*p == '-') sign = -1, p++;
    if (*p < '0' || *p > '9') return 0;
    while (*p >= '0' && *p <= '9') w = w * 10 + (*p++ - '0');
    if (*p == '.') {
        p++;
        if (*p >= '0' && *p <= '9') f = *p - '0', fd = 1;
    }
    *out = sign * (w * 10 + f);
    (void)fd;
    return 1;
}

static int to_c(int v) { return v >= 200 ? v - 273 : v; } /* Gadgetbridge sends Kelvin */

bool weather_apply(const char *json)
{
    int temp, code = 0, hum = -1, hi = 0, lo = 0, wind = 0, wdir = 0;
    if (!json || !strstr(json, "\"weather\"")) return false;
    if (!num(field(json, "temp"), &temp)) return false;
    num(field(json, "code"), &code);
    num(field(json, "hum"), &hum);
    num(field(json, "hi"), &hi);
    num(field(json, "lo"), &lo);
    num10(field(json, "wind"), &wind);
    num(field(json, "wdir"), &wdir);
    w.temp_c = (int16_t)to_c(temp);
    w.hi_c = (int16_t)(hi ? to_c(hi) : 0);
    w.lo_c = (int16_t)(lo ? to_c(lo) : 0);
    w.hum = (int16_t)hum;
    w.code = (int16_t)code;
    w.wind_x10 = (int16_t)wind;
    w.wdir = (int16_t)wdir;
    w.at = (int32_t)(now_s > 0 ? now_s : 0);
    gb_json_str(field(json, "loc"), w.loc, sizeof w.loc);
    gb_json_str(field(json, "txt"), w.txt, sizeof w.txt);
    w.has = 1;
    if (on_change) on_change();
    if (on_save) on_save();
    return true;
}

void weather_import(const void *p, int n)
{
    if (!p || n != (int)sizeof w) return;
    memcpy(&w, p, sizeof w);
    w.loc[sizeof w.loc - 1] = 0;
    w.txt[sizeof w.txt - 1] = 0;
    if (on_change) on_change();
}

int weather_export(void *dst, int cap)
{
    if (!dst || cap < (int)sizeof w) return 0;
    memcpy(dst, &w, sizeof w);
    return (int)sizeof w;
}

void weather_demo(int which)
{
    const char *j = NULL;
    int stale = which == 9;
    if (stale) which = 1;
    if (which == 1) j = "{\"t\":\"weather\",\"temp\":295,\"hum\":40,\"code\":800,\"txt\":\"clear\",\"wind\":2.0,\"wdir\":90,\"loc\":\"Almaty\",\"hi\":298,\"lo\":288}";
    else if (which == 4) /* the real Gadgetbridge shape: Kelvin, and Cyrillic as \\uXXXX */
        j = "{\"t\":\"weather\",\"temp\":267,\"hum\":91,\"code\":804,\"txt\":\"\\u041e\\u0431\\u043b\\u0430\\u0447\\u043d\\u043e\",\"wind\":4.6,\"wdir\":20,\"loc\":\"\\u041c\\u043e\\u0441\\u043a\\u0432\\u0430, \\u0420\\u043e\\u0441\\u0441\\u0438\\u044f\",\"hi\":268,\"lo\":264}";
    else if (which == 2) j = "{\"t\":\"weather\",\"temp\":281,\"hum\":90,\"code\":500,\"txt\":\"rain\",\"wind\":6.5,\"wdir\":200,\"loc\":\"Almaty\",\"hi\":284,\"lo\":278}";
    else if (which == 3) j = "{\"t\":\"weather\",\"temp\":265,\"hum\":70,\"code\":601,\"txt\":\"snow\",\"wind\":4.0,\"wdir\":20,\"loc\":\"Almaty\",\"hi\":268,\"lo\":260}";
    if (!j) return;
    weather_apply(j);
    if (stale) w.at = (int32_t)((now_s > 5 * 3600 ? now_s : 5 * 3600) - 4 * 3600);
    if (on_change) on_change();
}
