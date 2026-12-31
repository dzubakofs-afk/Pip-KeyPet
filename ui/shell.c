#include "shell.h"
#include "charge.h"
#include "ring.h"
#include "weather.h"
#include "doodle.h"
#include "phone.h"
#include "pip.h"
#include "theme.h"
#include "voice.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SCR 466
#define ICON 150           /* icon sprite size */
#define CAR_SPACING 150.0f /* carousel: px between icon centres */
#define CAR_Y 196          /* carousel: centre of the middle icon */
#define HEX_SPACING 128.0f /* honeycomb: px between neighbours */
#define HEX_ICON 118.0f    /* honeycomb: icon size in the middle */
#define HEX_R 205.0f       /* honeycomb: icons shrink from here outward */
#define ROW 76.0f          /* list: px between rows: a fingertip each */
#define LENS_X 80          /* list: the focus plate, rows read through it */
#define BAT_BODY_W 84      /* wide enough for "100" in font_bat_18, still inside the round top */
#define BAT_BODY_H 40
#define BAT_BORDER 2
#define BAT_PAD 3
#define BAT_INNER_W (BAT_BODY_W - 2 * BAT_BORDER - 2 * BAT_PAD)
LV_FONT_DECLARE(font_bat_18)
#define LENS_W 320
#define LENS_H 56

static struct {
    lv_obj_t *pip_scr, *menu_scr, *app_scr, *name, *hint;
    lv_obj_t *icons[32], *rows[32], *marker, *stat[1]; /* weather cell in the honeycomb */
    lv_obj_t *bat, *bat_body, *bat_fill, *bat_nub, *bat_pct, *bat_bolt; /* charge at the top of the menu */
    bool updating;            /* shell_updating(): the screen stays lit until the reset */
    lv_obj_t *lens, *lens_rows[32], *lens_cursor, *chrome, *head, *scroll; /* the list's plate; the terminal's header and scroll cells */
    th_cell_t scroll_cells[32];
    int tick_row; /* tick_row: the wheel clicks each time a new row reaches the middle */
    lv_draw_buf_t *sprites[ICON_COUNT];
    int open;  /* app index, -1 = none */
    int style; /* MENU_* */
    /* carousel */
    float pos, drag_from, anim_from, anim_to;
    /* honeycomb */
    float hx[32], hy[32], pan_x, pan_y, vx, vy, min_x, max_x, min_y, max_y;
    lv_timer_t *glide;
    uint32_t last_empty_tap;
    /* input */
    lv_point_t press, last;
    uint32_t press_tick, last_tick;
    int64_t now;
    int tz;
    /* the list shows apps lo..lo+n-1: the menu, or a group (the games) in place of it */
    int lo, n;
    const char *group;
    float saved_pos; /* where the menu was before the group */
} sh = {.open = -1, .style = MENU_HONEYCOMB};

static bool icons_stale = true;
static bool hex_dirty = true;
static lv_draw_buf_t *own_disc[32]; /* a second app sharing an icon but not its colour */
static uint32_t app_col(int i) { return apps[i].color ? apps[i].color : th->accent; }
static lv_draw_buf_t *sprite_of(int icon)
{
    if (icon < 0 || icon >= ICON_COUNT) return NULL;
    if (!sh.sprites[icon]) {
        sh.sprites[icon] = lv_draw_buf_create(ICON, ICON, LV_COLOR_FORMAT_RGB565A8, 0);
        LV_ASSERT_MALLOC(sh.sprites[icon]);
    }
    return sh.sprites[icon];
}
static lv_draw_buf_t *disc_full(int i) { return own_disc[i] ? own_disc[i] : sprite_of(apps[i].icon); }
static void icons_build(void) /* baked discs: slow, so only when a screen that shows them is opened */
{
    int i, j;
    if (!icons_stale) return;
    icons_stale = false;
    hex_dirty = true;
    for (i = 0; i < app_total && i < 32; i++) {
        uint32_t col = app_col(i);
        int clash = 0;
        lv_draw_buf_t *b;
        for (j = 0; j < i; j++)
            if (apps[j].icon == apps[i].icon && app_col(j) != col) clash = 1;
        if (clash) {
            if (!own_disc[i]) own_disc[i] = lv_draw_buf_create(ICON, ICON, LV_COLOR_FORMAT_RGB565A8, 0);
            b = own_disc[i];
        } else b = sprite_of(apps[i].icon);
        if (!b) continue;
        doodle_icon_565a8(apps[i].icon, col, 256, b->data, (int)b->header.stride, ICON);
        if (sh.icons[i]) lv_obj_invalidate(sh.icons[i]);
    }
}
lv_draw_buf_t *shell_icon(int icon)
{
    icons_build();
    return sh.sprites[icon];
}
int64_t shell_local_time(void) { return sh.now + (int64_t)sh.tz * 60; }

static struct { int pct; bool charging; } bat = {-1, false};
static void list_layout(void);
static void bat_chip_sync(void)
{
    if (!sh.bat) return;
    /* the chip is the only battery reading, on every menu style, including the ring */
    lv_obj_set_flag(sh.bat, LV_OBJ_FLAG_HIDDEN, bat.pct < 0);
}
static void bat_show(void)
{
    if (!sh.bat) return;
    if (bat.pct < 0) { bat_chip_sync(); return; }
    int pct = bat.pct > 100 ? 100 : bat.pct;
    uint32_t c = pct < 20 ? 0xFF453A : pct < 50 ? 0xFF9F0A : 0x34C759;
    lv_obj_set_width(sh.bat_fill, pct <= 0 ? 0 : 2 + (BAT_INNER_W - 2) * pct / 100);
    lv_obj_set_style_bg_color(sh.bat_fill, lv_color_hex(c), 0);
    char t[4];
    lv_snprintf(t, sizeof t, "%d", pct);
    lv_label_set_text(sh.bat_pct, t);
    /* three digits sit in the middle; the bolt keeps the right edge while charging */
    lv_obj_align(sh.bat_pct, LV_ALIGN_CENTER, bat.charging ? -7 : 0, 0);
    lv_obj_set_flag(sh.bat_bolt, LV_OBJ_FLAG_HIDDEN, !bat.charging);
    bat_chip_sync();
    if (!lv_obj_has_flag(sh.bat, LV_OBJ_FLAG_HIDDEN)) lv_obj_move_foreground(sh.bat);
    if (TH_TERMINAL && sh.style == MENU_LIST && sh.head) list_layout(); /* the header line names the same charge */
}
void shell_battery(int percent, bool charging)
{
    bool changed = percent != bat.pct || charging != bat.charging;
    bat.pct = percent, bat.charging = charging, pip_battery(percent, charging);
    charge_plugged(charging, (int64_t)sh.now * 1000);
    if (changed) bat_show();
}
int shell_battery_level(bool *charging)
{
    if (charging) *charging = bat.charging;
    return bat.pct;
}
const char *shell_battery_text(void)
{
    static char t[8];
    if (bat.pct < 0) return "--";
    lv_snprintf(t, sizeof t, "%d%%%s", bat.pct, bat.charging ? "+" : "");
    return t;
}
int shell_menu_style(void) { return sh.style; }

const char *shell_where(void)
{
    const char *over = phone_where(); /* a call, the pairing or a banner on top */
    if (over) return over;
    lv_obj_t *a = lv_screen_active();
    return a == sh.pip_scr ? "pip" : a == sh.menu_scr ? "menu" : sh.open >= 0 ? apps[sh.open].id : "?";
}

static void open_app(int i);
static int list_middle(void);
static void group_leave(void);

/* The list wheel's detent. Once per new item, and not faster than the click itself,
   so a spin does not restart the voice on every touch sample. Volume 0 (the mute) silences it. */
static int detent_ix = -1, click_on = 1;
static uint32_t detent_at;
void shell_set_click(int on) { click_on = on ? 1 : 0; }
int shell_click(void) { return click_on; }
static void menu_detent_arm(int index) { detent_ix = index; }
static void menu_detent(int index)
{
    if (index == detent_ix) return;
    detent_ix = index;
    if (lv_screen_active() != sh.menu_scr) return;
    if (detent_at && lv_tick_elaps(detent_at) < 45) return;
    detent_at = lv_tick_get();
    if (click_on) voice_say(VOICE_TICK);
}

/* ---------- carousel (the first menu, kept as an option) ---------- */

static float wrap(float d)
{
    int n = sh.n > 0 ? sh.n : 1;
    return d - n * roundf(d / n);
}
static int car_middle(void)
{
    int n = sh.n > 0 ? sh.n : 1;
    return ((int)roundf(sh.pos) % n + n) % n;
}
static void raise_bat(void); /* the charge chip stays above every disc */
static void lift_end(lv_obj_t **seq, float *key, int n); /* key ascending: small at the back; then the name, then the chip */

static void car_layout(void)
{
    int i;
    for (i = 0; i < app_total; i++) {
        lv_obj_t *img = sh.icons[i];
        int k, px, py;
        float d, ad;
        lv_draw_buf_t *src;
        if (!img) continue;
        k = i - sh.lo;
        if (k < 0 || k >= sh.n) { lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN); continue; }
        d = wrap((float)k - sh.pos), ad = fabsf(d);
        if (ad > 1.9f) { lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
        src = disc_full(i);
        if (lv_image_get_src(img) != src) {
            lv_image_set_src(img, src);
            lv_obj_set_size(img, ICON, ICON);
            lv_image_set_pivot(img, ICON / 2, ICON / 2);
            lv_obj_set_style_opa(img, LV_OPA_COVER, 0);
        }
        /* icons ride a gentle arc: the middle one high and big, the neighbours lower and smaller */
        px = (int)(SCR / 2 + d * CAR_SPACING - ICON / 2);
        py = (int)(CAR_Y + d * d * 26 - ICON / 2);
        if (lv_obj_get_x(img) != px || lv_obj_get_y(img) != py) lv_obj_set_pos(img, px, py);
        lv_image_set_scale(img, (uint32_t)(256 * (1 - fminf(ad, 2) * 0.32f)));
    }
    lv_label_set_text(sh.name, th_label(apps[sh.lo + car_middle()].name));
    lv_obj_set_style_opa(sh.name, (lv_opa_t)(255 * fmaxf(0, 1 - 2.5f * fabsf(sh.pos - roundf(sh.pos)))), 0);
    menu_detent(car_middle());
    {
        lv_obj_t *seq[32];
        float key[32];
        int m = 0, i;
        for (i = 0; i < app_total && i < 32; i++) {
            if (!sh.icons[i] || lv_obj_has_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN)) continue;
            key[m] = fabsf(wrap((float)(i - sh.lo) - sh.pos)); /* far icons first, the big middle one last */
            seq[m++] = sh.icons[i];
        }
        lift_end(seq, key, m);
    }
}

static void layout(void);

static void snap_exec(void *var, int32_t v)
{
    (void)var;
    sh.pos = sh.anim_from + (sh.anim_to - sh.anim_from) * v / 1000.0f;
    layout();
}

static void snap_ms(float target, uint32_t ms)
{
    sh.anim_from = sh.pos;
    sh.anim_to = target;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &sh);
    lv_anim_set_exec_cb(&a, snap_exec);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void snap_to(float target) { snap_ms(target, 260); }

