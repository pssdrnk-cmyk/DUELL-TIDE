/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* GROUND (b22): the deep layer. One voice that plays a techno rumble (RUN 0) which turns into a rolling 16th sub (RUN 127), locked to the kick. What it hears and when it plays is
 * ground_run.c (the ears, the latch, the root); this file is the sound, driven by the few words ground_run.c leaves in ground_t.
 *
 * The whole signal is below a few kHz, so it is made at a quarter of the sample rate (FS / GR_FS_DIV = 11,025 Hz, 8 samples a block) and drawn in straight lines to the full rate at the end: the
 * diffusion's memory lasts four times as long and the engine costs about as much as a plain oscillator.
 *
 *   sub     one sine whose phase never restarts (so its pitch is exact and nothing clicks), bent by itself (TONE: a growl of low harmonics) for the direct path, plain into the diffusion
 *   burst   a kick opens an envelope on that sine and on brown noise; velocity sets how hard
 *   tank    four allpasses, then two crossed delay lines, each with a damping pole and an allpass (0.18 and 0.20 s): what comes out is the uneven tail. Its level is evened out against what
 *           went in (a slow ratio), because a root that meets one of its resonances would else be 10 dB louder than the next
 *   drive   DIRT: tanh with the level kept
 *   dip     AFTER the diffusion and the drive: 0 to 0.75 of a 16th pressed down, then a swell to full by the next 16th. RUN mixes that curve with the 16th gate, in which the kick's own 16th
 *           is empty and the one after it quieter. Both curves run on one clock (`pos`, in 16ths since the kick), so no value of RUN jumps
 *   ghosts  a soft kick is no new beat: `pos` runs on, it only presses down what sounds for its own 16th, as deep as it is loud (ground_block)
 *   opening a bar without any kick, soft or full: tank and sub come up to a drone within the next half bar (`idle`, 16ths since any kick)
 *   tone    two low-pass poles, 90 Hz .. 1.8 kHz
 * Everything the player or the listener moves is smoothed here. No division and no call per sample. */
#define GR_FS_DIV 4u
#define GR_M (CTL / GR_FS_DIV)                          /* samples of a block at the low rate */
#define GR_A0 113u                                      /* the allpasses and the lines, in samples at the low rate (primes: no two repeat together) */
#define GR_A1 167u
#define GR_A2 241u
#define GR_A3 337u
#define GR_A4 397u
#define GR_L0 1987u
#define GR_A5 563u
#define GR_L1 2239u
#define GR_16TH (1 << 20)                               /* `pos`: one 16th */
#define GR_BAR (16 * GR_16TH)
typedef struct {
    /* the ears and the latch (ground_run.c writes them in the events stage, before the parts render) */
    uint32_t held[4];                                   /* the notes held on the part now */
    uint8_t cnt[12];                                    /* this bar's notes below C4, by pitch class */
    uint8_t root;                                       /* the root now, as a note 24..35 */
    uint8_t last;                                       /* the unit's own note that started it */
    uint8_t run;                                        /* 1: plays on without a key */
    uint8_t stop;                                       /* 1: fades out in 40 ms and ends */
    uint8_t kick;                                       /* a kick for the next block: its velocity, 0 none */
    uint8_t kseen;                                      /* a kick note was heard since the transport started (else the clock's beat stands in); above 1: a full one (until then a soft one counts in full) */
    uint8_t clk, was, skey, vel;                        /* the last 16th seen, the transport as last seen, the unit's key that stopped it, the velocity it started with */
    uint8_t latch, off, kroot;                          /* a note of the unit's own keeps it going; the beats a MIDI note let go still has, + 1 (0: none); the root to go back to: the latched note's, a chord's */
    uint8_t mid, rel;                                   /* a MIDI note has had the root since the latch; the blocks in which a note-off still belongs to the chord of the one before */
    int32_t pos, dpos;                                  /* 16ths since the (full) kick, Q20, and a block's step of it */
    int32_t open, kv;                                   /* the breakdown, the kick's velocity (Q15) */
    int32_t idle, gd, dent;                             /* 16ths since any kick, soft or full (Q20); a soft one's depth and what it leaves now (Q15) */
    /* the sound */
    lchaos_t ch;                                        /* the slow drift (never the same twice) */
    int32_t chacc, dx, dz;
    int32_t ps[5];                                      /* E1..E5, smoothed, Q8 */
    int32_t ke, sw;                                     /* the burst's envelope, the swell's decay (Q15) */
    int32_t lev, bri, fade;                             /* ALIVE's level (Q12) and tone, the stop's fade (Q15) */
    int32_t ex, g, sg, tg, ix, ni, no;                  /* smoothed per sample or block: the burst, the dip, the sub's and the tank's share, the bend; the tank's level in and out */
    uint32_t ph, inc;
    int32_t rng, n1, n2, nh, la, lb, z1, z2, y;
    uint16_t at[8];
    int16_t d[GR_A0 + GR_A1 + GR_A2 + GR_A3 + GR_A4 + GR_L0 + GR_A5 + GR_L1];
} ground_t;
ENG_MEM_FITS("GROUND", sizeof(ground_t));
static uint32_t div_samples(uint32_t div);              /* (fx.c) */

