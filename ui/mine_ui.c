#include "mine.h"
#include "theme.h"
#include "voice.h"
#include <stdint.h>
#include <stdio.h>

#define CELL 34
#define OX ((466 - MINE_N * CELL) / 2)
#define OY 92
static const uint32_t NUMC[9] = {0, 0x5AC8FA, 0x34C759, 0xFF9F0A, 0xFF453A, 0xBF5AF2, 0x64D2FF, 0xFFD60A, 0xFFFFFF};

static struct {
    lv_obj_t *cell[MINE_N * MINE_N], *info;
    lv_timer_t *timer;
    int seed, held; /* held: this press was a flag, so the click must not open it */
} ui;

static void paint(void)
{
    int x, y;
    for (y = 0; y < MINE_N; y++)
        for (x = 0; x < MINE_N; x++) {
            lv_obj_t *c = ui.cell[y * MINE_N + x];
            lv_obj_t *lab = lv_obj_get_child(c, 0);
            int show = mine_open(x, y) || mine_over();
            uint32_t bg = mine_open(x, y) ? th->bg : th->panel;
            const char *t = "";
            uint32_t ink = th->text;
            if (mine_is_flag(x, y) && !mine_open(x, y)) t = "F", ink = 0xFFD60A;
            else if (show && mine_is_bomb(x, y)) t = "*", ink = 0xFF453A, bg = 0xFF453A, ink = 0xFFFFFF;
            else if (mine_open(x, y) && mine_number(x, y)) {
                static char dig[MINE_N * MINE_N][2];
                int n = mine_number(x, y);
                dig[y * MINE_N + x][0] = (char)('0' + n), dig[y * MINE_N + x][1] = 0;
                t = dig[y * MINE_N + x], ink = NUMC[n];
            }
            lv_obj_set_style_bg_color(c, lv_color_hex(bg), 0);
            lv_label_set_text(lab, t);
            lv_obj_set_style_text_color(lab, lv_color_hex(ink), 0);
        }
}

static void status(void)
{
    char b[96];
    if (mine_over() > 0) snprintf(b, sizeof b, "победа  %d с   рекорд %d", mine_time(), mine_best());
    else if (mine_over() < 0) snprintf(b, sizeof b, "мина  %d с", mine_time());
    else if (mine_best()) snprintf(b, sizeof b, "мины %d   %d с   рекорд %d", mine_left(), mine_time(), mine_best());
    else snprintf(b, sizeof b, "мины %d   %d с", mine_left(), mine_time());
    lv_label_set_text(ui.info, th_label(b));
}

static void tick(lv_timer_t *t)
{
    (void)t;
    mine_tick();
    status();
}

static void reveal(int x, int y)
{
    int r = mine_tap(x, y);
    if (r == 2) return;
    if (r < 0) voice_say(VOICE_OH);
    else if (r > 0) voice_say(VOICE_HAPPY);
    else voice_say(VOICE_TICK);
    paint(), status();
}

static void click(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (ui.held) { ui.held = 0; return; }
    reveal(i % MINE_N, i / MINE_N);
}

static void hold(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    ui.held = 1;
    if (mine_flag(i % MINE_N, i / MINE_N) >= 0) voice_say(VOICE_TICK), paint(), status();
}

static void again(lv_event_t *e)
{
    (void)e;
    mine_reset((unsigned)++ui.seed);
    paint(), status();
}

void mine_open_app(lv_obj_t *scr)
{
    int i;
    th_header(scr, "сапёр", 28);
    ui.info = th_text_at(scr, th->small, th->text, "", -1, 56);
    for (i = 0; i < MINE_N * MINE_N; i++) {
        lv_obj_t *c = ui.cell[i] = lv_obj_create(scr);
        lv_obj_t *lab;
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, CELL - 4, CELL - 4);
        lv_obj_set_pos(c, OX + (i % MINE_N) * CELL, OY + (i / MINE_N) * CELL);
        lv_obj_set_style_radius(c, 6, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lab = lv_label_create(c);
        lv_obj_set_style_text_font(lab, th->body, 0);
        lv_obj_center(lab);
        lv_obj_add_event_cb(c, click, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(c, hold, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)i);
    }
    th_button_at(scr, 143, 376, 180, "заново", true, again);
    ui.seed = 1;
    mine_reset(1);
    paint(), status();
    ui.timer = lv_timer_create(tick, 1000, NULL);
}

void mine_close_app(void) { lv_timer_delete(ui.timer); }