static void car_input(lv_event_code_t code, lv_point_t p)
{
    int dx = p.x - sh.press.x, dy = p.y - sh.press.y;
    if (code == LV_EVENT_PRESSED) {
        lv_anim_delete(&sh, snap_exec);
        sh.drag_from = sh.pos;
    } else if (code == LV_EVENT_PRESSING) {
        if (abs(dx) > abs(dy)) {
            static uint32_t drew;
            sh.pos = sh.drag_from - dx / CAR_SPACING;
            if (lv_tick_elaps(drew) >= 33) { drew = lv_tick_get(); car_layout(); } /* ~30 fps, same as the ring */
        }
    } else if (code == LV_EVENT_RELEASED) {
        uint32_t ms = lv_tick_elaps(sh.press_tick);
        if (dy > 70 && abs(dx) < dy) { /* swipe down: out of the games, or back to Pip */
            snap_to(roundf(sh.drag_from));
            if (sh.group) group_leave();
            else shell_home();
            return;
        }
        if (abs(dx) < 12 && abs(dy) < 12) {                                                 /* tap */
            if (hypotf(p.x - SCR / 2, p.y - CAR_Y) < ICON / 2 + 10) open_app(sh.lo + car_middle());
            else snap_to(roundf(sh.pos) + (p.x > SCR / 2 ? 1 : -1)); /* tap a neighbour: bring it in */
            return;
        }
        float target = roundf(sh.pos);
        if (ms < 300 && abs(dx) > 40 && target == roundf(sh.drag_from)) target -= dx > 0 ? 1 : -1; /* a flick moves one */
        snap_to(target);
    }
}

/* ---------- honeycomb: three baked disc sizes, positions only while the finger moves ---------- */

#define HEX_STEPS 8
#define HEX_LG 120 /* the largest baked disc; the games grid uses this one */
static const int hex_side[HEX_STEPS] = {36, 48, 60, 72, 84, 96, 108, 120};
static lv_draw_buf_t *hexb[32][HEX_STEPS];
static int8_t hex_bucket[32];
static float cell_hx[1], cell_hy[1]; /* weather: one extra cell in the first ring */
static lv_draw_buf_t *cellb[1][HEX_STEPS];
static int8_t cell_bucket[1] = {-1};
static int cell_baked = -2;
static int hex_focus_drawn = -2;
static int hex_phase; /* 0 idle, 1 open, 2 close, 3 pop the tapped cell, 4 ease the pan to centre */
static int hex_after, hex_after_app, hex_pop, hex_leaving, hex_moved;
static uint32_t hex_phase_t;
static float hex_snap_x0, hex_snap_y0, hex_snap_x1, hex_snap_y1;

static void raise_bat(void)
{
    lv_obj_t *p;
    if (!sh.bat || lv_obj_has_flag(sh.bat, LV_OBJ_FLAG_HIDDEN)) return;
    p = lv_obj_get_parent(sh.bat);
    if (p && lv_obj_get_child(p, -1) != sh.bat) lv_obj_move_foreground(sh.bat);
}

static void lift_end(lv_obj_t **seq, float *key, int n)
{
    static lv_obj_t *prev[40];
    static int pn = -1;
    int i, j, same;
    if (n > 40) n = 40;
    if (key) {
        for (i = 1; i < n; i++) { /* stable: equal keys keep their order, so a later cell stays above an icon of the same size */
            lv_obj_t *oo = seq[i];
            float k = key[i];
            for (j = i; j > 0 && key[j - 1] > k; j--) seq[j] = seq[j - 1], key[j] = key[j - 1];
            seq[j] = oo, key[j] = k;
        }
    }
    same = n == pn;
    for (i = 0; same && i < n; i++)
        if (seq[i] != prev[i]) same = 0;
    if (!same) {
        for (i = 0; i < n; i++)
            if (seq[i]) lv_obj_move_foreground(seq[i]);
        for (i = 0; i < n; i++) prev[i] = seq[i];
        pn = n;
    }
    if (sh.name && !lv_obj_has_flag(sh.name, LV_OBJ_FLAG_HIDDEN)) lv_obj_move_foreground(sh.name);
    if (sh.hint && !lv_obj_has_flag(sh.hint, LV_OBJ_FLAG_HIDDEN)) lv_obj_move_foreground(sh.hint);
    raise_bat();
}

static void icon_unsr(const void *src)
{
    int i;
    if (!src) return;
    for (i = 0; i < app_total && i < 32; i++)
        if (sh.icons[i] && lv_image_get_src(sh.icons[i]) == src) lv_image_set_src(sh.icons[i], NULL);
}

static void hex_drop(int i)
{
    int s;
    for (s = 0; s < HEX_STEPS; s++)
        if (hexb[i][s]) icon_unsr(hexb[i][s]), lv_draw_buf_destroy(hexb[i][s]), hexb[i][s] = NULL;
    hex_bucket[i] = -1;
}

static void cell_free(void)
{
    int c, s;
    for (c = 0; c < 1; c++) {
        for (s = 0; s < HEX_STEPS; s++)
            if (cellb[c][s]) icon_unsr(cellb[c][s]), lv_draw_buf_destroy(cellb[c][s]), cellb[c][s] = NULL;
        cell_bucket[c] = -1;
        if (sh.stat[c]) lv_obj_add_flag(sh.stat[c], LV_OBJ_FLAG_HIDDEN);
    }
    cell_baked = -2;
}

static void hex_free(void);
void shell_release_menu_art(void) { hex_free(); }

static void hex_free(void)
{
    int i;
    for (i = 0; i < 32; i++) hex_drop(i);
    cell_free();
    hex_dirty = true;
    hex_focus_drawn = -2;
}

static int menu_weather(int i) /* the honeycomb draws this once, as the live cell, not as an app disc too */
{
    return i >= 0 && i < app_count && !strcmp(apps[i].id, "weather");
}

static void hex_bake(void) /* only the icons on screen: eight sizes, no live zoom */
{
    int i, s, missing = 0;
    for (i = 0; i < 32; i++) {
        int in = i >= sh.lo && i < sh.lo + sh.n && !menu_weather(i);
        if (!in) { hex_drop(i); continue; }
        for (s = 0; s < HEX_STEPS; s++)
            if (!hexb[i][s]) missing = 1;
    }
    if (!hex_dirty && !missing) return;
    for (i = sh.lo; i < sh.lo + sh.n && i < 32; i++) {
        uint32_t col;
        if (menu_weather(i)) { hex_drop(i); continue; }
        col = app_col(i);
        for (s = 0; s < HEX_STEPS; s++) {
            int shade = 110 + s * (146 / (HEX_STEPS - 1)); /* dim at the rim, full colour in the middle */
            if (!hexb[i][s]) {
                hexb[i][s] = lv_draw_buf_create(hex_side[s], hex_side[s], LV_COLOR_FORMAT_RGB565A8, 0);
                LV_ASSERT_MALLOC(hexb[i][s]);
            }
            if (hex_dirty || missing)
                doodle_icon_565a8(apps[i].icon, col, shade, hexb[i][s]->data,
                                  (int)hexb[i][s]->header.stride, hex_side[s]);
        }
        hex_bucket[i] = -1;
    }
    hex_dirty = false;
    hex_focus_drawn = -2;
}

/* where a honeycomb point is on screen (centre, relative to the screen centre) and how big, after the fisheye */
static float place_xy(float hx, float hy, float *x, float *y)
{
    float px = hx + sh.pan_x, py = hy + sh.pan_y, d = hypotf(px, py), t = d / HEX_R;
    float edge = fmaxf(0, t - 0.5f);
    float pull = 1 - 0.22f * edge; /* the rim pulls icons in, packing them tighter */
    *x = px * pull, *y = py * pull;
    return fmaxf(0, 1 - edge * 0.9f); /* full size in the middle, small at the rim, gone past it */
}
static float hex_place(int i, float *x, float *y) { return place_xy(sh.hx[i], sh.hy[i], x, y); }

static int hex_bucket_of(float k)
{
    int b;
    if (k < 0) k = 0;
    if (k > 1) k = 1;
    b = (int)(k * (HEX_STEPS - 0.01f));
    return b >= HEX_STEPS ? HEX_STEPS - 1 : b;
}

/* a few games, centred, not a scroll: 8 lands as 3 / 2 / 3 */
static void games_xy(int k, int n, float *x, float *y)
{
    int rows[4], nr = 0, r, left = n, idx = 0;
    float gap = 118.f, gy = gap * 0.866f, block;
    if (n <= 3) rows[nr++] = n;
    else if (n == 4) rows[nr++] = 2, rows[nr++] = 2;
    else if (n == 5) rows[nr++] = 3, rows[nr++] = 2;
    else if (n == 6) rows[nr++] = 3, rows[nr++] = 3;
    else if (n == 7) rows[nr++] = 2, rows[nr++] = 3, rows[nr++] = 2;
    else {
        rows[nr++] = 3, rows[nr++] = 2, rows[nr++] = 3;
        left = 8;
        if (n > 8) rows[nr++] = n - 8;
    }
    (void)left;
    block = (nr - 1) * gy;
    for (r = 0; r < nr; r++) {
        int c, cnt = rows[r];
        for (c = 0; c < cnt; c++, idx++)
            if (idx == k) {
                *x = (c - (cnt - 1) / 2.f) * gap;
                *y = r * gy - block / 2;
                return;
            }
    }
    *x = *y = 0;
}

static int hex_focus(void) /* app index closest to the middle */
{
    int best = sh.lo, i;
    float bd = 1e9f;
    if (sh.group) {
        for (i = 0; i < sh.n; i++) {
            float x, y, d;
            games_xy(i, sh.n, &x, &y);
            d = x * x + y * y;
            if (d < bd) bd = d, best = sh.lo + i;
        }
        return best;
    }
    for (i = 0; i < app_count; i++) {
        float d = hypotf(sh.hx[i] + sh.pan_x, sh.hy[i] + sh.pan_y);
        if (d < bd) bd = d, best = i;
    }
    return best;
}

