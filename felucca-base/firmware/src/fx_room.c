/* TIDE: the room behind the parts (included by fx_mix.c before the mix stages): ECHO TO ROOM, KICK DUCK, DISTANCE.
 * ECHO TO ROOM: the delay's repeats go into the reverb, so the echoes of a stab melt into a room instead of standing dry in front of it. One amount for the unit (core.h G_ER,
 * song.rm[0], a device setting; ui.c room_sync; the audio side's copy er_sel), 0..127 on the sends' scale: 127 puts the delay's return (its MIX included, the mid of PING-PONG)
 * into the reverb as a REVERB send of 100 % would put a part. 0: not run, the mix bit for bit as before.
 * One block late: the reverb of a block is handed to core 1 before the delay runs (twocore_run.c tcb_post), so what it gets is the return of the block before (fx.c dly_ret,
 * 0.7 ms). Nothing goes round: the reverb never feeds the delay, so the delay's feedback stays the only loop.
 * DUEL: bus A's echoes to bus A's reverb, bus B's to bus B's */
static volatile uint8_t er_sel;                         /* the setting now (ui_input copies it every frame): 0 off .. 127 */
static int32_t er_g;                                    /* the gain where the last block ended, Q15 */
#define ER_STEP 512                                     /* a knob's jump: at most this a block (the whole range in 47 ms), in a line inside the block */
static __attribute__((noinline)) void room_add(int32_t *send, const int32_t *ret, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    int32_t g = g0 * (1 << CTL_LOG2), s = g1 - g0;
    for (i = 0; i < n; i++) {
        g += s;
        send[i] += mulq16(ret[i], (uint32_t)(g >> CTL_LOG2) << 1);
    }
}
/* mix_sends, after the sends are final (SPACE, BYPASS) and before the buses */
static __attribute__((noinline)) void room_feed(uint32_t n)
{
    int32_t g0 = er_g, t = er_sel <= 127u ? Q15_FROM_127(er_sel) : 0;
    er_g = g0 + clamp(t - g0, -ER_STEP, ER_STEP);
    room_add(dm_split ? sa_r : send_r, dly_ret, n, g0, er_g);
    if (dm_split)
        room_add(send_r, dly_ret_b, n, g0, er_g);
}

/* KICK DUCK: the kick pushes the tails down and lets them come back, so the room breathes with it. What ducks: the delay's return and the reverb's (with their sides), not the
 * dry parts and not the chorus. What starts it: every note-on a part's SIDECHAIN channel and note names (MENU > MIDI, sc_midi: channel 10, note 36 on a new unit), whatever
 * the part's own DUCK SRC is; in STEREO and LAYER either part's, in DUEL part 1's for bus A, part 2's for bus B. One depth for the unit (core.h G_KD, song.rm[1], a device
 * setting; kd_sel): 0..100 %, 65 % = -9 dB at the kick. The way: down in 4 blocks (3 ms), back in 200 ms on a smoothstep (it lingers, then swells: no gate). A second kick on
 * the way goes down again from where it is.
 * With a part's own ducker: that one is on the part, before its sends (its dry sound and what it puts into the room); this one is on what comes back. Each path is ducked at its
 * own place once: the ring of before the kick by KICK DUCK alone, the dry sound by the part's ducker alone. ECHO TO ROOM takes the repeats as they are before the duck: they
 * go down once, in the reverb's return.
 * No kick, or 0: kd_run is 0 and nothing here runs, the mix bit for bit as without it */
