/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* NOISE: from analog-style noise to shift-register noise. No filter of its own: its FREQ / RES / TRK are filter 1, the MULTI FILTER
 * (voice.c uf_run; RES as MODE LP > BP and the damping). What stays here is the loudness make-up, which reads filter 1's effective cutoff WITHOUT the velocity accent (vmod_t.ucn, set by the voice path: the make-up must not fall as the accent opens the filter):
 * the source is made louder the lower the filter will close, BEFORE the filter (the amp ramp is applied to the signal scaled down by 2^sh, sh 0..4, and the shift put back, so the
 * x16 of a low cutoff cannot overflow mulq15). DRFT's wander of the cutoff is handed to filter 1 one block late (v->s[0], voice.c track_render adds it to the voice's cutoff routes while
 * filter 1 is on). CRSH is the last thing the engine does, so it runs before filter 1 and the filter smooths its steps.
 *
 * MODE picks the source:
 *   ANLG  xorshift white noise, plus random impulses (DENS: their density, 0 = none)
 *   DUST  the impulses only: crackle, drops (through a resonant filter)
 *   LFSR  a long shift register (LEN: 23 down to 7 bits) clocked CLK semitones above the key
 *   META  one cycle of a short register sequence per period of the key (LEN: which one): a metallic tone
 * COLR tilts the source from white (0) through pink (64, -3 dB/oct) to brown (127, -6 dB/oct).
 * DRFT: a slow random wander of filter 1's cutoff (and the clock), the level following it. CRSH (ANLG, DUST): sample-and-hold and fewer bits.
 * The track's SHP moves COLR, PIT the key (so the clock).
 *
 * State: s[0] the cutoff wander handed to filter 1 (Q8 dial steps), s[2] the random generator (seeded by the note and the unison detune: a
 * note from silence sounds the same each time), s[3] the drift target and its countdown, s[4..6] the pink
 * poles, s[7] the brown pole; ph[0] the clock phase (LFSR, META) or the hold count (CRSH), ph[1] the
 * register, the held sample or META's DC blocker, ph[2] the drift.
 *
 * THE AIR (b22): two sources of a part, not of a voice, beside any MODE, both off at 0:
 *   DROPS    right of 0 rain (drops with a pitch, far patter, a wash), left of 0 wind in leaves (the patter is the rustle, the close events are single leaves, and all of it with the NOISE itself swells in gusts)
 *   INSECTS  how many of five insects are awake
 * noise_block makes one block of it, and every sounding voice adds it with its own amplitude: the night goes on when the root changes, and a chord costs no more than a note. */
static const char *const N_NOISE_MODE[] = {"ANALOG", "DUST", "DIGITAL", "METAL"};
enum { NZ_ANLG, NZ_DUST, NZ_LFSR, NZ_META };
static const char *const N_NOISE_LONG[] = {"23 BIT", "20 BIT", "17 BIT", "15 BIT", "13 BIT", "11 BIT", "9 BIT", "7 BIT", 0};
static const char *const N_NOISE_META[] = {"127 A", "127 B", "93", "63 A", "63 B", "31", "15", "7", 0};
static const param_desc_t NOISE_LONG = {"LENGTH", F_INT, 0, 0, 127, 0, N_NOISE_LONG};   /* = edit[5] but the names */
static const param_desc_t NOISE_META = {"LENGTH", F_INT, 0, 0, 127, 0, N_NOISE_META};
static const param_desc_t NOISE_CLK = {"PITCH", F_INT, U_ST, 0, 127, 0, 0};           /* = edit[7]: above the key */

/* Galois taps of the long registers (maximal length: 2^n - 1 clocks) */
static const uint32_t NOISE_TAPS[8] = {0x420000u, 0x90000u, 1u << 16 | 1u << 13, 0x6000u, 0x100Du, 0x500u, 0x110u, 0x60u};

