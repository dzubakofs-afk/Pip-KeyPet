#include "ring.h"
#include <math.h>
#include <stdio.h>
int main(void)
{
    float a;
    if (ring_focus(0, 16) != 0) return 1;
    if (ring_focus(0.4f, 16) != 0) return 1;
    if (ring_focus(0.5f, 16) != 1) return 1;
    if (ring_focus(0.6f, 16) != 1) return 1;
    if (ring_focus(-0.6f, 16) != 15) return 1;
    if (ring_focus(15.6f, 16) != 0) return 1;
    if (ring_focus(16, 16) != 0) return 1;
    a = ring_angle(0, 0, 16);
    if (fabsf(a) > 0.001f) return 1;
    a = ring_angle(4, 0, 16); /* a quarter turn, clockwise */
    if (fabsf(a - 1.5707963f) > 0.01f) return 1;
    puts("ring_test ok");
    return 0;
}
