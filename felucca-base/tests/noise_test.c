/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* NOISE engine test (src/eng_noise.c) on the Mac, through hostsim.c as regress.c.
 *   build/host/noise_test [DEMODIR]          (run_tests.sh: build/noise_demo)
 * 1. colour: the slope of the spectrum (power per Hz, 150 Hz .. 6 kHz, the filter open) at COLR 0 / 64 / 127:
 *    white 0 +-1 dB/oct, pink -3 +-1, brown -6 +-1.5.
 * 2. (the filter and its key tracking are filter 1's now: uf_test.c)
 * 3. the register clock follows the key: DIGITAL (7 BIT, its period audible) counts twice the transitions an octave up;
 *    META is periodic at the key's pitch (autocorrelation at one period >= 0.95) and DIGITAL 23 BIT is not (< 0.3).
 * 4. no DC: every preset, 16 notes held for 1 s each (|mean| < 1 % of a voice's full scale); no clipping: every mode at the corners of
 *    COLR / DROPS / INSECTS / DENS / CRSH, 8 notes at velocity 127, LEVEL 127: no voice sum beyond 2 x VOICE_FS a
 *    voice and no mix sample at full scale.
 * 5. determinism: a note from silence renders the same samples again.
 * 6. cost: host instructions per sample per voice (8 notes held, the idle mix taken off) for every preset and
 *    the heaviest corner, the device estimate (1.7 % per 100, drum_test's ratio); fails above NOISE_COST_MAX.
 * 8. the air (b22, DROPS and INSECTS): off it does nothing at all, and a COMB's eight lines beside it stay out of its memory; the factory air sounds on one held C2 for 96 s: no stretch comes back,
 *    the start is soft, the end is one to two seconds, nothing sticks out, the lows stay free; the rain's drops have a pitch and fall, the insects sing at 4 to 5.5 kHz and rest, a gust comes up
 *    faster than it goes.
 * 7. demos into DEMODIR: every preset playing its suggested pattern, and a sweep of the modes. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifdef __APPLE__
#include <libproc.h>
#include <sys/resource.h>
#endif

#define NOISE_COST_MAX 235.0      /* host instructions per sample and voice (~4 % on the device) */
#define NFFT 8192

static int bad;
static void check(const char *what, int ok)
{
    printf("noise: %-86s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t eng_noise(void)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (ENGINES[e] == &ENG_NOISE)
            return e;
    return 0;
}

/* preset pi's E values (int8_t in preset_t) */
static const int16_t *pe(uint32_t pi)
{
    static int16_t e[8];
    uint32_t i;
    for (i = 0; i < 8u; i++)
        e[i] = ENG_NOISE.presets[pi].e[i];
    return e;
}

/* track 0 the NOISE engine with e[0..7], a flat envelope (ATK 0, SUS full), no sends, POLY */
static void setup(const int16_t *e)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_preset(&trk[0], eng_noise(), 0);
    for (i = 0; i < 8u; i++)
        trk[0].p[P_E0 + i] = e[i];
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_SUS] = 127;
    trk[0].p[P_REL] = 10;
    trk[0].p[P_ED_FLT] = 0;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
}

/* the voices' sum (track_render, before the mix) of note for n samples, after 0.1 s */
static void voice_render(const int16_t *e, uint32_t note, double *y, uint32_t n)
{
    static int32_t b[CTL];
    uint32_t i, k, skip = FS / 10u / CTL;
    setup(e);
    trk_note_on(&trk[0], note, 100);
    for (i = 0; i < skip; i++)
        track_render(&trk[0], b, CTL);
    for (i = 0; i < n; i += CTL) {
        track_render(&trk[0], b, CTL);
        for (k = 0; k < CTL && i + k < n; k++)
            y[i + k] = b[k] / 32768.0;
    }
}

/* ------------------------------------------------------------ spectra --- */
static void fft(double *re, double *im, uint32_t n)
{
    uint32_t i, j, len;
    for (i = 1, j = 0; i < n; i++) {
        uint32_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            double t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        double a = -2 * M_PI / len;
        for (i = 0; i < n; i += len)
            for (j = 0; j < len / 2; j++) {
                double wr = cos(a * j), wi = sin(a * j);
                double xr = re[i + j + len / 2] * wr - im[i + j + len / 2] * wi;
                double xi = re[i + j + len / 2] * wi + im[i + j + len / 2] * wr;
                re[i + j + len / 2] = re[i + j] - xr, im[i + j + len / 2] = im[i + j] - xi;
                re[i + j] += xr, im[i + j] += xi;
            }
    }
}

/* the averaged power spectrum (Hann) of y (nf frames of NFFT) into ps[NFFT / 2] */
static void spectrum(const double *y, uint32_t nf, double *ps)
{
    static double re[NFFT], im[NFFT];
    uint32_t f, i;
    memset(ps, 0, sizeof(double) * NFFT / 2);
    for (f = 0; f < nf; f++) {
        for (i = 0; i < NFFT; i++) {
            re[i] = y[f * NFFT + i] * (0.5 - 0.5 * cos(2 * M_PI * i / NFFT));
            im[i] = 0;
        }
        fft(re, im, NFFT);
        for (i = 0; i < NFFT / 2; i++)
            ps[i] += re[i] * re[i] + im[i] * im[i];
    }
}

/* least-squares slope, dB per octave, of the power per Hz over lo..hi Hz (one point per third of an octave) */
static double slope(const double *ps, double lo, double hi)
{
    double sx = 0, sy = 0, sxx = 0, sxy = 0, f;
    uint32_t n = 0;
    for (f = lo; f < hi; f *= 1.2599) {
        uint32_t a = (uint32_t)(f / FS * NFFT), b = (uint32_t)(f * 1.2599 / FS * NFFT), i;
        double p = 0, x, yv;
        for (i = a; i < b; i++)
            p += ps[i];
        p /= (b - a);
        x = log2(f * 1.12);
        yv = 10 * log10(p + 1e-30);
        sx += x, sy += yv, sxx += x * x, sxy += x * yv, n++;
    }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}

static double peak_hz(const double *ps, double lo, double hi)
{
    uint32_t i, a = (uint32_t)(lo / FS * NFFT), b = (uint32_t)(hi / FS * NFFT), best = a;
    double sm[NFFT / 2];
    for (i = a; i < b; i++) {                         /* a little smoothing: noise spectra are ragged */
        int32_t k;
        sm[i] = 0;
        for (k = -3; k <= 3; k++)
            sm[i] += ps[i + k];
        if (sm[i] > sm[best])
            best = i;
    }
    return (double)best * FS / NFFT;
}

static double rms(const double *y, uint32_t n, double *mean)
{
    double s = 0, m = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        m += y[i];
    m /= n;
    for (i = 0; i < n; i++)
        s += (y[i] - m) * (y[i] - m);
    if (mean)
        *mean = m;
    return sqrt(s / n);
}

static double autocorr(const double *y, uint32_t n, double lag)
{
    double a = 0, b = 0, c = 0;
    uint32_t i, l = (uint32_t)(lag + 0.5);
    for (i = 0; i + l < n; i++) {
        a += y[i] * y[i + l];
        b += y[i] * y[i];
        c += y[i + l] * y[i + l];
    }
    return a / sqrt(b * c + 1e-30);
}

/* -------------------------------------------------------------- tests --- */
#define NS (NFFT * 12)
static double Y[NS], PS[NFFT / 2];

static void colour(void)
{
    static const struct { int16_t c; double want, tol; const char *name; } C[] = {
        {0, 0, 1, "white"}, {64, -3, 1, "pink"}, {127, -6, 1.5, "brown"}};
    uint32_t i, m;
    char what[128];
    for (m = 0; m < 2u; m++)                          /* ANALOG, and the DIGITAL clocked at the sample rate */
        for (i = 0; i < 3u; i++) {
            int16_t e[8] = {m ? 2 : 0, C[i].c, 0, 0, 0, 0, 0, m ? 127 : 0};
            double s;
            voice_render(e, 60, Y, NS);
            spectrum(Y, NS / NFFT, PS);
            s = slope(PS, 150, 6000);
            snprintf(what, sizeof what, "%s COLR %3d (%s): %+.2f dB/oct (want %+.0f +-%.1f)", m ? "DIGITAL" : "ANALOG",
                     C[i].c, C[i].name, s, C[i].want, C[i].tol);
            check(what, fabs(s - C[i].want) <= C[i].tol);
        }
}

static uint32_t transitions(const double *y, uint32_t n)
{
    uint32_t i, c = 0;
    for (i = 1; i < n; i++)
        c += (y[i] > 0) != (y[i - 1] > 0);
    return c;
}

static void clock_test(void)
{
    int16_t lf[8] = {2, 0, 0, 0, 0, 127, 0, 24}, lg[8] = {2, 0, 0, 0, 0, 0, 0, 24};
    int16_t me[8] = {3, 0, 0, 0, 0, 32, 0, 0};
    uint32_t t1, t2, n = FS;
    double a, b, per = FS / (440.0 * pow(2, (60 - 69) / 12.0));
    char what[160];
    voice_render(lf, 48, Y, n);
    t1 = transitions(Y, n);
    voice_render(lf, 60, Y, n);
    t2 = transitions(Y, n);
    snprintf(what, sizeof what, "DIGITAL clock follows the key: %u transitions at C3, %u at C4 (x%.2f, want 2)", t1, t2,
             (double)t2 / t1);
    check(what, fabs((double)t2 / t1 - 2) < 0.15);
    voice_render(me, 60, Y, n);
    a = autocorr(Y, n, per * 9);                     /* 9 periods: 1517.05 samples, close to whole */
    voice_render(lg, 60, Y, n);
    b = autocorr(Y, n, per * 9);
    snprintf(what, sizeof what, "META (93) periodic at the key: r = %.3f at 9 periods of C4; DIGITAL 23 BIT r = %.3f", a, b);
    check(what, a >= 0.95 && fabs(b) < 0.3);
}

static void dc_and_clip(void)
{
    static int32_t o[2 * CTL];
    uint32_t pi, i, k, m, worst_p = 0;
    double worst = 0;
    int32_t vmax = 0, omax = 0;
    char what[160];
    for (pi = 0; pi < ENG_NOISE.npresets; pi++) {
        double mean = 0, r = 0, m1;
        for (k = 0; k < 16u; k++) {                   /* 16 notes (16 seeds): brown noise's own slow wander averages out */
            voice_render(pe(pi), 48 + k, Y, FS);
            r += rms(Y, FS, &m1) / 16;
            mean += m1 / 16;
        }
        if (getenv("VERBOSE"))
            printf("noise:   %-10s RMS %6.1f dB  mean %+.5f\n", ENG_NOISE.presets[pi].name, 20 * log10(r + 1e-12), mean);
        if (fabs(mean) * 32768.0 / VOICE_FS > worst)
            worst = fabs(mean) * 32768.0 / VOICE_FS, worst_p = pi;
    }
    snprintf(what, sizeof what, "no DC: worst |mean| %.2f %% of a voice's full scale (%s)", worst * 100,
             ENG_NOISE.presets[worst_p].name);
    check(what, worst < 0.01);
    for (m = 0; m < 4u; m++)
        for (k = 0; k < 64u; k++) {                   /* the corners of COLR DROPS INSECTS DENS CRSH */
            int16_t e[8] = {(int16_t)m, k & 1 ? 127 : 0, k & 2 ? 63 : k & 32 ? -64 : 0, k & 4 ? 127 : 0, 0,
                            k & 8 ? 127 : 0, 0, k & 16 ? 127 : 0};
            static int32_t b[CTL];
            setup(e);
            trk[0].p[P_TRIM] = 127;
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], 24 + 12 * i, 127);
            for (i = 0; i < FS / CTL; i++) {
                uint32_t j;
                track_render(&trk[0], b, CTL);
                for (j = 0; j < CTL; j++)
                    vmax = abs(b[j]) > vmax ? abs(b[j]) : vmax;
            }
            setup(e);
            trk[0].p[P_TRIM] = 127;
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], 24 + 12 * i, 127);
            for (i = 0; i < FS / CTL; i++) {
                mix_block(o, CTL);
                for (uint32_t j = 0; j < 2u * CTL; j++)
                    omax = abs(o[j]) > omax ? abs(o[j]) : omax;
            }
        }
    snprintf(what, sizeof what, "no clipping at the corners: voice sum peak %d (8 voices, limit %d), mix peak %d", vmax,
             8 * 2 * VOICE_FS, omax);
    check(what, vmax < 8 * 2 * VOICE_FS && omax < 32767);
}