static void hex_show(int i, int bucket, int px, int py)
{
    lv_obj_t *img = sh.icons[i];
    int side = hex_side[bucket];
    if (lv_obj_has_flag(img, LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
    if (hex_bucket[i] != bucket) {
        hex_bucket[i] = (int8_t)bucket;
        lv_image_set_src(img, hexb[i][bucket]);
        lv_obj_set_size(img, side, side);
        lv_image_set_pivot(img, side / 2, side / 2);
        lv_image_set_scale(img, 256); /* nearest baked disc: no live image transform */
        lv_obj_set_style_opa(img, LV_OPA_COVER, 0);
    }
    if (lv_obj_get_x(img) != px || lv_obj_get_y(img) != py) lv_obj_set_pos(img, px, py);
}

static void hex_games_layout(void)
{
    int i, f;
    hex_bake();
    for (i = 0; i < app_total && i < 32; i++) {
        int k = i - sh.lo;
        float x, y;
        if (!sh.icons[i]) continue;
        if (k < 0 || k >= sh.n) { lv_obj_add_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN); continue; }
        games_xy(k, sh.n, &x, &y);
        hex_show(i, HEX_STEPS - 1, (int)(SCR / 2 + x - HEX_LG / 2), (int)(SCR / 2 + y - HEX_LG / 2));
    }
    f = hex_focus();
    if (f != hex_focus_drawn) {
        lv_label_set_text(sh.name, th_label(apps[f].name));
        lv_obj_set_style_opa(sh.name, LV_OPA_COVER, 0);
        hex_focus_drawn = f;
    }
    {
        lv_obj_t *seq[16];
        float key[16];
        int m = 0, i;
        for (i = 0; i < sh.n && m < 16; i++) {
            float x, y;
            if (!sh.icons[sh.lo + i]) continue;
            games_xy(i, sh.n, &x, &y);
            key[m] = y; /* lower on the glass in front of the ones above it */
            seq[m++] = sh.icons[sh.lo + i];
        }
        lift_end(seq, key, m);
    }
}

static float ease_out(float t)
{
    float u;
    if (t < 0) return 0;
    if (t > 1) return 1;
    u = 1 - t;
    return 1 - u * u * u;
}

static float ease_back(float t) /* a small overshoot, then it settles */
{
    float c1 = 0.6f, c3, u;
    if (t < 0) return 0;
    if (t > 1) return 1;
    c3 = c1 + 1, u = t - 1;
    return 1 + c3 * u * u * u + c1 * u * u;
}

static void hex_anim_open(void)
{
    hex_phase = 1;
    hex_phase_t = lv_tick_get();
    sh.vx = sh.vy = 0;
}

/* Digits from font_bat_18 (0-9 only) stamped into a disc. minus: a bar left of the number. bolt: a plus on the right. */
static void stamp_digits(uint8_t *buf, int stride, int side, const char *text, int oy, uint32_t rgb, int minus, int bolt)
{
    static lv_obj_t *pen;
    static lv_draw_buf_t *a8;
    const lv_font_t *font = &font_bat_18;
    lv_point_t sz;
    int cstride, x, y, ox, r, g, b, as;
    uint16_t col, *px;
    uint8_t *al;
    if (!text || !text[0] || side < 48) return;
    lv_text_get_size(&sz, text, font, 0, 0, 120, LV_TEXT_FLAG_NONE);
    if (sz.x <= 0 || sz.x > side - 8 || sz.y > side - 4) return;
    if (!a8) a8 = lv_draw_buf_create(120, 32, LV_COLOR_FORMAT_A8, 0);
    if (!a8) return;
    if (!pen && sh.menu_scr) pen = lv_canvas_create(sh.menu_scr), lv_obj_add_flag(pen, LV_OBJ_FLAG_HIDDEN);
    if (!pen) return;
    lv_draw_buf_clear(a8, NULL);
    lv_canvas_set_draw_buf(pen, a8);
    {
        lv_layer_t layer;
        lv_draw_label_dsc_t dsc;
        lv_area_t area;
        lv_canvas_init_layer(pen, &layer);
        lv_draw_label_dsc_init(&dsc);
        dsc.font = font, dsc.text = text, dsc.color = lv_color_white();
        area = (lv_area_t){0, 0, sz.x + 2, sz.y + 2};
        lv_draw_label(&layer, &dsc, &area);
        lv_canvas_finish_layer(pen, &layer);
    }
    cstride = stride / 2;
    r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
    col = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    ox = (side - sz.x) / 2;
    if (oy < 0) oy = (side - sz.y) / 2;
    px = (uint16_t *)buf;
    al = buf + (size_t)stride * side;
    as = (int)a8->header.stride;
    for (y = 0; y < sz.y && oy + y < side; y++) {
        if (oy + y < 0) continue;
        for (x = 0; x < sz.x && ox + x < side; x++) {
            if (ox + x < 0) continue;
            if (a8->data[y * as + x] < 40) continue;
            if (!al[(oy + y) * cstride + (ox + x)]) continue;
            px[(oy + y) * cstride + (ox + x)] = col;
        }
    }
    if (minus && ox > 6 && oy + sz.y / 2 < side) {
        int my = oy + sz.y / 2, mx;
        for (my = oy + sz.y / 2 - 1; my <= oy + sz.y / 2; my++)
            for (mx = ox - 7; mx < ox - 2 && mx >= 0; mx++)
                if (my >= 0 && my < side && al[my * cstride + mx]) px[my * cstride + mx] = col;
    }
    if (bolt) {
        uint16_t yel = (uint16_t)(((0xF8) << 8) | ((0xE0 & 0xFC) << 3) | (0x40 >> 3));
        int bx0 = ox + sz.x + 2, by0 = oy + sz.y / 2 - 4, k, t;
        for (k = 0; k < 9; k++)
            for (t = -1; t <= 1; t++) {
                int xx = bx0 + k, yy = by0 + 4 + t;
                if (xx >= 0 && yy >= 0 && xx < side && yy < side && al[yy * cstride + xx]) px[yy * cstride + xx] = yel;
                xx = bx0 + 4 + t, yy = by0 + k;
                if (xx >= 0 && yy >= 0 && xx < side && yy < side && al[yy * cstride + xx]) px[yy * cstride + xx] = yel;
            }
    }
}

static int cell_signature(void)
{
    const weather_disk_t *w = weather_get();
    int temp = weather_has() && w ? w->temp_c : -500;
    return theme_index() * 1000003 + (weather_has() ? weather_kind() + 1 : 0) * 4000 + (temp + 400) + (weather_stale() ? 8000 : 0);
}

static void cell_bake(void)
{
    int sig = cell_signature(), c, s;
    if (sig == cell_baked) return;
    for (c = 0; c < 1; c++)
        for (s = 0; s < HEX_STEPS; s++) {
            int side = hex_side[s], shade = 110 + s * (146 / (HEX_STEPS - 1));
            lv_draw_buf_t *b = cellb[c][s];
            char digits[8];
            if (!b) b = cellb[c][s] = lv_draw_buf_create(side, side, LV_COLOR_FORMAT_RGB565A8, 0);
            if (!b) continue;
            doodle_icon_565a8(ICON_WEATHER, 0x5AC8FA, shade, b->data, (int)b->header.stride, side);
            if (weather_has() && side >= 64) {
                int temp = weather_get()->temp_c, v = temp < 0 ? -temp : temp;
                lv_snprintf(digits, sizeof digits, "%d", v > 99 ? 99 : v);
                stamp_digits(b->data, (int)b->header.stride, side, digits, side - 24, 0xFFFFFF, temp < 0, 0);
            }
        }
    cell_bucket[0] = -1; /* the picture changed: bind it again */
    cell_baked = sig;
}

static void cell_show(int c, int bucket, int px, int py)
{
    lv_obj_t *img = sh.stat[c];
    int side;
    if (!img || bucket < 0 || !cellb[c][bucket]) return;
    side = hex_side[bucket];
    if (lv_obj_has_flag(img, LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
    if (cell_bucket[c] != bucket) {
        cell_bucket[c] = (int8_t)bucket;
        lv_image_set_src(img, cellb[c][bucket]);
        lv_image_set_pivot(img, side / 2, side / 2);
        lv_image_set_scale(img, 256);
        lv_obj_set_style_opa(img, LV_OPA_COVER, 0);
    }
    /* size and place every time: a bucket change that kept the old corner left the disc off its seat */
    if (lv_obj_get_width(img) != side || lv_obj_get_height(img) != side) lv_obj_set_size(img, side, side);
    if (lv_obj_get_x(img) != px || lv_obj_get_y(img) != py) lv_obj_set_pos(img, px, py);
}

/* 0 = an app (return value is its index), 1 = the weather cell */
static int hex_nearest(int *cell)
{
    int best = 0, i, is_cell = 0;
    float bd = 1e9f;
    if (sh.group) {
        *cell = 0;
        return hex_focus();
    }
    for (i = 0; i < app_count; i++) {
        float d;
        if (menu_weather(i)) continue;
        d = hypotf(sh.hx[i] + sh.pan_x, sh.hy[i] + sh.pan_y);
        if (d < bd) bd = d, best = i, is_cell = 0;
    }
    for (i = 0; i < 1; i++) {
        float d = hypotf(cell_hx[i] + sh.pan_x, cell_hy[i] + sh.pan_y);
        if (d < bd) bd = d, best = i, is_cell = 1;
    }
    *cell = is_cell;
    return best;
}

int shell_menu_focus(void)
{
    if (sh.style == MENU_RING) return ring_focus(sh.pos, sh.n > 0 ? sh.n : 1);
    if (sh.style == MENU_CAROUSEL) return car_middle();
    if (sh.style == MENU_LIST) return list_middle();
    if (sh.group) return hex_focus();
    {
        int cell = 0, f = hex_nearest(&cell);
        return cell ? 100 + f : f;
    }
}

/* axial hex seats, same walk as the menu: seat 0 is the centre */
static int hex_spiral(float *sx, float *sy, int slots)
{
    static const int dirs[6][2] = {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}};
    int n = 0, ring, side, step, q = 0, r = 0;
    if (slots > 32) slots = 32;
    if (slots < 1) return 0;
    sx[n] = sy[n] = 0, n++;
    for (ring = 1; n < slots; ring++) {
        q = ring * dirs[4][0], r = ring * dirs[4][1];
        for (side = 0; side < 6 && n < slots; side++)
            for (step = 0; step < ring && n < slots; step++, n++) {
                sx[n] = HEX_SPACING * (q + r * 0.5f), sy[n] = HEX_SPACING * 0.866f * r;
                q += dirs[side][0], r += dirs[side][1];
            }
    }
    return n;
}

static void items_add(char *dst, int cap, int *n, const char *id)
{
    if (!id) return;
    if (*n && *n < cap - 1) dst[(*n)++] = ',';
    while (*id && *n < cap - 1) dst[(*n)++] = *id++;
    dst[*n] = 0;
}

void shell_menu_items(char *dst, int cap)
{
    int n = 0, i;
    if (!dst || cap < 2) return;
    dst[0] = 0;
    if (sh.group || sh.style != MENU_HONEYCOMB) {
        for (i = 0; i < sh.n; i++) {
            int a = sh.lo + i;
            if (a >= 0 && a < app_total) items_add(dst, cap, &n, apps[a].id);
        }
        return;
    }
    {
        float sx[32] = {0}, sy[32] = {0};
        const char *at[32] = {0}, *extra[32] = {0};
        int slots = hex_spiral(sx, sy, 32), s;
        for (i = 0; i < app_count; i++)
            for (s = 0; s < slots; s++)
                if (fabsf(sh.hx[i] - sx[s]) < 0.5f && fabsf(sh.hy[i] - sy[s]) < 0.5f) {
                    if (!at[s]) at[s] = apps[i].id;
                    else extra[s] = apps[i].id;
                }
        for (s = 0; s < slots; s++)
            if (fabsf(cell_hx[0] - sx[s]) < 0.5f && fabsf(cell_hy[0] - sy[s]) < 0.5f) {
                if (!at[s]) at[s] = "weather";
                else extra[s] = "weather";
            }
        for (s = 0; s < slots; s++) {
            if (!at[s]) continue;
            items_add(dst, cap, &n, at[s]);
            if (extra[s]) items_add(dst, cap, &n, extra[s]);
        }
    }
}

int shell_menu_gaps(void)
{
    float sx[32] = {0}, sy[32] = {0}, px[32] = {0}, py[32] = {0};
    int seen[32] = {0};
    int n = 0, i, s, hit;
    if (sh.group || sh.style != MENU_HONEYCOMB) return 0;
    hex_spiral(sx, sy, 32);
    for (i = 0; i < app_count; i++)
        for (s = 0; s < 32; s++)
            if (fabsf(sh.hx[i] - sx[s]) < 0.5f && fabsf(sh.hy[i] - sy[s]) < 0.5f) {
                if (n < 32) px[n] = sh.hx[i], py[n] = sh.hy[i], n++;
                break;
            }
    for (s = 0; s < 32; s++)
        if (fabsf(cell_hx[0] - sx[s]) < 0.5f && fabsf(cell_hy[0] - sy[s]) < 0.5f) {
            if (n < 32) px[n] = cell_hx[0], py[n] = cell_hy[0], n++;
            break;
        }
    hex_spiral(sx, sy, n);
    for (i = 0; i < n; i++) {
        hit = -1;
        for (s = 0; s < n; s++)
            if (fabsf(px[i] - sx[s]) < 0.5f && fabsf(py[i] - sy[s]) < 0.5f) hit = s;
        if (hit < 0 || seen[hit]) return 1;
        seen[hit] = 1;
    }
    return 0;
}

static void open_weather_cell(void)
{
    int i;
    for (i = 0; i < app_count; i++)
        if (!strcmp(apps[i].id, "weather")) { open_app(i); return; }
}

static void cell_place_one(int c, float open_u, float close_u)
{
    float x, y, k, dist, delay, local, grow, e;
    int bucket, side, px, py;
    if (!sh.stat[c]) return;
    dist = hypotf(cell_hx[c], cell_hy[c]) / HEX_R;
    if (dist > 1) dist = 1;
    delay = 0.38f * dist;
    local = delay >= 1 ? 1 : (open_u - delay) / (1 - delay);
    grow = ease_out(local);
    if (hex_phase == 2) grow = 1 - close_u;
    e = grow;
    k = place_xy(cell_hx[c], cell_hy[c], &x, &y);
    x *= e, y *= e, k *= e;
    if (k < 0.08f) { lv_obj_add_flag(sh.stat[c], LV_OBJ_FLAG_HIDDEN); return; }
    bucket = hex_bucket_of(k);
    side = hex_side[bucket];
    px = (int)(SCR / 2 + x - side / 2);
    py = (int)(SCR / 2 + y - side / 2);
    cell_show(c, bucket, px, py);
}

static void hex_layout(void)
{
    int i, f, is_cell = 0;
    float open_u = 1, close_u = 0;
    if (sh.group) {
        if (sh.stat[0]) lv_obj_add_flag(sh.stat[0], LV_OBJ_FLAG_HIDDEN);
        hex_games_layout();
        return;
    }
    hex_bake();
    cell_bake();
    if (hex_phase == 1) open_u = ease_out((lv_tick_elaps(hex_phase_t)) / 250.0f);
    if (hex_phase == 2) close_u = ease_out((lv_tick_elaps(hex_phase_t)) / 220.0f);
    f = hex_nearest(&is_cell);
    for (i = 0; i < app_count; i++) {
        float x, y, k, dist, delay, local, grow, e;
        int bucket, side, px, py;
        if (menu_weather(i)) { lv_obj_add_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN); continue; }
        k = hex_place(i, &x, &y);
        dist = hypotf(sh.hx[i], sh.hy[i]) / HEX_R;
        if (dist > 1) dist = 1;
        delay = 0.38f * dist; /* outer cells start later; the whole open is 250 ms */
        local = delay >= 1 ? 1 : (open_u - delay) / (1 - delay);
        grow = ease_out(local);
        if (hex_phase == 2) grow = 1 - close_u;
        e = grow;
        if (hex_phase == 3 && i == hex_pop) e = 1; /* the tapped cell stays full while it pops */
        x *= e, y *= e, k *= e;
        if (k < 0.08f) { lv_obj_add_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN); continue; }
        bucket = (hex_phase == 3 && i == hex_pop) ? HEX_STEPS - 1 : hex_bucket_of(k);
        side = hex_side[bucket];
        px = (int)(SCR / 2 + x - side / 2);
        py = (int)(SCR / 2 + y - side / 2);
        hex_show(i, bucket, px, py);
    }
    for (i = app_count; i < app_total && i < 32; i++)
        if (sh.icons[i]) lv_obj_add_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN);
    cell_place_one(0, open_u, close_u);
    {
        int token = is_cell ? 100 + f : f;
        if (token != hex_focus_drawn) {
            const char *nm = is_cell ? "Погода" : apps[f].name;
            lv_label_set_text(sh.name, th_label(nm));
            lv_obj_set_style_opa(sh.name, LV_OPA_COVER, 0);
            if (hex_phase == 0 || hex_phase == 4) menu_detent(token);
            hex_focus_drawn = token;
        }
    }
    {
        lv_obj_t *seq[32];
        float key[32];
        int m = 0;
        for (i = 0; i < app_count && m < 22; i++) {
            if (!sh.icons[i] || lv_obj_has_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN)) continue;
            key[m] = (float)(hex_bucket[i] < 0 ? 0 : hex_side[hex_bucket[i]]);
            seq[m++] = sh.icons[i];
        }
        for (i = 0; i < 1 && m < 32; i++) {
            if (!sh.stat[i] || lv_obj_has_flag(sh.stat[i], LV_OBJ_FLAG_HIDDEN)) continue;
            key[m] = (float)(cell_bucket[i] < 0 ? 0 : hex_side[cell_bucket[i]]);
            seq[m++] = sh.stat[i];
        }
        lift_end(seq, key, m);
    }
}