/* META: one period of a register's output bit (bit i of the words, from the state 1), its length,
 * and the levels of a 1 and a 0 (no DC, the larger at 16384). 7-bit taps 0x60 and 0x78, the 15-bit
 * register with its feedback from bits 0 and 6 (period 93), 6-bit 0x30 and 0x2D, 5-bit, 4-bit, 3-bit.
 * mk: the make-up's extra for it, 1/256 octave (93 is mostly near zero, so quiet: +4 dB) */
static const struct { uint32_t w[4]; uint8_t len, mk; int16_t hi, lo; } NOISE_SEQ[8] = {
    {{0xD13C50C1u, 0x91C2F95Cu, 0xA58DED6Cu, 0x01FD533Bu}, 127, 0, 16128, -16384},
    {{0xDBD165F1u, 0x9E46A1FDu, 0x84C15692u, 0x019B1CEBu}, 127, 0, 16128, -16384},
    {{0x41008001u, 0x00492402u, 0x00824824u, 0x00000000u}, 93, 170, 16384, -3404},
    {{0x27179461u, 0x03F566EDu, 0x00000000u, 0x00000000u}, 63, 0, 15872, -16384},
    {{0x75A6C487u, 0x02FCA8CFu, 0x00000000u, 0x00000000u}, 63, 0, 15872, -16384},
    {{0x05763E69u, 0x00000000u, 0x00000000u, 0x00000000u}, 31, 0, 15360, -16384},
    {{0x00000F59u, 0x00000000u, 0x00000000u, 0x00000000u}, 15, 0, 14336, -16384},
    {{0x0000001Du, 0x00000000u, 0x00000000u, 0x00000000u}, 7, 0, 12288, -16384},
};

static const param_desc_t *noise_desc(const track_t *t, uint32_t k)
{
    int32_t mode = t->p[P_E0];
    if (k == 5u && mode >= NZ_LFSR)
        return mode == NZ_LFSR ? &NOISE_LONG : &NOISE_META;
    if (k == 7u && mode >= NZ_LFSR)
        return &NOISE_CLK;
    return 0;
}

/* phase increment of pitch p (1/16 semitone) past the table's top, up to one step a sample */
static uint32_t noise_inc(int32_t p)
{
    uint32_t sh = 0, inc;
    while (p > 2047) {
        p -= 192;
        sh++;
    }
    inc = pitch_inc((uint32_t)clamp(p, 0, 2047));
    return sh && inc >= 0x80000000u >> (sh - 1u) ? 0xFFFFFFFFu : inc << sh;
}

