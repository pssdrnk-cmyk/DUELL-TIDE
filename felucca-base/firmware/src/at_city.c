/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the city: traffic, a plane (eng_atmos.c is the frame).
 * Both are one thing: something goes past on a straight line. How loud it is, its Doppler fall, its place from left to right and the plane's ground echo all come from one curve (at_pass).
 * Everything here is made at half the rate; levels stand still for a block (they move so slowly that no step is heard) */
#define AT_HALF (S->u.city.h)                            /* (the same place in both scenes' state) */
#define AT_FN static __attribute__((noinline, minsize))

#define AT_END 3                                        /* (further away than this it is not heard) */
/* the pass: x is the way to the closest point in units of its distance (1 << 20, negative before it). Gives how near it is, 1 / sqrt(1 + x x), Q15, and in AT_HALF.s where on the line, -32767 .. 32767 */
static const uint16_t AT_NEAR[AT_END * 4 + 1] = {32767, 31790, 29309, 26214, 23170, 20470, 18176, 16257, 14654, 13308, 12170, 11198, 10362};
AT_FN int32_t at_pass(atmos_t *S, int32_t x)
{
    int32_t a = x < 0 ? -x : x, u;
    const uint16_t *t;
    if (a >= AT_END << 20)
        a = (AT_END << 20) - 1;
    t = &AT_NEAR[a >> 18];
    u = t[0] - (((t[0] - t[1]) * (a >> 8 & 1023)) >> 10);
    a = ((a >> 8) * u) >> 12;
    AT_HALF.s = x < 0 ? -a : a;
    return u;
}
/* how far it comes in a block (1 << 20 as above), from the knobs for the distance and the speed */
AT_FN int32_t at_way(int32_t far, int32_t fast)
{
    far >>= 10;
    return (13000 + fast) / (12 + ((far * far) >> 3));
}
/* the blocks to the first BEAT line that is at least t away (FREE: t) */
AT_FN int32_t at_meet(const atmos_t *S, int32_t t)
{
    int32_t m = S->togo;
    if (!S->per)
        return t;
    while (m < t)
        m += S->per;
    return m;
}
/* the Doppler fall as a phase step (half the rate): from d above pitch p (1/16 semitone) to p, there once it is gone */
AT_FN uint32_t at_fall(atmos_t *S, int32_t p, int32_t d)
{
    uint32_t i = at_inc(p);
    return (i + ((((at_inc(p + d) - i) >> 12) * (uint32_t)((32767 - AT_HALF.s) >> 1)) >> 3)) << 1;
}
/* the held note's root next to 100 Hz (the mains' hum, propeller blades, a grown-up's ear over the ground), as far as KEY pulls */
AT_FN int32_t at_mains(const atmos_t *S)
{
    return 693 + mulq15((S->root + 555) % 192 - 96, S->key + (S->key >> 14));
}
/* an engine: a sine that bends itself towards a saw, a little more when it is loud, its four strokes not equally strong */
AT_FN void at_motor(atmos_t *S, at_motor_t *m, uint32_t inc, int32_t a)
{
    int32_t *x = AT_HALF.x, *e = x + CTL / 2;
    do {
        m->ph += inc;
        if (m->ph < inc)
            m->n++;
        m->y = (m->y + sine_i(m->ph + (uint32_t)(m->y * (12000 + (a >> 1))))) >> 1;
        *x += (((m->y * (int32_t)(8 - (m->n & 3u))) >> 3) * a) >> 15;
    } while (++x < e);
}
/* the noise up to the pitch of a phase step, which it stresses the more the higher q */
AT_FN void at_band(atmos_t *S, at_band_t *z, uint32_t inc, int32_t a)
{
    int32_t f = (int32_t)(((inc >> 17) * 6434u) >> 10), *x = AT_HALF.x;
    do {
        z->z1 += (f * (x[-(int32_t)CTL / 2] - z->z0 - (z->z1 >> z->q))) >> 15;
        z->z0 += (f * z->z1) >> 15;
        *x += (z->z0 * a) >> 14;
    } while (++x < AT_HALF.x + CTL / 2);
}
/* starts the block: its noise, and what the air does of it, a dark side (two poles, k the lower one) and a bright side */
AT_FN void at_roar(atmos_t *S, int32_t k, int32_t lo, int32_t hi)
{
    int32_t *n = AT_HALF.n, *z = AT_HALF.z;
    do {
        *n = (int32_t)noise32(&S->rng) >> 18;
        z[0] += ((*n - z[0]) * 5) >> 3;
        z[1] += ((z[0] - z[1]) * 9) >> 5;
        z[2] += ((z[1] - z[2]) * k) >> 15;
        n[CTL / 2] = (z[2] * lo + (z[0] - z[1]) * hi) >> 13;
    } while (++n < AT_HALF.x);
}

/* CITY: TRAFFIC a car now and then .. a stream, SPEED how fast they are, and with it how far their pitch falls (hardly .. seven semitones, as in nature), FAR at the kerb .. behind the houses, WET a dry road .. rain spray that hangs in the air.
 * Under them a far road that breathes and the hum of the mains. A car's fall ends on the held note or its fifth (KEY), and on BEAT lines it is right beside you */
