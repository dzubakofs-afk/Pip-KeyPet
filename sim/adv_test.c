#include "pipadv.h"
#include <stdio.h>
#include <string.h>

static int fail(const char *m) { fprintf(stderr, "adv_test: %s\n", m); return 1; }

static int has(const uint8_t *p, int n, const uint8_t *s, int m)
{
    for (int i = 0; i + m <= n; i++) if (!memcmp(p + i, s, m)) return 1;
    return 0;
}

int main(void)
{
    uint8_t adv[PIP_ADV_MAX], rsp[PIP_ADV_MAX];
    int an = 0, rn = 0;
    if (pip_adv_build(adv, &an, rsp, &rn, true)) return fail("pairing packet too long");
    if (an > 31 || rn > 31) return fail("size");
    if (adv[2] != 0x06) return fail("must be general discoverable");
    static const uint8_t nus[] = {0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e};
    if (!has(adv, an, nus, 16)) return fail("NUS UUID missing from adv");
    static const uint8_t mark[] = {0xFF, 0xFF, 'P', 'i'};
    if (!has(adv, an, mark, 4)) return fail("manufacturer marker missing");
    for (int i = 0; i < an; ) {
        int len = adv[i];
        if (len < 1 || i + 1 + len > an) return fail("adv field overruns 31 bytes");
        i += 1 + len;
    }
    for (int i = 0; i < rn; ) {
        int len = rsp[i];
        if (len < 1 || i + 1 + len > rn) return fail("scan response field overruns");
        i += 1 + len;
    }
    static const uint8_t name[] = {'P', 'i', 'p'};
    if (!has(rsp, rn, name, 3)) return fail("name Pip missing from scan response");

    if (pip_adv_build(adv, &an, rsp, &rn, false)) return fail("idle packet too long");
    if (adv[2] != 0x06) return fail("after the window still general discoverable");
    if (an > 31 || rn > 31) return fail("idle size");
    printf("adv_test ok adv=%d rsp=%d\n", an, rn);
    return 0;
}
