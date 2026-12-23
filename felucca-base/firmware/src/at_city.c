/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS, the city: traffic, a plane (eng_atmos.c is the frame).
 * Both are one thing: something goes past on a straight line. How loud it is, its Doppler fall, its place from left to right and the plane's ground echo all come from one curve (at_pass).
 * Everything here is made at half the rate; levels stand still for a block (they move so slowly that no step is heard) */
#define AT_HALF (S->u.city.h)                            /* (the same place in both scenes' state) */
#define AT_END 3                                        /* (further away than this it is not heard) */
/* the pass: x is the way to the closest point in units of its distance (1 << 20, negative before it). Gives how near it is, 1 / sqrt(1 + x x), Q15, and in AT_HALF.s where on the line, -32767 .. 32767 */
static const uint16_t AT_NEAR[AT_END * 4 + 2] = {32767, 31790, 29309, 26214, 23170, 20470, 18176, 16257, 14654, 13308, 12170, 11198, 10362, 9637};
AT_FN int32_t at_pass(atmos_t *S, int32_t x)
{
    int32_t a, u;
    const uint16_t *t;
    if (x < -(AT_END << 20))                             /* (never more than AT_END) */
        x = -(AT_END << 20);
    a = x < 0 ? -x : x;
    t = &AT_NEAR[a >> 18];
    u = t[0] - (((t[0] - t[1]) * (a >> 8 & 1023)) >> 10);
    AT_HALF.s = ((x >> 8) * u) >> 12;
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
    if (m < t)                                          /* (in one go: slow and far on 1/16 lines it is 370 of them) */
        m += (t - m + S->per - 1) / S->per * S->per;
    return m;
}
/* the Doppler fall as a phase step (half the rate): from d above pitch p (1/16 semitone) to p, there once it is gone */
static __attribute__((noinline)) uint32_t at_fall(const atmos_t *S, int32_t p, int32_t d)
{
    return pitch_inc((uint32_t)(p + ((d * (32767 - AT_HALF.s)) >> 16))) << 1;   /* (every pitch here is between note 30 and 70: no clamp) */
}
/* the held note's root next to 100 Hz (the mains' hum, propeller blades, a grown-up's ear over the ground), as far as KEY pulls */
AT_FN int32_t at_mains(const atmos_t *S)
{
    return 693 + mulq15r((S->root + 555) % 192 - 96, S->key);
}
/* an engine: a round wave that bends itself towards a saw, a little more when it is loud, its four strokes not equally strong */
AT_FN void at_motor(atmos_t *S, at_motor_t *m, uint32_t inc, int32_t a)
{
    int32_t *x = AT_HALF.x, y = m->y, br = 12000 + (a >> 1), t;
    uint32_t ph = m->q << 2;
    a = (a * (int32_t)(8 - (m->q >> 30))) >> 3;
    m->q += inc << 2;                                    /* (a quarter of the 16 samples' way) */
    do {
        ph += inc;
        t = (int32_t)(ph + (uint32_t)(y * br)) >> 16;
        y = (y + ((t * (32768 - (t < 0 ? -t : t))) >> 13)) >> 1;
        *x += (y * a) >> 15;
    } while (++x < AT_HALF.x + CTL / 2);
    m->y = y;
}
/* the noise up to the pitch of a phase step, which it stresses the more the higher q */
AT_FN void at_band(atmos_t *S, at_band_t *z, uint32_t inc, int32_t a)
{
    int32_t f = (int32_t)((inc >> 17) * 25u >> 2), *x = AT_HALF.x, z0 = z->z0, z1 = z->z1, q = z->q, i;
    for (i = CTL / 2; i; i--) {
        z1 += (f * (x[-(int32_t)CTL / 2] - z0 - (z1 >> q))) >> 15;
        z0 += (f * z1) >> 15;
        *x++ += (z0 * a) >> 14;
    }
    z->z0 = z0;
    z->z1 = z1;
}
/* starts the block: its noise, and what the air does of it, a dark side (the louder, the less dark) and a bright side */
AT_FN void at_roar(atmos_t *S, int32_t lo, int32_t hi)
{
    int32_t *n = AT_HALF.n, z0 = AT_HALF.z[0], z1 = AT_HALF.z[1], z2 = AT_HALF.z[2], k = 2000 + (lo >> 3);
    uint32_t r = AT_HALF.r;
    do {
        r = r * 196314165u + 12345u;
        *n = (int32_t)r >> 18;
        z0 += (*n - z0) >> 1;
        z1 += (z0 - z1) >> 2;
        z2 += ((z1 - z2) * k) >> 15;
        n[CTL / 2] = (z2 * lo + (z0 - z1) * hi) >> 13;
    } while (++n < AT_HALF.x);
    AT_HALF.z[0] = z0;
    AT_HALF.z[1] = z1;
    AT_HALF.z[2] = z2;
    AT_HALF.r = r;
}

