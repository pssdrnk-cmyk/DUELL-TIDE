/* SPDX-License-Identifier: GPL-3.0-only */
/* GROUND (eng_ground.c the sound, ground_run.c the ears and the latch), on mode_test.c's rig: the firmware's DSP, its transport and its MIDI IN.
 *   build/host/ground_test            (host_tests.sh "ground")   the gates of b22's spec
 *   build/host/ground_test wav DIR    the factory sounds and the kick / no kick / kick take as WAVs
 * The sound lab has no kick on a timeline and no running clock, which is all this engine is about: hence its own measurements (levels per 16th of the beat, from the mix).
 *   SPACE   4 kicks a bar at 130 BPM, RUN 0 / 32 / 64 / 96 / 127: the kick's own 16th at least 12 dB under the loudest 16th
 *   ROLLING RUN 127: three hits a beat (6 dB down between them); RUN 0: no 16th more than 3 dB over the swell's mean
 *   ROOT    a band A A C A below C4: A from the next bar on; a C held on its own part: C at once; a tie, an empty bar, the drum channel, its own channel: no change; no step on a change
 *   LATCH   with the clock it goes on after the note-off; transport stop, CC 123, CC 120, MUTE, a sound load, the key again: silent within 100 ms; without the clock it ends with the note
 *   ALIVE   no kick for 2 bars: it opens and holds; the kick back: tight in that beat; a busy band: thinner and darker than a silent one; ALIVE 0: the same samples with and without a band
 *   PITCH   the strongest partial within 5 cents of the root, at every root, RUN 0 and 127
 *   CLICKS  every knob at 0 / 64 / 127, and a root change: the largest step of a sample against ANALOG's bass; no sample at full scale
 *   EARS    what the parts play is the same with a GROUND part or without (the notes and the other part's samples) */
#define MODE_TEST_NO_MAIN 1
#include "mode_test.c"

#define BPM 130.0
#define BEAT (FS * 60.0 / BPM)
static double t_kick, t_on;                             /* the next kick; the transport's start (samples of the take) */
static uint32_t now;                                    /* samples since the take began */
static int kicks = 1, band;                             /* the band: 0 none, else the notes in a bar (up to 32), on channel 6 (no part's) */
static uint32_t band_note = 84;
static uint32_t band_i;

