#include "study.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCR 466
LV_FONT_DECLARE(font_study_24) /* Onest 24, every theme: capitals and lowercase stay different */

/* the theme helper upper-cases labels; the note is written as the phone sent it */
static lv_obj_t *reading(lv_obj_t *parent, const char *text, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, &font_study_24, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, text);
    return l;
}

static uint16_t mix2(uint16_t a, uint16_t b)
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)((((ar + br) >> 1) << 11) | (((ag + bg) >> 1) << 5) | ((ab + bb) >> 1));
}

static uint16_t mix4(uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    int cr = c >> 11, cg = (c >> 5) & 63, cb = c & 31;
    int dr = d >> 11, dg = (d >> 5) & 63, db = d & 31;
    return (uint16_t)((((ar + br + cr + dr) >> 2) << 11) | (((ag + bg + cg + dg) >> 2) << 5) | ((ab + bb + cb + db) >> 2));
}

static struct {
    int kind; /* 0 nothing, 1 text, 2 photo */
    char *text;
    lv_draw_buf_t *img;
    lv_obj_t *scr;
    lv_obj_t *cap;
} st;

static char cap[48];
static void (*on_swipe)(int dir);

static void gesture(lv_event_t *e)
{
    lv_dir_t d;
    (void)e;
    if (!on_swipe) return;
    d = lv_indev_get_gesture_dir(lv_indev_active());
    if (d == LV_DIR_LEFT) on_swipe(1);
    else if (d == LV_DIR_RIGHT) on_swipe(-1);
}

static void paint_cap(lv_obj_t *scr)
{
    st.cap = reading(scr, cap[0] ? cap : " ", th->text);
    if (!cap[0]) lv_obj_add_flag(st.cap, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(st.cap, LV_ALIGN_BOTTOM_MID, 0, -36);
}

static void wipe(void)
{
    free(st.text), st.text = NULL;
    if (st.img) lv_draw_buf_destroy(st.img), st.img = NULL;
    st.kind = 0;
}

static void paint(lv_obj_t *scr)
{
    if (st.kind == 2 && st.img) {
        lv_obj_t *im = lv_image_create(scr);
        lv_image_set_src(im, st.img);
        lv_obj_center(im);
        th_header(scr, "учёба", 40); /* on top of a full-disc photo */
        paint_cap(scr);
        return;
    }
    th_header(scr, "учёба", 40);
    if (st.kind == 1 && st.text && st.text[0]) {
        /* 280 px stays inside the round glass from the title down to where the column ends */
        lv_obj_t *box = lv_obj_create(scr);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, 300, 300);
        lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 96);
        lv_obj_add_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_t *lab = reading(box, st.text, th->text);
        lv_obj_set_width(lab, 280);
        lv_label_set_long_mode(lab, LV_LABEL_LONG_WRAP);
        paint_cap(scr);
        return;
    }
    lv_obj_t *l = reading(scr, "Пришлите текст или фото\nиз панели на телефоне", th->dim);
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 10);
    paint_cap(scr);
}

static void redraw(void)
{
    if (!st.scr) return;
    lv_obj_clean(st.scr);
    paint(st.scr);
}

void study_clear(void)
{
    wipe();
    redraw();
}

void study_text(const char *utf8, size_t n)
{
    wipe();
    if (n > STUDY_TEXT_MAX) n = STUDY_TEXT_MAX;
    if (utf8 && n && (st.text = malloc(n + 1))) {
        memcpy(st.text, utf8, n);
        st.text[n] = 0;
        st.kind = 1;
    }
    redraw();
}

/* The board fills this buffer on the debug task and draws it on the other core. A same-sized
   alloc often returns the previous photo's address; without a write-back the other core paints that. */
__attribute__((weak)) void study_cache_flush(const void *p, size_t n) { (void)p; (void)n; }
void lv_image_cache_drop(const void *src);

void study_image(const uint16_t *rgb565_le, int w, int h)
{
    if (!rgb565_le || w < 1 || h < 1 || w > STUDY_IMG || h > STUDY_IMG) {
        wipe();
        redraw();
        return;
    }
    /* 233×233 ×2 = 466, the whole disc. A 96×96 note from an old panel stays 192 and centred.
       Same size: write into the buffer the widget already shows. Rebuilding it from a swipe
       deletes the pressed image (LVGL then waits for the finger to lift) and the next alloc
       is the same block, so the glass kept the previous photo. */
    int W = w * 2, H = h * 2;
    lv_color_format_t cf = lv_display_get_color_format(NULL);
    bool swap = cf == LV_COLOR_FORMAT_RGB565_SWAPPED;
    lv_color_format_t want = swap ? LV_COLOR_FORMAT_RGB565_SWAPPED : LV_COLOR_FORMAT_RGB565;
    int reuse = st.img && st.kind == 2 && (int)st.img->header.w == W && (int)st.img->header.h == H && st.img->header.cf == want;
    if (!reuse) {
        free(st.text), st.text = NULL;
        if (st.img) lv_image_cache_drop(st.img), lv_draw_buf_destroy(st.img), st.img = NULL;
        st.img = lv_draw_buf_create((uint32_t)W, (uint32_t)H, want, 0);
        if (!st.img) { st.kind = 0; redraw(); return; }
    }
    int stride = (int)st.img->header.stride / 2;
    uint16_t *dst = (uint16_t *)st.img->data;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sx = x >> 1, sy = y >> 1;
            uint16_t a = rgb565_le[sy * w + sx];
            uint16_t b = rgb565_le[sy * w + (sx + 1 < w ? sx + 1 : sx)];
            uint16_t c = rgb565_le[(sy + 1 < h ? sy + 1 : sy) * w + sx];
            uint16_t d = rgb565_le[(sy + 1 < h ? sy + 1 : sy) * w + (sx + 1 < w ? sx + 1 : sx)];
            uint16_t p = (x & 1) ? ((y & 1) ? mix4(a, b, c, d) : mix2(a, b)) : ((y & 1) ? mix2(a, c) : a);
            if (swap) p = (uint16_t)((p >> 8) | (p << 8));
            dst[y * stride + x] = p;
        }
    st.kind = 2;
    study_cache_flush(st.img->data, st.img->data_size);
    lv_image_cache_drop(st.img);
    if (reuse && st.scr) lv_obj_invalidate(st.scr);
    else redraw();
}

void study_caption(const char *s)
{
    snprintf(cap, sizeof cap, "%s", s ? s : "");
    if (!st.cap) return;
    lv_label_set_text(st.cap, cap[0] ? cap : " ");
    if (cap[0]) lv_obj_remove_flag(st.cap, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(st.cap, LV_OBJ_FLAG_HIDDEN);
}

void study_on_swipe(void (*fn)(int dir)) { on_swipe = fn; }

void study_open(lv_obj_t *scr)
{
    st.scr = scr;
    lv_obj_add_event_cb(scr, gesture, LV_EVENT_GESTURE, NULL);
    paint(scr);
}

void study_close(void) { st.scr = NULL; st.cap = NULL; }
