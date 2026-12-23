/* SPDX-License-Identifier: GPL-3.0-only */
/* GROUND (eng_ground.c the sound, ground_run.c the ears and the latch), on mode_test.c's rig: the firmware's DSP, its transport and its MIDI IN.
 *   build/host/ground_test            (host_tests.sh "ground")   the gates of b22's spec
 *   build/host/ground_test wav DIR    the factory sounds and the kick / no kick / kick take as WAVs
 * The sound lab has no kick on a timeline and no running clock, which is all this engine is about: hence its own measurements (levels per 16th of the beat, from the mix).
 *   SPACE   4 kicks a bar at 130 BPM, RUN 0 / 32 / 64 / 96 / 127: the kick's own 16th at least 12 dB under the loudest 16th
 *   ROLLING RUN 127: three hits a beat (6 dB down between them); RUN 0: no 16th more than 3 dB over the swell's mean
 *   ROOT    a band A A C A below C4: A from the next bar on; a C held on its own part: C at once; a tie, an empty bar, the drum channel, its own channel: no change; no step on a change
 *   LATCH   with the clock a note of the unit's own goes on after the note-off; transport stop, CC 123, CC 120, MUTE, a sound load, the key again: silent within 100 ms; without the clock it ends with the note
 *   END     a note from MIDI ends: a gap of 1/16 .. 1 beat before the next one changes no sample, at 60, 125, 174 BPM on either clock; with no next one it fades at the end of the next beat
 *   MIXED   keys and MIDI at once: who holds, else who latched, has the root
 *   HANDS   a MIDI chord let go one by one ends on its own root; after the pedal or an arp the latched key's root is back; the latched key under a MIDI note, also the very same note
 *   GHOST   soft kicks on 16ths 4, 8, 11: they dent as deep as they are loud, the roll counts on, no 16th is emptied; at 75 it is a full kick
 *   ROLL    a kick roll of a beat or a bar in 16ths, 32nds, 64ths, soft, loud, rising, falling: no click, no silence past its end, no pile-up, tight on the next kick
 *   GLIDE   #175 WAREHOUSE to #176 HYPNO TUNNEL by CC119 and a program change, playing: the values travel, the same voice, no hole
 *   ALIVE   no kick for 2 bars: it opens and holds; the kick back: tight in that beat; a busy band changes no sample, whatever ALIVE is (only its root is taken)
 *   MUTE    silent within 100 ms, back on the first beat after the unmute with the right root (also a start or a root played while muted); what stops it, stops it muted too
 *   BREAKDOWN  the factory sounds and RUN 0 / 64 / 127: no 16th from the last kick's swell on more than 6 dB under the usual loudest; the drone there half a bar after the first bar without one; gaps of 2 .. 3.5 beats, one kick a bar: it stays shut, no hole
 *   SPEAKER HYPNO TUNNEL, PSY RUNNER: 8 .. 15 % of the energy at 120 .. 400 Hz
 *   MORPH   the unit's roll (MUSICAL) of each factory sound: the fader at B moves RUN, and the engine follows
 *   PITCH   the strongest partial within 5 cents of the root, at every root, RUN 0 and 127
 *   CLICKS  every knob at 0 / 64 / 127, and a root change: the largest step of a sample against ANALOG's bass; no sample at full scale
 *   EARS    what the parts play is the same with a GROUND part or without (the notes and the other part's samples) */
#define MODE_TEST_NO_MAIN 1
#include "mode_test.c"

static int bpm = 130;
#define BEAT (FS * 60.0 / bpm)
static double t_kick, t_on;                             /* the next 16th of the kick's pattern; the transport's start (samples of the take) */
static const char FOUR[] = "9...";                      /* a kick pattern, a 16th a sign: '.' none, 9 velocity 110, 8 80, 1..7 a soft one: ten times the digit */
static const char *kpat = FOUR;
static uint32_t kstep;
static int kvel;                                        /* above 0: the velocity of the pattern's soft ones */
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
    song.g[G_BPM] = (int16_t)bpm;
    kpat = FOUR;
    kvel = 0;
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
    band_i = kstep = 0;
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
            int c = kpat[kstep++ % strlen(kpat)];
            if (kicks && c != '.')
                midi(0x90, 9, 36, c == '9' ? 110u : c == '8' ? 80u : kvel ? (uint32_t)kvel : 10u * (uint32_t)(c - '0')), midi(0x80, 9, 36, 0);
            t_kick += BEAT / 4;
        }
        while (song.playing && band && now - t_on >= band_i * 4 * BEAT / band) {
            midi(0x90, 5, band_note + band_i % 5u, 100), midi(0x80, 5, band_note + band_i % 5u, 0);
            band_i++;
        }
        mblk(1);
        now += CTL;
    }
}
static void key(uint32_t n, int on)                     /* one of the unit's own keys on part 1 (a number of its own for each note) */
{
    in_key = (uint8_t)(1u + n % 24u);
    if (on)
        trk_note_on(&trk[0], n, 100);
    else
        trk_note_off(&trk[0], n);
    in_key = 0;
}
static void tap(uint32_t n) { key(n, 1), key(n, 0); }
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
    tap(40);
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
        key(45, 1);
        play(.5);
        key(45, 0);
        play(7.95);                                     /* (0.45 into a beat: the swell, not the dip) */
        before = lev(rec_n - BEAT / 4, BEAT / 4);
        a = rec_n;
        switch (w) {
        case 0: seq_stop(); break;
        case 1: midi(0xB0, midi_pch[0], 123, 0); break;
        case 2: midi(0xB0, midi_pch[0], 120, 0); break;
        case 3: trk[0].p[P_MUTE] = 1; break;
        case 4: trk_all_off(&trk[0]); lchaos_reset(&trk[0]); break;   /* (what ui.c's load does to the voices) */
        case 5: tap(45); break;
        case 6: midi_enqueue(0xFu | 0xFCu << 8, 1u); break;
        }
        play(4);
        ms = quiet_ms(a);
        GATE(before > -30 && ms < 100, "LATCH   a key, on after it is up (%.1f dB); %s: silent after %.0f ms (< 100)", before, W[w], ms);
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
    midi(0x90, midi_pch[0], 45, 100), play(3.75), midi(0x80, midi_pch[0], 45, 0);
    play(.25);
    midi(0x90, midi_pch[0], 45, 100), play(3.75), midi(0x80, midi_pch[0], 45, 0);
    play(.25);
    GATE(gs()->run && lev(rec_n - 2 * BEAT, 2 * BEAT) > -30, "LATCH   the same MIDI note every bar keeps it going (%.1f dB)", lev(rec_n - 2 * BEAT, 2 * BEAT));
}

