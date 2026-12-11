/* AXP2101 bits the firmware and the host test share. Datasheet V1.4 §6.13.2. */
#pragma once
#include <stdint.h>

/* REG 0x27 bits 3..2 are OFFLEVEL (how long PWRON is held to cut the rails):
   00 = 4 s, 01 = 6 s, 10 = 8 s, 11 = 10 s. Bits 1..0 (ONLEVEL) and 5..4 (IRQLEVEL)
   are left as they were. The enable for that power-off is REG 0x22 bit 1, not this. */
static inline uint8_t axp_offlevel(uint8_t reg, int seconds)
{
    int code = seconds >= 10 ? 3 : seconds >= 8 ? 2 : seconds >= 6 ? 1 : 0;
    return (uint8_t)((reg & 0xF3) | (code << 2));
}

/* REG 0x01. Bits 6..5 are the battery current direction (01 = charging).
   Bits 2..0 are the charger: 1 pre-charge, 2 constant current, 3 constant voltage.
   0 is tri-state, 4 is charge done, 5 is not charging: none of those is "charging now". */
static inline int axp_charging(int status2)
{
    int dir = (status2 >> 5) & 3;
    int st = status2 & 7;
    return dir == 1 || st == 1 || st == 2 || st == 3;
}
