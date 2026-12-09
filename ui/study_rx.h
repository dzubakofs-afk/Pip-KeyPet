/* The «Учёба» chunk line, shared by the firmware and sim/study_test.
   The panel sends "+<hex> <b64>" (no space after '+'). An older panel sent "+ <hex> <b64>".
   Both are accepted: spaces after '+' are skipped, the offset is strtoul'd, then the base64. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* s points at '+'. Writes at dst + offset. expect is the whole payload.
   Returns the decoded length, or -1. */
#define STUDY_SLOTS 8
#define STUDY_SLOT_BYTES (128 * 1024)

int study_take_chunk(const char *s, uint8_t *dst, int expect, unsigned *off);

/* "I w h [slot] [which] [total]" — the panel's `study I` line, with or without the slot.
   A missing slot is 0 (a 1.2.0 panel). Returns 0, or -1 when the line is not a photo header. */
int study_parse_image(const char *s, int max_edge, int *w, int *h, int *slot, int *which, int *total);

/* Slot 0 is the last STUDY_SLOT_BYTES of the partition (the single photo of 1.2.0).
   Higher slots sit further toward the start. 0 means "not a slot". */
size_t study_slot_off(size_t part_size, int slot);

/* A Gadgetbridge notification that starts with Учёба:/Учеба:/Study: (any case, spaces trimmed).
   The '+' form (Учёба+:) sets *append. Title rest and body are joined with a newline.
   Returns the note length, or -1 when this notification is not a study note. */
int study_from_notify(const char *title, const char *body, char *dst, int cap, int *append);

/* Firmware only: take the buffer and save it on the debug task. The simulator does not link this. */
void study_note_post(char *text, int append, uint32_t id);
