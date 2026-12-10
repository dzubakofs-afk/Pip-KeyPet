/* Classic snake, no LVGL: the screen in snake_ui.c draws this. */
#pragma once
#define SNAKE_N 11

void snake_reset(unsigned seed);
void snake_set_dir(int dir);          /* 0 right, 1 down, 2 left, 3 up; a U-turn is ignored */
int snake_tick(void);                 /* 0 moved, 1 ate, -1 dead (stays dead until reset) */
int snake_dead(void);
int snake_score(void);
int snake_len(void);
void snake_body(int i, int *x, int *y); /* 0 is the head */
void snake_food(int *x, int *y);
int snake_best(void);
void snake_set_best(int v);           /* remembered score, does not fire the callback */
void snake_on_best(void (*cb)(int best));
