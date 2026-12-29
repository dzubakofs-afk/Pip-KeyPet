#include "pairstate.h"
#include <stdio.h>

static int fail(const char *m) { fprintf(stderr, "pair_test: %s\n", m); return 1; }

int main(void)
{
    pair_state_t p = {.advertising = true};
    if (pair_visible_to_new(&p)) return fail("closed window shown as visible");
    if (pair_allow(&p, false)) return fail("stranger allowed with the window closed");
    if (!pair_reconnect_ok(&p, true)) return fail("bonded phone cannot reconnect");

    pair_start(&p);
    if (p.left_s != PAIR_WINDOW_S || !pair_visible_to_new(&p)) return fail("window did not open");
    if (!pair_allow(&p, false)) return fail("stranger refused during the window");
    pair_tick(&p, 30);
    if (p.left_s != 90) return fail("countdown");
    pair_tick(&p, 200);
    if (p.left_s != 0 || pair_visible_to_new(&p)) return fail("window did not close");

    pair_start(&p);
    pair_bonded(&p);
    if (p.bonds != 1 || p.left_s != 0) return fail("bond did not close the window");
    if (!pair_allow(&p, true) || pair_allow(&p, false)) return fail("after bond");

    pair_phone_forgot(&p);
    if (p.bonds != 0) return fail("phone forgot");
    if (pair_allow(&p, false)) return fail("forgotten phone treated as bonded");

    p.bonds = PAIR_BOND_MAX;
    pair_start(&p);
    if (p.left_s != 0 || pair_allow(&p, false)) return fail("full bond store");
    pair_forget_all(&p);
    if (p.bonds != 0) return fail("forget all");
    pair_start(&p);
    if (!pair_visible_to_new(&p)) return fail("after forget");

    puts("pair_test ok");
    return 0;
}