static void determinism(void)
{
    static int32_t a[FS / 2], b[CTL];
    uint32_t pi, i, k, same = 1;
    for (pi = 0; pi < ENG_NOISE.npresets; pi++) {
        const int16_t *e = pe(pi);
        setup(e);
        trk_note_on(&trk[0], 62, 100);
        for (i = 0; i < FS / 2 / CTL; i++) {
            track_render(&trk[0], b, CTL);
            for (k = 0; k < CTL; k++)
                a[i * CTL + k] = b[k];
        }
        trk_note_off(&trk[0], 62);
        for (i = 0; i < 4 * FS / CTL; i++)            /* released, silent */
            track_render(&trk[0], b, CTL);
        trk_note_on(&trk[0], 62, 100);
        for (i = 0; i < FS / 2 / CTL; i++) {
            track_render(&trk[0], b, CTL);
            for (k = 0; k < CTL; k++)
                same &= a[i * CTL + k] == b[k];
        }
    }
    check("a note from silence renders the same samples again (every preset)", same);
}

/* ---------------------------------------------------------------- cost --- */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}

static double mix_cost(const int16_t *e, uint32_t notes)
{
    static int32_t o[2 * CTL];
    uint32_t i, nb = FS * 2u / CTL;
    uint64_t i0;
    setup(e);
    for (i = 0; i < notes; i++)
        trk_note_on(&trk[0], 48 + 3 * i, 100);
    for (i = 0; i < 64u; i++)
        mix_block(o, CTL);
    i0 = instr_now();
    for (i = 0; i < nb; i++)
        mix_block(o, CTL);
    return (double)(instr_now() - i0) / (nb * CTL);
}

