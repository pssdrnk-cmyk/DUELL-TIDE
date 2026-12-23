/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: the state of the sea (at_sea.c), all zero when the scene starts */
typedef struct {
    int32_t st, left;                                   /* the part of its life (AT_SEA's row), the blocks left in it */
    int32_t v[3];                                       /* its level, the top and the bottom of its noise, on their way */
    int32_t lp, lp2, hp;                                /* the noise's three poles */
    int32_t a, e, f, h;                                 /* the level of the last block; the lumps in it; its level a moment ago; the height of the wave */
} at_wave_t;
typedef struct {
    int32_t cur, set, boom;                             /* the wave that breaks next; where the set is; the blocks to the thump */
    int32_t z[3][3];                                    /* the stones' ring and the hollow's two: pitch and state */
    int32_t y;                                          /* the half rate's last sample */
    at_wave_t w[2];
    int32_t x[CTL];                                     /* the block's noise, then the rings at half the rate */
} at_sea_t;
