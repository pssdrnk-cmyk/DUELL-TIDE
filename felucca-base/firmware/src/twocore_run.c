/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* DUELL TWO-CORE, stage 1 (DUELL_TWOCORE=1 only; docs/TWOCORE_STAGE1.md "Job 5"): the job core 1 plays, and the runner core 0 calls every block.
 * Included by fx.c after mix_part (it needs the stages, mixpart_t and blockstate_t) and before mix_gather and mix_block (they read tcr.skip2 and call the
 * runner). Stage 1 = core 1 plays part 2 (voices, part effects, part mix into its own pscr / pacc / track); core 0 plays part 1, then waits for part 2 or
 * takes it over, then gathers, sends, master. Bus B (DUEL) stays on core 0.
 *
 * THE JOB (tc_job_run, core 1, called by tc_c1_step after its claim): the stages of mix_part / tests/twocore_sim.c run_part in their order. Its inputs are a
 * static context core 0 fills before tc_post (tc_ctx: the block's snapshot), not a pointer into core 0's stack; n and a 16-bit hash of the snapshot are in
 * arg. A snapshot that does not fit its hash (read wrong) runs nothing and is refused as a wrong check value is: core 1 writes bad_job / bad (its own
 * words), still answers done, and core 0 sees the refusal at the done word (tcr_part2).
 *
 * THE RUNNER (core 0, in mix_block): tcr_begin after the block's snapshot, part 1's stages, tcr_part2, then gather. The sequence of docs/TWOCORE_STAGE1.md
 * section 2.4: post when core 1 is up, not paused, not parked and the last job is closed (else core 0 plays part 2 itself, in the one-core order: the same
 * samples); wait for done until the DEADLINE; not done: take it back, and by core 1's answer
 *   yld      core 0 plays part 2 itself, no click                              "late"       (a run of TCR_LATE_RUN late blocks pauses the jobs)
 *   claim    wait for done until the WAIT LIMIT tcr.lim (BENCHT4; up to BENCHT3 the end of the half): the latest moment at which core 1's done word still leaves core 0
 *            the globals of this block and every later block of the half at the whole one-core cost (= the half's end less those = the deadline's cap + part 2's own cost)
 *     done   fine                                                              "very late"  (BENCHT4: never a pause by itself, however many in a row or in a window; counted as
 *                                                                               "very late without a pause", tcs.vlate_ok. The BENCHT3 run / window rules are off by default and
 *                                                                               can be switched on for a diagnosis: bench vrun N, bench vwin K [MS])
 *     not    part 2 silent this block (core 0 touches nothing of part 2: tcr.skip2, mix_gather skips it); part 2 stays silent until the open job is done, then
 *            the jobs go on (the late job's sums are thrown away). This is also the answer to a job that would make core 0 miss its half. No pause here unless the
 *            take had no answer (a late core 1 that answers is alive; a pause would put both parts on core 0 and trim the notes)
 *   refused  a strike (BADJOB), core 0 plays part 2
 *   nothing  (no answer within TCR_ANSWER_US) part 2 silent, the jobs pause; tc_watch stops core 1 after TC_HANG_MS without a beat
 * A real fault (refused job, a word ahead, a refused snapshot): tc_fail, a strike, core 0 plays part 2 from then on; if core 1 never claimed the open job
 * part 2 continues untouched, else its voices fade out first (tcr.fade2: voice_kill) and it starts cleanly. Lateness is never a strike.
 * Pauses by reason (tcs.pause_*): a real fault (wrong answer, refused, no answer, a silent block, a job not finished by its wait limit), a run of very late blocks and K very
 * late blocks inside a time window (both OFF by default since BENCHT4), a run of late blocks (4 in a row: core 1 does not pick up jobs; never seen on the unit).
 * THE FLOOR (BENCHT3, TC_MEAS builds, switchable): the deadline is not earlier than now + core 1's recent maximum run time (two buckets of 128 blocks) + the slack, and not
 * later than core 0's own latest moment (the table's deadline plus the slack); if now + that run time is already past the latest moment, no job is posted ("nofit": own
 * because of the floor, not a fault, core 0 plays part 2 now, the output is the one-core output).
 * Pausing: core 1 stays alive in its loop (a stopped core 1 cannot be started again before the next power-on); the jobs resume after TCR_CALM_MS.
 * Nothing here runs per sample: a few tests and, at the post, a hash of 40 bytes and the voice count of the two parts. */

/* ---------------------------------------------------------------- the constants --- */
#define TCR_FRAME_TICKS 544u            /* TIMER4 ticks per I2S frame (audio.c DAC_TICKS: 24 MHz / 44,117.6 Hz) */
#define TCR_BLOCK_TICKS (CTL * TCR_FRAME_TICKS)                  /* one block: 17,408 ticks (0.725 ms) */
#define TCR_HALF_TICKS (HALF_FRAMES * TCR_FRAME_TICKS)           /* one half buffer: 69,632 ticks (2.9 ms), the time the ISR has to render it */
#define TCR_BLOCKS (HALF_FRAMES / CTL)                           /* blocks in a half: 4 */
#define TCR_SLACK_TICKS (TCR_HALF_TICKS / 20u)                   /* kept back from the deadline for what the cost table does not hold (events, note starts, the ISR's entry): 5 % of a half, 3,481 ticks */
#define TCR_NEED_MAX 200000u            /* the cost sums (1/100 %) are clamped to this: a tick count of it fits 32 bits */
#define TCR_ANSWER_US 100u              /* after the take, core 1 answers a job within this (an idle core 1 does so in microseconds); no answer: it is stuck */
#define TCR_ANSWER_TICKS (TCR_ANSWER_US * TC_TICKS_PER_US)
#define TCR_LATE_RUN 4u                 /* this many late blocks in a row (one half's worth) pause the jobs */
#define TCR_VLATE_RUN 0u                /* BENCHT4: 0 = OFF. A very late block whose job finished inside its wait limit never pauses, however many in a row (BENCHT3: 4; BENCHT2: 1). `bench vrun N` switches the run rule on for a diagnosis */
#define TCR_VWIN_K 0u                   /* BENCHT4: 0 = OFF. The window rule: this many very late blocks (not in a row) within TCR_VWIN_MS pause the jobs (BENCHT3: 8). `bench vwin K [MS]` switches it on */
#define TCR_VWIN_MS 2000u
#define TCR_VWIN_TICKS (TCR_VWIN_MS * TC_TICKS_PER_US * 1000u)
#define TCR_VWIN_MAX 16u                /* the ring of times for the window: K can be set up to this */
#define TCR_FLOOR_BLOCKS 128u           /* the deadline's floor: the run times of core 1 are kept in two buckets of this many blocks, so the maximum covers the last 128 to 256 blocks */
#define TCR_CALM_MS 10000u              /* a pause lasts this long, then the jobs resume */
#define TCR_CALM_TICKS (TCR_CALM_MS * 1000u * TC_TICKS_PER_US)   /* 240 million ticks: fits 32 bits (the timer wraps every 179 s) */

/* BENCHT2 (TC_MEAS: developer bench builds only): the margin settings can be changed at run time by the bench console (bench slack / calm / pause / lrun /
 * vrun / vwin / floor, bench.c), so one build compares settings. Without TC_MEAS they are the constants above and the compiler sees no variable.
 * BENCHT3: vwin = K very late blocks within vwin_ticks pause the jobs (K 0: off); floor 1 = the deadline has the floor of core 1's measured run time (needs the
 * measuring, so a build without TC_MEAS has no floor).
 * BENCHT4: the defaults are vrun 0 (off), vwin 0 (off), floor 0 (off): only a real fault, a job not finished inside its wait limit (tcr.lim) or a run of late blocks pauses. */
#if TC_MEAS
typedef struct { uint32_t slack, calm_ticks, lrun, vrun, vwin_k, vwin_ticks, floor, nocore1; } tcm_cfg_t;
static tcm_cfg_t tcm_cfg = { TCR_SLACK_TICKS, TCR_CALM_TICKS, TCR_LATE_RUN, TCR_VLATE_RUN, TCR_VWIN_K, TCR_VWIN_TICKS, 0u, 0u };
#define TCR_SLACK_NOW tcm_cfg.slack
#define TCR_CALM_NOW tcm_cfg.calm_ticks
#define TCR_LATE_NOW tcm_cfg.lrun
#define TCR_VLATE_NOW tcm_cfg.vrun
#define TCR_VWINK_NOW tcm_cfg.vwin_k
#define TCR_VWINT_NOW tcm_cfg.vwin_ticks
#define TCR_FLOOR_NOW tcm_cfg.floor
#define TCR_NOCORE1_NOW tcm_cfg.nocore1                 /* (bench word `core1 off`): 1 = core 1 is treated as down, with no power-cycle: core 0 plays part 2, the budget has the one-core numbers */
#define TCR_OR_NOCORE1 || tcm_cfg.nocore1               /* (the extra term of the conditions, written as tokens so that outside the bench the source text has no such term) */
#define TCR_AND_NOT_NOCORE1 && !tcm_cfg.nocore1
#else
#define TCR_SLACK_NOW TCR_SLACK_TICKS
#define TCR_CALM_NOW TCR_CALM_TICKS
#define TCR_LATE_NOW TCR_LATE_RUN
#define TCR_VLATE_NOW TCR_VLATE_RUN
#define TCR_VWINK_NOW TCR_VWIN_K
#define TCR_VWINT_NOW TCR_VWIN_TICKS
#define TCR_FLOOR_NOW 0u
#define TCR_OR_NOCORE1                                  /* (no such switch outside the developer bench: these expand to nothing) */
#define TCR_AND_NOT_NOCORE1
#endif
_Static_assert(TCR_VWIN_K <= TCR_VWIN_MAX && (TCR_VWIN_MAX & (TCR_VWIN_MAX - 1u)) == 0, "twocore_run.c: the window's ring");

_Static_assert(HALF_FRAMES % CTL == 0 && TCR_BLOCKS >= 1, "twocore_run.c: a half is whole blocks");
_Static_assert(NLIVE == 2, "twocore_run.c: stage 1 plays part 1 on core 0 and part 2 on core 1");
_Static_assert(sizeof(blockstate_t) % 4u == 0, "twocore_run.c: the snapshot's hash reads whole words");

/* the budget's cost table (budget.c, included after fx.c; budget.h declares the functions): the deadline reads part 2's cost at its current settings */
#include "budget.h"

/* ---------------------------------------------------------------- the counters (the developer page shows these) --- */
typedef struct {
    uint32_t blocks;            /* blocks through the runner */
    uint32_t in_time;           /* core 1 was done by the deadline */
    uint32_t late;              /* core 1 yielded (had not started): core 0 played part 2, no click */
    uint32_t vlate;             /* core 1 had claimed and was not done by the deadline (done within the half, or not: silent) */
    uint32_t silent;            /* blocks whose part 2 was silent: the very late ones that did not finish, no answer, and the blocks waiting for an open job */
    uint32_t wait;              /* of those: no new job, core 1 still held the old one */
    uint32_t own;               /* core 0 played part 2 with no job (core 1 down, paused, parked, the half too far gone) */
    uint32_t refused;           /* a refused job or snapshot, or a word ahead: a strike, core 0 played part 2 */
    uint32_t noanswer;          /* no answer to the take within TCR_ANSWER_US */
    uint32_t pauses, resumes;   /* the jobs paused (any reason below), and resumed after the calm period */
    uint32_t trims;             /* notes faded at once because the jobs paused or core 1 stopped (voice_trim_now) */
    uint32_t vlate_ok;          /* BENCHT3: very late blocks whose job finished inside its half and that did NOT cause a pause (they are counted in vlate too) */
    uint32_t pause_fault, pause_run, pause_win, pause_late;   /* BENCHT3: pauses by reason: a real fault (wrong answer, refused, no answer, silent block, a job not finished in its half) /
                                 * a run of very late blocks / K very late blocks within the window / a run of late blocks; they add up to pauses */
} tc_stat_t;                    /* (the flash parks are tc.parks) */
static tc_stat_t tcs TC_BSS;

typedef struct {
    uint32_t t0;                /* the half's start (audio.c: the tick at the ISR's entry) */
    uint32_t dl;                /* this block's deadline */
    uint32_t lim;               /* BENCHT4: the wait limit of this block's job: the latest moment core 1's done word still leaves core 0 its own half (see tcr_deadline); core 0 never waits past it */
    uint32_t job;               /* the job posted this block (0: none) */
    uint32_t open;              /* the last job posted that is not known to be closed (core 1 may still write part 2) */
    uint32_t pause_t;           /* when the jobs paused */
    uint32_t c1f, c1v, c2f, c2v, g;   /* the cost table's items (1/100 %): fixed and a voice, part 1 and part 2, the globals; read at a half's first block */
    uint32_t t1f, t1v, t2f, t2v, tg;  /* the same items at their true cost (ceil(x * 100 / BUDGET_DL_MARGIN), as tcr_deadline_true), for the wait limit */
    uint8_t blk;                /* the block in the half */
    uint8_t t0_ok, cost_ok;
    uint8_t skip2;              /* part 2 is silent this block and core 1 may still write it: mix_gather must not read it */
    uint8_t paused;
    uint16_t late_run, vlate_run;   /* late / very late blocks in a row (the runtime settings go up to 1000) */
    uint8_t vw_i, vw_n;         /* BENCHT3: the ring of the times of the last very late blocks (the window rule): the next slot, and how many are valid */
    uint32_t vw_t[TCR_VWIN_MAX];
    uint8_t fade2;              /* part 2 may be half written (core 1 stopped in a claimed job): fade its voices out before core 0 plays it */
    uint8_t trim;               /* bit per part: notes above the part's number to fade at once (tc_trim_poll asks, the next block does it) */
    uint8_t trim_on;            /* the poll saw the condition (so it asks once) */
    uint8_t two;                /* the two-core NOTES rule is in force (read at a half's first block with the costs): the later blocks count core 0's own share only */
    uint8_t nott;               /* this block's job may not be taken back (the take-over no longer fits the half): core 1 finishes it, or part 2 is silent */
#if TC_MEAS
    uint8_t own_why;            /* why this block has no job: TCM_OWN_* (the own counter's split) */
    uint16_t fl_n;              /* BENCHT3, the deadline's floor: blocks in the current bucket */
    uint32_t cap;               /* the latest moment core 0 can still play part 2 itself (this block; the floor's ceiling) */
    uint32_t fl_cur, fl_prev;   /* the largest run time (ticks) core 1 showed in the current and in the last bucket of TCR_FLOOR_BLOCKS blocks */
#endif
} tcr_t;
static tcr_t tcr TC_BSS;
/* b27: how far past the half's end a wait may go (ticks): with the ring (audio.c) a half that ends late is made up by the next ones and only one a whole half late is missed, so
 * part 2 (or the reverb) is not silenced for the few us core 1 is late at a chord's start. The audio interrupt sets it at every half from the lateness it came in with: at most a
 * block, and never so much that the half leaves more than half the ring used (guard_lim's rule). 0 without the ring */
static uint32_t tcr_ring;
static inline void tcr_ring_set(uint32_t debt)
{
    uint32_t left = debt < TCR_HALF_TICKS / 2u ? TCR_HALF_TICKS / 2u - debt : 0u;
    tcr_ring = left < TCR_BLOCK_TICKS ? left : TCR_BLOCK_TICKS;
}
#if DUELL_MEASURE
/* measuring builds: the last 32 times part 2 stayed silent (editor_measure.c op 10, 124 and 10, 64 .. 95). Times in 8 ticks after the half's start:
 * w = kind (1 the wait limit, 2 not started and no time left) | block << 4 | voices of part 1 << 8 | of part 2 << 12; ms since the last note on; the limit; the post;
 * core 1's start; its end; the whole half as it took; blocks more that waited for it; part 1's true cost (1/100 %); the ms */
#define SIL_N 32u
static struct { uint32_t n, nb[TCR_BLOCKS], nott, waits, note_ms, post, blk, t0, h0, pend; uint16_t w[SIL_N][10]; } sil TC_BSS;
static volatile uint32_t sil_ts TC_BSS, sil_te TC_BSS;      /* core 1's clock around the job */
#define SIL16(x) ((uint16_t)((uint32_t)(x) >> 3 > 65535u ? 65535u : (uint32_t)(x) >> 3))
#endif
static uint32_t tcr_core1_holds(void) { return tcr.open != 0u; }   /* (morph_xfer.c morph_xreset: part 2's notes may be rendered by core 1 still) */

#if TC_MEAS
/* ---------------------------------------------------------------- BENCHT2: what the jobs measure (core 0 collects; developer bench builds only) ---
 * Per job core 1 ran: START DELAY = core 1's clock when it saw the job word less core 0's clock just before it posted; RUN TIME = core 1's clock at the return of the
 * job less its clock at the sight (the claim and the job; the done word is written after); FINISH MARGIN = the block's deadline less the return (negative: after it).
 * All in TIMER4 ticks (24 a us), shown in us. Collected when the job is seen done (in time, or very late but finished) or, for a very late one that finished after
 * its half, when the runner settles it at a later block. A job core 0 took back (late) or that was refused has no figures.
 * Eight bins each, edges in us:  delay <2 <5 <10 <25 <50 <100 <250 >=250;  run <100 <150 <200 <300 <400 <600 <900 >=900;  margin <-500 <-100 <0 <100 <250 <500 <1000 >=1000.
 * Cleared by the audio interrupt itself at the next block after the main loop sets tcm.clr (bench run does), so the figures are those of one test. */
enum { TCM_OWN_DOWN, TCM_OWN_PARK, TCM_OWN_PAUSE, TCM_OWN_DL, TCM_OWN_FL, TCM_OWN_N };   /* no job because core 1 is down / a flash park / paused / the deadline was already past / (BENCHT3) the floor said core 1's measured run time cannot fit before the latest deadline */
#define TCM_NB 8u
#define TCM_NEV 16u
typedef struct { uint32_t blk, at, a1, a2; int32_t sd, rt, mg; } tcm_ev_t;     /* a very late job: the block in the half, the block count since the test's start, voices sounding (part 1, part 2), ticks */
typedef struct {
    uint32_t clr;                       /* the main loop asks for a clear (written there, taken here) */
    uint32_t b0;                        /* tcs.blocks at the clear */
    uint32_t posted, own[TCM_OWN_N];
    uint32_t n, badclk;                 /* jobs measured; jobs whose clock figures were impossible (not counted in the bins) */
    uint32_t sd_max, rt_max;
    int32_t mg_min;
    uint64_t sd_sum, rt_sum;
    int64_t mg_sum;
    uint32_t hsd[TCM_NB], hrt[TCM_NB], hmg[TCM_NB];
    uint32_t nv, vsd_max, vrt_max, vblk[TCR_BLOCKS];   /* the very late jobs that were measured: their delay, run and the block they were in */
    uint64_t vrt_sum;
    uint64_t st_sum[TCR_BLOCKS], dl_sum[TCR_BLOCKS];   /* per block of the half: where core 1 started the job and where its deadline was, ticks after the half's start, summed */
    uint32_t nb[TCR_BLOCKS], st_max;    /* jobs measured per block of the half; the latest start after the half's start */
    uint32_t hacc, hpk;                 /* core 1's run ticks in this half, and the largest half so far */
    uint32_t ev_n;                      /* very late jobs seen (the ring holds the newest TCM_NEV) */
    tcm_ev_t ev[TCM_NEV];
} tcm_t;
static tcm_t tcm TC_BSS;
static struct { uint32_t t_post, t0, blk, at, a1, a2; uint8_t vl; } tcj TC_BSS;   /* the job in flight (not cleared with the figures) */
static const int32_t TCM_E_SD[TCM_NB - 1u] = { 2 * 24, 5 * 24, 10 * 24, 25 * 24, 50 * 24, 100 * 24, 250 * 24 };
static const int32_t TCM_E_RT[TCM_NB - 1u] = { 100 * 24, 150 * 24, 200 * 24, 300 * 24, 400 * 24, 600 * 24, 900 * 24 };
static const int32_t TCM_E_MG[TCM_NB - 1u] = { -500 * 24, -100 * 24, 0, 100 * 24, 250 * 24, 500 * 24, 1000 * 24 };
static uint32_t tcm_bin(int32_t v, const int32_t *e)
{
    uint32_t i = 0;
    while (i < TCM_NB - 1u && v >= e[i])
        i++;
    return i;
}
static void tcm_half(void)              /* a half begins: its run ticks closed */
{
    if (tcm.hacc > tcm.hpk)
        tcm.hpk = tcm.hacc;
    tcm.hacc = 0;
}
/* job j is closed and core 1 ran it: take its figures (the words core 1 wrote before done) */
static void tcm_collect(uint32_t j)
{
    int32_t sd, rt, mg;
    uint32_t ts, te;
    if (TC_LD(&tc_mb.mj) != j || TC_LD(&tc_mb.bad_job) == j)
        return;
    ts = TC_LD(&tc_mb.t_seen);
    te = TC_LD(&tc_mb.t_end);
    sd = (int32_t)(ts - tcj.t_post);
    rt = (int32_t)(te - ts);
    mg = (int32_t)(tcr.dl - te);
    if (sd < 0 || rt < 0 || sd > (int32_t)(4u * TCR_HALF_TICKS) || rt > (int32_t)(4u * TCR_HALF_TICKS)) {   /* (a clock that does not fit: counted, not binned) */
        tcm.badclk++;
        return;
    }
    tcm.n++;
    {   /* where in the half: the start of this job (core 1's clock) and its deadline, after the half's start */
        uint32_t b = tcj.blk % TCR_BLOCKS, st = ts - tcj.t0;
        tcm.nb[b]++;
        tcm.st_sum[b] += st;
        tcm.dl_sum[b] += tcr.dl - tcj.t0;
        if (st > tcm.st_max && st < 4u * TCR_HALF_TICKS)
            tcm.st_max = st;
    }
    tcm.hsd[tcm_bin(sd, TCM_E_SD)]++;
    tcm.hrt[tcm_bin(rt, TCM_E_RT)]++;
    tcm.hmg[tcm_bin(mg, TCM_E_MG)]++;
    if ((uint32_t)sd > tcm.sd_max)
        tcm.sd_max = (uint32_t)sd;
    if ((uint32_t)rt > tcm.rt_max)
        tcm.rt_max = (uint32_t)rt;
    if (tcm.n == 1u || mg < tcm.mg_min)
        tcm.mg_min = mg;
    tcm.sd_sum += (uint32_t)sd;
    tcm.rt_sum += (uint32_t)rt;
    tcm.mg_sum += mg;
    tcm.hacc += (uint32_t)rt;
    if ((uint32_t)rt > tcr.fl_cur)
        tcr.fl_cur = (uint32_t)rt;                      /* (the deadline's floor: the recent maximum) */
    if (tcj.vl) {
        tcm_ev_t *e = &tcm.ev[tcm.ev_n++ % TCM_NEV];
        tcm.nv++;
        tcm.vblk[tcj.blk % TCR_BLOCKS]++;
        tcm.vrt_sum += (uint32_t)rt;
        if ((uint32_t)rt > tcm.vrt_max)
            tcm.vrt_max = (uint32_t)rt;
        if ((uint32_t)sd > tcm.vsd_max)
            tcm.vsd_max = (uint32_t)sd;
        e->blk = tcj.blk, e->at = tcj.at - tcm.b0, e->a1 = tcj.a1, e->a2 = tcj.a2, e->sd = sd, e->rt = rt, e->mg = mg;
    }
}
static void tcm_clear(void)
{
    uint32_t b0 = tcs.blocks - 1u;                      /* (this block is counted already and is the test's first) */
    memset(&tcm, 0, sizeof tcm);
    tcm.b0 = b0;
    tcr.fl_n = 0, tcr.fl_cur = tcr.fl_prev = 0;        /* (the floor starts again with the test) */
}
#endif

#if TCB_ON
/* ---------------------------------------------------------------- the reverb job (docs/TWOCORE_STAGE1.md section 9) ---
 * Bus A only (STEREO, LAYER; DUEL's two buses stay on core 0). fx_buses posts "the reverb of this block" (tcb_post) after the sends are final (SPACE, the bypass ramps,
 * the matrix's bus values in song.g) and runs the chorus and the delay itself; at the point where the one-core path calls rev_tail, tcb_rev waits for the job and adds
 * core 1's block into wet. Bit for bit: every reverb model only adds into its output, and the chorus / delay loop and the reverb share no state (their own fields of fx,
 * their own lines; rev_locut's lo_buf, HALL's hl and the scratch tcb_scr are the reverb's). Core 1 writes: tcb_wr, tcb_scr, lo_buf, hl, rev_comb, rev_u, shim, the
 * reverb's fields of fx. Core 0 does not touch them until the job is closed.
 * The take-back rules are part 2's (tcr_part2): done by the deadline -> added; not done -> take; yld -> core 0 runs rev_tail itself (the same samples, "late");
 * claimed and done by the wait limit -> added ("very late", no pause); not done by the limit -> the reverb is SILENT this block: its last sample fades to 0 over the
 * block (no step), the job stays open (no job is posted while it is: core 0 plays part 2 itself), the jobs pause only if the take had no answer; the reverb comes back with a one-block fade-in.
 * A refused job or a word ahead: tc_fail (a strike); core 0 runs the reverb (cleared first and faded in if core 1 had claimed it: it may be half written).
 * The fit: core 1's own run time (tc_mb.brt, written before done) is kept as the largest of two buckets of TCR_FLOOR_BLOCKS blocks; a bucket with no measured job
 * keeps the one before (no fading to "free" without a measurement). A job is posted only when now + that time is before the take-over deadline. */
#define TCJ_REV 0x8000u                 /* the job kind in arg's low half: n | TCJ_REV (part 2's job: n | hash << 16) */
typedef struct {
    uint32_t posted, in_time, late, vlate, silent, refused, nofit, off;   /* reverb jobs posted, and how they ended; blocks it did not fit (core 0 ran it), blocks with the switch off */
    uint32_t noans;                     /* takes of a reverb job that got no answer within TCR_ANSWER_US (the one reason its silent block may pause the jobs) */
    uint32_t nm, rt_max, wt_max, c0_max, c0_n;   /* jobs measured; core 1's longest reverb run, core 0's longest wait for it, core 0's longest bus stage (fx_buses), blocks of that */
    uint64_t rt_sum, wt_sum, c0_sum;    /* (ticks) */
} tcb_stat_t;
static tcb_stat_t tcbs TCB_SECT;          /* (console `k4`; cleared there through tcb.clr) */
static struct {
    uint32_t job;                       /* the reverb job of this block (0: none) */
    uint32_t open;                      /* a reverb job not known to be closed (core 1 may still write the reverb) */
    uint32_t dl, lim;                   /* its take-over deadline and its wait limit */
    uint32_t rm_cur, rm_prev;           /* core 1's longest reverb run (ticks) in the current and the last bucket */
    uint16_t rm_n;                      /* blocks in the current bucket */
    uint8_t later;                      /* blocks after this one in the half (tcr_begin) */
    uint8_t off;                        /* 1: the reverb stays on core 0 (console `k4 0`; the sim's old scenes) */
    uint8_t fin;                        /* the next reverb block fades in (after a silent one) */
    uint8_t clr;                        /* the reverb may be half written (core 1 stopped in a claimed job): cleared before core 0 runs it */
    uint8_t sclr;                       /* the console asks for the figures to be cleared (taken by the audio interrupt) */
    uint8_t rsil;                       /* the reverb is silent this block (core 1 still holds it): mix_sends does not read HALL's side */
    int32_t rl, sl;                     /* the reverb's last sample of the block before (its share of wet) and HALL's side's: a silent block fades from these */
} tcb TCB_SECT;
static int32_t tcb_wr[CTL] TCB_SECT;             /* core 1's reverb block (zeroed by core 0 before the post) */
/* core 1 (range Z, tools/ram_fns_z.py CORE 1: core 1's loop in range X cannot reach the flash by a direct call, Z can): the reverb into tcb_wr. A tail call */
static __attribute__((noinline)) void tcb_c1_rev(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    rev_tail(rev_in, out, n);
}
static void tcb_settle(void);
#define TCB_OR_OPEN || tcb.open
#else
#define TCB_OR_OPEN
#endif

/* ---------------------------------------------------------------- MPJ: the master of block k on core 1 during block k+1's events ---
 * (work/b15/cpu/cores/DESIGN.md section 3: MPJ_ON = TCB_ON.) At the end of blocks 0 .. 2 of a half, when the master is the plain one (no PERFORM stage, no MODE dip,
 * not DUEL) and core 1 is free, core 0 posts "the master of this block" (arg CTL | TCJ_MST) instead of running mix_master, and goes on with the next block's events; core 1 runs
 * mix_master into the block's own slice of the output. The half's last block keeps its master on core 0 (its BYPASS writes wd_sel / bm_sel / cmp_cfg for the block, which the
 * main loop must never see), so no master job is open when the interrupt returns.
 * The master reads mix_l / mix_r / wet, the settings (the UI's, unchanged inside the interrupt), sv.spc / sw_* (SPACE's width: written by mix_sends only), dm_* (written by
 * dm_step / dm_switch / dm_ramp only) and byp_sh, and writes those buffers, its stages' states (sw_*, wdn, bm, cmp, the limiters, the DC blockers) and out. Core 0 waits for the job
 * to close (mpj_sync) before anything of its own that touches them: mix_gather (the next block's mix), dm_step and snd_step (mix_events), a master it runs itself, the
 * deadline's cost read (budget.c reads the master settings); everything else the next block's events and part 1 write is not read by the master (fx.c mix_events' contract).
 * One job at a time on core 1: tcr_begin posts part 2 behind it only once core 1 has CLAIMED the master (else core 0 would overwrite the words before core 1 read them); a
 * master core 1 has not claimed in time is taken back and core 0 runs it, with block k's buffers still untouched: the same samples. A claimed master is never taken back.
 * audio.c runs the block's USB tap, DAC level and click after the next block (mpj_fin), with the click's request latched at the block's own end. Same samples, one block of the
 * DAC's output later in the interrupt (inside the ring's half: no latency) */
#ifndef MPJ_ON
#define MPJ_ON TCB_ON
#endif
#if MPJ_ON
#define TCJ_MST 0x4000u                 /* the job kind in arg's low half (the reverb is 0x8000) */
#define MPJ_LIM_TICKS (TCR_HALF_TICKS / 2u)   /* a claimed master not done by this after core 0 starts waiting: core 1 is stuck (it takes ~150 us) */
typedef struct {
    uint32_t posted, waited, wait_max, own, taken, faults;   /* masters posted; syncs that had to wait, the longest wait (ticks); blocks it did not fit (core 0 ran it); taken back; stuck / refused */
} mpj_stat_t;
static mpj_stat_t mpjs TC_BSS;
static struct {
    uint32_t job;                       /* the open master job (0: none) */
    int32_t *out;                       /* its block's output slice */
    int32_t mg;                         /* its master level (MIX_MG) */
    uint8_t k;                          /* the block in the half (tc_half_begin: 0) */
    uint8_t off;                        /* 1: the master stays on core 0 (console / the sim's runs aimed at job numbers) */
    uint8_t io_busy;                    /* audio.c: something reads the block's output before the next block (the USB audio feed): the master stays on core 0 */
    uint8_t posted_now;                 /* this block's master went to core 1 (audio.c defers the block's DAC steps) */
} mpj TC_BSS;
static void mix_master(int32_t *out, uint32_t n, int perf, int32_t mg);   /* (fx.c, after this file) */
/* core 1 (range Z, tools/ram_fns_z.py: core 1's loop in range X cannot call the flash directly): the master of the posted block */
static __attribute__((noinline)) void mpj_c1(void)
{
    mix_master(mpj.out, CTL, 0, mpj.mg);
}
#define MPJ_SYNC() mpj_sync()
static void mpj_sync(void);
#else
#define MPJ_SYNC() ((void)0)
#endif

/* ---------------------------------------------------------------- the job (core 1) --- */
#ifndef TC_CTX_SECT
#define TC_CTX_SECT                     /* (the unit: the pool's tail beside tc_mb, hal/fm1_core1.h) */
#endif
typedef struct { blockstate_t bs; } __attribute__((aligned(64))) tc_ctx_t;   /* (rounded up to whole 64-byte lines: nothing else shares them) */
static tc_ctx_t tc_ctx TC_CTX_SECT;     /* the block's snapshot: core 0 writes it before tc_post, core 1 reads it after its claim, nobody in between */

/* 16 bits of the snapshot: a misread byte changes it (FNV over the words) */
static uint32_t tc_ctx_hash(const blockstate_t *bs)
{
    const uint32_t *w = (const uint32_t *)bs;
    uint32_t i, h = 0x811C9DC5u;
    for (i = 0; i < sizeof *bs / 4u; i++)
        h = (h ^ w[i]) * 0x01000193u;
    return (h ^ h >> 16) & 0xFFFFu;
}

/* refused like a wrong check value: core 1's own words (bad_job = this job, bad + 1), nothing run. tc_c1_step still answers done; core 0 reads bad */
static void tc_job_refuse(void)
{
    TC_ST(&tc_mb.bad_job, TC_LD(&tc_mb.job));
    TC_SYNC();
    TC_ST(&tc_mb.bad, TC_LD(&tc_mb.bad) + 1u);
}

/* core 1: part 2 for one block, the stages of mix_part with the morph window around them (the order of tests/twocore_sim.c run_part). arg: n | hash << 16 */
static void tc_job_run(uint32_t arg)
{
    track_t *t = &trk[1];
    uint32_t n = arg & 0xFFFFu;
    mixpart_t m;
    int mo;
#if MPJ_ON
    if (arg == (CTL | TCJ_MST)) {                       /* MPJ: the master of the block core 0 just finished (mpj_post) */
        mpj_c1();
        return;
    }
#endif
#if TCB_ON
    if (arg == (CTL | TCJ_REV)) {                       /* the reverb of the block (its inputs: the globals core 0 made final before the post) */
        uint32_t t0 = TC_TICKS();
        tcb_c1_rev(send_r, tcb_wr, CTL);
        TC_ST(&tc_mb.brt, TC_TICKS() - t0);             /* (before done: tc_c1_step syncs, then writes done) */
        return;
    }
#endif
    if (tc_ctx_hash(&tc_ctx.bs) != arg >> 16 || n != CTL) {   /* (a block is always CTL frames; the stages get the constant CTL, not n: with a variable n the compiler stops folding the block length in the hot filter code (uf_run, uf_voice) and the hot block grows by 68 B) */
        tc_job_refuse();
        return;
    }
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    prb_c1a = fm1_ticks();
#endif
#if DUELL_MEASURE
    sil_ts = TC_TICKS();
#endif
    mo = morph_begin(t, 1);
    if (part_voice(&m, t, CTL, &tc_ctx.bs)) {
        part_fx(&m);
        part_mix(&m);
        part_end(&m);
    } else {
        part_rest(&m);
    }
    if (mo)
        morph_end(t);
#if DUELL_MEASURE
    sil_te = TC_TICKS();
#endif
    /* STAGE 2: bus B */
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    prb_c1b = fm1_ticks();
#endif
}

#if MPJ_ON
/* ---------------------------------------------------------------- MPJ, core 0's side --- */
enum { MPJ_OPEN, MPJ_RUNNING, MPJ_CLOSED, MPJ_YIELDED, MPJ_REFUSED };
/* the open master job's state from core 1's words. Core 1 answers jobs in order, so a later job's claim, done or yld means the master is done. Only the master can be yielded
 * while it is the newest job (tcr_begin posts nothing behind an unclaimed master) */
static uint32_t mpj_state(uint32_t j)
{
    uint32_t d, y, c, b;
    TC_SYNC();
    d = TC_LD(&tc_mb.done);
    y = TC_LD(&tc_mb.yld);
    c = TC_LD(&tc_mb.claim);
    b = TC_LD(&tc_mb.bad_job);
    if (y == j)
        return MPJ_YIELDED;
    if (b == j)
        return MPJ_REFUSED;
    if (d == j || (int32_t)(d - j) > 0 || (int32_t)(c - j) > 0 || (int32_t)(y - j) > 0)
        return MPJ_CLOSED;
    return c == j ? MPJ_RUNNING : MPJ_OPEN;
}
/* core 0 runs the open master itself (core 1 never touched it: yielded, refused, or never claimed before it stopped): block k's buffers are untouched until mpj_sync returns */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static void mpj_own(void)
{
    mpj.job = 0;
    mix_master(mpj.out, CTL, 0, mpj.mg);
}
/* wait for core 1 to CLAIM the open master (tcr_begin, before it posts part 2 behind it), or take it back: on return, the master is claimed, closed, or done by core 0 */
static void mpj_claimed(void)
{
    uint32_t j = mpj.job, t1, s;
    if (!j)
        return;
    t1 = TC_TICKS() + TCR_ANSWER_TICKS;
    while ((s = mpj_state(j)) == MPJ_OPEN && tc.up && (int32_t)(TC_TICKS() - t1) < 0)
        ;
    if (s != MPJ_OPEN || !tc.up)
        return;                                         /* (claimed, closed, yielded, refused or core 1 stopped: mpj_sync settles the last three) */
    tc_take(j);                                         /* not claimed in time: ask for it back */
    t1 = TC_TICKS() + TCR_ANSWER_TICKS;
    while ((s = mpj_state(j)) == MPJ_OPEN && (int32_t)(TC_TICKS() - t1) < 0)
        ;
    mpjs.taken++;
    if (s == MPJ_OPEN) {                                /* no answer: core 1 is stuck (a strike), the master is core 0's */
        mpjs.faults++;
        tc_fail(TCR_NOANSWER);
        mpj_own();
    }
}
/* the open master job closed: wait for core 1, or run it on core 0 when core 1 gave it back, refused it or stopped before claiming it. A claimed master that does not finish in
 * MPJ_LIM_TICKS (core 1 stuck in it): core 1 is stopped (a strike) and the block's output slice is silence (its master states may be half updated; a fault path only) */
static void mpj_sync(void)
{
    uint32_t j = mpj.job, t0, s, i;
    if (!j)
        return;
    mpj_claimed();
    if (!mpj.job)
        return;
    t0 = TC_TICKS();
    while ((s = mpj_state(j)) == MPJ_RUNNING || s == MPJ_OPEN) {
        if (!tc.up) {                                   /* (core 1 stopped meanwhile: tc_watch, or another fault) */
            if (s == MPJ_OPEN) {
                mpj_own();
                return;
            }
            break;
        }
        if ((int32_t)(TC_TICKS() - t0 - MPJ_LIM_TICKS) >= 0) {
            mpjs.faults++;
            tc_fail(TCR_HANG);
            break;
        }
    }
    if (s == MPJ_YIELDED || s == MPJ_REFUSED) {
        if (s == MPJ_REFUSED) {
            mpjs.faults++;
            tc_fail(TCR_BADJOB);
        }
        mpj_own();
        return;
    }
    if (s != MPJ_CLOSED) {                              /* stuck in the claimed master: silence for the block */
        for (i = 0; i < 2u * CTL; i++)
            mpj.out[i] = 0;
    }
    {
        uint32_t w = TC_TICKS() - t0;
        if (w > 2u * TC_TICKS_PER_US)
            mpjs.waited++;
        if (w > mpjs.wait_max)
            mpjs.wait_max = w;
    }
    mpj.job = 0;
}
/* mix_block, instead of mix_master: post the block's master to core 1 when it may go there; returns 1 if posted */
static int mpj_post(int32_t *out, int perf, int32_t mg)
{
    mpj.posted_now = 0;
    if (mpj.off || mpj.io_busy || mpj.k >= TCR_BLOCKS - 1u || perf || dm_split || dm_g != DM_ONE || dm_dir || !tc.up || tc.park || tcr.paused || tcr.open TCB_OR_OPEN ||
        mpj.job || !tc_closed() TCR_OR_NOCORE1) {
        mpjs.own += mpj.k < TCR_BLOCKS - 1u;
        return 0;
    }
    mpj.out = out;
    mpj.mg = mg;
    mpj.job = tc_post(CTL | TCJ_MST);                   /* (tc_post syncs the words above before the job word) */
    mpjs.posted++;
    mpj.posted_now = 1;
    return 1;
}
#endif

/* ---------------------------------------------------------------- the deadline (core 0) --- */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static uint32_t tcr_active(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    return n;
}
/* The latest tick at which core 0 can still play part 2 itself and finish the half in time: the half's end, less
 *   part 2's cost at its current settings (its fixed stages and its sounding voices),
 *   the rest of this block (gather, sends, master: the globals),
 *   the blocks still to come, each at the whole one-core cost (both parts and the globals: the worst case, core 1 late again),
 *   and TCR_SLACK_TICKS.
 * The costs are the NOTES table of budget.c (1/100 % of a half's time for a block's worth), with a 15 % margin in them (BUDGET_DL_MARGIN: part_dl, global_cost_dl). The table's
 * items are read at a half's first block; the sounding voices at every block (a count over 8 voices each). Core 1 is idle (the last job is closed)
 * when this runs, so reading part 2's settings is safe. It reads neither BUDGET_LIMIT, BUDGET_MARGIN nor BUDGET_HO (the NOTES caps follow them, this deadline does not: tests/deadline_test.c). The wait limit is
 * the later of the 1.15 one and the true-cost one less TCR_SLACK (below); the deadline and the items are unchanged */
#define TCR_TRUE(x) (((x) * 100u + BUDGET_DL_MARGIN - 1u) / BUDGET_DL_MARGIN)   /* a 1.15 item back at its true cost, rounded up (>= the exact 1.00 item) */
static uint32_t tcr_deadline(uint32_t now, int *nofit)
{
    uint32_t k = tcr.blk, c1, c2, need, dl, cap, a1, a2;
    if (k == 0 || !tcr.cost_ok) {
        MPJ_SYNC();                                     /* (MPJ: budget.c reads wd_sel / bm_sel / cmp_cfg, which a running master's BYPASS writes for its block) */
#if DUELL_PROBE_STAGES
        uint32_t pb0 = fm1_ticks();                     /* (probe, test-mode builds: st_budget_us of the console `cpu`; ROADMAP Later 22, finding 6) */
#endif
        const bd_dl_t *d = &bd_dl_buf[bd_dl_i];
        if (bd_dl_ok && (uint32_t)(fm1_ms - d->ms) < BD_DL_AGE_MS) {   /* (from DUELL 1.2 by OSCILL/R, GPL-3.0: tcr_costs): the copy the main loop handed over (budget.h bd_dl_publish): five words */
            tcr.c1f = d->c1f, tcr.c1v = d->c1v, tcr.c2f = d->c2f, tcr.c2v = d->c2v, tcr.g = d->g;
        } else {                                        /* (before the first publish, after a load until the next one, a copy BD_DL_AGE_MS old: worked out here, as before) */
            part_dl(&trk[0], &tcr.c1f, &tcr.c1v);       /* (one bd_part a part) */
            part_dl(&trk[1], &tcr.c2f, &tcr.c2v);
            tcr.g = global_cost_dl();
        }
        tcr.two = (uint8_t)bd_two_now();
        tcr.t1f = TCR_TRUE(tcr.c1f), tcr.t1v = TCR_TRUE(tcr.c1v), tcr.t2f = TCR_TRUE(tcr.c2f), tcr.t2v = TCR_TRUE(tcr.c2v), tcr.tg = TCR_TRUE(tcr.g);
        tcr.cost_ok = 1;
#if DUELL_PROBE_STAGES
        pb0 = fm1_ticks() - pb0;
        if (pb0 > prb_stage_pk[5]) prb_stage_pk[5] = pb0;
#endif
    }
#if TC_MEAS
    tcj.a1 = tcr_active(&trk[0]);
    tcj.a2 = tcr_active(&trk[1]);
    a1 = tcj.a1, a2 = tcj.a2;
#else
    a1 = tcr_active(&trk[0]);
    a2 = tcr_active(&trk[1]);
#endif
    c1 = tcr.c1f + a1 * tcr.c1v;
    c2 = tcr.c2f + a2 * tcr.c2v;
    /* under the two-core rule the parts may hold more notes than one core can play, so the later blocks are counted at core 0's own share (part 1 and the
     * globals: core 1 plays part 2 there again); under the one-core rule at the whole one-core cost as before */
    need = c2 + tcr.g + (TCR_BLOCKS - 1u - k) * (tcr.two ? c1 + tcr.g : c1 + c2 + tcr.g);
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;   /* the latest moment core 0 can still play part 2 itself and finish the half (no slack) */
    dl = cap - TCR_SLACK_NOW;                           /* the table's deadline */
    {   /* the wait limit: with part 2 done by core 1 core 0 still has to do the globals of this block and every later block at the whole one-core cost, so core 1's done word
         * is useful until the half's end less exactly that (= cap + part 2's own cost). Never later than the half's end (the globals are >= 0).
         * the later of that (the 1.15 table) and the same rest at TRUE cost (the items brought back as tcr_deadline_true does, rounded up) less
         * TCR_SLACK: the cushion is a flat 0.2 block instead of 15 % of the rest. Measured on the unit (312 clean setups) the true rest covered core 0's real post-wait need
         * at the half's peak in every case; core 1's block-0 job then fits the caps of BUDGET_LIMIT (72; tests/deadline_test.c CORE 1). Never after the half's end, but for what the
         * ring gives (tcr_ring) */
        uint32_t rest = need > c2 ? need - c2 : 0u, rt, c1t = tcr.t1f + a1 * tcr.t1v;
        int32_t lo, lt;
        rt = tcr.tg + (TCR_BLOCKS - 1u - k) * (tcr.two ? c1t + tcr.tg : c1t + tcr.t2f + a2 * tcr.t2v + tcr.tg);
        rt = rt > TCR_NEED_MAX ? TCR_NEED_MAX : rt;
        lo = (int32_t)TCR_HALF_TICKS - (int32_t)(rest * TCR_BLOCK_TICKS / 10000u);          /* (ticks after the half's start; negative: before it) */
        lt = (int32_t)TCR_HALF_TICKS - (int32_t)(rt * TCR_BLOCK_TICKS / 10000u) - (int32_t)TCR_SLACK_NOW;
        lo = lt > lo ? lt : lo;
        lo = lo < (int32_t)TCR_HALF_TICKS ? lo : (int32_t)TCR_HALF_TICKS;
        tcr.lim = tcr.t0 + (uint32_t)lo + tcr_ring;
    }
    *nofit = 0;
#if TC_MEAS
    tcr.cap = cap;
    /* BENCHT3, the floor: the deadline is not earlier than core 1's own measurement says it needs (now + its recent maximum run time + the slack), but never later than
     * cap, so core 0 can still play part 2 itself without a miss. If now + the recent maximum is already past cap, the job would be very late whatever the deadline:
     * no job (nofit), core 0 plays part 2 now; only when the table's deadline itself was still ahead (else it is the plain "deadline past") */
    if (TCR_FLOOR_NOW) {
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm && (int32_t)(dl - now) > 0) {
            uint32_t tgt = now + rm + TCR_SLACK_NOW;
            if ((int32_t)(now + rm - cap) > 0)
                *nofit = 1;
            else if ((int32_t)(tgt - dl) > 0)
                dl = (int32_t)(tgt - cap) > 0 ? cap : tgt;
        }
    }
#else
    (void)now;
#endif
    return dl;
}

/* the block-0 take-over at the caps of margin 1.00. Called only under the two-core rule when tcr_deadline's deadline (the 1.15 table) is already past at
 * the post, i.e. when there is no take-over otherwise (tcr_begin's "nott" path: a core 1 that has not started by the wait limit = part 2 silent + a pause). The same
 * sum as tcr_deadline with each item at the true cost (1.00), taken from the 1.15 items and rounded UP (ceil(x * 100 / 115) >= the exact 1.00 item, never under it), less the same
 * slack. If that moment is still ahead of now and before the wait limit, it is the take-over deadline: a job core 1 has not started by then is played by core 0 (no click);
 * a job core 1 is running is waited for up to the wait limit, as usual. Otherwise dl comes back unchanged (the "nott" path). The wait limit is not touched. */
static uint32_t tcr_deadline_true(uint32_t now, uint32_t dl)
{
    uint32_t k = tcr.blk, c1, c2, need, cap, dt;
    c1 = tcr.t1f + tcr_active(&trk[0]) * tcr.t1v;      /* (the true items tcr_deadline keeps; the same values as TCR_TRUE of the 1.15 ones) */
    c2 = tcr.t2f + tcr_active(&trk[1]) * tcr.t2v;
    need = c2 + tcr.tg + (TCR_BLOCKS - 1u - k) * (c1 + tcr.tg);   /* (two-core rule only: the later blocks at core 0's own share, as tcr_deadline) */
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    dt = cap - TCR_SLACK_NOW;
#if TC_MEAS
    if (TCR_FLOOR_NOW) {   /* BENCHT3's floor (a diagnosis switch, off by default) on this deadline too, as tcr_deadline has it: not earlier than now + core 1's recent maximum
                            * run time + the slack, never later than this cap; a job that cannot fit before the cap gets no take-over here (the "nott" path: wait to the limit). Without it the later
                            * wait limit would let a slow job overshoot this deadline (very late) where the floor run waits for it in time */
        uint32_t rm = tcr.fl_cur > tcr.fl_prev ? tcr.fl_cur : tcr.fl_prev;
        if (rm) {
            if ((int32_t)(now + rm - cap) > 0)
                return dl;
            if ((int32_t)(now + rm + TCR_SLACK_NOW - dt) > 0)
                dt = (int32_t)(now + rm + TCR_SLACK_NOW - cap) > 0 ? cap : now + rm + TCR_SLACK_NOW;
        }
    }
#endif
    if ((int32_t)(dt - now) > 0 && (int32_t)(dt - tcr.lim) < 0) {
#if TC_MEAS
        tcr.cap = cap;                                  /* (bench measurement: the posted deadline is this true-cost one, so its ceiling is this cap (later than the 1.15 table's)) */
#endif
        return dt;
    }
    return dl;
}
/* the deadline a job is posted with (tcr_begin; tests/deadline_test.c checks it for every setup): tcr_deadline, and under the two-core rule, when that is already past, the true-cost one */
static uint32_t tcr_post_deadline(uint32_t now, int *nofit)
{
    uint32_t dl = tcr_deadline(now, nofit);
    if (tcr.two && (int32_t)(dl - now) <= 0 && !*nofit)
        dl = tcr_deadline_true(now, dl);
    return dl;
}

/* ---------------------------------------------------------------- the runner (core 0) --- */
/* the start of a half (audio.c, before its first block): the clock the deadlines are measured from */
static void tc_half_begin(uint32_t t0)
{
    tcr.t0 = t0;
    tcr.t0_ok = 1;
    tcr.blk = 0;
#if MPJ_ON
    MPJ_SYNC();                                         /* (none is open here: the half's last block keeps its master on core 0; a safety net) */
    mpj.k = 0;
#endif
#if TC_MEAS
    tcm_half();
#endif
}

/* main loop (main.c, beside tc_watch): the jobs paused or core 1 stopped: notes above a part's number fade out at once (the next block does it, in the
 * audio interrupt: the voices are not touched from here). Asked once for each pause or stop */
static uint8_t tc_say;          /* 1 = the unit plays on one core and the screen has not said it yet (ui_input.c ui_notices says it once, then clears this) */
static uint8_t tc_boot_looked;  /* the power-on state of core 1 was looked at (tc_trim_poll) */
static void tc_trim_poll(void)
{
    uint8_t on = tcr.paused || tc.failed;
    if (on && !tcr.trim_on) {
        tcr.trim = 3u;
        tc_say = 1;                                     /* (one core now, for a pause or for the rest of the session) */
    }
    tcr.trim_on = on;
    if (!tc_boot_looked) {                              /* the first pass: core 1 did not start at this power-on (the last session ended in a fault, or the boot guard skipped it) */
        tc_boot_looked = 1;
        if (TC_AUTO_ARM && !tc.up && !tc.failed)
            tc_say = 1;
    }
}

enum { TCR_PW_FAULT, TCR_PW_RUN, TCR_PW_WIN, TCR_PW_LATE };   /* why the jobs pause (BENCHT3): a real fault / a run of very late blocks / K very late blocks in the window / a run of late blocks */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static void tcr_pause(uint32_t now, uint32_t why)
{
    if (!tcr.paused) {
        tcr.paused = 1;
        tcr.pause_t = now;
        tcs.pauses++;
        if (why == TCR_PW_FAULT)
            tcs.pause_fault++;
        else if (why == TCR_PW_RUN)
            tcs.pause_run++;
        else if (why == TCR_PW_WIN)
            tcs.pause_win++;
        else
            tcs.pause_late++;
    }
}

/* a very late block whose job finished inside its half (nothing silent, refused or wrong): it pauses the jobs only when it is the vrun-th in a row (TCR_VLATE_NOW), or
 * the vwin_k-th within the window (the ring of the last times; a gap longer than the window starts the chain again, so a stale slot never counts). Else it is counted
 * (vlate_ok) and core 1 goes on */
static void tcr_vlate_done(uint32_t now)
{
    uint32_t k = TCR_VWINK_NOW, win = 0;
    if (k > TCR_VWIN_MAX)
        k = TCR_VWIN_MAX;
    if (k) {
        if (tcr.vw_n && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - 1u) % TCR_VWIN_MAX]) > TCR_VWINT_NOW)
            tcr.vw_n = 0;
        tcr.vw_t[tcr.vw_i % TCR_VWIN_MAX] = now;
        tcr.vw_i = (uint8_t)((tcr.vw_i + 1u) % TCR_VWIN_MAX);
        if (tcr.vw_n < TCR_VWIN_MAX)
            tcr.vw_n++;
        win = tcr.vw_n >= k && (uint32_t)(now - tcr.vw_t[(tcr.vw_i - k) % TCR_VWIN_MAX]) <= TCR_VWINT_NOW;
    }
    if (TCR_VLATE_NOW && ++tcr.vlate_run >= TCR_VLATE_NOW)   /* (BENCHT4: the run rule is off at 0; then the run is not even counted) */
        tcr_pause(now, TCR_PW_RUN);
    else if (win)
        tcr_pause(now, TCR_PW_WIN);
    else
        tcs.vlate_ok++;
}

