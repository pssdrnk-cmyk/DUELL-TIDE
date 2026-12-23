/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the air: rain, wind, insects (eng_atmos.c is the frame).
 * What rain, wind in leaves and a warm night need is known from open instruments that play them (NYMA's rain, Shorelines' gusts, Quietude's crickets, all GPL-3.0-only: CREDITS.md); no code of
 * theirs is here. */

/* RAIN: AMOUNT how much falls, CLOSE the far wash .. the near drops, SIZE small high drops .. big low ones, WIND the gusts it comes in.
 * One noise split at a pole: far drops are short puffs of its dark side over a steady wash, a near one is a splash of the bright side and a tone that rises a little as its bubble closes. KEY pulls the
 * near drops' tones onto the note; on BEAT lines the near drops fall together */
static __attribute__((noinline)) void at_rain(atmos_t *S, int32_t *b)
{
    at_rain_t *R = &S->u.rain;
    int32_t amt = S->k[0], cl = S->k[1], lp = R->lp, w, lev, wash, e1, e2, d1, d2, a, i, x;
    uint32_t r, near;
    w = 32767 - S->k[3] + mulq15(at_wind(S, 5000), S->k[3]);
    lev = mulq15(w, 9000 + ((amt * 23) >> 5));
    r = noise32(&S->rng);
    a = r & 255u;
    e1 = R->e1 - ((R->e1 * 40) >> 8);
    if ((int32_t)(r >> 16) < mulq15(2500 + (amt >> 2), w))   /* a far one, most of them soft */
        e1 += mulq15((a * a) >> 2, mulq15(lev, 32767 - (cl >> 1)));
    e2 = R->e2 - ((R->e2 * 92) >> 8);
    r = noise32(&S->rng);
    near = (int32_t)(r >> 16) < mulq15(60 + mulq15(amt, amt >> 4), w);
    if (S->hit || (S->line && !near))
        near = 2, S->hit = 0;
    if (near) {                                         /* a near one: its splash, and its tone where a place is free */
        at_tone_t *d = &R->drop[R->nd];
        a = r & 255u;
        a = mulq15(mulq15(5000 + ((a * a * 3) >> 3) + (near > 1u ? 9000 : 0), lev + 6000), 3000 + cl - (cl >> 4));
        e2 += a >> 1;
        if (!d->a) {                                    /* 260 Hz (a gutter) to 4 kHz (a leaf): two octaves around SIZE */
            int32_t p = 1420 - ((S->k[2] * 9) >> 9) + (int32_t)at_rnd(S, 384);
            at_tune(d, at_inc(at_land(S, p)), 1);
            R->dec[R->nd] = (int16_t)(300 + p);
            R->top[R->nd] = (int16_t)(a > 30000 ? 30000 : a);
            R->nd = (uint8_t)((R->nd + 1u) % AT_DROPS);
        }
    }
    wash = mulq15(3000 + (amt >> 2), lev);
    e1 = e1 > 26000 ? 26000 : e1;
    e2 = e2 > 30000 ? 30000 : e2;
    d1 = e1 - R->e1;
    d2 = e2 - R->e2;
    a = (R->e1 + wash) << 5;
    w = (R->e2 + (wash >> 2) + mulq15(wash, cl >> 1)) << 5;
    for (i = 0; i < (int32_t)CTL; i++) {
        x = (int32_t)noise32(&S->rng) >> 17;
        lp += ((x - lp) * 11) >> 5;
        a += d1;
        w += d2;
        b[i] += (lp * (a >> 5) + (x - lp) * (w >> 5)) >> 13;
    }
    R->lp = lp;
    R->e1 = (int16_t)e1;
    R->e2 = (int16_t)e2;
    for (i = 0; i < (int32_t)AT_DROPS; i++) {
        at_tone_t *d = &R->drop[i];
        if (R->top[i])
            a = R->top[i], R->top[i] = 0;
        else if (d->a)
            a = d->a - ((d->a * R->dec[i]) >> 15);
        else
            continue;
        if (d->k < 32000)                               /* (7 kHz: it rises no further, its step would turn over) */
            d->k += (int16_t)(d->k >> 7);
        at_run(d, a > 40 ? a : 0, b);
    }
}

/* WIND: FORCE, GUSTS (steady .. it comes and goes), WHISTLE (it finds an edge and sings: two narrow bands on the note), LEAVES (a rustle in it, and leaves that crackle near) */
static __attribute__((noinline)) int16_t at_edge(const atmos_t *S, int32_t over, int32_t up)      /* an edge's coefficient: `over` the note, KEY, then `up`; above 1.3 kHz it sings an octave lower */
{
    int32_t p = at_key(S, S->root + over) + up;
    while (p > 1400)
        p -= 192;
    return (int16_t)clamp((int32_t)(at_inc(p) >> 16) * 6434 >> 10, 60, 12000);
}
static __attribute__((noinline)) void at_windy(atmos_t *S, int32_t *b)
{
    at_wind_t *W = &S->u.wind;
    int32_t x[CTL / 2], w, f, g1, g2, lv, e, d, r, i, k, gust = at_wind(S, 2500);
    if (S->hit) {                                        /* a note: a gust now */
        S->hit = 0;
        S->gt = 30000 << 9;
        S->gn = 1400;
    }
    if (S->line)                                         /* a line: a gust one time, a lull the other */
        S->gn = 5000, S->gt = (++W->alt & 1u ? 30000 : 3000) << 9;
    w = 32767 - S->k[1] + mulq15(gust, S->k[1]);
    W->w += (w - W->w) >> 6;
    w = mulq15(W->w, 6000 + ((S->k[0] * 26) >> 5));
    lv = mulq15(mulq15(w, 4000 + w - (w >> 3)), 32767 - (S->k[2] >> 1));
    /* the body: noise through a two-pole band whose centre goes up with the strength, 200 .. 900 Hz; the edges: two sharp ones on the note, a fifth apart, each fading in and out on its own */
    f = 900 + (w >> 3) + (w >> 5);
    if (!(S->n & 7u)) {
        W->fk[0] = at_edge(S, 96 + ((w * 5) >> 12), w >> 10);
        W->fk[1] = at_edge(S, 208 + ((w * 3) >> 12), w >> 11);
    }
    g1 = mulq15(mulq15(S->k[2], w), 9000 + (S->f >> 1));
    g2 = mulq15(mulq15(S->k[2], w), 31000 - S->f + (gust >> 3));
    for (i = 0; i < (int32_t)CTL / 2; i++) {
        int32_t n = (int32_t)noise32(&S->rng) >> 18, h;
        h = n - W->z[0] - (W->z[1] >> 1);
        W->z[1] += (f * h) >> 15;
        W->z[0] += (f * W->z[1]) >> 15;
        x[i] = (W->z[1] * lv) >> 11;
        for (k = 0; k < 2; k++) {
            int32_t *z = &W->z[2 + 2 * k], q = W->fk[k];
            h = (n >> 2) - z[0] - (z[1] >> 6);
            z[1] += (q * h) >> 15;
            z[0] += (q * z[1]) >> 15;
            x[i] += (z[1] * (k ? g2 : g1)) >> 12;
        }
    }
    at_up(x, 1, &W->y, b);
    if (S->k[3] < 200)
        return;
    /* the leaves: the bright side of a noise in puffs, more and louder with the wind; a near one crackles a few times */
    lv = mulq15(w, S->k[3]);
    r = (int32_t)noise32(&S->rng);
    e = W->e - ((W->e * 26) >> 8);
    d = r & 255;
    if ((int32_t)((uint32_t)r >> 16) < mulq15(14000, w))
        e += mulq15((d * d) >> 3, lv);
    if (!W->cn && (int32_t)((uint32_t)r >> 17) < mulq15(260, w))
        W->cn = (uint8_t)(4 + (r >> 8 & 7)), W->ct = 1, W->cl = (int16_t)mulq15(4000 + ((d * d) >> 2), lv);
    if (W->cn && --W->ct <= 0) {
        W->cn--;
        W->ct = (int16_t)(2 + (r >> 11 & 15));
        e += mulq15(W->cl, 14000 + (r >> 18 & 0x3FFF));
    }
    e = e > 30000 ? 30000 : e;
    d = e - W->e;
    f = (W->e + (lv >> 3)) << 5;
    for (i = 0; i < (int32_t)CTL; i++) {
        int32_t n = (int32_t)noise32(&S->rng) >> 17;
        W->lp2 += ((n - W->lp2) * 20) >> 5;              /* (a rustle: 1.5 to 7 kHz) */
        W->lp += ((W->lp2 - W->lp) * 7) >> 5;
        f += d;
        b[i] += ((W->lp2 - W->lp) * (f >> 5)) >> 13;
    }
    W->e = (int16_t)e;
}

/* INSECTS: SWARM how many of the seven sing, SPEED their pulses (a cold night .. a hot one), FAR near and sharp .. a carpet far off, AIR the night's own breath under them.
 * KEY moves the whole swarm so that its leader sits on the note, each keeps its place in it; on BEAT lines they start their chirps together. A kick they do not expect silences them: they come
 * back one after the other, and they get used to a steady one (a thing no other instrument was found to do: work/b22/atmos/research/original.md) */
#define AT_LOW 2                                        /* the low one, half a frog: the third to wake */
static const struct { int16_t p16; uint16_t gap; uint8_t on, per, n, lev; } AT_BUG[AT_BUGS] = {   /* tone (1/16 semitone: 4.2 .. 5.4 kHz, a low one 2.1), the pause after a chirp, a pulse's length and distance (blocks), its pulses, its level: field crickets chirp three to five pulses, a tree cricket trills for two seconds. No two times have a common measure */
    {1746, AT_BLK(420), AT_BLK(16), AT_BLK(33), 4, 47},
    {1778, AT_BLK(1500), AT_BLK(12), AT_BLK(23), 90, 24},
    {1546, AT_BLK(1900), AT_BLK(28), AT_BLK(61), 6, 30},
    {1797, AT_BLK(640), AT_BLK(9), AT_BLK(17), 13, 28},
    {1762, AT_BLK(540), AT_BLK(15), AT_BLK(30), 5, 19},
    {1731, AT_BLK(760), AT_BLK(20), AT_BLK(44), 3, 42},
    {1822, AT_BLK(230), AT_BLK(5), AT_BLK(11), 40, 13},
};
static __attribute__((noinline)) void at_bugs(atmos_t *S, int32_t *b)
{
    at_bugs_t *B = &S->u.bugs;
    int32_t i, a, x, y, on, per, sp = 40 + ((S->k[1] * 3) >> 10), far = S->k[2], air = mulq15(S->k[3], at_wind(S, 9000));
    uint32_t r;
    B->shift = at_key(S, AT_BUG[0].p16) - AT_BUG[0].p16;
    if (S->kick) {                                       /* used to it when it comes as often as before: `calm` grows with every kick and is lost in 6 s without one */
        if (B->calm < 6)
            B->hush = 900 + (S->kick << 3);
        B->calm = B->calm < 12 ? B->calm + 1 : 12;
        B->since = 0;
    } else if (++B->since > 8200)
        B->since = 0, B->calm = 0;
    if (B->hush)
        B->hush--;
    for (i = 0; i < (int32_t)AT_BUGS; i++) {
        at_tone_t *u = &B->v[i];
        a = clamp((S->k[0] * (int32_t)AT_BUGS >> 8) - i * 128, 0, 127);   /* the knob wakes them one after the other */
        if (B->hush > i * 150)                          /* (they dare again one by one) */
            a = 0;
        if (!a && !u->a && !B->s[i])
            continue;
        per = (AT_BUG[i].per << 6) / sp;
        on = (AT_BUG[i].on << 6) / sp;
        if (S->line && B->t[i] > per)
            B->t[i] = 0;
        if (--B->t[i] <= 0) {
            r = noise32(&S->rng);
            if (B->n[i] > 0) {
                if (B->fresh >> i & 1u)                 /* (its first pulse: the tone is silent now) */
                    at_tune(u, at_inc(AT_BUG[i].p16 + (int32_t)(r >> 29) + (i == AT_LOW ? at_key(S, AT_BUG[AT_LOW].p16) - AT_BUG[AT_LOW].p16 : B->shift)), 1);
                B->fresh &= (uint8_t)~(1u << i);
                B->n[i]--;
                B->t[i] = (int16_t)per;
            } else {                                    /* the chirp is over: a pause, no two alike, one time in sixteen a rest of 2 to 5 s */
                x = AT_BUG[i].gap + ((int32_t)(r >> 3 & 255u) * AT_BUG[i].gap >> 9) + (r >> 11 & 15u || S->beat ? 0 : 2500 + (int32_t)(r >> 15 & 4095u));
                B->n[i] = (int16_t)(AT_BUG[i].n + ((int32_t)(r & 7u) * AT_BUG[i].n >> 3));
                B->t[i] = (int16_t)(S->beat ? 20000 : clamp((x << 6) / sp, 1, 20000));
                B->fresh |= (uint8_t)(1u << i);
            }
        }
        x = B->n[i] > 0 || B->t[i] <= per ? per - B->t[i] : 0;   /* the pulse: a hill `on` blocks long, flat on top */
        y = on - x;
        x = x < y ? x : y;
        x = clamp(x, 0, 6);
        x = (x * a * AT_BUG[i].lev) >> 2;
        if (far)                                        /* far off: softer, the edges of the pulses gone */
            x = mulq15(x, 32767 - ((far * 3) >> 2)), B->s[i] += (int16_t)((x - B->s[i]) >> (1 + (far >> 13))), x = B->s[i];
        if (x | u->a)
            at_run(u, x > 8 ? x : 0, b);
    }
    air = mulq15(air, air);
    y = B->lp;
    for (i = 0; i < (int32_t)CTL; i++) {
        x = (int32_t)noise32(&S->rng) >> 17;
        y += ((x - y) * 6) >> 5;
        B->hp += ((y - B->hp) * 3) >> 6;
        b[i] += ((y - B->hp) * air) >> 13;
    }
    B->lp = y;
}
