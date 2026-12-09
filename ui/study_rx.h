/* The «Учёба» chunk line, shared by the firmware and sim/study_test.
   The panel sends "+<hex> <b64>" (no space after '+'). An older panel sent "+ <hex> <b64>".
   Both are accepted: spaces after '+' are skipped, the offset is strtoul'd, then the base64. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* s points at '+'. Writes at dst + offset. expect is the whole payload.
   Returns the decoded length, or -1. */
int study_take_chunk(const char *s, uint8_t *dst, int expect, unsigned *off);
