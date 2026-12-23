/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: the state of the city and the plane (at_city.c), all zero when the scene starts */
typedef struct {                                        /* what both have in front: the block as it is made, at half the rate */
    int32_t n[CTL / 2], x[CTL / 2];                     /* the noise; the sound */
    int32_t z[3], y;                                    /* the air's poles; the last sample */
    uint32_t r;                                         /* the noise's generator */
    int32_t s;                                          /* where on its line the last thing asked for is (at_pass) */
} at_half_t;
typedef struct {
    uint32_t q;                                         /* its phase, once round in four strokes */
    int32_t y;                                          /* the last sample (it bends the next) */
} at_motor_t;
typedef struct { int32_t z0, z1, q; } at_band_t;        /* a two-pole band; how narrow (0: wide) */
#define AT_CARS 4u
typedef struct {
    int32_t t, e, ring;                                 /* the blocks until it is gone (0: it is); how loud it is, Q15, and its engine */
    int32_t p, dir;                                     /* its own pitch (1/16 semitone); 1 from left to right, -1 the other way */
    at_band_t tyre;
    at_motor_t m;
} at_car_t;
typedef struct {
    at_half_t h;
    at_motor_t hum;
    int32_t next, wet, hi;                              /* the blocks to the next car beside you; the spray in the air; how loud the bright side is */
    uint32_t nc;                                        /* the car whose turn it is */
    at_car_t car[AT_CARS];
} at_city_t;
#define AT_COMB 512u
typedef struct {
    at_half_t h;
    int32_t t, u, dir, wet;                             /* the blocks until it is gone; how near it is, smoothed; its way; the echo's pole */
    at_motor_t m[2];
    at_band_t whine[2];
    uint32_t w;
    int32_t d[AT_COMB];                                 /* the way to the ground and back */
} at_plane_t;
