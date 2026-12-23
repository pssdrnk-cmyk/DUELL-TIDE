/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: the state of the uncanny voice and the endless climb (at_odd.c), all zero when the scene starts */
typedef struct {
    uint32_t ph;                                        /* a tone's phase */
    int32_t inc, v, z[2];                               /* its step (half rate), its last sample; the resonance that goes with it (at_res) */
} at_reed_t;
typedef struct {
    int32_t inc, y;                                     /* the throat's step (half rate); the half rate's last sample */
    int32_t m, to, alt;                                 /* the mouth: where it is between the two ends of its way (Q25), where it goes (Q15), which end that is */
    int32_t e, n, fl, slow;                             /* the voice's level; the breath's noise; the flutter; a turn of 6 s */
    at_reed_t r;
    struct { int32_t z[2], p; } f[3];                   /* the mouth's three resonances, and where each is (1/16 semitone, Q8) */
} at_odd_t;
typedef struct {
    int32_t y, low, cnt;                                /* the half rate's last sample; the note, folded; the BEAT lines this step still waits for */
    uint32_t t, goal, pos[2];                           /* where the climb is: 2^29 a step, 2^30 an octave, four octaves a turn; the step it is on its way to (BEAT); where each layer is */
    at_reed_t r[7];                                     /* the note that stays; the climbs' tones, four and two */
    int32_t x[2][CTL / 2];                              /* the rich note, and what is heard */
} at_climb_t;