static void noise_note_on(track_t *t, voice_t *v)
{
    uint32_t seed = (v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;   /* UNISON: each its own */
    (void)t;
    v->s[0] = v->s[1] = 0;                            /* (s[0]: the cutoff wander handed to filter 1; s[1] unused) */
    v->s[2] = (int32_t)(seed ? seed : 1u);
    v->s[3] = 0;                                      /* a new drift target at once */
    v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->ph[2] = 0;
}

/* the make-up, 1/256 octave (noise_render), most of what the filter takes from white noise back (less for pink and brown), +12 dB for DUST; and (b22) the four modes level at the
 * same knobs: pink takes 6 dB from white noise but lifts a slow clock's steps by up to 12, so COLR (full from 64 on) gives the noise 4.7 dB back and takes from DIGITAL 1.3 dB for
 * each octave its clock is under the top */
static __attribute__((noinline)) int32_t noise_mk(const int16_t *p, const vmod_t *m, uint32_t mode, uint32_t sel, int32_t colr, int32_t cut, int32_t d16)
{
    int32_t wf = 32767 - ((colr * 230) >> 8), mk = 214 + (((((127 << 8) - cut) >> 8) * 7) * wf >> 15), cq = colr < (64 << 8) ? colr : 64 << 8;
    if (mode <= NZ_DUST)
        mk += ((200 * cq) >> 14) + (mode == NZ_DUST ? 512 : 0);
    else if (mode == NZ_LFSR)
        mk -= (((clamp(2040 - (m->pitch16 + p[P_E7] * 16 + d16), 0, 1300) * 7) >> 5) * cq) >> 14;
    else
        mk += NOISE_SEQ[sel].mk;
    return mk > 1279 ? 1279 : mk;
}

/* ------------------------------------------------------------ the air --- */
/* noise_air_t is the last bytes of the part's engine memory (NOISE claims all of it, so it starts as zeros). A COMB's lines lie in the same memory from its start: only the eighth voice's would
 * reach it, and chain_f2.c f2_line ends that one here.
 * One block of the air is made of
 *   dark and bright noise, one source split at a pole, each with a level that far and near events push up and that falls again: the patter and the rustle, over a steady wash
 *   four drops, each a sine that rises a little while it falls (a drop's bubble closes)
 *   five insects, each a sine that opens and shuts
 *   the wind: a strength with slow turns (one in four a real gust, faster up than down) and a flutter on it, which sets how many events there are and how loud
 * What rain, wind in leaves and a warm night need is known from open instruments that play them (NYMA's rain, Shorelines' gusts, Quietude's crickets, all GPL-3.0-only: CREDITS.md); no code of theirs is here. */
#define NA_BUGS 5u
#define NA_DROPS 4u
#define NA_BLK(ms) ((ms) * 1378 / 1000)                 /* milliseconds in blocks */
typedef struct {
    int16_t s, c;                                       /* a sine as a rotation (two multiplies a sample) */
    int16_t k;                                          /* its step, 2 sin(pi f / FS), Q15 */
    int16_t a;                                          /* its amplitude, Q15 */
    int16_t t;                                          /* an insect: the blocks to its next pulse. A drop: what its amplitude loses a block, Q15 */
    int16_t n;                                          /* .. the pulses left in the chirp. .. 0 a free place, 1 it starts, 2 it falls */
} na_tone_t;
typedef struct {
    int16_t buf[CTL];                                   /* the block, half scale */
    na_tone_t bug[NA_BUGS], drop[NA_DROPS];
    int32_t rng, lp;
    int32_t g, gt;                                      /* the wind and where it is going, Q24 */
    int16_t f, ft, w;                                   /* its flutter; the two together, Q15 */
    int16_t e1, e2, ev;                                 /* the levels of the dark and the bright noise, the near event's own, Q15 */
    int16_t gn, fn, ct;                                 /* blocks to the next turn of the wind and of the flutter, to a leaf's next crackle */
    uint8_t cn, nd, want, pad;                          /* crackles left, the next drop's place, a voice plays: make the next block */
} noise_air_t;
_Static_assert(sizeof(noise_air_t) == NOISE_AIR_MEM, "engines.c NOISE_AIR_MEM");
#define NOISE_AIR(p) ((noise_air_t *)((uint8_t *)ENG_MEM(p) + ENG_MEM_PART - NOISE_AIR_MEM))

/* an insect: its tone (Hz), a pulse's length and distance, the pause after a chirp (blocks), the pulses of a chirp, its level: field crickets chirp three to five pulses at 4 to 5 kHz, a tree
 * cricket trills for two seconds. No two times have a common measure */
static const struct { uint16_t hz, gap; uint8_t on, per, n, lev; } NA_BUG[NA_BUGS] = {
    {4480, NA_BLK(420), NA_BLK(16), NA_BLK(33), 4, 47},
    {5020, NA_BLK(1500), NA_BLK(12), NA_BLK(23), 90, 24},
    {4230, NA_BLK(760), NA_BLK(20), NA_BLK(44), 3, 42},
    {5380, NA_BLK(640), NA_BLK(9), NA_BLK(17), 13, 28},
    {4740, NA_BLK(540), NA_BLK(15), NA_BLK(30), 5, 19},
};
/* the two weathers, 0 leaves and 1 rain: the chance of a far and of a near event in a block at full wind (Q16), the wash, the least wind (Q15), what their noise loses a block (Q8), the pole
 * between dark and bright (32nds) */
static const struct { uint16_t far, near, wash, calm; uint8_t d1, d2, lp, pad; } NA_W[2] = {
    {15000, 420, 9000, 7000, 14, 90, 16, 0},
    {6500, 900, 12500, 17000, 40, 100, 12, 0},
};

static __attribute__((noinline)) void na_run(na_tone_t *v, int32_t a1, int32_t *b)   /* one block of a tone, its amplitude in a line to a1 */
{
    int32_t s = v->s, c = v->c, k = v->k, a = v->a << 5, d = a1 - v->a;
    uint32_t i;
    for (i = 0; i < CTL; i++) {
        a += d;
        s += (k * c) >> 15;
        c -= (k * s) >> 15;
        b[i] += (s * (a >> 5)) >> 13;
    }
    v->s = (int16_t)s;
    v->c = (int16_t)c;
    v->a = (int16_t)a1;
}
static __attribute__((noinline)) void na_tune(na_tone_t *v, uint32_t hz)   /* a silent tone starts at a zero crossing */
{
    v->k = (int16_t)(2 * sine_i(hz * 48696u));          /* 2 sin(pi hz / FS), Q15 (2^32 / 44100 / 2 = 48695.8; up to 7 kHz) */
    v->s = 0;
    v->c = 16384;
}

static __attribute__((noinline)) void noise_weather(noise_air_t *S, int32_t dr, int32_t *b)
{
    uint32_t k = dr > 0, r = noise32(&S->rng);
    int32_t lp = S->lp, a, d1, d2, e1, e2, w, lev, i;
    /* the wind: a new strength every 1 to 4 s, a gust one time in four: up in under a second, down in one and a half; the flutter turns ten times as often */
    if (--S->gn <= 0) {
        S->gn = (int16_t)(1400 + (r & 4095u));
        S->gt = (int32_t)((r >> 22 & 3u ? 5000u : 24000u) + (r >> 24 & 31u) * 270u) << 9;
    }
    S->g += (S->gt - S->g) >> (S->gt > S->g ? 10 : 11);
    if (--S->fn <= 0) {
        S->fn = (int16_t)(50 + (r >> 12 & 255u));
        S->ft = (int16_t)(16000 + (r >> 8 & 0x3FFFu));
    }
    S->f += (int16_t)((S->ft - S->f) >> 6);
    w = NA_W[k].calm + mulq15(mulq15(S->g >> 9, S->f), 32767 - NA_W[k].calm);
    S->w = (int16_t)w;
    lev = (w * (dr > 0 ? dr : -dr)) >> 6;
    /* a far one: a short puff of dark noise, most of them soft */
    r = noise32(&S->rng);
    a = r & 0xFFu;
    e1 = S->e1 - ((S->e1 * NA_W[k].d1) >> 8);
    if ((int32_t)(r >> 16) < mulq15(NA_W[k].far, w))
        e1 += mulq15((a * a) >> 1, lev);
    /* a near one: a drop with a pitch and its splash, or a leaf that crackles a few times */
    r = noise32(&S->rng);
    a = r & 0xFFu;
    e2 = S->e2 - ((S->e2 * NA_W[k].d2) >> 8);
    if ((int32_t)(r >> 16) < mulq15(NA_W[k].near, w)) {
        a = S->ev = (int16_t)mulq15(3000 + ((a * a) >> 2), lev);
        if (k) {
            na_tone_t *d = &S->drop[S->nd++ & (NA_DROPS - 1u)];
            e2 += a >> 1;
            if (!d->n) {                                /* (a place that still sounds: only the splash) */
                uint32_t q = 34u + (r >> 8 & 63u);      /* 290 Hz to 2.3 kHz, a higher one shorter: 10 to 20 ms */
                na_tune(d, (q * q) >> 2);
                d->t = (int16_t)(700 + (q << 4));
                d->n = 1;
            }
        } else {
            S->cn = (uint8_t)(4u + (r >> 8 & 7u));
            S->ct = 1;
        }
    }
    if (S->cn && --S->ct <= 0) {
        S->cn--;
        S->ct = (int16_t)(2 + (r >> 11 & 15u));
        e2 += (S->ev * (int32_t)(8u + (r >> 24 & 15u))) >> 4;
    }
    e1 = e1 > 26000 ? 26000 : e1;
    e2 = e2 > 32000 ? 32000 : e2;
    d1 = e1 - S->e1;
    d2 = e2 - S->e2;
    a = (S->e1 + mulq15(NA_W[k].wash, lev)) << 5;
    w = S->e2 << 5;
    for (i = 0; i < (int32_t)CTL; i++) {
        int32_t x = (int32_t)noise32(&S->rng) >> 17;
        lp += ((x - lp) * NA_W[k].lp) >> 5;
        a += d1;
        w += d2;
        b[i] = (lp * (a >> 5) + (x - lp) * ((w + (a >> 1)) >> 5)) >> 12;
    }
    S->lp = lp;
    S->e1 = (int16_t)e1;
    S->e2 = (int16_t)e2;
    for (i = 0; i < (int32_t)NA_DROPS; i++) {
        na_tone_t *d = &S->drop[i];
        if (!d->n)
            continue;
        a = d->n == 1 ? (3 * S->ev) >> 1 : d->a - ((d->a * d->t) >> 15);
        d->n = a > 40 ? 2 : 0;
        d->k += (int16_t)(d->k >> 7);
        na_run(d, d->n ? a : 0, b);
    }
}

static void noise_block(track_t *t)                     /* once a block, before the part's voices (engine_t.block) */
{
    noise_air_t *S;
    int32_t dr = t->p[P_E2], bg = t->p[P_E3], b[CTL], i;
    if (!(dr | bg) || (uint32_t)(t - trk) >= NLIVE)
        return;
    S = NOISE_AIR((uint32_t)(t - trk));
    if (!S->want)                                       /* (no voice played the last one: the night stands still) */
        return;
    S->want = 0;
    if (!S->rng) {                                      /* a new part */
        S->rng = (int32_t)(0x5EED0A17u + (uint32_t)(t - trk) * 0x9E3779B9u);   /* (each part its own: the same rain on both is two rains, not one twice as loud) */
        S->g = 8 << 20;
        S->f = 24000;
    }
    for (i = 0; i < (int32_t)CTL; i++)
        b[i] = 0;
    if (dr)
        noise_weather(S, dr, b);
    for (i = 0; i < (int32_t)NA_BUGS; i++) {
        na_tone_t *u = &S->bug[i];
        int32_t x, y, a = bg * (int32_t)NA_BUGS - i * 127;   /* the knob wakes them one after the other */
        if (a <= 0 && !u->a)
            continue;
        a = clamp(a, 0, 127);
        if (--u->t <= 0) {
            uint32_t r = noise32(&S->rng);
            if (u->n > 0) {
                u->n--;
                u->t = NA_BUG[i].per;
            } else {                                    /* the chirp is over: a pause, no two alike, and one time in sixteen a rest of 2 to 5 s */
                u->n = (int16_t)(NA_BUG[i].n + ((r & 7u) * NA_BUG[i].n >> 3));
                u->t = (int16_t)(NA_BUG[i].gap + ((r >> 3 & 255u) * NA_BUG[i].gap >> 10) + (r >> 11 & 15u ? 0u : 2500u + (r >> 15 & 4095u)));
                na_tune(u, NA_BUG[i].hz + (r >> 27));
            }
        }
        x = NA_BUG[i].per - u->t;                       /* the pulse: a hill `on` blocks long, flat on top */
        y = NA_BUG[i].on - x;
        x = x < y ? x : y;
        x = x < 0 ? 0 : x > 6 ? 6 : x;
        x = (x * a * NA_BUG[i].lev) >> 2;
        if (x | u->a)
            na_run(u, x, b);
    }
    for (i = 0; i < (int32_t)CTL; i++)
        S->buf[i] = (int16_t)clamp(b[i] >> 1, -30000, 30000);   /* (voice_amp's bound) */
}

static void noise_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const int16_t *air = 0;
    uint32_t mode = (uint32_t)p[P_E0] & 3u, sel = ((uint32_t)p[P_E5] >> 4) & 7u, i;
    int32_t drft = p[P_E6], crsh = mode < NZ_LFSR ? p[P_E7] : 0;
    int32_t rng = v->s[2], b0 = v->s[4], b1 = v->s[5], b2 = v->s[6], br = v->s[7];
    uint32_t ph = v->ph[0], reg = v->ph[1];         /* state in locals: out[] may alias v->s[] */
    int32_t drift = (int32_t)v->ph[2], d16 = 0, gain = 32767, gq, colr, cut, cf, thr = 0, sh = 0, wand = 0;
    uint32_t inc = 0, taps = NOISE_TAPS[sel];
    /* drift: a new random target every 0.7..3 s, followed with a 0.7 s lag */
    if (drft) {
        int32_t tg = v->s[3] >> 16, cnt = v->s[3] & 0xFFFF;
        if (--cnt <= 0) {
            uint32_t r = noise32(&rng);
            tg = (int32_t)(r >> 16) - 32768;
            cnt = 1024 + (int32_t)(r & 3071u);
        }
        v->s[3] = (int32_t)((uint32_t)tg << 16 | (uint32_t)cnt);
        drift += (tg * 16 - drift) >> 10;             /* Q19 */
        d16 = ((drift >> 11) * drft * drft) >> 14;    /* up to about +-16 semitones */
        gain = 32767 - ((((32767 - (drift >> 4)) >> 1) * drft) >> 8);   /* down to -6 dB as it falls */
    }
    if ((p[P_E2] | p[P_E3]) && (uint32_t)(t - trk) < NLIVE) {
        noise_air_t *S = NOISE_AIR((uint32_t)(t - trk));
        S->want = 1;
        air = S->buf;
        if (p[P_E2] < 0)                              /* the leaves' wind carries the noise too */
            gain = mulq15(gain, S->w);
    }
    /* COLR (+ SHP), 0..127 << 8: white -> pink -> brown */
    colr = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8);
    cf = colr <= (64 << 8) ? colr << 1 : ((colr - (64 << 8)) * 520) >> 8;   /* the crossfade, Q15 */
    /* filter 1's effective cutoff (voice.c: the dial, its routes, KEY TRK, the wander of the block before) as the SVF table's index, Q8 (uf_run's idx: 40 + 396 a dial step; 127 << 8 at the open end) */
    cut = clamp(40 + ((m->ucn * 99) >> 6), 0, 127 << 8);
    if (d16 && (p[P_FREEA] < (int16_t)UF_STEPS || p[P_FREEC] > 0))   /* DRFT's wander of the cutoff, for the next block: 3093 / 256 dial steps a 1/16 semitone (the 0.86 semitone a table index and the 1.547 table indices a dial step); not while filter 1 is open (it would switch it on) */
        wand = (d16 * 3093) >> 8;
    {   /* level: make up most of what the filter takes from white noise (less for pink and brown), +12 dB for
         * the sparse DUST, the drift's level; Q12, mk in 1/256 octave: 2^(mk / 256), at most x 16 */
        int32_t mk = noise_mk(p, m, mode, sel, colr, cut, d16);
        gq = ((4096 + ((mk & 255) << 4)) << ((mk >> 8) + 1)) >> 1;   /* (DIGITAL's low clocks: mk down to -64) */
        gq = (gq * (gain >> 3)) >> 12;
        if (gq > 65535)
            gq = 65535;
        while ((gq >> sh) > 4096)                     /* the make-up is applied scaled down by 2^sh: the largest signal (57343, an impulse on noise) times gq stays under mulq15's 65536 */
            sh++;
        gq >>= sh;
    }
    if (mode <= NZ_DUST && p[P_E5]) {                 /* impulses: 1 .. 2000 a second */
        uint32_t e = (uint32_t)p[P_E5] * 22u, r = 1u << (e >> 8);   /* 2^(DENS * 11 / 127), Q8 fraction */
        r += (r * (e & 255u)) >> 8;
        thr = (int32_t)((r * 97391u) >> 16);          /* per 2^16 of a sample: rate * 65536 / FS, Q16 */
    }
    if (mode == NZ_LFSR) {
        uint32_t mask = taps;                         /* the register's own bits (MODE / LEN changes) */
        inc = noise_inc(m->pitch16 + p[P_E7] * 16 + d16);
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        mask |= mask >> 8;
        mask |= mask >> 16;
        if (!(reg & mask))                            /* a new note: the register from the note's seed */
            reg = (uint32_t)rng | 1u;
        reg &= mask;
    } else if (mode == NZ_META) {
        inc = p[P_E7] || d16 ? noise_inc(m->pitch16 + p[P_E7] * 16 + d16) : m->inc;
    }
    for (i = 0; i < n; i++) {
        int32_t w, x, y;
        switch (mode) {
        case NZ_DUST:
        case NZ_ANLG: {
            uint32_t r = noise32(&rng);
            w = mode == NZ_ANLG ? (int32_t)(r >> 17) - 16384 : 0;
            if ((int32_t)(r & 0xFFFFu) < thr) {       /* an impulse, random size and sign */
                int32_t a = 8192 + (int32_t)((r >> 18) & 0x7FFFu);
                w += (r & 0x20000u) ? a : -a;
            }
            break;
        }
        case NZ_LFSR: {
            uint32_t o = ph;
            ph += inc;
            if (ph < o)
                reg = (reg >> 1) ^ (-(reg & 1u) & taps);
            w = (reg & 1u) ? 12000 : -12000;
            break;
        }
        default: {
            uint32_t j = ((ph >> 16) * NOISE_SEQ[sel].len) >> 16;
            ph += inc;
            w = (NOISE_SEQ[sel].w[j >> 5] >> (j & 31u)) & 1u ? NOISE_SEQ[sel].hi : NOISE_SEQ[sel].lo;
            break;
        }
        }
        x = w;
        if (colr) {                                   /* pink: three leaky poles (Kellet), brown: a leaky integrator */
            int32_t pk;
            b0 = b0 + ((-b0 * 78) >> 15) + ((w * 3245) >> 15);      /* b * k >> 15 written as b + (-b * (32768 - k) >> 15): the same value, */
            b1 = b1 + ((-b1 * 1213) >> 15) + ((w * 9716) >> 15);    /* but b * k overflowed 32 bits once a loud, lopsided input drove b0 */
            b2 = b2 + ((-b2 * 14090) >> 15) + ((w * 17247) >> 14);  /* past ~65700 (br past ~65900): the pole wrapped to the other sign */
            pk = (b0 + b1 + b2 + ((w * 6055) >> 15)) >> 2;
            if (colr <= (64 << 8)) {
                x = w + mulq15(pk - w, cf);
            } else {
                br = br + ((-br * 188) >> 15) + ((w * 3480) >> 15);
                x = pk + mulq15(br - pk, cf);
            }
        }
        y = soft_knee(((x >> 4) * gq) >> 8, 48000);   /* the make-up (a bound for mulq15 too: 64383 at the most) */
        if (mode == NZ_META) {                        /* the knee bends a lopsided tone: a DC blocker, ~14 Hz */
            reg += (uint32_t)((y * 256 - (int32_t)reg) >> 9);
            y -= (int32_t)reg >> 8;
        }
        if (crsh) {                                   /* hold 1..16 samples, 16 .. 4 bits */
            if ((int32_t)--ph <= 0 || ph > 16u) {
                ph = 1u + (uint32_t)crsh / 8u;
                reg = (uint32_t)((y >> (crsh / 11)) * (1 << (crsh / 11)));
            }
            y = (int32_t)reg;
        }
        out[i] += voice_amp(y, m, i) * (1 << sh);
    }
    if (air)
        for (i = 0; i < n; i++)
            out[i] += voice_amp(air[i] * 2, m, i);
    v->s[0] = wand;
    v->s[2] = rng;
    v->s[4] = b0;
    v->s[5] = b1;
    v->s[6] = b2;
    v->s[7] = br;
    v->ph[0] = ph;
    v->ph[1] = reg;
    v->ph[2] = (uint32_t)drift;
}

