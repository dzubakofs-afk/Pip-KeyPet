/* Tetris board on one canvas. Only cells that changed are painted again. */
#include "tetris.h"
#include "theme.h"
#include "voice.h"
#include "shell.h"
#include <stdio.h>
void lv_image_cache_drop(const void *src);

#define CELL 16
#define GW (TETRIS_W * CELL)
#define GH (TETRIS_H * CELL)
#define OX ((466 - GW) / 2)
#define OY 96

static const uint32_t PAL[8] = {0, 0x5AC8FA, 0x0A84FF, 0xFF9F0A, 0xFFD60A, 0x30D158, 0xBF5AF2, 0xFF453A};

static struct {
    lv_obj_t *board, *score, *over, *next, *preview;
    lv_draw_buf_t *buf, *pv;
    lv_timer_t *timer;
    uint8_t shown[TETRIS_H][TETRIS_W];
    int acc, paused, alive, seed, drag_x, drag_y, moved;
    uint32_t press_at;
} ui;

static lv_draw_buf_t *tetris_grave;

static uint16_t rgb(uint32_t hex) { return lv_color_to_u16(lv_color_hex(hex)); }

static void cell_paint(int x, int y, int v)
{
    int px = x * CELL, py = y * CELL, yy, xx;
    uint16_t c = rgb(v ? PAL[v] : th->bg), edge = rgb(v ? 0xFFFFFF : th->faint);
    if (!ui.buf) return;
    for (yy = 0; yy < CELL; yy++) {
        uint16_t *row = (uint16_t *)(ui.buf->data + (uint32_t)(py + yy) * ui.buf->header.stride);
        for (xx = 0; xx < CELL; xx++)
            row[px + xx] = (yy == 0 || xx == 0) ? edge : c;
    }
    ui.shown[y][x] = (uint8_t)v;
}

static void paint(int all)
{
    int x, y, dirty = all;
    for (y = 0; y < TETRIS_H; y++)
        for (x = 0; x < TETRIS_W; x++) {
            int v = tetris_cell(x, y);
            if (all || ui.shown[y][x] != v) cell_paint(x, y, v), dirty = 1;
        }
    if (dirty && ui.board) lv_obj_invalidate(ui.board);
}

static void status(void)
{
    char b[96];
    if (tetris_dead()) snprintf(b, sizeof b, "конец  %d  линии %d  рекорд %d", tetris_score(), tetris_lines(), tetris_best());
    else if (ui.paused) snprintf(b, sizeof b, "пауза  %d  ур. %d  рекорд %d", tetris_score(), tetris_level(), tetris_best());
    else snprintf(b, sizeof b, "%d  линии %d  ур %d  рек %d",
                  tetris_score(), tetris_lines(), tetris_level(), tetris_best());
    if (ui.score) lv_label_set_text(ui.score, th_label(b));
    if (ui.over) lv_obj_set_flag(ui.over, LV_OBJ_FLAG_HIDDEN, !tetris_dead());
    if (ui.next) lv_label_set_text(ui.next, th_label("дальше"));
    if (ui.pv) {
        int x, y, yy, xx, v = tetris_next();
        uint16_t bg = rgb(th->bg), fg = rgb(PAL[v]);
        for (y = 0; y < 4; y++)
            for (x = 0; x < 4; x++)
                for (yy = 0; yy < 10; yy++) {
                    uint16_t *row = (uint16_t *)(ui.pv->data + (uint32_t)(y * 10 + yy) * ui.pv->header.stride);
                    for (xx = 0; xx < 10; xx++) row[x * 10 + xx] = tetris_next_cell(x, y) ? fg : bg;
                }
        if (ui.preview) lv_obj_invalidate(ui.preview);
    }
}

static int period(void)
{
    int ms = 800 - (tetris_level() - 1) * 70;
    return ms < 120 ? 120 : ms;
}

static void step(lv_timer_t *t)
{
    (void)t;
    if (!ui.alive || ui.paused || tetris_dead()) return;
    ui.acc += 40;
    if (ui.acc < period()) return;
    ui.acc = 0;
    if (tetris_tick() < 0) voice_say(VOICE_OH);
    paint(0), status();
}

