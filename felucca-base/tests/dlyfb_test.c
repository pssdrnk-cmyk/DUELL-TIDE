/* SPDX-License-Identifier: GPL-3.0-only */
/* The delay loop's feedback colour and its dub runaway (fx.c dly_wr, DLY_FBQ; audit E2, owner D21). On hostsim.c as dlyglide_test.c (the shared bus alone,
 * DIGITAL, TIME 1/8 at 120 BPM = 0.25 s, COLR 127, MIX 127):
 * 1. LOW CUT   a 0.1 s burst at FDBK 100 (0.70): the third repeat against the first, a 1 kHz tone loses 2 passes of 0.70 (-6.2 dB); a 60 Hz tone must lose at
 *              least 12 dB more (the loop's low cut of about 165 Hz takes 9 dB a pass; before it, the two were alike)
 * 2. RUNAWAY   FDBK 120 (1.05): a 1 kHz burst and then nothing for 12 s: the loop is still sounding in the last second (rms above 3000), held under the line's full
 *              scale by the knee in the loop (peak under 65536 in the output); FDBK 100 dies out (the last second is 0)
 * 3. SPACE     at +100 it raises the loop to 0.92 (30150), in OCTAVE UP to 0.79 (26000): that mode gives more back than it takes, and with COLR 127 and CHANCE 100 it did not
 *              die out at 0.92. The same burst, dead 60 s later in every mode; FDBK as set (60) does the rest
 *   build/host/dlyfb_test   (host_tests.sh "dlyfb") */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdio.h>

