/* SPDX-License-Identifier: GPL-3.0-only */
/* soundlab texture PREFIX [--from S] [--to S] [--root NOTE] [--png FILE]: the numbers of a held texture (wind, rain, a night, a drone), which `measure` does not have, and one picture
 * of it: on top the level over time (50 ms RMS, 6 dB a line), below the spectrogram, 40 Hz to 16 kHz (lines at 100 Hz, 1 kHz and 10 kHz; a tick every second, a long one every ten).
 *   level    LUFS; the 50 ms levels' 5th, 50th and 95th percentile, and the same of 1 s levels (the slow swell)
 *   events   the loudest 20 ms frame over the bed around it (the median of the 2 s it stands in); how many a second stand 4 dB out of that median
 *   bands    the energy's share under 150 Hz, 150-400, 400-1k, 1k-2.5k, 2.5k-6k, 6k-10k, above; the centroid; the slope from 500 Hz to 8 kHz, dB an octave (power a Hz)
 *   repeat   the largest correlation of the sound's 24-band 50 ms fluctuation with itself later (lag 4 s to half the range), and the lag: a loop reads near 1, chance under 0.3
 *   start    the first 20 ms over the steady level, and when it is within 6 dB of it; end: how long after the keys go up (the json's ringout_start) it is 20 and 40 dB down
 *   peaks    the strongest narrow peaks of the long spectrum, with their distance from the root in semitones (--root, a MIDI note) */
#include "sl_lab.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define NB 24                                           /* bands of the repeat test: a third of an octave from 80 Hz */
#define PW 1200
#define PH_LEV 170
#define PH_SPC 400
#define PH_ALL (PH_LEV + 10 + PH_SPC)

static double pdb(double p) { return 10.0 * log10(p > 1e-14 ? p : 1e-14); }

/* ---- a PNG with stored blocks (no library) */
static unsigned long crc_t[256];
static unsigned long crc_of(unsigned long c, const unsigned char *b, size_t n)
{
    size_t i;
    if (!crc_t[1])
        for (i = 0; i < 256; i++) {
            unsigned long v = (unsigned long)i;
            int k;
            for (k = 0; k < 8; k++)
                v = v & 1 ? 0xEDB88320ul ^ (v >> 1) : v >> 1;
            crc_t[i] = v;
        }
    for (i = 0; i < n; i++)
        c = crc_t[(c ^ b[i]) & 255] ^ (c >> 8);
    return c;
}
static void be32(unsigned char *b, unsigned long v) { b[0] = (unsigned char)(v >> 24), b[1] = (unsigned char)(v >> 16), b[2] = (unsigned char)(v >> 8), b[3] = (unsigned char)v; }
static void chunk(FILE *f, const char *type, const unsigned char *d, size_t n)
{
    unsigned char b[8];
    unsigned long c;
    be32(b, (unsigned long)n);
    memcpy(b + 4, type, 4);
    fwrite(b, 1, 8, f);
    fwrite(d, 1, n, f);
    c = crc_of(0xFFFFFFFFul, b + 4, 4);
    c = crc_of(c, d, n) ^ 0xFFFFFFFFul;
    be32(b, c);
    fwrite(b, 1, 4, f);
}
static int png_write(const char *fn, const unsigned char *rgb, int w, int h)
{
    FILE *f = fopen(fn, "wb");
    size_t raw = (size_t)h * (size_t)(3 * w + 1), pos = 0, z = 0;
    unsigned char *r, *d, hd[13];
    unsigned long a = 1, b = 0;
    int y;
    if (!f)
        return -1;
    r = (unsigned char *)malloc(raw);
    d = (unsigned char *)malloc(raw + raw / 60000 * 5 + 64);
    for (y = 0; y < h; y++) {
        r[pos++] = 0;
        memcpy(r + pos, rgb + (size_t)y * 3 * (size_t)w, 3 * (size_t)w);
        pos += 3 * (size_t)w;
    }
    d[z++] = 0x78, d[z++] = 1;
    for (pos = 0; pos < raw;) {
        size_t n = raw - pos > 60000 ? 60000 : raw - pos, i;
        d[z++] = pos + n == raw;
        d[z++] = (unsigned char)n, d[z++] = (unsigned char)(n >> 8), d[z++] = (unsigned char)~n, d[z++] = (unsigned char)(~n >> 8);
        memcpy(d + z, r + pos, n);
        for (i = 0; i < n; i++)
            a = (a + r[pos + i]) % 65521, b = (b + a) % 65521;
        z += n, pos += n;
    }
    be32(d + z, b << 16 | a);
    z += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be32(hd, (unsigned long)w), be32(hd + 4, (unsigned long)h);
    hd[8] = 8, hd[9] = 2, hd[10] = hd[11] = hd[12] = 0;
    chunk(f, "IHDR", hd, 13);
    chunk(f, "IDAT", d, z);
    chunk(f, "IEND", d, 0);
    free(r), free(d);
    return fclose(f);
}
static void px(unsigned char *im, int x, int y, int r, int g, int b)
{
    if (x >= 0 && y >= 0 && x < PW && y < PH_ALL)
        im[3 * (y * PW + x)] = (unsigned char)r, im[3 * (y * PW + x) + 1] = (unsigned char)g, im[3 * (y * PW + x) + 2] = (unsigned char)b;
}