/* an old job: core 1 stopped (its words are final: a claimed job may have left part 2 half written, else part 2 is untouched), or it is closed now */
static void tcr_settle(void)
{
    if (!tcr.open)
        return;
    if (!tc.up) {
        uint32_t a = tc_answer(tcr.open);
        if (a == TCA_CLAIMED || a == TCA_BAD)
            tcr.fade2 = 1;
        tcr.open = 0;
    } else if (tc_closed()) {
#if DUELL_MEASURE
        if (sil.pend) {
            uint16_t *w = sil.w[(sil.n - 1u) % SIL_N];
            w[4] = SIL16(sil_ts - sil.t0), w[5] = SIL16(sil_te - sil.t0);
            sil.pend = 0;
        }
#endif
#if TC_MEAS
        tcm_collect(tcr.open);                          /* (a very late job that finished after its half) */
#endif
        tcr.open = 0;
    }
}

/* core 0 plays part 2 itself: the one-core order. After a core 1 stopped in the middle of it, its voices fade out first (voice_kill, the one-block fade) */
static void tcr_play2(const blockstate_t *bs, uint32_t n)
{
    track_t *t = &trk[1];
    int mo;
    if (tcr.fade2) {
        uint32_t i;
        tcr.fade2 = 0;
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && t->v[i].stage != 4u)
                voice_kill(&t->v[i]);
    }
    if (tcr.trim & 2u) {
        tcr.trim &= (uint8_t)~2u;
        tcs.trims += voice_trim_now(t);
    }
    mo = morph_begin(t, 1);
    mix_part(t, n, bs);
    if (mo)
        morph_end(t);
}

