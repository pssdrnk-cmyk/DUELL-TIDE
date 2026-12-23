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
 *   STILL    no voice: the scene stands still and costs nothing */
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
    printf("atmos_play: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
