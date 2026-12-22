# AMBE (xombe), a module of RadioHead

`radiohead.xombe` is a codec module for the RadioHead app on the [yealink-t4x-linux)](https://github.com/yealink-t4x-linux/yealink-t4x-linux) firmware for the Yealink SIP-T4XS. It transcodes DMR's AMBE+2 and D-STAR's AMBE, in software with [xombe](https://github.com/x0rro/xombe)

It's a module, not an app: it installs only next to RadioHead ([docs/apps.md](https://github.com/yealink-t4x-linux/yealink-t4x-linux/blob/main/docs/apps.md#modules) in the firmware repo). It needs firmware with app API level 13.

**Note:** The xombe code is pulled from the original repo, and some minor patches are applied at build time. We don't distribute the xombe source here. 

## The feed

It's in this repository's feed, **https://marrold.github.io/t4x-radio-vocoders/index.json** ([README](../../README.md#the-feed)), not the official app feed. To install:

1. Install RadioHead.
2. On the phone, add the feed's address under Settings, Apps, Feeds, or on the web setup page's Apps page.
3. Open RadioHead's page in the app store and install AMBE (xombe). Or, over SSH: `t48-app install radiohead.xombe`.

The module takes its updates from this feed. RadioHead takes its updates from the feed it came from.

## Using it

RadioHead picks a vocoder device from the code plug before a module. To use this module even when the code plug has a device, set `settings.codecs`:

```json
"settings": { ..., "codecs": { "dmr-ambe": "radiohead.xombe", "dstar-ambe": "radiohead.xombe" } }
```

xombe's 9-byte frames are the ones RadioHead sends and expects: DVSI's rate 33 for DMR, 2400+1200 for D-STAR, most significant bit first. `tools/xcheck` checks this.

## Settings

Under Settings, App settings, AMBE (xombe):

- **Fast DMR encoder** (`fast`, on): xombe's open-loop quantiser. It uses about a third less CPU and sounds slightly worse. It's on by default because the normal encoder leaves little headroom on the phone. DMR and YSF only.
- **Noise suppression** (`ns`, on).

## Speed

The T48S has one ARM1176 core at about 500 MHz and no FPU, so xombe is built with its fixed-point (q15) kernels. Per 20 ms frame on the phone:

| | Mean | CPU share |
|---|---|---|
| DMR encode | 16.6 ms | about 77% |
| DMR encode, fast | 11.4 ms | about 53% |
| D-STAR encode | 16.3 ms | about 79% |
| Decode | 4.6 ms | about 22% |

That keeps up, but there isn't much headroom while transmitting, which is why the fast encoder is on by default. xombe's float build takes about 70 ms per frame on the phone and can't keep up.

## Licence

This module is AGPL-3.0-or-later ([LICENSE](../../LICENSE)), as libt48 is. xombe is x0rro's, under the MIT licence. Its LICENSE ships in the package beside the program as `LICENSE.xombe`. The package holds xombe compiled, not its source. The source is at the pinned commit upstream, plus the patches here.
