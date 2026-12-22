// SPDX-License-Identifier: AGPL-3.0-or-later
/* radiohead.imbe: P25 Phase 1's IMBE in software, with mbelib-neo, as a codec
 * module of RadioHead (its MODULES.md). RadioHead starts this program with a
 * SEQPACKET socket on RADIO_MODULE_FD: JSON messages to agree what is wanted,
 * then one frame to a message, each answered in order. It ends when the
 * socket closes.
 *
 * Codec: p25-imbe, IMBE 4400, the 88 bits of one 20 ms frame with its error
 * correction taken off, as the P25 network carries it: the vectors u0 to u7
 * (12, 12, 12, 12, 11, 11, 11 and 7 bits) in order, each most significant bit
 * first, in 11 bytes. This is mbelib-neo's imbe_d[88].
 *
 * A channel is opened for the codec; it becomes an encoder or a decoder (or
 * both) with the first frame asked of it. The encoder answers each frame at
 * once; its analysis looks about 10 ms back.
 *
 * When a channel closes or is reset, its frame count and time per frame go to
 * standard error: the app log. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include "t48.h"
#include "mbelib-neo/mbelib.h"

#define VERSION "0.1.0"
#define CHANNELS 8
#define SAMPLES 160
#define BITS 88
#define BYTES 11

struct ch {
    int open;
    mbe_imbe4400_encoder *enc;
    mbe_parms *enc_mp;     /* the encoder's cur and prev */
    mbe_parms *dec_mp;     /* the decoder's cur, prev and prev enhanced */
    /* time per frame, for the log */
    unsigned long n_enc, n_dec;
    double t_enc, t_dec, max_enc, max_dec;
};

static int fd;
static struct ch ch[CHANNELS];

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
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
        fprintf(stderr, "radiohead.imbe: channel %d p25-imbe encoder: %lu frames, %.1f ms a frame, slowest %.1f ms\n", c,
                h->n_enc, h->t_enc / h->n_enc, h->max_enc);
    if (h->n_dec)
        fprintf(stderr, "radiohead.imbe: channel %d p25-imbe decoder: %lu frames, %.1f ms a frame, slowest %.1f ms\n", c,
                h->n_dec, h->t_dec / h->n_dec, h->max_dec);
}

static void drop(int c)
{
    report(c);
    if (ch[c].enc) mbe_imbe4400EncoderFree(ch[c].enc);
    free(ch[c].enc_mp);
    free(ch[c].dec_mp);
    memset(&ch[c], 0, sizeof ch[c]);
}

static mbe_imbe4400_encoder *encoder(struct ch *h)
{
    if (h->enc) return h->enc;
    mbe_parms *mp = calloc(3, sizeof *mp);
    mbe_imbe4400_encoder *e = mp ? mbe_imbe4400EncoderAlloc() : NULL;
    if (!e) { free(mp); return NULL; }
    mbe_initMbeParms(&mp[0], &mp[1], &mp[2]);
    h->enc = e;
    h->enc_mp = mp;
    return e;
}

static mbe_parms *decoder(struct ch *h)
{
    if (h->dec_mp) return h->dec_mp;
    mbe_parms *mp = calloc(3, sizeof *mp);
    if (mp) mbe_initMbeParms(&mp[0], &mp[1], &mp[2]);
    h->dec_mp = mp;
    return mp;
}

static void on_json(const char *b, size_t n)
{
    const char *e = b + n;
    char type[16] = "", codec[32] = "";
    double d = -1;
    t48_json_str(t48_json_get(b, e, "type"), e, type, sizeof type);
    if (!t48_json_num(t48_json_get(b, e, "channel"), e, &d) || d < 0 || d >= CHANNELS || d != (int)d) return;
    int c = (int)d;
    if (!strcmp(type, "open")) {
        t48_json_str(t48_json_get(b, e, "codec"), e, codec, sizeof codec);
        if (strcmp(codec, "p25-imbe")) { answer("nak", c, "unsupported_codec", "Only p25-imbe"); return; }
        drop(c);
        ch[c].open = 1;
        answer("ack", c, NULL, NULL);
    } else if (!strcmp(type, "reset")) {
        if (!ch[c].open) { answer("nak", c, "not_open", "Not open"); return; }
        drop(c);
        ch[c].open = 1;
        answer("ack", c, NULL, NULL);
    } else if (!strcmp(type, "close")) {
        drop(c);
    }
    /* anything else, settings among it: ignored, as the protocol asks */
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
        mbe_imbe4400_encoder *x = h && n == 4 + SAMPLES * 2 ? encoder(h) : NULL;
        if (x) {
            short pcm[SAMPLES];
            char bits[BITS];
            for (int i = 0; i < SAMPLES; i++) pcm[i] = (short)(b[4 + 2 * i] | b[5 + 2 * i] << 8);
            double t0 = now_ms();
            int r = mbe_encodeImbe4400ParmsShort(x, pcm, bits, &h->enc_mp[0], &h->enc_mp[1]);
            if (r >= 0) mbe_moveMbeParms(&h->enc_mp[0], &h->enc_mp[1]);
            double t = now_ms() - t0;
            if (r >= 0) {
                memset(out + 4, 0, BYTES);
                for (int i = 0; i < BITS; i++)
                    if (bits[i]) out[4 + i / 8] |= (uint8_t)(0x80 >> (i % 8));
                len += BYTES;
                h->n_enc++; h->t_enc += t; if (t > h->max_enc) h->max_enc = t;
            }
        }
    } else if (b[0] == 0x02) {   /* decode: a frame in, speech out */
        out[0] = 0x82;
        mbe_parms *mp = h && n == 4 + BYTES ? decoder(h) : NULL;
        if (mp) {
            char bits[BITS];
            short pcm[SAMPLES];
            for (int i = 0; i < BITS; i++) bits[i] = (char)(b[4 + i / 8] >> (7 - i % 8) & 1);
            /* the network's frames have had their errors corrected already */
            mbe_process_result r = {0};
            r.flags = MBE_PROCESS_FLAG_C0_VALID | MBE_PROCESS_FLAG_C4_VALID;
            double t0 = now_ms();
            if (mbe_processImbe4400Data(pcm, &r, bits, &mp[0], &mp[1], &mp[2]) < 0) memset(pcm, 0, sizeof pcm);
            double t = now_ms() - t0;
            h->n_dec++; h->t_dec += t; if (t > h->max_dec) h->max_dec = t;
            for (int i = 0; i < SAMPLES; i++) { out[4 + 2 * i] = (uint8_t)(pcm[i] & 0xFF); out[5 + 2 * i] = (uint8_t)((uint16_t)pcm[i] >> 8); }
            len += SAMPLES * 2;
        }
    } else return;   /* a kind this version does not know */
    if (send(fd, out, len, MSG_NOSIGNAL) < 0) exit(0);
}

int main(void)
{
    const char *f = getenv("RADIO_MODULE_FD");
    fd = f ? atoi(f) : 3;
    say("{\"type\":\"register\",\"protocol\":1,\"role\":\"codec\",\"name\":\"imbe\",\"version\":\"" VERSION "\","
        "\"codecs\":[{\"codec\":\"p25-imbe\",\"encode\":true,\"decode\":true}]}");
    uint8_t b[4096];
    for (;;) {
        ssize_t n = recv(fd, b, sizeof b - 1, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;   /* the socket has closed */
        if (b[0] == '{') { b[n] = 0; on_json((const char *)b, (size_t)n); }
        else if (n >= 4) on_frame(b, (size_t)n);
    }
    for (int c = 0; c < CHANNELS; c++) report(c);
    return 0;
}
