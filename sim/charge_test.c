#include "charge.h"
#include "voice.h"
#include <stdio.h>
#include <stdlib.h>
static int peak(void)
{
    int16_t b[400];
    int n, i, m = 0;
    for (n = 0; n < 12; n++) { /* the clip starts with a quiet attack */
        voice_render(b, 400);
        for (i = 0; i < 400; i++) if (abs(b[i]) > m) m = abs(b[i]);
    }
    return m;
}
int main(void)
{
    int boot, play, again, quiet;
    voice_init(16000);
    voice_set_volume(0.8f);
    charge_set_enabled(true);
    charge_plugged(true, 0); /* already charging at boot */
    boot = peak();
    charge_plugged(false, 1000);
    charge_plugged(true, 2000);
    play = peak();
    charge_plugged(false, 3000);
    charge_plugged(true, 4000); /* inside 10 s */
    again = peak();
    while (voice_busy()) { int16_t b[400]; voice_render(b, 400); }
    voice_set_volume(0.8f);
    charge_set_enabled(false); /* the switch, not the mute: plug-in must be silent */
    charge_plugged(false, 20000);
    charge_plugged(true, 21000);
    quiet = peak();
    voice_set_volume(0);
    charge_set_enabled(true);
    charge_plugged(false, 40000);
    charge_plugged(true, 41000);
    if (peak() > 200) { fprintf(stderr, "volume 0 still played\n"); return 1; }
    if (boot > 200) { fprintf(stderr, "boot played %d\n", boot); return 1; }
    if (play < 800) { fprintf(stderr, "plug silent %d\n", play); return 1; }
    if (again > play) { fprintf(stderr, "debounce restarted %d > %d\n", again, play); return 1; }
    if (quiet > 200) { fprintf(stderr, "muted %d\n", quiet); return 1; }
    /* 35% of full scale at volume 0.8 is well under a full-scale voice */
    if (play > 12000) { fprintf(stderr, "too loud %d\n", play); return 1; }
    while (voice_busy()) { int16_t b[400]; voice_render(b, 400); }
    voice_set_volume(0.8f);
    voice_force_battery(12); /* a low cell, not charging: speech stays quiet, the clip still plays */
    voice_force_charging(0);
    voice_say(VOICE_HAPPY);
    if (voice_busy()) { fprintf(stderr, "voice under 20%%\n"); return 1; }
    voice_force_charging(1); /* on the charger the same low cell may speak */
    voice_say(VOICE_HAPPY);
    if (!voice_busy()) { fprintf(stderr, "voice muted while charging\n"); return 1; }
    while (voice_busy()) { int16_t b[400]; voice_render(b, 400); }
    voice_force_charging(0);
    charge_plugged(false, 60000);
    charge_plugged(true, 61000);
    if (peak() < 800) { fprintf(stderr, "low cell plug silent\n"); return 1; }
    puts("charge_test ok");
    return 0;
}
