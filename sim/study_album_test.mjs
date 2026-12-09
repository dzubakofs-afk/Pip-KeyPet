/* The panel queue: two different photos leave as two headers and two payloads.
   USB and BLE share this; only the chunk size in index.html changes. */
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { STUDY_SIDE, albumHead, rgb565FromRGBA } from '../docs/study_photo.js';

const root = dirname(fileURLToPath(import.meta.url));
const page = readFileSync(join(root, '../docs/index.html'), 'utf8');
function fail(m) { console.error('FAIL', m); process.exit(1); }

if (STUDY_SIDE !== 233) fail('side');
if (!page.includes('albumHead(i, list.length)')) fail('queue does not use albumHead per item');
if (!page.includes('new Uint8Array(bytes)')) fail('upload does not copy the payload');
if (!page.includes('ble ? 108 : 192')) fail('usb and ble no longer share studyUpload');
if (page.includes('pendingPhoto')) fail('the old single-photo buffer is back');

const heads = [albumHead(0, 2), albumHead(1, 2)];
if (heads[0] !== 'study I 233 233 0 1 2') fail('slot 0 header ' + heads[0]);
if (heads[1] !== 'study I 233 233 1 2 2') fail('slot 1 header ' + heads[1]);
if (heads[0] === heads[1]) fail('both photos would be slot 0');

function solid(r, g, b) {
  const d = new Uint8ClampedArray(STUDY_SIDE * STUDY_SIDE * 4);
  for (let i = 0; i < d.length; i += 4) d[i] = r, d[i + 1] = g, d[i + 2] = b, d[i + 3] = 255;
  return rgb565FromRGBA(d, STUDY_SIDE);
}
const red = solid(220, 20, 20), blue = solid(20, 40, 220);
if (red.length !== blue.length || red.length !== STUDY_SIDE * STUDY_SIDE * 2) fail('length');
let same = true;
for (let i = 0; i < red.length; i++) if (red[i] !== blue[i]) { same = false; break; }
if (same) fail('two colours became one buffer');
/* the queue would send these as item 0 and item 1, each its own array */
const queued = [red, blue].map((bytes, i) => ({ head: albumHead(i, 2), bytes: new Uint8Array(bytes) }));
if (queued[0].head === queued[1].head) fail('heads');
if (queued[0].bytes.buffer === queued[1].bytes.buffer) fail('shared buffer');
console.log('study_album_test ok');
