/* Classic minesweeper, no LVGL. 8×8, ten mines. The first tap is never a mine. */
#pragma once
#define MINE_N 8
#define MINE_BOMBS 10

void mine_reset(unsigned seed);
int mine_tap(int x, int y);   /* 0 still playing, 1 win, -1 boom, 2 ignored (flag or already open) */
int mine_flag(int x, int y);  /* 1 flagged, 0 cleared, -1 not allowed */
void mine_tick(void);         /* one second, after the first tap, until the game ends */
int mine_left(void);          /* bombs minus flags */
int mine_time(void);
int mine_over(void);          /* 0 play, 1 win, -1 lose */
int mine_open(int x, int y);
int mine_number(int x, int y); /* neighbour bombs; valid once the cell is open or the game is over */
int mine_is_bomb(int x, int y);
int mine_is_flag(int x, int y);
int mine_best(void);          /* seconds, 0 if none yet */
void mine_set_best(int sec);
void mine_on_best(void (*cb)(int sec));
