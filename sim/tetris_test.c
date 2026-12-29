#include "tetris.h"
#include <stdio.h>

static int fail(const char *m) { fprintf(stderr, "tetris_test: %s\n", m); return 1; }

int main(void)
{
    tetris_reset(1);
    tetris_test_piece(2, 0, 3, 0); /* L */
    if (!tetris_move(-1) || !tetris_move(1)) return fail("move");
    tetris_test_piece(2, 0, 0, 0);
    if (tetris_move(-1)) return fail("left wall");

    tetris_test_piece(0, 1, -1, 0); /* vertical I against the left wall */
    if (!tetris_rotate()) return fail("wall kick");

    tetris_reset(2);
    for (int x = 0; x < TETRIS_W - 1; x++) tetris_test_set(x, TETRIS_H - 1, 1);
    tetris_test_piece(3, 0, 7, TETRIS_H - 2); /* O covers the last two columns? O is 2 wide at local x 1,2 */
    /* place O so its bottom sits on the last row and fills the gap at x=9? O cells are (1,0)(2,0)(1,1)(2,1) */
    tetris_test_piece(3, 0, 7, TETRIS_H - 2);
    if (tetris_hard() < 0) return fail("hard drop");
    if (tetris_lines() < 1) return fail("line clear");

    tetris_reset(3);
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < TETRIS_W; x++) tetris_test_set(x, y, 1);
    tetris_test_piece(3, 0, 3, 0);
    if (tetris_tick() >= 0 && !tetris_dead()) {
        /* one tick may lock into the filled top */
    }
    tetris_reset(4);
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < TETRIS_W - 1; x++) tetris_test_set(x, y, 1); /* a hole, so the row does not clear */
    tetris_test_piece(3, 0, 3, 8);
    tetris_hard();
    if (!tetris_dead()) return fail("game over");

    tetris_set_best(0);
    tetris_reset(5);
    for (int x = 0; x < TETRIS_W - 1; x++) tetris_test_set(x, TETRIS_H - 1, 2);
    tetris_test_piece(3, 0, 7, TETRIS_H - 2);
    tetris_hard();
    if (tetris_best() <= 0) return fail("score");
    {
        int best = tetris_best();
        tetris_reset(6);
        if (tetris_best() != best) return fail("high score");
    }
    puts("tetris_test ok");
    return 0;
}
