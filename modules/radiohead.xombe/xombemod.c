// SPDX-License-Identifier: AGPL-3.0-or-later
/* radiohead.xombe: DMR's and D-STAR's AMBE in software, with xombe, as a codec
 * module of RadioHead (RadioHead's MODULES.md). RadioHead starts this program
 * with a SEQPACKET socket on RADIO_MODULE_FD: JSON messages to agree what is
 * wanted, then one frame to a message, each answered in order. It ends when
 * RadioHead closes the socket.
 *
 * Codecs: dmr-ambe, AMBE+2 2450 with FEC to 3600, the 72 bits a DMR voice
 * burst carries for each of its three frames (DVSI's rate 33), and
 * dstar-ambe, AMBE 2400 with FEC to 3600, as D-STAR carries it. xombe's
 * 9-byte frames are exactly these, most significant bit first, as RadioHead's.
 *
 * A channel is opened for a codec; it becomes an encoder or a decoder (or
 * both) with the first frame asked of it. xombe's encoder answers each frame
 * with the frame of the speech three calls earlier (four for D-STAR): the
 * first answers are the codec's silence, which is what RadioHead wants for its
 * padding frame, and the last three of a transmission are not sent.
 *
 * Settings (the manifest's): "fast", the open-loop DMR quantiser, faster and
 * worse, on by default; "ns", the encoder's noise suppression, on. When a channel closes or is
 * reset, its frame count and time per frame go to standard error: the app log.
 * RADIOHEAD_XOMBE_STATS, if set, names a file of counts, for the tests. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include "t48.h"
#include "xombe.h"

#define VERSION "0.2.1"
#define CHANNELS 8
#define SAMPLES 160
#define BYTES XOMBE_FRAME_BYTES

static const char *const codec_name[2] = {"dmr-ambe", "dstar-ambe"};

struct ch {
    int open;
    enum xombe_codec codec;
    xombe_enc *enc;
    xombe_dec *dec;
    void *enc_mem, *dec_mem;
    /* time per frame, for the log */
    unsigned long n_enc, n_dec;
    double t_enc, t_dec, max_enc, max_dec;
};

static int fd;
static struct ch ch[CHANNELS];
static int set_fast = 1, set_ns = 1;

/* the tests' counts */
static const char *stats_path;
static unsigned long st_enc, st_dec, st_voice, st_silence, st_tone, st_erasure, st_bad, st_fec;
static double st_energy;
static unsigned long st_energy_n;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void stats(void)
{
    if (!stats_path) return;
    FILE *f = fopen(stats_path, "w");
    if (!f) return;
    double rms = st_energy_n ? __builtin_sqrt(st_energy / st_energy_n) : 0;
    fprintf(f, "encoded %lu decoded %lu voice %lu silence %lu tone %lu erasure %lu bad %lu fec %lu rms %.0f fast %d ns %d\n",
            st_enc, st_dec, st_voice, st_silence, st_tone, st_erasure, st_bad, st_fec, rms, set_fast, set_ns);
    fclose(f);
}

static void say(const char *s)
{
    if (send(fd, s, strlen(s), MSG_NOSIGNAL) < 0) exit(0);
}

static void answer(const char *type, int c, const char *code, const char *text)
{
    char b[256];
    if (code) snprintf(b, sizeof b, "{\"type\":\"%s\",\"channel\":%d,\"code\":\"%s\",\"text\":\"%s\"}", type, c, code, text);
    else snprintf(b, sizeof b, "{\"type\":\"%s\",\"channel\":%d}", type, c);
    say(b);
}

static void report(int c)
{
    struct ch *h = &ch[c];
    if (h->n_enc)
        fprintf(stderr, "radiohead.xombe: channel %d %s encoder: %lu frames, %.1f ms a frame, slowest %.1f ms\n", c,
                codec_name[h->codec], h->n_enc, h->t_enc / h->n_enc, h->max_enc);
    if (h->n_dec)
        fprintf(stderr, "radiohead.xombe: channel %d %s decoder: %lu frames, %.1f ms a frame, slowest %.1f ms\n", c,
                codec_name[h->codec], h->n_dec, h->t_dec / h->n_dec, h->max_dec);
}

