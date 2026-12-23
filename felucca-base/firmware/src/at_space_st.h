/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS: the state of space (at_space.c), all zero when the scene starts */
typedef struct {
    at_tone_t u, t;
    /* the whistler t */
    int32_t d, v, a;                                    /* the place in the law (Q30, 1: landed), its step; the level, Q15 << 5 */
    int32_t wait, end, top;                             /* blocks before it starts; the step of the note it lands on; its loudest, 4096 for the first, 1024 less each return (0: the voice is free) */
    /* the plasma's tone u */
    int32_t p, n, to;                                   /* its pitch now, from the root, 1/4096 semitone; its noise; where it wanders to */
} at_spv_t;
typedef struct {
    int32_t l1, l2, l3, e, next;                        /* the noise's three poles; the ticks' level; blocks to the next strike */
    at_spv_t v[4];
} at_space_t;
