#include "mine.h"
#include <stdint.h>
#include <string.h>

static struct {
    uint8_t bomb[MINE_N * MINE_N];
    uint8_t open[MINE_N * MINE_N];
    uint8_t flag[MINE_N * MINE_N];
    uint8_t num[MINE_N * MINE_N];
    int placed, opened, flags, time, over, best;
    unsigned rng;
    void (*on_best)(int);
} m;

static unsigned rnd(void) { m.rng = m.rng * 1664525u + 1013904223u; return m.rng >> 16; } /* low bits of this LCG cycle */
static int at(int x, int y) { return y * MINE_N + x; }

static void place(int sx, int sy)
{
    int n = 0, x, y, k;
    while (n < MINE_BOMBS) {
        x = (int)(rnd() % MINE_N), y = (int)(rnd() % MINE_N);
        if ((x == sx && y == sy) || m.bomb[at(x, y)]) continue;
        m.bomb[at(x, y)] = 1, n++;
    }
    for (y = 0; y < MINE_N; y++)
        for (x = 0; x < MINE_N; x++) {
            int c = 0;
            for (k = 0; k < 9; k++) {
                int nx = x + k % 3 - 1, ny = y + k / 3 - 1;
                if (k == 4 || nx < 0 || ny < 0 || nx >= MINE_N || ny >= MINE_N) continue;
                c += m.bomb[at(nx, ny)];
            }
            m.num[at(x, y)] = (uint8_t)c;
        }
    m.placed = 1;
}

static void flood(int x, int y)
{
    int i, k;
    if (x < 0 || y < 0 || x >= MINE_N || y >= MINE_N) return;
    i = at(x, y);
    if (m.open[i] || m.flag[i] || m.bomb[i]) return;
    m.open[i] = 1, m.opened++;
    if (m.num[i]) return;
    for (k = 0; k < 9; k++) {
        int nx = x + k % 3 - 1, ny = y + k / 3 - 1;
        if (k != 4) flood(nx, ny);
    }
}

static void win_if(void)
{
    if (m.opened == MINE_N * MINE_N - MINE_BOMBS) {
        m.over = 1;
        if (!m.best || m.time < m.best) {
            m.best = m.time;
            if (m.on_best) m.on_best(m.best);
        }
    }
}

void mine_reset(unsigned seed)
{
    void (*cb)(int) = m.on_best;
    int best = m.best;
    memset(&m, 0, sizeof m);
    m.on_best = cb, m.best = best, m.rng = seed ? seed : 1;
}

int mine_tap(int x, int y)
{
    int i;
    if (x < 0 || y < 0 || x >= MINE_N || y >= MINE_N || m.over) return 2;
    if (!m.placed) place(x, y);
    i = at(x, y);
    if (m.flag[i] || m.open[i]) return 2;
    if (m.bomb[i]) { m.open[i] = 1, m.over = -1; return -1; }
    flood(x, y);
    win_if();
    return m.over == 1 ? 1 : 0;
}

int mine_flag(int x, int y)
{
    int i;
    if (x < 0 || y < 0 || x >= MINE_N || y >= MINE_N || m.over || !m.placed) return -1;
    i = at(x, y);
    if (m.open[i]) return -1;
    m.flag[i] = !m.flag[i];
    m.flags += m.flag[i] ? 1 : -1;
    return m.flag[i];
}

void mine_tick(void) { if (m.placed && !m.over) m.time++; }
int mine_left(void) { return MINE_BOMBS - m.flags; }
int mine_time(void) { return m.time; }
int mine_over(void) { return m.over; }
int mine_open(int x, int y) { return m.open[at(x, y)]; }
int mine_number(int x, int y) { return m.num[at(x, y)]; }
int mine_is_bomb(int x, int y) { return m.bomb[at(x, y)]; }
int mine_is_flag(int x, int y) { return m.flag[at(x, y)]; }
int mine_best(void) { return m.best; }
void mine_set_best(int sec) { m.best = sec < 0 ? 0 : sec; }
void mine_on_best(void (*cb)(int sec)) { m.on_best = cb; }
