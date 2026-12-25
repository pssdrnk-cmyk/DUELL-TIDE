/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
/* MEASURE for a unit CPU run over USB (a CPU skip on M07 TRAVEL 32 measured from the computer, no hands on the unit). Measuring builds ONLY
 * (DUELL_MEASURE=1, tools/build.py: env DUELL_MEASURE=1); every other build has none of this, byte for byte. The normal firmware's own numbers (the CPU line of ABOUT, the
 * header of HOME's pages), read over the editor's SysEx: no new counter, nothing in the audio interrupt. jam/measure/travel_watch.py drives it.
 *   MEASURE 91  0              READ: replies 0, then four 32-bit values as 7-bit groups of five (low first): the longest elapsed half since the last READ (us; the budget
 *                              is CPU_BUDGET_US), the DMA periods missed since power-on, the voices shed (audio.c), and bits: 0 playing, 1 glide running, 2 the end it goes to, 3.. the ease level
 *              1, time, mode[, seed]  GLIDE (the seed, 0..127, default 0, restarts the draw stream): AUTO TIDE's MODE (GM_*: 4 TRAVEL, 3 EVOLVE) and TIME (an index of GLIDE_BARS), then K1 turned right (glide_launch: PLAY starts with it); replies 1, glide running
 *              2               STOP the glide (K1's two detents): replies 2
 *              3, N            N notes a part whatever the NOTES budget says, under the engine's own cap (0: the budget again): replies 3, N
 *              4               the block trace armed: it stops 42 blocks after the next note start (fx_mix.c trb); replies 4
 *              5, K            rows K x 6 .. K x 6 + 5 of the trace, oldest first: replies 5, still running, then 8 values a row, 14 bit each, low 7 first
 *              anything else   no reply */
enum { ED_MEASURE = 91 };
/* the SOUND SUMS (10): a restart, then before the audio starts every factory sound (parts 1 and 2 in turn) and every multi plays a fixed phrase on one core and
 * its output is summed (FNV-1a over the words): the same code from two compilers must give the same sums. fm1_ms stands still meanwhile, nothing is stored */
