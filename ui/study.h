/* «Учёба»: the last menu app. A text or a small photo, kept by the host (flash on the board).
   The panel sends it over the link that is already there (USB or the debug Bluetooth service). */
#pragma once
#include "lvgl.h"
#include <stddef.h>
#include <stdint.h>

#define STUDY_IMG 233      /* photo edge; drawn 2× so it fills the 466 disc. 96 still accepted. */
#define STUDY_TEXT_MAX 3000

void study_open(lv_obj_t *scr);
void study_close(void);
void study_clear(void);
void study_text(const char *utf8, size_t n);                 /* a copy; n may omit the trailing 0 */
void study_image(const uint16_t *rgb565_le, int w, int h);   /* a copy, drawn twice as large, bilinear */
void study_caption(const char *s);                           /* "2/3" or "3/5 · 43%", empty hides it */
void study_on_swipe(void (*fn)(int dir));                    /* left = +1, right = -1; not the menu swipe */