/* after the block's snapshot, before part 1: settle the old job, resume after the calm period, and post this block's job if the hand-over is on */
static void tcr_begin(const blockstate_t *bs, uint32_t n)
{
    uint32_t now = TC_TICKS(), dl;
    int nofit;
    tcs.blocks++;
    tcr.job = 0;
    tcr.skip2 = 0;
#if TC_MEAS
    if (tcm.clr)
        tcm_clear();
#endif
    if (!tcr.t0_ok) {
        tcr.t0 = now;
        tcr.t0_ok = 1;
    }
#if TC_MEAS
    if (++tcr.fl_n >= TCR_FLOOR_BLOCKS)                 /* (the floor's buckets turn over by blocks, not by jobs, so a maximum that stopped the jobs fades too) */
        tcr.fl_n = 0, tcr.fl_prev = tcr.fl_cur, tcr.fl_cur = 0;
#endif
    tcr_settle();
#if TCB_ON
    tcb.later = (uint8_t)(TCR_BLOCKS - 1u - tcr.blk);
    tcb_settle();
#endif
    {   /* both parts on core 0 from this block (core 1 down, paused, or a flash park): the one-core numbers hold at once (trk_nvoice reads bnotes1), and the
         * notes above them fade now (voice_trim_now: the one-block fade), not at the main loop's next pass */
        uint8_t one = (uint8_t)(!tc.up || tc.park || tcr.paused TCR_OR_NOCORE1);
        if (one && !bd_one_now)
            tcr.trim = 3u;
        bd_one_now = one;
    }
    if (tcr.trim & 1u) {
        tcr.trim &= (uint8_t)~1u;
        tcs.trims += voice_trim_now(&trk[0]);
    }
    if (tcr.paused && (int32_t)(now - tcr.pause_t - TCR_CALM_NOW) >= 0) {
        tcr.paused = 0;
        tcr.late_run = tcr.vlate_run = 0;
        tcr.vw_n = 0;
        tcs.resumes++;
    }
    if (!tc.up || tc.park || tcr.paused || tcr.open TCR_OR_NOCORE1 TCB_OR_OPEN) {   /* (a late reverb job still open: core 1 is busy, core 0 plays part 2) */
#if TC_MEAS
        tcr.own_why = !tc.up || TCR_NOCORE1_NOW ? TCM_OWN_DOWN : tc.park ? TCM_OWN_PARK : TCM_OWN_PAUSE;
#endif
        return;                                         /* core 0 plays part 2 itself, or waits for the open job (tcr_part2) */
    }
    dl = tcr_post_deadline(now, &nofit);                /* (the 1.15 deadline, or when that is past the true-cost one if it is still ahead) */
    tcr.nott = 0;
    if (tcr.two && ((int32_t)(dl - now) <= 0 || nofit)) {   /* two-core numbers sound and core 0 can no longer take part 2 back in time: post it all the same, no take-over */
        tcr.nott = 1;
        dl = tcr.lim;
        nofit = 0;
    }
    if ((int32_t)(dl - now) <= 0 || nofit) {
#if TC_MEAS
        tcr.own_why = TCM_OWN_DL;
        if (nofit)
            tcr.own_why = TCM_OWN_FL;
#endif
        return;                                         /* the half is too far gone to wait for core 1 (or core 1's measured run time does not fit before the latest deadline: not a fault) */
    }
#if MPJ_ON
    mpj_claimed();                                      /* (part 2 goes behind the master only once core 1 has claimed it) */
    if (!tc.up)
        return;                                         /* (core 1 stopped by it: core 0 plays part 2, tcr_part2's "no job") */
#endif
    tc_ctx.bs = *bs;
    tcr.dl = dl;
#if TC_MEAS
    tcj.t_post = TC_TICKS();                            /* (before the post, so core 1 cannot see the job before this tick) */
    tcj.blk = tcr.blk;
    tcj.t0 = tcr.t0;
    tcj.at = tcs.blocks;
    tcj.vl = 0;
    tcm.posted++;
#endif
#if DUELL_MEASURE
    sil.post = TC_TICKS(), sil.blk = tcr.blk;
#endif
    tcr.job = tc_post(n | (uint32_t)tc_ctx_hash(&tc_ctx.bs) << 16);
    tcr.open = tcr.job;
}

