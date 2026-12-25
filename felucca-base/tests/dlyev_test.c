/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL 0.2.14, 0.2.16: the delay's MODES (core.h G_DMODE: 0 DIGITAL, 1 PING-PONG, 2 RANDOM, 3 OCT UP; fx_bus.c dly_ev, fx.c dlyev_*). On mode_test.c's rig.
 * The scenes keep 0.2.14's names for the test's own arguments (dm 0 = the plain delay, 1 RAND, 2 OCT+, 7 a stored value past the modes; pp: the old PING switch),
 * mapped by mapm() onto the 0.2.16 mode (dm 0 + pp = PING-PONG; dm 1 / 2 = RANDOM / OCT UP) and onto dly_plain_pp (the plain delay the events cross-fade from).
 *   build/host/dlyev_test   (DUELL/host_tests.sh "dlyev")
 *   DIGITAL / PING-PONG  (and a stored value past OCT UP, and RANDOM / OCT UP in LAYER): the render is bit for bit the delay as before (hashes of the base commit
 *              02f849e, built with -DDLYEV_BASE=1; the same hashes in 0.2.16, where PING off / on became DIGITAL / PING-PONG): plain, PING-PONG, PING-PONG + modulation, LAYER, DUEL
 *   DETERMINISM  the same settings render the same twice (RAND, OCT+), RAND and OCT+ differ from DELAY and from each other; CHANCE 0 fires no event
 *   CLOCK      the first edge comes one delay time after PLAY (samples), twice that at half the tempo; TIME 1/4 doubles it
 *   CLICK      DELAY -> RAND -> OCT+ -> DELAY in jumps (also with PING-PONG on): no sample step above the plain delay's own (x 1.3 + 50)
 *   TAILS      silence after the tails (FDBK 40) in both modes: the output is 0 at the end
 *   LOUD       FDBK 120, COLR 127, MIX 127, CHANCE 100, loud chords: bounded under full scale, no wrap; a line held at full scale: two voices cross-fading (1.5 x full scale) and the
 *              MODE crossfade between opposite rails: no jump in the return, no value outside its two ends
 *              PING-PONG at FDBK 120 (its loop's end passes full scale) on such a line, plain, modulated and in the MODE crossfade: the return stays up; the same with a played chord
 *   SENDS/PANIC  SENDS OFF and STOP ALL's flush clear the voices, the generator, the line and the crossfade; the output is silent until a new note
 *   UI         the cards: DEPTH is CHANCE in the event modes, PING and RATE fade with the mode's name, SPREAD is hidden in DUEL, the page, SENDS OFF
 *   COST       instructions per sample of the whole mix, a plucked part: DELAY, PING-PONG, RAND, OCT+ (CHANCE 0 / 50 / 100) */
#define MODE_TEST_NO_MAIN 1
#define CHO_NOSKIP 1   /* 0.2.21: the plain bus leaves the chorus out of silent blocks (fx_bus.c cho_zrun); this test compares the delay paths' costs, so all of them run the chorus as they did (chorusskip_test.c proves the skip invisible) */
#include "mode_test.c"

#ifdef DLYEV_BASE
#define SET_MODE(m) ((void)0)
#define CLR_EV() ((void)0)
#else
static int t_pp;                                        /* the old PING switch of the scene running: dm 0 is PING-PONG with it */
static int mapm(int m) { return m == 0 ? (t_pp ? DMD_PING : DMD_DIGITAL) : m == 1 ? DMD_RAND : m == 2 ? DMD_OCTUP : m; }
#define SET_MODE(m) do { song.g[G_DMODE] = (int16_t)mapm(m); } while (0)
#define CLR_EV() do { dlyev_clear(); t_pp = 0; dly_plain_pp = 0; } while (0)
#endif

/* the hashes of the delay before the modes (build this file on the base commit with -DDLYEV_BASE=1 to print them) */
/* DUELL-TIDE T0: re-made with DUELL 1.1 (the delay feedback rounded to the nearest, fx_bus.c mulq15r); against 1.0: same level, spectrum and 100 ms envelope, residual -61 dB
 * (docs/JAM11_SOUND_REFERENCES.md). 1.0: plain / LAYER 0xa6ed282e79e1eb73, PING-PONG 0x66f304e16ff4684d, + DEPTH 0x2d1f57efffb7d6ea, DUEL 0x88f81196f4b235b6 */
#define H_PLAIN 0xbba23dcf5ced0c5dull /* (RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; was 0x30032ee4f5e36679) */ /* (RE-BASED 2026-11-11, b9 G1/G2 echo (fork/b9-sound d67b89d: the first repeat leaves through the loop low-pass, the loop low cut 165 -> 219 Hz); the dlyglide change moves nothing here; was 0xdd6d01c817c2f4f5) */ /* (audit E2: the loop's low cut and soft knee; re-based on purpose, was 0x84e5dd5704d59859) */ /* (audit R05 / R08: the master soft knee and the loops' dead bands closed; re-based on purpose, was 0x07c7f62034d7a649) */
#define H_PP 0x2820d421cb228584ull /* (RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; was 0xd9efc8d6ecc56e17) */ /* (RE-BASED 2026-11-11, b9 G1/G2 echo (fork/b9-sound d67b89d: the first repeat leaves through the loop low-pass, the loop low cut 165 -> 219 Hz); the dlyglide change moves nothing here; was 0x999422ff00201d7b) */ /* (audit E2: the loop's low cut and soft knee; re-based on purpose, was 0xbdb5b1ae14b39c40) */ /* (audit R05 / R08: the master soft knee and the loops' dead bands closed; re-based on purpose, was 0x35359c7d06e2cf1e) */
#define H_PPMOD 0x5d1e04834d063cdbull /* (RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; was 0x29f375905f513a8f) */ /* (RE-BASED 2026-11-11, b9 G1/G2 echo (fork/b9-sound d67b89d: the first repeat leaves through the loop low-pass, the loop low cut 165 -> 219 Hz); the dlyglide change moves nothing here; was 0xa49c4b2fbbb5965c) */ /* (audit E2: the loop's low cut and soft knee; re-based on purpose, was 0x3afa099721b9ff49) */ /* (audit R05 / R08: the master soft knee and the loops' dead bands closed; re-based on purpose, was 0x6df48582eb36fe46) */   /* (audit R07: re-made, MDEPTH 60 is about +-15 cents now, 0.46 of the old sweep; was 0xf6cf76a96437bd62ull) */
#define H_LAYER 0xbba23dcf5ced0c5dull /* (RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; was 0x30032ee4f5e36679) */ /* (RE-BASED 2026-11-11, b9 G1/G2 echo (fork/b9-sound d67b89d: the first repeat leaves through the loop low-pass, the loop low cut 165 -> 219 Hz); the dlyglide change moves nothing here; was 0xdd6d01c817c2f4f5) */ /* (audit E2: the loop's low cut and soft knee; re-based on purpose, was 0x84e5dd5704d59859) */ /* (audit R05 / R08: the master soft knee and the loops' dead bands closed; re-based on purpose, was 0x07c7f62034d7a649) */
#define H_DUEL 0x99ccc78070748eb4ull /* (RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; was 0x620fbd3c10eef068) */ /* (RE-BASED 2026-11-11, b9 G1/G2 echo (fork/b9-sound d67b89d: the first repeat leaves through the loop low-pass, the loop low cut 165 -> 219 Hz); the dlyglide change moves nothing here; was 0x7de717f16d473e78) */ /* (audit E2: the loop's low cut and soft knee; re-based on purpose, was 0x42191b43ad8558e8) */ /* (audit R05 / R08: the master soft knee and the loops' dead bands closed; re-based on purpose, was 0xa0ad17f248d529e1) */

static uint64_t hash_of(const int32_t *l, const int32_t *r, uint32_t n)
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t i = 0; i < n; i++) {
        h ^= (uint32_t)l[i];
        h *= 1099511628211ull;
        h ^= (uint32_t)r[i];
        h *= 1099511628211ull;
    }
    return h;
}
static int32_t step_of(const int32_t *x, uint32_t n)
{
    int32_t m = 0;
    for (uint32_t i = 1; i < n; i++) {
        int32_t d = x[i] - x[i - 1];
        m = (d < 0 ? -d : d) > m ? (d < 0 ? -d : d) : m;
    }
    return m;
}
static double rms_of(const int32_t *x, uint32_t a, uint32_t b)
{
    double s = 0;
    for (uint32_t i = a; i < b; i++)
        s += (double)x[i] * x[i];
    return b > a ? sqrt(s / (b - a)) : 0.0;
}

/* a plucked part (ANALOG PLUCK, every note a delay send at 127) for `sec` seconds: a note every 0.5 s, 120 ms long. dm: the mode at the start, chg[k]: the mode
 * from second k+1 on (-1: no change). dep: DEPTH / CHANCE */
static void scene(uint32_t mode, int dm, int pp, int dep, int fdbk, int chance_sec, const int *chg, uint32_t sec)
{
    uint32_t k, ms = FS / 1000u, b, nb = sec * 1000u * ms / CTL, nt = 0;
    dsp_clean(mode);
    CLR_EV();
    song.g[G_BPM] = 120;
    song.g[G_CLOCK] = 0;
    song.g[G_DTIME] = 1;                                /* 1/8: 250 ms */
    song.g[G_DFDBK] = (int16_t)fdbk;
    song.g[G_DMIX] = 127;
    song.g[G_DCOLOR] = 90;
    t_pp = pp;
    dly_plain_pp = (uint8_t)pp;
    song.g[G_PINGSPREAD] = 100;
    song.g[G_RTYPE] = 0;
    song.g[G_DMRATE] = 44;
    song.g[G_DMDEP] = (int16_t)dep;
    (void)chance_sec;
    for (k = 0; k < 2u; k++) {
        host_preset(&trk[k], eng_of("ANALOG"), 8);
        trk[k].p[P_TRIM] = 100;
        trk[k].p[P_PAN] = 0;
        trk[k].p[P_AMODE] = 0;
        trk[k].p[P_CHOR] = trk[k].p[P_REV] = 0;
        trk[k].p[P_DLY] = 127;
    }
    SET_MODE(dm);
    rec_n = 0;
    for (b = 0; b < nb; b++) {
        uint32_t t = b * CTL, sidx = t / (FS / 2u), within = t % (FS / 2u);
        if (within < CTL) {
            trk_note_on(&trk[0], sidx % 2u ? 55u : 52u, 100);
            if (mode != DM_SPLIT)
                trk_note_on(&trk[0], sidx % 2u ? 62u : 59u, 100);
            nt++;
        }
        if (within >= 120u * ms && within < 120u * ms + CTL) {
            trk_note_off(&trk[0], sidx % 2u ? 55u : 52u);
            if (mode != DM_SPLIT)
                trk_note_off(&trk[0], sidx % 2u ? 62u : 59u);
        }
        if (chg && b % (1000u * ms / CTL) == 0 && b / (1000u * ms / CTL) >= 1u && b / (1000u * ms / CTL) <= 8u) {
            int v = chg[b / (1000u * ms / CTL) - 1u];
            if (v >= 100)
                song.g[G_DMODE] = (int16_t)(v - 100);       /* (100 + a 0.2.16 mode, as it is) */
            else if (v >= 0)
                SET_MODE(v);
        }
        mblk(1);
    }
}
/* the largest second difference of a held 220 Hz sine (ANALOG, its delay send and MIX 127, FDBK 60, 1/8) from the switch of the MODE m0 to m1 on, the worst of 8 blocks in a row;
 * *own: before the switch. off: the key goes up that many blocks before it (0: held), so the repeats alone sound. gap: the read head still glides at the switch: that many
 * blocks before it the TIME is turned from t0 to 1/8, or (t0 T0_CLK) the external clock's estimate moves by the 1/4 ms a beat that 1 ms of jitter over 4 beats gives */