static void hex_clamp(void)
{
    sh.pan_x = fmaxf(-sh.max_x, fminf(-sh.min_x, sh.pan_x));
    sh.pan_y = fmaxf(-sh.max_y, fminf(-sh.min_y, sh.pan_y));
}

static int hex_open_at = -1; /* opened on the next tick, not inside this callback: the app's own timers are not born mid-list */

static void hex_glide(lv_timer_t *t) /* 30 fps: drag, the open, the close and the snap. Not every touch sample. */
{
    int work = 0;
    (void)t;
    if (hex_open_at >= 0) {
        int app = hex_open_at;
        hex_open_at = -1;
        if (app >= 0 && app < app_total) open_app(app);
        return;
    }
    if (sh.group || lv_screen_active() != sh.menu_scr || sh.style != MENU_HONEYCOMB) return;
    if (hex_phase == 4) {
        float e = ease_back((lv_tick_elaps(hex_phase_t)) / 220.0f);
        sh.pan_x = hex_snap_x0 + (hex_snap_x1 - hex_snap_x0) * e;
        sh.pan_y = hex_snap_y0 + (hex_snap_y1 - hex_snap_y0) * e;
        if (e >= 1) hex_phase = 0;
        work = 1;
    } else if (fabsf(sh.vx) >= 0.02f || fabsf(sh.vy) >= 0.02f) {
        sh.pan_x += sh.vx * 33, sh.pan_y += sh.vy * 33;
        sh.vx *= 0.82f, sh.vy *= 0.82f;
        hex_clamp();
        work = 1;
    }
    if (hex_phase == 1 && lv_tick_elaps(hex_phase_t) >= 250) hex_phase = 0, work = 1;
    if (hex_phase == 1 || hex_phase == 2) work = 1;
    if (hex_phase == 3 && lv_tick_elaps(hex_phase_t) >= 160) {
        hex_open_at = hex_after_app;
        hex_phase = 0;
        return;
    }
    if (hex_phase == 3) work = 1;
    if (hex_moved) work = 1, hex_moved = 0;
    if (!work) return;
    hex_layout();
    if (hex_phase == 2 && lv_tick_elaps(hex_phase_t) >= 220) {
        hex_phase = 0;
        hex_leaving = 1;
        if (hex_after == 1) shell_home();
    }
}

static void hex_input(lv_event_code_t code, lv_point_t p)
{
    int dx = p.x - sh.press.x, dy = p.y - sh.press.y;
    if (sh.group) { /* the games grid does not scroll: a tap opens, a swipe down leaves */
        if (code != LV_EVENT_RELEASED) return;
        if (dy > 70 && abs(dx) < dy) { group_leave(); return; }
        if (abs(dx) < 16 && abs(dy) < 16) {
            int i, hit = -1;
            for (i = 0; i < sh.n; i++) {
                float x, y;
                games_xy(i, sh.n, &x, &y);
                if (hypotf(p.x - SCR / 2 - x, p.y - SCR / 2 - y) < HEX_LG / 2) hit = sh.lo + i;
            }
            if (hit >= 0) open_app(hit);
        }
        return;
    }
    if (hex_phase == 1) hex_phase = 0; /* a finger cuts the open short */
    if (code == LV_EVENT_PRESSED) {
        sh.vx = sh.vy = 0;
        hex_phase = hex_phase == 4 ? 0 : hex_phase;
    } else if (code == LV_EVENT_PRESSING) {
        uint32_t el = lv_tick_elaps(sh.last_tick);
        float mx = p.x - sh.last.x, my = p.y - sh.last.y;
        sh.pan_x += mx, sh.pan_y += my;
        if (el > 0) sh.vx = 0.6f * sh.vx + 0.4f * mx / el, sh.vy = 0.6f * sh.vy + 0.4f * my / el;
        hex_clamp();
        hex_moved = 1; /* the 33 ms timer draws; a touch sample does not */
    } else if (code == LV_EVENT_RELEASED) {
        if (abs(dx) > 12 || abs(dy) > 12) {
            int is_cell = 0, focus = hex_nearest(&is_cell);
            float tx = is_cell ? cell_hx[focus] : sh.hx[focus], ty = is_cell ? cell_hy[focus] : sh.hy[focus];
            sh.vx = sh.vy = 0;
            hex_snap_x0 = sh.pan_x, hex_snap_y0 = sh.pan_y;
            hex_snap_x1 = -tx, hex_snap_y1 = -ty;
            hex_phase = 4;
            hex_phase_t = lv_tick_get();
            return; /* ease the nearest icon to the middle */
        }
        sh.vx = sh.vy = 0;
        int hit = -1, hit_cell = -1;
        float best = 0;
        for (int i = 0; i < app_count; i++) {
            float x, y, k;
            int side;
            if (menu_weather(i)) continue;
            k = hex_place(i, &x, &y);
            side = hex_bucket[i] >= 0 ? hex_side[hex_bucket[i]] : HEX_LG;
            if (k > best && hypotf(p.x - SCR / 2 - x, p.y - SCR / 2 - y) < side / 2) best = k, hit = i, hit_cell = -1;
        }
        {
            float x, y, k = place_xy(cell_hx[0], cell_hy[0], &x, &y);
            int side = cell_bucket[0] >= 0 ? hex_side[cell_bucket[0]] : HEX_LG;
            if (k > best && hypotf(p.x - SCR / 2 - x, p.y - SCR / 2 - y) < side / 2) best = k, hit = -1, hit_cell = 0;
        }
        if (hit_cell == 0) { open_weather_cell(); return; }
        if (hit >= 0) { /* grow, then open */
            hex_pop = hit;
            hex_after_app = hit;
            hex_phase = 3;
            hex_phase_t = lv_tick_get();
            hex_layout();
            return;
        }
        if (lv_tick_elaps(sh.last_empty_tap) < 400) shell_home(); /* double tap on nothing: back to Pip */
        sh.last_empty_tap = lv_tick_get();
    }
}

/* ---------- vertical list: a rotary dial (Приборка) or a terminal (Диагностика) ---------- */

static int list_middle(void) { return (int)fmaxf(0, fminf(sh.n - 1, roundf(sh.pos))); }

/* size and ink by distance from the middle, continuous: 36 px in the plate, 26 one row away, 20 two away */
static float row_scale(float ad) { return (ad < 1 ? 36 - ad * 10 : ad < 2 ? 26 - (ad - 1) * 6 : 20) / 36.0f; }

/* Area-averaging downscale of an alpha mask by f (0.5..1): separable, each output pixel covers at most three source
   pixels a side, weights in 1/256. Fast enough for the ESP32 (it runs when the theme changes). */
#define SHRINK_MAX 512
static void shrink_weights(int n_out, float f, int n_in, int16_t idx[][3], uint8_t wt[][3])
{
    for (int o = 0; o < n_out; o++) {
        float a = o / f, b = (o + 1) / f;
        int t = 0;
        for (int s = (int)a; s < (int)ceilf(b) && s < n_in && t < 3; s++, t++) {
            float cover = fminf(b, s + 1) - fmaxf(a, s);
            idx[o][t] = (int16_t)s, wt[o][t] = (uint8_t)lroundf(cover * f * 255);
        }
        for (; t < 3; t++) idx[o][t] = 0, wt[o][t] = 0;
    }
}

static void shrink(const uint8_t *src, int sstride, int w, int h, uint8_t *dst, int dstride, int mw, int mh, float f)
{
    static int16_t xi[SHRINK_MAX][3], yi[SHRINK_MAX][3];
    static uint8_t xw[SHRINK_MAX][3], yw[SHRINK_MAX][3];
    if (mw > SHRINK_MAX || mh > SHRINK_MAX) return;
    shrink_weights(mw, f, w, xi, xw);
    shrink_weights(mh, f, h, yi, yw);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < mw; x++) {
            uint32_t v = 0;
            for (int j = 0; j < 3; j++) {
                const uint8_t *row = src + yi[y][j] * sstride;
                v += yw[y][j] * (uint32_t)(row[xi[x][0]] * xw[x][0] + row[xi[x][1]] * xw[x][1] + row[xi[x][2]] * xw[x][2]);
            }
            v = (v + 32512) / 65025; /* both weights were x 255 */
            dst[y * dstride + x] = (uint8_t)(v > 255 ? 255 : v);
        }
}

/* Each row is drawn once, as an alpha mask in the big font, and shrunk ahead of time to every size from 20 to 36 px:
   scrolling then only picks a mask and tints it. (Scaling text live made LVGL render every row into a layer and
   transform it each frame: ~45 ms a menu frame on the board.) */
