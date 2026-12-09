#include "study.h"
#include "theme.h"
#include <stdlib.h>
#include <string.h>

#define SCR 466

static struct {
    int kind; /* 0 nothing, 1 text, 2 photo */
    char *text;
    lv_draw_buf_t *img;
    lv_obj_t *scr;
} st;

static void wipe(void)
{
    free(st.text), st.text = NULL;
    if (st.img) lv_draw_buf_destroy(st.img), st.img = NULL;
    st.kind = 0;
}

static void paint(lv_obj_t *scr)
{
    th_header(scr, "учёба", 40);
    if (st.kind == 2 && st.img) {
        lv_obj_t *im = lv_image_create(scr);
        lv_image_set_src(im, st.img);
        lv_obj_center(im);
        return;
    }
    if (st.kind == 1 && st.text && st.text[0]) {
        lv_obj_t *box = lv_obj_create(scr);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, 400, 330);
        lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 88);
        lv_obj_add_flag(box, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_t *lab = th_text(box, th->small, th->text, st.text);
        lv_obj_set_width(lab, 380);
        lv_label_set_long_mode(lab, LV_LABEL_LONG_WRAP);
        return;
    }
    lv_obj_t *l = th_text(scr, th->small, th->dim, "Пришлите текст или фото\nиз панели на телефоне");
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 10);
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

void study_image(const uint16_t *rgb565_le, int w, int h)
{
    wipe();
    if (!rgb565_le || w < 1 || h < 1 || w > STUDY_IMG || h > STUDY_IMG) return;
    /* two screen pixels per photo pixel, so a 96 px picture reads on the 466 disc without a live scale */
    int W = w * 2, H = h * 2;
    lv_color_format_t cf = lv_display_get_color_format(NULL);
    bool swap = cf == LV_COLOR_FORMAT_RGB565_SWAPPED;
    st.img = lv_draw_buf_create((uint32_t)W, (uint32_t)H, swap ? LV_COLOR_FORMAT_RGB565_SWAPPED : LV_COLOR_FORMAT_RGB565, 0);
    if (!st.img) return;
    int stride = (int)st.img->header.stride / 2;
    uint16_t *dst = (uint16_t *)st.img->data;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint16_t p = rgb565_le[(y / 2) * w + x / 2];
            if (swap) p = (uint16_t)((p >> 8) | (p << 8));
            dst[y * stride + x] = p;
        }
    st.kind = 2;
    redraw();
}

void study_open(lv_obj_t *scr)
{
    st.scr = scr;
    paint(scr);
}

void study_close(void) { st.scr = NULL; }
