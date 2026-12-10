/* The weather chip on Pip's face, bottom left. The mood mark that used to sit bottom right is gone. */
#include "weather.h"
#include "pip.h"
#include "theme.h"
#include <stdio.h>
#include <string.h>

extern void weather_paint_icon(lv_obj_t *c, int kind);
extern void weather_ui_refresh(void);

static lv_obj_t *wx, *wx_icon, *wx_temp;
static lv_draw_buf_t *ibuf;
static int shown_kind = -1, shown_feel = -2;

void hud_create(lv_obj_t *parent)
{
    wx = lv_obj_create(parent);
    lv_obj_remove_style_all(wx);
    lv_obj_set_size(wx, 96, 28);
    lv_obj_align(wx, LV_ALIGN_BOTTOM_LEFT, 70, -78); /* inside the glass, clear of the eyes */
    lv_obj_remove_flag(wx, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(wx, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wx, 0, 0);
    lv_obj_set_style_shadow_width(wx, 0, 0);
    /* ARGB so the unpainted pixels stay transparent. RGB565 stored that "clear" as opaque black. */
    ibuf = lv_draw_buf_create(22, 22, LV_COLOR_FORMAT_ARGB8888, 0);
    wx_icon = lv_canvas_create(wx);
    lv_canvas_set_draw_buf(wx_icon, ibuf);
    lv_obj_set_style_bg_opa(wx_icon, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wx_icon, 0, 0);
    lv_obj_set_style_shadow_width(wx_icon, 0, 0);
    lv_obj_align(wx_icon, LV_ALIGN_LEFT_MID, 0, 0);
    wx_temp = lv_label_create(wx);
    lv_obj_set_style_text_font(wx_temp, th->small, 0);
    lv_obj_set_style_text_color(wx_temp, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(wx_temp, LV_ALIGN_LEFT_MID, 26, 0);
    lv_obj_add_flag(wx, LV_OBJ_FLAG_HIDDEN);
}

void hud_sync(int mood_id, float food)
{
    int kind = weather_has() ? weather_kind() : WX_NONE;
    int feel = weather_feel();
    char b[24];
    (void)mood_id;
    (void)food;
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
    shown_feel = feel;
    weather_ui_refresh();
}