#define SUM_N 224u
#define SUM_MAGIC 0x53554D31u
static uint32_t sum_v[SUM_N], sum_n, sum_us, sum_arm;
static int32_t sum_out[2u * CTL];
static void sum_blocks(uint32_t n, uint32_t *h)
{
    uint32_t i;
    while (n--) {
        fm1_wdt_feed();
        while (wave_service())
            ;
        mix_block(sum_out, CTL);
        for (i = 0; h && i < 2u * CTL; i++)
            *h = (*h ^ (uint32_t)sum_out[i]) * 16777619u;
    }
}
static void sum_run(void)
{
    static const uint8_t CH[4] = {0, 7, 12, 16};
    uint32_t e, k, i, h, t0 = fm1_ticks();
    if (fm1_sum_req != SUM_MAGIC)
        return;
    fm1_sum_req = 0;                                    /* (first: a sound that hangs ends in a normal start) */
    BG_MEANT_RESET(bootguard);
    for (e = 0; e < NENGINES; e++)
        for (k = 0; eng_ok(e) && k < ds_count(e) && sum_n < SUM_N; k++) {
            track_t *t = &trk[sum_n & 1u];
            h = 2166136261u;
            song.sel = (uint8_t)(sum_n & 1u);
            preset_load(t, k, e);
            sum_blocks(40u, 0);
            input_on(t, 48, 100);
            sum_blocks(140u, &h);
            input_on(t, 55, 80);
            sum_blocks(60u, &h);
            input_off(t, 48);
            sum_blocks(60u, &h);
            input_off(t, 55);
            for (i = 0; i < 4u; i++)
                input_on(t, 48u + CH[i], 90u + 8u * i);
            sum_blocks(280u, &h);
            for (i = 0; i < 4u; i++)
                input_off(t, 48u + CH[i]);
            sum_blocks(280u, &h);
            sum_v[sum_n++] = h;
            sum_us += (fm1_ticks() - t0) / 24u;
            t0 = fm1_ticks();
        }
    for (k = 0; k < MU_SLOTS && sum_n < SUM_N; k++) {
        h = 2166136261u;
        project_load(k);
        sum_blocks(40u, 0);
        transport_req = 1;
        sum_blocks(3000u, &h);
        transport_req = 2;
        sum_blocks(200u, &h);
        sum_v[sum_n++] = h;
        sum_us += (fm1_ticks() - t0) / 24u;
        t0 = fm1_ticks();
    }
    bootguard.pending = 1;
}
static int ed_measure_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t p;
    if (cmd != ED_MEASURE)
        return 0;
    if (n == 1u && a[0] == 0u) {
        const uint32_t w[4] = {cpu_win_take(CPU_W_CON), cpu_snap.miss, shed_count, (uint32_t)song.playing | (uint32_t)glide_running() << 1 | (gl.to & 1u) << 2 | (uint32_t)ease << 3};
        ed_b(0);
        for (p = 0; p < 20u; p++)
            ed_b(w[p / 5u] >> (7u * (p % 5u)) & 127u);
#if DUELL_PROBE_STAGES
        {                                               /* then the stage probe's longest blocks since the last READ (fx_mix.c prb_stage_pk: morph_begin, part 1, part 2 wait, fm6_xblock, part 1 voices,
                                                         * the deadline's budget figures, the gather + send buses, the master, part 1's fm6_sync and its whole fm6_block), us, 14 bit each, low 7 first; cleared */
            extern volatile uint32_t prb_stage_pk[10];
            for (p = 0; p < 10u; p++) {
                uint32_t v = prb_stage_pk[p] / 24u;
                prb_stage_pk[p] = 0;
                ed_b(v & 127u);
                ed_b(v >> 7 & 127u);
            }
        }
#endif
        for (p = 0; p < 2u; p++) {                      /* then a byte each: the voices sounding now and the NOTES (bnotes) of part 1, then of part 2 */
            uint32_t i, nv = 0;
            for (i = 0; i < NVOICE; i++)
                nv += trk[p].v[i].active != 0;
            ed_b(nv);
            ed_b(bnotes[p]);
        }
#if DUELL_PROBE_STAGES
        {                                               /* then the stages' MEANS a block since the last READ (fx_mix.c prb_sum), 0.1 us, 14 bit each, low 7 first; cleared */
            extern volatile uint32_t prb_sum[14], prb_nblk;
            uint32_t nb = prb_nblk ? prb_nblk : 1u;
            for (p = 0; p < 14u; p++) {
                uint32_t v = (uint32_t)((uint64_t)prb_sum[p] * 10u / 24u / nb);
                prb_sum[p] = 0;
                v = v > 16383u ? 16383u : v;
                ed_b(v & 127u);
                ed_b(v >> 7 & 127u);
            }
            prb_nblk = 0;
        }
#endif
        return 1;
    }
    if ((n == 3u || n == 4u) && a[0] == 1u && a[1] < GLIDE_TIMES && a[2] <= GM_JOURNEY) {
        morph.gen = n == 4u ? a[3] : 0u;                /* (the seed: TRAVEL's and EVOLVE's draws repeat run to run, morph.c morph_new_seed) */
        gl.time = a[1];
        gl.mode = a[2];
        if (!glide_running())
            glide_launch(1u, morph_mask(song.sel), song.sel);
        ed_b(1);
        ed_b(glide_running() != 0);
        return 1;
    }
    if (n == 2u && a[0] == 3u) {
        nc_force = a[1] > NOTES_MAX ? NOTES_MAX : a[1];
        ed_b(3);
        ed_b(nc_force);
        return 1;
    }
#if DUELL_PROBE_STAGES
    if (n == 2u && a[0] == 7u && a[1] < 6u) {           /* 7, K: 16 entries of the event log: tag, block, ticks (14 bit, in 2 ticks) */
        ed_b(7);
        ed_b(evl_n);
        for (p = 16u * a[1]; p < 16u * a[1] + 16u; p++) {
            ed_b(evl[p].tag);
            ed_b(evl[p].blk & 127u);
            ed_b(evl[p].tk >> 1 & 127u);
            ed_b(evl[p].tk >> 8 & 127u);
        }
        return 1;
    }
#endif
    if (n == 1u && a[0] == 6u) {                        /* 6: the flash as the CPU sees it: ticks (24 MHz) for 64 lines of 32 B read cold (every line), warm, and 64 lines cold with a gap line between; then the SFC's and the clock's registers */
        uint32_t pw[12], i;
        fl_probe(pw);
        ed_b(6);
        for (i = 0; i < 60u; i++)
            ed_b(pw[i / 5u] >> (7u * (i % 5u)) & 127u);
        return 1;
    }