static void cost(void)
{
    static const int16_t HEAVY[8] = {0, 127, 0, 0, 0, 127, 127, 127};   /* ANALOG: dust, brown, drift, crush */
    double idle, c, worst = 0;
    uint32_t pi;
    char what[160];
    if (!instr_now()) {
        printf("noise: cost: no instruction counter on this host (proc_pid_rusage); not measured\n");
        return;
    }
    idle = mix_cost(HEAVY, 0);
    printf("noise: cost, host instructions per sample and voice (8 held; device estimate 1.7 %% per 100):\n");
    for (pi = 0; pi <= ENG_NOISE.npresets; pi++) {
        const int16_t *e = pi < ENG_NOISE.npresets ? pe(pi) : HEAVY;
        c = (mix_cost(e, 8) - idle) / 8;
        printf("noise:   %-10s %5.0f  ~%.2f %%\n", pi < ENG_NOISE.npresets ? ENG_NOISE.presets[pi].name : "(corner)", c,
               c * 0.017);
        worst = c > worst ? c : worst;
    }
    snprintf(what, sizeof what, "cost: at most %.0f instructions a sample and voice (~%.1f %% on the device; limit %.0f)",
             worst, worst * 0.017, NOISE_COST_MAX);
    check(what, worst <= NOISE_COST_MAX);
}

