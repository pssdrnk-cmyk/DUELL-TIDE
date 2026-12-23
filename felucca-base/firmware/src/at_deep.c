/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the deep: whales, a submarine (eng_atmos.c is the frame) */
#define AT_SMALL static __attribute__((noinline, minsize))

AT_SMALL int32_t at_hz(int32_t p)                       /* the step of a pitch; what would be above 2.3 kHz sounds an octave lower (a throat that breaks) */
{
    while (p > 1560)
        p -= 192;
    return (int32_t)pitch_inc((uint32_t)(p < 0 ? 0 : p));
}

/* the water both are in, on b: four allpasses in a ring of 0.37 s at a quarter of the rate, darker at every turn. DEPTH (knob 4): how long it rings and how little is left of the thing itself.
 * Its level jumps about by 6 dB as the sea's does (a few strong scatterers), and it is never quite silent */
AT_SMALL void at_water(atmos_t *S, at_water_t *T, int32_t *b)
{
    static const uint16_t LEN[4] = {331, 613, 1171, 1980};
    int32_t x[CTL / 4], dp = S->k[3], i, j, a, y;
    at_wind(S, 0);
    for (i = 0; i < (int32_t)CTL / 4; i++) {
        uint32_t p = T->p--;
        a = (*b >> 1) + mulq15(T->lp, 12000 + (dp >> 1)) + (int32_t)at_rnd(S, 128) - 64;
        for (j = 0; j < 4; j++) {
            int16_t *q = &T->d[p & (AT_SEA_N - 1u)];
            p += LEN[j];
            y = T->d[p & (AT_SEA_N - 1u)];
            a = clamp(a - ((y * 5) >> 3), -32767, 32767);
            *q = (int16_t)a;
            a = y + ((a * 5) >> 3);
            *b = mulq15(*b, 32767 - dp);
            b++;
        }
        T->lp += (a - T->lp) >> 1;
        x[i] = (T->lp * mulq15(10000 + (dp >> 1), S->f)) >> 13;
    }
    at_up(x, 2, &T->y, b - CTL);
    S->pan = (S->g >> 9) - 10000;                       /* (all of it drifts as the gusts go) */
}

/* WHALE: CALLS (a low moan now and then .. a song of cries and whistles), BEND how far they glide, ROUGH a pure tone .. a throat that growls and breaks, DEPTH beside you .. miles away.
 * A call is a line of pitch and a line of loudness with their own peaks, five points each. It ends on the held note, its fifth or its octave (KEY); on BEAT lines it arrives there ON the line. Four calls
 * make a phrase, then a second animal far off answers, then there is a rest; a phrase comes back a few times before there is a new one */
static const int8_t AT_CALL[8][12] = {   /* pitch (quarter semitones from where it lands) at 0, 1/4, 1/2, 3/4, the end; loudness at 1/4, 1/2, 3/4, the end; length (64 blocks: 46 ms); semitones above the held note; how much throat */
    {20, 12, 4, 0, 0, 120, 90, 60, 0, 16, -12, 100},       /* a thump of the chest */
    {5, 0, -2, 2, 0, 90, 120, 100, 0, 56, 0, 127},         /* a roar */
    {28, 29, 13, 1, 0, 110, 105, 70, 0, 46, 0, 100},       /* a moan down */
    {-36, -33, -14, 3, 0, 40, 100, 110, 0, 38, 12, 90},    /* a moan up */
    {-3, 0, 1, 0, 0, 60, 110, 70, 0, 19, 7, 90},           /* a hum */
    {-20, 8, 28, 9, 0, 80, 115, 95, 0, 72, 24, 80},        /* a long one, up and back */
    {-28, -20, -3, 5, 0, 40, 90, 120, 0, 24, 24, 100},     /* a cry */
    {-44, -34, -12, 3, 0, 50, 90, 80, 0, 12, 36, 40},       /* a whistle */
};
AT_SMALL int32_t at_curve(const int8_t *q, int32_t t)   /* Q8 at t (2^20: the end) */
{
    q += t >> 18;
    return (q[0] << 8) + (((q[1] - q[0]) * (t >> 8 & 1023)) >> 2);
}
AT_SMALL void at_sing(atmos_t *S, at_whale_t *W, int32_t *b)
{
    int32_t x[CTL / 2], i = 0, a = 0, h, m, f, fb, sub;
    const int8_t *u = AT_CALL[W->u];
    if (W->t) {
        i = (at_curve(u, W->t) * (S->k[1] >> 3)) >> 17;
        a = at_curve(u + 4, W->t);
        if (!W->i)
            a >>= 2;
        W->t += W->dt;
        if (W->t >> 20)
            W->t = 0;
    }
    m = W->a;
    h = (a - m) >> 6;
    W->a = m + h;
    /* the pitch goes to its place in a curve, with a tremble of 20 cents; the throat opens with the loudness, not with the pitch */
    W->inc += (at_hz(at_key(S, at_key(S, S->root + W->d)) + i + (S->f >> 11) - 12) - W->inc) >> 6;   /* (KEY twice: in tune from 100 on) */
    i = mulq15(S->k[2], u[11] << 8);
    fb = mulq15(i, m);
    sub = mulq15(i, i);
    f = 2800 + (W->inc >> 15) + ((m + fb) >> 3);
    m <<= 4;
    for (i = 0; i < (int32_t)CTL / 2; i++) {
        a = (int32_t)W->ph >> 16;                       /* (a triangle at half the pitch bends the sine) */
        a = 2 * W->ph + (W->s * fb) + (a < 0 ? -a : a) * sub;
        W->s = (W->s + SINE[(uint32_t)a >> 22]) >> 1;
        W->ph += (uint32_t)W->inc;
        a = (W->s >> 1) - W->z0 - (W->z1 >> 2);
        W->z1 += (f * a) >> 15;
        W->z0 += (f * W->z1) >> 15;
        m += h;
        x[i] = (W->z0 * (m >> 4)) >> 16;
    }
    at_up(x, 1, &W->y, b);
}

