#include "snake.h"
#include "theme.h"
#include "voice.h"
#include <stdio.h>

#define CELL 22
#define OX ((466 - SNAKE_N * CELL) / 2)
#define OY 78

static struct {
    lv_obj_t *cell[SNAKE_N * SNAKE_N], *score, *pause;
    lv_timer_t *timer;
    int acc, every, paused, seed;
} ui;

static void paint(void)
{
    int i, x, y, fx, fy;
    for (y = 0; y < SNAKE_N; y++)
        for (x = 0; x < SNAKE_N; x++)
            lv_obj_set_style_bg_color(ui.cell[y * SNAKE_N + x], lv_color_hex(th->faint), 0);
    snake_food(&fx, &fy);
    lv_obj_set_style_bg_color(ui.cell[fy * SNAKE_N + fx], lv_color_hex(0xFF453A), 0);
    for (i = 0; i < snake_len(); i++) {
        snake_body(i, &x, &y);
        lv_obj_set_style_bg_color(ui.cell[y * SNAKE_N + x], lv_color_hex(i ? 0x34C759 : 0xFFFFFF), 0);
    }
}

static void status(void)
{
    char b[80];
    if (snake_dead()) snprintf(b, sizeof b, "конец  %d   рекорд %d", snake_score(), snake_best());
    else if (ui.paused) snprintf(b, sizeof b, "пауза  %d   рекорд %d", snake_score(), snake_best());
    else snprintf(b, sizeof b, "%d   рекорд %d", snake_score(), snake_best());
    lv_label_set_text(ui.score, th_label(b));
}

static void step(lv_timer_t *t)
{
    int r;
    (void)t;
    if (ui.paused || snake_dead()) return;
    ui.acc += 40;
    if (ui.acc < ui.every) return;
    ui.acc = 0;
    r = snake_tick();
    if (r == 1) ui.every = 260 - snake_score() * 14, ui.every = ui.every < 80 ? 80 : ui.every, voice_say(VOICE_TICK);
    if (r < 0) voice_say(VOICE_OH);
    paint(), status();
}

static void aim(int dir) { if (!ui.paused && !snake_dead()) snake_set_dir(dir); }

static void gesture(lv_event_t *e)
{
    lv_dir_t d;
    (void)e;
    d = lv_indev_get_gesture_dir(lv_indev_active());
    if (d == LV_DIR_RIGHT) aim(0);
    else if (d == LV_DIR_BOTTOM) aim(1);
    else if (d == LV_DIR_LEFT) aim(2);
    else if (d == LV_DIR_TOP) aim(3);
}

static void tap_grid(lv_event_t *e)
{
    lv_point_t p;
    int dx, dy;
    (void)e;
    lv_indev_get_point(lv_indev_active(), &p);
    dx = p.x - (OX + SNAKE_N * CELL / 2), dy = p.y - (OY + SNAKE_N * CELL / 2);
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx < 12 && dy < 12) return;
    lv_indev_get_point(lv_indev_active(), &p);
    dx = p.x - (OX + SNAKE_N * CELL / 2), dy = p.y - (OY + SNAKE_N * CELL / 2);
    if ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)) aim(dx > 0 ? 0 : 2);
    else aim(dy > 0 ? 1 : 3);
}

static void fresh(void)
{
    snake_reset((unsigned)++ui.seed);
    ui.paused = 0, ui.acc = 0, ui.every = 260;
    lv_label_set_text(lv_obj_get_child(ui.pause, 0), th_label("пауза"));
    paint(), status();
}

static void on_pause(lv_event_t *e)
{
    (void)e;
    if (snake_dead()) { fresh(); return; }
    ui.paused = !ui.paused;
    lv_label_set_text(lv_obj_get_child(ui.pause, 0), th_label(ui.paused ? "дальше" : "пауза"));
    status();
}

static void on_again(lv_event_t *e) { (void)e; fresh(); }

void snake_open(lv_obj_t *scr)
{
    int x, y;
    th_header(scr, "змейка", 28);
    ui.score = th_text_at(scr, th->small, th->text, "", -1, 58);
    for (y = 0; y < SNAKE_N; y++)
        for (x = 0; x < SNAKE_N; x++) {
            lv_obj_t *c = ui.cell[y * SNAKE_N + x] = lv_obj_create(scr);
            lv_obj_remove_style_all(c);
            lv_obj_set_size(c, CELL - 2, CELL - 2);
            lv_obj_set_pos(c, OX + x * CELL, OY + y * CELL);
            lv_obj_set_style_radius(c, 4, 0);
            lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
            lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(c, tap_grid, LV_EVENT_SHORT_CLICKED, NULL);
        }
    ui.pause = th_button_at(scr, 88, 340, 130, "пауза", false, on_pause);
    th_button_at(scr, 240, 340, 140, "заново", true, on_again);
    lv_obj_add_event_cb(scr, gesture, LV_EVENT_GESTURE, NULL);
    ui.seed = 1;
    fresh();
    ui.timer = lv_timer_create(step, 40, NULL);
}

void snake_close(void) { lv_timer_delete(ui.timer); }
