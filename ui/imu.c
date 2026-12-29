#include "imu.h"
#include <math.h>

#define HAND_POSE_S 4.0f   /* how fast the "usual" holding angle adapts */
#define TILT_GAIN 2.0f
#define SHAKE_G 0.90f      /* above a hard walk (0.6 g). A real shake in the sim is 2.5 g */
#define SHAKE_S 0.40f      /* and it has to keep reversing for this long */
#define SHAKE_FLIPS 3
#define SHAKE_OFF 0.35f
#define FACE_DOWN_Z -0.8f
#define FACE_DOWN_S 1.0f
#define STEP_G 0.12f
#define STEP_MIN_S 0.28f
#define UPSIDE_Y -0.6f     /* the top of the screen points down */
#define UPSIDE_S 1.0f
#define FALL_G 0.35f       /* in free fall |a| drops toward 0 */
#define FALL_S 0.12f

static float lp(float v, float to, float dt, float tau) { return v + (to - v) * (1.0f - expf(-dt / tau)); }
static float clamp1(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }

void imu_hold(imu_t *m, float seconds)
{
    m->hold_t = seconds;
    m->shake_t = 0, m->flips = 0, m->peak = 0, m->win_t = 0;
    m->shaking = false;
}

int imu_feed(imu_t *m, float ax, float ay, float az, float dt)
{
    int ev = 0;
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.12f) dt = 0.12f; /* a long gap is not a burst of motion */
    if (!m->init) {
        m->bx = ax, m->by = ay, m->mag_lp = m->mag_base = mag;
        m->gx = ax, m->gy = ay, m->gz = az;
        m->init = true;
        m->hold_t = 0.4f;
    }
    m->t += dt;
    if (m->hold_t > 0) m->hold_t -= dt;

    /* tilt: the accelerometer reads "up", so downhill is -a; compare with the slowly adapting hand pose */
    m->bx = lp(m->bx, ax, dt, HAND_POSE_S);
    m->by = lp(m->by, ay, dt, HAND_POSE_S);
    m->tilt_x = clamp1(-(ax - m->bx) * TILT_GAIN);
    m->tilt_y = clamp1((ay - m->by) * TILT_GAIN); /* device y is up, screen y is down */

    /* gravity follows slowly; a shake is the part that reverses, not a steady lean or one tap */
    m->gx = lp(m->gx, ax, dt, 0.45f);
    m->gy = lp(m->gy, ay, dt, 0.45f);
    m->gz = lp(m->gz, az, dt, 0.45f);
    float lx = ax - m->gx, ly = ay - m->gy, lz = az - m->gz;
    float lin = sqrtf(lx * lx + ly * ly + lz * lz);
    m->energy = lp(m->energy, lin, dt, 0.12f);
    if (m->hold_t > 0) {
        m->shake_t = 0, m->flips = 0, m->shaking = false;
    } else {
        float dom = fabsf(lx) > fabsf(ly) ? lx : ly;
        if (fabsf(lz) > fabsf(dom)) dom = lz;
        int sg = dom > 0.25f ? 1 : dom < -0.25f ? -1 : 0;
        if (lin > SHAKE_G) {
            m->shake_t += dt;
            if (lin > m->peak) m->peak = lin;
            if (sg && m->sign && sg != m->sign) m->flips++;
            if (sg) m->sign = sg;
            m->still_t = 0;
        } else if (lin < SHAKE_OFF) {
            m->still_t += dt;
            if (m->still_t > 0.25f) m->shake_t = 0, m->flips = 0, m->peak = 0, m->sign = 0, m->shaking = false;
        }
        if (!m->shaking && m->shake_t > SHAKE_S && m->flips >= SHAKE_FLIPS && m->peak > SHAKE_G) {
            m->shaking = true;
            ev |= IMU_SHAKE;
        }
    }

    if (az < FACE_DOWN_Z) {
        if (!m->face_down && (m->down_t += dt) > FACE_DOWN_S) {
            m->face_down = true;
            ev |= IMU_FACE_DOWN;
        }
    } else {
        m->down_t = 0;
        if (m->face_down && az > FACE_DOWN_Z + 0.3f) {
            m->face_down = false;
            ev |= IMU_FACE_UP;
        }
    }

    if (ay < UPSIDE_Y && !m->face_down) {
        if (!m->upside && (m->flip_t += dt) > UPSIDE_S) m->upside = true, ev |= IMU_UPSIDE;
    } else {
        m->flip_t = 0;
        if (m->upside && ay > UPSIDE_Y + 0.3f) m->upside = false, ev |= IMU_UPRIGHT;
    }

    if (mag < FALL_G && !m->shaking) { /* dropped: once per fall (a shake tosses it about too) */
        if (!m->falling && (m->fall_t += dt) > FALL_S) m->falling = true, ev |= IMU_FALL;
    } else if (mag > 0.7f) {
        m->fall_t = 0, m->falling = false;
    }

    /* ponytail: a step is any bump in |a| above the running mean; real pedometers also demand a regular rhythm */
    m->mag_lp = lp(m->mag_lp, mag, dt, 0.05f);
    m->mag_base = lp(m->mag_base, mag, dt, 1.0f);
    float bump = m->mag_lp - m->mag_base;
    if (!m->above && bump > STEP_G && m->t - m->last_step > STEP_MIN_S && !m->shaking) /* a keychain bounces hard on a walk: only a real shake stops the count */ {
        m->above = true;
        m->last_step = m->t;
        m->steps++;
        ev |= IMU_STEP;
    } else if (bump < STEP_G * 0.25f) {
        m->above = false;
    }
    return ev;
}
