#include "adpcm.h"

static const int16_t step_tab[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};
static const int8_t index_tab[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

void adpcm_reset(adpcm_t *s)
{
    s->pred = 0;
    s->index = 0;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static uint8_t encode_one(adpcm_t *s, int16_t sample)
{
    int step = step_tab[s->index];
    int diff = sample - s->pred;
    uint8_t code = 0;
    if (diff < 0) code = 8, diff = -diff;
    int delta = step >> 3;
    if (diff >= step) code |= 4, diff -= step, delta += step;
    step >>= 1;
    if (diff >= step) code |= 2, diff -= step, delta += step;
    step >>= 1;
    if (diff >= step) code |= 1, delta += step;
    if (code & 8) s->pred = (int16_t)(s->pred - delta);
    else s->pred = (int16_t)(s->pred + delta);
    if (s->pred > 32767) s->pred = 32767;
    if (s->pred < -32768) s->pred = -32768;
    s->index = (int8_t)clampi(s->index + index_tab[code], 0, 88);
    return code;
}

static int16_t decode_one(adpcm_t *s, uint8_t code)
{
    int step = step_tab[s->index];
    int delta = step >> 3;
    if (code & 4) delta += step;
    if (code & 2) delta += step >> 1;
    if (code & 1) delta += step >> 2;
    if (code & 8) s->pred = (int16_t)(s->pred - delta);
    else s->pred = (int16_t)(s->pred + delta);
    if (s->pred > 32767) s->pred = 32767;
    if (s->pred < -32768) s->pred = -32768;
    s->index = (int8_t)clampi(s->index + index_tab[code & 15], 0, 88);
    return s->pred;
}

int adpcm_encode(adpcm_t *s, const int16_t *pcm, int n, uint8_t *out)
{
    int bytes = 0;
    for (int i = 0; i + 1 < n; i += 2) {
        uint8_t lo = encode_one(s, pcm[i]);
        uint8_t hi = encode_one(s, pcm[i + 1]);
        out[bytes++] = (uint8_t)(lo | (hi << 4));
    }
    return bytes;
}

int adpcm_decode(adpcm_t *s, const uint8_t *in, int nbytes, int16_t *pcm)
{
    int n = 0;
    for (int i = 0; i < nbytes; i++) {
        pcm[n++] = decode_one(s, in[i] & 15);
        pcm[n++] = decode_one(s, in[i] >> 4);
    }
    return n;
}
