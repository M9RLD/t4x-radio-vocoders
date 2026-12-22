// SPDX-License-Identifier: AGPL-3.0-or-later
/* xbench: run a codec module as RadioHead does (MODULES.md) and time it. Starts
 * MODULE with a SEQPACKET socket on descriptor 3, waits for its register,
 * hands it settings, opens channel 0 to encode and channel 1 to decode CODEC,
 * then for each 20 ms frame of IN (8 kHz 16-bit little-endian mono) asks for
 * it encoded and the encoded frame decoded, one at a time, timing each answer
 * from send to reply. -p paces the frames 20 ms apart, as speech comes, instead
 * of as fast as it can; -t only encodes, as when transmitting. Writes the encoded frames to ENC and the decoded
 * speech to DEC if given. Prints the mean and slowest answer of each, and the
 * module's own CPU time a frame.
 *   xbench [-p] [-t] [-s key=value]... [-e ENC] [-o DEC] MODULE CODEC IN */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int fd;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int get(uint8_t *b, size_t n, int ms)
{
    struct timeval tv = {ms / 1000, ms % 1000 * 1000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    ssize_t r = recv(fd, b, n, 0);
    if (r <= 0) { fprintf(stderr, "xbench: no answer from the module (%s)\n", r < 0 ? strerror(errno) : "closed"); exit(1); }
    return (int)r;
}

static void put(const void *b, size_t n)
{
    if (send(fd, b, n, MSG_NOSIGNAL) < 0) { perror("xbench: send"); exit(1); }
}

static void expect_ack(int c)
{
    char b[512];
    int n = get((uint8_t *)b, sizeof b - 1, 1000);
    b[n] = 0;
    char want[32];
    snprintf(want, sizeof want, "\"channel\":%d", c);
    if (!strstr(b, "\"ack\"") || !strstr(b, want)) { fprintf(stderr, "xbench: wanted an ack on %d, got %s\n", c, b); exit(1); }
}

struct t { double sum, max; double *all; int n; };

static void note(struct t *t, double ms) { t->sum += ms; if (ms > t->max) t->max = ms; t->all[t->n++] = ms; }
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static void show(const char *what, struct t *t)
{
    if (!t->n) return;
    int over = 0;
    for (int i = 0; i < t->n; i++) over += t->all[i] > 20;
    qsort(t->all, (size_t)t->n, sizeof *t->all, cmp);
    printf("%s: %d frames, mean %.2f ms, median %.2f, 99%% %.2f, slowest %.2f ms; over 20 ms: %d\n", what, t->n,
           t->sum / t->n, t->all[t->n / 2], t->all[t->n * 99 / 100], t->max, over);
}

int main(int argc, char **argv)
{
    int paced = 0, enc_only = 0, opt;
    char settings[1024] = "";
    size_t sl = 0;
    const char *encpath = NULL, *decpath = NULL;
    while ((opt = getopt(argc, argv, "pts:e:o:")) != -1) {
        if (opt == 'p') paced = 1;
        else if (opt == 't') enc_only = 1;
        else if (opt == 'e') encpath = optarg;
        else if (opt == 'o') decpath = optarg;
        else if (opt == 's') {
            char *eq = strchr(optarg, '=');
            if (!eq) { fprintf(stderr, "xbench: -s key=value\n"); return 2; }
            sl += (size_t)snprintf(settings + sl, sizeof settings - sl, "%s\"%.*s\":\"%s\"", sl ? "," : "", (int)(eq - optarg), optarg, eq + 1);
        } else return 2;
    }
    if (argc - optind != 3) {
        fprintf(stderr, "usage: xbench [-p] [-t] [-s key=value]... [-e ENC] [-o DEC] MODULE CODEC IN.raw\n");
        return 2;
    }
    const char *mod = argv[optind], *codec = argv[optind + 1], *in = argv[optind + 2];
    FILE *f = fopen(in, "rb");
    if (!f) { perror(in); return 1; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    int frames = (int)(size / 320);
    int16_t *pcm = malloc((size_t)frames * 320 + 1);
    if (fread(pcm, 320, (size_t)frames, f) != (size_t)frames) { perror(in); return 1; }
    fclose(f);
    FILE *fe = encpath ? fopen(encpath, "wb") : NULL, *fd_out = decpath ? fopen(decpath, "wb") : NULL;

    int sv[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sv) < 0) { perror("socketpair"); return 1; }
    pid_t pid = fork();
    if (pid == 0) {
        close(sv[0]);   /* first: it may be descriptor 3 */
        if (sv[1] != 3) { dup2(sv[1], 3); close(sv[1]); }
        int null = open("/dev/null", O_RDONLY);
        dup2(null, 0);
        setenv("RADIO_MODULE_FD", "3", 1);
        execl(mod, mod, (char *)NULL);
        perror(mod);
        _exit(127);
    }
    close(sv[1]);
    fd = sv[0];
    uint8_t b[4096];
    int n = get(b, sizeof b - 1, 3000);
    b[n] = 0;
    printf("register: %s\n", (char *)b);
    if (settings[0]) {
        char m[1200];
        snprintf(m, sizeof m, "{\"type\":\"settings\",\"values\":{%s}}", settings);
        put(m, strlen(m));
    }
    char m[128];
    snprintf(m, sizeof m, "{\"type\":\"open\",\"channel\":0,\"codec\":\"%s\"}", codec);
    put(m, strlen(m));
    expect_ack(0);
    snprintf(m, sizeof m, "{\"type\":\"open\",\"channel\":1,\"codec\":\"%s\"}", codec);
    put(m, strlen(m));
    expect_ack(1);

    struct t te = {0, 0, calloc((size_t)frames + 1, sizeof(double)), 0}, td = {0, 0, calloc((size_t)frames + 1, sizeof(double)), 0};
    uint8_t req[4 + 320];
    int bytes = 0;
    double start = now_ms();


    for (int i = 0; i < frames; i++) {
        if (paced) {
            double due = start + 20.0 * i, w = due - now_ms();
            if (w > 0) { struct timespec ts = {0, (long)(w * 1e6)}; nanosleep(&ts, NULL); }
        }
        req[0] = 0x01; req[1] = 0; req[2] = (uint8_t)i; req[3] = (uint8_t)(i >> 8);
        for (int k = 0; k < 160; k++) { uint16_t s = (uint16_t)pcm[i * 160 + k]; req[4 + 2 * k] = (uint8_t)s; req[5 + 2 * k] = (uint8_t)(s >> 8); }
        double t0 = now_ms();
        put(req, sizeof req);
        n = get(b, sizeof b, 1000);
        note(&te, now_ms() - t0);
        if (b[0] != 0x81 || b[1] != 0 || b[2] != req[2] || b[3] != req[3] || n < 5) { fprintf(stderr, "xbench: bad encode answer at %d (%d bytes)\n", i, n); return 1; }
        bytes = n - 4;
        if (fe) fwrite(b + 4, 1, (size_t)bytes, fe);
        if (enc_only) continue;
        uint8_t dq[4 + 16];
        dq[0] = 0x02; dq[1] = 1; dq[2] = req[2]; dq[3] = req[3];
        memcpy(dq + 4, b + 4, (size_t)bytes);
        t0 = now_ms();
        put(dq, 4 + (size_t)bytes);
        n = get(b, sizeof b, 1000);
        note(&td, now_ms() - t0);
        if (b[0] != 0x82 || b[1] != 1 || n != 4 + 320) { fprintf(stderr, "xbench: bad decode answer at %d (%d bytes)\n", i, n); return 1; }
        if (fd_out) fwrite(b + 4, 1, 320, fd_out);
    }
    double wall = now_ms() - start;
    close(fd);
    int st;
    waitpid(pid, &st, 0);
    struct rusage ru;
    getrusage(RUSAGE_CHILDREN, &ru);
    double cpu = ru.ru_utime.tv_sec * 1e3 + ru.ru_utime.tv_usec / 1e3 + ru.ru_stime.tv_sec * 1e3 + ru.ru_stime.tv_usec / 1e3;
    printf("%s, %d-byte frames, %s\n", codec, bytes, paced ? "paced at 20 ms" : "as fast as it answers");
    show("encode", &te);
    show("decode", &td);
    printf("module CPU: %.2f ms a frame (%s), %.1f%% of real time; wall %.0f ms for %.0f ms of speech\n",
           cpu / frames, enc_only ? "encode" : "encode and decode", cpu / (frames * 20.0) * 100, wall, frames * 20.0);
    if (fe) fclose(fe);
    if (fd_out) fclose(fd_out);
    return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : 1;
}