/* the frames' levels, dB */
static double *levels(const double *x, long n, long fr, long *nf)
{
    long i, k = n / fr;
    double *d = (double *)malloc(sizeof(double) * (size_t)(k + 1));
    for (i = 0; i < k; i++)
        d[i] = 20.0 * log10(sl_rms(x + i * fr, (size_t)fr) + 1e-7);
    *nf = k;
    return d;
}

static void picture(const char *fn, const double *x, long n, int sr)
{
    enum { N = 4096 };
    static double w[N], pw[N / 2 + 1];
    unsigned char *im = (unsigned char *)calloc(PW * PH_ALL, 3);
    long nf, i, k;
    double *d = levels(x, n, sr / 20, &nf), top = -200, smax = -200, *sp = (double *)malloc(sizeof(double) * PW * PH_SPC);
    int c, y, last = -1;
    for (i = 0; i < nf; i++)
        top = d[i] > top ? d[i] : top;
    top = ceil(top / 6) * 6;
    for (y = 0; y < PH_LEV; y++)
        for (c = 0; c < PW; c++)
            px(im, c, y, 12, 14, 20);
    for (k = 1; k * 6 * PH_LEV / 48 < PH_LEV; k++)
        for (c = 0; c < PW; c++)
            px(im, c, (int)(k * 6 * PH_LEV / 48), 46, 50, 60);
    for (c = 0; c < PW; c++) {
        double v = d[(long)((double)c * (double)nf / PW)];
        int yy = (int)((top - v) * PH_LEV / 48.0), a, b;
        yy = yy < 0 ? 0 : yy >= PH_LEV ? PH_LEV - 1 : yy;
        a = last < 0 ? yy : last < yy ? last : yy, b = last < 0 ? yy : last > yy ? last : yy;
        for (y = a; y <= b; y++)
            px(im, c, y, 120, 220, 170);
        last = yy;
    }
    for (c = 0; c < PW; c++) {
        long at = (long)((double)c * (double)(n - N) / PW);
        for (i = 0; i < N; i++)
            w[i] = x[at + i] * sl_hann((size_t)i, N);
        sl_rfft_power(w, N, pw);
        for (y = 0; y < PH_SPC; y++) {
            double f0 = 40 * pow(400.0, (double)(PH_SPC - 1 - y) / PH_SPC), f1 = 40 * pow(400.0, (double)(PH_SPC - y) / PH_SPC), s = 0;
            long a = (long)(f0 * N / sr), b = (long)(f1 * N / sr), q = 0;
            for (k = a; k <= b && k <= N / 2; k++)
                s += pw[k], q++;
            s = pdb(s / (double)(q ? q : 1)) + 3.0 * log2(f0 / 1000.0);   /* (pink reads flat) */
            sp[y * PW + c] = s;
            smax = s > smax ? s : smax;
        }
    }
    for (y = 0; y < PH_SPC; y++)
        for (c = 0; c < PW; c++) {
            double v = (sp[y * PW + c] - (smax - 60)) / 60;
            int r, g, b;
            v = v < 0 ? 0 : v;
            r = (int)(255 * (v < .5 ? v * 1.1 : .55 + (v - .5) * .9)), g = (int)(255 * v * v), b = (int)(255 * (v < .5 ? v * 1.2 : .6 - (v - .5) * .9));
            px(im, c, PH_LEV + 10 + y, r, g, b);
        }
    for (k = 100; k <= 10000; k *= 10) {
        int yy = PH_LEV + 10 + (int)(PH_SPC * (1 - log((double)k / 40) / log(400.0)));
        for (c = 0; c < PW; c += 3)
            px(im, c, yy, 150, 150, 160);
    }
    for (k = 0; k * sr < n; k++)
        for (y = 0; y < (k % 10 ? 4 : 10); y++)
            px(im, (int)((double)(k * sr) * PW / (double)n), PH_LEV + 9 - y, 210, 210, 210);
    if (png_write(fn, im, PW, PH_ALL))
        fprintf(stderr, "soundlab texture: cannot write %s\n", fn);
    free(im), free(d), free(sp);
}

