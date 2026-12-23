/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: the state of the whales and the submarine (at_deep.c), all zero when the scene starts */
#define AT_SEA_N 4096u
typedef struct {
    int32_t lp, y;                                      /* the loop's dark side, the last sample drawn */
    uint32_t p;
    int16_t d[AT_SEA_N];
} at_water_t;
typedef struct {
    uint32_t ph;                                        /* half the pitch: the period it doubles into when it is rough */
    int32_t inc, t, dt, a, s, z0, z1, y;                /* the step (it glides), where the call is (2^20 its end, 0 none) and how fast it goes, level, last sample, the throat's band, the half rate's last sample */
    int32_t wait, i, d, u;                              /* blocks to the next call (1: it waits for the line), its place in the phrase, where this one lands from the held note (1/16 semitone, as in nature), which it is */
    uint32_t r;                                         /* the phrase: two bits a call */
    at_water_t w;
} at_whale_t;
#define AT_PINGS 10u
typedef struct {
    at_tone_t v;
    int32_t top, p, wait;                               /* the level it follows down, its pitch, the blocks until it starts */
} at_echo_t;
typedef struct {
    int32_t bend, load, slip;                           /* the ping's sweep; the creak: the slips left in it, the blocks to the next */
    at_echo_t o[AT_PINGS];
    at_water_t w;
} at_sonar_t;
