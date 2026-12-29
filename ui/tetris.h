/* Classic Tetris, no LVGL. The screen in tetris_ui.c draws this. */
#pragma once

#define TETRIS_W 10
#define TETRIS_H 20

void tetris_reset(unsigned seed);
int tetris_move(int dx);          /* -1 left, 1 right. 1 if it moved */
int tetris_rotate(void);          /* clockwise, with wall kicks. 1 if it turned */
int tetris_soft(void);            /* one row down. 1 moved, 0 locked, -1 game over */
int tetris_hard(void);            /* drop and lock. returns rows fallen, -1 game over */
int tetris_tick(void);            /* gravity. same codes as soft */
int tetris_dead(void);
int tetris_score(void);
int tetris_lines(void);
int tetris_level(void);
int tetris_best(void);
void tetris_set_best(int v);
void tetris_on_best(void (*cb)(int best));
int tetris_cell(int x, int y);     /* 0 empty, 1..7 locked or falling piece */
int tetris_next(void);            /* 1..7 */
int tetris_next_cell(int x, int y); /* 1 if the next piece occupies this 4x4 cell */
void tetris_test_set(int x, int y, int v);
void tetris_test_piece(int type, int rot, int x, int y);
