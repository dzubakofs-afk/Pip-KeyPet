/* One canvas, same reason as the snake: a label on every cell is a small internal-RAM allocation. */
#include "mine.h"
#include "theme.h"
#include "voice.h"
#include <stdint.h>
#include <stdio.h>
void lv_image_cache_drop(const void *src);

#define CELL 34
#define GW (MINE_N * CELL)
#define GH (MINE_N * CELL)
#define OX ((466 - GW) / 2)
#define OY 92
static const uint32_t NUMC[9] = {0, 0x5AC8FA, 0x34C759, 0xFF9F0A, 0xFF453A, 0xBF5AF2, 0x64D2FF, 0xFFD60A, 0xFFFFFF};
/* 3×5 glyphs, bits 2..0 left to right */
static const uint8_t GLY[11][5] = {
    {0},
    {0x2, 0x6, 0x2, 0x2, 0x7},
    {0x7, 0x1, 0x7, 0x4, 0x7},
    {0x7, 0x1, 0x7, 0x1, 0x7},
    {0x5, 0x5, 0x7, 0x1, 0x1},
    {0x7, 0x4, 0x7, 0x1, 0x7},
    {0x7, 0x4, 0x7, 0x5, 0x7},
    {0x7, 0x1, 0x1, 0x1, 0x1},
    {0x7, 0x5, 0x7, 0x5, 0x7},
    {0x7, 0x5, 0x7, 0x1, 0x1}, /* 9 unused */
    {0x5, 0x7, 0x7, 0x7, 0x5}, /* flag */
};

static struct {
    lv_obj_t *board, *info;
    lv_draw_buf_t *buf;
    lv_timer_t *timer;
    int seed, held, alive;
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

static void glyph(int x0, int y0, int g, uint16_t c)
{
    int y, x;
    const uint8_t *rows = GLY[g];
    for (y = 0; y < 5; y++)
        for (x = 0; x < 3; x++)
            if (rows[y] & (4 >> x)) fill(x0 + x * 3, y0 + y * 3, 3, 3, c);
}

static void paint(void)
{
    int x, y;
    if (!ui.buf) return;
    fill(0, 0, GW, GH, rgb(th->bg));
    for (y = 0; y < MINE_N; y++)
        for (x = 0; x < MINE_N; x++) {
            int show = mine_open(x, y) || mine_over();
            uint32_t bg = mine_open(x, y) ? th->bg : th->panel;
            int ox = x * CELL + 2, oy = y * CELL + 2;
            fill(ox, oy, CELL - 4, CELL - 4, rgb(bg));
            if (mine_is_flag(x, y) && !mine_open(x, y)) glyph(ox + 8, oy + 6, 10, rgb(0xFFD60A));
            else if (show && mine_is_bomb(x, y)) {
                fill(ox, oy, CELL - 4, CELL - 4, rgb(0xFF453A));
                glyph(ox + 8, oy + 6, 10, rgb(0xFFFFFF));
            } else if (mine_open(x, y) && mine_number(x, y)) {
                int n = mine_number(x, y);
                glyph(ox + 8, oy + 6, n, rgb(NUMC[n]));
            }
        }
    lv_obj_invalidate(ui.board);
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
    if (!ui.alive) return;
    mine_tick();
    status();
}

static int cell_of(lv_event_t *e, int *x, int *y)
{
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_get_coords(lv_event_get_target(e), &a);
    *x = (p.x - a.x1) / CELL;
    *y = (p.y - a.y1) / CELL;
    return *x >= 0 && *y >= 0 && *x < MINE_N && *y < MINE_N;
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
    int x, y;
    if (ui.held) { ui.held = 0; return; }
    if (cell_of(e, &x, &y)) reveal(x, y);
}

static void hold(lv_event_t *e)
{
    int x, y;
    ui.held = 1;
    if (cell_of(e, &x, &y) && mine_flag(x, y) >= 0) voice_say(VOICE_TICK), paint(), status();
}

static void again(lv_event_t *e)
{
    (void)e;
    mine_reset((unsigned)++ui.seed);
    paint(), status();
}

static lv_draw_buf_t *mine_grave; /* the screen can still be drawn for one frame after DELETE */

static void dropped(lv_event_t *e)
{
    (void)e;
    if (mine_grave) lv_image_cache_drop(mine_grave), lv_draw_buf_destroy(mine_grave);
    mine_grave = ui.buf;
    ui.buf = NULL, ui.board = NULL;
}

void mine_open_app(lv_obj_t *scr)
{
    if (!scr) return;
    ui.alive = 0;
    th_header(scr, "сапёр", 28);
    ui.info = th_text_at(scr, th->small, th->text, "", -1, 56);
    ui.buf = lv_draw_buf_create(GW, GH, LV_COLOR_FORMAT_RGB565, 0);
    ui.board = ui.buf ? lv_canvas_create(scr) : NULL;
    if (ui.board) {
        lv_canvas_set_draw_buf(ui.board, ui.buf);
        lv_obj_set_pos(ui.board, OX, OY);
        lv_obj_add_flag(ui.board, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(ui.board, click, LV_EVENT_SHORT_CLICKED, NULL);
        lv_obj_add_event_cb(ui.board, hold, LV_EVENT_LONG_PRESSED, NULL);
        lv_obj_add_event_cb(ui.board, dropped, LV_EVENT_DELETE, NULL);
    }
    th_button_at(scr, 143, 376, 180, "заново", true, again);
    ui.seed = 1;
    mine_reset(1);
    paint(), status();
    ui.alive = 1;
    ui.timer = lv_timer_create(tick, 1000, NULL);
}

void mine_close_app(void)
{
    ui.alive = 0;
    if (ui.timer) lv_timer_delete(ui.timer);
    ui.timer = NULL;
}
