/* IMA ADPCM, 4 bits a sample: 16 kHz mono becomes 64 kbit/s, small enough for BLE. */
#pragma once
#include <stdint.h>

typedef struct {
    int16_t pred;
    int8_t index;
} adpcm_t;

void adpcm_reset(adpcm_t *s);
/* n must be even. Returns packed bytes (n / 2). The first sample of a stream should follow a reset. */
int adpcm_encode(adpcm_t *s, const int16_t *pcm, int n, uint8_t *out);
int adpcm_decode(adpcm_t *s, const uint8_t *in, int nbytes, int16_t *pcm);