/* ------------------------------------------------------------- the air --- */
#define AIR_S 96u                                       /* seconds a sound is held (32 bars at 80 BPM) */
#define AIR_H 2205u                                     /* 50 ms */
typedef struct { const char *name; double lo_hz, lo_max, ev_max; } air_t;   /* the low cut: at most lo_max of the energy under lo_hz; the loudest 50 ms over the 2 s around it, dB */
static const air_t AIR[] = {{"VENT SHAFT", 100, .15, 11}, {"HISS CHORD", 700, .02, 11}, {"CITY RAIN", 200, .02, 11}, {"INSECT NIGHT", 700, .03, 12}, {"LEAVES", 400, .02, 11}};
static double air_l[AIR_S * 20u + 80u], air_f[(AIR_S * 20u + 80u) * 8u];
static float air_y[(AIR_S + 4u) * FS];

static int air_load(const char *name)
{
    uint32_t e = eng_noise(), k;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    for (k = 0; k < ds_count(e); k++)
        if (str_eq(ds_get(e, k)->name, name)) {
            host_ds_load(&trk[0], e, k);
            return 1;
        }
    return 0;
}
static int dcmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static void air_sound(const air_t *A)
{
    static int32_t o[2 * CTL];
    static double re[NFFT], im[NFFT];
    double lo = 0, all = 0, hi = 0, on = 0, end20 = 9, best = 0, ev = 0, med, f8[8], t8[8], y0 = 0;
    uint32_t i, j, k, n = 0, nh, hold = AIR_S * FS / CTL * CTL, tot = hold + 3u * FS / CTL * CTL, lag, blag = 0;
    char what[240];
    if (!air_load(A->name)) {
        check(A->name, 0);
        return;
    }
    if (str_eq(A->name, "HISS CHORD"))
        trk[0].p[P_M1AMT] = 0;                          /* (its swell stands still: it comes back every beat by design) */
    trk_note_on(&trk[0], 36, 100);
    for (; n < tot; n += CTL) {
        if (n == hold)
            trk_note_off(&trk[0], 36);
        mix_block(o, CTL);
        for (j = 0; j < CTL; j++)
            air_y[n + j] = (float)((o[2 * j] + o[2 * j + 1]) / 65536.0);
    }
    nh = tot / AIR_H;
    memset(f8, 0, sizeof f8);
    for (i = 0; i < nh; i++) {                          /* 50 ms levels: the whole, and eight bands (one-pole splits an octave apart from 150 Hz) for the repeat test */
        double e = 0;
        for (k = 0; k < 8u; k++) t8[k] = 0;
        for (j = 0; j < AIR_H; j++) {
            double x = air_y[i * AIR_H + j];
            e += x * x;
            for (k = 0; k < 8u; k++) {
                double was = f8[k];
                f8[k] += (1 - exp(-6.283185 * 150 * pow(2, k * .8) / FS)) * (x - f8[k]);
                was = f8[k] - (k ? f8[k - 1u] : 0), t8[k] += was * was;
            }
        }
        air_l[i] = 10 * log10(e / AIR_H + 1e-13);
        for (k = 0; k < 8u; k++) air_f[i * 8u + k] = 10 * log10(t8[k] / AIR_H + 1e-13);
    }
    for (k = 0; k < 8u; k++) {                          /* (their fluctuation: less the mean of the held part) */
        double m = 0;
        for (i = 60; i < AIR_S * 20u; i++) m += air_f[i * 8u + k] / (AIR_S * 20u - 60u);
        for (i = 60; i < AIR_S * 20u; i++) air_f[i * 8u + k] -= m;
    }
    for (lag = 80; lag < AIR_S * 10u; lag++) {          /* the largest correlation with itself 4 s to 48 s later */
        double a = 0, b = 0, c = 0;
        for (i = 60u * 8u; i < (AIR_S * 20u - lag) * 8u; i++)
            a += air_f[i] * air_f[i + lag * 8u], b += air_f[i] * air_f[i], c += air_f[i + lag * 8u] * air_f[i + lag * 8u];
        a /= sqrt(b * c) + 1e-9;
        if (a > best)
            best = a, blag = lag;
    }
    for (i = 80; i + 20u < AIR_S * 20u; i++) {          /* events: a 50 ms frame over the median of the 2 s around it */
        double w[40];
        memcpy(w, air_l + i - 20u, sizeof w);
        qsort(w, 40, sizeof w[0], dcmp);
        ev = air_l[i] - w[20] > ev ? air_l[i] - w[20] : ev;
    }
    for (i = 0; i < 40u; i++) on += air_l[100u + i] / 40;
    for (i = hold / AIR_H; i < nh; i++)                 /* the end: 20 dB under the last 2 s for good */
        if (air_l[i] > on - 20)
            end20 = (double)(i + 1u - hold / AIR_H) / 20;
    for (i = 0; i < FS / 50u; i++) y0 += air_y[i] * air_y[i] / (FS / 50u);
    y0 = 10 * log10(y0 + 1e-13);
    for (i = 0; i < 64u; i++) {                         /* the spectrum of 64 windows over the held part */
        for (j = 0; j < NFFT; j++) re[j] = air_y[3u * FS + i * (AIR_S - 5u) * FS / 64u + j] * (.5 - .5 * cos(6.283185 * j / NFFT)), im[j] = 0;
        fft(re, im, NFFT);
        for (j = 1; j < NFFT / 2; j++) {
            double p = re[j] * re[j] + im[j] * im[j], f = (double)j * FS / NFFT;
            all += p, lo += f < A->lo_hz ? p : 0, hi += f > 4000 && f < 5600 ? p : 0;
        }
    }
    med = lo / all;
    snprintf(what, sizeof what, "%s: no stretch of it comes back in 48 s (the largest r %.2f at %.1f s, a loop reads near 1)", A->name, best, blag / 20.0);
    check(what, best < .5);
    snprintf(what, sizeof what, "%s: starts soft (first 20 ms %.0f dB under), ends in %.2f s (-20 dB), nothing over %.1f dB above the level around it, %.1f %% under %.0f Hz", A->name, on - y0, end20, ev,
             med * 100, A->lo_hz);
    check(what, y0 < on - 12 && end20 > .2 && end20 < 2 && ev < A->ev_max && med <= A->lo_max);
    if (str_eq(A->name, "INSECT NIGHT")) {
        uint32_t rests = 0, run = 0;
        for (i = 60; i < AIR_S * 20u; i++) {
            run = air_l[i] < on - 5 ? run + 1u : 0u;
            rests += run == 4u;
        }
        snprintf(what, sizeof what, "INSECT NIGHT: %.0f %% of it at 4 to 5.6 kHz, %u rests of 200 ms and more", hi / all * 100, rests);
        check(what, hi / all > .7 && rests > 3u);
    }
}