#define T0_CLK (-1)
static int32_t d2_of(uint32_t i, uint32_t e)
{
    int32_t m = 0, a, b;
    for (; i + 2u < e; i++) {
        a = abs(rec_l[i] - 2 * rec_l[i + 1u] + rec_l[i + 2u]);
        b = abs(rec_r[i] - 2 * rec_r[i + 1u] + rec_r[i + 2u]);
        a = b > a ? b : a;
        m = a > m ? a : m;
    }
    return m;
}
static void click_at(uint32_t dm, uint32_t p, int mode, int colr, int dep, int spread)   /* everything at rest in the multi mode dm, part p + 1 the sine */
{
    track_t *t = &trk[p];
    uint32_t i;
    dsp_clean(dm);
    CLR_EV();
    t->eng_req = t->engine = 0;
    eng_mem_claim(t);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = ENGINES[0]->edit[i].def;
    t->p[P_E0] = 3;                                     /* SINE */
    t->p[P_FREEA] = 70;
    t->p[P_AMODE] = 0;
    t->p[P_SUS] = 127;
    t->p[P_LEVEL] = 100;
    t->p[P_TRIM] = 90;
    t->p[P_CHOR] = t->p[P_REV] = 0;
    t->p[P_DLY] = 127;
    song.g[G_BPM] = 120;
    song.g[G_CLOCK] = 0;
    song.g[G_DTIME] = 1;
    song.g[G_DFDBK] = 60;
    song.g[G_DMIX] = 127;
    song.g[G_DCOLOR] = (int16_t)colr;
    song.g[G_DMDEP] = (int16_t)dep;
    song.g[G_DMRATE] = 44;
    song.g[G_PINGSPREAD] = (int16_t)spread;
    song.g[G_DMODE] = (int16_t)mode;
    dly_plain_pp = mode == DMD_PING;
    kd_sel = 0;
    kd_run = 0;
    memset(kd, 0, sizeof kd);
    rec_n = 0;
}
static void click_start(int mode, int colr, int dep, int spread) { click_at(DM_STEREO, 0, mode, colr, dep, spread); }
static int32_t mode_click(int m0, int m1, int colr, int dep, int spread, uint32_t off, int t0, uint32_t gap, int32_t *own)
{
    track_t *t = &trk[0];
    int32_t w = 0, d;
    uint32_t k, i;
    *own = 0;
    for (k = 0; k < 8u; k++) {
        click_start(m0, colr, dep, spread);
        song.g[G_CLOCK] = gap && t0 == T0_CLK;
        if (gap && t0 != T0_CLK)
            song.g[G_DTIME] = (int16_t)t0;
        mblk(2);
        trk_note_on(t, 57, 100);
        mblk(1200u + k - off);
        if (off) {
            trk_note_off(t, 57);
            mblk(off);
        }
        if (gap) {
            song.g[G_DTIME] = 1;
            midi_beat_samples = FS / 2u + 11u;          /* (from none yet: the 120 BPM of the song) */
            mblk(gap);
        }
        i = rec_n;
        song.g[G_DMODE] = (int16_t)m1;
        mblk(100);
        d = d2_of(i - 100u * CTL, i);
        *own = d > *own ? d : *own;
        d = d2_of(i - 2u, rec_n);
        w = d > w ? d : w;
    }
    song.g[G_CLOCK] = 0;
    midi_beat_samples = 0;
    return w;
}
/* the MODE m0 to m1 while the repeats of one short note sound (len blocks, after wait blocks; ends 0 hard .. 127 soft: ATTACK and RELEASE), gap .. gap + 7 blocks after its end, where the TIME
 * was turned from t0 to t1. *own: the same scenes without the change */
static int32_t note_click(int m0, int m1, int dep, uint32_t wait, uint32_t len, int ends, int t0, int t1, uint32_t gap, int32_t *own)
{
    int32_t w[2] = {0, 0}, d;
    uint32_t k, at;
    for (k = 0; k < 16u; k++) {
        click_start(m0, 70, dep, 100);
        song.g[G_DFDBK] = 40;
        song.g[G_DTIME] = (int16_t)t0;
        trk[0].p[P_ATK] = trk[0].p[P_REL] = (int16_t)ends;
        mblk(wait);
        trk_note_on(&trk[0], 57, 100);
        mblk(len);
        trk_note_off(&trk[0], 57);
        song.g[G_DTIME] = (int16_t)t1;
        mblk(gap + (k >> 1));
        at = rec_n;
        if (k & 1u)
            song.g[G_DMODE] = (int16_t)m1;
        mblk(60);
        d = d2_of(at - 2u, rec_n);
        w[k & 1u] = d > w[k & 1u] ? d : w[k & 1u];
    }
    *own = w[0];
    return w[1];
}
/* the same under the held sine while KICK DUCK (kdp %) holds the returns down: 6 to 126 blocks after a kick; the worst of four phases. *own: before the change, the kick in it */
static int32_t kick_click(int m0, int m1, int dep, int kdp, int32_t *own)
{
    int32_t w = 0, d;
    uint32_t k, at;
    *own = 0;
    for (k = 0; k < 20u; k++) {
        click_start(m0, 90, dep, 100);
        kd_sel = (uint8_t)kdp;
        mblk(2);
        trk_note_on(&trk[0], 57, 100);
        mblk(1200u + 5u * (k & 3u));
        room_kick(sc_midi[0], sc_midi[1], 127);
        mblk(6u + 30u * (k >> 2));
        at = rec_n;
        song.g[G_DMODE] = (int16_t)m1;
        mblk(60);
        d = d2_of(at - 200u * CTL, at);
        *own = d > *own ? d : *own;
        d = d2_of(at - 2u, rec_n);
        w = d > w ? d : w;
    }
    kd_sel = 0;
    kd_run = 0;
    memset(kd, 0, sizeof kd);
    return w;
}
/* the overload guard (ovl_lite: RANDOM and OCTAVE UP run as the plain delay) after the plain mode m0 ran with DEPTH dep, part p + 1's sine in STEREO or DUEL (each part its own bus).
 * w[0], w[1]: the guard comes on and goes off again in the event mode m1 (CHANCE 0); w[2], w[3]: the MODE turned from m0 to m1 while the guard is on, and back. The worst of four
 * phases of the modulation; kdp: KICK DUCK % at work as the guard comes on. *own: before all of it */
static void guard_click(uint32_t mode, uint32_t p, int m0, int m1, int dep, int kdp, int32_t w[4], int32_t *own)
{
    uint32_t k, i, at;
    int32_t d;
    for (k = 0; k < 8u; k++) {
        track_t *t = &trk[p];
        click_at(mode, p, m0, 90, dep, 100);
        mblk(2);
        trk_note_on(t, 57, 100);
        mblk(1000u + 170u * (k >> 1));
        d = d2_of(rec_n - 100u * CTL, rec_n);
        *own = d > *own ? d : *own;
        for (i = 0; i < 2u; i++) {
            if (k & 1u) {                               /* the guard is on, the MODE is turned */
                ovl_lite = 1;
                mblk(20);
                at = rec_n;
                song.g[G_DMODE] = (int16_t)(i ? m0 : m1);
            } else {                                    /* the guard comes on and goes off */
                song.g[G_DMODE] = (int16_t)m1;
                song.g[G_DMDEP] = 0;
                mblk(i ? 0u : 1200u);                   /* (long after the change of the MODE: what is heard is the guard) */
                if (kdp && !i) {
                    kd_sel = (uint8_t)kdp;
                    room_kick(sc_midi[0], sc_midi[1], 127);
                    mblk(40);
                }
                at = rec_n;
                ovl_lite = (uint8_t)!i;
            }
            mblk(600);
            d = d2_of(at - 2u, rec_n);
            w[(k & 1u) * 2u + i] = d > w[(k & 1u) * 2u + i] ? d : w[(k & 1u) * 2u + i];
        }
        ovl_lite = 0;
    }
    kd_sel = 0;
    kd_run = 0;
    memset(kd, 0, sizeof kd);
}
static double cost(uint32_t mode, int dm, int pp, int dep)
{
    uint64_t i0;
    uint32_t nb = 2u * FS / CTL;
    scene(mode, dm, pp, dep, 60, 0, 0, 1);
    i0 = instr_now();
    {
        uint32_t b;
        for (b = 0; b < nb; b++) {
            if (b % (FS / 2u / CTL) == 0) {
                trk_note_on(&trk[0], 52, 100);
                trk_note_on(&trk[0], 59, 100);
            }
            if (b % (FS / 2u / CTL) == (FS / 8u / CTL)) {
                trk_note_off(&trk[0], 52);
                trk_note_off(&trk[0], 59);
            }
            mix_block(ob, CTL);
        }
    }
    return i0 ? (double)(instr_now() - i0) / (nb * CTL) : 0;
}
static int32_t keep_l[MAXB * CTL], keep_r[MAXB * CTL];

/* 0.2.22: DUEL (dual mono: part 1 hard left on bus A, part 2 hard right on bus B), the delay's modes per bus, mono. A plucked part 1 and part 2 (every note a delay send
 * at 127; part 2 a quarter second behind), `sec` seconds, parts 1 = part 1 only, 2 = part 2 only, 3 = both. gm: the stored G_DMODE, dep: DEPTH / CHANCE, chg[k]: the mode
 * from second k+1 on (-1: none). Counts what the buses did (the blocks with an event pending on each bus) and whether the voices were ever off-centre (a pan, a gain). */