/* {MODE, COLR, DROPS, INSECTS, -, DENS, DRFT, CRSH / CLK} (FREQ RES TRK are filter 1's) */
#if DUELL_PRESETS                                     /* (Felucca's engine presets: no firmware code reads them since the factory sounds of sounds.c; the host tests do: core.h) */
static const preset_t NOISE_PRESETS[] = {
    {"WIND", {NZ_ANLG, 64, 0, 0, 0, 0, 70, 0}, {90, 90, 110, 90}, 0, 0, FX(0, 30, 20, 80), PAT(5)},
    {"RAIN", {NZ_DUST, 30, 0, 0, 0, 105, 40, 0}, {10, 90, 127, 70}, 0, 0, FX(0, 0, 20, 70), PAT(5)},
    /* a 7-bit register (127 steps) clocked 84 semitones (7 octaves) above the key: one period per key period,
     * a pitched chip-style buzz */
    {"ARCADE", {NZ_LFSR, 0, 0, 0, 0, 112, 0, 84}, {0, 80, 0, 50}, 0, 0, FX(0, 0, 10, 20), PAT(3)},
    {"METAL", {NZ_META, 0, 0, 0, 0, 32, 0, 0}, {0, 75, 40, 60}, 10, 0, FX(0, 20, 30, 45), PAT(7)},
};
#endif

