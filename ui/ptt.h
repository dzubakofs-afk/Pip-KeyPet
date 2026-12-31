/* Push-to-talk hold from the face. The firmware records; the simulator ignores it. */
#pragma once
#include <stdbool.h>

void ptt_hold(bool on);
bool ptt_busy(void);
