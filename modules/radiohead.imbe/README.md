# IMBE (mbelib-neo), a module of RadioHead

`radiohead.imbe` is a codec module for the RadioHead app on the [yealink-t4x-linux](https://github.com/yealink-t4x-linux/yealink-t4x-linux) firmware. It does P25 Phase 1's IMBE in software, encoding and decoding, with [mbelib-neo](https://github.com/arancormonk/mbelib-neo).

It's a module, not an app: it installs only next to RadioHead ([docs/apps.md](https://github.com/yealink-t4x-linux/yealink-t4x-linux/blob/main/docs/apps.md#modules) in the firmware repo). It needs firmware with app API level 13.

**RadioHead has no P25 mode yet.** It ignores codec names it doesn't know, so until it has one, this module installs but nothing uses it. YSF's Voice Wide carries full-rate IMBE too, and RadioHead doesn't play that yet either.

**Note:** mbelib-neo is pulled from its original repo at a pinned commit, and two small patches are applied at build time. Its source isn't kept here, but because it's GPL, the source of each build is published beside the package in the feed.

## The feed

It's in this repository's feed, **https://marrold.github.io/t4x-radio-vocoders/index.json** ([README](../../README.md#the-feed)). Add the feed on the phone, then install IMBE (mbelib-neo) from RadioHead's page, or `t48-app install radiohead.imbe` over SSH.

## The codec

`p25-imbe`: IMBE at 4400 bit/s, one 20 ms frame in 11 bytes. These are the 88 bits with the error correction taken off, as the P25 network carries them: the vectors u0 to u7 (12, 12, 12, 12, 11, 11, 11 and 7 bits) in order, each most significant bit first. That's mbelib-neo's `imbe_d[88]`. To add it to RadioHead's codec table (its MODULES.md):

| Codec | Bytes a frame | What it is | Used by |
|---|---|---|---|
| `p25-imbe` | 11 | IMBE at 4400 bit/s without its FEC (88 bits), as the P25 network carries each of an LDU's nine frames | P25 |

## Settings

None.

## Speed

Per 20 ms frame on a T48S (one ARM1176 core, no FPU), timed with `xbench` on the phone:

| | Mean | CPU share |
|---|---|---|
| Encode | 16.0 ms | about 78% |
| Decode | 11.3 ms | about 57% |

mbelib-neo is all floating point, so this is soft float. Unpatched, its encoder takes 38.7 ms a frame on the phone, about twice real time. More than half of that is its tone tracker, so [patch 0002](patches/0002-no-tone-tracking.patch) takes it out.

## Patches

Applied to mbelib-neo at build time ([mbelib.mk](mbelib.mk)):

- [0001](patches/0001-imbe-tables-once.patch): two bit-allocation tables (`hoba`, `bo`) once, in bytes. They were `static const int` in a header that the decoder and the encoder both include, so each had its own copy. This saves 70 KB, and the output is identical.
- [0002](patches/0002-no-tone-tracking.patch): the encoder doesn't look for tones. Speech is encoded exactly as before. DTMF and call-progress tones are coded as speech instead of as DVSI's P25 encoder sends them, and they come back weaker (on a test tone, about 44% of the level, against about 100%).

The module is 255 KB installed. mbelib-neo also has AMBE, ProVoice and TETRA, but its code is built with a section per function and table, so the link keeps only what IMBE uses. No TETRA code or data is in the package.

## Licence

This module is AGPL-3.0-or-later ([LICENSE](../../LICENSE)). mbelib-neo is GPL-2.0-or-later, with the original mbelib's ISC notice and PFFFT's notice, so the program as built is under the AGPL-3.0-or-later and GPL-3.0 together. The package carries mbelib-neo's licence (`LICENSE.mbelib-neo`) and those notices (`NOTICE.mbelib-neo`). The feed has the complete source of each build in `source/`: this module, mbelib-neo as patched, and the pffft-neo archive it builds with (`make source`).

mbelib-neo's own [patent notice](https://github.com/arancormonk/mbelib-neo#patent-notice) applies: it hasn't established patent clearance for the vocoders.
