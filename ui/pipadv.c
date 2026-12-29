#include "pipadv.h"
#include <string.h>

/* 6e400001-b5a3-f393-e0a9-e50e24dcca9e, on air least-significant byte first */
static const uint8_t NUS_LE[16] = {
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e
};

int pip_adv_build(uint8_t adv[PIP_ADV_MAX], int *adv_n, uint8_t rsp[PIP_ADV_MAX], int *rsp_n, bool pairing)
{
    int n = 0;
    (void)pairing;
    adv[n++] = 2, adv[n++] = 0x01, adv[n++] = 0x06; /* general discoverable, connectable undirected */
    adv[n++] = 17, adv[n++] = 0x07;
    memcpy(adv + n, NUS_LE, 16), n += 16;
    adv[n++] = 5, adv[n++] = 0xFF, adv[n++] = 0xFF, adv[n++] = 0xFF, adv[n++] = 'P', adv[n++] = 'i';
    if (n > PIP_ADV_MAX) return -1;
    *adv_n = n;

    int m = 0;
    rsp[m++] = 4, rsp[m++] = 0x09, rsp[m++] = 'P', rsp[m++] = 'i', rsp[m++] = 'p';
    rsp[m++] = 3, rsp[m++] = 0x03, rsp[m++] = 0x12, rsp[m++] = 0x18;
    if (m > PIP_ADV_MAX) return -1;
    *rsp_n = m;
    return 0;
}
