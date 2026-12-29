/* Shake detector: rest never fires, a tap does not, walking does not, a real shake does. */
#include "imu.h"
#include <math.h>
#include <stdio.h>

static int shakes(imu_t *m, float ax, float ay, float az, float dt, int n)
{
    int got = 0;
    for (int i = 0; i < n; i++)
        if (imu_feed(m, ax, ay, az, dt) & IMU_SHAKE) got++;
    return got;
}

int main(void)
{
    imu_t m = {0};
    /* two hours face up, tiny noise, both the awake step and the sleep step */
    int rest = 0;
    for (int i = 0; i < 50 * 3600 * 2; i++) {
        float n = ((i * 17) % 7 - 3) * 0.004f;
        float dt = (i & 1) ? 0.02f : 0.08f;
        if (imu_feed(&m, n, -n, 1.0f + n, dt) & IMU_SHAKE) rest++;
    }
    if (rest) { fprintf(stderr, "rest shook %d\n", rest); return 1; }

    imu_t tap = {0};
    shakes(&tap, 0, 0, 1, 0.02f, 40);
    int taps = 0;
    for (int k = 0; k < 20; k++) {
        if (imu_feed(&tap, 0.2f, 0, 1.8f, 0.02f) & IMU_SHAKE) taps++;
        taps += shakes(&tap, 0, 0, 1, 0.02f, 30);
    }
    if (taps) { fprintf(stderr, "tap shook %d\n", taps); return 1; }

    imu_t walk = {0};
    int walked = 0;
    for (int i = 0; i < 50 * 30; i++) {
        float t = i * 0.02f;
        float bob = 0.60f * sinf(t * 2 * 3.1416f * 1.8f); /* hard walk, keys swinging */
        if (imu_feed(&walk, 0.05f, bob, 1.0f, 0.02f) & IMU_SHAKE) walked++;
    }
    if (walked) { fprintf(stderr, "walk shook %d\n", walked); return 1; }

    imu_t sh = {0};
    shakes(&sh, 0, 0, 1, 0.02f, 30);
    int real = 0;
    for (int i = 0; i < 40; i++) {
        float t = i * 0.02f;
        float s = 2.2f * sinf(t * 2 * 3.1416f * 8.0f);
        if (imu_feed(&sh, s, 0.2f * s, 1.0f, 0.02f) & IMU_SHAKE) real++;
    }
    if (real < 1) { fprintf(stderr, "real shake missed\n"); return 1; }

    /* sleep rate, same shake, still seen */
    imu_t slow = {0};
    shakes(&slow, 0, 0, 1, 0.08f, 10);
    int slow_hit = 0;
    for (int i = 0; i < 16; i++) {
        float t = i * 0.08f;
        float s = 2.2f * sinf(t * 2 * 3.1416f * 6.0f);
        if (imu_feed(&slow, s, 0, 1.0f, 0.08f) & IMU_SHAKE) slow_hit++;
    }
    if (slow_hit < 1) { fprintf(stderr, "slow shake missed\n"); return 1; }

    puts("imu_test ok");
    return 0;
}
