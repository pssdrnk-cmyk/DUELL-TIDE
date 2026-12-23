/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, space (eng_atmos.c is the frame).
 * SPACE: STORM the lightning (a rare tick .. a crackle with falls over each other), FALL how long a whistler falls (half a beat .. five), TONES the plasma's chord, HISS the radio wind.
 * What a radio hears above the air: lightning is a tick; its wave runs out along the earth's field and comes back as a whistler, high parts first: f = (D / t)^2, a fall that gets slower and slower. It
 * bounces and returns, longer, weaker and rougher each time. Here every fall ends on the held note (KEY), on BEAT lines it lands on the line; a kick may be the lightning, once in two bars at most */
#define AT_SMALL __attribute__((noinline, minsize))
static AT_SMALL int32_t at_pow(int32_t p) { return (int32_t)pitch_inc((uint32_t)p & 2047u); }   /* (never outside its table) */
/* one whistler: d goes in a line from sqrt(f1 / f0) to 1, the pitch is f1 / d^2 */
static AT_SMALL void at_fall(atmos_t *S, at_spv_t *w, int32_t *b)
{
    int32_t x = 5120 - w->top, y, d;                    /* x: 1024 for the first, 2048 .. 4096 for the returns */
    if (!w->top)
        return;
    if (w->wait) {
        if (--w->wait)
            return;
        y = ((220 + ((S->k[1] * S->k[1]) >> 19)) * (x + (S->gt >> 14))) >> 10;   /* how long: the knob, more with each return, and no two alike (the wind's next strength, 160 .. 1010) */
        if (S->beat && (uint32_t)(S->togo - y % S->per) > 3u) {   /* it starts where it will land on a line */
            w->wait = 1;
            return;
        }
        d = at_key(S, S->root + 160 + (int32_t)at_rnd(S, (uint32_t)x >> 4));   /* the first lands on the held note's octave, the returns on the fifth and the octave above it too */
        at_tune(&w->t, (uint32_t)at_pow(d), 1);
        w->end = w->t.k << 15;
        d = at_pow(1804 + ((d - 1590 + (S->rng >> 26)) >> 1)) >> 14;   /* (pitch_inc is 2^29 at 1804: 2^x) */
        w->d = d << 15;
        w->v = ((32768 - d) << 15) / y + 1;
    }
    d = w->d >> 15;
    y = -w->a >> 9;
    if (d < 32768) {
        w->d += w->v;
        w->t.k = (int16_t)(w->end / ((d * d) >> 15));
        y = (((w->top * (43700 - d)) >> 10) - w->a) >> 5;   /* (loudest at its start, 9 dB less where it lands) */
    }
    w->a += y;
    y = w->a >> 5;
    at_run(&w->t, y + ((y * (((S->rng >> 16) * x) >> 15)) >> 13), b);
    if (!y && d >> 15) {                                /* it is over: the next return, or none */
        w->top -= 1024;
        w->wait = 200 + (int32_t)((uint32_t)S->rng >> 22);
    }
}
/* one of the plasma's tones: noise a few Hz wide; it wanders on its own from chord tone to chord tone, and one time in four it rings: a steady part in its noise */
static AT_SMALL void at_line(atmos_t *S, at_spv_t *l, int32_t i, int32_t *b)
{
    int32_t a = l->to & 3;
    l->n += ((int32_t)at_rnd(S, 65536) - 32768 + ((a * a) << 8) - l->n) >> 7;
    if (!((S->n + (uint32_t)i) & 3u)) {
        if (!(S->rng & 1023))
            l->to = (S->rng << 16) >> 26;
        a = (at_key(S, S->root + 100 * i + 2 * l->to) - S->root) << 8;
        l->p += (a - l->p + 63) >> 6;
        at_tune(&l->u, (uint32_t)at_pow(S->root + (l->p >> 8)), !(l->u.a >> 1));   /* (its circle starts anew when it is silent: it keeps its size for hours) */
    }
    at_run(&l->u, mulq15(l->n, S->k[2] - ((S->k[2] * i) >> 3)), b);
}
static AT_SMALL void at_space(atmos_t *S, int32_t *b)
{
    at_space_t *R = &S->u.space;
    at_spv_t *v = R->v, *idle = 0;
    int32_t i, x, y, g = at_wind(S, 9000), r = (int32_t)((uint32_t)S->rng >> 17);
    for (i = 0; i < 4; i++, v++) {
        if (!v->top || (S->hit && !v->a))               /* (a new note may take one that waits to return) */
            idle = v;
        at_fall(S, v, b);
        at_line(S, v, i, b);
    }
    /* the lightning: ticks, and the strikes that start a whistler */
    x = R->e >> 2;
    if (r < 8 + (mulq15(S->k[0], g) >> 7))
        x = 9000 >> (S->rng & 7);
    if (S->hit || (--R->next < 0 && (S->line || S->kick || R->next < -700))) {   /* one that is due waits half a second for a kick, and rests two bars after it */
        S->hit = 0;
        i = 32767 - S->k[0];
        i = 900 + mulq15(i, i);
        R->next = (i >> 1) + (int32_t)at_rnd(S, (uint32_t)i) + (S->kick << 6);
        x = 14000;
        if (idle) {
            idle->top = 4096;
            idle->wait = 300 + (S->rng & 255);
        }
    }
    R->e = x;
    /* the noise: the hiss (200 Hz .. 0.5 to 1.3 kHz, it swells like surf) and the ticks (its bright side) */
    y = mulq15(mulq15(S->k[3], S->k[3]), g);
    g = 60 + (g >> 8);
    for (i = 0; i < (int32_t)CTL; i++) {
        R->l1 += (((at_white(S) >> 1) - R->l1) * 14) >> 5;
        R->l2 += ((R->l1 - R->l2) * g) >> 10;
        R->l3 += ((R->l2 - R->l3) * 29) >> 10;
        *b++ += ((R->l2 - R->l3) * y + (R->l1 - R->l2) * x) >> 13;
    }
}