static ground_t *gs(void) { return (ground_t *)ENG_MEM(0); }
static void sound(int run, int tone, int dirt, int alive, int tail)   /* part 1 on GROUND, everything after it off */
{
    static const uint8_t E[5] = {0, 1, 2, 3, 4};
    int v[5] = {run, tone, dirt, alive, tail}, i;
    host_preset(&trk[0], ENGI_GROUND, 0);
    for (i = 0; i < 5; i++)
        trk[0].p[P_E0 + E[i]] = (int16_t)v[i];
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk[0].p[P_ATK] = 0;
    trk[0].p[P_SUS] = 127;
    trk[0].p[P_REL] = 20;
    trk[0].p[P_AMODE] = 0;
}
static void rig(int run, int tone, int dirt, int alive, int tail)
{
    dsp_clean(DM_STEREO);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    mblk(1);
    song.g[G_BPM] = 130;
    sound(run, tone, dirt, alive, tail);
    mblk(2);
    rec_n = 0;
    now = 0;
    kicks = 1;
    band = 0;
    band_i = 0;
    t_kick = 0;
}
static void go(void) { seq_start(); t_kick = t_on = now; band_i = 0; }
static void play(double beats)                          /* the take goes on: kicks on the beat (ch 10 note 36), the band */
{
    uint32_t n = (uint32_t)(beats * BEAT / CTL + 0.5);
    while (n--) {
        if (song.playing && now >= t_kick) {
            if (kicks)
                midi(0x90, 9, 36, 110), midi(0x80, 9, 36, 0);
            t_kick += BEAT;
        }
        while (song.playing && band && now - t_on >= band_i * 4 * BEAT / band) {
            midi(0x90, 5, band_note + band_i % 5u, 100), midi(0x80, 5, band_note + band_i % 5u, 0);
            band_i++;
        }
        mblk(1);
        now += CTL;
    }
}
static double db(double r) { return 20 * log10(r / 32768 + 1e-9); }
static double rms_win(const int32_t *x, uint32_t at, uint32_t n);
static double lev(double at, double len) { return db(rms_win(rec_l, (uint32_t)at, (uint32_t)len)); }
static double rms_win(const int32_t *x, uint32_t at, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++)
        s += (double)x[at + i] * x[at + i];
    return sqrt(s / n);
}
static void sixteenths(double from, int beats, double *l)   /* the level of each 16th of the beat, over beats */
{
    for (int k = 0; k < 4; k++) {
        double s = 0;
        for (int b = 0; b < beats; b++) {
            double r = rms_win(rec_l, (uint32_t)(from + (b + k / 4.0) * BEAT), (uint32_t)(BEAT / 4));
            s += r * r;
        }
        l[k] = db(sqrt(s / beats));
    }
}
static double max3(const double *l) { return fmax(l[1], fmax(l[2], l[3])); }
static int32_t step_max(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    for (uint32_t i = a + 1; i < b; i++)
        m = abs(rec_l[i] - rec_l[i - 1]) > m ? abs(rec_l[i] - rec_l[i - 1]) : m;
    return m;
}
static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    for (; a < b; a++)
        m = abs(rec_l[a]) > m ? abs(rec_l[a]) : m;
    return m;
}
static double power_at(uint32_t at, uint32_t n, double f)   /* the power at f Hz, Hann window */
{
    double c = 0, s = 0;
    for (uint32_t i = 0; i < n; i++) {
        double w = (.5 - .5 * cos(2 * M_PI * i / n)) * rec_l[at + i], p = 2 * M_PI * f * i / FS;
        c += w * cos(p), s += w * sin(p);
    }
    return c * c + s * s;
}
static double strongest(uint32_t at, uint32_t n)        /* the strongest partial from 25 Hz to 400 Hz */
{
    double f, bf = 0, b = 0, d = (double)FS / n / 2;
    for (f = 25; f < 400; f += d) {
        double p = power_at(at, n, f);
        if (p > b)
            b = p, bf = f;
    }
    for (; d > .001; d /= 2)
        if (power_at(at, n, bf + d) > power_at(at, n, bf))
            bf += d;
        else if (power_at(at, n, bf - d) > power_at(at, n, bf))
            bf -= d;
    return bf;
}
static double hz(uint32_t n) { return 440 * pow(2, ((int)n - 69) / 12.0); }
static char msg[256];
#define GATE(ok, ...) (snprintf(msg, sizeof msg, __VA_ARGS__), expect(msg, ok))

static void t_space(void)
{
    static const int R[5] = {0, 32, 64, 96, 127};
    double l[4];
    int i;
    for (i = 0; i < 5; i++) {
        double p, lo[2] = {0, 0}, hi[3];
        int k;
        rig(R[i], 40, 40, 64, 80);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(20);
        sixteenths(4 * BEAT, 16, l);
        GATE(max3(l) - l[0] >= 12, "SPACE   RUN %3d: 16ths %.1f %.1f %.1f %.1f dB; the kick's own %.1f dB under the loudest (>= 12)", R[i], l[0], l[1], l[2], l[3], max3(l) - l[0]);
        if (R[i] == 0) {
            p = db(sqrt((pow(10, l[1] / 10) + pow(10, l[2] / 10) + pow(10, l[3] / 10)) / 3) * 32768);
            GATE(max3(l) - p <= 3, "ROLLING RUN 0: the loudest 16th %.1f dB over the swell's mean (<= 3)", max3(l) - p);
        }
        if (R[i] == 127) {
            for (k = 0; k < 3; k++)
                hi[k] = lev((8 + (k + 1.3) / 4) * BEAT, BEAT / 12);
            for (k = 0; k < 2; k++)
                lo[k] = lev((8 + (k + 1.93) / 4) * BEAT, BEAT / 80);
            GATE(fmin(hi[0], hi[1]) - lo[0] > 6 && fmin(hi[1], hi[2]) - lo[1] > 6 && hi[0] < hi[1],
                 "ROLLING RUN 127: hits %.1f %.1f %.1f dB, between them %.1f %.1f (6 dB down), the first the quietest", hi[0], hi[1], hi[2], lo[0], lo[1]);
        }
    }
}
int main(int argc, char **argv)
{
    (void)argc, (void)argv;
    t_space();
    printf("ground: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
