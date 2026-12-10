#include "ring.h"
#include <math.h>

int ring_focus(float pos, int n)
{
    int i;
    if (n <= 0) return 0;
    i = (int)floorf(pos + 0.5f) % n;
    if (i < 0) i += n;
    return i;
}

float ring_angle(int i, float pos, int n)
{
    if (n <= 0) return 0;
    return (i - pos) * (6.28318530718f / n);
}
