/* Pairing window and bonds. Pure C, used by the firmware and the host test. */
#pragma once
#include <stdbool.h>

#define PAIR_WINDOW_S 120
#define PAIR_BOND_MAX 8

typedef struct {
    int bonds;
    int left_s;     /* seconds of pairing window, 0 = closed */
    bool advertising;
} pair_state_t;

void pair_start(pair_state_t *p);          /* open the window for PAIR_WINDOW_S */
void pair_tick(pair_state_t *p, int dt_s); /* countdown */
bool pair_visible_to_new(const pair_state_t *p);
bool pair_allow(const pair_state_t *p, bool peer_bonded); /* new phones only while the window is open, and only if a slot is free */
void pair_bonded(pair_state_t *p);
void pair_forget_all(pair_state_t *p);
void pair_phone_forgot(pair_state_t *p);   /* the phone dropped its bond */
bool pair_reconnect_ok(const pair_state_t *p, bool peer_bonded);