/* a fault of core 1 found by the runner: stopped for the session, a strike, core 0 plays part 2 (faded out first if core 1 had claimed the job) */
static void tcr_fault(uint32_t why, const blockstate_t *bs, uint32_t n)
{
    tc_fail(why);
    tcs.refused++;
    tcr_settle();
    tcr_play2(bs, n);
}

#if DUELL_MEASURE
static __attribute__((always_inline)) inline void sil_event(uint32_t kind)
{
    uint16_t *w = sil.w[sil.n % SIL_N];
    sil.n++, sil.nb[sil.blk % TCR_BLOCKS]++, sil.nott += kind == 2u, sil.pend = kind == 1u, sil.t0 = tcr.t0;
    w[0] = (uint16_t)(kind | sil.blk << 4 | tcr_active(&trk[0]) << 8 | tcr_active(&trk[1]) << 12);
    w[1] = (uint16_t)(fm1_ms - sil.note_ms), w[2] = SIL16(tcr.lim - tcr.t0), w[3] = SIL16(sil.post - tcr.t0);
    w[4] = w[5] = w[6] = w[7] = 0, w[8] = (uint16_t)(tcr.t1f + tcr_active(&trk[0]) * tcr.t1v), w[9] = (uint16_t)fm1_ms;
}
/* the half's end (audio.c): how long it took, into its events */
static __attribute__((always_inline)) inline void sil_half(uint32_t all)
{
    for (; sil.h0 != sil.n; sil.h0++)
        sil.w[sil.h0 % SIL_N][6] = SIL16(all);
}
#endif
/* after part 1: part 2 of this block is on core 1 (wait for it, the late path), or core 0 plays it, or it stays silent */
static void tcr_part2(const blockstate_t *bs, uint32_t n)
{
    uint32_t j = tcr.job, a, lim = tcr.lim, t1;
    int vl = 0;                                         /* very late: counted already */
    int noans = 0;                                      /* no answer to the take: a fault even if core 1 finishes the job later */
    if (tcr.blk < TCR_BLOCKS - 1u)
        tcr.blk++;
    if (!j) {
        if (tcr.open) {                                 /* core 1 still holds an older job: part 2 is its until it is done */
            tcs.wait++;
            tcs.silent++;
#if DUELL_MEASURE
            sil.waits++, sil.w[(sil.n - 1u) % SIL_N][7]++;
#endif
            tcr.skip2 = 1;
        } else {
            tcs.own++;
#if TC_MEAS
            tcm.own[tcr.own_why]++;
#endif
            tcr_play2(bs, n);
        }
        return;
    }
    while ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED)
        if ((int32_t)(TC_TICKS() - tcr.dl) >= 0)
            break;
    if (a == TCA_NONE || a == TCA_CLAIMED) {            /* not done by the deadline: take it back and see what core 1 says */
        tc_take(j);
        t1 = TC_TICKS() + TCR_ANSWER_TICKS;
        if ((int32_t)(t1 - lim) > 0)
            t1 = lim;                                   /* (the wait for the answer is inside the limit too) */
        while ((a = tc_answer(j)) == TCA_NONE && (int32_t)(TC_TICKS() - t1) < 0)
            ;
        if (a == TCA_YIELD && tcr.nott) {               /* it had not started and core 0 has no time left for part 2: silent this block (core 1 never touched it). No pause:
                                                         * core 1 answered (it is alive, only late); a pause would put both parts on core 0 for TCR_CALM_MS and trim the notes */
            tcs.late++;
            tcs.silent++;
#if DUELL_MEASURE
            sil_event(2u);
#endif
            tcr.open = 0;
            tcr.skip2 = 1;
            return;
        }
        if (a == TCA_YIELD) {                           /* it had not started: core 0 plays part 2, no click */
            tcs.late++;
            tcr.open = 0;
            tcr.vlate_run = 0;
            if (++tcr.late_run >= TCR_LATE_NOW)
                tcr_pause(TC_TICKS(), TCR_PW_LATE);
            tcr_play2(bs, n);
            return;
        }
        if (a == TCA_CLAIMED || a == TCA_NONE) {        /* it is on it (or stuck): wait for done, but not past the wait limit (BENCHT4; up to BENCHT3: the end of the half) */
            if (a == TCA_NONE)
                tcs.noanswer++, noans = 1;
            while ((a = tc_answer(j)) == TCA_CLAIMED || a == TCA_NONE)
                if ((int32_t)(TC_TICKS() - lim) >= 0)
                    break;
            vl = 1;
            tcs.vlate++;
#if TC_MEAS
            tcj.vl = 1;
#endif
            tcr.late_run = 0;
            if (a == TCA_YIELD) {                       /* (no answer in time, then yld: it never touched part 2) */
                tcr_pause(TC_TICKS(), TCR_PW_FAULT); /* [no answer] */
                tcr.open = 0;
                tcr_play2(bs, n);
                return;
            }
            if (a == TCA_CLAIMED || a == TCA_NONE) {    /* not done by the wait limit: part 2 silent for this block, core 0 touches nothing of it */
                /* a pause only for a core 1 that gave no answer to the take (a real fault). A late but answering core 1 is not paused: the job stays open, part 2 stays
                 * silent until it is done (tcr_settle closes it at a block's start), then the jobs go on at once; a hung core 1 stops beating and tc_watch stops it after
                 * TC_HANG_MS. (A TCR_CALM_MS pause would put both parts on core 0 and trim the notes) */
                if (noans) /* [silent b15] */
                    tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcs.silent++;
#if DUELL_MEASURE
                sil_event(1u);
#endif
                tcr.skip2 = 1;
                return;
            }
            /* done inside the half: a real fault only if there was no answer to the take or the answer is wrong (below); else a very late block that did no harm */
            if (noans || a != TCA_DONE || TC_LD(&tc_mb.bad))
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
            else
                tcr_vlate_done(TC_TICKS());
        }
    }
    if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
        if (!vl) {                                      /* (done by the deadline, or between it and the take) */
            tcs.in_time++;
            tcr.late_run = tcr.vlate_run = 0;
        }
