/* Gadgetbridge / Bangle.js JSON strings. Non-ASCII arrives as \uXXXX, emoji as a surrogate pair.
   Decode into UTF-8 first, then stop on a character boundary so a short buffer never splits a glyph. */
#pragma once

/* p points at the opening quote, or at atob("..."). Writes a UTF-8 string, always terminated.
   Returns the number of bytes stored, not counting the NUL. */
int gb_json_str(const char *p, char *dst, int cap);

/* Copy src into dst, stopping on a UTF-8 boundary. */
int gb_utf8_fit(char *dst, int cap, const char *src);
