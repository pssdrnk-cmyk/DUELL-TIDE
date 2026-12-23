/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: each scene's own state (eng_atmos.c atmos_t.u), all zero when the scene starts */
#define AT_DROPS 6u
typedef struct {
    at_tone_t drop[AT_DROPS];
    int16_t dec[AT_DROPS], top[AT_DROPS];               /* what a drop's level loses a block (Q15); the level it starts at (0: it has) */
    int32_t lp;
    int16_t e1, e2;                                     /* the levels of the dark and the bright noise */
    uint8_t nd;
} at_rain_t;
typedef struct {
    int32_t z[6], y, w, lp, lp2;                             /* the body's band and the two edges'; the half rate's last sample; the strength; the leaves' two poles */
    int16_t fk[2], e, ct, cl;                           /* the edges' coefficients; the leaves' level, the blocks to a crackle and how loud it is */
    uint8_t cn, alt;
} at_wind_t;
#define AT_BUGS 7u
typedef struct {
    at_tone_t v[AT_BUGS];
    int16_t t[AT_BUGS], n[AT_BUGS], s[AT_BUGS];         /* the blocks to the next pulse, the pulses left in the chirp, the level as heard from afar */
    int32_t lp, hp, shift, hush, calm, since;           /* the air's band; KEY's move of the swarm; the silence after a kick left, how used to it they are, the time without one */
} at_bugs_t;
typedef struct { int32_t x; } at_city_t;
typedef struct { int32_t x; } at_plane_t;
typedef struct { int32_t x; } at_sea_t;
typedef struct { int32_t x; } at_whale_t;
typedef struct { int32_t x; } at_sonar_t;
typedef struct { int32_t x; } at_space_t;
typedef struct { int32_t x; } at_odd_t;
