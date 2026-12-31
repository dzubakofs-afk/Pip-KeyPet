#pragma once
#include <stdbool.h>
#include <stdint.h>

void talk_start(void);
bool talk_mic_wanted(void);
void talk_mic(const int16_t *pcm, int n);
bool talk_playing(void);
/* Fill speaker samples. Returns false when the reply has finished. */
bool talk_pull(int16_t *out, int n);
void talk_tick(void);
void talk_down(const uint8_t *pkt, int n);
void talk_reply(const char *mood, const char *gesture);
void talk_fail(void);
void talk_phone_hold(bool on);