/* CITY: TRAFFIC a car now and then .. a stream, SPEED how fast they are, and with it how far their pitch falls (hardly, two .. seven semitones, as in nature), FAR at the kerb .. behind the houses, WET a dry road .. rain spray that hangs in the air.
 * Under them a far road that breathes and the hum of the mains. A car's fall ends on the held note or its fifth (KEY), and on BEAT lines it is right beside you */
AT_FN void at_city(atmos_t *S, int32_t *b)
{
    at_city_t *C = &S->u.city;
    at_car_t *c = &C->car[C->nc % AT_CARS];
    int32_t t, u, s, hiss = 0, pan = 0, w = at_wind(S, 9000), v = at_way(S->k[2], S->k[1]);
    uint32_t r;
    t = (AT_END << 20) / v;
    s = (32767 - S->k[0]) >> 8;
    s *= s * 5;
    if (C->next > t + S->per + 2100 + s)                /* (a knob was turned: not the old, long wait) */
        C->next = t;
    if (S->hit || (--C->next <= t && c->t <= t >> 2)) {  /* the next car: it is heard long before it is here (a note calls one that is nearly here) */
        u = S->hit ? t >> 2 : t;
        if (S->hit || !(C->nc & 3))                      /* (they come in bunches: the first one on the BEAT line, three close behind it, then a gap) */
            u = at_meet(S, u);
        S->hit = 0;
        c->p = 560 + (S->rng & 255);                     /* (a lorry .. a small one) */
        c->dir = S->rng >> 31 | 1;
        c->t = u + t;
        C->nc++;
        C->next = u + 500 + (int32_t)at_rnd(S, C->nc & 3 ? 1600 : (uint32_t)s);
    }
    at_roar(S, mulq15(w, 8500 + (S->k[0] >> 1)), C->hi);
    at_motor(S, &C->hum, at_fall(S, at_mains(S), 0), (40000 - w) >> 5);
    for (c = C->car; c < C->car + AT_CARS; c++) {
        if (c->t)
            c->t--;
        if (c->t > 2 * t + S->per)                      /* (the same for one that is still far out of earshot) */
            c->t = C->next = 0;
        u = at_pass(S, (AT_END << 20) - c->t * v);
        c->e += (((u - 10362) * ((46000 - S->k[2]) >> 2) >> 12) - c->e) >> 5;
        pan += c->dir * ((AT_HALF.s * c->e) >> 14);
        r = at_fall(S, at_land(S, c->p), ((mulq15(S->k[1], S->k[1]) * 7) >> 11) + (c->p & 15)) + (uint32_t)((S->f - 24000) * 16);
        c->ring -= c->ring >> 9;                        /* (the engine goes slower than the tyres: its fall has just arrived on the note when the car is past) */
        if (c->ring < c->e)
            c->ring = c->e;
        at_motor(S, &c->m, r, mulq15(c->ring, 3000 + (S->key >> 3)));
        at_band(S, &c->tyre, r << 3, c->e);              /* the tyres: the noise under a line three octaves up that falls with the engine */
        hiss += (c->e * u) >> 8;
    }
    S->pan = pan;
    if (hiss > 16000000)                                /* (two cars beside you at once: no wetter than that) */
        hiss = 16000000;
    if (hiss > C->wet)
        C->wet = hiss;
    C->wet -= C->wet >> 10;
    C->hi = (hiss >> 12) + ((mulq15((C->wet >> 8) + 1000, S->k[3]) * S->k[3]) >> 14);
    at_up(C->h.x, 1, &C->h.y, b);
}

