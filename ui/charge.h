/* The quiet chime when the charger is plugged in. Default on, kept by the host (NVS on the board). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void charge_set_enabled(bool on);
void charge_load(bool on); /* restore, does not write NVS */
bool charge_enabled(void);
void charge_on_save(void (*cb)(void)); /* the host persists the switch */

/* Every battery reading. The first one (boot, already plugged in or not) is silent.
   A rising edge after that plays the clip once; another edge within 10 s does not. */
void charge_plugged(bool charging, int64_t now_ms);
