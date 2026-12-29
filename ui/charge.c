#include "charge.h"
#include "voice.h"

extern const int16_t charge_pcm[];
extern const int charge_pcm_n;

static struct {
    bool on, seen, was;
    int64_t last;
    void (*save)(void);
} c = {.on = true, .last = -100000};

void charge_load(bool on) { c.on = on; }
void charge_set_enabled(bool on)
{
    if (c.on == on) return;
    c.on = on;
    if (c.save) c.save();
}
bool charge_enabled(void) { return c.on; }
void charge_on_save(void (*cb)(void)) { c.save = cb; }

void charge_plugged(bool charging, int64_t now_ms)
{
    if (!c.seen) { c.seen = true, c.was = charging; return; } /* boot: already on the charger stays quiet */
    if (charging && !c.was && c.on && !voice_muted() && voice_volume() > 0 && now_ms - c.last >= 10000) {
        voice_clip_alert(charge_pcm, charge_pcm_n, 0.35f); /* quiet plug-in clip, even under 20% */
        c.last = now_ms;
    }
    c.was = charging;
}