#define ROW_PX_MIN 20
#define ROW_PX_MAX 36
#define ROW_SIZES (ROW_PX_MAX - ROW_PX_MIN + 1)
static lv_draw_buf_t *row_mask[32][ROW_SIZES];

static void rows_build(void)
{
    /* an off-screen canvas and one scratch mask, wide enough for any row, to draw the text with */
    static lv_obj_t *pen;
    static lv_draw_buf_t *base;
    const lv_font_t *font = th->title ? th->title : th->body; /* 40 px capitals, shrunk; never scaled up */
    int h = lv_font_get_line_height(font), big = th->title ? 40 : 28; /* the font's px size */
    if (base && base->header.h != h) lv_draw_buf_destroy(base), base = NULL;
    if (!base) base = lv_draw_buf_create(SCR, h, LV_COLOR_FORMAT_A8, 0);
    LV_ASSERT_MALLOC(base);
    if (!pen) pen = lv_canvas_create(sh.menu_scr), lv_obj_add_flag(pen, LV_OBJ_FLAG_HIDDEN);
    lv_canvas_set_draw_buf(pen, base);
    for (int i = 0; i < app_total; i++) {
        char text[48];
        if (apps[i].group) lv_snprintf(text, sizeof text, "%s", apps[i].name); /* a group's rows wear a small icon instead */
        else lv_snprintf(text, sizeof text, "%02d  %s", i + 1, apps[i].name);
        const char *t = th_label(text);
        lv_point_t sz;
        lv_text_get_size(&sz, t, font, th->caps, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        int isz = apps[i].group ? h : 0, ix = isz ? isz + h / 4 : 0;
        int w = ix + sz.x + 2 < SCR ? ix + sz.x + 2 : SCR;
        lv_draw_buf_clear(base, NULL);
        lv_layer_t layer;
        lv_canvas_init_layer(pen, &layer);
        lv_draw_label_dsc_t dsc;
        lv_draw_label_dsc_init(&dsc);
        dsc.font = font, dsc.text = t, dsc.letter_space = th->caps, dsc.color = lv_color_white();
        lv_area_t a = {ix, 0, w - 1, h - 1};
        lv_draw_label(&layer, &dsc, &a);
        lv_canvas_finish_layer(pen, &layer);
        if (isz) doodle_icon_mask(apps[i].icon, base->data + (h - isz) / 2 * base->header.stride, (int)base->header.stride, isz);
        for (int k = 0; k < ROW_SIZES; k++) { /* area-averaged down to each size */
            if (row_mask[i][k]) lv_draw_buf_destroy(row_mask[i][k]);
            float f = (float)(ROW_PX_MIN + k) / big;
            int mw = (int)lroundf(w * f), mh = (int)lroundf(h * f);
            mw = mw < 1 ? 1 : mw, mh = mh < 1 ? 1 : mh;
            lv_draw_buf_t *m = row_mask[i][k] = lv_draw_buf_create(mw, mh, LV_COLOR_FORMAT_A8, 0);
            LV_ASSERT_MALLOC(m);
            shrink(base->data, base->header.stride, w, h, m->data, m->header.stride, mw, mh, f);
        }
    }
}

static lv_draw_buf_t *row_at(int i, float ad)
{
    int k = (int)lroundf(row_scale(ad) * ROW_PX_MAX) - ROW_PX_MIN;
    return row_mask[i][k < 0 ? 0 : k >= ROW_SIZES ? ROW_SIZES - 1 : k];
}

static void list_layout(void)
{
    bool terminal = TH_TERMINAL;
    float settle = fabsf(sh.pos - roundf(sh.pos));
    for (int i = 0; i < app_total; i++) {
        float d = i - sh.lo - sh.pos, ad = fabsf(d);
        lv_obj_t *r = sh.rows[i], *l = sh.lens_rows[i];
        if (i < sh.lo || i >= sh.lo + sh.n) { lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN), lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN); continue; }
        bool far = ad > (TH_TERMINAL ? 1.9f : 2.3f); /* past these it is off the dial (or faded out): not drawn at all */
        lv_obj_set_flag(r, LV_OBJ_FLAG_HIDDEN, far);
        lv_obj_set_flag(l, LV_OBJ_FLAG_HIDDEN, ad > 1.2f);
        if (far) continue;
        /* the row's pre-shrunk mask for this distance: it grows and shrinks a pixel at a time */
        lv_draw_buf_t *m = row_at(i, ad);
        if (lv_image_get_src(r) != m) lv_image_set_src(r, m), lv_image_set_src(l, m);
        uint32_t near = (!terminal && apps[i].group && apps[i].color) ? apps[i].color : (terminal ? th->mute : th->dim);
        lv_color_t ink = lv_color_mix(lv_color_hex(terminal ? th->faint : th->faint), lv_color_hex(near), (uint8_t)(255 * fminf(fmaxf(ad - 1, 0), 1)));
        lv_obj_set_style_image_recolor(r, ink, 0);
        {
            /* the plate shows the focused row: a game keeps its own colour, the same as the other menus */
            lv_color_t plate = lv_color_hex(terminal ? th->bg : th->text);
            if (!terminal && apps[i].group && apps[i].color) plate = lv_color_hex(apps[i].color);
            lv_obj_set_style_image_recolor(l, plate, 0);
        }
        /* the plate is see-through there: hand the row over to it; the terminal fades rows out before its key strip */
        float fade = terminal ? fminf(1, fmaxf(0, (1.9f - ad) * 2)) : fminf(1, ad);
        lv_obj_set_style_opa(r, (lv_opa_t)(255 * fade), 0);
        lv_obj_align(r, LV_ALIGN_LEFT_MID, LENS_X + 16, (int32_t)roundf(d * ROW));
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 16, (int32_t)roundf(d * ROW));
    }
    int mid = list_middle();
    if (mid != sh.tick_row) { /* a detent */
        sh.tick_row = mid;
        menu_detent(mid);
    }
    if (terminal) {
        lv_obj_set_flag(sh.lens_cursor, LV_OBJ_FLAG_HIDDEN, settle > 0.02f);
        lv_obj_update_layout(sh.lens_rows[sh.lo + mid]);
        lv_obj_align_to(sh.lens_cursor, sh.lens_rows[sh.lo + mid], LV_ALIGN_OUT_RIGHT_MID, 6, 0);
        for (int i = 0; i < sh.n; i++) th_cell_set(sh.scroll, &sh.scroll_cells[i], i == mid ? th->text : th->off);
        char t[48];
        if (sh.group) lv_snprintf(t, sizeof t, "игры // %02d/%02d", mid + 1, sh.n);
        else lv_snprintf(t, sizeof t, "заряд %s // %02d/%02d", shell_battery_text(), mid + 1, sh.n);
        const char *u = th_label(t);
        if (strcmp(u, lv_label_get_text(sh.head))) lv_label_set_text(sh.head, u); /* also as the battery changes */
    } else lv_obj_add_flag(sh.lens_cursor, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flag(sh.marker, LV_OBJ_FLAG_HIDDEN, terminal);
    {
        lv_obj_t *seq[32];
        float key[32];
        int m = 0, i;
        for (i = 0; i < app_total && i < 32; i++) {
            float ad;
            if (!sh.rows[i] || lv_obj_has_flag(sh.rows[i], LV_OBJ_FLAG_HIDDEN)) continue;
            ad = fabsf((float)(i - sh.lo) - sh.pos);
            key[m] = -ad; /* the row nearest the plate last, so it covers its neighbours */
            seq[m++] = sh.rows[i];
        }
        lift_end(seq, key, m);
        /* the plate, the pointer and the terminal chrome stay above every row */
        if (sh.lens) lv_obj_move_foreground(sh.lens);
        if (sh.marker && !lv_obj_has_flag(sh.marker, LV_OBJ_FLAG_HIDDEN)) lv_obj_move_foreground(sh.marker);
        if (sh.chrome && !lv_obj_has_flag(sh.chrome, LV_OBJ_FLAG_HIDDEN)) lv_obj_move_foreground(sh.chrome);
        raise_bat();
    }
}

/* a picker wheel: drag it, flick it and it coasts, slowing down to land exactly on a row */
static void list_input(lv_event_code_t code, lv_point_t p)
{
    int dx = p.x - sh.press.x, dy = p.y - sh.press.y;
    if (code == LV_EVENT_PRESSED) {
        lv_anim_delete(&sh, snap_exec); /* a touch catches a coasting wheel */
        sh.drag_from = sh.pos;
        sh.vy = 0;
    } else if (code == LV_EVENT_PRESSING) {
        uint32_t el = lv_tick_elaps(sh.last_tick);
        if (el > 0) sh.vy = 0.6f * sh.vy + 0.4f * (p.y - sh.last.y) / el; /* px per ms */
        if (abs(dy) > abs(dx)) {
            float pos = sh.drag_from - dy / ROW, lo = 0, hi = sh.n - 1;
            /* past either end it pulls back like a rubber band */
            if (pos < lo) pos = lo - (lo - pos) / (1 + (lo - pos) * 2);
            if (pos > hi) pos = hi + (pos - hi) / (1 + (pos - hi) * 2);
            sh.pos = pos;
            list_layout();
        }
    } else if (code == LV_EVENT_RELEASED) {
        if (dx > 90 && abs(dy) < dx) { /* swipe right: out of a group, or back to Pip */
            if (sh.group) group_leave();
            else snap_to((float)list_middle()), shell_home();
            return;
        }
        if (abs(dx) < 12 && abs(dy) < 12) {                                                  /* tap a row */
            int row = (int)roundf(sh.pos + (p.y - SCR / 2) / ROW);
            if (row == list_middle() && fabsf(sh.pos - row) < 0.1f) open_app(sh.lo + row);
            else if (row >= 0 && row < sh.n) snap_to((float)row);
            return;
        }
        if (lv_tick_elaps(sh.last_tick) > 60) sh.vy = 0; /* held still before letting go: no throw */
        /* where a wheel losing ~0.3% of its speed per ms would stop, rounded to a row */
        float target = roundf(sh.pos - sh.vy * 330 / ROW);
        target = fmaxf(0, fminf(sh.n - 1, target));
        float rows = fabsf(target - sh.pos);
        snap_ms(target, (uint32_t)fminf(1200, 260 + 110 * rows));
    }
}

/* ---------- the menu screen ---------- */

#define RING_R 176
#define RING_SM 56
#define RING_LG 80
#define RING_TAB 256
static int16_t ring_sin[RING_TAB], ring_cos[RING_TAB];
static int ring_trig_ok, ring_icons_dirty = 1, ring_focus_drawn = -2;
static uint32_t ring_drew;
static lv_draw_buf_t *ring_dim[32], *ring_near[32], *ring_hot[32];

static const char *app_hint(const char *id)
{
    static const struct { const char *id, *hint; } h[] = {
        {"clock", "время"}, {"care", "еда и голос"}, {"qr", "ваши ссылки"}, {"noise", "громкость вокруг"},
        {"timer", "обратный отсчёт"}, {"stopwatch", "круги"}, {"torch", "яркий экран"}, {"games", "змейка и сапёр"},
        {"style", "оформление"}, {"notify", "с телефона"}, {"music", "плеер"}, {"camera", "спуск затвора"},
        {"bt", "связь"}, {"remote", "слайды"}, {"weather", "с телефона"}, {"study", "конспект"},
        {"ball", "потряси"}, {"xo", "три в ряд"}, {"eight", "да или нет"}, {"coin", "орёл или решка"},
        {"dice", "бросок"}, {"maze", "наклон"}, {"snake", "змейка"}, {"mine", "мины"},
    };
    for (unsigned i = 0; i < sizeof h / sizeof h[0]; i++)
        if (!strcmp(h[i].id, id)) return h[i].hint;
    return "";
}

