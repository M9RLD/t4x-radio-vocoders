// SPDX-License-Identifier: AGPL-3.0-or-later
/* xcheck: are xombe's 9-byte frames the ones RadioHead sends and expects? RadioHead's
 * silence frames (dmr.c, dstar.c: what a DVSI chip makes, at DMR's rate 33
 * and D-STAR's 2400+1200) go through xombe's decoders, which must find them
 * error-free; the same frames with their bytes or bits in the other order
 * must not be. Then xombe's own encoder's silence, beside RadioHead's.
 * Exit status 0 if all agree. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "xombe.h"

static const uint8_t dmr_silence[9] = {0xB9, 0xE8, 0x81, 0x52, 0x61, 0x73, 0x00, 0x2A, 0x6B};
static const uint8_t ds_silence[9] = {0x9E, 0x8D, 0x32, 0x88, 0x26, 0x1A, 0x3F, 0x61, 0xE8};
static const char *cls[] = {"voice", "erasure", "silence", "tone"};

static int check(const char *what, enum xombe_codec c, const uint8_t f[9], int want_clean)
{
    static xombe_dec_mem mem;
    xombe_dec *d = xombe_dec_init(&mem, c);
    int16_t pcm[160];
    xombe_decision dd;
    xombe_dec_frame(d, f, 0, pcm);
    xombe_dec_decision_get(d, &dd);
    int clean = dd.e0 == 0 && dd.e1 == 0 && !dd.bf;
    printf("%-34s %s: class %s, Golay corrections %d + %d, bad frame %d: %s\n", what, c == XOMBE_DMR ? "DMR   " : "D-STAR",
           cls[dd.cls], dd.e0, dd.e1, dd.bf, clean == want_clean ? "as expected" : "WRONG");
    return clean == want_clean;
}

static void flip(const uint8_t in[9], uint8_t bytes[9], uint8_t bits[9])
{
    for (int i = 0; i < 9; i++) {
        bytes[i] = in[8 - i];
        uint8_t v = in[i], r = 0;
        for (int k = 0; k < 8; k++) r |= (uint8_t)(((v >> k) & 1) << (7 - k));
        bits[i] = r;
    }
}

static void hex(const char *what, const uint8_t f[9])
{
    printf("%-34s", what);
    for (int i = 0; i < 9; i++) printf("%02x", f[i]);
    printf("\n");
}

int main(void)
{
    int ok = 1;
    uint8_t by[9], bi[9];
    ok &= check("RadioHead's DMR silence", XOMBE_DMR, dmr_silence, 1);
    flip(dmr_silence, by, bi);
    ok &= check("  its bytes reversed", XOMBE_DMR, by, 0);
    ok &= check("  each byte's bits reversed", XOMBE_DMR, bi, 0);
    ok &= check("RadioHead's D-STAR silence", XOMBE_DSTAR, ds_silence, 1);
    flip(ds_silence, by, bi);
    ok &= check("  its bytes reversed", XOMBE_DSTAR, by, 0);
    ok &= check("  each byte's bits reversed", XOMBE_DSTAR, bi, 0);

    /* xombe's encoders, fed silence: what they answer while the delay fills, and after */
    static xombe_enc_mem em;
    xombe_enc_cfg cfg;
    int16_t z[160] = {0};
    uint8_t f[9];
    for (int k = 0; k < 2; k++) {
        xombe_enc_cfg_default(&cfg);
        cfg.outputs = k ? XOMBE_ENC_DSTAR : XOMBE_ENC_DMR;
        xombe_enc *e = xombe_enc_init(&em, &cfg);
        for (int i = 0; i < 8; i++) {
            int r = k ? xombe_enc_frame(e, z, NULL, NULL, f) : xombe_enc_frame(e, z, NULL, f, NULL);
            char what[64];
            snprintf(what, sizeof what, "xombe %s encoder, frame %d (%s)", k ? "D-STAR" : "DMR", i, r == 1 ? "output" : "fill");
            if (i == 0 || i == 7) hex(what, f);
            if (i == 7) ok &= check("  decoded", k ? XOMBE_DSTAR : XOMBE_DMR, f, 1);
        }
        hex(k ? "RadioHead's D-STAR silence" : "RadioHead's DMR silence", k ? ds_silence : dmr_silence);
    }
    printf("%s\n", ok ? "frames agree" : "FRAMES DISAGREE");
    return ok ? 0 : 1;
}