#if TC_MEAS
        tcm_collect(j);
#endif
        tcr.open = 0;                                   /* (a very late one that is done: its sums are good) */
        return;
    }
    if (vl)
        tcs.vlate--;                                    /* (counted as refused, once) */
    tcr_fault(a == TCA_BAD ? TCR_BADWORD : TCR_BADJOB, bs, n);   /* refused (a check value, a snapshot), or a word ahead */
}

#if TCB_ON
/* ---------------------------------------------------------------- the reverb job, core 0's side (see the comment at tcb_stat_t) --- */
/* an open reverb job at a block's start (tcr_begin): closed now (its late run time counts for the fit), or core 1 was stopped (a claimed job may have left the reverb half
 * written: it is cleared before core 0 runs it again) */
static void tcb_settle(void)
{
    if (tcb.sclr) {
        tcb.sclr = 0;
        memset(&tcbs, 0, sizeof tcbs);
    }
    if (++tcb.rm_n >= TCR_FLOOR_BLOCKS) {               /* (the buckets turn over by blocks; one with no measured job keeps the old maximum) */
        tcb.rm_n = 0;
        if (tcb.rm_cur)
            tcb.rm_prev = tcb.rm_cur, tcb.rm_cur = 0;
    }
    if (!tcb.open)
        return;
    if (!tc.up) {
        uint32_t a = tc_answer(tcb.open);
        if (a == TCA_CLAIMED || a == TCA_BAD)
            tcb.clr = 1;
        tcb.open = 0;
    } else if (tc_closed()) {
        uint32_t rt = TC_LD(&tc_mb.brt);
        if (rt > tcb.rm_cur)
            tcb.rm_cur = rt;
        tcb.open = 0;
    }
}