static int32_t keep_l[MAXB * CTL];
static void clock_ext(void) { song.g[G_CLOCK] = 1, ext = 1; }
/* a note that came by MIDI ends: on to the end of the next beat, then a stop. The box lets go of a note at most a beat before the next one: that gap must not be heard */
static void t_end(void)
{
    static const int B[3] = {60, 125, 174};
    static const double G[4] = {1 / 16., 1 / 4., .5, 1};   /* (1/4: the 6 of 24 ticks a sequencer leaves free) */
    int c, i, g, k;
    for (c = 0; c < 2; c++)
        for (i = 0; i < 3; i++) {
            uint32_t d[4] = {0, 0, 0, 0}, n;
            char w[64];
            bpm = B[i];
            snprintf(w, sizeof w, "%d BPM, %s clock", bpm, c ? "an external" : "its own");
            for (g = 0; g < 4; g++) {
                for (k = 0; k < 2; k++) {               /* the same two roots without the gap (the second note comes first), and with it: every sample the same */
                    rig(64, 40, 40, 64, 80);
                    if (c)
                        clock_ext();
                    go();
                    play(.01);                          /* (notes a hair after the clock, as a sequencer sends them) */
                    midi(0x90, midi_pch[0], 45, 100);
                    play(4 - G[g]);
                    if (k)
                        midi(0x80, midi_pch[0], 45, 0);
                    play(G[g]);
                    midi(0x90, midi_pch[0], 40, 100);
                    if (!k)
                        midi(0x80, midi_pch[0], 45, 0);
                    play(4);
                    if (!k)
                        memcpy(keep_l, rec_l, sizeof keep_l);
                }
                for (n = 0; n < rec_n; n++)
                    d[g] += keep_l[n] != rec_l[n];
                d[g] += root_now() != 4;
            }
            GATE(!d[0] && !d[1] && !d[2] && !d[3], "END     %s: a gap of 1/16, 1/4, 1/2 and 1 beat before the next MIDI note: %u, %u, %u, %u samples differ from none", w, d[0], d[1], d[2], d[3]);
            for (g = 0; g < 3; g++) {                   /* no new note: on the beat, in the middle of it, 6 ticks before the next */
                static const double OFF[3] = {.01, .5, .75};
                double on, ms, till;
                uint32_t a, e;
                rig(0, 40, 40, 64, 127);
                trk[0].p[P_REL] = 100;
                if (c)
                    clock_ext();
                go();
                midi(0x90, midi_pch[0], 45, 100);
                play(4 + OFF[g]);
                midi(0x80, midi_pch[0], 45, 0);
                a = rec_n;
                play(5);
                e = (uint32_t)(6 * BEAT);               /* the end of the beat after the one it was let go in */
                on = lev(e - BEAT / 4, BEAT / 4 - 200);
                ms = quiet_ms(e);
                till = (e - a) / BEAT;
                GATE(on > -30 && ms < 100 && !gs()->run && step_max(e - 100, e + 6000) <= step_max((uint32_t)BEAT, e), "END     %s: let go %.2f into a beat, no new note: on for %.2f beats (%.1f dB), silent %.0f ms later (< 100); the fade's largest step %d (the music's %d)",
                     w, OFF[g], till, on, ms, step_max(e - 100, e + 6000), step_max((uint32_t)BEAT, e));
            }
        }
    bpm = 130;
}
/* a key and MIDI notes mixed: who holds, else who latched. And the ways a MIDI note comes that are not its note-on */
static void t_mixed(void)
{
    uint32_t r1, r2, r3;
    double on;
    int k;
    rig(0, 40, 40, 64, 80), go();                       /* a latched C, a MIDI E over it */
    tap(48), play(2), r1 = root_now();
    midi(0x90, midi_pch[0], 52, 100), play(2), r2 = root_now();
    midi(0x80, midi_pch[0], 52, 0), play(4), r3 = root_now();
    on = lev(rec_n - BEAT, BEAT);
    GATE(r1 == 0 && r2 == 4 && r3 == 0 && on > -30, "MIXED   a latched key C, a MIDI E: root %u, %u while E is held, %u after it, and it goes on (%.1f dB)", r1, r2, r3, on);
    tap(48), play(1);
    GATE(quiet_ms(rec_n - (uint32_t)(.8 * BEAT)) < 1 && !gs()->run, "MIXED   .. the key C again ends it");
    rig(0, 40, 40, 64, 80), go();                       /* a MIDI E held, a key C touched */
    midi(0x90, midi_pch[0], 52, 100), play(1);
    tap(48), play(1), r1 = root_now();
    midi(0x80, midi_pch[0], 52, 0), play(4), r2 = root_now();
    GATE(r1 == 4 && r2 == 0 && lev(rec_n - BEAT, BEAT) > -30, "MIXED   a MIDI E held, a key C touched: root %u while E is held, %u after it, and it goes on (%.1f dB)", r1, r2, lev(rec_n - BEAT, BEAT));
    rig(0, 40, 40, 64, 80), go();                       /* a key held while the MIDI note goes */
    midi(0x90, midi_pch[0], 45, 100), play(1), key(48, 1), play(1);
    midi(0x80, midi_pch[0], 45, 0), play(4), r1 = root_now();
    key(48, 0), play(4);
    GATE(r1 == 0 && root_now() == 0 && lev(rec_n - BEAT, BEAT) > -30, "MIXED   a key C held as the MIDI A goes: root %u, and on after the key is up (%.1f dB)", r1, lev(rec_n - BEAT, BEAT));
    rig(0, 40, 40, 64, 80), go();                       /* a key in the gap */
    midi(0x90, midi_pch[0], 45, 100), midi(0x80, midi_pch[0], 45, 0), play(.5), tap(45), play(6);
    GATE(gs()->run && lev(rec_n - BEAT, BEAT) > -30, "MIXED   a key in the beat after a MIDI note's end latches it (%.1f dB)", lev(rec_n - BEAT, BEAT));
    rig(0, 40, 40, 64, 80), go();                       /* a step of the unit's own sequencer: as today */
    trk_note_on(&trk[0], 45, 100), trk_note_off(&trk[0], 45), play(6);
    GATE(gs()->run && lev(rec_n - BEAT, BEAT) > -30, "MIXED   a step of its own sequencer stays latched (%.1f dB)", lev(rec_n - BEAT, BEAT));
    rig(0, 40, 40, 64, 80), go();                       /* the band while a MIDI note's gap spans the bar line */
    play(1), midi(0x90, 5, 47, 100), midi(0x80, 5, 47, 0), midi(0x90, midi_pch[0], 45, 100), play(2.9);
    midi(0x80, midi_pch[0], 45, 0), play(.3), r1 = root_now();
    GATE(r1 == 9, "MIXED   a gap over the bar line: the band's B does not take the root (%u)", r1);
    for (k = 0; k < 5; k++) {                           /* each must end like any MIDI note */
        static const char *const W[5] = {"played while the engine is on its way in", "a strummed chord", "through the arp", "the pedal: up a beat after the note", "LAYER, on part 2"};
        uint32_t a, p = k == 4;
        double held;
        rig(0, 40, 40, 64, 80);
        if (k == 0) {
            host_preset(&trk[0], eng_of("ANALOG"), 0), trk[0].p[P_DLY] = trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0, mblk(2);
            midi(0x90, midi_pch[0], 57, 100), mblk(20), midi(0x80, midi_pch[0], 57, 0), mblk(1);
            go(), play(1);
            trk[0].eng_req = ENGI_GROUND;
            for (int i = 0; i < 8; i++)
                trk[0].p[P_E0 + i] = (int16_t)(i < 5 ? (const int[5]){0, 40, 40, 64, 80}[i] : 0);
        } else {
            if (k == 1)
                trk[0].p[P_CHRD] = 1, XV(&trk[0], X_STRUM) = 60;
            if (k == 2)
                trk[0].p[P_AMODE] = 1;
            if (k == 3)
                midi(0xB0, midi_pch[0], 64, 127);
            if (k == 4) {
                duell_mode_force(DM_LAYER);
                host_preset(&trk[1], ENGI_GROUND, 0), trk[1].p[P_CHOR] = trk[1].p[P_DLY] = trk[1].p[P_REV] = 0, trk[1].p[P_AMODE] = 0;
                host_preset(&trk[0], eng_of("ANALOG"), 0), trk[0].p[P_LEVEL] = 0, mblk(4);
            }
            go();
            play(1);
        }
        midi(0x90, midi_pch[0], 45, 100);
        play(4);
        held = lev(rec_n - BEAT, BEAT);
        a = trk[p].v[0].active && ((ground_t *)ENG_MEM(p))->run && !((ground_t *)ENG_MEM(p))->latch;
        midi(0x80, midi_pch[0], 45, 0);
        play(1);
        if (k == 3)
            a &= gs()->off == 0 && gs()->run, midi(0xB0, midi_pch[0], 64, 0);
        play(3);
        GATE(a && held > -40 && !((ground_t *)ENG_MEM(p))->run && !trk[p].v[0].active, "MIXED   a MIDI note %s: plays (%.1f dB) and ends as any (%s)", W[k], held, trk[p].v[0].active ? "still on" : "gone");
    }
}
static void hand(uint32_t note)                         /* a real key of the unit, down and up (seq.c keyboard_block: what a MIDI note on the same pitch does to it counts) */
{
    uint32_t k = key_of(note);
    fm1_in.notes |= 1u << k, mblk(2);
    fm1_in.notes &= ~(1u << k), mblk(2);
    now += 4 * CTL;
}
static void t_hands(void)
{
    static const uint8_t CEG[3] = {48, 52, 55}, UP[4][3] = {{0, 1, 2}, {2, 1, 0}, {1, 0, 2}, {1, 2, 0}};
    int w, i, ok = 1, run;
    uint32_t r1, r2;
    for (w = 0; w < 4; w++) {
        rig(0, 40, 40, 64, 80), go();
        for (i = 0; i < 3; i++)
            midi(0x90, midi_pch[0], CEG[i], 100);
        play(4.5);
        for (i = 0; i < 3; i++)
            midi(0x80, midi_pch[0], CEG[UP[w][i]], 0), mblk(14), now += 14 * CTL;   /* 10 ms apart */
        ok &= root_now() == 0 && gs()->run;
        play(1), ok &= root_now() == 0;
        play(2), ok &= !gs()->run && !trk[0].v[0].active;
    }
    GATE(ok, "HANDS   a MIDI chord C E G let go one by one in any order: its last beats stay on C");
    rig(0, 40, 40, 64, 80), go();
    midi(0x90, midi_pch[0], 48, 100), midi(0x90, midi_pch[0], 52, 100), play(2), midi(0x80, midi_pch[0], 48, 0), play(1), r1 = root_now(), midi(0x80, midi_pch[0], 52, 0), play(.5), r2 = root_now();
    GATE(r1 == 4 && r2 == 4, "HANDS   C let go, E a beat later: no chord, the root %u, then %u", r1, r2);
    rig(0, 40, 40, 64, 80), go();
    tap(48), play(1), midi(0xB0, midi_pch[0], 64, 127), midi(0x90, midi_pch[0], 52, 100), play(1), midi(0x80, midi_pch[0], 52, 0), play(1), r1 = root_now(), midi(0xB0, midi_pch[0], 64, 0), play(1);
    GATE(r1 == 4 && root_now() == 0 && gs()->run, "HANDS   a latched C, a MIDI E on the pedal: root %u, the pedal up %u", r1, root_now());
    for (w = 0, ok = 1; w < 6; w++) {                   /* (let go in a step and between two) */
        rig(0, 40, 40, 64, 80), go();
        tap(48), play(1), trk[0].p[P_AMODE] = 1, midi(0x90, midi_pch[0], 52, 100), midi(0x90, midi_pch[0], 55, 100), play(2 + w / 24.0);
        ok &= root_now() != 0;
        midi(0x80, midi_pch[0], 52, 0), midi(0x80, midi_pch[0], 55, 0), play(1), ok &= root_now() == 0 && gs()->run;
    }
    GATE(ok, "HANDS   a latched C, an arp of the MIDI notes E G, let go at six places of a step: back on C");
    rig(0, 40, 40, 64, 80), go();
    hand(60), play(1), midi(0x90, midi_pch[0], 52, 100), play(1), hand(60), play(1), r1 = root_now(), run = gs()->run, midi(0x80, midi_pch[0], 52, 0), play(4);
    GATE(r1 == 4 && run && !gs()->run && !trk[0].v[0].active, "HANDS   a latched C, its key again under a MIDI E: E goes on (root %u) and ends as a MIDI note, no C after it", r1);
    for (w = 1; w < 3; w++) {
        rig(0, 40, 40, 64, 80), go();
        midi(0x90, midi_pch[0], 60, 100), play(1);
        for (i = 0; i < w; i++)
            hand(60);
        play(1), midi(0x80, midi_pch[0], 60, 0), play(4);
        GATE(gs()->run == (w == 1) && trk[0].v[0].active == (w == 1), "HANDS   a MIDI C held, the key of the same C pressed %s: after the MIDI note it %s", w == 1 ? "once" : "twice", gs()->run ? "goes on" : "ends");
    }
    for (w = 0; w < 2; w++) {                           /* no transport: a key let go latches nothing, also not under a MIDI note */
        rig(0, 40, 40, 64, 80);
        midi(0x90, midi_pch[0], w ? 60 : 52, 100), mblk(200), hand(60), mblk(200), go(), play(2), midi(0x80, midi_pch[0], w ? 60 : 52, 0), play(4);
        GATE(!gs()->run && !trk[0].v[0].active, "HANDS   stopped, a MIDI %s held, the key C pressed; PLAY, the MIDI note's end: it ends too", w ? "C" : "E");
    }
}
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
        double l[4], u, lo = 99, x[36], end, on;
        int at = 0;
        char who[24];
        if (k < 4)
            ds_rig(k);
        else
            rig(R[k - 4], 40, 40, 64, 80);
        snprintf(who, sizeof who, k < 4 ? "%s" : "RUN %s", k < 4 ? ds_name(ENGI_GROUND, (uint32_t)k) : k == 4 ? "0" : k == 5 ? "64" : "127");
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(12);                                       /* 3 bars; the last kick is on beat 11 */
        sixteenths(4 * BEAT, 8, l);
        u = max3(l);
        kicks = 0;
        play(10);
        for (i = 0; i < 36; i++) {
            x[i] = lev((11.25 + i / 4.0) * BEAT, BEAT / 4);
            if (x[i] < lo)
                lo = x[i], at = i + 1;
        }
        end = lev(17 * BEAT, BEAT / 4), on = lev(18 * BEAT, 2 * BEAT);
        if (getenv("BRK")) {
            for (i = 0; i < 36; i++)
                printf(" %.1f", x[i] - u);
            printf("\n");
        }
        GATE(lo - u >= -6 && fabs(end - on) < 3, "BREAKDOWN %-12s usual loudest 16th %.1f dB; without the kick the lowest is %.1f dB against it (>= -6), %d 16ths after the last kick; a bar and a half after it %.1f, then %.1f",
             who, u, lo - u, at, end, on);
    }
    /* what is no breakdown, and what is: the patterns of a bar or two. "No hole": of the 16ths from the second one after a kick on, none more than 6 dB under four to the floor's loudest */
    for (r = 0; r < 8; r++) {
        static const struct { const char *name, *pat; int opens; } W[8] = {
            {"four to the floor", "9...", 0},
            {"every fourth kick left out", "9...9...9.......", 0},
            {"kicks 2 beats apart (half time, psytrance)", "9.......", 0},
            {"kicks 2.5 and 1.5 beats apart (garage, drum and bass)", "9.........9.....", 0},
            {"kicks 3 and 1 beats apart", "9...........9...", 0},
            {"a kick 3.5 beats after the last", "9.............9.", 0},
            {"one kick a bar", "9...............", 0},
            {"8 beats between kicks", "9...............................", 1},
        };
        for (k = 0; k < 7; k++) {
            static const int R[3] = {0, 64, 127};
            double l[4], u, lo = 99, own = -99;
            int32_t m = 0, full = -1;
            int since = 0, at = 0, len = (int)strlen(W[r].pat);
            if (k < 4)
                ds_rig(k);
            else
                rig(R[k - 4], 40, 40, 64, 80);
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(8);
            sixteenths(4 * BEAT, 4, l);
            u = max3(l);
            kpat = W[r].pat, kstep = 0;
            for (i = 0; i < 64; i++) {                  /* 4 bars */
                int32_t o;
                play(.25);
                o = gs()->open;
                since = W[r].pat[i % len] == '9' ? 0 : since + 1;
                m = o > m ? o : m;
                if (since >= 2) {
                    double x = lev(rec_n - BEAT / 4, BEAT / 4);
                    if (x < lo)
                        lo = x, at = since;
                }
                if (since == 0)
                    own = fmax(own, lev(rec_n - BEAT / 4, BEAT / 4));
                if (o == 32767 && full < 0)
                    full = since + 1;
            }
            if (W[r].opens)
                GATE(full > 16 && full <= 24 && lo - u >= -6 && u - own >= 12, "BREAKDOWN %s, sound %d: all open %d 16ths after the last kick (17 .. 24), the lowest %.1f dB against the usual; the kick back: its 16th %.1f dB under",
                     W[r].name, k, (int)full, lo - u, u - own);
            else
                GATE(m == 0 && lo - u >= -6, "BREAKDOWN %s, sound %d: it never opens (%d), no hole: the lowest %.1f dB against the usual loudest (%d 16ths after a kick)", W[r].name, k, (int)m, lo - u, at);
        }
    }
}
/* a kick roll (a button held on the box: any velocity, repeats down to 1/64, 30 ms at 125 BPM) in the place of a beat or a bar, then the kicks go on */
static void t_roll(void)
{
    static const int R[3] = {0, 64, 127}, V[8][2] = {{40, 40}, {60, 60}, {74, 74}, {75, 75}, {100, 100}, {127, 127}, {40, 127}, {127, 40}};
    int r, v, d, len, i, was = bpm;
    bpm = 125;
    for (r = 0; r < 3; r++) {
        double in = -99, after = -99, hole = -99, dip = -99, stp = 0;
        for (i = 0; i < 48; i++) {                      /* 1, 4 beats; 1/16, 1/32, 1/64; the velocities */
            double top = -99, t, t0, e, run = 0, lo = 0, a1 = -99, i1 = -99, D;
            int32_t s0, s1;
            uint32_t a;
            int n, j;
            len = i / 24 ? 4 : 1, d = i / 8 % 3, v = i % 8;
            D = 1. / (4 << d), n = (int)(len / D + .5);
            rig(R[r], 40, 40, 64, r == 1 ? 127 : 80);
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(8);
            kicks = 0, t0 = t_kick, a = rec_n;
            for (j = 0; j < n; j++) {
                while (now < t0 + j * D * BEAT)
                    play(CTL / BEAT);
                midi(0x90, 9, 36, (uint32_t)(V[v][0] + (V[v][1] - V[v][0]) * j / (n - 1))), midi(0x80, 9, 36, 0);
            }
            while (now + CTL < t0 + len * BEAT)
                play(CTL / BEAT);
            kicks = 1, e = rec_n;
            play(4);
            for (t = 4 * BEAT; t < a - BEAT / 8; t += BEAT / 16)
                top = fmax(top, lev(t, BEAT / 8));
            for (t = a; t < rec_n - BEAT / 8; t += BEAT / 16)
                *(t < e - BEAT / 8 ? &i1 : &a1) = fmax(t < e - BEAT / 8 ? i1 : a1, lev(t, BEAT / 8));
            for (t = a; t < e + 2 * BEAT; t += BEAT / 32)   /* the longest hole: 24 dB under the usual loudest */
                run = lev(t, BEAT / 16) < top - 24 ? run + 1 / 32. : 0, lo = fmax(lo, run);
            s0 = step_max((uint32_t)(4 * BEAT), a), s1 = step_max(a, rec_n);
            in = fmax(in, i1 - top), after = fmax(after, a1 - top), hole = fmax(hole, lo - len);
            dip = fmax(dip, (fmax(lev(e + BEAT / 16, BEAT / 8), -45) - a1) - (fmax(lev(6 * BEAT + BEAT / 16, BEAT / 8), -45) - top));   /* (how far the kick's place is under what follows) */
            stp = fmax(stp, s1 / (s0 * pow(10, fmax(0, a1 - top) / 20)));   /* (against the usual largest step, as loud as it is) */
        }
        GATE(in < 1 && after < 4.5 && hole < .3 && dip < 3 && stp < 1.25, "ROLL    RUN %3d, 48 kick rolls: at most %+.1f dB in them, %+.1f after (over the usual loudest, < 4.5), a hole at most %.2f beats longer than the roll (< 0.3), the next kick's dip at most %.1f dB shallower than usual under what follows it (< 3), the largest step %.2f x the usual (< 1.25)", R[r], in, after, hole, dip, stp);
    }
    {                                                   /* kicks an 8th apart, a hair early too, are no roll: each throws all of its burst */
        int32_t k0, k1 = 32767;
        rig(0, 40, 40, 64, 80);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(.2), k0 = 0;
        kpat = "9.", kstep = 1;
        for (i = 0; i < 4000; i++) {
            int32_t was_ke = gs()->ke;
            play(CTL / BEAT);
            if (gs()->ke > was_ke && gs()->pos == 0 && now > BEAT)
                k0 = gs()->ke > k0 ? gs()->ke : k0, k1 = gs()->ke < k1 ? gs()->ke : k1;
        }
        GATE(k0 > 25000 && k0 - k1 < 100 && gr_hit(GR_16TH * 15 / 8) == 32768 && gr_hit(GR_16TH * 15 / 8 - 1) > 32700, "ROLL    kicks an 8th apart: every burst the whole one (%d .. %d)", (int)k1, (int)k0);
    }
    bpm = was;
}
/* a soft kick between the beats (a ghost note) dents what sounds, as deep as it is loud, and is no new beat */
static void t_ghost(void)
{
    static const char BARE[] = "9...9...9...9...";
    static const char PLAIN[] = "9..19..19.1.9...";     /* the box's: four full kicks, ghosts on the 16ths 4, 8 and 11 (counted from 1); the digit is only the place, kvel sets the velocity */
    double x[2][64], l[4], dip[9];
    int k, i, v, g;
    for (k = 0; k < 7; k++) {                           /* the four factory sounds, RUN 0 / 64 / 127 */
        static const int R[3] = {0, 64, 127};
        double worst = 0, least = 99, most = 0;
        for (g = 0; g < 2; g++) {
            if (k < 4)
                ds_rig(k);
            else
                rig(R[k - 4], 40, 40, 64, 80);
            kpat = g ? PLAIN : BARE, kvel = 40;
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(16);
            for (i = 0; i < 32; i++)                    /* bars 3 and 4 */
                x[g][i] = fmax(lev((8 + i / 4.0) * BEAT, BEAT / 4), -50);   /* (the kick's own at RUN 127: empty is empty) */
        }
        for (i = 0; i < 32; i++) {
            int s = i % 16, ghost = PLAIN[s] == '1', after = PLAIN[(s + 15) % 16] == '1';
            double dd = x[0][i] - x[1][i];
            if (ghost)
                least = fmin(least, dd), most = fmax(most, dd);
            else if (!after)
                worst = fmax(worst, fabs(dd));
        }
        GATE(least > .5 && most < 6 && worst < .5, "GHOST   sound %d, ghosts of velocity 40 on 16ths 4, 8, 11: their own 16ths %.1f .. %.1f dB lower (a dent, > 0.5 and < 6), every other beat's 16ths within %.2f dB (< 0.5)", k, least, most, worst);
    }
    for (k = 0; k < 2; k++) {                           /* as deep as it is loud, and no step up to the full kick's dip at 75: the 16th of the ghost on 16th 3 of a beat (the roll's loudest) */
        static const int V[9] = {0, 20, 40, 60, 64, 68, 71, 74, 75};
        int up = 1;
        double big = 0;
        for (v = 0; v < 9; v++) {
            rig(k ? 127 : 0, 40, 40, 64, 80);
            kpat = V[v] ? "9...9.1.9...9..." : BARE, kvel = V[v];
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(8);
            dip[v] = fmax(lev(5.5 * BEAT + 400, BEAT * 3 / 16 - 400), v ? dip[0] - 18 : -99);   /* (18 dB down is empty) */
            if (v)
                up &= dip[v] < dip[v - 1] + .1, big = fmax(big, dip[v - 1] - dip[v]);
        }
        GATE(up && big < 8 && fabs(dip[7] - dip[8]) < 3, "GHOST   RUN %3d, a kick on the 7th 16th at velocity 0 20 40 60 64 68 71 74 75: %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f dB: the louder the deeper (18 dB down is empty), no jump at 75", k ? 127 : 0,
             dip[0], dip[1], dip[2], dip[3], dip[4], dip[5], dip[6], dip[7], dip[8]);
    }
    {                                                   /* the roll counts on from the full kick: after a ghost no 16th is the quieter first one; after a full one it is */
        double a[2];
        for (g = 0; g < 2; g++) {
            rig(127, 40, 40, 0, 80);
            kpat = g ? "9.9.9.9." : "9.1.9.1.", kvel = 40;
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(8);
            a[g] = lev((4 + 3 / 4.0) * BEAT, BEAT / 4) - lev((4 + 1 / 4.0) * BEAT, BEAT / 4);
        }
        GATE(a[0] > 1 && fabs(a[1]) < 1, "GHOST   RUN 127, the 16th after a ghost is a full one: %.1f dB over the first after the kick (after a full kick there %.1f)", a[0], a[1]);
    }
    {                                                   /* the kick is here: ghosts alone keep the drone shut; one closes an open drone without a click; soft from the start it is simply the kick */
        int32_t m = 0, st, ms;
        rig(0, 40, 40, 64, 80);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(8);
        kpat = "......1.", kstep = 0, kvel = 40;
        for (i = 0; i < 48; i++)
            play(.25), m = gs()->open > m ? gs()->open : m;
        GATE(m == 0 && lev(rec_n - 2 * BEAT, 2 * BEAT) > -30, "GHOST   three bars of ghosts alone: the drone stays shut (%d), no hole (%.1f dB)", (int)m, lev(rec_n - 2 * BEAT, 2 * BEAT));
        rig(127, 40, 40, 64, 80);
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(4);
        kicks = 0, play(8), m = gs()->open;
        ms = step_max((uint32_t)(5 * BEAT), rec_n);
        kpat = "1.", kvel = 40, kicks = 1, play(2);
        st = step_max(rec_n - (uint32_t)(2 * BEAT), rec_n);
        GATE(m == 32767 && gs()->open == 0 && st <= ms * 3 / 2, "GHOST   a ghost after a breakdown closes the drone (%d to %d); the largest step %d, the drone's %d", (int)m, (int)gs()->open, (int)st, (int)ms);
        rig(0, 40, 40, 64, 80);
        kpat = "1...", kvel = 50;
        go();
        midi(0x90, midi_pch[0], 33, 100);
        play(16);
        sixteenths(8 * BEAT, 8, l);
        GATE(max3(l) - l[0] >= 12, "GHOST   a kick played softly all along (velocity 50) is the kick: its 16th %.1f dB under the loudest (>= 12)", max3(l) - l[0]);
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
        if (w != 2)
            tap(40);
        play(4.45);
        trk[0].p[P_MUTE] = 1;
        a = rec_n;
        if (w == 8)
            mblk(28), now += 28 * CTL;
        else
            play(1);
        switch (w) {
        case 1: midi(0x90, 5, 45, 100), midi(0x80, 5, 45, 0); break;
        case 2: tap(43); break;
        case 3: midi(0x90, midi_pch[0], 38, 100); break;   /* (by MIDI, held) */
        case 4: midi(0xB0, midi_pch[0], 123, 0); break;
        case 5: seq_stop(); play(.25); go(); break;
        case 6: trk_all_off(&trk[0]); lchaos_reset(&trk[0]); break;
        case 7: tap(40); break;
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
    tap(40);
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
    double l[4], l2[4], op, op2, lo, hi;
    uint32_t n, d;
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
    for (r = 0; r <= 127; r += 127) {
        for (i = 0, d = 0; i < 2; i++) {
            rig(0, 60, 40, r, 80);
            band = i * 16;
            go();
            midi(0x90, midi_pch[0], 33, 100);
            play(16);
            if (!i)
                memcpy(keep_l, rec_l, sizeof keep_l);
        }
        for (n = 0; n < rec_n; n++)
            d += keep_l[n] != rec_l[n];
        GATE(d == 0, "ALIVE   ALIVE %3d: %u samples differ between a busy band and none (it reacts to the kick only)", r, d);
    }
}
static void t_speaker(void)
{
    for (int k = 1; k < 3; k++) {
        uint32_t n = (uint32_t)(8 * BEAT) / 32, i, j;
        double f, all = 0, mid = 0;
        ds_rig(k);
        go();
        midi(0x90, midi_pch[0], 33, 100);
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
/* the box's glide: CC119, then the program change of another GROUND sound, while it plays */
static uint32_t gl_scan;
static void loop_play(double beats)                     /* .. with the main loop beside it (the glide moves the fader there) */
{
    uint32_t n = (uint32_t)(beats * BEAT / CTL + .5) / 8u;
    while (n--) {
        play(8.0 * CTL / BEAT);
        fm1_ms = (uint32_t)(now * 1000.0 / FS);
        gl_scan++;
        pc_poll();
        glide_poll();
    }
}
static void t_glide(void)
{
    static const uint8_t BK[2][3] = {{2, 46, 47}, {4, 46, 47}};   /* bank, #175, #176 */
    int c, i;
    for (c = 0; c < 2; c++) {
        int32_t a[5], z[5], st, ms;
        uint32_t ch = midi_pch[0], h0, h1, k;
        double lo = 99, u, l[4];
        int mono = 1, was, moved = 0;
        ui_power_on();                                  /* (an empty patch store: bank 2 plays what is saved on a place) */
        rig(0, 0, 0, 0, 0);
        gl.on = gl.armed = 0, gl.time = 0;              /* (AUTO TIDE's TIME: 1 bar) */
        midi(0xB0, ch, 0, 0), midi(0xB0, ch, 32, BK[c][0]), midi(0xC0, ch, BK[c][1], 0), mblk(2);
        pc_poll(), mblk(4);
        rec_n = 0, now = 0;
        go();
        midi(0x90, ch, 33, 100);
        loop_play(8);
        sixteenths(4 * BEAT, 4, l), u = max3(l);
        for (i = 0; i < 5; i++)
            a[i] = gs()->ps[i] >> 8;
        k = trk[0].preset, h0 = trk[0].v[0].age;
        midi(0xB0, ch, 119, 4), midi(0xC0, ch, BK[c][2], 0);
        was = a[0];
        for (i = 0; i < 40; i++) {
            int e0;
            loop_play(.25);
            e0 = gs()->ps[0] >> 8;
            mono &= e0 >= was - 1, moved |= e0 > a[0] + 2 && e0 < a[0] + 1000, was = e0;
        }
        for (i = 0; i < 36; i++)
            lo = i % 4 ? fmin(lo, lev((8 + i / 4.0) * BEAT, BEAT / 4)) : lo;
        h1 = trk[0].v[0].age;
        for (i = 0; i < 5; i++)
            z[i] = gs()->ps[i] >> 8;
        ms = step_max(rec_n - (uint32_t)(2 * BEAT), rec_n), st = step_max((uint32_t)(4 * BEAT), rec_n);
        {
            int16_t v[EXT_P_LEN];
            int same = 1;
            memset(v, 0, sizeof v);
            ds_put(ds_get(ENGI_GROUND, 1), v, 0);
            for (i = 0; i < 5; i++)
                same &= abs(z[i] - v[P_E0 + i]) <= 1;
            GATE(k == 0 && moved && mono && same && h0 == h1 && !gl.on && lo - u > -6 && st <= ms * 3 / 2,
                 "GLIDE   #175 to #176 by CC119 and bank %d: RUN %d to %d, TONE %d to %d, DIRT %d to %d, TAIL %d to %d (HYPNO TUNNEL's own %d %d %d %d), the same voice all along, the lowest 16th %.1f dB against the loudest before; largest step %d (HYPNO TUNNEL's %d)",
                 BK[c][0], a[0], z[0], a[1], z[1], a[2], z[2], a[4], z[4], v[P_E0], v[P_E1], v[P_E2], v[P_E0 + 4], lo - u, st, ms);
        }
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
static const char *take_pat;                            /* a take's kick pattern, 0: four to the floor */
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
    if (take_pat)
        kpat = take_pat;
    wav_hdr(o, (uint32_t)((breakdown ? 12 : 8) * 4 * BEAT / CTL) * CTL);
    go();
    midi(0x90, midi_pch[0], 33, 100);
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
                if (take_pat) {                         /* (the soft ones, as loud as their velocity) */
                    double s16 = (at + n - t_on) / (BEAT / 4);
                    uint32_t q = (uint32_t)s16, b2;
                    for (b2 = 0; b2 < 4u && b2 <= q; b2++)
                        if (take_pat[(q - b2) % 16u] == '4' && (s16 - q + b2) * BEAT / 4 < FS / 2)
                            x += kick_w[(uint32_t)((s16 - q + b2) * BEAT / 4)] * 40 / 110;
                }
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
    for (k = 0; k < ds_count(ENGI_GROUND); k++)         /* four full kicks, and the same with ghosts on the 16ths 4, 8 and 11 */
        for (c = 0; c < 2; c++) {
            uint32_t j;
            snprintf(n, sizeof n, "GHOST%s_%s", c ? "S" : "S_NONE", ds_name(ENGI_GROUND, k));
            for (j = 0; n[j]; j++)
                n[j] = n[j] == ' ' ? '_' : n[j];
            take_pat = c ? "9..49..49.4.9..." : 0;
            take(dir, n, (int)k, 0, 0);
            strcat(n, "_with_kick");
            take(dir, n, (int)k, 1, 0);
        }
    take_pat = 0;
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
    t_end();
    t_mixed();
    t_hands();
    t_mute();
    t_alive();
    t_breakdown();
    t_ghost();
    t_roll();
    t_glide();
    t_speaker();
    t_morph();
    t_pitch();
    t_clicks();
    t_ears();
    printf("ground: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
