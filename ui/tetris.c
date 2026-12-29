#include "tetris.h"
#include <stdint.h>
#include <string.h>

/* 7 pieces, 4 rotations, 4x4 masks, bit 0 is the left of the top row. */
static const uint16_t MASK[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444}, /* I */
    {0x8E00, 0x6440, 0x0E20, 0x44C0}, /* J */
    {0x2E00, 0x4460, 0x0E80, 0xC440}, /* L */
    {0x6600, 0x6600, 0x6600, 0x6600}, /* O */
    {0x6C00, 0x4620, 0x06C0, 0x8C40}, /* S */
    {0x4E00, 0x4640, 0x0E40, 0x4C40}, /* T */
    {0xC600, 0x2640, 0x0C60, 0x4C80}, /* Z */
};

static struct {
    uint8_t cell[TETRIS_H][TETRIS_W];
    int type, rot, x, y, next, score, lines, level, best, dead;
    unsigned rng;
    void (*on_best)(int);
} g;

static unsigned rnd(void) { g.rng = g.rng * 1664525u + 1013904223u; return g.rng >> 16; }

static int occupied(int type, int rot, int x, int y, int cx, int cy)
{
    uint16_t m = MASK[type][rot & 3];
    for (int i = 0; i < 16; i++) {
        if (!(m & (0x8000 >> i))) continue;
        if (x + (i & 3) == cx && y + (i >> 2) == cy) return 1;
    }
    return 0;
}

static int hits(int type, int rot, int x, int y)
{
    uint16_t m = MASK[type][rot & 3];
    for (int i = 0; i < 16; i++) {
        int cx, cy;
        if (!(m & (0x8000 >> i))) continue;
        cx = x + (i & 3), cy = y + (i >> 2);
        if (cx < 0 || cx >= TETRIS_W || cy >= TETRIS_H) return 1;
        if (cy >= 0 && g.cell[cy][cx]) return 1;
    }
    return 0;
}

static void spawn(void)
{
    g.type = g.next;
    g.next = (int)(rnd() % 7);
    g.rot = 0, g.x = 3, g.y = 0;
    if (hits(g.type, g.rot, g.x, g.y)) g.dead = 1;
}

static void remember(void)
{
    if (g.score > g.best) {
        g.best = g.score;
        if (g.on_best) g.on_best(g.best);
    }
}

static int lock_piece(void)
{
    uint16_t m = MASK[g.type][g.rot & 3];
    int cleared = 0;
    for (int i = 0; i < 16; i++) {
        int cx, cy;
        if (!(m & (0x8000 >> i))) continue;
        cx = g.x + (i & 3), cy = g.y + (i >> 2);
        if (cy >= 0 && cy < TETRIS_H && cx >= 0 && cx < TETRIS_W) g.cell[cy][cx] = (uint8_t)(g.type + 1);
    }
    for (int y = TETRIS_H - 1; y >= 0; y--) {
        int full = 1;
        for (int x = 0; x < TETRIS_W; x++) if (!g.cell[y][x]) full = 0;
        if (!full) continue;
        memmove(&g.cell[1], &g.cell[0], (size_t)y * sizeof g.cell[0]);
        memset(&g.cell[0], 0, sizeof g.cell[0]);
        cleared++, y++;
    }
    if (cleared) {
        static const int pts[5] = {0, 100, 300, 500, 800};
        g.lines += cleared;
        g.score += pts[cleared] * g.level;
        g.level = 1 + g.lines / 10;
        remember();
    }
    spawn();
    return g.dead ? -1 : 0;
}

void tetris_reset(unsigned seed)
{
    void (*cb)(int) = g.on_best;
    int best = g.best;
    memset(&g, 0, sizeof g);
    g.on_best = cb, g.best = best, g.rng = seed ? seed : 1, g.level = 1;
    g.next = (int)(rnd() % 7);
    spawn();
}

int tetris_move(int dx)
{
    if (g.dead || !dx) return 0;
    if (hits(g.type, g.rot, g.x + dx, g.y)) return 0;
    g.x += dx;
    return 1;
}

int tetris_rotate(void)
{
    static const int kick[] = {0, -1, 1, -2, 2};
    int rot;
    if (g.dead) return 0;
    rot = (g.rot + 1) & 3;
    for (unsigned i = 0; i < sizeof kick / sizeof kick[0]; i++) {
        if (!hits(g.type, rot, g.x + kick[i], g.y)) {
            g.rot = rot, g.x += kick[i];
            return 1;
        }
    }
    return 0;
}

int tetris_soft(void)
{
    if (g.dead) return -1;
    if (!hits(g.type, g.rot, g.x, g.y + 1)) { g.y++; return 1; }
    return lock_piece();
}

int tetris_hard(void)
{
    int n = 0;
    if (g.dead) return -1;
    while (!hits(g.type, g.rot, g.x, g.y + 1)) g.y++, n++;
    return lock_piece() < 0 ? -1 : n;
}

int tetris_tick(void) { return tetris_soft(); }
int tetris_dead(void) { return g.dead; }
int tetris_score(void) { return g.score; }
int tetris_lines(void) { return g.lines; }
int tetris_level(void) { return g.level; }
int tetris_best(void) { return g.best; }
void tetris_set_best(int v) { g.best = v; }
void tetris_on_best(void (*cb)(int best)) { g.on_best = cb; }
int tetris_next(void) { return g.next + 1; }
int tetris_next_cell(int x, int y)
{
    if (x < 0 || y < 0 || x > 3 || y > 3) return 0;
    return (MASK[g.next][0] & (0x8000 >> (y * 4 + x))) ? 1 : 0;
}

int tetris_cell(int x, int y)
{
    if (x < 0 || y < 0 || x >= TETRIS_W || y >= TETRIS_H) return 0;
    if (!g.dead && occupied(g.type, g.rot, g.x, g.y, x, y)) return g.type + 1;
    return g.cell[y][x];
}

void tetris_test_set(int x, int y, int v)
{
    if (x >= 0 && y >= 0 && x < TETRIS_W && y < TETRIS_H) g.cell[y][x] = (uint8_t)v;
}

void tetris_test_piece(int type, int rot, int x, int y)
{
    g.type = type, g.rot = rot, g.x = x, g.y = y, g.dead = 0;
}
