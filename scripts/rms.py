#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""rms.py A B: the RMS of two 16-bit little-endian files, and whether B is
within a factor of four of A (speech that came back, not silence or noise)."""
import math
import struct
import sys


def rms(p):
    d = open(p, "rb").read()
    s = struct.unpack("<%dh" % (len(d) // 2), d[: len(d) // 2 * 2])
    return math.sqrt(sum(x * x for x in s) / max(1, len(s)))


a, b = rms(sys.argv[1]), rms(sys.argv[2])
print("RMS in %.0f, out %.0f" % (a, b))
sys.exit(0 if a / 4 < b < a * 4 else 1)
