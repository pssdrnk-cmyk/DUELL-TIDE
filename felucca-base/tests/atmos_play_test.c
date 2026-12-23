/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS (eng_atmos.c, at_*.c) while it plays, on mode_test.c's rig: the firmware's DSP, its transport and its MIDI IN.
 *   build/host/atmos_play_test       (host_tests.sh "atmos", with atmos_test.c)
 *   LEVEL    every scene at middle knobs: heard, no stretch of 12 s silent, no sample near full scale; at every corner of its four knobs, KEY and BEAT with it: no sample at full scale
 *   EVENTS   a new note makes a scene answer; FREE two takes in a row are not the same
 *   KEY      at_key puts every pitch on the root, the fifth or an octave of the note at 127, nowhere else, never more than 4 semitones away, and leaves it at 0
 *   BEAT     the lines fall on the transport's 16ths (every setting, 4 bars), `togo` counts down to them; they run on at the tempo without a transport
 *   SCENES   from one scene to another while it sounds: no step larger than the two scenes make, silent in between, the new one within half a second
 *   KICK     insects fall silent at a kick they do not expect, come back, and are used to a steady one after two bars
 *   PLACE    the pan of a passing car or plane moves to both sides and back; no other engine's pan is touched
 *   TIMBRE   LFO 1's TIMBRE depth moves the scene's first knob, up and down, and no other
 *   STILL    no voice: the scene stands still and costs nothing
 *   HIGH     the top of a keyboard: SPACE (it divided by zero from note 104 up), the rain's highest drops, WIND's whistle: every pitch below the limit, the whistle in its octave
 *   TURNED   a knob turned from its slow end to its quick one: the scene does not sit out the old wait (a plane, cars, SPACE's strikes: up to half a minute)
 *   THUMP    (in BARS) the sea's thump a 16th after the crash starts without a click
 *   BARS     2 and 4 BAR lines are the song's own bars, after PLAY from anywhere and after a rest; STOP is no line; a kick in a rest is not heard at the next note; BEAT turned on: ENDLESS does not run back */
#define MODE_TEST_NO_MAIN 1
#include "mode_test.c"
static int ncheck, bad;
static void ok(const char *what, int good) { ncheck++; bad += !good; printf("  %s %s\n", good ? "ok  " : "FAIL", what); }
static atmos_t *am(void) { return (atmos_t *)ENG_MEM(0); }
static double db(double r) { return 20 * log10(r / 32768 + 1e-9); }
static double lev(uint32_t at, uint32_t n)
{
    double s = 0;
    for (uint32_t i = 0; i < n; i++)
        s += (double)rec_l[at + i] * rec_l[at + i] + (double)rec_r[at + i] * rec_r[at + i];
    return db(sqrt(s / n / 2));
}
static int peak(void)
{
    int p = 0;
    for (uint32_t i = 0; i < rec_n; i++)
        p = abs(rec_l[i]) > p ? abs(rec_l[i]) : abs(rec_r[i]) > p ? abs(rec_r[i]) : p;
    return p;
}
static int step(uint32_t from, uint32_t to)
{
    int p = 0;
    for (uint32_t i = from + 1; i < to; i++)
        p = abs(rec_l[i] - rec_l[i - 1]) > p ? abs(rec_l[i] - rec_l[i - 1]) : p;
    return p;
}
static void key(uint32_t n, int on)
{
    in_key = (uint8_t)(1u + n % 24u);
    if (on)
        trk_note_on(&trk[0], n, 100);
    else
        trk_note_off(&trk[0], n);
    in_key = 0;
}
static void rig(int scene, int a, int b, int c, int d, int k, int beat)
{
    dsp_clean(DM_STEREO);
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    mblk(1);
    song.g[G_BPM] = 125;
    host_preset(&trk[0], ENGI_ATMOS, 0);
    trk[0].p[P_E0] = (int16_t)scene;
    trk[0].p[P_E1] = (int16_t)a, trk[0].p[P_E2] = (int16_t)b, trk[0].p[P_E3] = (int16_t)c, trk[0].p[P_E4] = (int16_t)d;
    trk[0].p[P_E5] = (int16_t)k, trk[0].p[P_E6] = (int16_t)beat;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = trk[0].p[P_ATK] = 0;
    trk[0].p[P_FREEA] = 127, trk[0].p[P_TWTYPE] = TT_OFF;
    trk[0].p[P_SUS] = 127, trk[0].p[P_REL] = 20, trk[0].p[P_AMODE] = 0;
    mblk(2);
    rec_n = 0;
}
#define SEC(x) ((uint32_t)((x) * FS / CTL))
static void t_level(void)
{
    char s[160];
    for (int sc = 0; sc < AS_N; sc++) {
        double q = 0, l = -200;
        int worst = 0, silent = 0;
        rig(sc, 64, 64, 64, 64, 100, 0);
        key(48, 1);
        for (int i = 0; i < 24; i++) {                   /* 24 s, a second at a time */
            rec_n = 0;
            mblk(SEC(1));
            double x = lev(0, rec_n);
            l = x > l ? x : l;
            q = x < -75 ? q + 1 : 0;
            silent = q > silent ? (int)q : silent;
            worst = peak() > worst ? peak() : worst;
        }
        snprintf(s, sizeof s, "%-8s at middle knobs: the loudest second %.1f dB, peak %.1f dB, at most %d s silent", N_ATMOS[sc], l, db(worst), silent);
        ok(s, l > -48 && l < -8 && worst < 29000 && silent < 12);
    }
    for (int sc = 0; sc < AS_N; sc++) {
        int worst = 0, at = 0;
        for (int c = 0; c < 32; c++) {
            rig(sc, c & 1 ? 127 : 0, c & 2 ? 127 : 0, c & 4 ? 127 : 0, c & 8 ? 127 : 0, c & 16 ? 127 : 0, c % 8);
            key(c & 1 ? 36 : 72, 1);
            mblk(SEC(4));
            if (peak() > worst)
                worst = peak(), at = c;
        }
        snprintf(s, sizeof s, "%-8s at 32 corners of its knobs: the highest peak %.1f dB (corner %d)", N_ATMOS[sc], db(worst), at);
        ok(s, worst < 32000);
    }
}
static void t_key(void)
{
    atmos_t S;
    int good = 1, far = 0, same = 1;
    memset(&S, 0, sizeof S);
    for (int n = 24; n < 96; n += 5)
        for (int p = 200; p < 1900; p++) {
            int q, d;
            S.root = n * 16, S.key = 32767;
            q = at_key(&S, p);
            d = ((q - S.root) % 192 + 192) % 192;
            good &= d <= 1 || d >= 191 || abs(d - 112) <= 1;
            far = abs(q - p) > far ? abs(q - p) : far;
            S.key = 0;
            same &= at_key(&S, p) == p;
        }
    ok("KEY 127: every pitch lands on the root, the fifth or an octave", good);
    ok("KEY 127: never more than 4 semitones away", far <= 64);
    ok("KEY 0: every pitch as it is", same);
    S.rng = 12345, S.root = 48 * 16, S.key = 16384;
    far = good = 0;
    for (int i = 0; i < 4000; i++) {
        int p = 900 + i % 600, q = at_land(&S, p), d = ((q - S.root) % 192 + 192) % 192;
        good += q == p && d && d != 112;
        far += q != p && (!d || d == 112);
    }
    ok("KEY half way: of what happens half is exactly on the note, half is left alone", good > 1800 && far > 1800 && good + far > 3900);
}
static void t_beat(void)
{
    char s[160];
    for (int run = 1; run >= 0; run--)
        for (int bt = 0; bt < 8; bt++) {
            int lines = 0, on16 = 1, down = 1, was = 0;
            rig(AS_SONAR, 64, 64, 64, 64, 100, bt);
            key(48, 1);
            if (run)
                seq_start();
            mblk(4);
            for (uint32_t i = 0; i < (uint32_t)(16 * FS * 60.0 / 125 / CTL) - 2u; i++) {
                rec_n = 0;
                mblk(1);
                lines += am()->line;
                if (run && am()->line)
                    on16 &= clk_pos < 3u * CTL && !(clk_step & (AT_LINE[bt] - 1u) & 15u);
                if (bt && was > 2 && !am()->line)
                    down &= am()->togo >= was - 3 && am()->togo <= was + 1;
                was = am()->togo;
            }
            snprintf(s, sizeof s, "BEAT %s, %s: %d lines in 4 bars", N_ATBEAT[bt], run ? "transport on" : "no transport", lines);
            ok(s, on16 && down && (bt ? abs(lines - 64 / AT_LINE[bt]) <= 1 : !lines));
            if (run)
                seq_stop();
        }
}
static void t_scenes(void)
{
    int worst = 0, late = 0;
    for (int a = 0; a < AS_N; a++) {
        int b = (a + 4) % AS_N, st, m;
        rig(a, 64, 64, 64, 64, 100, 0);
        key(48, 1);
        mblk(SEC(3));
        st = step(SEC(1) * CTL, rec_n);
        trk[0].p[P_E0] = (int16_t)b;
        rec_n = 0;
        mblk(SEC(3));
        m = step(SEC(1) * CTL, rec_n);                  /* (the new scene's own largest) */
        st = st > m ? st : m;
        worst = step(0, SEC(.2) * CTL) * 100 / (st + 200) > worst ? step(0, SEC(.2) * CTL) * 100 / (st + 200) : worst;
        late += am()->sc != b || am()->fade < 32000;
    }
    char s[120];
    snprintf(s, sizeof s, "from scene to scene: the largest step is %d %% of the scenes' own", worst);
    ok(s, worst <= 130);
    ok("from scene to scene: the new one is there", !late);
}
static double kicked(int n)                              /* insects: the level in the half second after the n-th kick, a kick a beat, against before the first */
{
    double l0;
    rig(AS_BUGS, 127, 100, 0, 0, 0, 0);
    key(48, 1);
    mblk(SEC(4));
    l0 = lev(SEC(1) * CTL, SEC(3) * CTL);
    for (int i = 1; i < n; i++)
        midi(0x90, 9, 36, 110), midi(0x80, 9, 36, 0), mblk(SEC(.48));
    rec_n = 0;
    midi(0x90, 9, 36, 110), midi(0x80, 9, 36, 0);
    mblk(SEC(.4));
    return lev(SEC(.1) * CTL, SEC(.3) * CTL) - l0;
}
static void t_kick(void)
{
    char s[120];
    double a = kicked(1), b;
    snprintf(s, sizeof s, "insects: %.1f dB after a kick out of nowhere", a);
    ok(s, a < -30);
    rec_n = 0;
    mblk(SEC(3));
    b = lev(SEC(2) * CTL, SEC(1) * CTL);
    snprintf(s, sizeof s, "insects: back two seconds later (%.1f dB)", b);
    ok(s, b > -60);
    b = kicked(16);
    snprintf(s, sizeof s, "insects: used to a steady one (%.1f dB at the 16th kick)", b);
    ok(s, b > -15);
}
static void t_place(void)
{
    char s[120];
    for (int sc = AS_CITY; sc <= AS_PLANE; sc++) {
        int lo = 0, hi = 0;
        rig(sc, 90, 64, 30, 64, 100, 0);
        key(48, 1);
        for (int i = 0; i < 40; i++) {
            rec_n = 0;
            mblk(SEC(.5));
            lo = am()->pans < lo ? am()->pans : lo;
            hi = am()->pans > hi ? am()->pans : hi;
        }
        snprintf(s, sizeof s, "%s goes from side to side (%d .. %d of 16384)", N_ATMOS[sc], lo, hi);
        ok(s, lo < -3000 && hi > 3000 && lo >= -16384 && hi <= 16384);
    }
    host_preset(&trk[0], 0, 0);
    mblk(50);
    ok("another engine's pan is not touched", !atmos_pan(&trk[0]) && !atmos_pan(&trk[1]));
}
static void t_timbre(void)
{
    int lo = 99999, hi = 0, other = 0;
    rig(AS_RAIN, 64, 40, 50, 60, 100, 0);
    trk[0].p[P_LD_SHP] = 63;
    key(48, 1);
    mblk(SEC(1));
    for (int i = 0; i < 400; i++) {
        rec_n = 0;
        mblk(SEC(.01));
        lo = am()->k[0] < lo ? am()->k[0] : lo;
        hi = am()->k[0] > hi ? am()->k[0] : hi;
        other |= abs(am()->k[1] - 40 * 258) > 200 || abs(am()->k[2] - 50 * 258) > 200 || abs(am()->k[3] - 60 * 258) > 200;
    }
    char s[120];
    snprintf(s, sizeof s, "TIMBRE from LFO 1: the first knob goes %d .. %d %%, no other moves", lo * 100 / 32767, hi * 100 / 32767);
    ok(s, lo < 12000 && hi > 21000 && !other);
}
static void t_still(void)
{
    uint32_t n;
    rig(AS_SEA, 64, 64, 64, 64, 100, 0);
    key(48, 1);
    mblk(SEC(1));
    key(48, 0);
    mblk(SEC(6));
    n = am()->n;
    rec_n = 0;
    mblk(SEC(1));
    ok("no voice: the place stands still, silent", am()->n == n && !peak());
    key(50, 1);
    mblk(SEC(1));
    ok("a new note: it goes on", am()->n > n);
}
static int turned(const at_tone_t *v) { return v->k < 0 || abs(v->s) > 27000 || abs(v->c) > 27000; }      /* a tone whose step has turned over */
static void t_high(void)
{
    int wrong = 0, wrong2 = 0, wet, f[2][2];
    for (int n = 84; n < 128; n += 3) {
        rig(AS_SPACE, 127, n & 1 ? 127 : 40, 127, 0, n & 2 ? 127 : 0, 0);
        key((uint32_t)n, 1);
        for (int i = 0; i < 1378 * 9; i++) {
            rec_n = 0;
            mblk(1);
            if (i % 2756 == 2000)
                am()->hit = 1;
            for (int k = 0; k < 4; k++)
                wrong += turned(&am()->u.space.v[k].u) || turned(&am()->u.space.v[k].t);
        }
    }
    ok("SPACE, notes 84 to 127: no pitch turns over, no division by zero", !wrong);
    wrong = 0;
    rig(AS_SPACE, 0, 64, 127, 0, 127, 0);
    key(84, 1);
    mblk(2);
    uint32_t rs = 77;
    for (int i = 0; i < 1378 * 1200; i++) {              /* (the scene alone: 20 minutes) */
        if (i % 165 == 0)
            rs = rs * 1664525u + 1013904223u;
        am()->root = (72 + (int)(rs >> 24) % 20) * 16;
        am()->want = 1;
        atmos_block(&trk[0]);
        for (int k = 0; k < 4; k++)
            wrong += turned(&am()->u.space.v[k].u);
    }
    ok("SPACE, 20 minutes of a fast run up high: no tone grows out of its range", !wrong);
    rig(AS_RAIN, 127, 127, 0, 0, 127, 0);
    key(60, 1);
    for (int i = 0; i < 1378 * 10; i++) {
        rec_n = 0;
        mblk(1);
        for (int k = 0; k < (int)AT_DROPS; k++)
            wrong2 += am()->u.rain.drop[k].a && turned(&am()->u.rain.drop[k]);
    }
    ok("RAIN, SIZE 0: no drop's pitch turns over", !wrong2);
    for (int k = 0; k < 2; k++) {
        rig(AS_WIND, 100, 0, 127, 0, 127, 0);
        key(60u + 24u * (uint32_t)k, 1);
        mblk(SEC(2));
        f[k][0] = am()->u.wind.fk[0], f[k][1] = am()->u.wind.fk[1];
    }
    ok("WIND, two octaves up: the whistle on the same note of the scale", (abs(f[1][0] - 2 * f[0][0]) < 200 || abs(f[1][0] - f[0][0]) < 100) && (abs(f[1][1] - 2 * f[0][1]) < 200 || abs(f[1][1] - f[0][1]) < 100));
    rig(AS_CITY, 100, 64, 0, 127, 100, 0);
    wet = 0;
    for (int i = 0; i < 12; i++) {
        key(48, 1);
        rec_n = 0;
        mblk(SEC(.1));
    }
    for (int i = 0; i < 1378 * 3; i++) {
        rec_n = 0;
        mblk(1);
        wet = am()->u.city.wet > wet ? am()->u.city.wet : wet;
    }
    ok("CITY, four cars beside you at once in the wet: the spray stays in range", wet > 8000000 && wet <= 16000000);
}
static int near_by(int sc)
{
    int n = 0;
    for (int i = 0; i < 4; i++)
        n |= sc == AS_CITY ? am()->u.city.car[i].e > 9000 : sc == AS_SPACE ? am()->u.space.v[i].top == 4096 && am()->u.space.v[i].wait > 290 : am()->u.plane.u > 25000;
    return n;
}
static void t_turned(void)
{
    static const struct { int sc, k[4], knob, to; } T[4] = {{AS_PLANE, {64, 127, 0, 64}, 1, 10}, {AS_CITY, {100, 0, 127, 64}, 2, 20}, {AS_CITY, {0, 64, 40, 64}, 0, 127}, {AS_SPACE, {0, 64, 64, 64}, 0, 127}};
    char s[120];
    for (int c = 0; c < 4; c++) {
        double worst = 0;
        for (int r = 0; r < 4; r++) {
            uint32_t i;
            rig(T[c].sc, T[c].k[0], T[c].k[1], T[c].k[2], T[c].k[3], 100, 0);
            key(48, 1);
            mblk(SEC(5 + r * 1.7));
            trk[0].p[P_E1 + T[c].knob] = (int16_t)T[c].to;
            rec_n = 0;
            mblk(SEC(.4));
            for (i = 0; i < SEC(40) && !near_by(T[c].sc); i++)
                rec_n = 0, mblk(1);
            worst = i * (double)CTL / FS > worst ? i * (double)CTL / FS : worst;
        }
        snprintf(s, sizeof s, "%s, knob %d turned to %d: the next one after %.1f s at most", N_ATMOS[T[c].sc], T[c].knob + 1, T[c].to, worst);
        ok(s, worst < 6);
    }
}
static void t_bars(void)
{
    const double bar = 240.0 / 125;
    char s[120];
    for (int rest = 0; rest < 2; rest++)
        for (int bt = 6; bt < 8; bt++) {
            int lines = 0, right = 1;
            rig(AS_SONAR, 64, 64, 64, 64, 100, bt);
            key(48, 1);
            if (!rest)
                mblk(SEC(bar * 1.3));
            seq_start();
            for (uint32_t i = 0; i < SEC(bar * 12.5); i++) {
                uint32_t n = am()->n;
                if (rest && i == SEC(bar * 1.2))
                    key(48, 0);
                if (rest && i == SEC(bar * 3.6))
                    key(48, 1);
                rec_n = 0;
                mblk(1);
                if (am()->line && am()->n != n) {
                    double at = i / (double)SEC(bar) / (AT_LINE[bt] / 16);
                    lines++;
                    right &= fabs(at - floor(at + .5)) < .02;
                }
            }
            snprintf(s, sizeof s, "BEAT %s %s: %d lines, all on the song's bars", N_ATBEAT[bt], rest ? "after a rest in the song" : "after PLAY", lines);
            ok(s, right && lines >= (rest ? 3 : 4) - (bt == 7 && rest));
            seq_stop();
        }
    int n = 0, lo = 0;
    rig(AS_SONAR, 64, 64, 64, 64, 100, 5);
    key(48, 1);
    seq_start();
    mblk(30);
    seq_stop();
    for (int i = 0; i < 20; i++)
        mblk(1), n += am()->line;
    ok("STOP just after a line: not a second one", !n);
    rig(AS_BUGS, 127, 127, 0, 0, 0, 0);
    key(48, 1);
    mblk(SEC(3));
    key(48, 0);
    rec_n = 0;
    mblk(SEC(5));
    midi(0x90, 9, 36, 110), midi(0x80, 9, 36, 0);
    rec_n = 0;
    mblk(SEC(2));
    key(48, 1);
    mblk(4);
    ok("insects: a kick while nobody plays is not heard at the next note", !am()->u.bugs.hush);
    int jump = 0;
    rig(AS_SEA, 24, 28, 17, 124, 100, 5);
    key(48, 1);
    for (int i = 0; i < 1378 * 30; i++) {
        int b = am()->u.sea.boom, l = am()->buf[CTL - 1];
        rec_n = 0;
        mblk(1);
        if (i > 3000 && b == 1)
            jump = abs(am()->buf[0] - l) > jump ? abs(am()->buf[0] - l) : jump;
    }
    ok("SEA, far off: the thump after a crash swells in, no jump", jump < 3000);
    rig(AS_CLIMB, 100, 64, 64, 64, 100, 0);
    key(48, 1);
    mblk(SEC(5));
    uint32_t t0 = am()->u.climb.t;
    trk[0].p[P_E6] = 3;
    for (int i = 0; i < 700; i++)
        rec_n = 0, mblk(1), n = (int32_t)(am()->u.climb.t - t0), lo = n < lo ? n : lo;
    ok("ENDLESS, BEAT turned on: on from the nearest rest, no run back", lo >= -(1 << 28));
}
int main(void)
{
    t_level();
    t_key();
    t_beat();
    t_scenes();
    t_kick();
    t_place();
    t_timbre();
    t_still();
    t_high();
    t_turned();
    t_bars();
    printf("atmos_play: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