/* TONE 0, 16 .. 128 -> the coefficient of a pole at GR_FS, Q15: the output's 90 Hz .. 1.8 kHz, the noise's 95 .. 620 Hz */
static const uint16_t GR_KOUT[10] = {1639, 2353, 3365, 4786, 6756, 9437, 12976, 17447, 22758, 22758};
static const uint16_t GR_KNZ[10] = {1727, 2175, 2734, 3427, 4282, 5330, 6601, 8126, 9930, 9930};
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static int32_t gr_tab(const uint16_t *k, int32_t t8)    /* t8: 0..127 << 8 */
{
    int32_t i = t8 >> 12;
    return k[i] + (((k[i + 1] - k[i]) * (t8 & 4095)) >> 12);
}
static inline int32_t gr_sm(int32_t x)                  /* 3 x^2 - 2 x^3, Q15 */
{
    int32_t q = mulq15(x, x);
    return mulq15(q, 98301 - 2 * x);
}

static void ground_note_on(track_t *t, voice_t *v)
{
    ground_t *S = ENG_MEM((uint32_t)(t - trk));
    uint32_t i;
    if (!S || (v->active && v->env))                     /* (a voice that still sounds keeps its tail) */
        return;
    memset(&S->ps, 0, sizeof *S - __builtin_offsetof(ground_t, ps));
    for (i = 0; i < 5u; i++)
        S->ps[i] = t->p[P_E0 + i] << 8;
    S->rng = 0x51F15EED;
    S->fade = 32767;
    S->lev = 4096;
    S->sw = 32767;
    S->ni = S->no = 4096;
    if (!song.playing && !S->kseen)
        S->open = 32767;                                 /* no clock, no kick: a drone at once */
}

/* one allpass over the block: d its line of len samples, *at its place (len > GR_M: every read is older than the block) */
static inline __attribute__((always_inline)) void gr_ap(int16_t *d, uint32_t len, uint16_t *at, int32_t *x)
{
    uint32_t a = *at, i;
    for (i = 0; i < GR_M; i++) {
        int32_t r = d[a], w = x[i] - ((r * 19661) >> 15);
        w = w > 32767 ? 32767 : w < -32767 ? -32767 : w;
        d[a] = (int16_t)w;
        x[i] = r + ((w * 19661) >> 15);
        if (++a >= len)
            a = 0;
    }
    *at = (uint16_t)a;
}

/* the dip at p 16ths after its hit (Q20): down to d for 0.75 of a 16th, back up by 1.6, up after it */
static inline int32_t gr_dip(int32_t p, int32_t d, int32_t up)
{
    return p < GR_16TH * 3 / 4 ? d : p < GR_16TH * 8 / 5 ? d + mulq15(32767 - d, gr_sm((p - GR_16TH * 3 / 4) / 28)) : up;
}
/* the curve of the dip and the gate this block, Q15: pos in 16ths since the kick (Q20), r RUN (Q15), len the notes' length (Q15 of a 16th) */
static int32_t gr_curve(const ground_t *S, int32_t r, int32_t len)
{
    int32_t p = S->pos, gr = gr_dip(p, 4200 - mulq15(2200, S->kv), S->sw), gg = 0, x = (p & (GR_16TH - 1)) >> 5, k = p >> 20;
    if (k && x < len) {
        gg = 32767 - (x >> 2);                           /* (each note falls a little as it sounds) */
        if (len - x < 3277)
            gg = mulq15(gg, (len - x) * 10);
        if (k == 1)
            gg = mulq15(gg, 25000);
    }
    return gr + mulq15(gg - gr, r);
}

