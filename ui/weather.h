/* Last Gadgetbridge weather report. Temperatures are degrees Celsius. No radio of our own. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum {
    WX_NONE = 0, WX_CLEAR, WX_FEW, WX_CLOUD, WX_DRIZZLE, WX_RAIN, WX_STORM, WX_SNOW, WX_FOG, WX_COUNT
};
enum { FEEL_NONE = 0, FEEL_SUN, FEEL_RAIN, FEEL_FROST, FEEL_HOT };

typedef struct {
    int16_t temp_c, hi_c, lo_c, hum, wind_x10, wdir, code;
    int32_t at; /* unix seconds when it arrived, 0 if empty */
    char loc[64];
    char txt[96];
    uint8_t has;
    uint8_t pad;
} weather_disk_t;

void weather_clock(int64_t unix_s);
bool weather_apply(const char *json); /* GB({"t":"weather",...}) body, temp in Kelvin */
bool weather_has(void);
bool weather_stale(void);             /* older than 3 hours */
int weather_kind(void);               /* WX_* */
int weather_feel(void);               /* FEEL_* , 0 when missing or stale */
bool weather_is_rain(void);           /* OWM 2xx/3xx/5xx or rain words; never snow, never stale */
const weather_disk_t *weather_get(void);
void weather_import(const void *p, int n);
int weather_export(void *dst, int cap);
void weather_on_save(void (*cb)(void));
void weather_demo(int which);         /* simulator: 1 sun, 2 rain, 3 frost, 9 stale sun */
void weather_changed(void);           /* screens refresh; the UI sets this */
void weather_on_change(void (*cb)(void));
