/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the uncanny: a sleeper who may stop breathing, a climb that never arrives (eng_atmos.c is the frame). Both are made at half the rate, 16 samples a block */
#undef AT_HALF                                          /* (at_city.c's) */
#define AT_HALF ((int32_t)CTL / 2)

/* one resonance: in x g, its centre f (2 sin(pi F / rate), Q14), its width d (2 pi B / rate, Q15); its peak is g F / B, so a source that falls 6 dB an octave comes out as loud high as low. States are 16 x the signal: a width of 40 Hz still dies out */
static __attribute__((noinline)) void at_res(int32_t *z, int32_t f, int32_t d, int32_t g, const int32_t *in, int32_t *out)
{
    int32_t l = z[0], v = z[1], i;
    for (i = AT_HALF; i; i--) {
        v += ((f * (((*in++ * g) >> 9) - (l >> 4))) >> 10) - ((d * (v >> 4)) >> 11);
        l += (f * (v >> 4)) >> 10;
        *out++ += v >> 4;
    }
    z[0] = l;
    z[1] = v;
}
/* a tone whose own last sample bends its phase: a sine .. (bend 20000) nearly a saw, without its aliases */
static __attribute__((noinline)) void at_reed(at_reed_t *r, int32_t bend, int32_t g, int32_t *out)
{
    int32_t v = r->v, *end = out + AT_HALF;
    do {
        r->ph += (uint32_t)r->inc;
        v = sine_i(r->ph + (uint32_t)(v * bend));
        *out++ += (v * g) >> 15;
    } while (out != end);
    r->v = v;
}
static __attribute__((noinline)) int32_t at_sin(uint32_t ph) { return sine_i(ph); }
/* *inc glides (50 ms) to the held note's step at half the rate, the note moved by octaves to 82 .. 330 Hz: it is returned */
static __attribute__((noinline)) int32_t at_fold(const atmos_t *S, int32_t *inc)
{
    int32_t p = S->root;
    while ((uint32_t)(p - 640) >= 384u)
        p += p < 640 ? 192 : -192;
    *inc += (at_step(p) * 2 - *inc) >> 6;
    return p;
}

/* UNCANNY: someone asleep beside you. One breath after the other, no two alike: in (two fifths, brighter and brighter, no note, cut off), held a moment, out (three fifths, darker, fading, a vowel hummed on the held note).
 * VOWEL a closed hum .. oh to ah .. ah to ee: the louder the breath, the wider the mouth; SIZE a giant, slow .. a person (3.8 s a breath) .. a doll, quick; AIR sung .. only air, in the throat's pulses, so it still has the note;
 * WRONG asleep .. the breath is held too long .. some breaths do not come while the note goes on, at last none; and the further, the more the mouth says two vowels at once.
 * KEY takes the murmur (110 Hz, it drifts) to the note, folded into 82 .. 330 Hz, below the first resonance, and the resonances to its fifths and octaves. BEAT: the in-breath ends on a line; lines that
 * come too soon pass. A new note: a short in-breath */