static uint32_t du_ev[2], du_centred;
static void duel_setup(int gm, int dep, int fdbk)
{
    uint32_t k;
    dsp_clean(DM_SPLIT);
    CLR_EV();
    song.g[G_BPM] = 120;
    song.g[G_CLOCK] = 0;
    song.g[G_DTIME] = 1;
    song.g[G_DFDBK] = (int16_t)fdbk;
    song.g[G_DMIX] = 127;
    song.g[G_DCOLOR] = 90;
    song.g[G_PINGSPREAD] = 100;
    song.g[G_RTYPE] = 0;
    song.g[G_DMRATE] = 44;
    song.g[G_DMDEP] = (int16_t)dep;
    for (k = 0; k < 2u; k++) {
        host_preset(&trk[k], eng_of("ANALOG"), 8);
        trk[k].p[P_TRIM] = 100;
        trk[k].p[P_PAN] = 0;
        trk[k].p[P_AMODE] = 0;
        trk[k].p[P_CHOR] = trk[k].p[P_REV] = 0;
        trk[k].p[P_DLY] = 127;
    }
    song.g[G_DMODE] = (int16_t)gm;
}
static void duel_run(int gm, int dep, int fdbk, uint32_t sec, uint32_t parts, const int *chg)
{
    uint32_t k, ms = FS / 1000u, b, nb = sec * 1000u * ms / CTL;
    duel_setup(gm, dep, fdbk);
    du_ev[0] = du_ev[1] = 0;
    du_centred = 1;
    rec_n = 0;
    for (b = 0; b < nb; b++) {
        uint32_t t = b * CTL, sidx = t / (FS / 2u), within = t % (FS / 2u), w2 = (t + FS / 4u) % (FS / 2u), s2 = (t + FS / 4u) / (FS / 2u);
        if ((parts & 1u) && within < CTL)
            trk_note_on(&trk[0], sidx % 2u ? 55u : 52u, 100);
        if ((parts & 1u) && within >= 120u * ms && within < 120u * ms + CTL)
            trk_note_off(&trk[0], sidx % 2u ? 55u : 52u);
        if ((parts & 2u) && w2 < CTL)
            trk_note_on(&trk[1], s2 % 2u ? 67u : 64u, 100);
        if ((parts & 2u) && w2 >= 120u * ms && w2 < 120u * ms + CTL)
            trk_note_off(&trk[1], s2 % 2u ? 67u : 64u);
        if (chg && b % (1000u * ms / CTL) == 0 && b / (1000u * ms / CTL) >= 1u && b / (1000u * ms / CTL) <= 8u) {
            int v = chg[b / (1000u * ms / CTL) - 1u];
            if (v >= 0)
                song.g[G_DMODE] = (int16_t)v;
        }
        mblk(1);
        du_ev[0] += dlyev.on && (dlyev.ev0 != DE_NONE || dlyev.ev1 != DE_NONE);
        du_ev[1] += dlyev_b.on && (dlyev_b.ev0 != DE_NONE || dlyev_b.ev1 != DE_NONE);
        for (k = 0; k < 2u; k++) {
            du_centred &= !dlyev.on || (dlyev.v[k].gl == 32768 && dlyev.v[k].gr == 32768 && dlyev.v[k].npan == 0);
            du_centred &= !dlyev_b.on || (dlyev_b.v[k].gl == 32768 && dlyev_b.v[k].gr == 32768 && dlyev_b.v[k].npan == 0);
        }
    }
}
#define DN (4u * 1000u * (FS / 1000u) / CTL * CTL)       /* the samples of a 4 s duel_run (rec_n) */
static int32_t d1l[DN], d1r[DN], d2l[DN], d2r[DN];
static uint32_t all_zero(const int32_t *x, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if (x[i])
            return 0;
    return 1;
}
static int32_t peak2(void) { return peak_of(rec_l, rec_n) > peak_of(rec_r, rec_n) ? peak_of(rec_l, rec_n) : peak_of(rec_r, rec_n); }
static int32_t step2(void) { return step_of(rec_l, rec_n) > step_of(rec_r, rec_n) ? step_of(rec_l, rec_n) : step_of(rec_r, rec_n); }
static double cost_duel(int gm, int dep)
{
    uint64_t i0;
    uint32_t nb = 2u * FS / CTL, b;
    duel_setup(gm, dep, 60);
    rec_n = 0;
    mblk(1);
    i0 = instr_now();
    for (b = 0; b < nb; b++) {
        if (b % (FS / 2u / CTL) == 0) {
            trk_note_on(&trk[0], 52, 100);
            trk_note_on(&trk[1], 59, 100);
        }
        if (b % (FS / 2u / CTL) == (FS / 8u / CTL)) {
            trk_note_off(&trk[0], 52);
            trk_note_off(&trk[1], 59);
        }
        mix_block(ob, CTL);
    }
    return i0 ? (double)(instr_now() - i0) / (nb * CTL) : 0;
}