static void air_test(void)
{
    static int32_t b[CTL];
    static uint8_t z[sizeof(noise_air_t)];
    int16_t e[8] = {0, 64, 0, 0, 0, 0, 0, 0};
    noise_air_t *S = NOISE_AIR(0);
    uint32_t i, k, same, tone = 0, fall = 0, ev = 0, up = 0, dn = 0;
    double du = 0, dd = 0, dens[2] = {0, 0};
    char what[200];
    setup(e);                                           /* off: nothing of it runs, and the COMB's lines (eight voices, the lowest notes) end before its memory */
    memset(S, 0, sizeof *S);
    trk[0].p[P_TWTYPE] = 6, trk[0].p[P_CUT2] = -24, trk[0].p[P_RES2] = 60;
    for (i = 0; i < 8u; i++) trk_note_on(&trk[0], 24u + i, 127);
    for (i = 0; i < 2u * FS / CTL; i++) track_render(&trk[0], b, CTL);
    check("DROPS and INSECTS at 0: no memory of the air is written, eight COMB lines at the lowest notes stay out of it", !memcmp(S, z, sizeof z));
    e[2] = 50;                                          /* rain: each near drop is a tone of 290 Hz to 2.4 kHz that rises a little and is gone in 25 ms */
    setup(e);
    trk_note_on(&trk[0], 48, 100);
    for (i = 0; i < 30u * FS / CTL; i++) {
        uint8_t was[NA_DROPS];
        for (k = 0; k < NA_DROPS; k++) was[k] = S->drop[k].n;
        track_render(&trk[0], b, CTL);
        for (k = 0; k < NA_DROPS; k++) {
            double hz = asin(S->drop[k].k / 65536.0) * FS / M_PI;
            if (S->drop[k].n && !was[k]) ev++, tone += hz > 280 && hz < 2500;
            if (!S->drop[k].n && was[k]) fall++;
        }
    }
    snprintf(what, sizeof what, "rain: %.1f near drops a second, each with a pitch of 280 Hz to 2.5 kHz, all of them fall silent", ev / 30.0);
    check(what, ev > 120 && ev < 900 && tone == ev && fall + NA_DROPS >= ev);
    e[2] = -50;                                         /* leaves: the wind's way up and down */
    setup(e);
    trk_note_on(&trk[0], 48, 100);
    for (i = 0; i < 120u * FS / CTL; i++) {
        int32_t g = S->g;
        track_render(&trk[0], b, CTL);
        if (S->gt - g > (1 << 21)) du += (double)(S->g - g) / (S->gt - g), up++;
        if (g - S->gt > (1 << 21)) dd += (double)(g - S->g) / (g - S->gt), dn++;
    }
    snprintf(what, sizeof what, "leaves: a gust comes up %.1f times as fast as it goes", up && dn ? du / up / (dd / dn) : 0);
    check(what, up && dn && du / up > 1.5 * dd / dn);
    for (k = 0; k < 2u; k++) {                          /* the knob: more of it is more */
        e[2] = k ? 63 : 20;
        setup(e);
        trk_note_on(&trk[0], 48, 100);
        for (i = 0; i < 8u * FS / CTL; i++) {
            track_render(&trk[0], b, CTL);
            dens[k] += S->e1 + S->e2;
        }
    }
    check("DROPS further right is more rain", dens[1] > 1.5 * dens[0]);
    e[2] = 0, e[3] = 127;                               /* insects: no two in step (their pulses' lengths and distances all differ), one key or four the same night */
    setup(e);
    trk_note_on(&trk[0], 48, 100);
    for (same = 0, i = 0; i < 20u * FS / CTL; i++) {
        uint32_t s = 0;
        track_render(&trk[0], b, CTL);
        for (k = 0; k < NA_BUGS; k++) s += S->bug[k].a != 0;
        same += s == NA_BUGS;
    }
    snprintf(what, sizeof what, "insects: all five sound at once in %.1f %% of 20 s", same * 100.0 / (20 * FS / CTL));
    check(what, same * 10u < 20u * FS / CTL);
    {   /* a matrix route to the two slots (a sound of before b22 may hold one, to the CUT and RES that stood there): the sound with that route to the slot that is still empty, bit for bit; the unit does not offer it */
        uint64_t h[2] = {1469598103934665603ull, 1469598103934665603ull};
        uint32_t j;
        e[2] = 0, e[3] = 0;
        for (k = 0; k < 2u; k++) {
            setup(e);
            trk[0].p[P_M1SRC] = 1, trk[0].p[P_M1DST] = (int16_t)(MD_E1 + (k ? 2 : 4)), trk[0].p[P_M1AMT] = 63;
            trk[0].p[P_M2SRC] = 1, trk[0].p[P_M2DST] = (int16_t)(MD_E1 + (k ? 3 : 4)), trk[0].p[P_M2AMT] = 63;
            trk_note_on(&trk[0], 48, 100);
            for (i = 0; i < 4u * FS / CTL; i++) {
                mod_begin(&trk[0]);
                memset(b, 0, sizeof b);
                track_render(&trk[0], b, CTL);
                mod_end(&trk[0]);
                for (j = 0; j < CTL; j++) h[k] = (h[k] ^ (uint32_t)b[j]) * 1099511628211ull;
            }
        }
        check("a route to DROPS or INSECTS in a sound of before moves nothing, and none is offered", h[0] == h[1] && !mod_dst_offered(&trk[0], MD_E1 + 2) && !mod_dst_offered(&trk[0], MD_E1 + 3) && mod_dst_offered(&trk[0], MD_E1 + 1));
    }
    {   /* the knobs turned: a knob that jumps between leaves, nothing and rain, and between no insect and all, five times a second makes no step in the sound */
        int32_t last = 0, jump[2] = {0, 0}, top[2] = {0, 0};
        uint32_t j, r = 1;
        for (k = 0; k < 2u; k++) {                      /* 0: DROPS and INSECTS stand; 1: they jump */
            e[2] = 63, e[3] = 127;
            setup(e);
            trk_note_on(&trk[0], 48, 100);
            for (i = 0; i < 30u * FS / CTL; i++) {
                if (k && i % 276u == 0) {
                    r = r * 1103515245u + 12345u;
                    trk[0].p[P_E2] = (int16_t)((r >> 16) % 3u ? (int32_t)((r >> 18) % 128u) - 64 : 0);
                    trk[0].p[P_E3] = (int16_t)((r >> 8) & 1u ? 127 : 0);
                }
                track_render(&trk[0], b, CTL);
                for (j = 0; j < CTL; j++) {
                    jump[k] = abs(b[j] - last) > jump[k] ? abs(b[j] - last) : jump[k], top[k] = abs(b[j]) > top[k] ? abs(b[j]) : top[k];
                    last = b[j];
                }
            }
        }
        snprintf(what, sizeof what, "DROPS and INSECTS jumping 5 times a second: the largest step between two samples %d (standing %d), the peak %d (standing %d)", jump[1], jump[0], top[1], top[0]);
        check(what, jump[1] < 5 * jump[0] / 4 && top[1] < 5 * top[0] / 4);
    }
    {   /* another engine's COMB: its eighth line runs over the air's memory. NOISE finds it zeroed when it comes back, so the night starts as it does on a new part */
        static int32_t o[2 * CTL];
        air_load("CITY RAIN");
        trk_note_on(&trk[0], 48, 100);
        for (i = 0; i < FS / CTL; i++) mix_block(o, CTL);
        trk_note_off(&trk[0], 48);
        k = S->rng != 0;
        host_ds_load(&trk[0], 0, 0);                    /* (ANALOG) */
        trk[0].p[P_VOICE] = V_POLY, trk[0].p[P_CHRD] = 0, trk[0].p[P_TWTYPE] = TT_COMB, trk[0].p[P_CUT2] = -24, trk[0].p[P_RES2] = 60;
        for (i = 0; i < 8u; i++) trk_note_on(&trk[0], 24u + i, 127);
        for (i = 0; i < FS / CTL; i++) mix_block(o, CTL);
        same = memcmp(S, z, sizeof z) != 0;             /* (the line did run over it) */
        host_ds_load(&trk[0], eng_noise(), 0);
        mix_block(o, CTL);
        check("a COMB of another engine wrote where the air lives: back on NOISE that memory is zeroed", k && same && !memcmp(S, z, sizeof z));
    }
    {   /* the same rain on both parts: two rains (their levels add as two sounds do, 3 dB), not one twice (6 dB) */
        double e1 = 0, e2 = 0, e12 = 0;
        uint32_t j;
        air_load("CITY RAIN");
        host_ds_load(&trk[1], trk[0].engine, trk[0].preset);
        memset(NOISE_AIR(0), 0, sizeof *S), memset(NOISE_AIR(1), 0, sizeof *S);   /* (both new parts) */
        trk_note_on(&trk[0], 48, 100);
        trk_note_on(&trk[1], 48, 100);
        for (i = 0; i < 20u * FS / CTL; i++) {
            static int32_t c[CTL];
            memset(b, 0, sizeof b), memset(c, 0, sizeof c);
            track_render(&trk[0], b, CTL);
            track_render(&trk[1], c, CTL);
            for (j = 0; j < CTL; j++) e1 += (double)b[j] * b[j], e2 += (double)c[j] * c[j], e12 += (double)(b[j] + c[j]) * (b[j] + c[j]);
        }
        snprintf(what, sizeof what, "CITY RAIN on both parts: %.1f dB over one of them (one rain twice would be 6)", 10 * log10(2 * e12 / (e1 + e2)));
        check(what, e1 > 0 && e2 > 0 && 2 * e12 / (e1 + e2) < 2.4);
    }
    for (i = 0; i < NELEM(AIR); i++)
        air_sound(&AIR[i]);
}

