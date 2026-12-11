#include "weather.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lv_obj_t *card, *temp_l, *txt_l, *city_l, *meta_l, *hint, *icon;
static lv_draw_buf_t *ibuf;

void weather_paint_icon(lv_obj_t *c, int kind)
{
    int x, y;
    lv_color_t bg = lv_color_hex(0x000000);
    lv_canvas_fill_bg(c, bg, LV_OPA_TRANSP);
    for (y = 0; y < 22; y++)
        for (x = 0; x < 22; x++) {
            int dx = x - 11, dy = y - 11, ink = 0;
            uint32_t col = 0xFFFFFF;
            if (kind == WX_CLEAR && dx * dx + dy * dy < 80) ink = 1, col = 0xFFD60A;
            else if (kind == WX_FEW && (dx * dx + (dy + 2) * (dy + 2) < 28 || (dx - 6) * (dx - 6) + (dy + 4) * (dy + 4) < 10))
                ink = 1, col = dx > 4 ? 0xFFD60A : 0xC8C8C8;
            else if ((kind == WX_CLOUD || kind == WX_RAIN || kind == WX_DRIZZLE || kind == WX_STORM || kind == WX_SNOW) &&
                     (dx + 3) * (dx + 3) + (dy + 2) * (dy + 2) < 30)
                ink = 1, col = 0xD0D0D0;
            else if ((kind == WX_CLOUD || kind == WX_RAIN || kind == WX_DRIZZLE || kind == WX_STORM || kind == WX_SNOW) &&
                     (dx - 4) * (dx - 4) + (dy + 3) * (dy + 3) < 22)
                ink = 1, col = 0xB0B0B0;
            else if ((kind == WX_RAIN || kind == WX_DRIZZLE) && y > 12 && (x % 5) == 2 && ((y + (kind == WX_DRIZZLE ? 0 : x)) % 4) < 2)
                ink = 1, col = 0x5AC8FA;
            else if (kind == WX_STORM && abs(x - 12) + abs(y - 16) < 5 && x < 14) ink = 1, col = 0xFFD60A;
            else if (kind == WX_SNOW && ((dx * dx + dy * dy < 4) || (abs(dx) == 6 && abs(dy) < 2) || (abs(dy) == 6 && abs(dx) < 2)))
                ink = 1, col = 0xFFFFFF;
            else if (kind == WX_FOG && y > 4 && y < 18 && (y % 4) < 2) ink = 1, col = 0xAAAAAA;
            if (ink) lv_canvas_set_px(c, x, y, lv_color_hex(col), LV_OPA_COVER);
        }
}

static void city_fit(char *dst, int cap, const char *loc)
{
    const char *comma;
    if (!loc) loc = "";
    comma = strchr(loc, ',');
    if (comma && comma > loc && strlen(loc) > 16) snprintf(dst, cap, "%.*s", (int)(comma - loc), loc);
    else snprintf(dst, cap, "%s", loc);
}

static void two_lines(lv_obj_t *l, int w)
{
    LV_FONT_DECLARE(font_study_24);
    lv_obj_set_width(l, w);
    lv_obj_set_height(l, lv_font_get_line_height(&font_study_24) * 2 + 2);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}

static void refresh(void)
{
    const weather_disk_t *g;
    char b[16], city[64], m[120];
    int stale, kind;
    if (!card) return;
    g = weather_get();
    stale = weather_stale();
    kind = weather_has() ? weather_kind() : WX_NONE;
    if (icon) weather_paint_icon(icon, kind == WX_NONE ? WX_CLOUD : kind);
    lv_obj_set_style_opa(temp_l, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(txt_l, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(city_l, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(meta_l, LV_OPA_COVER, 0);
    if (icon) lv_obj_set_style_opa(icon, LV_OPA_COVER, 0);
    if (!weather_has()) {
        lv_label_set_text(temp_l, "");
        th_user(txt_l, "");
        th_user(city_l, "");
        lv_label_set_text(meta_l, "");
        lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 170);
        lv_obj_remove_flag(hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
    snprintf(b, sizeof b, "%d°", g->temp_c);
    lv_label_set_text(temp_l, b);
    th_user(txt_l, g->txt[0] ? g->txt : "погода");
    city_fit(city, sizeof city, g->loc);
    th_user(city_l, city);
    if (g->hi_c || g->lo_c)
        snprintf(m, sizeof m, "влажн. %d%%   ветер %d.%d\n%d° … %d°", g->hum < 0 ? 0 : g->hum,
                 g->wind_x10 / 10, abs(g->wind_x10 % 10), g->lo_c, g->hi_c);
    else
        snprintf(m, sizeof m, "влажн. %d%%   ветер %d.%d", g->hum < 0 ? 0 : g->hum, g->wind_x10 / 10, abs(g->wind_x10 % 10));
    lv_label_set_text(meta_l, th_label(m));
    if (stale) {
        lv_obj_set_style_opa(temp_l, LV_OPA_40, 0);
        lv_obj_set_style_opa(txt_l, LV_OPA_40, 0);
        lv_obj_set_style_opa(city_l, LV_OPA_40, 0);
        lv_obj_set_style_opa(meta_l, LV_OPA_40, 0);
        if (icon) lv_obj_set_style_opa(icon, LV_OPA_40, 0);
        lv_label_set_text(hint, th_label("данные старше 3 часов"));
        lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 340);
        lv_obj_remove_flag(hint, LV_OBJ_FLAG_HIDDEN);
    }
}

static void weather_buf_free(lv_event_t *e)
{
    lv_draw_buf_t *b = lv_event_get_user_data(e);
    if (b) lv_draw_buf_destroy(b);
    if (ibuf == b) ibuf = NULL;
}

void weather_open(lv_obj_t *scr)
{
    card = scr;
    th_header(scr, "погода", 36);
    ibuf = lv_draw_buf_create(22, 22, LV_COLOR_FORMAT_ARGB8888, 0);
    icon = NULL;
    if (ibuf) {
    icon = lv_canvas_create(scr);
    lv_obj_add_event_cb(icon, weather_buf_free, LV_EVENT_DELETE, ibuf);
    lv_canvas_set_draw_buf(icon, ibuf);
    lv_obj_set_style_bg_opa(icon, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(icon, 0, 0);
    lv_obj_set_style_shadow_width(icon, 0, 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, -78, 112);
    }
    temp_l = th_text_at(scr, th->body, th->text, "", -1, 112);
    txt_l = th_text_at(scr, th->body, th->text, "", -1, 168);
    two_lines(txt_l, 300);
    city_l = th_text_at(scr, th->body, th->text, "", -1, 228);
    two_lines(city_l, 280);
    lv_obj_set_height(city_l, lv_font_get_line_height(lv_obj_get_style_text_font(city_l, 0)));
    meta_l = th_text_at(scr, th->small, th->dim, "", -1, 268);
    hint = th_text_at(scr, th->small, th->dim, "Нет погоды. В Gadgetbridge включите источник, например Breezy Weather.", -1, 170);
    lv_obj_set_width(hint, 280);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    refresh();
}

void weather_close(void) { card = NULL; }

void weather_ui_refresh(void) { if (card) refresh(); }