static void ring_trig_init(void)
{
    if (ring_trig_ok) return;
    for (int i = 0; i < RING_TAB; i++) {
        float a = i * 6.28318530718f / RING_TAB;
        ring_sin[i] = (int16_t)lroundf(sinf(a) * 1024);
        ring_cos[i] = (int16_t)lroundf(cosf(a) * 1024);
    }
    ring_trig_ok = 1;
}

static int ring_slot(int i, float pos, int n)
{
    int k = (int)lroundf((i - pos) * (RING_TAB / (float)n));
    k %= RING_TAB;
    if (k < 0) k += RING_TAB;
    return k;
}

static void ring_fill(lv_draw_buf_t *b, int icon, uint32_t color, int shade, int side)
{
    if (b) doodle_icon_565a8(icon, color, shade, b->data, (int)b->header.stride, side);
}

static void ring_prepare(void)
{
    int i;
    ring_trig_init();
    for (i = 0; i < app_total && i < 32; i++) {
        uint32_t col = app_col(i);
        int in = i >= sh.lo && i < sh.lo + sh.n;
        if (!in) {
            if (ring_dim[i]) icon_unsr(ring_dim[i]), lv_draw_buf_destroy(ring_dim[i]), ring_dim[i] = NULL;
            if (ring_near[i]) icon_unsr(ring_near[i]), lv_draw_buf_destroy(ring_near[i]), ring_near[i] = NULL;
            if (ring_hot[i]) icon_unsr(ring_hot[i]), lv_draw_buf_destroy(ring_hot[i]), ring_hot[i] = NULL;
            continue;
        }
        if (ring_dim[i] && ring_near[i] && ring_hot[i] && !ring_icons_dirty) continue;
        if (!ring_dim[i]) ring_dim[i] = lv_draw_buf_create(RING_SM, RING_SM, LV_COLOR_FORMAT_RGB565A8, 0);
        if (!ring_near[i]) ring_near[i] = lv_draw_buf_create(RING_SM, RING_SM, LV_COLOR_FORMAT_RGB565A8, 0);
        if (!ring_hot[i]) ring_hot[i] = lv_draw_buf_create(RING_LG, RING_LG, LV_COLOR_FORMAT_RGB565A8, 0);
        ring_fill(ring_dim[i], apps[i].icon, col, 96, RING_SM);
        ring_fill(ring_near[i], apps[i].icon, col, 176, RING_SM);
        ring_fill(ring_hot[i], apps[i].icon, col, 256, RING_LG);
    }
    ring_icons_dirty = 0;
}

static void ring_free(void)
{
    int i;
    for (i = 0; i < 32; i++) {
        if (ring_dim[i]) icon_unsr(ring_dim[i]), lv_draw_buf_destroy(ring_dim[i]), ring_dim[i] = NULL;
        if (ring_near[i]) icon_unsr(ring_near[i]), lv_draw_buf_destroy(ring_near[i]), ring_near[i] = NULL;
        if (ring_hot[i]) icon_unsr(ring_hot[i]), lv_draw_buf_destroy(ring_hot[i]), ring_hot[i] = NULL;
    }
    ring_icons_dirty = 1;
    ring_focus_drawn = -2;
}

static void ring_bind(bool on)
{
    int i;
    if (!sh.icons[0]) return;
    if (on) ring_prepare();
    for (i = 0; i < app_total && i < 32; i++) {
        lv_obj_t *img = sh.icons[i];
        int in;
        if (!img) continue;
        in = i >= sh.lo && i < sh.lo + sh.n;
        lv_image_set_scale(img, 256);
        lv_obj_set_style_opa(img, LV_OPA_COVER, 0); /* cover: RGB565A8 uses its own mask, not a second opacity */
        hex_bucket[i] = -1;
        if (!in) { lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN); continue; }
        if (on && ring_dim[i]) {
            lv_image_set_src(img, ring_dim[i]);
            lv_obj_set_size(img, RING_SM, RING_SM);
            lv_image_set_pivot(img, RING_SM / 2, RING_SM / 2);
        } else if (sh.style == MENU_CAROUSEL) {
            lv_image_set_src(img, disc_full(i));
            lv_obj_set_size(img, ICON, ICON);
            lv_image_set_pivot(img, ICON / 2, ICON / 2);
        }
    }
    ring_focus_drawn = -2;
}

static void ring_style_focus(int n, int focus)
{
    int i;
    for (i = 0; i < n; i++) {
        int dist = i - focus, app = sh.lo + i;
        if (dist < 0) dist = -dist;
        if (dist > n / 2) dist = n - dist;
        lv_obj_t *img = sh.icons[app];
        int near = dist == 1, hot = i == focus;
        lv_draw_buf_t *src = hot ? ring_hot[app] : near ? ring_near[app] : ring_dim[app];
        if (!img) continue;
        if (src) lv_image_set_src(img, src);
        lv_obj_set_size(img, hot ? RING_LG : RING_SM, hot ? RING_LG : RING_SM);
        lv_image_set_pivot(img, (hot ? RING_LG : RING_SM) / 2, (hot ? RING_LG : RING_SM) / 2);
    }
    lv_label_set_text(sh.name, th_label(apps[sh.lo + focus].name));
    lv_obj_set_style_text_color(sh.name, lv_color_hex(th->text), 0);
    if (sh.hint) {
        lv_label_set_text(sh.hint, th_label(app_hint(apps[sh.lo + focus].id)));
        lv_obj_set_style_text_color(sh.hint, lv_color_hex(th->dim), 0);
        lv_obj_remove_flag(sh.hint, LV_OBJ_FLAG_HIDDEN);
    }
    ring_focus_drawn = focus;
}