static const uint8_t NOISE_UIORD[8] = {0, 1, 5, 6, 7, 2, 3, 4};   /* card position -> E index: ENGINE MODE COLR DENS; EDIT 1 DRFT CRSH (FREQ RES TRK are unused slots, hidden); the stored ids never move */

static const engine_t ENG_NOISE = {
    .name = "NOISE",
    .page_title = {"SRC", "MOVE"},
    .edit = {
        {"MODE", F_ENUM, 0, 0, 3, 0, N_NOISE_MODE},
        {"COLR", F_PCT, 0, 0, 127, 64, 0},
        {"DROPS", F_BIPCT, 0, -64, 63, 0, 0},        /* the air: leaves < 0 < rain (its CUT once: a multi of that time holds one, project.c ec_old) */
        {"INSECTS", F_PCT, 0, 0, 127, 0, 0},         /* .. and the insects (once RES) */
        {"-", F_INT, 0, 0, 0, 0, 0},                 /* unused: filter 1's KEY TRK */
        {"DENS", F_PCT, 0, 0, 127, 0, 0},           /* LFSR, META: the register (noise_desc) */
        {"DRFT", F_PCT, 0, 0, 127, 0, 0},
        {"CRSH", F_PCT, 0, 0, 127, 0, 0},           /* LFSR, META: the clock above the key */
    },
#if DUELL_PRESETS
    .presets = NOISE_PRESETS,
    .npresets = NELEM(NOISE_PRESETS),
#endif
    .note_on = noise_note_on,
    .render = noise_render,
    .block = noise_block,
    .mem = ENG_MEM_PART,         /* (all of it: the air at its end, a COMB's lines from the front; zeroed when another engine had it) */
    .knob = {P_FREEA, P_FREEB, P_E1, P_REL},   /* filter 1's CUT and RES */
    .keep = 0xF1,                /* the wander handed to filter 1, the colour poles */
    .desc = noise_desc,
    .uiord = NOISE_UIORD,
    .ufilt = 1,                  /* no filter of its own: the multimode filter (voice.c uf_run) */
};