static void tick_move(void) { if (shell_click()) voice_say(VOICE_TICK); }

static void fresh(void)
{
    tetris_reset((unsigned)++ui.seed);
    ui.paused = 0, ui.acc = 0;
    paint(1), status();
}

static void on_again(lv_event_t *e) { (void)e; fresh(); }

static void pointer(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    if (tetris_dead()) { if (code == LV_EVENT_RELEASED) fresh(); return; }
    if (ui.paused) return;
    if (code == LV_EVENT_PRESSED) {
        ui.drag_x = p.x, ui.drag_y = p.y, ui.moved = 0, ui.press_at = lv_tick_get();
        return;
    }
    if (code == LV_EVENT_PRESSING) {
        int dx = p.x - ui.drag_x;
        while (dx >= CELL) { if (tetris_move(1)) tick_move(); ui.drag_x += CELL, dx -= CELL, ui.moved = 1; paint(0); }
        while (dx <= -CELL) { if (tetris_move(-1)) tick_move(); ui.drag_x -= CELL, dx += CELL, ui.moved = 1; paint(0); }
        return;
    }
    if (code != LV_EVENT_RELEASED) return;
    {
        int dx = p.x - ui.drag_x, dy = p.y - ui.drag_y;
        uint32_t held = lv_tick_elaps(ui.press_at);
        if (dy > 70 && dy > (dx < 0 ? -dx : dx)) {
            if (held < 280 && dy > 110) tetris_hard();
            else tetris_soft();
            ui.moved = 1;
            paint(0), status();
        } else if (!ui.moved && (dx < 0 ? -dx : dx) < 14 && (dy < 0 ? -dy : dy) < 14) {
            if (tetris_rotate()) tick_move();
            paint(0);
        }
    }
}

static void dropped(lv_event_t *e)
{
    (void)e;
    if (tetris_grave) lv_image_cache_drop(tetris_grave), lv_draw_buf_destroy(tetris_grave);
    tetris_grave = ui.buf;
    ui.buf = NULL, ui.board = NULL;
}

void tetris_open(lv_obj_t *scr)
{
    if (!scr) return;
    ui.alive = 0;
    th_header(scr, "тетрис", 28);
    ui.score = th_text_at(scr, th->small, th->text, "", -1, 56);
    ui.next = th_text_at(scr, th->small, th->dim, "дальше", 318, 108);
    ui.pv = lv_draw_buf_create(40, 40, LV_COLOR_FORMAT_RGB565, 0);
    ui.preview = ui.pv ? lv_canvas_create(scr) : NULL;
    if (ui.preview) lv_canvas_set_draw_buf(ui.preview, ui.pv), lv_obj_set_pos(ui.preview, 326, 136);
    ui.buf = lv_draw_buf_create(GW, GH, LV_COLOR_FORMAT_RGB565, 0);
    ui.board = ui.buf ? lv_canvas_create(scr) : NULL;
    if (ui.board) {
        lv_canvas_set_draw_buf(ui.board, ui.buf);
        lv_obj_set_pos(ui.board, OX, OY);
        lv_obj_add_flag(ui.board, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(ui.board, pointer, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(ui.board, pointer, LV_EVENT_PRESSING, NULL);
        lv_obj_add_event_cb(ui.board, pointer, LV_EVENT_RELEASED, NULL);
        lv_obj_add_event_cb(ui.board, dropped, LV_EVENT_DELETE, NULL);
    }
    ui.over = th_button_at(scr, 153, 420, 160, "заново", true, on_again);
    ui.seed = 1;
    fresh();
    ui.alive = 1;
    ui.timer = lv_timer_create(step, 40, NULL);
}

void tetris_close(void)
{
    ui.alive = 0;
    if (ui.timer) lv_timer_delete(ui.timer);
    ui.timer = NULL;
    if (ui.pv) lv_image_cache_drop(ui.pv), lv_draw_buf_destroy(ui.pv), ui.pv = NULL, ui.preview = NULL;
}

bool tetris_button(int id)
{
    if (id != 0) return false; /* bottom leaves */
    if (tetris_dead()) { fresh(); return true; }
    ui.paused = !ui.paused;
    status();
    return true;
}
