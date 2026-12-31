#include "ptt.h"

/* Overridden by firmware/main/talk.c. The simulator keeps the empty body. */
__attribute__((weak)) void ptt_hold(bool on) { (void)on; }
__attribute__((weak)) void ptt_cancel(const char *why) { (void)why; }
__attribute__((weak)) bool ptt_busy(void) { return false; }
__attribute__((weak)) void ptt_prelude(void) {}
__attribute__((weak)) void ptt_btn(const char *src, const char *edge, int held_ms, const char *result)
{
    (void)src;
    (void)edge;
    (void)held_ms;
    (void)result;
}
__attribute__((weak)) const char *ptt_state(void) { return "idle"; }
