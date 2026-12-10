#include "snake.h"
#include <string.h>

static struct {
    int x[SNAKE_N * SNAKE_N], y[SNAKE_N * SNAKE_N];
    int len, dir, queued, score, best, dead;
    int fx, fy;
    unsigned rng;
    void (*on_best)(int);
} sn;

static unsigned rnd(void) { sn.rng = sn.rng * 1664525u + 1013904223u; return sn.rng >> 16; }

static int occupies(int x, int y, int ignore_tail)
{
    int n = sn.len - (ignore_tail ? 1 : 0);
    for (int i = 0; i < n; i++)
        if (sn.x[i] == x && sn.y[i] == y) return 1;
    return 0;
}

static void place_food(void)
{
    for (int k = 0; k < 400; k++) {
        int x = (int)(rnd() % SNAKE_N), y = (int)(rnd() % SNAKE_N);
        if (!occupies(x, y, 0)) { sn.fx = x, sn.fy = y; return; }
    }
}

void snake_reset(unsigned seed)
{
    void (*cb)(int) = sn.on_best;
    int best = sn.best;
    memset(&sn, 0, sizeof sn);
    sn.on_best = cb, sn.best = best, sn.rng = seed ? seed : 1;
    sn.len = 3, sn.dir = sn.queued = 0;
    sn.x[0] = 4, sn.y[0] = 5;
    sn.x[1] = 3, sn.y[1] = 5;
    sn.x[2] = 2, sn.y[2] = 5;
    sn.fx = 6, sn.fy = 5; /* the first bite is in front; later ones are shuffled */
}

void snake_set_dir(int dir)
{
    if (dir < 0 || dir > 3 || sn.dead) return;
    if ((dir ^ sn.dir) == 2) return; /* 0/2 and 1/3 are opposites */
    sn.queued = dir;
}

int snake_tick(void)
{
    static const int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    int nx, ny, eat, i;
    if (sn.dead) return -1;
    if ((sn.queued ^ sn.dir) != 2) sn.dir = sn.queued;
    nx = sn.x[0] + dx[sn.dir], ny = sn.y[0] + dy[sn.dir];
    if (nx < 0 || ny < 0 || nx >= SNAKE_N || ny >= SNAKE_N) { sn.dead = 1; return -1; }
    eat = nx == sn.fx && ny == sn.fy;
    for (i = 0; i < sn.len; i++) {
        if (!eat && i == sn.len - 1) continue;
        if (sn.x[i] == nx && sn.y[i] == ny) { sn.dead = 1; return -1; }
    }
    if (eat && sn.len < SNAKE_N * SNAKE_N) sn.len++;
    for (i = sn.len - 1; i > 0; i--) sn.x[i] = sn.x[i - 1], sn.y[i] = sn.y[i - 1];
    sn.x[0] = nx, sn.y[0] = ny;
    if (!eat) return 0;
    sn.score++;
    if (sn.score > sn.best) {
        sn.best = sn.score;
        if (sn.on_best) sn.on_best(sn.best);
    }
    place_food();
    return 1;
}

int snake_dead(void) { return sn.dead; }
int snake_score(void) { return sn.score; }
int snake_len(void) { return sn.len; }
void snake_body(int i, int *x, int *y) { if (x) *x = sn.x[i]; if (y) *y = sn.y[i]; }
void snake_food(int *x, int *y) { if (x) *x = sn.fx; if (y) *y = sn.fy; }
int snake_best(void) { return sn.best; }
void snake_set_best(int v) { sn.best = v < 0 ? 0 : v; }
void snake_on_best(void (*cb)(int best)) { sn.on_best = cb; }