/* fx_buses, bus A, before the chorus: post this block's reverb when core 1 may take it and its measured time fits before the take-over deadline. The deadline is
 * tcr_deadline's with the reverb in place of part 2: the half's end less this block's globals (the reverb and the master: inside tcr.g), the blocks still to come
 * (core 0's own share under the two-core rule, else the whole one-core cost) and the slack; the wait limit is the same without the slack. tcr's cost items are
 * the ones tcr_deadline read at this half's first block (or a block before: still a sound estimate) */
static void tcb_post(const int32_t *rev_in, uint32_t n)
{
    uint32_t now, c1, c2, need, cap, rm, i, l = tcb.later;
    tcb.job = 0;
    if (tcb.off) {
        tcbs.off++;
        return;
    }
    if (!tc.up || tc.park || tcr.paused || tcr.open || tcb.open || !tcr.cost_ok || !tcr.t0_ok || rev_in != send_r || n != CTL TCR_OR_NOCORE1 || !tc_closed())
        return;                                         /* (core 1 not free, or not this bus's own call: core 0 runs the reverb, the one-core path) */
    c1 = tcr.c1f + tcr_active(&trk[0]) * tcr.c1v;
    c2 = tcr.c2f + tcr_active(&trk[1]) * tcr.c2v;
    need = tcr.g + l * (tcr.two ? c1 + tcr.g : c1 + c2 + tcr.g);
    if (need > TCR_NEED_MAX)
        need = TCR_NEED_MAX;
    cap = tcr.t0 + TCR_HALF_TICKS - need * TCR_BLOCK_TICKS / 10000u;
    rm = tcb.rm_cur > tcb.rm_prev ? tcb.rm_cur : tcb.rm_prev;
    now = TC_TICKS();
    if ((int32_t)(now + rm - (cap - TCR_SLACK_NOW)) >= 0) {
        tcbs.nofit++;                                   /* (core 1's measured time would end past the deadline: core 0 runs it, nothing is lost) */
        return;
    }
    for (i = 0; i < CTL; i++)
        tcb_wr[i] = 0;
    tcb.dl = cap - TCR_SLACK_NOW;
    tcb.lim = cap + tcr_ring;
    tcbs.posted++;
    tcb.job = tcb.open = tc_post(CTL | TCJ_REV);
#ifdef TCB_TEST_POSTED
    TCB_TEST_POSTED();                                  /* (tests/twocore_sim.c: the audit of what core 0 writes beside the job) */
#endif
}

