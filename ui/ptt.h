/* Push-to-talk hold from the face. The firmware records; the simulator ignores it. */
#pragma once
#include <stdbool.h>

void ptt_hold(bool on);
void ptt_cancel(const char *why); /* a short release: drop the recording, send nothing more */
bool ptt_busy(void);
void ptt_prelude(void); /* finger or key just went down: wake and show that Pip is ready */
void ptt_btn(const char *src, const char *edge, int held_ms, const char *result);
const char *ptt_state(void);