/* --------------------------------------------------------------- demos --- */
static void demo(const char *dir, uint32_t pi)
{
    static int32_t o[2 * CTL];
    const preset_t *pr = &ENG_NOISE.presets[pi];
    uint32_t pat = pr->pat ? pr->pat - 1u : 4u, step = FS / 8u, s, i, held = 0, frames = 0;
    char path[512], nm[32];
    FILE *w;
    for (i = 0; pr->name[i] && i < 31u; i++)
        nm[i] = pr->name[i] == ' ' ? '_' : pr->name[i];
    nm[i] = 0;
    snprintf(path, sizeof path, "%s/%02u_%s.wav", dir, pi, nm);
    if (!(w = fopen(path, "wb")))
        return;
    wav_hdr(w, 0);
    host_tracks_init();
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    host_preset(&trk[0], eng_noise(), pi);
    for (s = 0; s < 48u; s++) {                       /* three times through the pattern's 16 steps, 120 BPM 1/16 */
        uint32_t k = s % 16u, note = pat_note(pat, k), fl = pat_fl(pat, k);
        if (!(fl & 4u) && held) {
            trk_note_off(&trk[0], held);
            held = 0;
        }
        if (note && !(fl & 4u)) {
            trk_note_on(&trk[0], note, fl & 1u ? 120 : 90);
            held = note;
        }
        for (i = 0; i < step; i += CTL) {
            uint32_t j;
            mix_block(o, CTL);
            for (j = 0; j < CTL; j++)
                wav_put(w, o[2 * j], o[2 * j + 1]);
            frames += CTL;
        }
    }
    if (held)
        trk_note_off(&trk[0], held);
    for (i = 0; i < FS * 2u; i += CTL) {
        uint32_t j;
        mix_block(o, CTL);
        for (j = 0; j < CTL; j++)
            wav_put(w, o[2 * j], o[2 * j + 1]);
        frames += CTL;
    }
    fseek(w, 0, SEEK_SET);
    wav_hdr(w, frames);
    fclose(w);
}

static void demos(const char *dir)
{
    uint32_t pi;
    for (pi = 0; pi < ENG_NOISE.npresets; pi++)
        demo(dir, pi);
    printf("noise: demos in %s: the %u presets, each playing its suggested pattern\n", dir, (uint32_t)ENG_NOISE.npresets);
}

int main(int argc, char **argv)
{
    colour();
    clock_test();
    dc_and_clip();
    determinism();
    air_test();
    if (!getenv("NOCOST"))
        cost();
    if (argc > 1)
        demos(argv[1]);
    printf("noise_test: %s\n", bad ? "FAILED" : "all checks ok");
    return bad != 0;
}
