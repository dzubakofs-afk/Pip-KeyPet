/* Pure pieces of the «Учёба» photo queue. index.html and sim/study_album_test.mjs both use these,
   so a second photo cannot silently reuse the first photo's bytes or slot. */
export const STUDY_SIDE = 233;
export const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

export function albumHead(i, n) {
  return `study I ${STUDY_SIDE} ${STUDY_SIDE} ${i} ${i + 1} ${n}`;
}

/* data is RGBA, side*side*4 bytes. A new Uint8Array every call. */
export function rgb565FromRGBA(data, side) {
  const out = new Uint8Array(side * side * 2);
  for (let y = 0, i = 0, p = 0; y < side; y++)
    for (let x = 0; x < side; x++, i += 4, p += 2) {
      const bias = (BAYER[(y & 3) * 4 + (x & 3)] - 7.5) / 32;
      const rq = Math.min(31, Math.max(0, Math.round((data[i] + bias * 8) / 8)));
      const gq = Math.min(63, Math.max(0, Math.round((data[i + 1] + bias * 4) / 4)));
      const bq = Math.min(31, Math.max(0, Math.round((data[i + 2] + bias * 8) / 8)));
      const v = (rq << 11) | (gq << 5) | bq;
      out[p] = v & 255;
      out[p + 1] = v >> 8;
    }
  return out;
}