AT_SMALL void at_whale(atmos_t *S, int32_t *b)
{
    at_whale_t *W = &S->u.whale;
    int32_t i, a;
    if (S->hit)
        W->wait = W->i = 0;
    if (!W->t && --W->wait <= 0) {
        i = (int32_t)((W->r ^ 0x171u) >> (2 * W->i) & 3u) + ((S->k[0] * 5) >> 15);   /* CALLS moves a window of four kinds up the list */
        a = AT_CALL[i][9] << 6;
        if (S->hit || !S->per || (uint32_t)(S->togo + 64 * S->per - a + (a >> 2)) % (uint32_t)S->per < 2u) {
            W->u = i;
            W->t = W->dt = (1 << 20) / a;
            W->d = AT_CALL[i][10] * 16 + (int32_t)at_rnd(S, 160) - 80;
            W->wait = (int32_t)at_rnd(S, 5600u - ((uint32_t)S->k[0] >> 3));
            if (++W->i > 4) {                           /* (that was the answer) */
                W->i = 0;
                W->wait += 4000;
                if (S->rng < 0)
                    W->r = (uint32_t)S->rng;
            }
        }
    }
    S->hit = 0;
    at_sing(S, W, b);
    at_water(S, &W->w, b);
}

/* SONAR: PING (a soft one now and then .. a sharp one that sweeps, again and again), ECHO how loud and how far apart its three returns are, HULL the boat: its hum on the note, and steel that creaks,
 * DEPTH the water around it. The returns come later, softer at the edge and lower each, on the root, the fifth and the octave, in 16ths of the tempo */
static const struct { int16_t p; uint8_t lev, att, dec, late; } AT_PING[AT_PINGS] = {   /* 1/16 semitones, level, how soft its start (a shift), how slowly it dies (a shift), 16ths after the ping (ECHO halves or doubles it) */
    {1152, 112, 3, 8, 0}, {1344, 12, 2, 6, 0},                          /* the ping: its tone, a glint */
    {1153, 90, 5, 9, 3}, {1072, 74, 6, 9, 5}, {960, 66, 6, 9, 9},       /* the returns: the first a little sharp, it beats with what is left of the ping */
    {768, 44, 0, 7, 0}, {1049, 32, 0, 6, 0}, {1235, 26, 0, 5, 0},       /* the hull's plates (a steel bar's partials) */
    {384, 28, 7, 16, 0}, {577, 30, 7, 16, 0},                           /* its hum */
};
AT_SMALL void at_sonar(atmos_t *S, int32_t *b)
{
    at_sonar_t *R = &S->u.sonar;
    int32_t i, a, p = S->root % 192, slip = 0, ping = 0;
    a = 32767 - S->key;
    p += mulq15(mulq15(mulq15(113 - p, a), a), a);      /* (as in nature: a ping of 800 Hz, a hum of 50) */
    /* a creak: the steel sticks and slips, faster as the load comes on, then in single cracks again; no two alike, the longer it stuck the louder and the higher */
    if (--R->slip <= 0) {
        a = --R->load - 12;
        R->slip = 18 + a * a + (int32_t)at_rnd(S, 30);
        slip = R->slip << 7;
        if (a < -12)
            R->load = R->slip >> 1 & 31, R->slip = 4000 + (int32_t)at_rnd(S, 8000);
    }
    if (at_due(S, 9000 - (S->k[0] >> 2)))
        ping = 16384 + (S->k[0] >> 1), slip = 0, R->bend = S->k[0] >> 8;
    R->bend -= (R->bend + 63) >> 6;
    p += slip >> 11;
    for (i = 0; i < (int32_t)AT_PINGS; i++) {
        at_echo_t *o = &R->o[i];
        int32_t ev = i > 7 ? S->f : i > 4 ? slip : ping;
        if (i == 8)
            at_water(S, &R->w, b);
        if (ev && !o->wait) {                           /* (a return still on its way is left alone) */
            a = mulq15(AT_PING[i].lev << 7, ev);
            if (i > 1)
                a = mulq15(a, S->k[i > 4 ? 2 : 1]);
            o->top = a;
            o->p = AT_PING[i].p + p;
            o->wait = (int32_t)((div_samples(2) >> 6) * AT_PING[i].late << ((S->k[1] * 3) >> 15));
        }
        a = 0;
        if (o->wait)
            o->wait--;
        else
            a = o->top -= (o->top + (1 << AT_PING[i].dec) - 1) >> AT_PING[i].dec;
        a = o->v.a + ((a - o->v.a) >> AT_PING[i].att);
        if (a | o->v.a) {
            at_tune(&o->v, (uint32_t)at_hz(o->p - (i < 2 ? R->bend : 0)), !o->v.a);
            at_run(&o->v, a, b);
        }
    }
}