/* the reverb's block added into wet with a fade-in (g = (i + 1) / n), and HALL's side the same: after a silent block */
static void tcb_fadein(int32_t *wet, int32_t *r, uint32_t n)
{
    uint32_t i, d = 65536u / n, g = d;
    for (i = 0; i < n; i++, g += d) {
        r[i] = mulq16(r[i], g);
        wet[i] += r[i];
        if (hl.side)
            hl.sd[i] = mulq16(hl.sd[i], g);
    }
}
/* the reverb on core 0 (the one-core path; after a fault or a silent block the clear and the fade-in first). Keeps the last samples for a later silent block */
static void tcb_own(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t i;
    int32_t w;
    if (tcb.clr) {
        tcb.clr = 0;
        rev_clear();                                    /* (core 1 stopped in the middle of it: from silence, faded in) */
        tcb.fin = 1;
    }
    if (tcb.fin) {
        tcb.fin = 0;
        for (i = 0; i < n; i++)
            tcb_wr[i] = 0;
        rev_tail(rev_in, tcb_wr, n);
        tcb_fadein(wet, tcb_wr, n);
        tcb.rl = tcb_wr[n - 1u];
    } else {
        w = wet[n - 1u];
        rev_tail(rev_in, wet, n);                       /* (the one-core path, bit for bit) */
        tcb.rl = wet[n - 1u] - w;
    }
    tcb.sl = hl.side ? hl.sd[n - 1u] : 0;
}
/* the reverb silent this block (core 1 still holds it): its last sample and HALL's side fade to 0 over the block, so nothing steps; it fades in when it is back */
static void tcb_silent(int32_t *wet, uint32_t n)
{
    uint32_t i, d = 65536u / n, g = 65536u;
    for (i = 0; i < n; i++) {
        g -= d;
        wet[i] += mulq16(tcb.rl, g);
        mix_l[i] += mulq16(tcb.sl, g);
        mix_r[i] -= mulq16(tcb.sl, g);
    }
    tcb.rl = tcb.sl = 0;
    tcb.fin = 1;
    tcb.rsil = 1;
}

