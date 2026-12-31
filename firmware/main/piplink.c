/* The companion protocol on the Nordic UART link. Gadgetbridge lines stay in ble.c. */
#include "board.h"
#include "pipproto.h"
#include "pip.h"
#include "shell.h"
#include "theme.h"
#include "phone.h"
#include "profile.h"
#include "voice.h"
#include "charge.h"
#include "snake.h"
#include "mine.h"
#include "tetris.h"
#include "weather.h"
#include "crash.h"
#include "talk.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

static void fill(pip_dev_t *d)
{
    pip_info_t in;
    bool ch = false;
    const esp_app_desc_t *app = esp_app_get_description();
    pip_dev_init(d);
    pip_get_info(&in);
    /* bright is filled after the display level, below */
    d->power = pip_power_after();
    d->theme = theme_index();
    d->menu = shell_menu_pick();
    if (d->menu < 0) d->menu = shell_menu_style();
    d->eco = pip_eco_on();
    d->chime = charge_enabled();
    d->privacy = phone_privacy();
    d->vol = (int)(voice_volume() * 100.0f + 0.5f);
    d->mute = voice_muted() ? 1 : 0;
    d->steps = in.steps;
    d->up = (int)(esp_timer_get_time() / 1000000);
    d->bright = settings_brightness(); /* the knob; the event reports the dimmed panel */
    d->click = shell_click();
    d->pttsnd = voice_ptt_sound() ? 1 : 0;
    d->snake = snake_best();
    d->mine = mine_best();
    d->tetris = tetris_best();
    d->maze = app_maze_level();
    d->bat = shell_battery_level(&ch);
    d->chg = ch ? 1 : 0;
    d->heap = (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    snprintf(d->mood, sizeof d->mood, "%s", in.mood ? in.mood : "");
    snprintf(d->react, sizeof d->react, "%s", in.reaction ? in.reaction : "");
    memset(d->fw, 0, sizeof d->fw);
    if (app && app->version[0]) memcpy(d->fw, app->version, sizeof d->fw - 1);
    else memcpy(d->fw, "1.8.2", 5);
    memset(d->crash, 0, sizeof d->crash);
    if (pip_crash_text()) memcpy(d->crash, pip_crash_text(), sizeof d->crash - 1);
    if (weather_has() && weather_get() && weather_get()->loc[0]) {
        memset(d->loc, 0, sizeof d->loc);
        memcpy(d->loc, weather_get()->loc, sizeof d->loc - 1);
    }
}

static void push(const pip_dev_t *d)
{
    /* RAM only. Theme and menu rebuild LVGL, and shell_choose_menu used to call settings_save:
       nvs_commit held the UI lock for seconds, and the delayed nvslag commit never got a quiet gap. */
    settings_bright(d->bright);
    pip_power(d->power);
    pip_eco(d->eco);
    charge_set_enabled(d->chime);
    phone_set_privacy(d->privacy);
    voice_set_volume(d->vol / 100.0f);
    voice_set_mute(d->mute);
    shell_set_click(d->click);
    voice_set_ptt_sound(d->pttsnd);
    settings_ui_later(d->theme, d->menu);
    settings_save_later();
}

static void send_state(const pip_dev_t *d)
{
    char buf[900];
    int n = pip_dev_json(d, buf, sizeof buf - 2);
    if (n < 0 || n >= (int)sizeof buf - 2) return;
    buf[n++] = '\n';
    buf[n] = 0;
    ble_nus_send(buf);
}

static void ack(const char *op, int ok)
{
    char buf[80];
    snprintf(buf, sizeof buf, "{\"v\":1,\"t\":\"ack\",\"op\":\"%s\",\"ok\":%d}\n", op, ok);
    ble_nus_send(buf);
}

void piplink_line(const char *line)
{
    pip_cmd_t c;
    pip_dev_t d;
    int64_t t0 = esp_timer_get_time();
    int pr = pipproto_parse(line, &c);
    if (pr == 0) return;
    if (pr < 0) { ack("?", 0); return; }
    if (!strcmp(c.op, "set") || !strcmp(c.op, "reset")) {
        /* No LVGL lock: brightness and the other knobs are RAM. The glass catches up on the LVGL task. */
        fill(&d);
        if (!pip_dev_apply(&d, &c)) { ack(c.op, 0); return; }
        push(&d);
        ESP_LOGI("p1", "applied %s in %u us", c.op, (unsigned)(esp_timer_get_time() - t0));
        ack(c.op, 1);
        return;
    }
    int64_t lock_at = esp_timer_get_time();
    ui_lock();
    ESP_LOGI("p1", "lock %s in %u us", c.op, (unsigned)(esp_timer_get_time() - lock_at));
    fill(&d);
    if (!pip_dev_apply(&d, &c)) { ui_unlock(); ack(c.op, 0); return; }
    if (!strcmp(c.op, "find")) {
        /* pip_wake only clears the dark flag. The panel task wakes the glass later, outside this lock. */
        pip_wake();
        voice_find_start();
        pip_react(PIP_SHOCKED, 3.5f, "found");
        board_find_flash();
        ESP_LOGI("p1", "find");
        ESP_LOGI("p1", "find beep n=3 vol=92 mute=%d saved=%d", voice_muted() ? 1 : 0, (int)(voice_volume() * 100.0f + 0.5f));
    }
    else if (!strcmp(c.op, "pet")) pip_meet();
    else if (!strcmp(c.op, "open") && c.id[0]) shell_open(c.id);
    else if (!strcmp(c.op, "weather")) {
        char body[240];
        snprintf(body, sizeof body,
                 "{\"t\":\"weather\",\"temp\":%d,\"hum\":%d,\"code\":%d,\"txt\":\"%s\",\"wind\":1,\"wdir\":0,\"loc\":\"%s\",\"hi\":%d,\"lo\":%d}",
                 c.temp_k, c.hum, c.code, c.txt, c.loc, c.hi_k, c.lo_k);
        weather_apply(body);
        ESP_LOGI("p1", "weather received %s %d", c.loc[0] ? c.loc : "-", c.temp_k >= 200 ? c.temp_k - 273 : c.temp_k);
    } else if (!strcmp(c.op, "time") && c.unix_s > 1600000000) {
        struct timeval tv = {.tv_sec = c.unix_s};
        settimeofday(&tv, NULL);
        tz_min = c.tz;
    } else if (!strcmp(c.op, "notify")) {
        time_t now = time(NULL);
        struct tm tm;
        gmtime_r(&now, &tm);
        phone_note(1, c.app[0] ? c.app : "телефон", c.title, c.body, tm.tm_hour, tm.tm_min, false);
    } else if (!strcmp(c.op, "ptt")) {
        talk_phone_hold(c.on != 0);
    } else if (!strcmp(c.op, "say")) {
        talk_reply(c.mood, c.gest);
    } else if (!strcmp(c.op, "oops")) {
        talk_fail();
    } else if (!strcmp(c.op, "remind")) {
        pip_wake();
        voice_say_why(VOICE_BEEP, "remind");
        pip_react(PIP_CURIOUS, 4.0f, "remind");
        ESP_LOGI("p1", "remind");
    } else if (!strcmp(c.op, "sleep")) {
        pip_react(PIP_SLEEPY, 8.0f, "story");
        ESP_LOGI("p1", "sleep");
    } else if (!strcmp(c.op, "link") && c.link >= 0 && c.link < PROFILE_LINKS) {
        snprintf(profile.link[c.link].url, sizeof profile.link[c.link].url, "%s", c.url);
        if (!profile.link[c.link].service[0]) snprintf(profile.link[c.link].service, sizeof profile.link[c.link].service, "ссылка");
        profile_changed();
    }
    fill(&d);
    ui_unlock();
    if (strcmp(c.op, "find") && strcmp(c.op, "remind") && strcmp(c.op, "sleep"))
        ESP_LOGI("p1", "applied %s in %u us", c.op, (unsigned)(esp_timer_get_time() - t0));
    ack(c.op, 1);
    if (!strcmp(c.op, "get_state")) send_state(&d);
}

static char note_mood[24], sent_mood[24];
static int note_bat = -2, note_chg, sent_bat = -2, sent_chg = -1;
static int sent_vol = -1, sent_bri = -1, sent_mute = -1;

void piplink_note(const char *mood, const char *react, int bat, int chg)
{
    (void)react;
    if (!mood) mood = "";
    snprintf(note_mood, sizeof note_mood, "%s", mood);
    note_bat = bat;
    note_chg = chg;
}

void piplink_flush(void)
{
    char buf[160];
    if (strcmp(note_mood, sent_mood)) {
        snprintf(sent_mood, sizeof sent_mood, "%s", note_mood);
        snprintf(buf, sizeof buf, "{\"v\":1,\"t\":\"event\",\"kind\":\"mood\",\"mood\":\"%s\"}\n", sent_mood);
        ble_nus_send(buf);
    }
    if (note_bat != sent_bat || note_chg != sent_chg) {
        sent_bat = note_bat;
        sent_chg = note_chg;
        snprintf(buf, sizeof buf, "{\"v\":1,\"t\":\"event\",\"kind\":\"bat\",\"bat\":%d,\"chg\":%d}\n", sent_bat, sent_chg);
        ble_nus_send(buf);
    }
    {
        int vol = (int)(voice_volume() * 100.0f + 0.5f);
        int bri = settings_brightness() * pip_display_level() / 100;
        int mute = voice_muted() ? 1 : 0;
        if (vol != sent_vol || bri != sent_bri || mute != sent_mute) {
            sent_vol = vol;
            sent_bri = bri;
            sent_mute = mute;
            snprintf(buf, sizeof buf, "{\"v\":1,\"t\":\"event\",\"kind\":\"levels\",\"vol\":%d,\"bri\":%d,\"mute\":%d}\n", vol, bri, mute);
            ble_nus_send(buf);
            ESP_LOGI("p1", "event vol %d bri %d mute %d", vol, bri, mute);
        }
    }
}