static void drop(int c)
{
    report(c);
    free(ch[c].enc_mem);
    free(ch[c].dec_mem);
    memset(&ch[c], 0, sizeof ch[c]);
    stats();
}

static xombe_enc *encoder(struct ch *h)
{
    if (h->enc) return h->enc;
    xombe_enc_cfg cfg;
    xombe_enc_cfg_default(&cfg);
    cfg.outputs = h->codec == XOMBE_DSTAR ? XOMBE_ENC_DSTAR : XOMBE_ENC_DMR;
    cfg.dmr_quant = set_fast ? XOMBE_ENC_QUANT_OPEN : XOMBE_ENC_QUANT_CLOSED;
    cfg.ns = set_ns;
    if (!h->enc_mem) h->enc_mem = malloc(xombe_enc_size());
    if (h->enc_mem) h->enc = xombe_enc_init(h->enc_mem, &cfg);
    return h->enc;
}

static xombe_dec *decoder(struct ch *h)
{
    if (h->dec) return h->dec;
    if (!h->dec_mem) h->dec_mem = malloc(xombe_dec_size());
    if (h->dec_mem) h->dec = xombe_dec_init(h->dec_mem, h->codec);
    return h->dec;
}

static void on_settings(const char *b, const char *e)
{
    const char *v = t48_json_get(b, e, "values");
    if (!v) return;
    char s[8];
    if (t48_json_str(t48_json_get(v, e, "fast"), e, s, sizeof s)) set_fast = !strcmp(s, "true");
    if (t48_json_str(t48_json_get(v, e, "ns"), e, s, sizeof s)) set_ns = !strcmp(s, "true");
    fprintf(stderr, "radiohead.xombe: %s quantiser, noise suppression %s\n", set_fast ? "open-loop (fast)" : "closed-loop",
            set_ns ? "on" : "off");
    stats();
}

static void on_json(const char *b, size_t n)
{
    const char *e = b + n;
    char type[16] = "", codec[32] = "";
    double d = -1;
    t48_json_str(t48_json_get(b, e, "type"), e, type, sizeof type);
    if (!strcmp(type, "settings")) { on_settings(b, e); return; }
    if (!t48_json_num(t48_json_get(b, e, "channel"), e, &d) || d < 0 || d >= CHANNELS || d != (int)d) return;
    int c = (int)d;
    if (!strcmp(type, "open")) {
        t48_json_str(t48_json_get(b, e, "codec"), e, codec, sizeof codec);
        int k = !strcmp(codec, "dmr-ambe") ? XOMBE_DMR : !strcmp(codec, "dstar-ambe") ? XOMBE_DSTAR : -1;
        if (k < 0) { answer("nak", c, "unsupported_codec", "Only dmr-ambe and dstar-ambe"); return; }
        drop(c);
        ch[c].open = 1;
        ch[c].codec = (enum xombe_codec)k;
        answer("ack", c, NULL, NULL);
    } else if (!strcmp(type, "reset")) {
        if (!ch[c].open) { answer("nak", c, "not_open", "Not open"); return; }
        enum xombe_codec k = ch[c].codec;
        drop(c);
        ch[c].open = 1;
        ch[c].codec = k;
        answer("ack", c, NULL, NULL);
    } else if (!strcmp(type, "close")) {
        drop(c);
    }
    /* anything else: ignored, as the protocol asks */
}

/* a frame: kind, channel, sequence (two bytes, little-endian), then the data.
 * The answer carries the same channel and sequence. */