static void ring_layout(void)
{
    int n = sh.n > 0 ? sh.n : 1, focus = ring_focus(sh.pos, n), i;
    if (!ring_trig_ok) ring_prepare();
    if (focus != ring_focus_drawn) { /* colours, labels, and one click — not on every finger sample */
        ring_style_focus(n, focus);
        menu_detent(focus);
    }
    for (i = 0; i < n && sh.lo + i < app_total; i++) {
        int k = ring_slot(i, sh.pos, n), rad = i == focus ? RING_R - 30 : RING_R, sz = i == focus ? RING_LG : RING_SM;
        int x = (ring_sin[k] * rad) >> 10, y = -((ring_cos[k] * rad) >> 10);
        int px = SCR / 2 + x - sz / 2, py = SCR / 2 + y - sz / 2;
        lv_obj_t *img = sh.icons[sh.lo + i];
        if (!img) continue;
        if (lv_obj_has_flag(img, LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
        if (lv_obj_get_x(img) != px || lv_obj_get_y(img) != py) lv_obj_set_pos(img, px, py);
    }
    {
        lv_obj_t *seq[32];
        float key[32];
        int m = 0;
        for (i = 0; i < n && sh.lo + i < app_total && m < 32; i++) {
            int dist = i - focus;
            if (dist < 0) dist = -dist;
            if (dist > n / 2) dist = n - dist;
            if (!sh.icons[sh.lo + i] || lv_obj_has_flag(sh.icons[sh.lo + i], LV_OBJ_FLAG_HIDDEN)) continue;
            key[m] = -(float)dist; /* nearer the enlarged icon, then the enlarged one itself, in front */
            seq[m++] = sh.icons[sh.lo + i];
        }
        lift_end(seq, key, m);
    }
}

/* ring_focus() is 0..n-1. A clockwise drag makes pos negative, so the wrapped index sits almost a full
   turn away and the snap animation spins back through the icon the finger started on. Stay on the same icon
   by the representative closest to where the finger actually is. */
static float pos_near(float pos, int n)
{
    int f;
    float laps;
    if (n <= 0) return 0;
    f = ring_focus(pos, n);
    laps = roundf((pos - (float)f) / (float)n);
    return (float)f + laps * (float)n;
}

static void ring_input(lv_event_code_t code, lv_point_t p)
{
    float dx = p.x - SCR / 2.0f, dy = p.y - SCR / 2.0f, rad = sqrtf(dx * dx + dy * dy);
    if (code == LV_EVENT_PRESSED) {
        lv_anim_delete(&sh, snap_exec); /* a finger catches a snap that was still running back */
        sh.drag_from = sh.pos;
    }
    else if (code == LV_EVENT_PRESSING && rad > 90) {
        float a0 = atan2f(sh.last.x - SCR / 2.0f, -(sh.last.y - SCR / 2.0f));
        float a1 = atan2f(dx, -dy), d = a1 - a0;
        if (d > 3.1416f) d -= 6.2832f;
        if (d < -3.1416f) d += 6.2832f;
        sh.pos -= d / (6.28318530718f / (sh.n > 0 ? sh.n : 1));
        if (lv_tick_elaps(ring_drew) < 33) return; /* ~30 fps: the QSPI panel cannot usefully take more */
        ring_drew = lv_tick_get();
        ring_layout();
    } else if (code == LV_EVENT_RELEASED) {
        int down = p.y - sh.press.y, side = p.x - sh.press.x;
        if (sh.press.y < 130 && down > 70 && abs(side) < 80) { /* swipe down: out of the games, or back to Pip */
            snap_to(pos_near(sh.pos, sh.n > 0 ? sh.n : 1));
            if (sh.group) group_leave();
            else shell_home();
            return;
        }
        if (abs(side) < 18 && abs(down) < 18) {
            int f = ring_focus(sh.pos, sh.n);
            int k = ring_slot(f, sh.pos, sh.n > 0 ? sh.n : 1);
            int cx = SCR / 2 + ((ring_sin[k] * (RING_R - 30)) >> 10);
            int cy = SCR / 2 - ((ring_cos[k] * (RING_R - 30)) >> 10);
            if (rad < 78 || hypotf(p.x - cx, p.y - cy) < 60) { open_app(sh.lo + f); return; }
        }
        snap_to(pos_near(sh.pos, sh.n > 0 ? sh.n : 1));
    }
}

static void layout(void)
{
    if (sh.style == MENU_HONEYCOMB) hex_layout();
    else if (sh.style == MENU_CAROUSEL) car_layout();
    else if (sh.style == MENU_RING) ring_layout();
    else list_layout();
}

static int finger; /* a second RELEASED (no new press) must not snap again from a half-played animation */
static void menu_input(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    if (code == LV_EVENT_PRESSED) sh.press = p, sh.press_tick = lv_tick_get(), finger = 1;
    if (code == LV_EVENT_RELEASED && !finger) {
        sh.last = p, sh.last_tick = lv_tick_get();
        return;
    }
    if (code == LV_EVENT_RELEASED) finger = 0;
    if (sh.style == MENU_HONEYCOMB) hex_input(code, p);
    else if (sh.style == MENU_CAROUSEL) car_input(code, p);
    else if (sh.style == MENU_RING) ring_input(code, p);
    else list_input(code, p);
    sh.last = p, sh.last_tick = lv_tick_get();
}

static int menu_pick = -1;
static void (*menu_save)(void);
void shell_on_menu(void (*cb)(void)) { menu_save = cb; }
int shell_menu_pick(void) { return menu_pick; }
void shell_menu_load(int style)
{
    /* an old "-1, follow the theme" is the same as the list under Приборка: keep that concrete value */
    if (style < 0 || style > MENU_RING) style = th->menu;
    if (style < 0 || style > MENU_RING) style = MENU_LIST;
    menu_pick = style;
}
void shell_choose_menu(int style)
{
    shell_menu_load(style);
    shell_set_menu_style(menu_pick);
    if (menu_save) menu_save(); /* the firmware posts a delayed NVS write; it must not commit here */
}

void shell_set_menu_style(int style)
{
    if (style < 0 || style > MENU_RING) style = MENU_LIST;
    {
        int was = sh.style;
        sh.style = style;
        if (style == MENU_HONEYCOMB && was != MENU_HONEYCOMB && !sh.group) hex_anim_open();
    }
    sh.vx = sh.vy = 0;
    if (style != MENU_RING) ring_free();
    if (style != MENU_HONEYCOMB) hex_free();
    if (style == MENU_CAROUSEL) icons_build(); /* the 150 px discs; the ring and the honeycomb bake their own */
    ring_bind(style == MENU_RING);
    bool list = style == MENU_LIST;
    for (int i = 0; i < app_total; i++) {
        int in = i >= sh.lo && i < sh.lo + sh.n;
        if (sh.icons[i]) lv_obj_set_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN, list || !in || (style == MENU_HONEYCOMB && menu_weather(i)));
        lv_obj_set_flag(sh.rows[i], LV_OBJ_FLAG_HIDDEN, !list || !in);
    }
    lv_obj_set_flag(sh.marker, LV_OBJ_FLAG_HIDDEN, !list);
    lv_obj_set_flag(sh.lens, LV_OBJ_FLAG_HIDDEN, !list);
    lv_obj_set_flag(sh.chrome, LV_OBJ_FLAG_HIDDEN, !(list && TH_TERMINAL));
    lv_obj_set_flag(sh.name, LV_OBJ_FLAG_HIDDEN, list);
    if (sh.hint) {
        lv_obj_set_flag(sh.hint, LV_OBJ_FLAG_HIDDEN, style != MENU_RING);
        lv_obj_set_style_text_font(sh.hint, th->small, 0);
        lv_obj_set_style_text_color(sh.hint, lv_color_hex(th->dim), 0);
    }
    if (sh.stat[0]) lv_obj_set_flag(sh.stat[0], LV_OBJ_FLAG_HIDDEN, style != MENU_HONEYCOMB || sh.group);
    if (style == MENU_RING) {
        lv_obj_align(sh.name, LV_ALIGN_CENTER, 0, -18);
        if (sh.hint) lv_obj_align(sh.hint, LV_ALIGN_CENTER, 0, 24);
    } else lv_obj_align(sh.name, LV_ALIGN_TOP_MID, 0, style == MENU_HONEYCOMB ? 396 : CAR_Y + ICON / 2 + 22);
    lv_obj_set_style_text_font(sh.name, style == MENU_HONEYCOMB ? th->small : style == MENU_RING ? th->body : th->body, 0);
    if (list) sh.pos = (float)list_middle(), sh.tick_row = list_middle(); /* no click for setting it */
    menu_detent_arm(style == MENU_RING ? ring_focus(sh.pos, sh.n > 0 ? sh.n : 1)
                    : style == MENU_CAROUSEL ? car_middle() : list_middle());
    layout();
    bat_chip_sync();
}

static void chrome_build(void) /* the terminal's header, hints and scroll cells, for what the list shows */
{
    lv_obj_clean(sh.chrome);
    if (!TH_TERMINAL) return;
    sh.head = th_header(sh.chrome, "", 56); /* under the battery; the rule follows 26 px down */
    th_footer(sh.chrome, sh.group ? TH_UP " открыть   " TH_DOWN " назад" : TH_UP " открыть   " TH_DOWN " пип", 392);
    int top = SCR / 2 - (sh.n * 11 - 2) / 2;
    for (int i = 0; i < sh.n; i++) sh.scroll_cells[i] = (th_cell_t){405, (int16_t)(top + i * 11), 9, 9, th->off};
    sh.scroll = th_cells(sh.chrome, sh.scroll_cells, sh.n);
}

/* a group (the games) takes the list's place; pos: the row to land on */
static void group_enter(const char *id, int pos)
{
    int i;
    if (!sh.group) sh.saved_pos = sh.pos;
    sh.group = id, sh.lo = -1, sh.n = 0;
    for (i = app_count; i < app_total; i++)
        if (apps[i].group && !strcmp(apps[i].group, id)) sh.lo = sh.lo < 0 ? i : sh.lo, sh.n++;
    sh.pos = (float)pos, sh.tick_row = pos;
    sh.pan_x = sh.pan_y = sh.vx = sh.vy = 0;
    ring_focus_drawn = -2;
    hex_focus_drawn = -2;
    chrome_build();
    if (sh.style == MENU_RING) ring_bind(true);
    else if (sh.style != MENU_LIST) ring_bind(false);
    menu_detent_arm(sh.style == MENU_RING ? ring_focus(sh.pos, sh.n > 0 ? sh.n : 1) : pos);
    layout();
}

static void group_leave(void)
{
    int i;
    sh.group = NULL, sh.lo = 0, sh.n = app_count;
    sh.pos = sh.saved_pos, sh.tick_row = (int)sh.saved_pos;
    sh.pan_x = sh.pan_y = sh.vx = sh.vy = 0;
    ring_focus_drawn = -2;
    hex_focus_drawn = -2;
    for (i = 0; i < 32; i++) hex_bucket[i] = -1;
    chrome_build();
    if (sh.style == MENU_RING) ring_bind(true);
    else if (sh.style != MENU_LIST) ring_bind(false);
    menu_detent_arm(sh.style == MENU_RING ? ring_focus(sh.pos, sh.n > 0 ? sh.n : 1)
                    : sh.style == MENU_CAROUSEL ? car_middle() : (int)sh.pos);
    layout();
}

static bool group_owner(int i) /* some apps are listed under this one */
{
    for (int k = app_count; k < app_total; k++)
        if (apps[k].group && !strcmp(apps[k].group, apps[i].id)) return true;
    return false;
}

/* repaint the menu for the current theme: background, icon style, fonts, the list rows */
static void restyle_menu(void)
{
    th_screen(sh.menu_scr);
    icons_stale = true; /* drawn when a menu style that shows them comes up */
    ring_icons_dirty = true;
    hex_dirty = true;
    for (int i = 0; i < app_total; i++) {
        lv_obj_set_style_image_recolor(sh.lens_rows[i], lv_color_hex(TH_TERMINAL ? th->bg : th->text), 0);
        lv_image_set_src(sh.rows[i], NULL), lv_image_set_src(sh.lens_rows[i], NULL); /* the masks are about to change */
    }
    rows_build();
    lv_obj_set_style_bg_opa(sh.lens, TH_TERMINAL ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(sh.lens, lv_color_hex(th->text), 0);
    lv_obj_set_style_bg_color(sh.lens_cursor, lv_color_hex(th->bg), 0);
    chrome_build();
    lv_obj_set_style_bg_color(sh.marker, lv_color_hex(th->accent), 0);
    lv_obj_set_style_text_color(sh.name, lv_color_hex(th->text), 0);
    if (sh.bat_body) {
        lv_obj_set_style_border_color(sh.bat_body, lv_color_hex(th->dim), 0);
        lv_obj_set_style_bg_color(sh.bat_body, lv_color_hex(th->bg), 0);
        lv_obj_set_style_bg_color(sh.bat_nub, lv_color_hex(th->dim), 0);
        lv_obj_set_style_text_font(sh.bat_bolt, th->small, 0);
    }
    shell_set_menu_style(menu_pick < 0 ? th->menu : menu_pick);
}

/* load a screen: the terminal scans it in top-down, the other themes slide or fade */
static void go(lv_obj_t *scr, lv_screen_load_anim_t anim, uint32_t ms, bool delete_old)
{
    if (!TH_TERMINAL) { lv_screen_load_anim(scr, anim, ms, 0, delete_old); return; }
    lv_obj_t *old = lv_screen_active();
    th_wipe(scr, lv_color_to_u32(lv_obj_get_style_bg_color(scr, 0)) & 0xFFFFFF);
    if (delete_old && old != scr) lv_obj_delete_async(old);
}

static void show_menu(lv_screen_load_anim_t anim)
{
    if (sh.style == MENU_HONEYCOMB && !sh.group) hex_anim_open();
    layout();
    go(sh.menu_scr, anim, 250, false);
}

/* ---------- apps ---------- */

static void back_to_menu(void);

static void app_gesture(lv_event_t *e)
{
    (void)e;
    if (sh.open >= 0 && apps[sh.open].vertical) return;
    if (lv_indev_get_gesture_dir(lv_indev_active()) == LV_DIR_BOTTOM) back_to_menu();
}

static void close_app(void)
{
    if (sh.open < 0) return;
    if (apps[sh.open].close) apps[sh.open].close();
    sh.open = -1;
}

static void open_app(int i)
{
    if (group_owner(i)) { /* every menu style lists the games with its own launcher */
        group_enter(apps[i].id, 0);
        if (lv_screen_active() != sh.menu_scr) show_menu(LV_SCREEN_LOAD_ANIM_FADE_IN);
        return;
    }
    lv_obj_t *old = sh.open >= 0 ? sh.app_scr : NULL; /* jumping from one app straight into another */
    close_app();
    sh.open = i;
    sh.app_scr = lv_obj_create(NULL);
    th_screen(sh.app_scr);
    lv_obj_remove_flag(sh.app_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_font(sh.app_scr, th->body, 0);
    lv_obj_set_style_text_color(sh.app_scr, lv_color_hex(th->text), 0);
    lv_obj_add_event_cb(sh.app_scr, app_gesture, LV_EVENT_GESTURE, NULL);
    apps[i].open(sh.app_scr);
    if (TH_TERMINAL) { /* the hints say how back works */
        go(sh.app_scr, LV_SCREEN_LOAD_ANIM_NONE, 0, false);
        if (old) lv_obj_delete_async(old);
        return;
    }
    if (apps[i].vertical) { lv_screen_load_anim(sh.app_scr, LV_SCREEN_LOAD_ANIM_FADE_IN, 200, 0, old != NULL); return; } /* no pull-down */
    lv_obj_t *pill = lv_obj_create(sh.app_scr); /* "pull down to go back" handle */
    lv_obj_remove_style_all(pill);
    lv_obj_set_size(pill, 44, 5);
    lv_obj_set_style_radius(pill, 3, 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_50, 0);
    lv_obj_set_style_bg_color(pill, lv_color_hex(th->dim), 0);
    lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, 14);
    lv_screen_load_anim(sh.app_scr, LV_SCREEN_LOAD_ANIM_FADE_IN, 200, 0, old != NULL); /* the replaced app goes after */
}

static void back_to_menu(void)
{
    if (sh.open < 0) return;
    const char *group = apps[sh.open].group;
    int i = sh.open;
    close_app();
    if (group) { /* back to the games picker, on this game, in whatever style is current */
        int lo = i;
        while (lo > app_count && apps[lo - 1].group && !strcmp(apps[lo - 1].group, group)) lo--;
        group_enter(group, i - lo);
    }
    layout();
    go(sh.menu_scr, LV_SCREEN_LOAD_ANIM_MOVE_BOTTOM, 250, true); /* the app's screen goes when the slide is done */
}

/* ---------- navigation ---------- */

bool shell_open(const char *id)
{
    for (int i = 0; i < app_total; i++)
        if (!strcmp(apps[i].id, id)) {
            if (i < app_count) {
                if (sh.group) group_leave();
                sh.pos = (float)i, sh.pan_x = -sh.hx[i], sh.pan_y = -sh.hy[i];
            } /* a grouped one leaves the menu where it was */
            layout();
            open_app(i);
            return true;
        }
    return false;
}

void shell_set_theme(int theme)
{
    theme_select(theme);
    lv_obj_t *app = sh.open >= 0 ? sh.app_scr : NULL;
    close_app();
    restyle_menu();
    if (app) { /* picked inside the Style app: land in the restyled menu at once, then drop the app's screen.
                  (A fade plus a delayed delete raced: restyling blocks for a moment, both timers came due together and
                  the screen was freed while the fade still used it - LVGL then spun on a dead object.) */
        lv_screen_load(sh.menu_scr);
        lv_obj_delete_async(app);
    }
}

/* The panel is about to write new firmware: say so on top of everything. The chip then sits in the flasher and draws
   nothing, but the panel keeps its last frame, so this stays on the glass until the new firmware boots. */
void shell_updating(void)
{
    if (sh.updating) return;
    sh.updating = true;
    pip_wake();
    lv_obj_t *o = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, SCR, SCR);
    th_screen(o);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE); /* swallows touches */
    th_text_at(o, th->title ? th->title : th->body, th->text, th_label("Обновление"), -1, 176);
    th_text_at(o, th->small, th->accent, th_label("Не отключай кабель"), -1, 252);
}

