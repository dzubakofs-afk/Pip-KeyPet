/* Advertising bytes the phone uses to recognise Pip. Pure C, checked on the host. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PIP_ADV_MAX 31
#define PIP_MFG_COMPANY 0xFFFF

/* adv: flags, Nordic UART UUID, manufacturer marker "Pi".
   rsp: complete name Pip, HID UUID so an iPhone still sees a keyboard.
   pairing: general discoverable. Otherwise limited discoverable.
   Returns the byte counts, or -1 if a packet would pass 31. */
int pip_adv_build(uint8_t adv[PIP_ADV_MAX], int *adv_n, uint8_t rsp[PIP_ADV_MAX], int *rsp_n, bool pairing);