/* once a block and part, sounding or not: the place since the last kick, the breakdown; a stop that has faded out ends the voice.
 * A SOFT kick (a ghost note between the beats, on the kick's own note) is no new beat: it dents what sounds, as deep as it is loud, and the roll counts on from the full one. Up to
 * velocity GR_SOFT only that (half the level at 59); from there to GR_FULL it takes on the full kick's depth, burst and swell; from GR_FULL on it is one */
#define GR_SOFT 59u                                     /* (written patterns: ghosts 40 .. 60, kicks 90 .. 127, nothing between; what lies there comes from a roll played by pressure) */
#define GR_FULL 75u
#define GR_OPEN 17                                      /* 16ths without any kick until it opens: a bar, and one more (a single kick a bar, a little late, is no breakdown) */
/* the burst of a hit p 16ths after the one before (Q20), 32768 = all of it: in a roll each hit throws less, so the diffusion does not fill up (the rumble came back 5 dB louder after one).
 * All of it from 1 7/8 on: kicks an 8th apart, a little early or late, are no roll */
static inline int32_t gr_hit(int32_t p)
{
    return p < GR_16TH * 15 / 8 ? 11168 + (((p >> 6) * 45) >> 6) : 32768;
}
static void ground_block(track_t *t)
{
    ground_t *S = ENG_MEM((uint32_t)(t - trk));
    voice_t *v = &t->v[0];
    uint32_t l16 = div_samples(2), clk = song.playing || (S && S->kseen), k;
    int32_t ago, e = 0;                                 /* 16ths since the hit before (Q20); a new burst */
    if (!S)
        return;
    S->dpos = (int32_t)((CTL * (uint32_t)GR_16TH) / (l16 < 256u ? 256u : l16));
    k = S->kick;
    S->kick = 0;
    ago = S->idle;
    S->idle = k ? 0 : S->idle < 48 * GR_16TH ? S->idle + S->dpos : S->idle;
    if (k >= GR_FULL || (k && S->kseen < 2u)) {
        ago = S->kv ? S->pos : GR_BAR;                   /* (from full hit to full hit) */
        S->kv = (int32_t)k * 258;
        S->pos = 0;
        S->sw = 32767;
        e = 14000 + mulq15(18767, S->kv);
        S->open = S->gd = 0;                             /* (the kick is back: tight on this very hit; the dip hides the change) */
        if (k >= GR_FULL)
            S->kseen |= (uint8_t)(S->kseen << 1);
    } else {
        S->pos += S->dpos;
        if (S->pos >= 48 * GR_16TH)                      /* (long gone: the gate's 16ths go on) */
            S->pos -= GR_BAR;
        if (k) {
            int32_t h = k > GR_SOFT ? (int32_t)(k - GR_SOFT) : 0;
            e = (14000 + (int32_t)k * 148) * h >> 4;
            S->gd = (int32_t)k * 256 + h * 667;          /* (at GR_FULL the full kick's own depth) */
            S->sw += ((32767 - S->sw) * h) >> 4;
        }
        if (S->gd) {
            if (S->idle > GR_16TH * 8 / 5)
                S->gd = 0;
            S->dent = gr_dip(S->idle, 32767 - S->gd, 32767);
        }
    }
    if (k) {
        e = mulq15(e, gr_hit(ago));
        S->ke = e > S->ke ? e : S->ke;
    }
    if (S->idle > (clk ? GR_OPEN * GR_16TH : 4 * GR_16TH)) {
        S->open += S->dpos / 192;                        /* the full drone 6 16ths later: inside the next half bar */
        S->open = S->open > 32767 ? 32767 : S->open;
    } else if (S->open && clk) {
        S->open -= S->dpos / 64;                         /* (only a soft kick gets here with it open: two 16ths, there is no dip to hide it) */
        S->open = S->open < 0 ? 0 : S->open;
    }
    if (S->stop && !(v->active && S->fade)) {
        S->stop = 0;
        v->active = v->gate = v->stage = 0;
        v->env = v->env_out = 0;
    }
}

