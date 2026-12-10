#!/bin/bash
# assets/sounds/charge.mp3.b64 -> ui/charge_pcm.c (mono 16 kHz, the rate the ES8311 is opened at)
set -e
cd "$(dirname "$0")/.."
base64 -d assets/sounds/charge.mp3.b64 > /tmp/charge.mp3
ffmpeg -y -hide_banner -loglevel error -i /tmp/charge.mp3 -ac 1 -ar 16000 -f s16le /tmp/charge.pcm
python3 - << 'PY'
import pathlib, struct
pcm = pathlib.Path("/tmp/charge.pcm").read_bytes()
n = len(pcm) // 2
samps = struct.unpack("<%dh" % n, pcm)
lines = ["/* mono 16 kHz from assets/sounds/charge.mp3.b64; tools/charge_pcm.sh */",
         "#include <stdint.h>", "const int16_t charge_pcm[] = {"]
row = []
for s in samps:
    row.append(str(s))
    if len(row) == 16:
        lines.append("    " + ",".join(row) + ",")
        row = []
if row:
    lines.append("    " + ",".join(row) + ",")
lines += ["};", "const int charge_pcm_n = %d;" % n]
pathlib.Path("ui/charge_pcm.c").write_text("\n".join(lines) + "\n")
print("ui/charge_pcm.c", n, "samples")
PY
