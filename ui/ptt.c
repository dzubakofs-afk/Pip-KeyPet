#include "ptt.h"

/* Overridden by firmware/main/talk.c. The simulator keeps the empty body. */
__attribute__((weak)) void ptt_hold(bool on) { (void)on; }
__attribute__((weak)) bool ptt_busy(void) { return false; }