static const int8_t AT_VOW[5][6] = {                    /* mm, oh, ah, eh, ee: three centres (semitones), three levels, up to 6 dB more for the third, as the source is that much darker than a real throat (the second upside down, so that no two cancel between them) */
    {61, 81, 98, 32, -4, 1},
    {67, 79, 100, 33, -25, 19},
    {76, 85, 100, 39, -56, 41},
    {67, 92, 100, 33, -27, 22},
    {62, 94, 101, 19, -30, 21},
};
AT_FN int32_t at_vow(int32_t pos, int32_t k)            /* one of them between two vowels (pos Q12), Q4 */
{
    const int8_t *v = AT_VOW[pos >> 12] + k;
    return (v[0] * 4096 + (v[6] - v[0]) * (pos & 4095)) >> 8;
}
AT_FN int32_t at_breath(atmos_t *S)                     /* where the breath is, how loud the air (e) and the voice (h) are in it. How much it has stopped */
{
    at_odd_t *V = &S->u.odd;
    int32_t l = 6144 - (S->k[1] >> 3), w = S->k[3] * 2 - 32768, a, d, f;
    if (w < 0)
        w = 0;
    if (--V->r <= 0) {                                  /* the in-breath is cut off: how the next one is, and when it ends */
        a = (int32_t)at_rnd(S, 32768);
        V->am = a < w ? 0 : 16384 + (a >> 1);
        a = l + (a >> 4);
        if (S->beat)
            a = S->togo;
        while (a < l)
            a += S->per;
        V->r = V->l = a;
    }
    f = V->l - AT_BLK(80) - (S->k[3] >> 4);             /* (until then it is held) */
    if (S->hit && V->r > AT_BLK(300) && (V->r < f || !S->n))      /* (not just after one that ended with the note) */
        V->r = AT_BLK(300), V->am = 30000;
    S->hit = 0;
    a = mulq15(V->l, (V->am * 7) >> 4);                 /* so long is the in-breath: a deep one longer */
    d = V->r - a;
    if (V->r > f)
        d = 0;
    f = w > 4000 ? 4000 : w;                            /* (the note that goes on: soft, its resonances are narrow without air) */
    V->in = (uint32_t)d >> 31;
    V->size = (S->k[1] >> 8) - 64 + (V->in << 6);
    if (d < 0)
        d = -d;
    else
        a = V->l - a;
    a = mulq15((d << 15) / a, V->am);
    V->e += (a - V->e) >> 5;
    if (V->in)
        a = f = 0;
    V->h += ((a > f ? a : f) - V->h) >> 7;
    return w;
}
AT_FN int32_t at_throat(atmos_t *S, int32_t *x)         /* a block of the source: its pitch trembles and slowly drifts, the air has its pulses. The lowest place of the first resonance */
{
    at_odd_t *V = &S->u.odd;
    int32_t low = at_fold(S, &V->inc), a, i, c;
    V->slow = at_sin(S->n << 19);
    i = at_step(704 + V->size) * 2;                     /* its own murmur */
    i += ((V->inc - i) >> 15) * S->key;
    V->r1.inc = i + (i >> 15) * ((V->n >> 6) + (V->slow >> 7));
    at_reed(&V->r1, 20000, V->h, x);
    c = (2000 + (V->e >> 3)) << V->in;
    a = mulq15(V->e, 9000 + (S->k[2] >> 1));
    for (i = AT_HALF; i; i--, x++) {
        V->n += mulq15(at_white(S) - V->n, c);
        *x = mulq15(*x, 20000 - (S->k[2] >> 1)) + mulq15(mulq15(V->n, 24000 + *x), a);
    }
    return low;
}
AT_FN void at_odd(atmos_t *S, int32_t *b)
{
    at_odd_t *V = &S->u.odd;
    int32_t x[2][AT_HALF], w, low, i, p, pos;
    memset(x, 0, sizeof x);
    w = at_breath(S);
    low = at_throat(S, x[0]);
    /* the three resonances: the first never under the note, the upper two at last from another vowel; the more air, the wider */
    pos = mulq15(S->k[0] >> 2, 16000 + V->am + (V->e >> 2) + (V->slow >> 2));      /* the vowel, Q12: the louder, the wider the mouth */
    w = mulq15(w, 16383 - 2 * pos);
    for (i = 0; i < 3; i++) {
        p = at_vow(pos, i) + V->size;
        p = at_key(S, p);                               /* (it sings overtones) */
        V->f[i].p += ((p < low ? low : p) * 256 - V->f[i].p) >> 7;
        at_res(V->f[i].z, at_sin((uint32_t)at_step(V->f[i].p >> 8)), (600 + (V->e >> 5)) << i, at_vow(pos, i + 3), x[0], x[1]);
        pos += w;
        w = 0;
    }
    at_up(x[1], 1, &V->y, b);
}

/* ENDLESS: always on its way, never there. Tones an octave apart climb together, each fades in at the bottom and out at the top. CLIMB down .. still .. up (an octave in 8 s at the ends), ANCHOR what climbs: the pitch
 * itself .. only the light on a note that stays (the same places an octave up, now resonances over the held note), BODY dark sines .. bright and vocal, SPLIT a second climb a step ahead .. one alone .. a second that goes
 * the other way. KEY lets the climb rest on the root and the fifth and hurry between them (0: an even glide); on BEAT lines it arrives at the next of them: one, two or more lines a step as CLIMB says */