static int bad;
static void check(const char *what, int ok)
{
    printf("dlyfb: %-110s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
#define SECS 62u
static float outbuf[SECS * FS];
/* a burst of freq Hz (amplitude amp, 0.1 s) at 0.5 s, then silence; the delay's wet in outbuf */
static int t_mode, t_to, t_chance, t_space, t_hold;    /* the scene: MODE (0 DIGITAL), the MODE from 3 s on, CHANCE, SPACE, 1: the tone is held instead */
static int t_time = 1, t_bpm = 120, t_chord;           /* .. TIME, tempo, 1: a loud chord of 2 s instead of the burst */
static void run_s(int fdbk, double freq, double amp, uint32_t secs)
{
    static int32_t c[CTL], d[CTL], r[CTL], w[CTL];
    uint32_t nb = secs * FS / CTL, b, i, t = 0;
    host_tracks_init();
    memset(dly_buf, 0, sizeof dly_buf);
    memset(&fx, 0, sizeof fx);
    dlyev_clear();
    dly_plain_pp = 0;
    song.g[G_RTYPE] = 0;
    song.g[G_DTIME] = (int16_t)t_time;
    song.g[G_DFDBK] = (int16_t)fdbk;
    song.g[G_DCOLOR] = 127;
    song.g[G_DMIX] = 127;
    song.g[G_DMODE] = (int16_t)t_mode;
    song.g[G_DMDEP] = (int16_t)t_chance;
    song.g[G_BPM] = (int16_t)t_bpm;
    song.g[G_CLOCK] = 0;
    midi_beat_samples = 0;
    memset(&sv, 0, sizeof sv);
    perf_space = (int8_t)t_space;
    for (b = 0; b < nb; b++) {
        if (t >= 3u * FS)
            song.g[G_DMODE] = (int16_t)t_to;
        if (t_space)
            space_step();
        for (i = 0; i < CTL; i++, t++) {
            double x = t >= FS / 2u && (t_hold || t < FS / 2u + FS / 10u) ? sin(2. * M_PI * freq * (t - FS / 2u) / FS) * amp : 0.;
            if (t_chord && t >= FS / 2u && t < FS / 2u + 2u * FS)
                x = (sin(2. * M_PI * 110. * t / FS) + sin(2. * M_PI * 164.8 * t / FS) + sin(2. * M_PI * 277.2 * t / FS)) * amp;
            c[i] = r[i] = 0;
            d[i] = (int32_t)x;
            mix_l[i] = mix_r[i] = 0;
        }
        fx_buses(c, d, r, w, CTL);
        if (dly_side) dly_side_mix(mix_l, mix_r, CTL);
        for (i = 0; i < CTL; i++)
            outbuf[b * CTL + i] = (float)(mix_l[i] + w[i] + mix_r[i] + w[i]) * .5f;
    }
}
static void run(int fdbk, double freq, double amp) { run_s(fdbk, freq, amp, 13u); }
/* the rms of the repeat k (k = 1: the burst's first echo, 0.25 s after it started) */
static double rep_rms(uint32_t k)
{
    double s = 0;
    uint32_t i, a = FS / 2u + k * (FS / 4u), n = FS / 10u;
    for (i = a; i < a + n; i++) s += (double)outbuf[i] * outbuf[i];
    return sqrt(s / n);
}
static double sec_rms(uint32_t sec, double *pk)         /* second sec of the run */
{
    double s = 0, m = 0;
    uint32_t i, a = sec * FS;
    for (i = a; i < a + FS; i++) {
        s += (double)outbuf[i] * outbuf[i];
        m = fabs(outbuf[i]) > m ? fabs(outbuf[i]) : m;
    }
    *pk = m;
    return sqrt(s / FS);
}
static double last_rms(double *pk) { return sec_rms(12, pk); }
static double d2_max(uint32_t a, uint32_t e)            /* the largest second difference, samples a to e - 1 */
{
    double m = 0, d;
    for (; a + 2u < e; a++) {
        d = fabs((double)outbuf[a] - 2. * outbuf[a + 1u] + outbuf[a + 2u]);
        m = d > m ? d : m;
    }
    return m;
}
static void test_space(void)
{
    static const char *const nm[4] = {"DIGITAL", "PING-PONG", "RANDOM", "OCTAVE UP"};
    double pk, a, b;
    char w[200];
    int m;
    t_chance = 100;
    t_space = 100;
    for (m = 0; m < 4; m++) {
        t_mode = t_to = m;
        run_s(60, 200., 8000., SECS);
        sec_rms(SECS - 1u, &pk);
        snprintf(w, sizeof w, "SPACE +100, %s, COLR 127, DEPTH / CHANCE 100: the peak 60 s after a burst %.0f (0)", nm[m], pk);
        check(w, pk == 0.);
    }
    /* short TIMEs after a loud chord hold on longest: 544 pairs of tempo and TIME were tried, these were endless at 0.84 */
    t_mode = t_to = DMD_OCTUP;
    t_chord = 1;
    for (m = 0; m < 3; m++) {
        static const uint8_t BT[3][2] = {{140, 5}, {105, 3}, {210, 12}};
        t_bpm = BT[m][0];
        t_time = BT[m][1];
        run_s(60, 200., 8000., SECS);
        sec_rms(SECS - 1u, &pk);
        snprintf(w, sizeof w, "SPACE +100, OCTAVE UP, %d BPM, TIME %d (%u samples), a loud chord: the peak 60 s later %.0f (0)", t_bpm, t_time, (unsigned)delay_split(), pk);
        check(w, pk == 0.);
    }
    t_chord = 0;
    t_bpm = 120;
    t_time = 1;
    /* the MODE turned to OCTAVE UP and away from it with SPACE up: the lower ceiling glides (at once it was a step in the line, heard one TIME later) */
    t_chance = 0;
    t_hold = 1;
    for (m = 0; m < 2; m++) {
        t_mode = m ? DMD_OCTUP : DMD_RAND;
        t_to = m ? DMD_RAND : DMD_OCTUP;
        run_s(60, 220., 4000., 6u);
        a = d2_max(2u * FS, 3u * FS);
        b = d2_max(3u * FS, 5u * FS);
        snprintf(w, sizeof w, "SPACE +100, %s to %s under a held sine: second difference %.0f, before the change %.0f (at most 40 more)", nm[t_mode], nm[t_to], b, a);
        check(w, b < a + 40.);
    }
    t_mode = t_to = t_space = t_hold = 0;
}
int main(void)
{
    double hi, lo, rms, pk;
    char w[160];
    run(100, 1000., 8000.);
    hi = 20. * log10(rep_rms(3) / rep_rms(1));
    run(100, 60., 8000.);
    lo = 20. * log10(rep_rms(3) / rep_rms(1));
    snprintf(w, sizeof w, "LOW CUT: repeat 3 against repeat 1 at FDBK 100: 1 kHz %.1f dB, 60 Hz %.1f dB (60 Hz at least 12 dB lower)", hi, lo);
    check(w, lo < hi - 12.);
    run(120, 1000., 8000.);
    rms = last_rms(&pk);
    snprintf(w, sizeof w, "RUNAWAY: FDBK 120, 12 s after the burst: rms %.0f, peak %.0f (rms above 3000, peak under 65536)", rms, pk);
    check(w, rms > 3000. && pk < 65536.);
    run(100, 1000., 8000.);
    rms = last_rms(&pk);
    snprintf(w, sizeof w, "FDBK 100 dies out: the last second's peak %.0f (0)", pk);
    check(w, pk == 0.);
    test_space();
    printf(bad ? "dlyfb: FAIL\n" : "dlyfb: ok\n");
    return bad != 0;
}
