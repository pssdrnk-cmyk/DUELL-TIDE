/* SPDX-License-Identifier: GPL-3.0-only */
/* a factory sound that is air (noise_test.c, atmos_test.c): one held C2 for 96 s: no stretch comes back, the start is soft, the end is one to two seconds, nothing sticks out, the lows stay free.
 * Wants from the file that includes it: hostsim.c, check, fft and NFFT */
#define AIR_S 96u                                       /* seconds a sound is held (32 bars at 80 BPM) */
#define AIR_H 2205u                                     /* 50 ms */
typedef struct { const char *name; double lo_hz, lo_max, ev_max; } air_t;   /* the low cut: at most lo_max of the energy under lo_hz; the loudest 50 ms over the 2 s around it, dB */
static double air_l[AIR_S * 20u + 80u], air_f[(AIR_S * 20u + 80u) * 8u];
static float air_y[(AIR_S + 4u) * FS];

static int air_load(const char *name)
{
    uint32_t e, k;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    for (e = 0; e < NENGINES; e++)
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