AT_FN void at_city(atmos_t *S, int32_t *b)
{
    at_city_t *C = &S->u.city;
    at_car_t *c = &C->car[C->nc % AT_CARS];
    int32_t t, u, s, hiss = 0, pan = 0, w = at_wind(S, 9000), v = at_way(S->k[2], S->k[1]);
    uint32_t r;
    t = (AT_END << 20) / v;
    if (S->hit || (--C->next <= t && c->t <= t >> 2)) {  /* the next car: it is heard long before it is here (a note calls one that is nearly here) */
        u = at_meet(S, S->hit ? t >> 2 : t);
        S->hit = 0;
        r = noise32(&S->rng);
        c->p = 560 + (int32_t)(r & 255u);                /* (a lorry .. a small one) */
        c->dir = (int32_t)(r >> 30 & 2u) - 1;
        c->t = u + t;
        C->nc++;
        s = (32767 - S->k[0]) >> 8;
        s = 700 + s * s;
        C->next = u + (s >> 1) + (int32_t)at_rnd(S, (uint32_t)s);
    }
    at_roar(S, 2200 + (w >> 4), mulq15(w, 7500 + (S->k[0] >> 1)), C->hi);
    at_motor(S, &C->hum, at_inc(at_mains(S)) << 1, (40000 - w) >> 5);
    for (c = C->car; c < C->car + AT_CARS; c++) {
        if (c->t)
            c->t--;
        u = at_pass(S, (AT_END << 20) - c->t * v);
        c->e += (((u - 10362) * ((40000 - S->k[2]) >> 2) >> 12) - c->e) >> 5;
        pan += c->dir * ((AT_HALF.s * c->e) >> 14);
        r = at_fall(S, at_key(S, c->p), ((S->k[1] * 3) >> 10) + (c->p & 15)) + (uint32_t)((S->f - 24000) << 4);
        at_motor(S, &c->m, r, mulq15(c->e, 3000 + (S->key >> 4)));
        at_band(S, &c->tyre, r << 3, c->e);              /* the tyres: the noise under a line three octaves up that falls with the engine */
        hiss += (c->e * u) >> 8;
    }
    S->pan = pan;
    C->wet += (hiss - C->wet) >> (hiss > C->wet ? 5 : 10);
    C->hi = (hiss >> 12) + mulq15(mulq15((C->wet >> 8) + 1500, S->k[3]), S->k[3]);
    at_up(C->h.x, 1, &C->h.y, b);
}

/* PLANE: JET a propeller .. a jet, HEIGHT over the roof, quick and loud .. high up, slow and dull, SPEED, and with it how far the pitch falls, WHINE the turbine.
 * The roar and its echo from the ground make a hollow tone that falls while the plane comes and rises again when it goes: straight overhead it is on the held note (KEY). The two propellers are never
 * quite in step: they beat once in a BEAT line, and they fall from the fifth or the octave above to the note */
AT_FN void at_plane(atmos_t *S, int32_t *b)
{
    at_plane_t *P = &S->u.plane;
    int32_t *x = P->h.x, k, t, u, s, a, h, v = at_way(S->k[1], S->k[2]), lead = (AT_END << 20) / v;
    uint32_t r;
    a = (AT_END << 20) - P->t * v;
    if (--P->t < 0 || (S->hit && (uint32_t)(a + (3 << 19)) > 5u << 19)) {
        P->t = lead + at_meet(S, S->hit ? lead >> 1 : S->beat ? lead : lead + (int32_t)at_rnd(S, (uint32_t)lead));
        P->dir = (int32_t)(noise32(&S->rng) >> 30 & 2u) - 1;
    }
    S->hit = 0;
    P->u += (at_pass(S, a) - P->u) >> 4;
    u = P->u;
    s = P->h.s;
    S->pan = P->dir * mulq15(s, u);
    a = mulq15(mulq15(mulq15(u, u) - 3277, 44000 - S->k[1]), at_wind(S, 20000));
    h = mulq15(a, 24000 + S->k[0]);
    at_roar(S, 4500, 10000 + h + mulq15(h, s >> 1), mulq15(h, u - (s >> 2)) >> 1);   /* (the bright side goes ahead of it, the rumble stays behind) */
    k = at_mains(S);
    r = at_fall(S, k, at_key(S, k + 80 + (S->k[2] >> 8)) - k);
    h = mulq15(a, 32767 - S->k[0]);
    at_motor(S, &P->m[0], r, h);
    at_motor(S, &P->m[1], r + (1u << 28) / (uint32_t)(S->per ? S->per : 2200), h >> 1);
    h = mulq15(mulq15(a, S->k[3]), 32767 - s) >> 3;      /* the turbine: two narrow bands a fifth apart, heard from the front */
    P->whine[0].q = P->whine[1].q = 5;
    at_band(S, &P->whine[0], r << 3, h);
    at_band(S, &P->whine[1], r * 12u, h);
    t = (int32_t)(((0xFFFFFFFFu / (at_inc(k) >> 5)) * (uint32_t)u) >> 7);   /* the echo's delay, Q14: a whole wave of the note overhead, less when the plane is low in the sky */
    do {
        r = P->w++;
        h = P->d[(r - (uint32_t)(t >> 14)) % AT_COMB];
        h += ((P->d[(r - 1u - (uint32_t)(t >> 14)) % AT_COMB] - h) * ((t & 16383) >> 4)) >> 10;
        P->wet += ((h - P->wet) * 11) >> 5;
        P->d[r % AT_COMB] = *x + mulq15(P->wet, S->key >> 1);
        *x += (P->wet * 5) >> 3;
    } while (++x < P->h.x + CTL / 2);
    at_up(P->h.x, 1, &P->h.y, b);
}
