# Vocoders for RadioHead

Codec modules for the RadioHead app on the [yealink-t4x-linux](https://github.com/yealink-t4x-linux/yealink-t4x-linux) firmware for Yealink T4x phones. Each one does a digital voice codec in software, so RadioHead can use that mode without a vocoder device.

| Module | Codecs | What it does |
|---|---|---|
| [radiohead.xombe](modules/radiohead.xombe) | `dmr-ambe`, `dstar-ambe` | DMR's AMBE+2 and D-STAR's AMBE, with [xombe](https://github.com/x0rro/xombe): DMR, YSF and D-STAR |
| [radiohead.imbe](modules/radiohead.imbe) | `p25-imbe` | P25 Phase 1's IMBE, with [mbelib-neo](https://github.com/arancormonk/mbelib-neo). RadioHead has no P25 mode yet |

A module isn't an app: it installs only next to RadioHead ([docs/apps.md](https://github.com/yealink-t4x-linux/yealink-t4x-linux/blob/main/docs/apps.md#modules) in the firmware repo), and needs firmware with app API level 13.

**Note:** third-party vocoder code is never kept here. Each module pulls it from its original repository at a pinned commit and applies its patches at build time.

## The feed

Every push to `main` builds every module and publishes one feed at **https://marrold.github.io/t4x-radio-vocoders/index.json**. It isn't in the official app feed. To install a module:

1. Install RadioHead.
2. On the phone, add the feed's address under Settings, Apps, Feeds, or on the web setup page's Apps page.
3. Open RadioHead's page in the app store and install the module. Or, over SSH: `t48-app install radiohead.xombe`.

Each module takes its updates from this feed. RadioHead takes its updates from the feed it came from.

## Building

You need the [SDK](https://github.com/M0LTE/yealink-t48s-apps#writing-an-app) (`T48_SDK`), plus git, cmake and python3:

```
make            # every module, for the phone (build/arm) and for this PC (build/host)
make tools      # each module's test and timing tools
make test       # each module's tests, on this PC
make feed       # site/: every package, index.json and index.html
```

`make -C modules/radiohead.xombe` and the other targets work on one module.

## Adding a module

1. Make `modules/ID/` with a `manifest.json` (`"module_of": "radiohead"`, `"api"` 13 or more, as RadioHead needs, `"radio": { "role": "codec", ... }`), the program's source and a `Makefile` that includes `$(T48_SDK)/share/t48/app.mk` and has `tools` and `test` targets. [modules/radiohead.xombe](modules/radiohead.xombe) is the example.
2. Fetch third-party code at build time: clone it at a pinned commit and apply `patches/` (see [xombe.mk](modules/radiohead.xombe/xombe.mk)). Put only the patches in the repository, cut down to what is compiled.
3. Ship the third-party code's licence in the package beside the program (`EXTRA` in the Makefile), and say in the module's README what it is.
4. For tests, [scripts/tools/xbench.c](scripts/tools/xbench.c) runs any codec module as RadioHead does and times every answer. [scripts/testsignal.py](scripts/testsignal.py) makes test audio, so the repository holds no recorded speech, and [scripts/rms.py](scripts/rms.py) checks the level of what comes back.

## Releases

Push a tag `ID-vVERSION` matching `version` in that module's manifest, such as `radiohead.xombe-v0.2.1`. CI builds and tests everything, then attaches that module's package to a GitHub release of that name. The feed comes from `main`, so raise the version there too.

## Licence

AGPL-3.0-or-later ([LICENSE](LICENSE)), as libt48 is. Third-party code is under its own licence, given in each module's README and shipped in its package.
