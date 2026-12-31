/* Pip's voice: babbling chirps synthesized on the fly, no samples. Pure C.
   The UI calls voice_say(); the audio side pulls PCM with voice_render() from its own task/callback. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum {
    VOICE_POKE,    /* "eep!" */
    VOICE_HAPPY,   /* rising chirps */
    VOICE_SAD,     /* slow falling "uuu" */
    VOICE_GROWL,   /* annoyed / angry */
    VOICE_OH,      /* surprised "oh!?" */
    VOICE_LOVE,    /* warbly trill */
    VOICE_PURR,    /* while petted */
    VOICE_NOM,     /* eating */
    VOICE_BURP,    /* too full */
    VOICE_YAWN,    /* going to sleep */
    VOICE_DIZZY,   /* wobbly glide */
    VOICE_DERP,    /* shaken silly */
    VOICE_HM,      /* curious */
    VOICE_CENSOR,  /* swearing: garble and a beep */
    VOICE_ALARM,   /* the timer's little song */
    VOICE_HMPH,    /* doesn't like you */
    VOICE_TICK,    /* a detent click: the menu wheel passing a row */
    VOICE_BEEP,    /* short listen beep when push-to-talk starts */
    VOICE_COUNT
};

void voice_init(int sample_rate);
void voice_say(int sound);       /* replaces whatever is playing */
void voice_say_why(int sound, const char *why); /* same, and the log line names why */
void voice_find_start(void);    /* search alarm: three loud beeps, ignores mute and the saved volume */
void voice_find_stop(void);
void voice_find_stop_why(const char *why);
bool voice_find_active(void);
void voice_set_ptt_sound(bool on); /* the listen beep; the saved choice, default on */
bool voice_ptt_sound(void);
void voice_talk_gain(int16_t *pcm, int n, int *peak); /* reply stream: Pip volume and mute, once */
void voice_clip(const int16_t *pcm, int n, float gain); /* mixed under the voice; gain 1 is full scale */
void voice_clip_alert(const int16_t *pcm, int n, float gain); /* the charge chime: not silenced by a low cell */
void voice_force_battery(int pct); /* tests: -2 asks the shell, else this percent */
void voice_force_charging(int on); /* tests: -1 asks the shell, else 0 or 1 */
void voice_set_volume(float v);  /* 0..1, the level kept while muted */
float voice_volume(void);        /* the level, even while muted */
void voice_set_mute(bool on);    /* mute keeps the level and restores it */
bool voice_muted(void);
bool voice_busy(void);
/* Fill n mono 16-bit samples (silence when idle); returns true if anything was audible. */
bool voice_render(int16_t *out, int n);
const char *voice_name(int sound);
