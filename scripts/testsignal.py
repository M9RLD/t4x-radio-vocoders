#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""testsignal.py OUT: 4 s of speech-like test audio for scripts/test.sh, 8 kHz
16-bit little-endian mono: voiced stretches (a gliding pitch with falling
harmonics, shaped like syllables) between quiet gaps with a little noise. Made
here so the repository holds no recorded speech."""
import math
import random
import struct
import sys

RATE = 8000
random.seed(1)
out = []
phase = 0.0
for n in range(4 * RATE):
    t = n / RATE
    syl = t % 0.5                       # a syllable every half second
    env = math.sin(math.pi * syl / 0.35) ** 2 if syl < 0.35 else 0.0
    f0 = 110 + 40 * math.sin(2 * math.pi * 0.7 * t)
    phase += 2 * math.pi * f0 / RATE
    v = sum(math.sin(k * phase) / k for k in range(1, 30) if k * f0 < 3600)
    s = 6000 * env * v + random.gauss(0, 60)
    out.append(max(-32768, min(32767, int(s))))
with open(sys.argv[1], "wb") as f:
    f.write(struct.pack("<%dh" % len(out), *out))