/* the end of the bus paths (fx_bus.c BUS_REV, bus A): the job's block added, or the take-back, or the one-core rev_tail */
static void tcb_rev(const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t j = tcb.job, a, t1, tw, i;
    int vl = 0, noans = 0;
    tcb.rsil = 0;
    if (!j) {
        if (tcb.open)
            tcb_silent(wet, n);                         /* (an older job still runs: the reverb is core 1's) */
        else
            tcb_own(rev_in, wet, n);
        return;
    }
    tcb.job = 0;
    tw = TC_TICKS();
    while ((a = tc_answer(j)) == TCA_NONE || a == TCA_CLAIMED)
        if ((int32_t)(TC_TICKS() - tcb.dl) >= 0)
            break;
    if (a == TCA_NONE || a == TCA_CLAIMED) {            /* not done by the deadline: take it back and see what core 1 says */
        tc_take(j);
        t1 = TC_TICKS() + TCR_ANSWER_TICKS;
        if ((int32_t)(t1 - tcb.lim) > 0)
            t1 = tcb.lim;
        while ((a = tc_answer(j)) == TCA_NONE && (int32_t)(TC_TICKS() - t1) < 0)
            ;
        if (a == TCA_CLAIMED || a == TCA_NONE) {        /* it is on it (or stuck): wait for done, not past the wait limit */
            noans = a == TCA_NONE;
            tcbs.noans += (uint32_t)noans;
            while ((a = tc_answer(j)) == TCA_CLAIMED || a == TCA_NONE)
                if ((int32_t)(TC_TICKS() - tcb.lim) >= 0)
                    break;
            if (a == TCA_CLAIMED || a == TCA_NONE) {    /* not done by the wait limit: silent this block, the job stays open (a pause only if the take had no answer, as tcr_part2) */
                tcbs.silent++;
                if (noans) /* [k4 silent b15] */
                    tcr_pause(TC_TICKS(), TCR_PW_FAULT);
                tcb_silent(wet, n);
                return;
            }
            vl = a != TCA_YIELD;
        }
        if (a == TCA_YIELD) {                           /* it had not started: core 0 runs the reverb, the same samples */
            tcbs.late++;
            tcb.open = 0;
            if (noans)
                tcr_pause(TC_TICKS(), TCR_PW_FAULT);
            tcb_own(rev_in, wet, n);
            return;
        }
    }
    if (a == TCA_DONE && !TC_LD(&tc_mb.bad)) {
        uint32_t rt = TC_LD(&tc_mb.brt), wt = TC_TICKS() - tw;
        if (vl)
            tcbs.vlate++;
        else
            tcbs.in_time++;
        if (noans)
            tcr_pause(TC_TICKS(), TCR_PW_FAULT);
        if (rt > tcb.rm_cur)
            tcb.rm_cur = rt;
        tcbs.nm++;
        tcbs.rt_sum += rt, tcbs.wt_sum += wt;
        tcbs.rt_max = rt > tcbs.rt_max ? rt : tcbs.rt_max;
        tcbs.wt_max = wt > tcbs.wt_max ? wt : tcbs.wt_max;
        tcb.open = 0;
        if (tcb.fin) {
            tcb.fin = 0;
            tcb_fadein(wet, tcb_wr, n);
        } else {
            for (i = 0; i < n; i++)
                wet[i] += tcb_wr[i];
        }
        tcb.rl = tcb_wr[n - 1u];
        tcb.sl = hl.side ? hl.sd[n - 1u] : 0;
        return;
    }
    /* refused (a check value: core 1 never ran it; or inside the job, done with bad: it ran nothing), or a word ahead: a strike, core 0 runs the reverb */
    tcbs.refused++;
    tc_fail(a == TCA_BAD ? TCR_BADWORD : TCR_BADJOB);
    tcb.open = 0;
    if (a == TCA_BAD)
        tcb.clr = 1;                                    /* (the words do not say whether core 1 ran it: from silence) */
    tcb_own(rev_in, wet, n);
}
/* mix_sends: core 0's bus stage (fx_buses, with what core 0 waited in it), for the console's A/B of the switch */
static void tcb_c0(uint32_t t)
{
    tcbs.c0_n++;
    tcbs.c0_sum += t;
    tcbs.c0_max = t > tcbs.c0_max ? t : tcbs.c0_max;
}
#endif
