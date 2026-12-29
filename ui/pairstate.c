#include "pairstate.h"

void pair_start(pair_state_t *p)
{
    if (p->bonds >= PAIR_BOND_MAX) return; /* full: forget someone first */
    p->left_s = PAIR_WINDOW_S;
}

void pair_tick(pair_state_t *p, int dt_s)
{
    if (p->left_s <= 0) { p->left_s = 0; return; }
    p->left_s -= dt_s;
    if (p->left_s < 0) p->left_s = 0;
}

bool pair_visible_to_new(const pair_state_t *p)
{
    return p->advertising && p->left_s > 0 && p->bonds < PAIR_BOND_MAX;
}

bool pair_allow(const pair_state_t *p, bool peer_bonded)
{
    if (peer_bonded) return true;
    return p->left_s > 0 && p->bonds < PAIR_BOND_MAX;
}

void pair_bonded(pair_state_t *p)
{
    if (p->bonds < PAIR_BOND_MAX) p->bonds++;
    p->left_s = 0;
}

void pair_forget_all(pair_state_t *p)
{
    p->bonds = 0;
    p->left_s = 0;
}

void pair_phone_forgot(pair_state_t *p)
{
    if (p->bonds > 0) p->bonds--;
}

bool pair_reconnect_ok(const pair_state_t *p, bool peer_bonded)
{
    (void)p;
    return peer_bonded; /* a known phone comes back with the window closed */
}