static void ground_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    ground_t *S = ENG_MEM((uint32_t)(t - trk));
    int32_t x[GR_M], u[GR_M], w[GR_M], rd[2][GR_M];
    int32_t r, a, a4, op, hang, tone, g1, sg1, tg1, ex1, ix1, dg, dpos, fb, kd, ko, kn, c, len, i, tail;
    int16_t *d;
    if (!S || n != CTL)
        return;
    (void)v;
    /* ---- the block's values */
    dpos = S->dpos;
    for (i = 0; i < 5; i++)
        S->ps[i] += ((t->p[P_E0 + i] << 8) - S->ps[i]) / 4;
    r = S->ps[0];                                        /* (0..127 << 8: Q15 but for the last 1 %) */
    r += r >> 7;
    a = S->ps[3] + (S->ps[3] >> 7);
    tail = S->ps[4] + (S->ps[4] >> 7);
    a4 = a > 8191 ? 32767 : a * 4;
    op = song.playing || S->kseen ? mulq15(S->open, a4) : S->open;   /* (ALIVE 0: the kick only, it does not open) */
    hang = S->pos <= 4 * GR_16TH ? 0 : S->pos >= 5 * GR_16TH ? a4 : mulq15((S->pos - 4 * GR_16TH) >> 5, a4);   /* a beat without its kick: the tail comes back up and holds
                                                          * until the kick comes or the drone opens (no hole at the start of a breakdown) */
    S->ke -= (S->ke * (dpos >> 5)) >> 15;                /* the burst: e^-1 in a 16th */
    if (S->pos > GR_16TH * 8 / 5) {                      /* the swell falls: TAIL 0 17 dB a 16th, 127 nearly not at all */
        int32_t q = 32767 - tail;
        S->sw -= (int32_t)(((int64_t)mulq15(S->sw, 32767 - hang) * (dpos >> 4) * (mulq15(q, q) + 400)) >> 30);
        S->sw += (int32_t)(((int64_t)mulq15(32767 - S->sw, hang) * (dpos >> 4)) >> 15);   /* (half a 16th) */
    }
    /* the slow drift: the CHAOS LFO's system (dsp.c), a turn of it in about 8 bars */
    S->chacc += dpos;
    if (S->chacc > GR_16TH / 4) {
        S->chacc -= GR_16TH / 4;
        if (!S->ch.x && !S->ch.y) {
            S->ch.x = 65536 + (int32_t)(t - trk) * 47000;
            S->ch.y = 65536;
            S->ch.z = 20 << 16;
        }
        lchaos_step(&S->ch, 96);
    }
    S->dx += (lchaos_out(S->ch.x) - S->dx) >> 7;
    S->dz += (clamp((S->ch.z - (24 << 16)) >> 5, -32767, 32767) - S->dz) >> 7;
    /* ALIVE: the slow drift, and the breakdown brightens it */
    S->lev = 4096 + mulq15(a, 900 + (S->dz >> 5));
    S->bri = mulq15(a, (12 << 8) + (S->dx >> 3) + mulq15(op, 22 << 8));
    tone = clamp(S->ps[1] + m->shape - (64 << 8) + S->bri, 0, 127 << 8);
    ko = gr_tab(GR_KOUT, tone);
    kn = gr_tab(GR_KNZ, tone);
    kd = 6000 + (tone >> 2);
    /* the dip and the gate, opened by the breakdown */
    len = 15000 + (tail >> 2) + (tail >> 3);
    g1 = gr_curve(S, r, len);
    g1 += mulq15((song.playing || S->kseen ? 24000 : 31000) + (S->dz >> 3) - g1, op);   /* (a note held with no clock is a plain bass note: as loud as the others) */
    if (S->gd)
        g1 = mulq15(g1, S->dent);                        /* (a soft kick) */
    if (S->stop) {
        S->fade -= 32767 / 55;                           /* 40 ms */
        S->fade = S->fade < 0 ? 0 : S->fade;
    } else if (S->fade < 32767) {
        S->fade = S->fade > 32767 - 1200 ? 32767 : S->fade + 1200;
    }
    g1 = mulq15(g1, S->fade);
    /* the shares of the sub and of the tank; the bend of the sub */
    sg1 = 5500 + mulq15(18500, r) + mulq15(6000, op);
    tg1 = mulq15(32767 - mulq15(r, 31500), 24000);
    ix1 = mulq15(tone + (tone >> 7), tone + (tone >> 7));
    ix1 = mulq15(ix1, 9000 + mulq15(15000, g1) + mulq15(a, S->dx >> 3));   /* (20861 = 1 rad) */
    ex1 = S->ke + mulq15(op, 7000) + mulq15(hang, 5000);
    ex1 = ex1 > 32767 ? 32767 : ex1;
    fb = 9000 + mulq15(19500, tail) + mulq15(op, 1500);
    if (S->pos < GR_16TH && !op)
        fb -= fb >> 3;
    /* ---- the burst into the tank; the direct sub in w */
    for (i = 0; i < (int32_t)GR_M; i++) {
        int32_t s, q;
        S->inc += (uint32_t)((int32_t)(m->inc * GR_FS_DIV - S->inc) >> 7);   /* the glide to a new root, 12 ms (a cold start comes up from 0 the same way) */
        S->ph += S->inc;
        s = sine_i(S->ph);
        S->ix += (ix1 - S->ix) >> 6;
        w[i] = (sine_i(S->ph + (uint32_t)(s * S->ix)) * 3 + s) >> 2;   /* (the plain root stays the strongest partial at any TONE) */
        q = (int32_t)(noise32(&S->rng) >> 16) - 32768;
        S->n1 += ((q - S->n1) * kn) >> 15;
        S->n2 += ((S->n1 - S->n2) * kn) >> 15;
        S->nh += (S->n2 * 16 - S->nh) >> 6;
        q = S->n2 - (S->nh >> 4);
        S->ex += (ex1 - S->ex) >> 4;
        x[i] = mulq15((s >> 4) + (s >> 5) + q * 2, S->ex);
        S->ni += ((x[i] < 0 ? -x[i] : x[i]) * 64 - S->ni) >> 13;
    }
    /* ---- the diffusion */
    d = S->d;
    gr_ap(d, GR_A0, &S->at[0], x), d += GR_A0;
    gr_ap(d, GR_A1, &S->at[1], x), d += GR_A1;
    gr_ap(d, GR_A2, &S->at[2], x), d += GR_A2;
    gr_ap(d, GR_A3, &S->at[3], x), d += GR_A3;
    {
        int16_t *l0 = d + GR_A4, *l1 = l0 + GR_L0 + GR_A5;
        uint32_t p0 = S->at[5], p1 = S->at[7], j;
        for (j = 0; j < GR_M; j++) {                     /* what the two lines give now, each into the other */
            rd[0][j] = l0[p0];
            rd[1][j] = l1[p1];
            p0 = p0 + 1u >= GR_L0 ? 0 : p0 + 1u;
            p1 = p1 + 1u >= GR_L1 ? 0 : p1 + 1u;
        }
        for (j = 0; j < GR_M; j++) {
            S->la += ((x[j] + ((rd[1][j] * fb) >> 15) - S->la) * kd) >> 15;
            S->lb += ((x[j] + ((rd[0][j] * fb) >> 15) - S->lb) * kd) >> 15;
            u[j] = S->la;
            x[j] = (x[j] >> 1) + rd[0][j] + rd[1][j];
            rd[0][j] = S->lb;
        }
        gr_ap(d, GR_A4, &S->at[4], u);
        gr_ap(l0 + GR_L0, GR_A5, &S->at[6], rd[0]);
        for (p0 = S->at[5], p1 = S->at[7], j = 0; j < GR_M; j++) {
            l0[p0] = (int16_t)clamp(u[j], -32767, 32767);
            l1[p1] = (int16_t)clamp(rd[0][j], -32767, 32767);
            p0 = p0 + 1u >= GR_L0 ? 0 : p0 + 1u;
            p1 = p1 + 1u >= GR_L1 ? 0 : p1 + 1u;
        }
        S->at[5] = (uint16_t)p0;
        S->at[7] = (uint16_t)p1;
    }
    /* ---- the mix, the drive, the dip, the tone; then the full rate */
    {
        int32_t q = mulq15(S->ps[2] + (S->ps[2] >> 7), S->ps[2] + (S->ps[2] >> 7));
        dg = 4096 + q + (q >> 2);                        /* DIRT: 1 .. 11 x, Q12 */
        c = (int32_t)((4096u * 3700u) / (uint32_t)(4096 + ((dg - 4096) * 5 >> 5)));
        c = (c * S->lev) >> 12;
        c += (c * (32767 - tone)) >> 17;                 /* (a dark TONE takes some of the root with it) */
        q = clamp(S->ni * 9 / ((S->no >> 6) + 8), 60, 900);   /* the tank's level against its input, Q6 */
        tg1 = (tg1 * q) >> 6;
    }
    AMP_RUN(m, ag, ad);
    for (i = 0; i < (int32_t)GR_M; i++) {
        int32_t s, j, y0 = S->y;
        S->no += ((x[i] < 0 ? -x[i] : x[i]) * 64 - S->no) >> 13;
        S->tg += (tg1 - S->tg) >> 6;
        S->sg += (sg1 - S->sg) >> 6;
        S->g += (g1 - S->g) >> 5;                        /* 3 ms: no click at the kick */
        s = mulq15(w[i], S->sg) + clamp((x[i] * (S->tg >> 5)) >> 10, -60000, 60000);
        s = softclip((s * (dg >> 4)) >> 8);
        s = (s * c) >> 12;
        s = mulq15(s, S->g);
        S->z1 += ((s - S->z1) * ko) >> 15;
        S->z2 += ((S->z1 - S->z2) * ko) >> 15;
        S->y = soft_knee(S->z2, 22000);
        s = S->y - y0;                                   /* (once: for all the compiler knows out[] may be the part's memory) */
        for (j = 0; j < (int32_t)GR_FS_DIV; j++, ag += ad)
            out[i * (int32_t)GR_FS_DIV + j] += voice_ampg(y0 + ((s * (j + 1)) >> 2), ag);
    }
}

