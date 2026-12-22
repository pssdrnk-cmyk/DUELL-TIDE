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
 *   MUTE    silent within 100 ms, back on the first beat after the unmute with the right root (also a start or a root played while muted); what stops it, stops it muted too
 *   BREAKDOWN  the factory sounds and RUN 0 / 64 / 127: no 16th from the last kick's swell on more than 6 dB under the usual loudest; the drone there at the bar's end; a skipped kick, half time: no
 *   SPEAKER HYPNO TUNNEL, PSY RUNNER: 8 .. 15 % of the energy at 120 .. 400 Hz
 *   MORPH   the unit's roll (MUSICAL) of each factory sound: the fader at B moves RUN, and the engine follows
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
static int ext;                                         /* 1: the clock comes in as MIDI pulses (24 a beat) */
static double t_pulse;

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
    ext = 0;
    song.g[G_CLOCK] = 0;
    memset(&midi_clock, 0, sizeof midi_clock);
    t_kick = 0;
}
static void go(void)
{
    t_kick = t_on = t_pulse = now;
    band_i = 0;
    if (ext)
        midi_enqueue(0xFu | 0xFAu << 8, 1u);
    else
        seq_start();
}
static void play(double beats)                          /* the take goes on: kicks on the beat (ch 10 note 36), the band */
{
    uint32_t n = (uint32_t)(beats * BEAT / CTL + 0.5);
    while (n--) {
        for (; ext && now >= t_pulse; t_pulse += BEAT / 24)
            fm1_ms = (uint32_t)(t_pulse * 1000 / FS), midi_enqueue(0xFu | 0xF8u << 8, 1u);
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
static double dec[MAXB * CTL / 32];                     /* the take at FS / 32 (the search below is slow otherwise) */
static double power_at(uint32_t n, double f)            /* the power at f Hz, Hann window */
{
    double c = 0, s = 0;
    for (uint32_t i = 0; i < n; i++) {
        double w = (.5 - .5 * cos(2 * M_PI * i / n)) * dec[i], p = 2 * M_PI * f * i * 32 / FS;
        c += w * cos(p), s += w * sin(p);
    }
    return c * c + s * s;
}
static double strongest(uint32_t at, uint32_t n)        /* the strongest partial from 25 Hz to 400 Hz */
{
    double f, bf = 0, b = 0, d = (double)FS / n / 2;
    uint32_t i;
    n /= 32;
    for (i = 0; i < n; i++) {
        dec[i] = 0;
        for (uint32_t k = 0; k < 32; k++)
            dec[i] += rec_l[at + 32 * i + k];
    }
    for (f = 25; f < 400; f += d) {
        double p = power_at(n, f);
        if (p > b)
            b = p, bf = f;
    }
    for (; d > .001; d /= 2)
        if (power_at(n, bf + d) > power_at(n, bf))
            bf += d;
        else if (power_at(n, bf - d) > power_at(n, bf))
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

static uint32_t root_now(void) { return gs()->root % 12u; }
static uint32_t r_in;                                   /* the root on the bar's last note */
static void seq4(const uint8_t *n, uint32_t ch)         /* a bar of four notes on channel ch */
{
    for (int i = 0; i < 4; i++) {
        midi(0x90, ch, n[i], 100);
        play(.5);
        r_in = root_now();
        midi(0x80, ch, n[i], 0);
        play(.5);
    }
}
static void t_root(void)
{
    static const uint8_t AACA[4] = {45, 57, 48, 33}, TIE[4] = {40, 45, 40, 45}, HIGH[4] = {76, 76, 76, 72}, DDDD[4] = {38, 38, 38, 38};
    uint32_t r0, r1, a;
    int32_t st;
    double f;
    rig(127, 40, 40, 64, 80);
    go();
    midi(0x90, midi_pch[0], 40, 100);
    midi(0x80, midi_pch[0], 40, 0);
    play(.25);
    r0 = root_now();
    play(3.8);                                          /* (the band plays a hair after the beat: a note before it belongs to the bar before) */
    seq4(AACA, 5);
    r1 = r_in;
    a = rec_n;
    play(4);
    f = strongest(a + (uint32_t)BEAT, (uint32_t)(3 * BEAT));
    GATE(r0 == 4 && r1 == 4 && root_now() == 9, "ROOT    E, then a band A A C A: the root E to the bar's end (%u), A after it (%u)", r1, root_now());
    GATE(fabs(1200 * log2(f / hz(33))) < 5, "ROOT    and the sound is A: %.2f Hz (55.00)", f);
    st = step_max(a - 4000, a + 8000);
    GATE(st <= step_max(a + (uint32_t)BEAT, a + (uint32_t)(4 * BEAT)) * 3 / 2, "ROOT    the change's largest step %d, the music's own %d", st, step_max(a + (uint32_t)BEAT, a + (uint32_t)(4 * BEAT)));
    seq4(TIE, 5), play(.1);
    GATE(root_now() == 9, "ROOT    a tie E A E A keeps A (%u)", root_now());
    play(3.9);
    seq4(HIGH, 5), play(.1);
    GATE(root_now() == 9, "ROOT    notes from C4 up do not count (%u)", root_now());
    play(7.9);
    GATE(root_now() == 9, "ROOT    two bars of nothing keep it (%u)", root_now());
    seq4(DDDD, 9), play(.1);
    GATE(root_now() == 9, "ROOT    the drum channel does not count (%u)", root_now());
    play(3.9);
    rec_n = 0;
    a = rec_n;
    midi(0x90, midi_pch[0], 48, 100);
    play(.02);
    GATE(root_now() == 0, "ROOT    a C held on its own part: C at once (%u)", root_now());
    play(3.98);
    f = strongest(a + (uint32_t)(BEAT / 4), (uint32_t)(3 * BEAT));
    GATE(fabs(1200 * log2(f / hz(24))) < 5, "ROOT    and the sound is C: %.2f Hz (%.2f)", f, hz(24));
    seq4(DDDD, 5), play(.1);
    GATE(root_now() == 0, "ROOT    held, it wins over the band's D (%u)", root_now());
    midi(0x80, midi_pch[0], 48, 0);
    play(3.9);
    trk_note_on(&trk[1], 43, 100), trk_note_off(&trk[1], 43);
    play(4);
    GATE(root_now() == 7, "ROOT    the other part's keys count: G (%u)", root_now());
}

static double quiet_ms(uint32_t a)                      /* from a on: the time until the sound stays under -70 dB: the span of each 5 ms, as the mix's DC blocker settles for 0.3 s after any stop (ANALOG's the same) */
{
    uint32_t i, k, last = a;
    for (i = a; i + 220 < rec_n; i += 110) {
        int32_t lo = rec_l[i], hi = lo;
        for (k = 0; k < 220; k++)
            lo = rec_l[i + k] < lo ? rec_l[i + k] : lo, hi = rec_l[i + k] > hi ? rec_l[i + k] : hi;
        if (hi - lo > 20)
            last = i + 220;
    }
    return (last - a) * 1000.0 / FS;
}
static void t_latch(void)
{
    static const char *const W[7] = {"the transport stops", "CC 123 all notes off", "CC 120 all sound off", "the part muted", "a sound load", "the unit's own key again", "MIDI Stop, on the external clock"};
    int w;
    for (w = 0; w < 7; w++) {
        uint32_t a;
        double before, ms;
        rig(0, 40, 40, 64, 127);
        trk[0].p[P_REL] = 100;                          /* (a long RELEASE: the stop does not wait for it) */
        if (w == 6) {
            song.g[G_CLOCK] = 1;
            ext = 1;
        }
        go();
        in_key = w == 5 ? 3 : 0;
        if (w == 5)
            trk_note_on(&trk[0], 45, 100);
        else
            midi(0x90, midi_pch[0], 45, 100);
        in_key = 0;
        play(.5);
        if (w == 5)
            trk_note_off(&trk[0], 45);
        else
            midi(0x80, midi_pch[0], 45, 0);
        play(7.95);                                     /* (0.45 into a beat: the swell, not the dip) */
        before = lev(rec_n - BEAT / 4, BEAT / 4);
        a = rec_n;
        switch (w) {
        case 0: seq_stop(); break;
        case 1: midi(0xB0, midi_pch[0], 123, 0); break;
        case 2: midi(0xB0, midi_pch[0], 120, 0); break;
        case 3: trk[0].p[P_MUTE] = 1; break;
        case 4: trk_all_off(&trk[0]); lchaos_reset(&trk[0]); break;   /* (what ui.c's load does to the voices) */
        case 5: in_key = 3; trk_note_on(&trk[0], 45, 100); trk_note_off(&trk[0], 45); in_key = 0; break;
        case 6: midi_enqueue(0xFu | 0xFCu << 8, 1u); break;
        }
        play(4);
        ms = quiet_ms(a);
        GATE(before > -30 && ms < 100, "LATCH   on after the note-off (%.1f dB); %s: silent after %.0f ms (< 100)", before, W[w], ms);
    }
    rig(0, 40, 40, 64, 80);                             /* no clock: held, a drone; let go, over */
    midi(0x90, midi_pch[0], 45, 100);
    play(8);
    {
        double on = lev(rec_n - BEAT, BEAT);
        uint32_t a = rec_n;
        midi(0x80, midi_pch[0], 45, 0);
        play(8);
        GATE(on > -30 && quiet_ms(a) < 1000 && !trk[0].v[0].active, "LATCH   no clock: a drone while held (%.1f dB), gone %.0f ms after the note-off", on, quiet_ms(a));
    }
    rig(127, 40, 40, 64, 80);                           /* a MIDI note repeated every bar is no toggle; an old key-off no stop */
    go();
    midi(0x90, midi_pch[0], 45, 100), midi(0x80, midi_pch[0], 45, 0);
    play(4);
    midi(0x90, midi_pch[0], 45, 100), midi(0x80, midi_pch[0], 45, 0);
    play(4);
    GATE(gs()->run && lev(rec_n - 2 * BEAT, 2 * BEAT) > -30, "LATCH   the same MIDI note every bar keeps it going (%.1f dB)", lev(rec_n - 2 * BEAT, 2 * BEAT));
}

static double bright(uint32_t at, uint32_t n)           /* the level over ~250 Hz against the whole, dB (a one-pole high-pass, twice) */
{
    double a = 0, b = 0, s = 0, t = 0, k = 1 - exp(-2 * M_PI * 250 / FS);
    for (uint32_t i = 0; i < n; i++) {
        double x = rec_l[at + i], y;
        a += k * (x - a), y = x - a;
        b += k * (y - b), y -= b;
        s += x * x, t += y * y;
    }
    return 10 * log10(t / s);
}
static int32_t keep_l[MAXB * CTL];
static void ds_rig(int k)                               /* factory sound k of GROUND */
{
    rig(0, 0, 0, 0, 0);
    host_ds_load(&trk[0], ENGI_GROUND, (uint32_t)k);
    mblk(2);
    rec_n = 0;
}
/* the breakdown: from the last kick's own 16th on, no 16th more than 6 dB under the usual loudest one; the drone there at the end of the first bar without a kick */
static void t_breakdown(void)
{
    int k, i, r;
    for (k = 0; k < 7; k++) {
        static const int R[3] = {0, 64, 127};
        double l[4], u, lo = 99, x[28], end, on;
        int at = 0;
        char who[24];
        if (k < 4)
            ds_rig(k);
        else
            rig(R[k - 4], 40, 40, 64, 80);
        snprintf(who, sizeof who, k < 4 ? "%s" : "RUN %s", k < 4 ? ds_name(ENGI_GROUND, (uint32_t)k) : k == 4 ? "0" : k == 5 ? "64" : "127");
        go();
        midi(0x90, midi_pch[0], 33, 100), midi(0x80, midi_pch[0], 33, 0);
        play(12);                                       /* 3 bars; the last kick is on beat 11 */
        sixteenths(4 * BEAT, 8, l);
        u = max3(l);
        kicks = 0;
        play(8);
        for (i = 0; i < 27; i++) {
            x[i] = lev((11.25 + i / 4.0) * BEAT, BEAT / 4);
            if (x[i] < lo)
                lo = x[i], at = i + 1;
        }
        end = lev(15.75 * BEAT, BEAT / 4), on = lev(17 * BEAT, 2 * BEAT);
        if (getenv("BRK")) {
            for (i = 0; i < 27; i++)
                printf(" %.1f", x[i] - u);
            printf("\n");
        }
        GATE(lo - u >= -6 && fabs(end - on) < 3, "BREAKDOWN %-12s usual loudest 16th %.1f dB; without the kick the lowest is %.1f dB against it (>= -6), %d 16ths after the last kick; the bar's end %.1f, then %.1f",
             who, u, lo - u, at, end, on);
    }
    for (r = 0; r < 3; r++) {                           /* four to the floor, every fourth kick left out, half time: never a breakdown */
        static const char *const W[3] = {"four to the floor", "every fourth kick left out", "half time"};
        int32_t m = 0;
        rig(0, 40, 40, 127, 80);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        for (i = 0; i < 16; i++) {
            int j;
            kicks = r == 0 || (r == 1 ? i % 4 != 3 : i % 2 == 0);
            for (j = 0; j < 8; j++)
                play(.125), m = gs()->open > m ? gs()->open : m;
        }
        GATE(m == 0, "BREAKDOWN %s: it never opens (%d)", W[r], (int)m);
    }
}
/* MUTE silences it and forgets nothing */
static void t_mute(void)
{
    int w;
    for (w = 0; w < 9; w++) {
        static const char *const W[9] = {"started before", "the band's root meanwhile", "started by a note while muted", "a new root played while muted", "CC 123 while muted", "the transport stopped and started while muted",
                                         "a sound load while muted", "its own key while muted", "unmuted 20 ms after the mute"};
        uint32_t a, u;
        double ms, on, want = w >= 4 && w <= 7 ? 0 : 1;
        unsigned root = w == 1 ? 9 : w == 3 ? 2 : w == 2 ? 7 : 4;
        rig(0, 40, 40, 64, 80);
        go();
        in_key = w == 7 ? 3 : 0;
        if (w == 7)
            trk_note_on(&trk[0], 40, 100), trk_note_off(&trk[0], 40);
        else if (w != 2)
            midi(0x90, midi_pch[0], 40, 100), midi(0x80, midi_pch[0], 40, 0);
        in_key = 0;
        play(4.45);
        trk[0].p[P_MUTE] = 1;
        a = rec_n;
        if (w == 8)
            mblk(28), now += 28 * CTL;
        else
            play(1);
        switch (w) {
        case 1: midi(0x90, 5, 45, 100), midi(0x80, 5, 45, 0); break;
        case 2: midi(0x90, midi_pch[0], 43, 100), midi(0x80, midi_pch[0], 43, 0); break;
        case 3: midi(0x90, midi_pch[0], 38, 100), midi(0x80, midi_pch[0], 38, 0); break;
        case 4: midi(0xB0, midi_pch[0], 123, 0); break;
        case 5: seq_stop(); play(.25); go(); break;
        case 6: trk_all_off(&trk[0]); lchaos_reset(&trk[0]); break;
        case 7: in_key = 3; trk_note_on(&trk[0], 40, 100); trk_note_off(&trk[0], 40); in_key = 0; break;
        }
        if (w != 8)
            play(4);
        ms = w == 8 ? 0 : quiet_ms(a);
        trk[0].p[P_MUTE] = 0;
        u = rec_n;
        play(5);
        on = lev(u + 1.5 * BEAT, BEAT);                 /* (a beat starts within the first; its swell is up half a beat later) */
        GATE(ms < 100 && (want ? on > -30 && gs()->root % 12u == root : quiet_ms(u) < 1 && !gs()->run), "MUTE    %s: silent after %.0f ms; unmuted: %.1f dB, root %u (%s)", W[w], ms, on, gs()->root % 12u,
             want ? "plays" : "stays off");
    }
    rig(127, 40, 40, 64, 20);                           /* on which beat: not before the next one, and on it */
    go();
    midi(0x90, midi_pch[0], 40, 100), midi(0x80, midi_pch[0], 40, 0);
    play(4.45);
    trk[0].p[P_MUTE] = 1;
    play(4);
    trk[0].p[P_MUTE] = 0;
    play(2);
    GATE(lev(8.45 * BEAT, .55 * BEAT) < -60 && lev(9.25 * BEAT, .75 * BEAT) > -30, "MUTE    unmuted 0.45 into a beat: %.1f dB to the beat's end, %.1f dB after the next kick",
         lev(8.45 * BEAT, .55 * BEAT), lev(9.25 * BEAT, .75 * BEAT));
}
static void t_alive(void)
{
    double l[4], l2[4], op, op2, lo, hi, lev_q, br_q, lev_b, br_b;
    uint32_t n, a, d = 0;
    int i, r;
    for (r = 0; r <= 127; r += 127) {
        rig(r, 50, 40, 100, 60);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(8);
        sixteenths(4 * BEAT, 4, l);
        kicks = 0;
        play(12);                                       /* 3 bars without */
        op = lev(8 * BEAT + 7 * BEAT, BEAT);
        op2 = lev(8 * BEAT + 11 * BEAT, BEAT);
        lo = 0, hi = -99;
        for (i = 0; i < 16; i++) {
            double x = lev((8 + 7 + i / 4.0) * BEAT, BEAT / 4);
            lo = x < lo ? x : lo, hi = x > hi ? x : hi;
        }
        kicks = 1;
        play(8);
        sixteenths(20 * BEAT, 1, l2);
        GATE(op > max3(l) - 6 && fabs(op - op2) < 3 && hi - lo < 6,
             "ALIVE   RUN %3d, no kick for 2 bars: opens to %.1f dB and holds (%.1f, 16ths %.1f..%.1f); the beat before: %.1f %.1f %.1f %.1f", r, op, op2, lo, hi, l[0], l[1], l[2], l[3]);
        GATE(max3(l2) - l2[0] >= 12, "ALIVE   RUN %3d, the kick back: its own 16th %.1f, then %.1f %.1f %.1f in the same beat", r, l2[0], l2[1], l2[2], l2[3]);
    }
    rig(0, 60, 40, 127, 80);
    go();
    midi(0x90, midi_pch[0], 33, 100);
    play(24);
    a = (uint32_t)(8 * BEAT), n = (uint32_t)(16 * BEAT);
    lev_q = lev(a, n), br_q = bright(a, n);
    rig(0, 60, 40, 127, 80);
    band = 16;
    go();
    midi(0x90, midi_pch[0], 33, 100);
    play(24);
    lev_b = lev(a, n), br_b = bright(a, n);
    GATE(lev_q - lev_b > 2 && br_q - br_b > 2, "ALIVE   a busy band: %.1f dB, over 250 Hz %.1f; a silent one: %.1f dB, %.1f (thinner and darker by 2 dB)", lev_b, br_b, lev_q, br_q);
    for (i = 0; i < 2; i++) {
        rig(0, 60, 40, 0, 80);
        band = i * 16;
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(16);
        if (!i)
            memcpy(keep_l, rec_l, sizeof keep_l);
    }
    for (n = 0; n < rec_n; n++)
        d += keep_l[n] != rec_l[n];
    GATE(d == 0, "ALIVE   ALIVE 0: %u samples differ between a busy band and none", d);
}
static void t_speaker(void)
{
    for (int k = 1; k < 3; k++) {
        uint32_t n = (uint32_t)(8 * BEAT) / 32, i, j;
        double f, all = 0, mid = 0;
        ds_rig(k);
        go();
        midi(0x90, midi_pch[0], 33, 100), midi(0x80, midi_pch[0], 33, 0);
        play(16);
        for (i = 0; i < n; i++)
            for (dec[i] = 0, j = 0; j < 32; j++)
                dec[i] += rec_l[(uint32_t)(4 * BEAT) + 32 * i + j];
        for (f = 20; f < 600; f += (double)FS / 32 / n) {
            double p = power_at(n, f);
            all += p, mid += f >= 120 && f < 400 ? p : 0;
        }
        GATE(mid / all >= .08 && mid / all <= .15, "SPEAKER %-12s on A: %.1f %% of the energy at 120 .. 400 Hz (8 .. 15)", ds_name(ENGI_GROUND, (uint32_t)k), 100 * mid / all);
    }
}
static void t_morph(void)
{
    for (uint32_t k = 0; k < ds_count(ENGI_GROUND); k++) {
        int a, b, was = morph_musical;
        ds_rig((int)k);
        morph_musical = 1;                              /* (as the unit; the harness clears it) */
        morph_rebase_part(0);
        morph_musical = (uint8_t)was;
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(2);
        a = gs()->ps[0] >> 8;
        mph[0].fader = 127;
        play(4);
        b = gs()->ps[0] >> 8;
        GATE(abs(b - a) >= 8, "MORPH   %-12s fader A to B: RUN %d to %d in the engine", ds_name(ENGI_GROUND, k), a, b);
    }
}
static void t_pitch(void)
{
    int r, n;
    for (r = 0; r <= 127; r += 127) {
        double w = 0;
        for (n = 24; n < 36; n++) {
            double c;
            rig(r, 64, 64, 64, 80);
            go();
            midi(0x90, midi_pch[0], n + 12, 100);
            play(9);
            c = 1200 * log2(strongest((uint32_t)BEAT, (uint32_t)(7.5 * BEAT)) / hz(n));
            w = fabs(c) > fabs(w) ? c : w;
        }
        GATE(fabs(w) < 5, "PITCH   RUN %3d, C1..B1: the strongest partial at most %+.2f cents off (< 5)", r, w);
    }
}
static void t_clicks(void)
{
    static const int V[3] = {0, 64, 127};
    int32_t ref = 0, m = 0, pk = 0;
    int k, i, wk = 0, wi = 0;
    for (i = 0; i < 6; i++) {                           /* the factory ANALOG sounds, two octaves up from GROUND's floor: the range of a bass */
        rig(0, 40, 40, 64, 80);
        host_preset(&trk[0], eng_of("ANALOG"), i);
        go();
        midi(0x90, midi_pch[0], 36, 110);
        play(2);
        ref = step_max(100, rec_n) > ref ? step_max(100, rec_n) : ref;
    }
    for (k = 0; k < 5; k++)
        for (i = 0; i < 3; i++) {
            int v[5] = {0, 40, 40, 64, 80};
            int32_t s;
            v[k] = V[i];
            rig(v[0], v[1], v[2], v[3], v[4]);
            go();
            midi(0x90, midi_pch[0], 33, 110);
            play(9);
            s = step_max(100, rec_n);
            pk = peak(0, rec_n) > pk ? peak(0, rec_n) : pk;
            if (s > m)
                m = s, wk = k, wi = i;
            /* a click: a step far over the same take's ordinary ones, at the kick or a note's edge */
        }
    GATE(m <= ref, "CLICKS  every knob 0 / 64 / 127: the largest step %d (E%d at %d); ANALOG's basses %d", m, wk + 1, V[wi], ref);
    GATE(pk < 32000, "CLICKS  the highest sample %d", pk);
}
static void t_ears(void)                                /* it only listens: the other part's samples with GROUND on part 1 (silent) and with ANALOG there */
{
    uint32_t i, d = 0;
    int k;
    for (k = 0; k < 2; k++) {
        rig(0, 40, 40, 127, 80);
        if (k)
            host_preset(&trk[0], eng_of("ANALOG"), 0), trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0, mblk(4), rec_n = 0;
        else
            mblk(4), rec_n = 0;
        host_preset(&trk[1], eng_of("ANALOG"), 3);
        vage = 0, mod_seed = 0x2545F491u;
        go();
        midi(0x90, midi_pch[1], 48, 100);
        play(1);
        midi(0x90, midi_pch[1], 55, 80), midi(0x80, midi_pch[1], 48, 0);
        play(2);
        if (!k)
            memcpy(keep_l, rec_l, sizeof keep_l);
    }
    for (i = 0; i < rec_n; i++)
        d += keep_l[i] != rec_l[i];
    GATE(d == 0, "EARS    part 2's take is the same with GROUND listening on part 1 (%u samples differ)", d);
}
/* ------------------------------------------------------------------ the WAVs --- */
static int16_t kick_w[FS / 2];                          /* a plain synthetic kick for the "with the kick" takes: a sine from 180 Hz to 48 Hz, gone in 0.3 s (nothing of the firmware) */
static void kick_make(void)
{
    double ph = 0;
    for (uint32_t i = 0; i < FS / 2; i++) {
        double t = (double)i / FS;
        ph += 2 * M_PI * (48 + 132 * exp(-t * 38)) / FS;
        kick_w[i] = (int16_t)(15000 * sin(ph) * exp(-t * 11) * (t < .3 ? 1 : (.5 - t) / .2));
    }
}
static void take(const char *dir, const char *name, int k, int with_kick, int breakdown)
{
    char f[512];
    FILE *o;
    uint32_t i, b;
    static int32_t kk[MAXB * CTL];
    rig(0, 0, 0, 0, 0);
    host_ds_load(&trk[0], ENGI_GROUND, (uint32_t)k);
    memset(kk, 0, sizeof kk);
    mblk(2);
    snprintf(f, sizeof f, "%s/%s.wav", dir, name);
    o = fopen(f, "wb");
    if (!o) {
        printf("cannot write %s\n", f);
        exit(1);
    }
    wav_hdr(o, (uint32_t)((breakdown ? 12 : 8) * 4 * BEAT / CTL) * CTL);
    go();
    midi(0x90, midi_pch[0], 33, 100), midi(0x80, midi_pch[0], 33, 0);
    for (b = 0, i = 0; b < (breakdown ? 3u : 2u); b++) { /* 4 bars a turn (the record holds 12 s) */
        uint32_t n, j, at = now;
        rec_n = 0;
        kicks = !(breakdown && b == 1);
        play(16);
        for (n = 0; n < rec_n; n++) {
            int32_t x = 0;
            if (with_kick && kicks) {
                double beat = fmod(at + n - t_on, BEAT);
                j = (uint32_t)beat;
                x = j < FS / 2 ? kick_w[j] : 0;
            }
            wav_put(o, clamp(rec_l[n] + x, -32767, 32767), clamp(rec_r[n] + x, -32767, 32767));
        }
        i += rec_n;
    }
    fseek(o, 0, SEEK_SET);
    wav_hdr(o, i);
    fclose(o);
    printf("%s: %.1f s\n", f, (double)i / FS);
}
static int wavs(const char *dir)
{
    char n[64];
    uint32_t k, c;
    kick_make();
    for (k = 0; k < ds_count(ENGI_GROUND); k++) {
        snprintf(n, sizeof n, "%s", ds_name(ENGI_GROUND, k));
        for (c = 0; n[c]; c++)
            n[c] = n[c] == ' ' ? '_' : n[c];
        take(dir, n, (int)k, 0, 0);
        strcat(n, "_with_kick");
        take(dir, n, (int)k, 1, 0);
    }
    take(dir, "BREAKDOWN_WAREHOUSE", 0, 0, 1);
    take(dir, "BREAKDOWN_WAREHOUSE_with_kick", 0, 1, 1);
    return 0;
}
int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "wav"))
        return wavs(argv[2]);
    t_space();
    t_root();
    t_latch();
    t_mute();
    t_alive();
    t_breakdown();
    t_speaker();
    t_morph();
    t_pitch();
    t_clicks();
    t_ears();
    printf("ground: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