#define AT_STEP 0x20000000u
static __attribute__((noinline)) uint32_t at_node(const atmos_t *S, uint32_t t)      /* the climb's place as a pitch over the root */
{
    int32_t u = (int32_t)(t << 3 >> 17), e = u, i;
    for (i = 0; i < 2; i++)                              /* slow away, slow in, twice */
        e = mulq15(mulq15(e, e), 98304 - 2 * e);
    e = mulq15(e - u, S->key);
    u += e;
    if (t & AT_STEP)
        u = 32767 - u;
    return t + (uint32_t)(e * 16384 + mulq15(S->key, 2730) * u);      /* (the fifth is a semitone more than half an octave) */
}
static __attribute__((noinline)) void at_layer(atmos_t *S, uint32_t l, uint32_t t, int32_t g)      /* one climb: four tones an octave apart, or two two octaves apart (l 1), at t, its level g */
{
    at_climb_t *C = &S->u.climb;
    at_reed_t *r = C->r + 1 + 4 * l;
    int32_t w, f;
    uint32_t p = C->pos[l], n = 4 - 2 * l;
    p += (uint32_t)((int32_t)(at_node(S, t) - p) >> 5);
    C->pos[l] = p;
    for (; n; n--, r++) {
        w = at_sin(p >> 1);                              /* sin^2 over the four octaves: the sum stays the same */
        w = mulq15(mulq15(w, w), g);
        w = mulq15(w, 32000 + (at_sin((S->n << 18) + p) >> 2));      /* (each swells and sinks a little: 12 s) */
        r->inc += (at_step(C->low + (int32_t)((p >> 18) * 3 >> 6)) - r->inc) >> 4;
        at_reed(r, S->k[2] >> 1, mulq15(w, 32767 - S->k[1]) >> 3, C->x[1]);
        f = at_sin((uint32_t)r->inc);
        at_res(r->z, f, mulq15(f, 20000 - ((S->k[2] * 13) >> 5)), (mulq15(w, S->k[1]) * (2000 + (f >> 1))) >> 20, C->x[0], C->x[1]);
        p += 0x40000000u << l;
    }
}
static __attribute__((noinline)) void at_climb(atmos_t *S, int32_t *b)
{
    at_climb_t *C = &S->u.climb;
    int32_t c = S->k[0] - 16384, n = 12000 / ((c < 0 ? -c : c) + 64), i;      /* (the BEAT lines a step takes, less one) */
    memset(C->x, 0, sizeof C->x);
    if (!S->beat)
        C->t += (uint32_t)(c * 12), C->goal = (C->t + AT_STEP / 2) & (0u - AT_STEP);      /* (BEAT goes on from the rest next to it) */
    else {
        if (S->line && --C->cnt < 0)
            C->cnt = n, C->goal += (uint32_t)(c >> 31 | 1) << 29;
        if (C->cnt > n)
            C->cnt = n;
        i = S->togo + C->cnt * S->per;
        C->t += (uint32_t)((int32_t)(C->goal - C->t) / (i < 1 ? 1 : i));
    }
    if (S->hit)                                          /* a new note: to the nearest rest */
        S->hit = 0, C->goal = C->t = (C->t + AT_STEP / 2) & (0u - AT_STEP);
    /* the note that stays: rich for the lights to find something in it, and a little of it as it is */
    C->low = at_fold(S, &C->r[0].inc);
    at_reed(C->r, 9000 + (S->k[2] >> 2), 32767, C->x[0]);
    for (i = 0; i < AT_HALF; i++)
        C->x[1][i] = (C->x[0][i] * S->k[1]) >> 21;
    at_layer(S, 0, C->t, 32767);
    c = (S->k[3] - 16384) * 2;
    n = (int32_t)C->t;
    if (c < 0)
        c = -c, n = (int32_t)(0u - (uint32_t)n);
    if (c > 99)
        at_layer(S, 1, AT_STEP - (uint32_t)n, c);
    S->pan = at_sin(C->t) >> 2;                          /* (it goes round as it climbs) */
    at_up(C->x[1], 1, &C->y, b);
}
