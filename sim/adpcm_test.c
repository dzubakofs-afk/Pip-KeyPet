#include "adpcm.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int16_t pcm[320], back[320];
    uint8_t packed[160];
    adpcm_t enc, dec;
    for (int i = 0; i < 320; i++) pcm[i] = (int16_t)((i * 37) % 4000 - 2000);
    adpcm_reset(&enc);
    adpcm_reset(&dec);
    int nb = adpcm_encode(&enc, pcm, 320, packed);
    int ns = adpcm_decode(&dec, packed, nb, back);
    if (nb != 160 || ns != 320) { fprintf(stderr, "size %d %d\n", nb, ns); return 1; }
    long err = 0;
    for (int i = 8; i < 320; i++) err += abs(pcm[i] - back[i]);
    if (err / 312 > 400) { fprintf(stderr, "mean err %ld\n", err / 312); return 1; }
    printf("adpcm ok mean %ld\n", err / 312);
    return 0;
}
