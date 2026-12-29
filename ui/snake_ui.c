/* One canvas for the board. A widget per cell is a small malloc, and those stay in internal RAM
   on the board (anything under 2 KB does). A hundred of them emptied it and LVGL aborted. */
#include "snake.h"
#include "theme.h"
#include "voice.h"
#include <stdio.h>
void lv_image_cache_drop(const void *src);

#define CELL 22
#define GW (SNAKE_N * CELL)
#define GH (SNAKE_N * CELL)
#define OX ((466 - GW) / 2)
#define OY 78

static struct {
    lv_obj_t *board, *score, *pause;
    lv_draw_buf_t *buf;
    lv_timer_t *timer;
    int acc, every, paused, seed, alive;
} ui;

static uint16_t rgb(uint32_t hex) { return lv_color_to_u16(lv_color_hex(hex)); }

static void fill(int x0, int y0, int w, int h, uint16_t c)
{
    int x, y;
    if (!ui.buf) return;
    for (y = y0; y < y0 + h && y < GH; y++) {
        uint16_t *row;
        if (y < 0) continue;
        row = (uint16_t *)(ui.buf->data + (uint32_t)y * ui.buf->header.stride);
        for (x = x0; x < x0 + w && x < GW; x++)
            if (x >= 0) row[x] = c;
    }
}

static void paint(void)
{
    int i, x, y, fx, fy;
    uint16_t bg = rgb(th->faint), food = rgb(0xFF453A), body = rgb(0x34C759), head = rgb(0xFFFFFF);
    if (!ui.buf) return;
    fill(0, 0, GW, GH, rgb(th->bg));
    for (y = 0; y < SNAKE_N; y++)
        for (x = 0; x < SNAKE_N; x++) fill(x * CELL + 1, y * CELL + 1, CELL - 2, CELL - 2, bg);
    snake_food(&fx, &fy);
    fill(fx * CELL + 1, fy * CELL + 1, CELL - 2, CELL - 2, food);
    for (i = 0; i < snake_len(); i++) {
        snake_body(i, &x, &y);
        fill(x * CELL + 1, y * CELL + 1, CELL - 2, CELL - 2, i ? body : head);
    }
    lv_obj_invalidate(ui.board);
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
    if (!ui.alive || ui.paused || snake_dead()) return;
    ui.acc += 40;
    if (ui.acc < ui.every) return;
    ui.acc = 0;
    r = snake_tick();
    if (r == 1) ui.every = 260 - snake_score() * 14, ui.every = ui.every < 80 ? 80 : ui.every, voice_say(VOICE_TICK);
    if (r < 0) voice_say(VOICE_OH);
    paint(), status();
}

static void aim(int dir) { if (ui.alive && !ui.paused && !snake_dead()) snake_set_dir(dir); }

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
    lv_area_t a;
    int dx, dy;
    (void)e;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_get_coords(ui.board, &a);
    dx = p.x - (a.x1 + GW / 2), dy = p.y - (a.y1 + GH / 2);
    if ((dx < 0 ? -dx : dx) < 12 && (dy < 0 ? -dy : dy) < 12) return;
    if ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)) aim(dx > 0 ? 0 : 2);
    else aim(dy > 0 ? 1 : 3);
}

static void fresh(void)
{
    snake_reset((unsigned)++ui.seed);
    ui.paused = 0, ui.acc = 0, ui.every = 260;
    if (ui.pause) lv_label_set_text(lv_obj_get_child(ui.pause, 0), th_label("пауза"));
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

static lv_draw_buf_t *snake_grave; /* the screen can still be drawn for one frame after DELETE */

static void dropped(lv_event_t *e)
{
    (void)e;
    if (snake_grave) lv_image_cache_drop(snake_grave), lv_draw_buf_destroy(snake_grave);
    snake_grave = ui.buf;
    ui.buf = NULL, ui.board = NULL;
}

void snake_open(lv_obj_t *scr)
{
    if (!scr) return;
    ui.alive = 0;
    th_header(scr, "змейка", 28);
    ui.score = th_text_at(scr, th->small, th->text, "", -1, 58);
    ui.buf = lv_draw_buf_create(GW, GH, LV_COLOR_FORMAT_RGB565, 0);
    ui.board = ui.buf ? lv_canvas_create(scr) : NULL;
    if (ui.board) {
        lv_canvas_set_draw_buf(ui.board, ui.buf);
        lv_obj_set_pos(ui.board, OX, OY);
        lv_obj_add_flag(ui.board, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(ui.board, tap_grid, LV_EVENT_SHORT_CLICKED, NULL);
        lv_obj_add_event_cb(ui.board, dropped, LV_EVENT_DELETE, NULL);
    }
    ui.pause = th_button_at(scr, 88, 340, 130, "пауза", false, on_pause);
    th_button_at(scr, 240, 340, 140, "заново", true, on_again);
    lv_obj_add_event_cb(scr, gesture, LV_EVENT_GESTURE, NULL);
    ui.seed = 1;
    fresh();
    ui.alive = 1;
    ui.timer = lv_timer_create(step, 40, NULL);
}

void snake_close(void)
{
    ui.alive = 0;
    if (ui.timer) lv_timer_delete(ui.timer);
    ui.timer = NULL;
}
