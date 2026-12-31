/* Pip companion protocol, version 1. Lines over Nordic UART, next to Gadgetbridge.
   Phone -> Pip:  "P1 {json}\n"     Pip -> phone: a JSON line with "v":1.
   This file is plain C: the firmware and the host test both compile it. */
#pragma once
#include <stddef.h>

enum {
    PIPF_BRIGHT = 1 << 0, PIPF_POWER = 1 << 1, PIPF_THEME = 1 << 2, PIPF_MENU = 1 << 3,
    PIPF_ECO = 1 << 4, PIPF_CHIME = 1 << 5, PIPF_PRIVACY = 1 << 6, PIPF_VOL = 1 << 7,
    PIPF_CLICK = 1 << 8, PIPF_OPEN = 1 << 9, PIPF_TIME = 1 << 10, PIPF_WEATHER = 1 << 11,
    PIPF_NOTIFY = 1 << 12, PIPF_LINK = 1 << 13, PIPF_MUTE = 1 << 14, PIPF_PTTSND = 1 << 15
};

typedef struct {
    char op[12];
    unsigned fields;
    int bright, power, theme, menu, eco, chime, privacy, vol, click, mute, pttsnd;
    int unix_s, tz;
    int temp_k, code, hum, hi_k, lo_k;
    int link;
    char id[16], txt[24], loc[40], app[32], title[64], body[80], url[80], mood[16], gest[8];
    int on;
} pip_cmd_t;

typedef struct {
    int bright, power, theme, menu, eco, chime, privacy, vol, click;
    int snake, mine, maze, tetris, bat, chg, heap, mute, steps, up, pttsnd;
    char mood[24], react[16], fw[16], crash[64], loc[40];
    int finds, pets;
    char opened[16];
} pip_dev_t;

int pipproto_is(const char *line);                 /* 1 when the line is a P1 command, not GB() */
int pipproto_parse(const char *line, pip_cmd_t *c); /* 1 ok, 0 not P1, -1 P1 but unreadable */
void pip_dev_init(pip_dev_t *d);
int pip_dev_apply(pip_dev_t *d, const pip_cmd_t *c); /* 1 applied, 0 unknown op */
int pip_dev_json(const pip_dev_t *d, char *dst, size_t n); /* one JSON object, no newline */