/* PLANE: JET two propellers .. a jet, from the middle up with its turbine, HEIGHT over the roof, quick and loud .. high up, slow and dull, HOLLOW a plain roar .. deep and ringing,
 * HOLD it passes .. it slows down overhead .. it hangs there, a drone, until the knob comes back.
 * The roar and its echo from the ground make a hollow tone that falls while the plane comes and rises again when it goes: straight overhead it is on the held note (KEY). The two propellers are never
 * quite in step: they beat once in a BEAT line, and they fall from the fifth or the octave above to the note */
AT_FN void at_plane(atmos_t *S, int32_t *b)
{
    at_plane_t *P = &S->u.plane;
    int32_t *x = P->h.x, k, t, u, s, a, h, v = at_way(S->k[1], 16000), lead = (AT_END << 20) / v;
    uint32_t r;
    a = (AT_END << 20) - P->t * v;
    if (S->k[3] < 31000 || (uint32_t)a >> 19)            /* (HOLD all the way up: it stays where it is, just past overhead) */
        P->t--;
    if (P->t < 0 || P->t > 3 * lead + S->per || (S->hit && (uint32_t)(a + (3 << 19)) > 5u << 19)) {
        P->t = lead + at_meet(S, S->hit ? lead >> 1 : lead + (S->beat ? 0 : (int32_t)at_rnd(S, (uint32_t)lead)));
        P->dir = S->rng >> 31 | 1;
    }
    S->hit = 0;
    a = clamp(a, -(AT_END << 20), AT_END << 20);
    h = 32767 - mulq15(S->k[3], 32767 - (((a < 0 ? -a : a) * 85) >> 13));   /* (HOLD: the nearer, the slower) */
    P->u += (at_pass(S, ((a >> 6) * h) >> 9) - P->u) >> 4;
    u = P->u;
    s = P->h.s;
    S->pan = P->dir * mulq15(s, u);
    a = mulq15(mulq15(mulq15(u, u) - 3277, 22000 - (S->k[1] >> 1)), at_wind(S, 20000));
    h = mulq15(a, 20000 + (S->k[0] << 1));
    at_roar(S, 10000 + ((h * (32767 + (s >> 1))) >> 14), mulq15(h, u - (s >> 2)));   /* (the bright side goes ahead of it, the rumble stays behind) */
    k = at_mains(S);
    r = at_fall(S, k, at_key(S, k + 144) - k);
    h = (a * (32767 - S->k[0])) >> 14;
    at_motor(S, &P->m[0], r, h);
    at_motor(S, &P->m[1], r + (1u << 28) / (uint32_t)(S->per ? S->per : 2200), h >> 1);
    h = S->k[0] - 14000;
    h = h < 0 ? 0 : (mulq15(a, h) * (32767 - s)) >> 16;      /* the turbine: two narrow bands, the note three octaves up and the fifth under it, heard from the front */
    P->whine[0].q = P->whine[1].q = 5;
    at_band(S, &P->whine[0], r << 3, h);
    at_band(S, &P->whine[1], r * 6u, h);
    t = (int32_t)(((0xFFFFFFFFu / (at_fall(S, k, 0) >> 6)) * (uint32_t)u) >> 7);   /* the echo's delay, Q14: a whole wave of the note overhead, less when the plane is low in the sky */
    a = mulq15(S->key, 5000 + ((S->k[2] * 5) >> 3)) >> 3;
    do {
        r = P->w++;
        h = P->d[(r - (uint32_t)(t >> 14)) % AT_COMB];
        h += ((P->d[(r - 1u - (uint32_t)(t >> 14)) % AT_COMB] - h) * ((t & 16383) >> 4)) >> 10;
        P->wet += ((h - P->wet) * 11) >> 5;
        P->d[r % AT_COMB] = *x + (((P->wet >> 3) * a) >> 9);
        *x += ((P->wet >> 4) * (S->k[2] >> 8)) >> 3;
    } while (++x < P->h.x + CTL / 2);
    at_up(P->h.x, 1, &P->h.y, b);
}
