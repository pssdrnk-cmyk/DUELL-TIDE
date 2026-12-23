/* TIDE: the room behind the parts (included by fx.c before the mix stages).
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