static void on_frame(const uint8_t *b, size_t n)
{
    uint8_t out[4 + SAMPLES * 2];
    int c = b[1];
    size_t len = 4;
    struct ch *h = c < CHANNELS && ch[c].open ? &ch[c] : NULL;
    out[1] = b[1]; out[2] = b[2]; out[3] = b[3];
    if (b[0] == 0x01) {   /* encode: speech in, a frame out */
        out[0] = 0x81;
        xombe_enc *x = h && n == 4 + SAMPLES * 2 ? encoder(h) : NULL;
        if (x) {
            int16_t pcm[SAMPLES];
            for (int i = 0; i < SAMPLES; i++) pcm[i] = (int16_t)(b[4 + 2 * i] | b[5 + 2 * i] << 8);
            double t0 = now_ms();
            int r = h->codec == XOMBE_DSTAR ? xombe_enc_frame(x, pcm, NULL, NULL, out + 4)
                                            : xombe_enc_frame(x, pcm, NULL, out + 4, NULL);
            double t = now_ms() - t0;
            if (r >= 0) {
                len += BYTES;
                h->n_enc++; h->t_enc += t; if (t > h->max_enc) h->max_enc = t;
                st_enc++;
            }
        }
    } else if (b[0] == 0x02) {   /* decode: a frame in, speech out */
        out[0] = 0x82;
        xombe_dec *x = h && n == 4 + BYTES ? decoder(h) : NULL;
        if (x) {
            int16_t pcm[SAMPLES];
            double t0 = now_ms();
            xombe_dec_frame(x, b + 4, 0, pcm);
            double t = now_ms() - t0;
            h->n_dec++; h->t_dec += t; if (t > h->max_dec) h->max_dec = t;
            for (int i = 0; i < SAMPLES; i++) { out[4 + 2 * i] = (uint8_t)(pcm[i] & 0xFF); out[5 + 2 * i] = (uint8_t)((uint16_t)pcm[i] >> 8); }
            len += SAMPLES * 2;
            if (stats_path) {
                xombe_decision dd;
                xombe_dec_decision_get(x, &dd);
                st_dec++;
                if (dd.cls == XOMBE_CLASS_VOICE) st_voice++;
                else if (dd.cls == XOMBE_CLASS_SILENCE) st_silence++;
                else if (dd.cls == XOMBE_CLASS_TONE) st_tone++;
                else st_erasure++;
                if (dd.bf) st_bad++;
                if (dd.e0 > 0) st_fec += (unsigned long)dd.e0;
                if (dd.e1 > 0) st_fec += (unsigned long)dd.e1;
                for (int i = 0; i < SAMPLES; i++) st_energy += (double)pcm[i] * pcm[i];
                st_energy_n += SAMPLES;
            }
        }
    } else return;   /* a kind this version does not know */
    if (send(fd, out, len, MSG_NOSIGNAL) < 0) exit(0);
    if (stats_path && (st_enc + st_dec) % 10 == 0) stats();
}

int main(void)
{
    const char *f = getenv("RADIO_MODULE_FD");
    fd = f ? atoi(f) : 3;
    stats_path = getenv("RADIOHEAD_XOMBE_STATS");
    if (stats_path && !*stats_path) stats_path = NULL;
    say("{\"type\":\"register\",\"protocol\":1,\"role\":\"codec\",\"name\":\"xombe\",\"version\":\"" VERSION "\","
        "\"codecs\":[{\"codec\":\"dmr-ambe\",\"encode\":true,\"decode\":true},"
        "{\"codec\":\"dstar-ambe\",\"encode\":true,\"decode\":true}]}");
    stats();
    uint8_t b[4096];
    for (;;) {
        ssize_t n = recv(fd, b, sizeof b - 1, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;   /* RadioHead has closed it */
        if (b[0] == '{') { b[n] = 0; on_json((const char *)b, (size_t)n); }
        else if (n >= 4) on_frame(b, (size_t)n);
    }
    for (int c = 0; c < CHANNELS; c++) report(c);
    return 0;
}
