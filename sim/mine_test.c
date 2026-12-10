#include "mine.h"
#include <stdio.h>
int main(void)
{
    int x, y, r, bombs = 0, safe = 0;
    mine_reset(3);
    r = mine_tap(0, 0);
    if (r < 0 || mine_is_bomb(0, 0)) { fprintf(stderr, "first tap bombed\n"); return 1; }
    if (mine_flag(1, 0) < 0 && mine_open(1, 0)) { /* already flooded, flag refused: fine */ }
    else if (!mine_open(1, 0) && mine_flag(1, 0) != 1) { fprintf(stderr, "flag\n"); return 1; }
    if (mine_left() > MINE_BOMBS) { fprintf(stderr, "left\n"); return 1; }
    mine_reset(5);
    mine_tap(3, 3);
    for (y = 0; y < MINE_N; y++)
        for (x = 0; x < MINE_N; x++) bombs += mine_is_bomb(x, y);
    if (bombs != MINE_BOMBS || mine_is_bomb(3, 3)) { fprintf(stderr, "place %d\n", bombs); return 1; }
    for (y = 0; y < MINE_N; y++)
        for (x = 0; x < MINE_N; x++)
            if (!mine_is_bomb(x, y)) { mine_tap(x, y); safe++; }
    if (mine_over() != 1) { fprintf(stderr, "win %d opened-try %d\n", mine_over(), safe); return 1; }
    mine_reset(9);
    mine_tap(1, 1);
    for (y = 0; y < MINE_N && mine_over() == 0; y++)
        for (x = 0; x < MINE_N && mine_over() == 0; x++)
            if (mine_is_bomb(x, y)) mine_tap(x, y);
    if (mine_over() != -1) { fprintf(stderr, "lose\n"); return 1; }
    puts("mine_test ok");
    return 0;
}