int main(void)
{
    uint32_t n;
    int32_t plain_step;
    uint64_t hp, hpp, hppm, hl, hd;
    double rms_plain, rms_r0;
    scene(DM_STEREO, 0, 0, 0, 60, 0, 0, 3);
    n = rec_n;
    hp = hash_of(rec_l, rec_r, n);
    plain_step = step_of(rec_l, n);
    rms_plain = rms_of(rec_l, 0, n);
    memcpy(keep_l, rec_l, sizeof(int32_t) * n);
    memcpy(keep_r, rec_r, sizeof(int32_t) * n);
    scene(DM_STEREO, 0, 1, 0, 60, 0, 0, 3);
    hpp = hash_of(rec_l, rec_r, rec_n);
    scene(DM_STEREO, 0, 1, 60, 60, 0, 0, 3);
    hppm = hash_of(rec_l, rec_r, rec_n);
    scene(DM_LAYER, 0, 0, 0, 60, 0, 0, 3);
    hl = hash_of(rec_l, rec_r, rec_n);
    scene(DM_SPLIT, 0, 0, 0, 60, 0, 0, 3);
    hd = hash_of(rec_l, rec_r, rec_n);
    printf("dlyev: base hashes: plain %016llx, PING-PONG %016llx, PING-PONG + DEPTH 60 %016llx, LAYER %016llx, DUEL %016llx\n", (unsigned long long)hp,
           (unsigned long long)hpp, (unsigned long long)hppm, (unsigned long long)hl, (unsigned long long)hd);
#ifdef DLYEV_BASE
    printf("dlyev: BASE cost: plain %.1f, PING-PONG %.1f\n", cost(DM_STEREO, 0, 0, 0), cost(DM_STEREO, 0, 1, 0));
    return 0;
#endif
#ifndef DLYEV_BASE
    expect("DELAY: plain, PING-PONG, PING-PONG + modulation, LAYER, DUEL are bit for bit the delay before the modes (the base commit's hashes)",
           hp == H_PLAIN && hpp == H_PP && hppm == H_PPMOD && hl == H_LAYER && hd == H_DUEL);
    scene(DM_STEREO, 0, 0, 100, 60, 0, 0, 3);
    scene(DM_STEREO, 7, 0, 0, 60, 0, 0, 3);
    expect("DELAY: a stored mode past OCT+ (7) plays as DELAY, bit for bit", hash_of(rec_l, rec_r, rec_n) == hp);
    scene(DM_SPLIT, 0, 1, 0, 60, 0, 0, 3);
    expect("DUEL: PING stored: the plain delay of DUEL, bit for bit (0.2.22: a ping-pong needs two sides, in mono it is the plain delay)", hash_of(rec_l, rec_r, rec_n) == hd);
    scene(DM_SPLIT, 0, 1, 60, 60, 0, 0, 3);
    {
        uint64_t a = hash_of(rec_l, rec_r, rec_n);
        scene(DM_SPLIT, 0, 0, 60, 60, 0, 0, 3);
        expect("DUEL: PING stored, DEPTH 60: DIGI with DEPTH 60 (the modulation), bit for bit; the right channel is silence",
               a == hash_of(rec_l, rec_r, rec_n) && peak_of(rec_r, rec_n) == 0);
    }
    scene(DM_SPLIT, 7, 0, 0, 60, 0, 0, 3);
    expect("DUEL: a stored mode past OCT+ (7) plays as the plain delay, bit for bit", hash_of(rec_l, rec_r, rec_n) == hd);

    /* determinism and difference */
    {
        uint64_t a, b, c, d;
        double rl_r;
        scene(DM_STEREO, 1, 0, 50, 60, 0, 0, 4);
        a = hash_of(rec_l, rec_r, rec_n);
        memcpy(keep_l, rec_l, sizeof(int32_t) * rec_n);
        scene(DM_STEREO, 1, 0, 50, 60, 0, 0, 4);
        b = hash_of(rec_l, rec_r, rec_n);
        expect("RAND: the same settings render the same twice (deterministic generator)", a == b);
        scene(DM_STEREO, 2, 0, 50, 60, 0, 0, 4);
        c = hash_of(rec_l, rec_r, rec_n);
        scene(DM_STEREO, 2, 0, 50, 60, 0, 0, 4);
        d = hash_of(rec_l, rec_r, rec_n);
        expect("OCT+: the same settings render the same twice", c == d);
        scene(DM_STEREO, 0, 0, 0, 60, 0, 0, 4);
        expect("RAND and OCT+ differ from DELAY and from each other", a != hash_of(rec_l, rec_r, rec_n) && c != hash_of(rec_l, rec_r, rec_n) && a != c);
        scene(DM_STEREO, 1, 0, 0, 60, 0, 0, 4);
        rms_r0 = rms_of(rec_l, 0, rec_n);
        scene(DM_STEREO, 0, 0, 0, 60, 0, 0, 4);
        rl_r = rms_of(rec_l, 0, rec_n);
        printf("dlyev: CHANCE 0 RAND rms %.0f against DELAY %.0f\n", rms_r0, rl_r);
        expect("RAND CHANCE 0 (no event): the level is the plain delay's within 1 dB (the plain voice; the right channel 10 ms behind)",
               rms_r0 > 0.0 && fabs(20.0 * log10(rms_r0 / rl_r)) < 1.0);
        scene(DM_STEREO, 1, 0, 100, 60, 0, 0, 4);
        expect("RAND CHANCE 100: bounded, the level within 4 dB of the plain delay's", peak_of(rec_l, rec_n) < 32767 && fabs(20.0 * log10(rms_of(rec_l, 0, rec_n) / rl_r)) < 4.0);
        scene(DM_STEREO, 1, 0, 0, 60, 0, 0, 4);
        {
            double d0 = 0;
            for (uint32_t i = 0; i < rec_n; i++)
                d0 = fabs((double)rec_l[i] - rec_r[i]) > d0 ? fabs((double)rec_l[i] - rec_r[i]) : d0;
            expect("RAND: the image is stereo (Haas: left and right differ)", d0 > 300.0);
        }
        song.g[G_PINGSPREAD] = 0;
        scene(DM_STEREO, 1, 0, 70, 60, 0, 0, 3);
        song.g[G_PINGSPREAD] = 0;
        {
            /* scene() sets SPREAD 100; set 0 and render again by hand */
            uint32_t b2, nb = 3u * FS / CTL;
            double d0 = 0;
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 60; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 90; song.g[G_PINGSPREAD] = 0;
            song.g[G_DMDEP] = 70; SET_MODE(1);
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 127; trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0; trk[0].p[P_TRIM] = 100;
            rec_n = 0;
            for (b2 = 0; b2 < nb; b2++) {
                if (b2 % (FS / 2u / CTL) == 0) trk_note_on(&trk[0], 52, 100);
                if (b2 % (FS / 2u / CTL) == FS / 8u / CTL) trk_note_off(&trk[0], 52);
                mblk(1);
            }
            for (uint32_t i = 0; i < rec_n; i++)
                d0 = fabs((double)rec_l[i] - rec_r[i]) > d0 ? fabs((double)rec_l[i] - rec_r[i]) : d0;
            expect("RAND, SPREAD 0: left and right equal (the side is SPREAD's)", d0 == 0.0 && peak_of(rec_l, rec_n) > 1000);
        }
    }

    /* the clock: the first edge, counted from PLAY */
    {
        uint32_t first[4], c;
        for (c = 0; c < 4u; c++) {
            uint32_t b;
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = c == 1u ? 60 : 120;
            song.g[G_CLOCK] = 0;
            song.g[G_DTIME] = c == 2u ? 0 : c == 3u ? 2 : 1;      /* 1/8, 1/4, 1/16 */
            song.g[G_DMDEP] = 100;
            SET_MODE(1);
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 0;
            mblk(37u);                                           /* (some blocks before PLAY: the clock runs free) */
            dlyev_start();
            first[c] = 0;
            for (b = 0; b < 8u * FS / CTL; b++) {
                mblk(1);
                if (!first[c] && (dlyev.ev1 != 4u || dlyev.ev0 != 4u))
                    first[c] = b + 1u;
            }
        }
        printf("dlyev: first edge after PLAY, blocks of %d samples: 1/8 at 120 BPM %u, 1/8 at 60 %u, 1/4 at 120 %u, 1/16 at 120 %u\n", (int)CTL, first[0], first[1],
               first[2], first[3]);
        /* 1/8 at 120 BPM = 11025 samples = 172.3 blocks; the edge's event is seen in the block after the edge */
        expect("CLOCK: the first edge is one delay time after PLAY (1/8 at 120 BPM: 11025 samples)", first[0] >= 11025u / CTL && first[0] <= 11025u / CTL + 3u);
        expect("CLOCK: half the tempo, twice the time (1/8 at 60 BPM)", first[1] >= 22050u / CTL && first[1] <= 22050u / CTL + 3u);
        expect("CLOCK: TIME 1/4 doubles it, 1/16 halves it", first[2] >= 22050u / CTL && first[2] <= 22050u / CTL + 3u && first[3] >= 5512u / CTL && first[3] <= 5512u / CTL + 3u);
    }

    /* what the events do: a sine burst straight into the delay bus (fx_buses), no parts */
    {
        static int32_t in[CTL], zero[CTL], wl[96000];
        uint32_t t, k, cnt[2] = {0, 0}, b;
        uint32_t ev[4] = {0, 0, 0, 0}, nev = 0, ups = 0, panok = 1;
        int32_t pmax = 0;
        for (k = 0; k < 2u; k++) {                                /* 0: RAND with CHANCE 0 (the plain echo), 1: OCT+ CHANCE 100 */
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_CLOCK] = 0; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 0; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 127;
            song.g[G_PINGSPREAD] = 100; song.g[G_RTYPE] = 0; song.g[G_RLOCUT] = 0; song.g[G_DMRATE] = 44;
            song.g[G_DMDEP] = k ? 100 : 0;
            SET_MODE(k ? 2 : 1);
            memset(zero, 0, sizeof zero);
            fx_buses(zero, zero, zero, wet, CTL);                 /* (the start: x ramps, the voices) */
            dlyev_start();
            for (t = 0; t < 30000u; t += CTL) {
                for (b = 0; b < CTL; b++)
                    in[b] = t + b < 13230u ? (int32_t)(12000.0 * sin(6.283185307 * 220.5 * (double)(t + b) / 44100.0)) : 0;
                for (b = 0; b < CTL; b++) wet[b] = 0;
                fx_buses(zero, in, zero, wet, CTL);
                for (b = 0; b < CTL; b++)
                    wl[t + b] = wet[b] + dly_sd[b];
            }
            for (t = 17500u + 1; t < 22000u; t++)
                cnt[k] += (wl[t] < 0) != (wl[t - 1] < 0);
        }
        printf("dlyev: a 220.5 Hz burst: zero crossings in samples 17500..22000: plain echo %u, OCT+ %u\n", cnt[0], cnt[1]);
        expect("EVENTS OCT+: the repeat is an octave up (twice the zero crossings of the plain echo)", cnt[0] > 30 && cnt[1] > 3u * cnt[0] / 2u && cnt[1] < 5u * cnt[0] / 2u);
        CLR_EV();
        dlyev.rng = 0x2545F491u;
        for (k = 0; k < 4000u; k++) {                           /* the draws: RAND, CHANCE 50 % (thr 16384): about half, the four events evenly */
            dlyev.md = 0;
            dlyev.ev1 = 4;
            dlyev_edge(1, 16384, 0, 0, 0, DLY_LEN);
            if (dlyev.ev1 != 4) {
                nev++;
                ev[dlyev.ev1 & 3u]++;
            }
        }
        expect("EVENTS RAND: CHANCE 50 fires on about half the edges, the four events evenly (RETRIG, REVERSE, UP, DOWN)",
               nev > 1800u && nev < 2200u && ev[0] > 400u && ev[1] > 400u && ev[2] > 400u && ev[3] > 400u && ev[0] + ev[1] + ev[2] + ev[3] == nev);
        for (k = 0; k < 4000u; k++) {                           /* OCT+: always UP, the pan inside +-0.6 */
            dlyev_edge(2, 32767, 0, 0, 0, DLY_LEN);
            ups += dlyev.ev1 == 2;
            pmax = dlyev.v[dlyev.cur].npan > pmax ? dlyev.v[dlyev.cur].npan : -dlyev.v[dlyev.cur].npan > pmax ? -dlyev.v[dlyev.cur].npan : pmax;
            panok &= dlyev.v[dlyev.cur].npan >= -19661 && dlyev.v[dlyev.cur].npan <= 19661;
        }
        printf("dlyev: OCT+, CHANCE 100: %u of 4000 edges up, largest pan %d of 32768\n", ups, pmax);
        expect("EVENTS OCT+: CHANCE 100 is an octave up on every edge, the pan inside +-0.6 and spread over it", ups == 4000u && panok && pmax > 18000);
        CLR_EV();
        for (k = 0; k < 4000u; k++)
            dlyev_edge(1, 0, 0, 0, 0, DLY_LEN);
        expect("EVENTS: CHANCE 0 never fires", dlyev.ev1 == 4 && dlyev.ev0 == 4);
    }

    /* the voices on a ramp in the line (value = position): each event's direction and speed */
    {
        const uint32_t W = 40000u, DL = 3000u, PER = 3000u;
        uint32_t ev, ok_all = 1, k;
        int32_t first[5], step_sum[5];
        for (ev = 0; ev < 5u; ev++) {
            dlyev_v_t v;
            int32_t c, l, r, prev = 0, sum = 0;
            for (k = 0; k < 65536u; k++) dly_buf[k] = (int16_t)((int32_t)k - 32768);
            memset(&v, 0, sizeof v);
            v.nev = (uint8_t)ev;
            dlyev_in(&v, W << 16, DL << 16, PER, DLY_LEN);
            for (k = 0; k < 1100u; k++) {                     /* (the fade-in, then 76 samples at full level) */
                c = l = r = 0;
                dlyev_read(&v, W << 16, DL << 16, &c, &l, &r, DLY_LEN - 1u, 0);
                if (k >= 1030u) {
                    if (k > 1030u) sum += c - prev;
                    else first[ev] = c;
                    prev = c;
                }
            }
            step_sum[ev] = sum;
            ok_all &= !v.fin;
        }
        printf("dlyev: voices on a ramp: read after the fade (RETRIG %d, REVERSE %d, UP %d, DOWN %d, NONE %d); change over 69 samples: %d %d %d %d %d\n", first[0], first[1], first[2],
               first[3], first[4], step_sum[0], step_sum[1], step_sum[2], step_sum[3], step_sum[4]);
        expect("VOICES: NONE reads one delay time back and stands still on the line; RETRIG 1 1/8 of it back", ok_all && step_sum[4] == 0 && first[4] == (int32_t)(W - DL) - 32768 && step_sum[0] == 0 &&
               first[0] == (int32_t)(W - DL - DL / 8u) - 32768);
        expect("VOICES: REVERSE runs backwards one sample a sample, UP two forwards (an octave up), DOWN half (an octave down)",
               step_sum[1] == -69 && step_sum[2] == 138 && step_sum[3] >= 33 && step_sum[3] <= 36);
    }

    /* no click switching */
    {
        static const int chg[8] = {1, 2, 0, 1, 0, 2, 0, -1};
        int32_t st_plain, st_r, st_o, st_sw, st_swp, st_plainp, st_rp, st_op, base, basep;
        double pk;
        scene(DM_STEREO, 0, 0, 40, 60, 0, 0, 9);
        st_plain = step_of(rec_l, rec_n);
        scene(DM_STEREO, 1, 0, 40, 60, 0, 0, 9);
        st_r = step_of(rec_l, rec_n);
        scene(DM_STEREO, 2, 0, 40, 60, 0, 0, 9);
        st_o = step_of(rec_l, rec_n);
        base = st_plain > st_r ? st_plain : st_r;
        base = base > st_o ? base : st_o;                   /* (the events' own steps: an octave up has twice the slope of the attack it repeats) */
        scene(DM_STEREO, 0, 0, 40, 60, 0, chg, 9);
        st_sw = step_of(rec_l, rec_n);
        pk = peak_of(rec_l, rec_n);
        scene(DM_STEREO, 0, 1, 40, 60, 0, 0, 9);
        st_plainp = step_of(rec_l, rec_n);
        scene(DM_STEREO, 1, 1, 40, 60, 0, 0, 9);
        st_rp = step_of(rec_l, rec_n);
        scene(DM_STEREO, 2, 1, 40, 60, 0, 0, 9);
        st_op = step_of(rec_l, rec_n);
        basep = st_plainp > st_rp ? st_plainp : st_rp;
        basep = basep > st_op ? basep : st_op;
        scene(DM_STEREO, 0, 1, 40, 60, 0, chg, 9);
        st_swp = step_of(rec_l, rec_n);
        printf("dlyev: switching DELAY/RAND/OCT+ in jumps (CHANCE 40): largest step %d (steady: DELAY %d, RAND %d, OCT+ %d); PING-PONG on: %d (steady %d, %d, %d)\n", st_sw,
               st_plain, st_r, st_o, st_swp, st_plainp, st_rp, st_op);
        expect("CLICK: modes switched in jumps, no click (largest step under 1.3 x the largest steady mode's + 50)", st_sw < 13 * base / 10 + 50 && pk < 32767);
        expect("CLICK: the same with PING-PONG on (the crossfade runs the ping-pong's return)", st_swp < 13 * basep / 10 + 50);
        {                                                   /* 0.2.16: DIGITAL <-> PING-PONG is a mode switch now (was the PING switch): the same smoothness as before, and all four modes in every order */
            static const int chg2[8] = {101, 100, 101, 100, 101, 100, 101, -1};
            static const int chg3[8] = {103, 101, 102, 100, 103, 100, 101, -1};
            int32_t st_tg, st_all, bt = st_plain > st_plainp ? st_plain : st_plainp;
            scene(DM_STEREO, 0, 0, 0, 60, 0, chg2, 9);
            st_tg = step_of(rec_l, rec_n);
            scene(DM_STEREO, 0, 0, 40, 60, 0, chg3, 9);
            st_all = step_of(rec_l, rec_n);
            printf("dlyev: DIGITAL <-> PING-PONG in jumps: largest step %d (steady: DIGITAL %d, PING-PONG %d); all four modes in jumps: %d (base %d)\n", st_tg, st_plain, st_plainp, st_all, base > basep ? base : basep);
            expect("CLICK: DIGITAL <-> PING-PONG switched in jumps, no click (under 1.3 x the steady steps + 50: the old PING switch's smoothness)", st_tg < 13 * bt / 10 + 50);
            expect("CLICK: DIGITAL, PING-PONG, RANDOM, OCT UP in any order, no click", st_all < 13 * (base > basep ? base : basep) / 10 + 50);
        }
        {                                                   /* the same under a steady tone, where the plucks' own steps hide nothing: the old delay fades to the new one while the delay sounds */
            static const struct { const char *nm; int m0, m1, colr, dep, spread; uint32_t off; int t0; uint32_t gap; } M[] = {
                {"DIGITAL to PING-PONG", DMD_DIGITAL, DMD_PING, 90, 0, 100, 0},
                {"PING-PONG to DIGITAL", DMD_PING, DMD_DIGITAL, 90, 0, 100, 0},
                {"DIGITAL to PING-PONG, COLR 0", DMD_DIGITAL, DMD_PING, 0, 0, 100, 0},
                {"PING-PONG to DIGITAL, COLR 0", DMD_PING, DMD_DIGITAL, 0, 0, 100, 0},
                {"DIGITAL to PING-PONG, DEPTH 100", DMD_DIGITAL, DMD_PING, 90, 100, 100, 0},
                {"PING-PONG to DIGITAL, DEPTH 100", DMD_PING, DMD_DIGITAL, 90, 100, 100, 0},
                {"DIGITAL to PING-PONG, SPREAD 30, DEPTH 60", DMD_DIGITAL, DMD_PING, 90, 60, 30, 0},
                {"DIGITAL to PING-PONG, the key up", DMD_DIGITAL, DMD_PING, 90, 0, 100, 60},
                {"PING-PONG to DIGITAL, the key up", DMD_PING, DMD_DIGITAL, 90, 0, 100, 60},
                {"DIGITAL to RANDOM, COLR and CHANCE 0", DMD_DIGITAL, DMD_RAND, 0, 0, 100, 0},
                {"RANDOM to DIGITAL, COLR and CHANCE 0", DMD_RAND, DMD_DIGITAL, 0, 0, 100, 0},
                {"DIGITAL to PING-PONG, 200 blocks after TIME 1/4 to 1/8", DMD_DIGITAL, DMD_PING, 90, 0, 100, 0, 0, 200},
                {"DIGITAL to PING-PONG, 700 blocks after TIME 1/4 to 1/8", DMD_DIGITAL, DMD_PING, 90, 0, 100, 0, 0, 700},
                {"DIGITAL to PING-PONG, 1400 blocks after TIME 1/4 to 1/8", DMD_DIGITAL, DMD_PING, 90, 0, 100, 0, 0, 1400},
                {"PING-PONG to DIGITAL, 200 blocks after TIME 1/16 to 1/8", DMD_PING, DMD_DIGITAL, 90, 0, 100, 0, 2, 200},
                {"PING-PONG to DIGITAL, 700 blocks after TIME 1/4 to 1/8", DMD_PING, DMD_DIGITAL, 90, 0, 100, 0, 0, 700},
                {"PING-PONG to DIGITAL, 1000 blocks after TIME 1/16 to 1/8", DMD_PING, DMD_DIGITAL, 90, 0, 100, 0, 2, 1000},
                {"DIGITAL to PING-PONG, DEPTH 20, 1000 blocks after TIME 1/4 to 1/8", DMD_DIGITAL, DMD_PING, 90, 20, 100, 0, 0, 1000},
                {"PING-PONG to DIGITAL, DEPTH 20, 700 blocks after TIME 1/16 to 1/8", DMD_PING, DMD_DIGITAL, 90, 20, 100, 0, 2, 700},
                {"DIGITAL to RANDOM, CHANCE 0, 700 blocks after TIME 1/4 to 1/8", DMD_DIGITAL, DMD_RAND, 90, 0, 100, 0, 0, 700},
                {"DIGITAL to PING-PONG, 60 blocks after an external clock's tempo moved", DMD_DIGITAL, DMD_PING, 90, 0, 100, 0, T0_CLK, 60},
                {"PING-PONG to DIGITAL, 60 blocks after an external clock's tempo moved", DMD_PING, DMD_DIGITAL, 90, 0, 100, 0, T0_CLK, 60},
            };
            uint32_t k;
            for (k = 0; k < sizeof M / sizeof M[0]; k++) {
                int32_t own, d = mode_click(M[k].m0, M[k].m1, M[k].colr, M[k].dep, M[k].spread, M[k].off, M[k].t0, M[k].gap, &own);
                char w[160];
                snprintf(w, sizeof w, "CLICK: %s, a sine: second difference %d (its own %d), at most 80", M[k].nm, (int)d, (int)own);
                expect(w, d <= 80 && own > 1 && own < 60);
            }
            {                                               /* one short note: its repeat sounds where the plain path reads, not at the TIME (a slide on its way, the modulation's 203 samples) */
                static const struct { const char *nm; int m0, m1, dep; uint32_t wait, len; int ends, t0, t1; uint32_t gap; } N[] = {
                    {"PING-PONG to DIGITAL, 300 blocks after a short note's end and TIME 1/8 to 1/4", DMD_PING, DMD_DIGITAL, 0, 300, 200, 60, 1, 0, 300},
                    {"the same with DEPTH 20", DMD_PING, DMD_DIGITAL, 20, 300, 200, 60, 1, 0, 300},
                    {"PING-PONG to DIGITAL, DEPTH 100, a short note's first repeat about to end", DMD_PING, DMD_DIGITAL, 100, 1500, 60, 0, 1, 1, 344},
                    {"PING-PONG to DIGITAL, DEPTH 100, a short note's first repeat just come", DMD_PING, DMD_DIGITAL, 100, 2900, 60, 0, 1, 1, 280},
                };
                for (k = 0; k < sizeof N / sizeof N[0]; k++) {
                    int32_t own, d = note_click(N[k].m0, N[k].m1, N[k].dep, N[k].wait, N[k].len, N[k].ends, N[k].t0, N[k].t1, N[k].gap, &own);
                    char w[200];
                    snprintf(w, sizeof w, "CLICK: %s: second difference %d (without the change %d)", N[k].nm, (int)d, (int)own);
                    expect(w, d <= own + 60);
                }
            }
            for (k = 0; k < 8u; k++) {                      /* KICK DUCK takes its share out of the modulation's side in the fade too */
                static const int KD[2] = {65, 100}, DP[2] = {20, 100};
                int32_t own, d = kick_click(k & 1u ? DMD_PING : DMD_DIGITAL, k & 1u ? DMD_DIGITAL : DMD_PING, DP[(k >> 1) & 1u], KD[k >> 2], &own);
                char w[160];
                snprintf(w, sizeof w, "CLICK: %s, DEPTH %d, after a kick with KICK DUCK %d: second difference %d (its own %d), at most 80", k & 1u ? "PING-PONG to DIGITAL" : "DIGITAL to PING-PONG",
                         DP[(k >> 1) & 1u], KD[k >> 2], (int)d, (int)own);
                expect(w, d <= 80 && own > 1 && own < 60);
            }
            for (k = 0; k < 14u; k++) {                     /* the overload guard while the modulation of the plain delay before stands off its place */
                static const char *const PN[3] = {"STEREO", "DUEL, part 1", "DUEL, part 2"};
                static const int DP[3] = {20, 60, 100};
                uint32_t pl = k < 12u ? k >> 2 : 0, j;
                int32_t own = 0, g[4] = {0, 0, 0, 0};
                char w[260];
                for (j = 0; j < 3u; j++)
                    guard_click(pl ? DM_SPLIT : DM_STEREO, pl == 2u, k & 1u ? DMD_PING : DMD_DIGITAL, k & 2u ? DMD_OCTUP : DMD_RAND, DP[j], k < 12u ? 0 : 100, g, &own);
                snprintf(w, sizeof w, "CLICK: %s, %s with DEPTH 20 to 100, %s%s: the overload guard on %d, off %d, the MODE turned under it %d, back %d (its own %d), at most 80", PN[pl],
                         k & 1u ? "PING-PONG" : "DIGITAL", k & 2u ? "OCTAVE UP" : "RANDOM", k < 12u ? "" : ", KICK DUCK 100", (int)g[0], (int)g[1], (int)g[2], (int)g[3], (int)own);
                expect(w, g[0] <= 80 && g[1] <= 80 && g[2] <= 80 && g[3] <= 80 && own > 1 && own < 60);
            }
            /* a delay at rest (a load) takes the other mode at once: the first block runs it, no fade */
            for (k = 0; k < 2u; k++) {
                dsp_clean(DM_STEREO);
                CLR_EV();
                song.g[G_DMODE] = k ? DMD_DIGITAL : DMD_PING;
                dly_plain_pp = (uint8_t)k;
                mblk(1);
                expect(k ? "LOAD: PING-PONG to DIGITAL with the delay at rest: at once" : "LOAD: DIGITAL to PING-PONG with the delay at rest: at once", dly_plain_pp == !k && !dlyev.x);
            }
        }
    }

    /* tails and loud input */
    {
        uint32_t m;
        for (m = 1; m <= 2u; m++) {
            uint32_t b, nb = 14u * FS / CTL;
            int32_t pk_end;
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 40; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 90; song.g[G_DMDEP] = 100;
            song.g[G_PINGSPREAD] = 100; song.g[G_RTYPE] = 0;
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 127; trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0; trk[0].p[P_TRIM] = 100;
            SET_MODE(m);
            rec_n = 0;
            for (b = 0; b < nb; b++) {
                if (b == 0) { trk_note_on(&trk[0], 52, 100); trk_note_on(&trk[0], 59, 100); }
                if (b == (FS / 8u) / CTL) { trk_note_off(&trk[0], 52); trk_note_off(&trk[0], 59); }
                mblk(1);
            }
            pk_end = peak_of(rec_l + rec_n - FS, FS) > peak_of(rec_r + rec_n - FS, FS) ? peak_of(rec_l + rec_n - FS, FS) : peak_of(rec_r + rec_n - FS, FS);
            printf("dlyev: mode %u, CHANCE 100, FDBK 40: peak %d, the last second's peak %d\n", m, (int)peak_of(rec_l, rec_n), (int)pk_end);
            expect(m == 1u ? "TAILS RAND: after a note and the tails (14 s, FDBK 40, CHANCE 100) the last second is silent" : "TAILS OCT+: the same", pk_end == 0);
        }
        for (m = 0; m <= 2u; m++) {
            uint32_t b, nb = 6u * FS / CTL, ov = 0;
            int32_t pk = 0;
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = m == 2u ? 2 : 1; song.g[G_DFDBK] = 120; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 127; song.g[G_DMDEP] = m ? 100 : 0;
            song.g[G_PINGSPREAD] = 100; song.g[G_RTYPE] = 0;
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 127; trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0; trk[0].p[P_TRIM] = 127;
            SET_MODE(m);
            rec_n = 0;
            for (b = 0; b < nb; b++) {
                if (b % (FS / 4u / CTL) == 0) { trk_note_on(&trk[0], 40, 127); trk_note_on(&trk[0], 47, 127); trk_note_on(&trk[0], 52, 127); }
                if (b % (FS / 4u / CTL) == (FS / 16u) / CTL) { trk_note_off(&trk[0], 40); trk_note_off(&trk[0], 47); trk_note_off(&trk[0], 52); }
                mblk(1);
            }
            pk = peak_of(rec_l, rec_n) > peak_of(rec_r, rec_n) ? peak_of(rec_l, rec_n) : peak_of(rec_r, rec_n);
            for (uint32_t i = 0; i < 65536u; i++)
                ov += dly_buf[i] == 32767 || dly_buf[i] == -32768;
            printf("dlyev: LOUD mode %u: FDBK 120, COLR 127, MIX 127, loud chords every 0.25 s: peak %d, line samples at the rail %u\n", m, (int)pk, ov);
            expect("LOUD: bounded under full scale (the master's limiter holds), the loop does not wrap", pk < 32767 && pk > 1000);
        }
        for (m = 0; m < 4u; m++) {                           /* the line held at full scale; from 2 on the MODE crossfade is held near its events' end, the plain tap on the other rail */
            uint32_t b, i, fades = 0;
            int32_t last = 0, st = 0, lo = 0, hi = 0;
            char what[200];
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 60; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 127; song.g[G_DMDEP] = 100;
            song.g[G_PINGSPREAD] = 0; song.g[G_RTYPE] = 0;
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 127; trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0; trk[0].p[P_TRIM] = 100;
            SET_MODE(1 + (m & 1u));
            trk_note_on(&trk[0], 52, 100);
            for (b = 0; b < 4u * FS / CTL; b++) {
                uint32_t dlo = fx.dly_w - delay_samples();
                for (i = 0; i < 65536u; i++)
                    dly_buf[i] = 32767;
                if (m > 1u) {
                    for (i = 0; i < 2u * CTL; i++)
                        dly_buf[(dlo + i) & 65535u] = -32768;
                    if (dlyev.on)
                        dlyev.x = 30000;
                }
                mix_block(ob, CTL);
                for (i = 0; i < CTL && b > FS / 4u / CTL; i++) {
                    st = last && abs(dly_ret[i] - last) > st ? abs(dly_ret[i] - last) : st;
                    last = dly_ret[i];
                    lo = last < lo ? last : lo;
                    hi = last > hi ? last : hi;
                }
                fades += dlyev.v[0].act && dlyev.v[1].act;
            }
            if (m < 2u)
                snprintf(what, sizeof what, "LOUD: %s, the line at full scale: the return %d .. %d, its largest step %d (limit 20000)", m ? "OCT+" : "RAND", lo, hi, st);
            else                                             /* (the plain tap alone returns -65534, two voices 98302 at the most) */
                snprintf(what, sizeof what, "LOUD: %s in the MODE crossfade, the plain tap on the other rail: the return %d .. %d (-65536 .. 98304)", m & 1u ? "OCT+" : "RAND", lo, hi);
            expect(what, fades > 100u && (m < 2u ? lo >= 0 && st < 20000 : lo >= -65536 && hi > 65536 && hi <= 98304));
        }
        for (m = 0; m < 3u; m++) {                           /* PING-PONG at FDBK 120 on a line held at full scale: the right return is 1.05 x full scale; plain, modulated, and in the MODE crossfade (held near its PING-PONG end) */
            static const char *const PN[3] = {"PING-PONG", "PING-PONG with DEPTH 40", "RAND in the MODE crossfade from PING-PONG"};
            uint32_t b, i;
            int32_t lo = 0x7FFFFFFF, hi = 0, sd = 0;
            char what[200];
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 120; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 127; song.g[G_DMDEP] = m ? 40 : 0; song.g[G_DMRATE] = 44;
            song.g[G_PINGSPREAD] = 0; song.g[G_RTYPE] = 0;
            song.g[G_DMODE] = DMD_PING;
            for (b = 0; b < FS / CTL; b++) {
                for (i = 0; i < 65536u; i++)
                    dly_buf[i] = 32767;
                if (m == 2u && b > FS / 4u / CTL) {
                    song.g[G_DMODE] = DMD_RAND;
                    if (dlyev.on)
                        dlyev.x = 2000;
                }
                mix_block(ob, CTL);
                for (i = 0; i < CTL && b > FS / 2u / CTL; i++) {
                    lo = dly_ret[i] < lo ? dly_ret[i] : lo;
                    hi = dly_ret[i] > hi ? dly_ret[i] : hi;
                    sd = abs(dly_sd[i]) > sd ? abs(dly_sd[i]) : sd;
                }
            }
            snprintf(what, sizeof what, "LOUD: %s, FDBK 120, the line at full scale: the return %d .. %d (60000 .. 98304), left and right apart by %d (limit 6000)", PN[m], lo, hi, 2 * sd);
            expect(what, lo > 60000 && hi <= 98304 && 2 * sd < 6000 && (m < 2u || dlyev.x > 0));
        }
        {                                                    /* the same from the keys: a loud chord every half second, MODE going between PING-PONG and RAND (an overflow stops the test) */
            uint32_t b, i, k = 0, e = eng_of("ANALOG");
            int32_t pk = 0;
            char what[200];
            dsp_clean(DM_STEREO);
            CLR_EV();
            while (k + 1u < ds_count(e) && !str_eq(ds_name(e, k), "PIZZICATO"))
                k++;
            host_ds_load(&trk[0], e, k);
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 120; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 127; song.g[G_DMDEP] = 100;
            trk[0].p[P_DLY] = 127;
            for (b = 0; b < 4u * FS / CTL; b++) {
                static const uint8_t CH[4] = {40, 52, 59, 68};
                for (i = 0; i < 4u && b % 344u == 2u; i++)
                    trk_note_on(&trk[0], CH[i], 110);
                for (i = 0; i < 4u && b % 344u == 200u; i++)
                    trk_note_off(&trk[0], CH[i]);
                song.g[G_DMODE] = b / 24u & 1u ? DMD_RAND : DMD_PING;
                mix_block(ob, CTL);
                for (i = 0; i < CTL; i++)
                    pk = abs(dly_ret[i]) > pk ? abs(dly_ret[i]) : pk;
            }
            snprintf(what, sizeof what, "LOUD: %s, FDBK 120, MODE between PING-PONG and RAND every 17 ms: the return's peak %d (40000 .. 98304)", ds_name(e, k), pk);
            expect(what, str_eq(ds_name(e, k), "PIZZICATO") && pk > 40000 && pk <= 98304);
        }
    }

    /* SENDS OFF and STOP ALL's flush */
    {
        uint32_t kind;
        for (kind = 0; kind < 2u; kind++) {
            uint32_t b, running = 0, seen = 0, rail = 0;
            int32_t pk_after = 0;
            dsp_clean(DM_STEREO);
            CLR_EV();
            song.g[G_BPM] = 120; song.g[G_DTIME] = 1; song.g[G_DFDBK] = 80; song.g[G_DMIX] = 127; song.g[G_DCOLOR] = 90; song.g[G_DMDEP] = 100;
            song.g[G_RTYPE] = 0;
            host_preset(&trk[0], eng_of("ANALOG"), 8);
            trk[0].p[P_DLY] = 127; trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0; trk[0].p[P_TRIM] = 100;
            SET_MODE(kind ? 2 : 1);
            rec_n = 0;
            trk_note_on(&trk[0], 52, 100);
            for (b = 0; b < 2u * FS / CTL; b++) {
                if (b == FS / 8u / CTL) trk_note_off(&trk[0], 52);
                mix_block(ob, CTL);
            }
            running = dlyev.on == 1 && dlyev.x == 32768 && dlyev.rng != 0x2545F491u;
            if (kind) { snd_panic = 1; } else { mods_off |= MODS_SENDS; }
            for (b = 0; b < FS / CTL; b++) {
                uint32_t nz = 0, i;
                mix_block(ob, CTL);                                /* the fade (22.5 ms), then the lines cleared (6.5 ms) */
                if (snd_st == SND_OFF && snd_clr > DLY_LEN / DM_CHUNK && !seen) {
                    for (i = 0; i < 65536u; i++)
                        nz += dly_buf[i] != 0;
                    rail = nz;
                    seen = 1 + (nz == 0 && dlyev.on == 0 && dlyev.x == 0 && dlyev.rng == 0 && !dlyev.v[0].act && !dlyev.v[1].act && !dlyev.v[0].fin && !dlyev.v[1].fout);
                }
            }
            printf("dlyev: %s with the %s running: at the end of the flush the line holds %u non-zero samples, state zero: %s\n", kind ? "STOP ALL's flush" : "SENDS OFF",
                   kind ? "OCT+" : "RAND", rail, seen == 2 ? "yes" : "no");
            expect(kind ? "PANIC: STOP ALL's flush clears the line, voices, generator, clock and crossfade (dlyev is zero when the sends are off)" : "SENDS OFF: the same",
                   running && seen == 2);
            mods_off &= ~MODS_SENDS;
            for (b = 0; b < 2u * FS / CTL; b++) {
                mix_block(ob, CTL);                                 /* ON again: the sends fade in over silent lines */
                if (b > FS / CTL)
                    pk_after = ob[0] > pk_after ? ob[0] : -ob[0] > pk_after ? -ob[0] : pk_after;
            }
            expect(kind ? "PANIC: after the flush and with no new note the output stays silent" : "SENDS: ON again over the cleared lines, silent until a new note", pk_after == 0);
        }
    }

    /* the cards */
    {
        const param_desc_t *d;
        int16_t *vp;
        uint32_t p1 = 0, p2 = 0, i, m, k, ok;
        static const char *const FULLN[4] = {"DIGITAL", "PING-PONG", "RANDOM", "OCTAVE UP"};
        static const char *const CARD[4] = {"DIGI", "PING", "RAND", "OCT+"};
        for (i = 0; i < NPAGES; i++) {
            if (str_eq(PAGES[i].title, "DELAY 1/2")) p1 = i;
            if (str_eq(PAGES[i].title, "DELAY 2/2")) p2 = i;
            expect("UI: there is no page DELAY MODE (the mode is the first card of DELAY 1/2)", !str_eq(PAGES[i].title, "DELAY MODE"));
        }
        /* the order, top-down: MODE first, MIX last; the delay has two pages */
        expect("UI: DELAY 1/2 is MODE, TIME, FDBK, COLR; DELAY 2/2 is SPREAD, MRATE, MDEPTH, MIX (MODE first, MIX last)",
               PAGES[p1].id[0] == G_DMODE && PAGES[p1].id[1] == G_DTIME && PAGES[p1].id[2] == G_DFDBK && PAGES[p1].id[3] == G_DCOLOR &&
               PAGES[p2].id[0] == G_PINGSPREAD && PAGES[p2].id[1] == G_DMRATE && PAGES[p2].id[2] == G_DMDEP && PAGES[p2].id[3] == G_DMIX &&
               p2 == p1 + 1u && PAGES[p1].scope == SC_GLOBAL && PAGES[p1].fam == FAM_GLO && PAGES[p2].scope == SC_GLOBAL && PAGES[p2].fam == FAM_GLO);
        d = page_desc(&PAGES[p1], 0, &vp);
        ok = d && !strcmp(d->label, "MODE") && d->max == 3 && d->def == DMD_DIGITAL && vp == &song.g[G_DMODE];
        for (m = 0; m < 4u && d; m++)
            ok &= !strcmp(d->names[m], CARD[m]) && strlen(d->names[m]) <= 5u;
        expect("UI: MODE is K1: DIGI, PING, RAND, OCT+ (cards of 5 characters at most), the power-on default is DIGITAL (the old PING off)", ok);
        for (m = 0; m < 4u; m++) {
            song.g[G_DMODE] = (int16_t)m;
            ok &= !strcmp(dly_mode_full(), FULLN[m]);
        }
        expect("UI: the modes in full (header): DIGITAL, PING-PONG, RANDOM, OCTAVE UP", ok);
        expect("UI: MODE is a SENDS card (MODULES SENDS OFF fades it), carried by a multi; the engine switch (G_ENGSEL) is not", mods_of(1, G_DMODE) == MODS_SENDS && MU_GLOBAL(G_DMODE) &&
               !MU_GLOBAL(G_ENGSEL) && mods_of(1, G_PINGSPREAD) == MODS_SENDS);
        /* every mode: which cards are faded, with which reason (STEREO, LAYER, DUEL: 0.2.22 the same but SPREAD, which DUEL hides in every mode) */
        {
            static const uint32_t CARDS[8] = {G_DMODE, G_DTIME, G_DFDBK, G_DCOLOR, G_PINGSPREAD, G_DMRATE, G_DMDEP, G_DMIX};
            static const char *const WHY[4][8] = {          /* [mode][card]: 0 = live */
                {0, 0, 0, 0, "DIGI", 0, 0, 0},                /* DIGITAL: the plain delay has no side: SPREAD fades */
                {0, 0, 0, 0, 0, 0, 0, 0},                     /* PING-PONG: everything lives (the modulation too) */
                {0, 0, 0, 0, 0, "RAND", 0, 0},                /* RANDOM: no modulation: RATE fades; DEPTH is CHANCE */
                {0, 0, 0, 0, 0, "OCT+", 0, 0}};               /* OCT UP: the same */
            for (k = 0; k < 3u; k++) {
                duell_mode_req = k == 0 ? DM_STEREO : k == 1 ? DM_LAYER : DM_SPLIT;
                for (m = 0; m < 4u; m++) {
                    uint32_t c;
                    song.g[G_DMODE] = (int16_t)m;
                    ok = 1;
                    for (c = 0; c < 8u; c++) {
                        const char *w = dly_mode_why(CARDS[c]), *e = k == 2u && CARDS[c] == G_PINGSPREAD ? "DUEL" : WHY[m][c];
                        ok &= (!w && !e) || (w && e && !strcmp(w, e));
                    }
                    d = page_desc(&PAGES[p2], 2, &vp);
                    ok &= d && !strcmp(d->label, m >= DMD_RAND ? "CHANCE" : "MDEPTH") && (m >= DMD_RAND ? d->max == 100 : 1);
                    expect(k == 0 ? "UI STEREO: each mode's faded cards and reasons (DIGI: SPREAD; RAND / OCT+: RATE), DEPTH is CHANCE in RAND / OCT+" :
                           k == 1 ? "UI LAYER: the same" : "UI DUEL: the same, but SPREAD is hidden in every mode (\"DUEL\": nothing to spread); MODE is there, DEPTH is CHANCE in RAND / OCT+", ok);
                }
            }
            /* the cards on screen (the hide rule, ui_draw.c draw_column_hide): DELAY 2/2 is SPREAD, MRATE, DEPTH / CHANCE, MIX in K1..K4; a hidden card is not drawn, the others move left (T0227) */
            {
                static const uint8_t HID[3][4][4] = {   /* [output mode][delay mode][K1..K4] 1 = not drawn */
                    {{1, 0, 0, 0}, {0, 0, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}},   /* STEREO: DIGI hides SPREAD; PING hides nothing; RAND and OCT+ hide MRATE */
                    {{1, 0, 0, 0}, {0, 0, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}},   /* LAYER: the same */
                    {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 1, 0, 0}, {1, 1, 0, 0}}};  /* DUEL: SPREAD hidden in every mode, MRATE as in STEREO (PING is the plain delay there: MRATE and DEPTH live) */
                for (k = 0; k < 3u; k++) {
                    duell_mode_req = k == 0 ? DM_STEREO : k == 1 ? DM_LAYER : DM_SPLIT;
                    for (m = 0; m < 4u; m++) {
                        uint32_t c;
                        song.g[G_DMODE] = (int16_t)m;
                        ui.page = (uint8_t)p2; page_entered();
                        ui.force = 1; ui_draw();
                        uint32_t nh = 0;
                        ok = 1;
                        for (c = 0; c < 4u; c++)
                            nh += HID[k][m][c];
                        for (c = 0; c < 4u; c++)                /* T0227 (owner): the cards that show move left, the hidden ones leave the last columns empty */
                            ok &= (ui.col[c][0] == 0x7f) == (c >= 4u - nh);
                        expect("DELAY 2/2 on screen: the hidden cards are not drawn, the others move left (T0227)", ok);
                    }
                }
                ui.page = (uint8_t)p1; page_entered();
                song.g[G_DMODE] = DMD_DIGITAL; duell_mode_req = DM_SPLIT;
                ui.force = 1; ui_draw();
                expect("DELAY 1/2 in DUEL: the MODE card (K1) is drawn like TIME FDBK COLR (0.2.22: every mode works in DUEL, mono)", ui.col[0][0] != 0x7f && ui.col[1][0] != 0x7f && ui.col[3][0] != 0x7f);
            }
            duell_mode_req = DM_STEREO;
            song.g[G_DMODE] = 9;
            expect("UI: a stored mode past OCT UP plays as DIGITAL (SPREAD is hidden, MDEPTH is MDEPTH)",
                   dly_mode_why(G_PINGSPREAD) && !strcmp(dly_mode_why(G_PINGSPREAD), "DIGI") && !dly_mode_why(G_DMRATE) &&
                       !strcmp(page_desc(&PAGES[p2], 2, &vp)->label, "MDEPTH"));
        }
        /* the CHANCE default: MODE turned into RANDOM / OCT UP with the stored DEPTH 0 sets CHANCE 40 % (said); back to a plain mode it goes back to 0; a DEPTH set by hand stays */
        ui.page = (uint8_t)p1; page_entered();
        song.g[G_DMDEP] = 0; song.g[G_DMODE] = DMD_DIGITAL; dmd_auto = 0; ui.msg[0] = 0;
        edit_param(0, 1);
        expect("MODE DIGITAL -> PING-PONG: no CHANCE, the header says the mode in full", song.g[G_DMODE] == DMD_PING && song.g[G_DMDEP] == 0 && !strcmp(ui.msg, "PING-PONG"));
        edit_param(0, 1);
        expect("DEFAULT: PING-PONG -> RANDOM with DEPTH 0: CHANCE starts at 40, said in the header",
               song.g[G_DMODE] == DMD_RAND && song.g[G_DMDEP] == 40 && DMD_CHANCE_DEF == 40 && !strcmp(ui.msg, "RANDOM: CHANCE 40%"));
        edit_param(0, 1);
        expect("DEFAULT: RANDOM -> OCT UP keeps CHANCE", song.g[G_DMODE] == DMD_OCTUP && song.g[G_DMDEP] == 40 && !strcmp(ui.msg, "OCTAVE UP"));
        edit_param(0, -1); edit_param(0, -1);
        expect("DEFAULT: back to PING-PONG: the modulation DEPTH is 0 again (the delay as it was)", song.g[G_DMODE] == DMD_PING && song.g[G_DMDEP] == 0);
        edit_param(0, 1);
        song.g[G_DMDEP] = 40; dmd_auto = 0;   /* (the player's own 40) */
        edit_param(0, -1);
        expect("DEFAULT: a CHANCE the player set (or turned) stays when MODE goes back to a plain mode", song.g[G_DMODE] == DMD_PING && song.g[G_DMDEP] == 40);
        song.g[G_DMDEP] = 25; song.g[G_DMODE] = DMD_DIGITAL; ui.msg[0] = 0;
        edit_param(0, 2);
        expect("DEFAULT: a DEPTH that is not 0 is left alone (it becomes the CHANCE), only the mode is said", song.g[G_DMODE] == DMD_RAND && song.g[G_DMDEP] == 25 && !strcmp(ui.msg, "RANDOM"));
        song.g[G_DMDEP] = 0; song.g[G_DMODE] = DMD_DIGITAL;
        duell_mode_req = DM_SPLIT;
        edit_param(0, 1);
        expect("DEFAULT: in DUEL the MODE card turns (0.2.22): DIGI -> PING, no CHANCE", song.g[G_DMODE] == DMD_PING && song.g[G_DMDEP] == 0);
        edit_param(0, 1);
        expect("DEFAULT: in DUEL PING -> RANDOM: CHANCE starts at 40 as in STEREO", song.g[G_DMODE] == DMD_RAND && song.g[G_DMDEP] == 40);
        duell_mode_req = DM_STEREO;
        song.g[G_DMODE] = DMD_DIGITAL; song.g[G_DMDEP] = 0; dmd_auto = 0;
    }

    /* 0.2.22: DUEL, every delay mode per bus, mono */
    {
        static const char *const MN[4] = {"DIGI", "PING", "RAND", "OCT+"};
        uint32_t m, ok_run = 1, ok_iso = 1, ok_ctr = 1, ok_ev = 1;
        uint64_t h[4], hb;
        for (m = 0; m < 4u; m++) {
            uint64_t a;
            duel_run((int)m, m >= 2u ? 100 : 0, 60, 4, 3, 0);
            h[m] = hash_of(rec_l, rec_r, rec_n);
            a = h[m];
            duel_run((int)m, m >= 2u ? 100 : 0, 60, 4, 3, 0);
            expect(m == 0 ? "DUEL DIGI: the same settings render the same twice" : m == 1 ? "DUEL PING: the same twice" : m == 2 ? "DUEL RAND: the same twice (a generator per bus, a fixed seed)" : "DUEL OCT+: the same twice",
                   a == hash_of(rec_l, rec_r, rec_n));
        }
        expect("DUEL: PING is the plain delay (DIGI, bit for bit, both parts); RAND and OCT+ differ from it and from each other", h[1] == h[0] && h[2] != h[0] && h[3] != h[0] && h[2] != h[3]);
        /* every mode runs: each bus fires events, the voices stay centred, each part stays in its own channel, the two buses do not touch each other */
        for (m = 0; m < 4u; m++) {
            uint32_t ev_a, ev_b;
            int dep = m >= 2u ? 100 : 0;
            duel_run((int)m, dep, 60, 4, 1, 0);
            memcpy(d1l, rec_l, sizeof d1l);
            memcpy(d1r, rec_r, sizeof d1r);
            ev_a = du_ev[0];
            ok_ctr &= du_centred;
            duel_run((int)m, dep, 60, 4, 2, 0);
            memcpy(d2l, rec_l, sizeof d2l);
            memcpy(d2r, rec_r, sizeof d2r);
            ev_b = du_ev[1];
            ok_ctr &= du_centred;
            duel_run((int)m, dep, 60, 4, 3, 0);
            ok_ctr &= du_centred;
            ok_run &= peak_of(d1l, DN) > 1000 && peak_of(d2r, DN) > 1000;
            ok_iso &= all_zero(d1r, DN) && all_zero(d2l, DN);
            ok_iso &= !memcmp(rec_l, d1l, sizeof d1l) && !memcmp(rec_r, d2r, sizeof d2r);
            ok_ev &= m < 2u ? (ev_a == 0 && ev_b == 0) : (ev_a > 20u && ev_b > 20u);
            printf("dlyev: DUEL %s: peak left %d (part 1 alone), right %d (part 2 alone); blocks with an event pending: bus A %u, bus B %u\n", MN[m], (int)peak_of(d1l, DN),
                   (int)peak_of(d2r, DN), ev_a, ev_b);
        }
        expect("DUEL, every mode: each part sounds in its own channel", ok_run);
        expect("DUEL, every mode: a part alone leaves the other channel exactly 0 in every sample; both parts: left = part 1 alone, right = part 2 alone, sample for sample", ok_iso);
        expect("DUEL: RAND and OCT+ fire events on both buses (CHANCE 100); DIGI and PING none", ok_ev);
        expect("DUEL: the events are centred (no pan, no side: every voice's gains at unity, every block, both buses)", ok_ctr);
        hb = h[0];
        (void)hb;
        /* the level: CHANCE 0 RAND (the plain voice) is the DIGI delay within 1 dB */
        {
            double r0, rd;
            duel_run(DMD_DIGITAL, 0, 60, 4, 1, 0);
            rd = rms_of(rec_l, 0, rec_n);
            duel_run(DMD_RAND, 0, 60, 4, 1, 0);
            r0 = rms_of(rec_l, 0, rec_n);
            printf("dlyev: DUEL RAND CHANCE 0 rms %.0f against DIGI %.0f\n", r0, rd);
            expect("DUEL RAND CHANCE 0 (no event): the level is the plain delay's within 1 dB", rd > 0.0 && r0 > 0.0 && fabs(20.0 * log10(r0 / rd)) < 1.0);
            duel_run(DMD_RAND, 100, 60, 4, 1, 0);
            expect("DUEL RAND CHANCE 100: bounded, the level within 4 dB of the plain delay's", peak_of(rec_l, rec_n) < 32767 && fabs(20.0 * log10(rms_of(rec_l, 0, rec_n) / rd)) < 4.0);
        }
        /* the events fit the half line: a long time (0.6 s) leaves no room for a reverse, an octave up or down, a late repeat; a short one does; STEREO's whole line: always */
        {
            uint32_t half = DLY_LEN / 2u;
            expect("DUEL: an event that would read past the half line is not played (at 0.6 s: not a reverse, a down or a late repeat; an octave up only from a period of 0.65 s; at 0.1 s: all); STEREO's whole line: always",
                   !dlyev_fits(DE_REVERSE, 26460u << 16, 26460u, half) && !dlyev_fits(DE_DOWN, 26460u << 16, 26460u, half) && !dlyev_fits(DE_RETRIG, 31000u << 16, 31000u, half) &&
                       !dlyev_fits(DE_UP, 30000u << 16, 30000u, half) && dlyev_fits(DE_REVERSE, 4410u << 16, 4410u, half) && dlyev_fits(DE_DOWN, 4410u << 16, 4410u, half) &&
                       dlyev_fits(DE_RETRIG, 4410u << 16, 4410u, half) && dlyev_fits(DE_UP, 4410u << 16, 4410u, half) && dlyev_fits(DE_REVERSE, 40000u << 16, 40000u, DLY_LEN) &&
                       dlyev_fits(DE_UP, 31000u << 16, 31000u, DLY_LEN));
        }
        {                                                    /* the longest time DUEL has (TIME 1/4 at 40 BPM, halved to fit): events on, bounded, the tails end in exact silence */
            uint32_t bad_ = 0, m2;
            for (m2 = 2; m2 <= 3u; m2++) {
                uint32_t b2, nb2 = 12u * FS / CTL;
                duel_setup((int)m2, 100, 40);
                song.g[G_BPM] = 40;
                song.g[G_DTIME] = 0;
                rec_n = 0;
                for (b2 = 0; b2 < nb2; b2++) {
                    if (b2 == 0) { trk_note_on(&trk[0], 52, 100); trk_note_on(&trk[1], 59, 100); }
                    if (b2 == (FS / 8u) / CTL) { trk_note_off(&trk[0], 52); trk_note_off(&trk[1], 59); }
                    mblk(1);
                }
                bad_ |= peak_of(rec_l + rec_n - FS, FS) != 0 || peak_of(rec_r + rec_n - FS, FS) != 0 || peak_of(rec_l, rec_n) < 1000 || peak2() >= 32767 || peak_of(rec_r, rec_n) < 1000;
            }
            expect("DUEL TAILS: the longest delay (1/4 at 40 BPM, halved to fit the half line), RAND and OCT+, CHANCE 100, FDBK 40: sounds, bounded, the last second is silent", !bad_);
        }
        {                                                    /* LOUD */
            uint32_t mm, bad_ = 0;
            for (mm = 2; mm <= 3u; mm++) {
                uint32_t b2, nb2 = 6u * FS / CTL;
                duel_setup((int)mm, 100, 120);
                song.g[G_DTIME] = mm == 3u ? 2 : 1;
                song.g[G_DCOLOR] = 127;
                trk[0].p[P_TRIM] = trk[1].p[P_TRIM] = 127;
                rec_n = 0;
                for (b2 = 0; b2 < nb2; b2++) {
                    if (b2 % (FS / 4u / CTL) == 0) { trk_note_on(&trk[0], 40, 127); trk_note_on(&trk[0], 47, 127); trk_note_on(&trk[1], 52, 127); trk_note_on(&trk[1], 55, 127); }
                    if (b2 % (FS / 4u / CTL) == (FS / 16u) / CTL) { trk_note_off(&trk[0], 40); trk_note_off(&trk[0], 47); trk_note_off(&trk[1], 52); trk_note_off(&trk[1], 55); }
                    mblk(1);
                }
                bad_ |= peak2() >= 32767 || peak_of(rec_l, rec_n) < 1000;
            }
            expect("DUEL LOUD: RAND and OCT+, FDBK 120, COLR 127, MIX 127, CHANCE 100, loud chords on both parts: bounded under full scale", !bad_);
        }
        /* no click switching the mode in DUEL (12 ms crossfade): all four modes in every order, against the steady modes' own steps */
        {
            static const int chgd[8] = {3, 2, 0, 1, 0, 2, 3, -1};
            static const int chge[8] = {1, 0, 1, 0, 1, 0, 1, -1};
            int32_t base_ = 0, sw, swe;
            for (m = 0; m < 4u; m++) {
                duel_run((int)m, 40, 60, 9, 3, 0);
                base_ = step2() > base_ ? step2() : base_;
            }
            duel_run(DMD_DIGITAL, 40, 60, 9, 3, chgd);
            sw = step2();
            duel_run(DMD_DIGITAL, 0, 60, 9, 3, chge);
            swe = step2();
            printf("dlyev: DUEL switching the modes in jumps: largest step %d (DIGI <-> PING only %d); steady modes' largest %d\n", sw, swe, base_);
            expect("DUEL CLICK: DIGI, PING, RAND, OCT+ switched in jumps (any order), no click (under 1.3 x the steady steps + 50)", sw < 13 * base_ / 10 + 50 && swe < 13 * base_ / 10 + 50);
        }
        /* SENDS OFF and STOP ALL: both buses cleared */
        {
            uint32_t kind;
            for (kind = 0; kind < 2u; kind++) {
                uint32_t b2, seen = 0, running;
                duel_setup(kind ? DMD_OCTUP : DMD_RAND, 100, 80);
                rec_n = 0;
                trk_note_on(&trk[0], 52, 100);
                trk_note_on(&trk[1], 59, 100);
                for (b2 = 0; b2 < 2u * FS / CTL; b2++) {
                    if (b2 == FS / 8u / CTL) { trk_note_off(&trk[0], 52); trk_note_off(&trk[1], 59); }
                    mix_block(ob, CTL);
                }
                running = dlyev.on == 1 && dlyev_b.on == 1 && dlyev.x == 32768 && dlyev_b.x == 32768 && dlyev.rng != 0x2545F491u && dlyev_b.rng != 0x2545F491u;
                if (kind) { snd_panic = 1; } else { mods_off |= MODS_SENDS; }
                for (b2 = 0; b2 < FS / CTL; b2++) {
                    uint32_t nz = 0, i;
                    mix_block(ob, CTL);
                    if (snd_st == SND_OFF && snd_clr > DLY_LEN / DM_CHUNK && !seen) {
                        for (i = 0; i < 65536u; i++)
                            nz += dly_buf[i] != 0;
                        seen = 1 + (nz == 0 && !dlyev.on && !dlyev_b.on && !dlyev.x && !dlyev_b.x && !dlyev.rng && !dlyev_b.rng && !dlyev.v[0].act && !dlyev_b.v[0].act &&
                                    !dlyev.v[1].act && !dlyev_b.v[1].act && !dlyev.v[0].fin && !dlyev_b.v[1].fout);
                    }
                }
                expect(kind ? "DUEL PANIC: STOP ALL's flush clears the line (both halves), both buses' voices, generators, clocks and crossfades" : "DUEL SENDS OFF: the same (both buses)", running && seen == 2);
                mods_off &= ~MODS_SENDS;
            }
        }
        /* DUEL -> STEREO with both buses in RAND: the output mode's change clears the event states (bus B has none in STEREO: it stays at rest) */
        {
            uint32_t b2;
            duel_setup(DMD_RAND, 100, 80);
            trk_note_on(&trk[0], 52, 100);
            trk_note_on(&trk[1], 59, 100);
            for (b2 = 0; b2 < FS / CTL; b2++)
                mix_block(ob, CTL);
            expect("DUEL -> STEREO: both buses were running RAND", dlyev.on == 1 && dlyev_b.on == 1);
            duell_mode_req = DM_STEREO;
            for (b2 = 0; b2 < FS / CTL; b2++)
                mix_block(ob, CTL);
            expect("DUEL -> STEREO (RAND stored): bus B's event state is clear, bus A runs RAND with the whole line", duell_mode == DM_STEREO && dlyev_b.on == 0 && dlyev_b.rng == 0 && dlyev.on == 1);
            duell_mode_req = DM_SPLIT;
            for (b2 = 0; b2 < FS / CTL; b2++)
                mix_block(ob, CTL);
            expect("STEREO -> DUEL (RAND stored): both buses run RAND again from the start", duell_mode == DM_SPLIT && dlyev_b.on == 1 && dlyev.on == 1);
        }
    }

    /* cost */
    if (!instr_now()) {
        printf("dlyev: note: no instruction counter on this host (macOS only): the event modes' cost was not measured\n");
    } else {
        double c0 = cost(DM_STEREO, 0, 0, 0), cp = cost(DM_STEREO, 0, 1, 0), r0 = cost(DM_STEREO, 1, 0, 0), r50 = cost(DM_STEREO, 1, 0, 50), r100 = cost(DM_STEREO, 1, 0, 100);
        double o50 = cost(DM_STEREO, 2, 0, 50), o100 = cost(DM_STEREO, 2, 0, 100), m60 = cost(DM_STEREO, 0, 0, 60);
        printf("dlyev: COST instructions / sample (whole mix, one plucked part, every 0.5 s): DELAY %.1f, DELAY + DEPTH 60 %.1f, PING-PONG %.1f; RAND CHANCE 0 %.1f, 50 %.1f, 100 %.1f; "
               "OCT+ 50 %.1f, 100 %.1f\n", c0, m60, cp, r0, r50, r100, o50, o100);
        printf("dlyev: COST against DELAY: RAND +%.1f / +%.1f / +%.1f, OCT+ +%.1f / +%.1f; against PING-PONG: RAND 50 %+.1f\n", r0 - c0, r50 - c0, r100 - c0, o50 - c0, o100 - c0, r50 - cp);
        expect("COST: between events (CHANCE 0) an event mode adds under 60 instructions per sample over the plain delay, the worst case (CHANCE 100) under 200",
               r0 - c0 < 60.0 && r100 - c0 < 200.0 && o100 - c0 < 200.0);
    }

    if (instr_now()) {
        double d0 = cost_duel(DMD_DIGITAL, 0), dp = cost_duel(DMD_PING, 0), dm60 = cost_duel(DMD_DIGITAL, 60), dr0 = cost_duel(DMD_RAND, 0), dr50 = cost_duel(DMD_RAND, 50);
        double dr100 = cost_duel(DMD_RAND, 100), do50 = cost_duel(DMD_OCTUP, 50), do100 = cost_duel(DMD_OCTUP, 100);
        printf("dlyev: COST DUEL instructions / sample (whole mix, a plucked note on each part every 0.5 s, the delay on both buses): DIGI %.1f, DIGI + DEPTH 60 %.1f, PING %.1f; RAND CHANCE 0 %.1f, 50 %.1f, 100 %.1f; "
               "OCT+ 50 %.1f, 100 %.1f\n", d0, dm60, dp, dr0, dr50, dr100, do50, do100);
        printf("dlyev: COST DUEL against DIGI: PING %+.1f, RAND %+.1f / %+.1f / %+.1f, OCT+ %+.1f / %+.1f\n", dp - d0, dr0 - d0, dr50 - d0, dr100 - d0, do50 - d0, do100 - d0);
        expect("COST DUEL: PING costs what DIGI costs; between events (CHANCE 0) an event mode adds under 120 instructions per sample over DIGI (two buses), the worst case under 300",
               dp - d0 < 2.0 && dr0 - d0 < 120.0 && dr100 - d0 < 300.0 && do100 - d0 < 300.0);
    }
#endif
    printf("dlyev: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
