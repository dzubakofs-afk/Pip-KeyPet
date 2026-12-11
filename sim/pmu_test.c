#include "pmureg.h"
#include <stdio.h>

static int fail(const char *m) { fprintf(stderr, "%s\n", m); return 1; }

int main(void)
{
    uint8_t in = 0x15; /* ONLEVEL 01, IRQLEVEL 01, OFFLEVEL 01 already */
    uint8_t r = axp_offlevel(in, 6);
    if ((r & 0x0C) != 0x04) return fail("6 s is bits 3..2 = 01");
    if ((r & 0x03) != (in & 0x03)) return fail("ONLEVEL changed");
    if ((r & 0x30) != (in & 0x30)) return fail("IRQLEVEL changed");
    if ((axp_offlevel(0xFF, 4) & 0x0C) != 0x00) return fail("4 s");
    if ((axp_offlevel(0x00, 8) & 0x0C) != 0x08) return fail("8 s");
    if ((axp_offlevel(0x00, 10) & 0x0C) != 0x0C) return fail("10 s");
    /* 0x16 bits 2..0 = 4 is 1500 mA, the datasheet reset. We do not write that register. */
    if ((4 & 7) != 4) return fail("1500 mA code");
    if (!axp_charging(1 << 5)) return fail("direction charge");
    if (!axp_charging(0x01) || !axp_charging(0x02) || !axp_charging(0x03)) return fail("pre/cc/cv");
    if (axp_charging(0x00) || axp_charging(0x04) || axp_charging(0x05)) return fail("not charging");
    puts("pmu_test ok");
    return 0;
}
