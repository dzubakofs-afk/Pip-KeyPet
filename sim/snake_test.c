#include "snake.h"
#include <stdio.h>
int main(void)
{
    int x, y, i, ate = 0;
    snake_reset(1);
    if (snake_len() != 3 || snake_score() != 0) { fprintf(stderr, "start\n"); return 1; }
    snake_set_dir(2); /* U-turn ignored */
    snake_tick();
    snake_body(0, &x, &y);
    if (x != 5) { fprintf(stderr, "uturn %d\n", x); return 1; }
    for (i = 0; i < 40 && !ate; i++) ate = snake_tick() == 1;
    if (!ate || snake_score() < 1 || snake_len() < 4) { fprintf(stderr, "eat %d %d\n", snake_score(), snake_len()); return 1; }
    snake_reset(2);
    snake_set_dir(3);
    for (i = 0; i < 20 && !snake_dead(); i++) snake_tick();
    if (!snake_dead()) { fprintf(stderr, "wall\n"); return 1; }
    puts("snake_test ok");
    return 0;
}
