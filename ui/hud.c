/* Small chips on Pip's face: the weather, and one mood mark. Kept off the eyes. */
#include "weather.h"
#include "moods.h"
#include "pip.h"
#include "pet.h"
#include "theme.h"
#include <stdio.h>
#include <string.h>

extern void weather_paint_icon(lv_obj_t *c, int kind);
extern void weather_ui_refresh(void);

static lv_obj_t *wx, *wx_icon, *wx_temp, *mood;
static lv_obj_t *eye1, *eye2, *mouth;
static lv_draw_buf_t *ibuf;
static int shown_kind = -1, shown_mood = -1, shown_feel = -2;

static int mood_mark(int mood, float food)
{
    if (food >= 0 && food < 0.35f) return 4; /* hungry */
    switch (mood) {
    case PIP_HAPPY: case PIP_LOVE: case PIP_CONTENT: case PIP_CHEEKY: case PIP_SMUG: case PIP_YES: case PIP_COMFY: return 1;
    case PIP_SAD: case PIP_HURT: case PIP_DESPONDENT: case PIP_LONELY: case PIP_GLOOMY: return 2;
    case PIP_SLEEPY: case PIP_ASLEEP: case PIP_TIRED: case PIP_EXHAUSTED: return 3;
    case PIP_BORED: case PIP_DULL: return 5;
    default: return 0;
    }
}

static void paint_mood(int mark, int feel)
{
    uint32_t col = 0xFFFFFF;
    int smile = 1;
    if (feel == FEEL_FROST) mark = 6;
    else if (feel == FEEL_HOT) mark = 7;
    if (mark == shown_mood && feel == shown_feel) return;
    shown_mood = mark, shown_feel = feel;
    if (!mark) { lv_obj_add_flag(mood, LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_remove_flag(mood, LV_OBJ_FLAG_HIDDEN);
    if (mark == 2 || mark == 6) smile = 0;
    if (mark == 1) col = 0xFFD60A;
    else if (mark == 2) col = 0x5AC8FA;
    else if (mark == 3) col = 0xBF5AF2;
    else if (mark == 4) col = 0xFF9F0A;
    else if (mark == 5) col = 0x8E8E93;
    else if (mark == 6) col = 0x64D2FF;
    else if (mark == 7) col = 0xFF453A;
    lv_obj_set_style_bg_color(mood, lv_color_hex(col), 0);
    lv_obj_set_y(mouth, smile ? 12 : 8);
    (void)eye1, (void)eye2;
}

void hud_create(lv_obj_t *parent)
{
    wx = lv_obj_create(parent);
    lv_obj_remove_style_all(wx);
    lv_obj_set_size(wx, 96, 28);
    lv_obj_align(wx, LV_ALIGN_BOTTOM_LEFT, 70, -78); /* inside the glass, clear of the eyes */
    lv_obj_remove_flag(wx, LV_OBJ_FLAG_CLICKABLE);
    ibuf = lv_draw_buf_create(22, 22, LV_COLOR_FORMAT_RGB565, 0);
    wx_icon = lv_canvas_create(wx);
    lv_canvas_set_draw_buf(wx_icon, ibuf);
    lv_obj_align(wx_icon, LV_ALIGN_LEFT_MID, 0, 0);
    wx_temp = lv_label_create(wx);
    lv_obj_set_style_text_font(wx_temp, th->small, 0);
    lv_obj_set_style_text_color(wx_temp, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(wx_temp, LV_ALIGN_LEFT_MID, 26, 0);
    lv_obj_add_flag(wx, LV_OBJ_FLAG_HIDDEN);

    mood = lv_obj_create(parent);
    lv_obj_remove_style_all(mood);
    lv_obj_set_size(mood, 22, 22);
    lv_obj_set_style_radius(mood, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(mood, LV_OPA_COVER, 0);
    lv_obj_align(mood, LV_ALIGN_BOTTOM_RIGHT, -78, -78);
    lv_obj_remove_flag(mood, LV_OBJ_FLAG_CLICKABLE);
    eye1 = lv_obj_create(mood), eye2 = lv_obj_create(mood), mouth = lv_obj_create(mood);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *e = i ? eye2 : eye1;
        lv_obj_remove_style_all(e);
        lv_obj_set_size(e, 3, 3);
        lv_obj_set_style_radius(e, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(e, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(e, lv_color_hex(0x111111), 0);
        lv_obj_set_pos(e, 5 + i * 8, 6);
    }
    lv_obj_remove_style_all(mouth);
    lv_obj_set_size(mouth, 10, 2);
    lv_obj_set_style_radius(mouth, 1, 0);
    lv_obj_set_style_bg_opa(mouth, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(mouth, lv_color_hex(0x111111), 0);
    lv_obj_set_pos(mouth, 6, 12);
    lv_obj_add_flag(mood, LV_OBJ_FLAG_HIDDEN);
}

void hud_sync(int mood_id, float food)
{
    int kind = weather_has() ? weather_kind() : WX_NONE;
    int feel = weather_feel();
    int mark = mood_mark(mood_id, food);
    char b[24];
    if (feel != shown_feel && feel) {
        if (feel == FEEL_FROST) pip_react(PIP_AFRAID, 4.0f, "frost");
        else if (feel == FEEL_RAIN) pip_react(PIP_SAD, 4.0f, "rain");
        else if (feel == FEEL_SUN) pip_react(PIP_HAPPY, 3.0f, "sun");
        else if (feel == FEEL_HOT) pip_react(PIP_TIRED, 3.0f, "heat");
    }
    if (!weather_has()) lv_obj_add_flag(wx, LV_OBJ_FLAG_HIDDEN);
    else {
        lv_obj_remove_flag(wx, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_opa(wx, weather_stale() ? LV_OPA_40 : LV_OPA_COVER, 0);
        if (kind != shown_kind) weather_paint_icon(wx_icon, kind), shown_kind = kind;
        snprintf(b, sizeof b, "%d°", weather_get()->temp_c);
        if (strcmp(lv_label_get_text(wx_temp), b)) lv_label_set_text(wx_temp, b);
    }
    paint_mood(mark, feel);
    weather_ui_refresh();
}