void shell_home(void)
{
    if (lv_screen_active() == sh.pip_scr) return;
    if (!hex_leaving && !sh.group && sh.style == MENU_HONEYCOMB && lv_screen_active() == sh.menu_scr) {
        hex_phase = 2; /* shrink toward the middle, then leave */
        hex_phase_t = lv_tick_get();
        hex_after = 1;
        return;
    }
    hex_leaving = 0;
    if (sh.group) group_leave(); /* the menu comes back as the menu */
    bool app = sh.open >= 0;
    close_app();
    go(sh.pip_scr, LV_SCREEN_LOAD_ANIM_MOVE_BOTTOM, 250, app); /* an app screen is deleted after */
}

/* Top (PWR): Pip -> menu -> the focused item; on the passkey it confirms. Bottom (BOOT):
   back out of an app to the menu, and out of the menu to Pip. A press that wakes a dark screen does nothing else. */
void shell_button(int id)
{
    bool dark = !pip_display_on();
    pip_seen();
    if (voice_find_active()) { voice_find_stop_why(dark ? "wake" : "button"); return; } /* a press stops the search alarm */
    if (dark) return; /* the press that wakes the screen does nothing else */
    if (phone_button(id)) return; /* a call, the pairing or a banner answers first */
    lv_obj_t *now = lv_screen_active();
    if (now == sh.pip_scr) {
        if (id == PIP_BTN_PWR) show_menu(LV_SCREEN_LOAD_ANIM_FADE_IN);
        else pip_meet();
    } else if (now == sh.menu_scr) {
        if (id == PIP_BTN_PWR) {
            if (sh.style == MENU_HONEYCOMB && !sh.group) {
                int is_cell = 0, f = hex_nearest(&is_cell);
                if (is_cell) { if (f == 0) open_weather_cell(); }
                else open_app(f);
            } else open_app(sh.style == MENU_HONEYCOMB ? hex_focus() : sh.style == MENU_LIST ? sh.lo + list_middle()
                            : sh.style == MENU_RING ? sh.lo + ring_focus(sh.pos, sh.n) : sh.lo + car_middle());
        }
        else if (sh.group) group_leave(); /* out of the games first */
        else shell_home();
    } else if (sh.open >= 0) {
        if (!(apps[sh.open].button && apps[sh.open].button(id))) back_to_menu();
    }
}

static void from_pip(int dir)
{
    if (dir > 0) { /* finger moving right: Music. Bottom button (and a left flick on the empty player) comes back. */
        shell_open("music");
        return;
    }
    show_menu(sh.style == MENU_HONEYCOMB ? LV_SCREEN_LOAD_ANIM_FADE_IN : LV_SCREEN_LOAD_ANIM_MOVE_LEFT);
}

void shell_time(int64_t unix_s, int tz_min)
{
    sh.now = unix_s;
    sh.tz = tz_min;
    weather_clock(unix_s);
    pip_time(unix_s, tz_min);
}

void shell_button_up(int id)
{
    if (sh.open >= 0 && apps[sh.open].button_up) apps[sh.open].button_up(id);
}

void shell_gyro(float gx, float gy, float gz, float dt)
{
    if (sh.open >= 0 && apps[sh.open].gyro) apps[sh.open].gyro(gx, gy, gz, dt);
}

void shell_imu(float ax, float ay, float az, float dt)
{
    bool awake = sh.open >= 0 && apps[sh.open].awake;
    pip_hold_awake(awake || sh.updating);
    if (!pip_display_on() && lv_screen_active() != sh.pip_scr && !awake && !phone_where()) shell_home(); /* asleep: back to his face */
    pip_shake_ok(sh.open < 0 || !apps[sh.open].imu); /* shaking a die is not shaking him */
    pip_imu(ax, ay, az, dt);
    if (sh.open >= 0 && apps[sh.open].imu) apps[sh.open].imu(ax, ay, az, dt);
}

void shell_create(void)
{
    sh.pip_scr = lv_screen_active();
    pip_create(sh.pip_scr);
    pip_on_swipe(from_pip);

    sh.menu_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(sh.menu_scr, LV_OBJ_FLAG_SCROLLABLE);
    /* 150 px discs wait until the carousel or a phone screen asks; the list and the face do not keep them */
    /* Clock stays in the middle. The live weather cell keeps the last seat of the first ring
       (so care, the old neighbour, does not move) and stands in for the weather app, which is
       not given a second disc. Later apps close up, so that seat is not a hole. */
    float sx[32] = {0}, sy[32] = {0};
    int slots = app_count > 32 ? 32 : app_count, place = 0;
    hex_spiral(sx, sy, slots);
    for (int i = 0; i < app_count; i++) {
        int slot;
        if (menu_weather(i)) { sh.hx[i] = 10000; sh.hy[i] = 10000; continue; }
        slot = place < 5 ? place : place + 1;
        sh.hx[i] = sx[slot], sh.hy[i] = sy[slot];
        place++;
    }
    cell_hx[0] = sx[5], cell_hy[0] = sy[5];
    sh.min_x = sh.min_y = 1e9f, sh.max_x = sh.max_y = -1e9f;
    for (int i = 0; i < app_count; i++) {
        if (menu_weather(i)) continue;
        sh.min_x = fminf(sh.min_x, sh.hx[i]), sh.max_x = fmaxf(sh.max_x, sh.hx[i]);
        sh.min_y = fminf(sh.min_y, sh.hy[i]), sh.max_y = fmaxf(sh.max_y, sh.hy[i]);
    }
    sh.min_x = fminf(sh.min_x, cell_hx[0]), sh.max_x = fmaxf(sh.max_x, cell_hx[0]);
    sh.min_y = fminf(sh.min_y, cell_hy[0]), sh.max_y = fmaxf(sh.max_y, cell_hy[0]);
    sh.lo = 0, sh.n = app_count;
    for (int i = 0; i < app_total && i < 32; i++) {
        sh.icons[i] = lv_image_create(sh.menu_scr);
        lv_image_set_src(sh.icons[i], sh.sprites[apps[i].icon]);
        lv_image_set_pivot(sh.icons[i], ICON / 2, ICON / 2);
        if (i >= app_count) lv_obj_add_flag(sh.icons[i], LV_OBJ_FLAG_HIDDEN);
        sh.rows[i] = lv_image_create(sh.menu_scr); /* a tinted alpha mask, see rows_build */
        lv_obj_set_style_image_recolor_opa(sh.rows[i], LV_OPA_COVER, 0);
    }
    sh.stat[0] = lv_image_create(sh.menu_scr);
    lv_obj_add_flag(sh.stat[0], LV_OBJ_FLAG_HIDDEN);
    sh.lens = lv_obj_create(sh.menu_scr); /* clips its own copy of the rows: whatever passes through reads big */
    lv_obj_remove_style_all(sh.lens);
    lv_obj_set_size(sh.lens, LENS_W, LENS_H);
    lv_obj_set_pos(sh.lens, LENS_X, (SCR - LENS_H) / 2);
    lv_obj_remove_flag(sh.lens, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < app_total; i++) {
        sh.lens_rows[i] = lv_image_create(sh.lens);
        lv_obj_set_style_image_recolor_opa(sh.lens_rows[i], LV_OPA_COVER, 0);
    }
    sh.lens_cursor = th_cursor(sh.lens, 12, 28, 0);
    sh.chrome = lv_obj_create(sh.menu_scr);
    lv_obj_remove_style_all(sh.chrome);
    lv_obj_set_size(sh.chrome, SCR, SCR);
    lv_obj_remove_flag(sh.chrome, LV_OBJ_FLAG_CLICKABLE);
    sh.marker = lv_obj_create(sh.menu_scr); /* the dial's pointer on the left */
    lv_obj_remove_style_all(sh.marker);
    lv_obj_set_size(sh.marker, 14, 14);
    lv_obj_set_style_radius(sh.marker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(sh.marker, LV_OPA_COVER, 0);
    lv_obj_align(sh.marker, LV_ALIGN_LEFT_MID, 62, 0);
    sh.name = lv_label_create(sh.menu_scr);
    sh.hint = lv_label_create(sh.menu_scr);
    lv_obj_set_style_text_color(sh.hint, lv_color_hex(0xA3A09A), 0);
    lv_obj_add_flag(sh.hint, LV_OBJ_FLAG_HIDDEN);
    sh.bat = lv_obj_create(sh.menu_scr); /* body, fill, digits, bolt; the nub sits on the right */
    lv_obj_remove_style_all(sh.bat);
    lv_obj_set_size(sh.bat, BAT_BODY_W + 8, BAT_BODY_H);
    /* clickable so a disc sliding underneath is not opened by a tap on the chip */
    lv_obj_align(sh.bat, LV_ALIGN_TOP_MID, 0, 8); /* the round top still has room for this width */
    sh.bat_body = lv_obj_create(sh.bat);
    lv_obj_remove_style_all(sh.bat_body);
    lv_obj_set_size(sh.bat_body, BAT_BODY_W, BAT_BODY_H);
    lv_obj_set_style_radius(sh.bat_body, 7, 0);
    lv_obj_set_style_border_width(sh.bat_body, BAT_BORDER, 0);
    lv_obj_set_style_border_color(sh.bat_body, lv_color_hex(0x8E8E93), 0);
    lv_obj_set_style_bg_opa(sh.bat_body, LV_OPA_COVER, 0); /* covers whatever sits behind the top of the menu */
    lv_obj_set_style_bg_color(sh.bat_body, lv_color_hex(0x000000), 0);
    lv_obj_set_style_pad_all(sh.bat_body, BAT_PAD, 0);
    lv_obj_remove_flag(sh.bat_body, LV_OBJ_FLAG_CLICKABLE);
    sh.bat_fill = lv_obj_create(sh.bat_body);
    lv_obj_remove_style_all(sh.bat_fill);
    lv_obj_set_size(sh.bat_fill, 2, BAT_INNER_W > 0 ? BAT_BODY_H - 2 * BAT_BORDER - 2 * BAT_PAD : 8);
    lv_obj_set_style_radius(sh.bat_fill, 3, 0);
    lv_obj_set_style_bg_opa(sh.bat_fill, LV_OPA_COVER, 0);
    lv_obj_align(sh.bat_fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_remove_flag(sh.bat_fill, LV_OBJ_FLAG_CLICKABLE);
    sh.bat_pct = lv_label_create(sh.bat_body);
    lv_obj_set_style_text_font(sh.bat_pct, &font_bat_18, 0);
    lv_obj_set_style_text_color(sh.bat_pct, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_align(sh.bat_pct, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_remove_flag(sh.bat_pct, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(sh.bat_pct, LV_ALIGN_CENTER, 0, 0);
    sh.bat_bolt = lv_label_create(sh.bat_body); /* Font Awesome bolt, already in the theme fonts */
    lv_obj_set_style_text_font(sh.bat_bolt, th->small, 0);
    lv_obj_set_style_text_color(sh.bat_bolt, lv_color_hex(0xFFE14A), 0);
    lv_label_set_text(sh.bat_bolt, "\xEF\x83\xA7");
    lv_obj_align(sh.bat_bolt, LV_ALIGN_RIGHT_MID, 2, 0);
    lv_obj_remove_flag(sh.bat_bolt, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(sh.bat_bolt, LV_OBJ_FLAG_HIDDEN);
    sh.bat_nub = th_box(sh.bat, BAT_BODY_W + 1, (BAT_BODY_H - 14) / 2, 6, 14, 2, 0x8E8E93);
    bat_show();
    lv_obj_add_flag(sh.menu_scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sh.menu_scr, menu_input, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(sh.menu_scr, menu_input, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(sh.menu_scr, menu_input, LV_EVENT_RELEASED, NULL);
    sh.glide = lv_timer_create(hex_glide, 33, NULL);
    restyle_menu();
    apps_init();
}