int sl_texture_main(int argc, char **argv)
{
    static const double ED[8] = {20, 150, 400, 1000, 2500, 6000, 10000, 22050};
    enum { N = 32768, H = 2205 };
    char fn[1024], png[1024] = "";
    const char *prefix = 0;
    double from = 0, to = -1, ring = -1, *m, *d50, *d1, *d20, *pw, *lp, *bv, tot = 0, cen = 0, bnd[7] = {0}, ev = 0, best = 0, sy = 0, sx = 0, sxx = 0, sxy = 0, st, evt = 0;
    long n, i, k, a, b, nf50, nf1, nf20, cnt = 0, np = 0, blag = 0, nh, ons = -1;
    int root = 0, q, sr;
    sl_wav w;
    sl_jv *j;
    static double x[N], p1[N / 2 + 1];
    for (q = 1; q < argc; q++) {
        if (!strcmp(argv[q], "--from") && q + 1 < argc) from = atof(argv[++q]);
        else if (!strcmp(argv[q], "--to") && q + 1 < argc) to = atof(argv[++q]);
        else if (!strcmp(argv[q], "--root") && q + 1 < argc) root = atoi(argv[++q]);
        else if (!strcmp(argv[q], "--png") && q + 1 < argc) snprintf(png, sizeof png, "%s", argv[++q]);
        else prefix = argv[q];
    }
    if (!prefix) {
        puts("usage: soundlab texture PREFIX [--from S] [--to S] [--root NOTE] [--png FILE]");
        return 2;
    }
    snprintf(fn, sizeof fn, "%s.wav", prefix);
    if (sl_wav_read(fn, &w)) {
        fprintf(stderr, "soundlab texture: cannot read %s\n", fn);
        return 1;
    }
    snprintf(fn, sizeof fn, "%s.json", prefix);
    if ((j = sl_json_load(fn)) != 0) {
        ring = sl_json_num(sl_json_get(j, "ringout_start"), -1);
        sl_json_free(j);
    }
    sr = w.sr;
    m = (double *)malloc(sizeof(double) * (w.n + 1));
    for (i = 0; i < (long)w.n; i++)
        m[i] = (w.l[i] + w.r[i]) / 2;
    if (!png[0])
        snprintf(png, sizeof png, "%s.png", prefix);
    picture(png, m, (long)w.n, sr);
    a = (long)(from * sr);
    b = to > 0 ? (long)(to * sr) : ring > 0 ? (long)(ring * sr) : (long)w.n;
    b = b > (long)w.n ? (long)w.n : b;
    n = b - a;
    if (n < 4 * sr) {
        fprintf(stderr, "soundlab texture: the range is under 4 s\n");
        return 1;
    }
    d50 = levels(m + a, n, sr / 20, &nf50);
    d20 = levels(m + a, n, sr / 50, &nf20);
    d1 = levels(m + a, n, sr, &nf1);
    printf("%s  %.0f to %.0f s\n  level   %.1f LUFS; 50 ms: 5%% %.1f  50%% %.1f  95%% %.1f dB; 1 s: %.1f .. %.1f dB (10%% to 90%%: %.1f dB)\n", prefix, from, (double)b / sr,
           sl_lufs(w.l + a, w.r + a, (size_t)n, sr), sl_percentile(d50, (size_t)nf50, 5), sl_median(d50, (size_t)nf50), sl_percentile(d50, (size_t)nf50, 95),
           sl_percentile(d1, (size_t)nf1, 0), sl_percentile(d1, (size_t)nf1, 100), sl_percentile(d1, (size_t)nf1, 90) - sl_percentile(d1, (size_t)nf1, 10));
    /* events: 20 ms frames over the median of the 100 around them */
    for (i = 0; i < nf20; i++) {
        long lo = i - 50 < 0 ? 0 : i - 50, hi = i + 50 > nf20 ? nf20 : i + 50;
        double o = d20[i] - sl_median(d20 + lo, (size_t)(hi - lo));
        if (o > ev)
            ev = o, evt = (double)i / 50 + from;
        if (o > 4 && ons != i - 1)
            cnt++;
        if (o > 4)
            ons = i;
    }
    printf("  events  the loudest %.1f dB over the bed around it (at %.1f s); %.1f a second stand 4 dB out\n", ev, evt, (double)cnt * 50 / (double)nf20);
    /* the long spectrum */
    pw = (double *)calloc(N / 2 + 1, sizeof(double));
    for (i = a; i + N <= b; i += N / 2) {
        for (k = 0; k < N; k++)
            x[k] = m[i + k] * sl_hann((size_t)k, N);
        sl_rfft_power(x, N, p1);
        for (k = 0; k <= N / 2; k++)
            pw[k] += p1[k];
    }
    for (k = 1; k <= N / 2; k++) {
        double f = (double)k * sr / N;
        if (f < 20)
            continue;
        tot += pw[k], cen += pw[k] * f;
        for (q = 0; q < 7; q++)
            if (f >= ED[q] && f < ED[q + 1])
                bnd[q] += pw[k];
    }
    for (st = 500; st < 8000; st *= 1.2599) {
        double s = 0;
        long lo = (long)(st * N / sr), hi = (long)(st * 1.2599 * N / sr);
        for (k = lo; k < hi; k++)
            s += pw[k];
        s = pdb(s / (double)(hi - lo) / tot);
        sx += log2(st), sy += s, sxx += log2(st) * log2(st), sxy += log2(st) * s, np++;
    }
    printf("  bands   <150 %.1f  -400 %.1f  -1k %.1f  -2.5k %.1f  -6k %.1f  -10k %.1f  up %.1f %%; centroid %.0f Hz; slope %.1f dB/oct\n", 100 * bnd[0] / tot, 100 * bnd[1] / tot, 100 * bnd[2] / tot,
           100 * bnd[3] / tot, 100 * bnd[4] / tot, 100 * bnd[5] / tot, 100 * bnd[6] / tot, cen / tot, ((double)np * sxy - sx * sy) / ((double)np * sxx - sx * sx));
    /* repeat: the bands' fluctuation, each frame's bands less their mean, against itself later */
    nh = (n - 4096) / H;
    bv = (double *)calloc((size_t)nh * NB, sizeof(double));
    for (i = 0; i < nh; i++) {
        for (k = 0; k < 4096; k++)
            x[k] = m[a + i * H + k] * sl_hann((size_t)k, 4096);
        sl_rfft_power(x, 4096, p1);
        for (q = 0; q < NB; q++) {
            double s = 0;
            long lo = (long)(80 * pow(2, q / 3.0) * 4096 / sr), hi = (long)(80 * pow(2, (q + 1) / 3.0) * 4096 / sr);
            for (k = lo; k <= hi && k <= 2048; k++)
                s += p1[k];
            bv[i * NB + q] = pdb(s);
        }
    }
    for (q = 0; q < NB; q++) {
        double s = 0, v = 0;
        for (i = 0; i < nh; i++)
            s += bv[i * NB + q];
        s /= (double)nh;
        for (i = 0; i < nh; i++)
            bv[i * NB + q] -= s, v += bv[i * NB + q] * bv[i * NB + q];
        v = sqrt(v / (double)nh) + 1e-9;
        for (i = 0; i < nh; i++)
            bv[i * NB + q] /= v;
    }
    for (k = 80; k < nh / 2; k++) {
        double s = 0;
        for (i = 0; i < (nh - k) * NB; i++)
            s += bv[i] * bv[i + k * NB];
        s /= (double)((nh - k) * NB);
        if (s > best)
            best = s, blag = k;
    }
    printf("  repeat  %.2f at %.1f s\n", best, (double)blag * H / sr);
    /* start and end */
    {
        double med = sl_median(d50, (size_t)nf50), f20 = 20 * log10(sl_rms(m, (size_t)(sr / 50)) + 1e-7), t20 = -1, t40 = -1;
        for (i = 0; i < (long)w.n / (sr / 20); i++)
            if (20 * log10(sl_rms(m + i * (sr / 20), (size_t)(sr / 20)) + 1e-7) > med - 6)
                break;
        printf("  start   the first 20 ms %.1f dB, within 6 dB after %.2f s", f20 - med, (double)i / 20);
        if (ring > 0) {
            for (k = (long)(ring * 20); k < (long)w.n / (sr / 20); k++) {
                double v = 20 * log10(sl_rms(m + k * (sr / 20), (size_t)(sr / 20)) + 1e-7) - med;
                if (v > -20) t20 = -1; else if (t20 < 0) t20 = (double)k / 20 - ring;
                if (v > -40) t40 = -1; else if (t40 < 0) t40 = (double)k / 20 - ring;
            }
            printf("; end: -20 dB after %.2f s, -40 dB after %.2f s", t20, t40);
        }
        putchar('\n');
    }
    /* the narrow peaks: 6 dB and more over the median of the sixth of an octave around */
    lp = (double *)malloc(sizeof(double) * (N / 2 + 1));
    for (k = 0; k <= N / 2; k++)
        lp[k] = pdb(pw[k] / tot);
    printf("  peaks  ");
    for (q = 0; q < 10; q++) {
        double top = -200;
        long at = 0, lo, hi;
        for (k = 40; k < N / 2 - 40; k++)
            if (lp[k] > top && lp[k] >= lp[k - 1] && lp[k] >= lp[k + 1]) {
                double w2 = (double)k * .06 + 6;
                lo = k - (long)w2 < 1 ? 1 : k - (long)w2, hi = k + (long)w2 > N / 2 ? N / 2 : k + (long)w2;
                if (lp[k] - sl_median(lp + lo, (size_t)(hi - lo)) > 6)
                    top = lp[k], at = k;
            }
        if (!at)
            break;
        printf(" %.0f Hz %.0f dB", (double)at * sr / N, top);
        if (root)
            printf(" (%+.1f st)", 12 * log2((double)at * sr / N / (440 * pow(2, (root - 69) / 12.0))));
        lo = at - at / 40 - 3, hi = at + at / 40 + 3;
        for (k = lo < 0 ? 0 : lo; k <= hi && k <= N / 2; k++)
            lp[k] = -199;
    }
    putchar('\n');
    free(m), free(d50), free(d20), free(d1), free(pw), free(lp), free(bv);
    sl_wav_free(&w);
    return 0;
}
