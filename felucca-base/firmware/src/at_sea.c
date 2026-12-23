/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the sea (eng_atmos.c is the frame).
 * SEA: SWELL small quick waves .. big slow ones, BREAK it only heaves .. it topples and crashes, PEBBLES sand .. shingle that the water drags back, FAR at your feet .. a breath from behind the dunes.
 * Two waves, each a noise between a top and a bottom that lives through AT_SEA's rows: the next one builds while the last still runs back. They come in sets of eight, small ones,
 * then higher ones up to the big one. Under the curl is a tube of air, closed at one end: it booms at its root and three times that, blown by how fast the wave grows (so it hums while the wave stands up).
 * KEY tunes it to the held note and pulls the stones onto the note's root and fifth; on BEAT lines the waves break exactly there, a new note breaks one at once */
static const uint8_t AT_SEA[8][4] = {                   /* where to: level (1/4 dB), top and bottom of the noise (half semitones); how long the next row lasts: 1/256 of the time between two waves, 0: it waits */
    {86, 154, 118, 60},                                 /* it drags back over the stones .. */
    {50, 142, 80, 0},                                   /* .. and is gone: the sea far out */
    {116, 158, 90, 4},                                  /* the next one builds (a third of the time) .. */
    {106, 142, 100, 0},                                 /* .. leans over, a short hush .. */
    {126, 171, 60, 36},                                 /* .. breaks (BREAK adds up to 32 and 64 to the first two) .. */
    {92, 137, 80, 70},                                  /* .. crashes (here too) .. */
    {90, 232, 190, 24},                                 /* .. runs up the beach: softer and brighter .. */
    {54, 200, 160, 56},                                 /* .. stands still */
};
/* *v goes to `to` (1/16 semitone, or 1/32 dB) in `left` blocks; what it is now, as a filter's step (Q15) or a level */
static __attribute__((noinline)) int32_t at_go(int32_t *v, int32_t to, int32_t left)
{
    *v += ((to << 8) - *v) / left;
    return (int32_t)(pitch_inc((uint32_t)*v >> 8) >> 12) * 6434 >> 15;
}
/* one wave for one block, added to b; how fast it grows is what blows into the hollow */
static __attribute__((noinline)) int32_t at_wave(atmos_t *S, at_wave_t *w, int32_t p, int32_t *b)
{
    at_sea_t *R = &S->u.sea;
    const uint8_t *T = AT_SEA[w->st];
    int32_t i, j, a, d, c1, c2, grow;
    if (--w->left <= 0) {
        w->left = 1;
        j = (p * T[3]) >> 8;
        if (j)
            w->left = j, w->st = (w->st + 1) & 7;
    }
    d = (w->st >> 1 == 2 ? S->k[1] >> 7 : 0) - ((S->k[3] * S->k[3]) >> 22);   /* (far off: up to 8 dB and 2.7 octaves less) */
    a = at_go(&w->v[0], T[0] * 8 + d + (w->h >> 6), w->left);
    c1 = at_go(&w->v[1], T[1] * 8 + d * 2, w->left);
    c2 = at_go(&w->v[2], T[2] * 8, w->left);
    grow = a - w->f;
    w->f += grow >> (w->st < 4 ? 6 : 7);                /* (it only hums until the wave breaks) */
    j = (int32_t)((uint32_t)S->rng >> 16);              /* (a new one every block: the noise below moves it on) */
    d = ((a * S->k[2]) >> 12) - j;
    if (w->st < 2 && d > 0) {                           /* a stone */
        R->z[0][0] = at_go(R->x, at_land(S, 1522 + (j & 255)), 1);
        R->z[0][2] += d;
    }
    w->e += (j - w->e) >> 2;
    a = mulq15(a, w->e);
    d = a - w->a;
    a = w->a << 5;
    w->a += d;
    for (j = 0; j < (int32_t)CTL; j++) {
        R->x[j] = i = (int32_t)noise32(&S->rng) >> 17;
        w->lp += ((i - w->lp) * c1) >> 15;
        w->lp2 += ((w->lp - w->lp2) * (c1 >> 2)) >> 15;
        i = w->lp2 + ((w->lp - w->lp2) >> 2);
        w->hp += ((i - w->hp) * c2) >> 15;
        a += d;
        b[j] += ((i - w->hp) * (a >> 5)) >> 9;
    }
    return grow;
}
static __attribute__((noinline)) void at_sea(atmos_t *S, int32_t *b)
{
    at_sea_t *R = &S->u.sea;
    at_wave_t *w = &R->w[R->cur];
    int32_t p = 3400 + (S->k[0] >> 1), togo = S->next, *x = R->x, due, i, j, a, d;
    if (S->beat)
        p = S->per, togo = S->togo;
    due = at_due(S, p);
    if (w->st >> 1 != 1 && (due || togo * 3 < p)) {     /* the next one stands up */
        w->st = 2;
        w->left = togo - 200;
        w->h = (S->k[0] >> 1) + (12000 >> (R->set-- & 7)) + (int32_t)((uint32_t)S->rng >> 20);
    }
    if (due) {                                          /* .. and breaks: the hollow is 35 to 80 Hz, the higher the wave the lower, or the held note at 52 to 98 */
        w->st = 4;
        w->left = 32;
        R->cur ^= 1;
        S->pan = (int32_t)((uint32_t)w->h << 18) >> 18;
        d = 832 - (w->h >> 7);                          /* (an octave up, all three rings: they run at half the rate) */
        R->z[1][0] = at_go(R->x, d + mulq15((S->root + 64) % 192 + 704 - d, S->key), 1);
        R->z[2][0] = R->z[1][0] * 3;
        R->boom = (int32_t)(div_samples(2) >> 6);      /* (a 16th later the water it threw up falls into the hollow: the thump, beside a kick on the line and not under it) */
    }
    if (R->boom && !--R->boom)
        R->z[1][1] += mulq15(mulq15(S->k[1], w->h), 32767 - ((S->k[3] * 3) >> 2)) << 2;       /* (its place, not its speed: it swells in a few ms, no jump) */
    a = at_wave(S, &R->w[0], p, b);
    a = mulq15(a + at_wave(S, &R->w[1], p, b), S->k[1]);
    for (i = 0; i < (int32_t)CTL / 2; i++) {            /* (x is one further each time: x[i] is every second one of the noise) */
        int32_t *z = R->z[0], e = 0, y = 0;
        d = (x[i] * a) >> 10;
        for (j = 0; j < 3; j++) {                       /* the stones' ring (nothing blows into it), the hollow's root, its third partial */
            z[2] += ((e - z[1] - (z[2] >> 4)) * z[0]) >> 15;
            z[1] += (z[2] * z[0]) >> 15;
            y += z[2];
            z += 3;
            e = d >> j;
        }
        *x++ = y * 4;
    }
    at_up(R->x, 1, &R->y, b);
}