typedef struct {
    int32_t x, q0, q;                                   /* how far down the envelope is (Q15); the share taken off the return where this block starts and ends (Q15) */
    int32_t hit;                                        /* on its way down: how far x goes (Q15), 0 not */
} kduck_t;
static volatile uint8_t kd_sel;                         /* the depth now (ui_input copies it every frame), % */
static volatile uint8_t kd_seen;                        /* a kick has come since the power-on: the NOTES budget charges the duck (budget.c BD_KDUCK) */
static kduck_t kd[2];                                   /* bus A (STEREO, LAYER: the one bus), bus B */
static int32_t kd_keep[CTL];
/* how much of a duck a hit of velocity v asks for, 0..65,535: a ghost note between the beats dents the sound as deep as it is loud (half at 59), from 75 on it is a kick
 * and gets all of it; between the two it takes on the rest. GROUND's rule (eng_ground.c GR_SOFT, GR_FULL): one kick, one weight for everything that listens to it */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static uint32_t kick_share(uint32_t v)
{
    return v >= 75u ? 65535u : v > 59u ? 32768u + (v - 59u) * 2048u : v * 555u;
}
#define KD_ATK 8192                                     /* a block: down in 4 */
#define KD_REL 119                                      /* and back in 276, 200 ms */
#define KD_STEP 12288                                   /* the share moves at most this a block (the depth turned while it is down) */
static __attribute__((noinline)) void room_kick(uint32_t ch, uint32_t note, uint32_t vel)
{
    uint32_t i;
    int32_t to = (int32_t)((kick_share(vel) + 1u) >> 1);
    for (i = 0; i < 2u && kd_sel; i++) {
        uint32_t k = sc_midi[2u * i + 1u];
        if (sc_midi[2u * i] == ch && (!k || k == note)) {
            kduck_t *d = &kd[dm_split ? i : 0u];
            if (to > d->hit && to > d->x)               /* (a soft one while the room is lower than it asks for changes nothing) */
                d->hit = to;
            kd_run = kd_seen = 1;
        }
    }
}
static __attribute__((noinline)) uint32_t kd_step(kduck_t *k, int32_t depth)   /* a block on; 0: at rest */
{
    int32_t x = k->x, s;
    k->q0 = k->q;
    x += k->hit ? KD_ATK : -KD_REL;
    if (k->hit && x >= k->hit)
        x = k->hit, k->hit = 0;
    k->x = x = x < 0 ? 0 : x;
    s = (int32_t)(((uint32_t)x * (uint32_t)x) >> 15);
    s = (int32_t)(((int64_t)s * (3 * 32768 - 2 * x)) >> 15);
    k->q += clamp((int32_t)(((int64_t)s * depth) >> 15) - k->q, -KD_STEP, KD_STEP);
    return (uint32_t)k->hit | (uint32_t)k->x | (uint32_t)k->q | (uint32_t)k->q0;
}
/* mix_sends, before the buses */
static __attribute__((noinline)) void room_breathe(void)
{
    int32_t d = clamp(kd_sel, 0, 100) * 32768 / 100;
    uint32_t a = kd_step(&kd[0], d), b = dm_split ? kd_step(&kd[1], d) : 0;
    if (!dm_split)
        memset(&kd[1], 0, sizeof kd[1]);
    kd_run = a | b;
}
/* x less its share: in a line over the block */
static __attribute__((noinline)) void room_sub(int32_t *x, const int32_t *a, uint32_t n, const kduck_t *k)
{
    uint32_t i;
    int32_t q = k->q0 * (1 << CTL_LOG2), s = k->q - k->q0;
    for (i = 0; i < n; i++) {
        q += s;
        x[i] -= mulq16(a[i], (uint32_t)(q >> CTL_LOG2) << 1);
    }
}
static __attribute__((noinline)) void room_side(const int32_t *sd, uint32_t n)   /* a side that is in the mix already: its share out again (left +, right -) */
{
    uint32_t i;
    int32_t q = kd[0].q0 * (1 << CTL_LOG2), s = kd[0].q - kd[0].q0;
    for (i = 0; i < n; i++) {
        int32_t d;
        q += s;
        d = mulq16(sd[i], (uint32_t)(q >> CTL_LOG2) << 1);
        mix_l[i] -= d;
        mix_r[i] += d;
    }
}
/* the reverb at the end of the bus paths (fx_bus.c BUS_REV): it adds its return to wet, which holds the chorus's and the delay's by then */
#if TCB_ON
#define ROOM_TAIL tcb_rev
#else
#define ROOM_TAIL rev_tail
#endif
static __attribute__((noinline)) void room_end(int32_t *wet, uint32_t n, const kduck_t *k)   /* the reverb's share out of wet (kd_keep: wet before it) */
{
    uint32_t i;
    for (i = 0; i < n; i++)
        kd_keep[i] = wet[i] - kd_keep[i];
    room_sub(wet, kd_keep, n, k);
}
static __attribute__((noinline)) void room_rev(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t r = kd_run;
    if (r) {
        room_sub(wet, dly_ret, n, &kd[0]);
        if (!dm_split && dly_side)
            room_sub(dly_sd, dly_sd, n, &kd[0]);        /* (PING-PONG, the events: the side on its way to dly_side_mix) */
        else if (!dm_split && fx.dm_dev)
            room_side(dly_sd, n);                       /* (the modulated delay's side is in the mix: fx_bus.c dly_mod) */
        memcpy(kd_keep, wet, n * sizeof wet[0]);
    }
    ROOM_TAIL(rev_in, wet, n);
    if (r)
        room_end(wet, n, &kd[0]);
}
static __attribute__((noinline)) void room_rev_b(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t r = kd_run;
    if (r) {
        room_sub(wet, dly_ret_b, n, &kd[1]);
        memcpy(kd_keep, wet, n * sizeof wet[0]);
    }
    rev_tail_b(rev_in, wet, n);
    if (r)
        room_end(wet, n, &kd[1]);
}

/* DISTANCE (the FX page's K1, ext.h X_FAR, a value of the part: patch, multi and project hold it): the part steps back into the room. Its dry sound goes down on a cosine, 0 dB at 0,
 * -3 dB at 64, -24 dB at 127, its sends stay as they are, so what is left is more and more the room's: a pad behind the 303 without another reverb. On the part's own
 * accumulators (mix_gather, before the parts are summed): after its level, pan and SPREAD, whatever the sends' taps took. 0: not run, bit for bit as before.
 * A knob, a CC or the MORPH moves it at most FAR_STEP a block, in lines inside the block: the whole way in 62 ms, no click under a held pad */
#define FAR_STEP 384                                    /* 1.5 of the 127 a block */
static inline __attribute__((always_inline)) int32_t far_gain(int32_t d) { return d ? sine_i(0x40000000u + (uint32_t)d * 31698u) : 32768; }   /* d Q8: cos(d / 127 x 86.4 degrees), Q15 */
static __attribute__((noinline)) void room_far(uint32_t p, uint32_t n)
{
    part_acc_t *a = &pacc[p];
    int32_t t = far_v[p] <= 127u ? far_v[p] * 256 : 0, d0 = far_d[p] < 0 ? t : far_d[p], d = d0 + clamp(t - d0, -FAR_STEP, FAR_STEP), g, s;
    uint32_t i;
    far_d[p] = d;
    if (!(d0 | d))
        return;
    g = far_gain(d0);
    s = far_gain(d) - g;
    g *= 1 << CTL_LOG2;
    for (i = 0; i < n; i++) {
        uint32_t k;
        g += s;
        k = (uint32_t)(g >> CTL_LOG2) << 1;
        a->l[i] = mulq16(a->l[i], k);
        a->r[i] = mulq16(a->r[i], k);
    }
}