#if DUELL_PROBE_STAGES && DUELL_TWOCORE
    if (n == 1u && a[0] == 4u) {
        trb_left = 0;
        trb_arm = 1;
        evl_n = 0;
        ed_b(4);
        return 1;
    }
    if (n == 2u && a[0] == 5u && a[1] < TRB_N / 6u) {
        ed_b(5);
        ed_b(trb_arm || trb_left);
        for (p = 0; p < 48u; p++) {
            uint32_t v = trb[(trb_i + 6u * a[1] + p / 8u) % TRB_N][p % 8u];
            ed_b(v & 127u);
            ed_b(v >> 7);
        }
        return 1;
    }
#endif
    if (n >= 1u && a[0] == 8u) {                        /* 8: standby (hal/fm1_standby.h). 8, 1, S: on, S ticks to settle; 8, 2: off; then (8 alone too) its state, looks and wakes
                                                         * (14 bit), the pot, the battery (14 bit), the matrix as last read (11 columns), as standby began (11) */
        if (n == 3u && a[1] == 1u)
            fm1_sby_settle = a[2] ? a[2] : 1u, fm1_sby.n = fm1_sby.woke = 0, fm1_sby.hold = 0, fm1_standby(1);
        else if (n == 2u)
            fm1_standby(0);
        ed_b(8);
        ed_b(fm1_sby.st);
        ed_b(fm1_sby.n), ed_b(fm1_sby.n >> 7), ed_b(fm1_sby.woke), ed_b(fm1_sby.woke >> 7);
        ed_b((uint32_t)fm1_an.pot), ed_b((uint32_t)fm1_an.pot >> 7), ed_b((uint32_t)fm1_an.batt), ed_b((uint32_t)fm1_an.batt >> 7);
        for (p = 0; p < 22u; p++)
            ed_b(p < 11u ? fm1_in.raw[p] : fm1_sby.base[p - 11u]);
        return 1;
    }
    if (n == 2u && a[0] == 10u) {                       /* 10, 127: a restart that sums; 10, K: how many there are, the time they took (us), then the sums 8 K .. 8 K + 7 */
        ed_b(10);
        if (a[1] == 127u) {
            fm1_sum_req = SUM_MAGIC;
            sum_arm = fm1_ms | 1u;
            return 1;
        }
        if (a[1] == 125u) {                             /* 10, 125: is core 1 up, why it was stopped, parked, blocks core 0 played alone; its mailbox: posted, claimed, done, yielded, bad, misread, beat */
            const uint32_t w[11] = {tc.up, tc.failed, tc.park, tcs.own, tc.job, TC_LD(&tc_mb.claim), TC_LD(&tc_mb.done), TC_LD(&tc_mb.yld), TC_LD(&tc_mb.bad), TC_LD(&tc_mb.misread), TC_LD(&tc_mb.beat)};
            for (p = 0; p < 55u; p++)
                ed_b(w[p / 5u] >> (7u * (p % 5u)) & 127u);
            return 1;
        }
        if (a[1] >= 64u && a[1] < 64u + SIL_N) {        /* 10, 64 + K: silent block K of the log (twocore_run.c sil), 10 words of 3 bytes */
            for (p = 0; p < 30u; p++)
                ed_b((uint32_t)sil.w[a[1] - 64u][p / 3u] >> (7u * (p % 3u)) & 127u);
            return 1;
        }
        if (a[1] == 124u) {                             /* 10, 124: silent blocks logged, by block of the half (4), of them not started, more that waited */
            const uint32_t w[7] = {sil.n, sil.nb[0], sil.nb[1], sil.nb[2], sil.nb[3], sil.nott, sil.waits};
            for (p = 0; p < 35u; p++)
                ed_b(w[p / 5u] >> (7u * (p % 5u)) & 127u);
            return 1;
        }
        if (a[1] == 126u) {                             /* 10, 126: ms since the start, starts, missed periods; core 1: blocks, in time, late, very late, silent, refused, no answer, pauses */
            const uint32_t w[11] = {fm1_ms, felucca_dbg.boots, cpu_snap.miss, tcs.blocks, tcs.in_time, tcs.late, tcs.vlate, tcs.silent, tcs.refused, tcs.noanswer, tcs.pauses};
            for (p = 0; p < 55u; p++)
                ed_b(w[p / 5u] >> (7u * (p % 5u)) & 127u);
            return 1;
        }
        for (p = 0; p < 50u; p++) {
            uint32_t q = p / 5u, w = q == 0u ? sum_n : q == 1u ? sum_us : 8u * a[1] + q - 2u < SUM_N ? sum_v[8u * a[1] + q - 2u] : 0u;
            ed_b(w >> (7u * (p % 5u)) & 127u);
        }
        return 1;
    }
    if (n == 1u && a[0] == 2u) {
        glide_stop();
        ed_b(2);
        return 1;
    }
    return 0;
}