/* {RUN, TONE, DIRT, ALIVE, TAIL} */
#if DUELL_PRESETS                                     /* (the host tests' own two: the unit has the factory sounds of sounds.c only) */
static const preset_t GROUND_PRESETS[] = {
    {"RUMBLE", {0, 40, 50, 64, 80, 0, 0, 0}, {0, 100, 127, 40}, 0, 1, FX(0, 0, 0, 0), PAT(3)},
    {"ROLLING", {120, 70, 45, 64, 30, 0, 0, 0}, {0, 100, 127, 40}, 0, 1, FX(0, 0, 0, 0), PAT(3)},
};
#endif

static const engine_t ENG_GROUND = {
    .name = "GROUND",
    .page_title = {"DEEP", "TAIL"},
    .edit = {
        {"RUN", F_PCT, 0, 0, 127, 0, 0},                /* rumble .. rolling 16ths (not ROLL: that is the MORPH page's word) */
        {"TONE", F_PCT, 0, 0, 127, 40, 0},
        {"DIRT", F_PCT, 0, 0, 127, 40, 0},
        {"ALIVE", F_PCT, 0, 0, 127, 64, 0},
        {"TAIL", F_PCT, 0, 0, 127, 80, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .note_on = ground_note_on,
    .render = ground_render,
    .block = ground_block,
#if DUELL_PRESETS
    .presets = GROUND_PRESETS,
    .npresets = NELEM(GROUND_PRESETS),
#endif
    .knob = {P_E0, P_E1, P_E2, P_E3},
    .poly = 1,
    .mem = sizeof(ground_t),
    .ufilt = 1,                  /* no filter of its own: the multimode filter */
};
