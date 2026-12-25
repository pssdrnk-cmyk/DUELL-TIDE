/* SPDX-License-Identifier: GPL-3.0-only */
/* Job 5: HOST-THREAD SIMULATION of the two-core stage 1, written to the UNIT'S protocol (firmware/src/twocore.{h,c}: separate 32-bit words, a sequence number, core 1
 * decides who plays a job) with the real code on both sides. A model of the PROTOCOL, the DATA SEPARATION and the runner's decisions, not of the device's timing.
 *   core 1 (a pthread)        the real tc_c1_step loop (what hal/fm1_core1.h runs in RAM), with the computer hal (tests/twocore_hal_host.h: acquire / release atomics,
 *                             load and store hooks for the fault injection, a simulated clock, a start hook); its job is the real tc_job_run (twocore_run.c: part 2's
 *                             stages into part 2's own pscr / pacc / track), wrapped by sim_job (delays, the bus B check)
 *   core 0 (the main thread)  the firmware's own mix_block (fx_mix.c) with DUELL_TWOCORE on: the real runner (tcr_begin: the deadline, tc_post; part 1; tcr_part2: the wait, the
 *                             take, the three cases, the pause), gather, sends, master. A half is 4 blocks of 32 (as audio.c calls it: tc_half_begin before the first);
 *                             the main-loop passes (tc_watch, tc_trim_poll) are called at the start of each half
 * The clock is simulated: it stands still unless a delay is running (then every 4th read of core 0 moves it a tick), so a healthy core 1 is never late because the machine was
 * busy; the harness sets it to the half's start at every half. A delay of core 1 is "until the clock passes T" (T from the runner's deadline of that job), so every late case happens
 * in the block it is aimed at.
 * Each run is one scene (the nine of partindep_scn.h) in a child process with ONE injected fault:
 *   none          the hand-over at full speed                                                       output = the old combined path (mixsplit_ref.h)
 *   torn1         core 1 reads a new job with the OLD arg / chk once: re-read, run, counted      same
 *   tornp         ... persistently: refused (BADJOB), a strike, core 0 plays part 2 from then on  same
 *   late_pre      core 1 sleeps before it looks: take, yld, core 0 plays it ("late")              same
 *   late_post     core 1 sleeps after its claim, done within its wait limit ("very late", single blocks: nothing pauses, counted as very late without a pause)   same
 *   voff          many very late blocks, 4 in a row and 8 within 2 s among them, with the BENCHT4 defaults: nothing pauses, all counted as very late without a pause   same
 *   vrun / vwin   (TC_MEAS builds, which switch the BENCHT3 rules on as `bench vrun 4` / `bench vwin 8` do) 4 very late blocks in a row (twice) and 3 in a row (once): the pause
 *                 by a run (the first two); 8 very late blocks, never 2 in a row, within 2 s: the pause by the window; 7 of them later: no pause                      same
 *   noans         core 1 sleeps before it looks until past the 100 us answer time of the take, then yields: "no answer", a fault pause, core 0 plays part 2          same
 *   vlong         core 1 sleeps after its claim until 60 ticks past the WAIT LIMIT: core 0 stops waiting AT the limit (checked in every run: it never leaves the wait after the
 *                 limit nor after the half's end), part 2 silent, a fault pause                                                                                        counters only
 *   floor / floorx / nofloor  (TC_MEAS builds) core 1's job in block 0 of every half takes 2,500 ticks longer than the table's first deadline: the floor raises the deadline
 *                 (very late once, then in time); takes 6,000 more (does not fit): own because of the floor, no job; with the floor off: very late in most halves    same
 *   late_run      a run of late blocks pauses the jobs, they resume                                  same
 *   badchk        the store hook corrupts the check value: refused, a strike                         same
 *   stale         the load hook returns the older number for done: not done, the deadline path      same
 *   ahead         a done word ahead (BADWORD)                                                        same
 *   badsnap       the snapshot core 1 reads does not fit its hash: refused like a wrong check       same
 *   hang_pre      core 1 hangs before it looks at a job: part 2 silent until tc_watch stops it (HANG, 100 ms), then core 0 plays it    = a one-core run that skips exactly those blocks
 *   hang_post     core 1 hangs after its claim: the same, its voices fade out when core 0 takes over  = the same with the fade
 *   park          a flash park in the middle of play: no click, output equal, counted
 *   park_stuck    a flash park with core 1 stuck: FLASH after 20 ms simulated                      = as hang_post
 *   silent_late   core 1 finishes a job after its half: part 2 silent, then core 0 plays it       counters only (the late job renders later state)
 *   unarmed / noanswer   the firmware stays on one core: output = the old combined path; the record says why
 * Self-checks (this binary, not with -nomut): core 1 writing part 1's REVERB send once changes the output; core 1 writing bus B's delay half is seen by the bus B check.
 * host_tests.sh twocore also builds mutated copies of the firmware (twocore_mut) that must fail. ThreadSanitizer: host_tests.sh twocore_tsan (-tsan: the runs without a
 * silent window).
 * Built and run by DUELL/host_tests.sh (name: twocore) */
#define DUELL_TWOCORE 1
#define TC_AUTO_ARM 0                                   /* (1.0: every TWOCORE build arms itself; the 'unarmed' scenes of this simulation test the explicit arm (tc_arm): tests/twocore_bench_test.c, tcbench, tests the automatic one) */
#define TC_JOB_RUN sim_job
#include <stdint.h>
static void sim_job(uint32_t arg);
static void tcb_test_posted(void);
#define TCB_TEST_POSTED() tcb_test_posted()             /* (twocore_run.c tcb_post: the K4 audit's hash of the reverb at the post) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "mode_scn.h"                                   /* (scn_eng) */
#include "mixsplit_ref.h"
#include <unistd.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include "partindep_scn.h"

#define MAXB 4300u                                      /* blocks of the longest scene (3 s) */
#define BASE_TICKS 24000u                             /* the simulated clock's start */
#define MS_TICKS (TC_TICKS_PER_US * 1000u)

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok) {
        printf("twocore: FAIL %s\n", what);
        bad++;
    }
    return ok;
}

/* Timing checks. The scenes that inject a delay (late_pre late_post late_run voff vrun vwin noans vlong stale silent_late floor*) count blocks by what the two host threads
 * do against the simulated clock (which blocks end as "no take-over", how many very late blocks fall in a pause, ...). They depend on host scheduling.
 * By default those counts are NOTES (a line "twocore: note ..." in the log, no failure) and what must hold on every machine is checked
 * for all of them: nothing refused, no strike, core 1 up, every block counted once, the pauses add up, core 0 never waits past the limit, the output equals the old path in every
 * run that has no silent block, and up to the first silent block otherwise. Policy boundaries are checked separately without threads.
 * TC_STRICT=1 (the environment) enables the historical timing expectations for local diagnosis; even a quiet host does not guarantee those counts. */
static int strict, notes;
static int expect_t(const char *what, int ok)
{
    if (strict)
        return expect(what, ok);
    if (!ok) {
        printf("twocore: note (a timing count, a failure with TC_STRICT=1) %s\n", what);
        notes++;
    }
    return ok;
}

/* Exercise the real policy functions with a fixed sequence, independent of thread scheduling.
 * These checks also keep the policy mutations meaningful when scene timing counts are diagnostic only. */
/* A new Original drains the FM6 stand-ins (morph_xreset). While core 1 still holds part 2's job (an overrun) it may be rendering those notes, so
 * core 0's main loop must not touch them: the drain is left to the render side's next block (fm6_block). Synthetic state, no threads, in a child.
 * Fails on the unfixed code: the notes' stand-in bits are cleared at once, from the main loop, under a job core 1 still holds. */
static int xreset_child(void)
{
    track_t *t = &trk[1];
    fm6_note_t *n;
    int ok = 1;
    ui_power_on();
    frame();
    host_preset(t, ENGI_FM6, 0);
    fm6_sync(t);
    n = (fm6_note_t *)ENG_MEM(1);
    memset(&fm6_xt[1], 0, sizeof fm6_xt[1]);
    n->live = 1;
    n->xs = 1u;                                         /* a stand-in held on operator 0 */
    fm6_xt[1].sfor[0] = 1u;
    memset(&tcr, 0, sizeof tcr);
    tcr.open = 7u;                                      /* core 1 still holds the job with part 2 */
    morph_xreset(1);
    ok &= n->xs == 1u;                                  /* (not touched from core 0's main loop) */
    ok &= fm6_xt[1].drain == 1u;
    tcr.open = 0;
    fm6_block(t);                                       /* the render side's next block drains */
    ok &= n->xs == 0u && n->xr == 0u && !fm6_xt[1].drain && !fm6_xt[1].dirty && !fm6_xt[1].mute;
    n->xs = 1u;                                         /* with no job open the drain is at once, as before */
    morph_xreset(1);
    ok &= n->xs == 0u && !fm6_xt[1].drain;
    return ok ? 0 : 1;
}
static void xreset_check(void)
{
    int st = 0;
    pid_t pid = fork();
    if (pid == 0)
        _exit(xreset_child());
    waitpid(pid, &st, 0);
    expect("morph_xreset leaves the FM6 stand-ins of part 2 to the render side while core 1 holds its job", WIFEXITED(st) && WEXITSTATUS(st) == 0);
}

static void policy_checks(void)
{
    tcr_t saved_run = tcr;
    tc_stat_t saved_stat = tcs;
    uint32_t i;
#if TC_MEAS
    tcm_cfg_t saved_cfg = tcm_cfg;
    tc_t saved_core = tc;
    uint8_t saved_one = bd_one_now;
#endif
    memset(&tcr, 0, sizeof tcr);
    memset(&tcs, 0, sizeof tcs);
    tcr_pause(BASE_TICKS, TCR_PW_FAULT);
    expect("policy: a fault pauses once and records its reason", tcr.paused && tcs.pauses == 1u && tcs.pause_fault == 1u);
    memset(&tcr, 0, sizeof tcr);
    memset(&tcs, 0, sizeof tcs);
    for (i = 0; i < 32u; i++)
        tcr_vlate_done(BASE_TICKS + i);
    expect("policy: completed very late jobs do not pause with the default run/window settings", !tcr.paused && !tcs.pauses && tcs.vlate_ok == 32u);
#if TC_MEAS
    memset(&tcr, 0, sizeof tcr);
    memset(&tcs, 0, sizeof tcs);
    tcm_cfg.vrun = 4u;
    tcm_cfg.vwin_k = 0u;
    for (i = 0; i < 3u; i++)
        tcr_vlate_done(BASE_TICKS + i);
    expect("policy: three very late jobs do not reach vrun 4", !tcr.paused && tcs.vlate_ok == 3u);
    tcr_vlate_done(BASE_TICKS + 3u);
    expect("policy: the fourth consecutive very late job pauses by run", tcr.paused && tcs.pauses == 1u && tcs.pause_run == 1u && tcs.vlate_ok == 3u);
    memset(&tcr, 0, sizeof tcr);
    memset(&tcs, 0, sizeof tcs);
    tcm_cfg.vrun = 0u;
    tcm_cfg.vwin_k = 8u;
    for (i = 0; i < 7u; i++)
        tcr_vlate_done(BASE_TICKS + i);
    expect("policy: seven very late jobs do not reach vwin 8", !tcr.paused && tcs.vlate_ok == 7u);
    tcr_vlate_done(BASE_TICKS + 7u);
    expect("policy: the eighth very late job within the window pauses by window", tcr.paused && tcs.pauses == 1u && tcs.pause_win == 1u && tcs.vlate_ok == 7u);
    memset(&tcr, 0, sizeof tcr);
    tc.up = 1u;
    tc.park = 0u;
    bd_one_now = 1u;
    tcr.paused = 1u;
    tcr.pause_t = TC_TICKS();
    tcr_begin(0, CTL);
    expect("policy: a paused block is classified as paused, not deadline past", !tcr.job && tcr.own_why == TCM_OWN_PAUSE);
    tc = saved_core;
    bd_one_now = saved_one;
    {
        int nofit;
        uint32_t dl, cap;
        memset(&tcr, 0, sizeof tcr);
        tcr.t0 = BASE_TICKS;
        tcr.blk = 1u;
        tcr.cost_ok = 1u;     /* fixed low costs: no scene setup or host clock is involved */
        tcr.c1f = tcr.c2f = tcr.g = 100u;
        tcm_cfg.floor = 0u;
        dl = tcr_deadline(BASE_TICKS, &nofit);
        cap = tcr.cap;
        tcm_cfg.floor = 1u;
        tcr.fl_cur = dl - BASE_TICKS;
        expect("policy: the floor lifts a deadline when the measured job needs it", tcr_deadline(BASE_TICKS, &nofit) > dl && !nofit);
        tcr.fl_cur = cap - BASE_TICKS;
        expect("policy: the floor never moves the deadline past the takeover cap", tcr_deadline(BASE_TICKS, &nofit) == cap && !nofit);
        tcr.fl_cur++;
        (void)tcr_deadline(BASE_TICKS, &nofit);
        expect("policy: a measured job past the cap is marked as not fitting", nofit);
    }
    tcm_cfg = saved_cfg;
#endif
    tcr = saved_run;
    tcs = saved_stat;
}

enum { F_NONE, F_TORN1, F_TORNP, F_LATE_PRE, F_LATE_POST, F_LATE_RUN, F_BADCHK, F_STALE, F_AHEAD, F_BADSNAP, F_HANG_PRE, F_HANG_POST, F_PARK, F_PARK_STUCK, F_SILENT_LATE,
       F_UNARMED, F_NOANSWER, F_SHARED, F_BUSB, F_TCMCLR, F_VRUN, F_VWIN, F_FLOOR, F_FLOORX, F_NOFLOOR, F_VOFF, F_NOANS, F_VLONG,
       F_K4_LATE_PRE, F_K4_LATE_POST, F_K4_VLONG, F_K4_BADCHK, F_K4_HANG, F_N };
#define F_TRIMSTOP 100                                  /* (the fade run that stops core 1: not one of the scene runs) */
static const char *const FNAME[F_N] = {"none", "torn1", "tornp", "late_pre", "late_post", "late_run", "badchk", "stale", "ahead", "badsnap", "hang_pre", "hang_post", "park",
                                       "park_stuck", "silent_late", "unarmed", "noanswer", "shared", "busb", "tcmclr", "vrun", "vwin", "floor", "floorx", "nofloor", "voff", "noans", "vlong",
                                       "k4_late_pre", "k4_late_post", "k4_vlong", "k4_badchk", "k4_hang"};
/* TIDE K4 (twocore_run.c tcb_*: the reverb of bus A as a second job of the block). The runs whose faults are aimed at part 2's jobs by their job NUMBER keep the reverb on core 0
 * (tcb.off: the stage-1 job sequence, so every fault lands on the job it always did); the runs that do not depend on which job is which, and the k4_* runs, have it on.
 *   none (and torn1, park, unarmed, noanswer, shared, busb, tcmclr) with the reverb job on: the output equals the old combined path; in "none" the reverb job writes nothing
 *     of core 0's (the chorus / delay state, wet, the dry mix, both parts' state) and core 0's chorus / delay writes nothing of the reverb's (both audited every job)
 *   k4_late_pre   core 1 sleeps before it looks at a reverb job: take, yld, core 0 runs the reverb itself ("late")          output equal
 *   k4_late_post  core 1 sleeps after its claim of a reverb job, done before the wait limit ("very late")                 output equal
 *   k4_vlong      (from the 400th reverb job: a calm 0.25 s before it) core 1 sleeps past the reverb's wait limit: the reverb silent for the block (its last sample faded out), a fault pause, the reverb back with a fade-in;
 *                 equal up to that block; at its boundaries the reverb's step (run - reference) at most 1.0 x the reference's largest step of the 0.25 s before (no click)
 *   k4_badchk     core 0's check value of a reverb job written wrong: refused, a strike, core 0 runs the reverb (never touched by core 1)   output equal
 *   k4_hang       core 1 hangs in a claimed reverb job: the reverb silent (faded) until the heartbeat watch stops core 1, then cleared and faded in on core 0; part 2 on core 0
 *                 meanwhile; never stuck (core 0's reverb runs again), no click */
static int k4_run(int f)
{
    return f == F_NONE || f == F_TORN1 || f == F_PARK || f == F_UNARMED || f == F_NOANSWER || f == F_SHARED || f == F_BUSB || f == F_TCMCLR || f >= F_K4_LATE_PRE;
}

/* what a run reports (shared memory: the runs are child processes) */
typedef struct {
    tc_stat_t s;
    uint32_t parks, up, failed, strike, nv_last, reread, bad_w, misread, c1_jobs, busb_c1, busb_checks, nblk, park_us, park_ok;
    uint32_t cap_viol;                                  /* posted jobs whose deadline was later than core 0's own latest moment (TC_MEAS: the floor's ceiling) */
    uint32_t lim_over, end_over, lim_blocks, lim_max_over;   /* blocks with a posted job where core 0 left its block later than the wait limit (+8 ticks) / later than the half's end; blocks looked at; the largest overrun (ticks) */
    uint32_t own_checks, own_writes, own_timeouts;     /* the ownership audit (sim_job): jobs audited, jobs that changed part 1's state, gate timeouts */
    uint64_t hash;
    uint64_t bh[MAXB];                                  /* the hash of each block's output */
    uint8_t skip[MAXB];                                 /* part 2 was silent in this block (tcr.skip2) */
    uint64_t dl_sum[TCR_BLOCKS];                        /* the deadlines of the posted jobs, ticks after the half's start, summed per block of the half */
    uint32_t dl_n[TCR_BLOCKS];
    uint32_t nott;                                      /* posted jobs of blocks where core 0 could no longer take part 2 back in time (item 90, tcr.nott: the job is posted with the wait limit as its deadline, no take-over) */
    uint32_t noans_nott;                                /* .. of them the jobs core 1 gives no answer to (the noans fault): each must end as a silent block, whichever blocks the host timing makes no-take-over blocks */
    uint64_t lim_sum[TCR_BLOCKS];                       /* the wait limits of the posted jobs, ticks after the half's start, summed per block of the half */
    tcb_stat_t k4;                                      /* TIDE K4: the reverb job's counters at the end */
    uint32_t k4_open;                                   /* .. a reverb job still open at the end */
    uint32_t rv_checks, rv_c1_writes, rv_c0_writes;     /* .. the audit (none): reverb jobs audited; jobs that wrote core 0's state; posts after which core 0 wrote the reverb's */
    uint8_t rsil[MAXB];                                 /* .. the reverb was silent in this block (tcb.rsil) */
    int32_t L[MAXB * CTL];                              /* the left channel (the click check of k4_vlong / k4_hang) */
#if TC_MEAS
    tcm_t m;                                            /* BENCHT2's timing figures at the end (tcm: twocore_run.c) */
#endif
} res_t;
static res_t *R;                                        /* the child writes here */

/* (fault: the run's injected fault, the child's; declared with the K4 audit below) */
static int fault;
static uint32_t nblk;                                   /* blocks so far */
static uint32_t clk_jump;                               /* ticks added to the half starts (the calm periods skipped) */
static uint32_t jumps;                                  /* pauses already followed by a jump */
static int parked;
static volatile uint32_t quit, c1_ready;
static pthread_t thr;
static int thr_on;

static inline uint32_t raw_ticks(void) { return __atomic_load_n(&tc_host_ticks, __ATOMIC_RELAXED); }
static inline int c1_live(void) { return __atomic_load_n(&tc_host_live, __ATOMIC_ACQUIRE) && !__atomic_load_n(&quit, __ATOMIC_ACQUIRE); }
static void cpu_relax(void)
{
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#else
    sched_yield();
#endif
}
/* The clock stands still unless someone wants time to pass: a delay core 1 was told to take, a hung core 1, a stale word being held back. Then core 0's wait loops move
 * it (every divsel-th read). So a healthy core 1 is never "late" because the machine was busy, and every late case is the one aimed at. */
static pthread_mutex_t tmx = PTHREAD_MUTEX_INITIALIZER;
static int tusers;
static uint32_t divsel = 4u;
static void time_adj(int d)
{
    pthread_mutex_lock(&tmx);
    tusers += d;
    __atomic_store_n(&tc_host_tick_div, tusers > 0 ? divsel : 0u, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&tmx);
}
/* core 1's delay: until the simulated clock reaches t (core 0's wait loops move it; it does not pass t until core 1 is awake, so the case aimed at is the one that
 * happens) or core 1 is held / the run is over */
static void wait_clock(uint32_t t)
{
    __atomic_store_n(&tc_host_stop, t, __ATOMIC_RELEASE);
    time_adj(1);
    while (c1_live() && (int32_t)(raw_ticks() - t) < 0)
        cpu_relax();
    time_adj(-1);                                       /* (time stands still first, then the barrier goes: no tick slips by) */
    __atomic_store_n(&tc_host_stop, 0u, __ATOMIC_RELEASE);
}
static volatile uint32_t release_silent;                /* the harness lets the silent_late core 1 go on at the next half */
static void wait_release(void)
{
    time_adj(1);
    while (c1_live() && !__atomic_load_n(&release_silent, __ATOMIC_ACQUIRE))
        cpu_relax();
    time_adj(-1);
}
static void hang(void)                                  /* hung: until core 0 stops it (or the run ends) */
{
    time_adj(1);
    while (c1_live())
        cpu_relax();
    time_adj(-1);
}

/* ------------------------------------------------------------ the fault plan: which job gets what --- */
static __thread uint32_t c1_job, c1_seen, torn_left, prev_arg, prev_chk;   /* core 1's: the job it is looking at, the torn reads left */
static __thread uint32_t c1_rev, c1_rord;              /* .. TIDE K4: it is a reverb job; reverb jobs seen */
static __thread uint32_t c1_mst;                       /* .. B15 MPJ: it is a master job (no fault is aimed at one) */
static uint32_t c0_rord, c0_rarg;                       /* core 0's: reverb jobs posted; the last arg it stored was a reverb job's */
static uint32_t trim_job, ahead_left;
static volatile uint32_t c0_wait;                       /* the ownership audit's gate: the job core 0 is waiting for (set when it loads the done word) */
static int stale_on;                  /* (the fade runs name their own job) */
static int pl_torn1(uint32_t j) { return fault == F_TORN1 && j % 7u == 3u; }
static int pl_tornp(uint32_t j) { return fault == F_TORNP && j == 150u; }
static int pl_late_pre(uint32_t j)
{
    return (fault == F_LATE_PRE && j % 31u == 2u) || (fault == F_LATE_RUN && ((j >= 150u && j < 154u) || (j >= 500u && j < 505u))) || (fault == F_AHEAD && j == 100u);
}
static int pl_late_post(uint32_t j)
{
    return (fault == F_LATE_POST && j % 401u == 5u) ||
           (fault == F_VOFF && (((j >= 150u && j < 154u) || (j >= 300u && j < 304u) || (j >= 450u && j < 453u)) || (j >= 700u && j < 716u && !(j & 1u)) || j % 401u == 5u)) ||
           (fault == F_VRUN && ((j >= 150u && j < 154u) || (j >= 300u && j < 304u) || (j >= 450u && j < 453u))) ||
           (fault == F_VWIN && ((j >= 150u && j < 166u && !(j & 1u)) || (j >= 700u && j < 714u && !(j & 1u))));
}
static volatile uint32_t sim_blk;                       /* the block in the half core 0 is in (set before mix_block; core 0 does not leave the block before core 1's job is done or taken back) */
static uint32_t fl_d;                                   /* the floor runs: how long core 1's slow job takes, ticks (set by the first slow job) */
static int is_floor(void) { return fault == F_FLOOR || fault == F_FLOORX || fault == F_NOFLOOR; }
static int pl_noans(uint32_t j) { return (fault == F_NOANS && j % 53u == 9u) || (fault == F_NONE && trim_job && j == trim_job); }
static int pl_vlong(uint32_t j) { return fault == F_VLONG && j % 61u == 7u; }
static int pl_stale(uint32_t j) { return fault == F_STALE && j % 29u == 4u; }
static int pl_hang_pre(uint32_t j) { return fault == F_HANG_PRE && j == 150u; }
static int pl_hang_post(uint32_t j) { return (fault == F_HANG_POST || fault == F_PARK_STUCK) && j == 150u; }
static int pl_silent(uint32_t j) { return fault == F_SILENT_LATE && j == 150u; }

/* every load of a shared word, core 1's and core 0's (the hal's hook) */
static uint32_t ld_hook(const uint32_t *p, uint32_t v)
{
    if (tc_host_is_c1) {
        if (p == &tc_mb.job && v != c1_seen) {          /* core 1 looks at a new job: what happens first (delays before it looks, a hang, torn reads, a misread snapshot) */
            c1_seen = c1_job = v;
            c1_rev = __atomic_load_n(&tc_mb.arg, __ATOMIC_ACQUIRE) == (CTL | TCJ_REV);   /* (TIDE K4: a reverb job; its own count picks the k4_* faults) */
            c1_mst = __atomic_load_n(&tc_mb.arg, __ATOMIC_ACQUIRE) == (CTL | TCJ_MST);   /* (B15 MPJ: a master job: run as it comes) */
            if (c1_mst)
                return v;
            if (c1_rev) {
                c1_rord++;
                if (fault == F_K4_LATE_PRE && c1_rord % 37u == 5u)
                    wait_clock(tcb.dl + 1000u);         /* late to wake: core 0 takes the reverb back at its deadline, core 1 yields */
                return v;
            }
            if (pl_noans(v))
                wait_clock(tcr.dl + 2600u);             /* later than the 100 us (2,400 ticks) core 0 waits for the answer to its take, earlier than the wait limit: "no answer", then yld */
            else if (pl_late_pre(v))
                wait_clock(tcr.dl + 1000u);             /* late to wake: core 0 takes the job back before core 1 looks */
            if (pl_hang_pre(v))
                hang();                                 /* hung before it looks: it never answers (held at the end: its stores are dropped) */
            torn_left = pl_torn1(v) ? 1u : pl_tornp(v) ? 100u : 0u;
            if (fault == F_BADSNAP && v == 100u)
                *(volatile uint32_t *)&tc_ctx ^= 0x10u;   /* the snapshot as core 1 reads it: one bit wrong */
            return v;
        }
        if (torn_left && p == &tc_mb.arg)
            return prev_arg;                            /* the old job's words */
        if (torn_left && p == &tc_mb.chk) {
            torn_left--;
            return prev_chk;
        }
        return v;
    }
    if (p == &tc_mb.done) {
        if (fault == F_NONE)
            __atomic_store_n(&c0_wait, tc.job, __ATOMIC_RELEASE);   /* core 0 is in its wait for this job: part 1's stages are over, it touches no part state until done */
        int hide = pl_stale(tc.job) && v == tc.job && (int32_t)(raw_ticks() - (tcr.dl + 500u)) < 0;
        if (hide != stale_on) {                         /* (time passes while the word is held back) */
            stale_on = hide;
            time_adj(hide ? 1 : -1);
        }
        if (hide)
            return v - 1u;                              /* the older number: not done yet */
        if (fault == F_AHEAD && tc.job == 100u && ahead_left) {
            ahead_left--;
            return v + 5u;                              /* a word ahead of the last job posted */
        }
    }
    return v;
}
/* every store of a shared word */
static uint32_t st_hook(uint32_t *p, uint32_t v)
{
    if (!tc_host_is_c1 && p == &tc_mb.arg) {
        c0_rarg = v == (CTL | TCJ_REV);
        c0_rord += c0_rarg;
    }
    if (!tc_host_is_c1 && p == &tc_mb.chk && fault == F_K4_BADCHK && c0_rarg && c0_rord == 50u)
        return v ^ 0x40u;                               /* (TIDE K4: the 50th reverb job's check value written wrong) */
    if (!tc_host_is_c1 && p == &tc_mb.chk && ((fault == F_BADCHK && tc.job + 1u == 200u) || (fault == F_TRIMSTOP && tc.job + 1u == trim_job)))
        return v ^ 0x40u;                               /* core 0's check value written wrong */
    return v;
}

/* ------------------------------------------------------------ bus B: nothing of it may be written by core 1 in stage 1 --- */
static uint64_t busb_sum(void)
{
    uint64_t h = 0xCBF29CE484222325ull;
    const uint32_t *w;
    uint32_t i;
    w = (const uint32_t *)&fx_b;
    for (i = 0; i < sizeof fx_b / 4u; i++)
        h = (h ^ w[i]) * 0x100000001B3ull;
    w = (const uint32_t *)&hl_b;
    for (i = 0; i < sizeof hl_b / 4u; i++)
        h = (h ^ w[i]) * 0x100000001B3ull;
    for (i = 0; i < CTL; i++)
        h = (h ^ (uint32_t)(sa_c[i] + 3 * sa_d[i] + 5 * sa_r[i] + 7 * sp_fc_a[i] + 11 * sp_fd_a[i] + 13 * sp_fr_a[i])) * 0x100000001B3ull;
    w = (const uint32_t *)(dly_buf + DLY_HALF);          /* the delay's half B (BUS_DLY of bus B: fx.c) */
    for (i = 0; i < DLY_HALF / 2u; i++)
        h = (h ^ w[i]) * 0x100000001B3ull;
    return h;
}


/* ------------------------------------------------------------ the ownership audit: part 2's job writes nothing of part 1 --- */
/* A shared write put back by mistake (the matrix window, the ENV SYNC steps, the block scratch) is a race in the threaded run: it shows only if both parts run that spot at
 * the same moment, so it is caught one run in a few. This makes it show every time: in the run without a fault core 1 waits until core 0 is in its wait for done (part 1's
 * stages are over and core 0 touches no part state until it reads done), hashes part 1's whole state (its track, its block scratch, its accumulators), runs the real job, and
 * hashes again. Part 2's job may write only part 2's own: any change is a write into part 1. No timing, no race. */
static uint64_t own_hash(void)
{
    uint64_t h = 0xCBF29CE484222325ull;
    const uint8_t *q;
    uint32_t i, k;
    const void *obj[3] = {&trk[0], &pscr[0], &pacc[0]};
    const uint32_t len[3] = {(uint32_t)sizeof trk[0], (uint32_t)sizeof pscr[0], (uint32_t)sizeof pacc[0]};
    for (k = 0; k < 3u; k++)
        for (q = (const uint8_t *)obj[k], i = 0; i < len[k]; i++)
            h = (h ^ q[i]) * 0x100000001B3ull;
    return h;
}
static uint32_t own_checks, own_writes, own_timeouts;
static int own_gate(uint32_t j)                         /* wait for core 0 to be in its wait for job j */
{
    uint64_t n = 0;
    while (c1_live() && __atomic_load_n(&c0_wait, __ATOMIC_ACQUIRE) != j) {
        cpu_relax();
        if (++n > 400000000ull)
            return 0;
    }
    return 1;
}

/* TIDE K4's audit (none): the reverb job writes only the reverb's state, core 0's chorus / delay loop writes nothing of it. rev_hash: what core 1 may write; c0bus_hash: what
 * core 0 writes in the same window (and both parts' state, done before the post) */
static uint64_t hbytes(uint64_t h, const void *p, uint32_t n)
{
    const uint8_t *q = p;
    uint32_t i;
    for (i = 0; i < n; i++)
        h = (h ^ q[i]) * 0x100000001B3ull;
    return h;
}
#define HF(f) h = hbytes(h, &fx.f, (uint32_t)sizeof fx.f)
static uint64_t rev_hash(void)
{
    uint64_t h = 0xCBF29CE484222325ull;
    HF(comb_i); HF(ap_i); HF(comb_lp); HF(lo_lp); HF(lo_k); HF(lo_g); HF(rtype); HF(pl_w); HF(pl_lp); HF(pl_le); HF(pl_ph1); HF(pl_ph2); HF(sh_w); HF(sh_ph);
    HF(sh_hp); HF(sh_he); HF(sh_pu); HF(sh_pd); HF(sh_l1); HF(sh_l2); HF(sh_z); HF(sh_q); HF(sh_g); HF(sh_x); HF(sh_cfg); HF(rs_lp); HF(rs_w); HF(sp_w); HF(sp_lp);
    HF(sp_hp); HF(sp_he); HF(sp_size); HF(sp_ph); HF(rq); HF(byp);
    h = hbytes(h, &hl, (uint32_t)sizeof hl);
    h = hbytes(h, rev_comb, (uint32_t)sizeof rev_comb);
    h = hbytes(h, &rev_u, (uint32_t)sizeof rev_u);
    h = hbytes(h, &shim, (uint32_t)sizeof shim);
    h = hbytes(h, lo_buf, (uint32_t)sizeof lo_buf);
    h = hbytes(h, tcb_scr, (uint32_t)sizeof tcb_scr);
    return hbytes(h, tcb_wr, (uint32_t)sizeof tcb_wr);
}
static uint64_t c0bus_hash(void)
{
    uint64_t h = 0xCBF29CE484222325ull;
    HF(dly_w); HF(cho_w); HF(cho_ph); HF(dly_lp); HF(dly_h); HF(dm_pl); HF(dm_pr); HF(dm_xl); HF(dm_xr); HF(dm_dev); HF(cho_dq); HF(cho_on); HF(cho_z); HF(cho_zs); HF(dly_g);
    HF(dz); HF(dz_w);
    h = hbytes(h, wet, (uint32_t)sizeof wet);
    h = hbytes(h, &mixlr, (uint32_t)sizeof mixlr);
    h = hbytes(h, dly_sd, (uint32_t)sizeof dly_sd);
    h = hbytes(h, cho_buf, (uint32_t)sizeof cho_buf);
    h = hbytes(h, dly_buf, (uint32_t)sizeof dly_buf);
    h = hbytes(h, &dlyev, (uint32_t)sizeof dlyev);
    h = hbytes(h, send_c, (uint32_t)sizeof send_c);
    h = hbytes(h, send_d, (uint32_t)sizeof send_d);
    h = hbytes(h, send_r, (uint32_t)sizeof send_r);
    h = hbytes(h, trk, (uint32_t)sizeof trk);
    h = hbytes(h, pscr, (uint32_t)sizeof pscr);
    return hbytes(h, pacc, (uint32_t)sizeof pacc);
}
#undef HF
static uint64_t rv_h0;                                  /* the reverb's state at the post (twocore_run.c TCB_TEST_POSTED) */
static uint32_t rv_checks, rv_c1_writes, rv_c0_writes;
static void tcb_test_posted(void)
{
    if (fault == F_NONE)
        rv_h0 = rev_hash();
}

/* ------------------------------------------------------------ core 1 --- */
/* the job as core 1 runs it: delays, the bus B check around the real job */
static uint32_t c1_jobs, c1_busb, c1_checks;
static void sim_job(uint32_t arg)
{
    uint32_t j = c1_job;
    uint64_t s0, s1;
    if (c1_mst) {                                       /* B15 MPJ: the master of the block before */
        tc_job_run(arg);
        return;
    }
    if (c1_rev) {                                       /* TIDE K4: a reverb job */
        if (fault == F_K4_LATE_POST && c1_rord % 41u == 7u)
            wait_clock(tcb.dl + 1000u);                 /* slow after its claim: core 0 takes it back, then waits for done (before the wait limit) */
        if (fault == F_K4_VLONG && c1_rord >= 400u && c1_rord % 97u == 11u)
            wait_clock(tcb.lim + 60u);                  /* slower than core 0 may wait: the reverb silent for the block */
        if (fault == F_K4_HANG && c1_rord == 400u) {
            hang();                                     /* hung after its claim: the reverb is core 1's until the heartbeat watch stops it */
            return;
        }
        if (!c1_live())
            return;
        if (fault == F_NONE) {                          /* (the bus B check only here, after the gate: in STEREO core 0's delay loop writes the whole line, its half B too, beside the job) */
            uint64_t c0a = 0, c0b, ra;
            int gated = own_gate(j);
            s0 = busb_sum();
            if (gated) {
                c0a = c0bus_hash();
                ra = rev_hash();
                rv_c0_writes += ra != rv_h0;            /* (core 0 ran the chorus and the delay since the post: nothing of the reverb's may have changed) */
            } else
                own_timeouts++;
            tc_job_run(arg);
            if (gated) {
                c0b = c0bus_hash();
                rv_checks++;
                rv_c1_writes += c0b != c0a;
                s1 = busb_sum();
                c1_checks++;
                c1_busb += s0 != s1;
            }
        } else
            tc_job_run(arg);
        c1_jobs++;
        return;
    }
    if (pl_vlong(j))
        wait_clock(tcr.lim + 60u);                      /* slower than core 0 may wait: it stops at the wait limit, part 2 silent for the block */
    else if (pl_late_post(j))
        wait_clock(tcr.dl + 1000u);                     /* slow in the middle: core 0 takes it back, then waits for done */
    if (is_floor() && __atomic_load_n(&sim_blk, __ATOMIC_ACQUIRE) == 0u) {   /* the floor runs: the job of a half's block 0 takes a fixed time, 2,500 ticks past the table's first deadline (floorx: 6,000 more) */
        uint32_t now1 = raw_ticks();
        if (!fl_d)
            fl_d = (uint32_t)(tcr.dl - now1) + 2500u + (fault == F_FLOORX ? 6000u : 0u);
        {   /* (not past the wait limit: a job slower than that is a silent block and a fault pause now, which is not what these runs are about; after the first half the deadline of block 0 can be earlier than at the first job) */
            uint32_t t_end = now1 + fl_d, lim_ok = tcr.lim - 100u;
            wait_clock((int32_t)(t_end - lim_ok) > 0 ? lim_ok : t_end);
        }
    }
    if (pl_silent(j))
        wait_release();                                 /* not done in the half: core 0 gives part 2 up for the block; it goes on at the next half */
    if (pl_hang_post(j)) {
        hang();                                         /* hung after its claim: nothing of part 2 is touched */
        return;
    }
    if (!c1_live())
        return;
    s0 = busb_sum();
    if (fault == F_NONE) {
        uint64_t a0 = 0;
        int gated = own_gate(j);
        if (gated)
            a0 = own_hash();
        else
            own_timeouts++;
        tc_job_run(arg);
        if (gated) {
            own_checks++;
            if (own_hash() != a0)
                own_writes++;
        }
    } else
        tc_job_run(arg);
    if (fault == F_SHARED && c1_jobs == 300u)
        trk[0].p[P_REV] = (int16_t)(trk[0].p[P_REV] + 9);   /* the deliberate shared write: part 2's stage touches part 1's parameter (its REVERB send) */
    if (fault == F_BUSB && c1_jobs == 300u)
        dly_buf[DLY_HALF + 3u] = (int16_t)(dly_buf[DLY_HALF + 3u] + 1);   /* a write into bus B's half of the delay */
    s1 = busb_sum();
    c1_checks++;
    if (s0 != s1)
        c1_busb++;
    c1_jobs++;
}
static void *core1(void *arg)
{
    tc_c1_t c;
    (void)arg;
    tc_host_is_c1 = 1;
    tc_c1_init(&c);
    __atomic_store_n(&c1_ready, 1u, __ATOMIC_RELEASE);
    while (c1_live()) {
        uint32_t before = c.last;
        tc_c1_step(&c);
        if (c.last != before) {                         /* (the words of the job it just answered: the "old" ones of the next job's torn read) */
            prev_arg = __atomic_load_n(&tc_mb.arg, __ATOMIC_RELAXED);
            prev_chk = __atomic_load_n(&tc_mb.chk, __ATOMIC_RELAXED);
        }
        cpu_relax();
    }
    return 0;
}
static void start_core1(void)
{
    thr_on = 1;
    pthread_create(&thr, 0, core1, 0);
}

/* ------------------------------------------------------------ core 0: the blocks --- */
static uint64_t blk_hash(const int32_t *o, uint32_t n)
{
    uint64_t h = 0xCBF29CE484222325ull;
    uint32_t i;
    for (i = 0; i < n; i++)
        h = (h ^ (uint32_t)o[i]) * 0x100000001B3ull;
    return h;
}
static int sim_defer;                                  /* B15 MPJ, the pipelined run: blocks 0 .. 2's masters stay open past sim_block (the half's slices are read at its end) */
static void record(const int32_t *out, uint32_t skip)
{
    if (nblk < MAXB && !sim_defer) {
        uint32_t i;
        R->bh[nblk] = blk_hash(out, 2u * CTL);
        R->skip[nblk] = (uint8_t)skip;
        R->rsil[nblk] = tcb.rsil;
        for (i = 0; i < CTL; i++)
            R->L[nblk * CTL + i] = out[2u * i];
    }
    nblk++;
}

/* the reference paths record their blocks too */
static void ref_block(int32_t *out, uint32_t n)
{
    ref_mix_block(out, n);
    record(out, 0);
}
/* the one-core staged path with part 2 skipped in the blocks of ref_skip (the hung core 1's silent blocks), part 2's voices faded out at block ref_fade */
static const uint8_t *ref_skip;
static uint32_t ref_fade;
static void skip_block(int32_t *out, uint32_t n)
{
    uint32_t i, b = nblk;
    int perf;
    blockstate_t bs;
    int32_t mg = MIX_MG();
    mix_events(n);
    sp_tap = snd_st != SND_OFF && (perf_space > 0 || sv.spc > 0);
    if (perf_idle()) {
        perf_tick(n);
        perf = 0;
    } else {
        perf = perf_begin(n);
    }
    blk_snap(&bs, sp_tap);
    for (i = 0; i < NLIVE; i++) {
        int mo;
        if (i == 1u && ref_skip[b])
            continue;                                   /* (part 2 is not played: mix_gather fades it out and in again, tcr.skip2 below) */
        if (i == 1u && b == ref_fade) {
            uint32_t k;
            for (k = 0; k < NVOICE; k++)
                if (trk[1].v[k].active && trk[1].v[k].stage != 4u)
                    voice_kill(&trk[1].v[k]);
        }
        mo = morph_begin(&trk[i], 1);
        mix_part(&trk[i], n, &bs);
        if (mo)
            morph_end(&trk[i]);
    }
    tcr.skip2 = ref_skip[b];
    mix_gather(n, &bs);
    tcr.skip2 = 0;
    mix_sends(n);
    if (meter_on) {
        meter_on--;
        if (dm_split)
            meter_scan(n);
    }
    if (scope_mix)
        scope_take_mix(n);
    mix_master(out, n, perf, mg);
    record(out, ref_skip[b]);
}

/* the main loop's passes and the audio interrupt's half start, then the firmware's own mix_block */
static uint32_t park_t0, park_t1, beat_seen, beat_ms;
static void sim_block(int32_t *out, uint32_t n)
{
    uint32_t b = nblk;
    if (b % TCR_BLOCKS == 0) {
        uint32_t h = b / TCR_BLOCKS, t = BASE_TICKS + h * TCR_HALF_TICKS + clk_jump;
        if (fault == F_VLONG && tcr.open) {             /* the late job is let go at the next half's start (B15: no pause follows it any more; a healthy late core 1 finishes within a fraction of a half, so its clock figures stay those of one job) */
            uint32_t want = tcr.lim + 100u;
            if ((int32_t)(want - raw_ticks()) > 0)
                __atomic_store_n(&tc_host_ticks, want, __ATOMIC_RELAXED);
            while (c1_live() && !tc_closed())
                cpu_relax();
        }
        if (fault == F_K4_VLONG && tcb.open) {          /* (the same for the late reverb job) */
            uint32_t want = tcb.lim + 100u;
            if ((int32_t)(want - raw_ticks()) > 0)
                __atomic_store_n(&tc_host_ticks, want, __ATOMIC_RELAXED);
            while (c1_live() && !tc_closed())
                cpu_relax();
        }
        if ((fault == F_LATE_POST || fault == F_LATE_RUN || fault == F_LATE_PRE || fault == F_STALE || fault == F_VRUN || fault == F_VWIN || fault == F_NOANS || fault == F_VLONG ||
             fault == F_K4_VLONG) && tcs.pauses > jumps) {
            jumps = tcs.pauses;
            clk_jump += TCR_CALM_TICKS;                 /* the calm period passes */
            t += TCR_CALM_TICKS;
        }
        if ((int32_t)(t - raw_ticks()) > 0)
            __atomic_store_n(&tc_host_ticks, t, __ATOMIC_RELAXED);
        if (fault == F_SILENT_LATE && thr_on && tcs.silent) {   /* the late core 1 goes on now, and the next half starts with it idle */
            __atomic_store_n(&release_silent, 1u, __ATOMIC_RELEASE);
            while (c1_live() && !tc_closed())
                cpu_relax();
        }
        if (thr_on && tc.up && fault != F_HANG_PRE && fault != F_HANG_POST && fault != F_PARK_STUCK && fault != F_K4_HANG) {   /* the heartbeat watch reads this clock as real time: a healthy core 1 has beaten by now */
            uint32_t ms = raw_ticks() / MS_TICKS, bt = __atomic_load_n(&tc_mb.beat, __ATOMIC_RELAXED);
            if (bt != beat_seen) {
                beat_seen = bt;
                beat_ms = ms;
            } else if (ms - beat_ms > 50u) {
                while (c1_live() && __atomic_load_n(&tc_mb.beat, __ATOMIC_RELAXED) == beat_seen)
                    cpu_relax();
                beat_seen = __atomic_load_n(&tc_mb.beat, __ATOMIC_RELAXED);
                beat_ms = ms;
            }
        }
        tc_watch(raw_ticks() / MS_TICKS);               /* a main-loop pass: the safety net; a flash park of the pass before ends */
        tc_trim_poll();
        tc_half_begin(raw_ticks());
#if TC_MEAS
        if (fault == F_TCMCLR && h == 40u)
            tcm.clr = 1;                                /* the main loop asks for a clear (bench run does): the audio interrupt takes it at the next block */
#endif
        if (fault == F_PARK && h == 60u)
            tc_flash_park();                            /* the flash driver: this half plays part 2 on core 0 */
        if (fault == F_PARK_STUCK && !parked && tcs.silent) {
            parked = 1;
            divsel = 1u;                                /* (20 ms of ticks in single steps) */
            time_adj(0);
            park_t0 = raw_ticks();
            tc_flash_park();
            park_t1 = raw_ticks();
        }
    }
    __atomic_store_n(&sim_blk, b % TCR_BLOCKS, __ATOMIC_RELEASE);
    mix_block(out, n);
    if (!sim_defer)
        MPJ_SYNC();                                     /* (B15 MPJ: the scenes read out after every block and change settings between any two blocks, which the unit does only between halves: the master job is closed here; the pipelined run is mpipe_child) */
    if (tcr.job) {
        int32_t lo = (int32_t)(raw_ticks() - tcr.lim), eo = (int32_t)(raw_ticks() - (tcr.t0 + TCR_HALF_TICKS));   /* where core 0 is when it leaves the block's wait: never later than the limit, so never later than the half's end */
        R->lim_blocks++;
        R->lim_over += lo > 8;
        R->end_over += eo > 0;
        if (lo > (int32_t)R->lim_max_over)
            R->lim_max_over = (uint32_t)lo;
#if TC_MEAS
        R->cap_viol += !tcr.nott && (int32_t)(tcr.dl - tcr.cap) > 0;   /* (item 90: a block of no take-over is posted at the wait limit, which is past the cap by design) */
#endif
        R->nott += tcr.nott != 0u;
        R->noans_nott += tcr.nott != 0u && pl_noans(tcr.job);
        R->dl_sum[b % TCR_BLOCKS] += tcr.dl - tcr.t0;
        R->dl_n[b % TCR_BLOCKS]++;
        R->lim_sum[b % TCR_BLOCKS] += tcr.lim - tcr.t0;
    }
    record(out, tcr.skip2);
}

/* ------------------------------------------------------------ a run --- */
static uint64_t scene_hash(uint32_t id, blk_t blk)
{
    return scene(id, blk);
}
static void fill_res(uint64_t h)
{
    R->hash = h;
    R->s = tcs;
#if TC_MEAS
    R->m = tcm;
#endif
    R->parks = tc.parks;
    R->up = tc.up;
    R->failed = tc.failed;
    R->strike = tc.strike;
    R->nv_last = tc_nv.last;
    R->reread = TC_LD(&tc_mb.reread);
    R->bad_w = TC_LD(&tc_mb.bad);
    R->misread = TC_LD(&tc_mb.misread);
    R->c1_jobs = c1_jobs;
    R->busb_c1 = c1_busb;
    R->busb_checks = c1_checks;
    R->own_checks = own_checks;
    R->own_writes = own_writes;
    R->own_timeouts = own_timeouts;
    R->nblk = nblk;
    R->park_us = (park_t1 - park_t0) / TC_TICKS_PER_US;
    R->k4 = tcbs;
    R->k4_open = tcb.open != 0u;
    R->rv_checks = rv_checks, R->rv_c1_writes = rv_c1_writes, R->rv_c0_writes = rv_c0_writes;
}
/* one run in a child process: kind -1 the old combined path, -2 the one-core path with the blocks of ref_skip skipped, else the injected fault; div the clock's divider */
static void child_run(uint32_t id, int kind)
{
    uint64_t h;
    if (kind == -1) {
        h = scene_hash(id, ref_block);
        fill_res(h);
        return;
    }
    if (kind == -2) {
        h = scene_hash(id, skip_block);
        fill_res(h);
        return;
    }
    fault = kind;
    tcb.off = (uint8_t)!k4_run(kind);                   /* (TIDE K4: the runs aimed at part 2's job numbers keep the reverb on core 0) */
    mpj.off = tcb.off;                                  /* (B15 MPJ: the same for the master: a master job would move the job numbers they aim at) */
#if TC_MEAS
    if (kind == F_VRUN || kind == F_VWIN)
        tcm_cfg.vrun = 4u, tcm_cfg.vwin_k = 8u;         /* (BENCHT3's two rules switched on, as `bench vrun 4` and `bench vwin 8` do; the BENCHT4 defaults have them off) */
    if (kind == F_FLOOR || kind == F_FLOORX)
        tcm_cfg.floor = 1;                              /* (the floor is off by default; these runs are about it) */
#endif
    tc_host_ld_hook = ld_hook;
    tc_host_st_hook = st_hook;
    time_adj(0);
    __atomic_store_n(&tc_host_ticks, BASE_TICKS, __ATOMIC_RELAXED);
    ahead_left = 1;
    tc_host_c1_started = start_core1;
    if (fault == F_NOANSWER)
        tc_host_start_ok = 0;
    if (fault != F_UNARMED)
        tc_arm();
    tc_boot(1u, 0, 0);
    while (thr_on && !__atomic_load_n(&c1_ready, __ATOMIC_ACQUIRE))
        cpu_relax();                                    /* (core 1 is in its loop before the first block) */
    h = scene_hash(id, sim_block);
    __atomic_store_n(&quit, 1u, __ATOMIC_RELEASE);
    if (thr_on)
        pthread_join(thr, 0);
    fill_res(h);
}
static void run(uint32_t id, int kind, res_t *out)
{
    pid_t pid;
    int st = 0;
    memset(R, 0, sizeof *R);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        child_run(id, kind);
        _exit(0);
    }
    waitpid(pid, &st, 0);
    if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0))
        R->hash = 0;
    *out = *R;
}

/* ------------------------------------------------------------ B15 MPJ: the master pipelined --- */
/* 1.5 s of both parts playing (chords, the three buses sent, WIDTH, BASS MONO and COMP on so every master stage runs), rendered as the unit does it: four blocks back to back into
 * a half's four slices, read at the half's end. on: blocks 0 .. 2's masters on core 1 (twocore_run.c MPJ); off: on core 0. The two outputs must be equal bit for bit. Reports through
 * R: hash, the masters posted (c1_jobs), waited (busb_c1), faults (nblk), core 1 up (up) */
static int mpipe_child(int on)
{
    const uint32_t halves = (uint32_t)(1.5 * FS) / HALF_FRAMES;
    static int32_t hb[TCR_BLOCKS][2 * CTL];
    uint32_t h, b, i;
    uint64_t hs = 0xCBF29CE484222325ull;
    host_tracks_init();
    xfade_sine(&trk[0]);
    xfade_sine(&trk[1]);
    for (i = 0; i < 2u; i++) {
        trk[i].p[P_CHOR] = 40; trk[i].p[P_DLY] = 50; trk[i].p[P_REV] = 70;
    }
    wd_sel = 140; bm_sel = 2; cmp_cfg = 20u | 4u << 8 | 10u << 16 | 20u << 24;
    fault = F_NONE;
    tcb.off = 0;
    mpj.off = (uint8_t)!on;
    tc_host_ld_hook = ld_hook;
    tc_host_st_hook = st_hook;
    time_adj(0);
    __atomic_store_n(&tc_host_ticks, BASE_TICKS, __ATOMIC_RELAXED);
    tc_host_c1_started = start_core1;
    tc_arm();
    tc_boot(1u, 0, 0);
    while (thr_on && !__atomic_load_n(&c1_ready, __ATOMIC_ACQUIRE))
        cpu_relax();
    sim_defer = 1;
    for (h = 0; h < halves; h++) {
        if (h == 2u)
            for (i = 0; i < 4u; i++)
                trk_note_on(&trk[0], 48u + 7u * i, 110), trk_note_on(&trk[1], 36u + 5u * i, 100);
        if (h == halves / 2u)
            for (i = 0; i < 4u; i++)
                trk_note_off(&trk[0], 48u + 7u * i), trk_note_off(&trk[1], 36u + 5u * i);
        for (b = 0; b < TCR_BLOCKS; b++)
            sim_block(hb[b], CTL);
        for (b = 0; b < TCR_BLOCKS; b++)                /* (the half's end: block 3's master was core 0's, so blocks 0 .. 2's are closed: mix_gather waited for each) */
            for (i = 0; i < 2u * CTL; i++)
                hs = (hs ^ (uint32_t)hb[b][i]) * 0x100000001B3ull;
    }
    sim_defer = 0;
    __atomic_store_n(&quit, 1u, __ATOMIC_RELEASE);
    if (thr_on)
        pthread_join(thr, 0);
    R->hash = hs;
    R->c1_jobs = mpjs.posted;
    R->busb_c1 = mpjs.waited;
    R->nblk = mpjs.faults;
    R->up = tc.up;
    R->strike = tc.strike;
    R->s = tcs;
    return 1;
}

/* ------------------------------------------------------------ the fallback fade (item 11) --- */
/* part 2 holds 8 notes, its number drops to 3 (the budget), then the jobs pause (a very late block) or core 1 stops (a wrong check value): the notes above the number fade
 * out at once, in the next block, the oldest first, with no step in the output over 1.5 x the calm before it (budget_test.c (d)'s rule). Reports through R */
static int trim_child(int how)
{
    const uint32_t frames = 2u * FS;
    int32_t *L = calloc(frames + CTL, sizeof *L), o[2 * CTL], calm = 1, a = 0;
    uint32_t f, i, at = 0, after = 99, young = 0;
    host_tracks_init();
    xfade_sine(&trk[0]);
    xfade_sine(&trk[1]);
    trk[0].p[P_MUTE] = 1;
    bnotes[0] = bnotes[1] = bnotes1[0] = bnotes1[1] = 0;
    fault = how == 1 ? F_TRIMSTOP : F_NONE;
    tcb.off = 1;                                        /* (the trim names its job by number: the stage-1 sequence) */
    mpj.off = 1;
    tc_host_ld_hook = ld_hook;
    tc_host_st_hook = st_hook;
    time_adj(0);
    __atomic_store_n(&tc_host_ticks, BASE_TICKS, __ATOMIC_RELAXED);
    tc_host_c1_started = start_core1;
    tc_arm();
    tc_boot(1u, 0, 0);
    while (thr_on && !__atomic_load_n(&c1_ready, __ATOMIC_ACQUIRE))
        cpu_relax();
    for (f = 0; f < frames; f += CTL) {
        if (f == 0)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[1], 48u + 4u * i, 100);
        if (how == 2 && f == (uint32_t)(0.8 * FS) / CTL * CTL)
            bnotes[1] = 8, bnotes1[1] = 3;              /* (b7, review F1: two-core 8 notes, one-core 3) */
        else if (f == (uint32_t)(0.8 * FS) / CTL * CTL)
            bnotes[1] = bnotes1[1] = 3;                 /* the budget drops (both rules' numbers: item 90): nothing is cut yet */
        if (how == 2 && f == (uint32_t)(1.0 * FS) / CTL * CTL) {
            tc_store_wait();                            /* a store read in the main loop (storage_hw.c st_read, its IRQ-off window): nothing parked */
            at = f;
        } else if (f == (uint32_t)(1.0 * FS) / CTL * CTL)
            trim_job = tc.job + 3u;                     /* the third job from now is the late one (or the one written wrong) */
        sim_block(o, CTL);
        for (i = 0; i < CTL; i++)
            L[f + i] = o[2 * i];
        if (!at && tcs.trims && how != 2)
            at = f;
        if (at && f == at + 8u * CTL) {
            after = young = 0;
            for (i = 0; i < NVOICE; i++) {
                after += trk[1].v[i].active && trk[1].v[i].stage != 4u;
                young += trk[1].v[i].active && trk[1].v[i].stage != 4u && trk[1].v[i].note >= 48u + 4u * 5u;
            }
        }
    }
    __atomic_store_n(&quit, 1u, __ATOMIC_RELEASE);
    if (thr_on)
        pthread_join(thr, 0);
    if (at) {
        for (i = at - FS / 4u; i < at - 2u * CTL; i++)
            calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
        for (i = at; i < at + 3u * CTL; i++)
            a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
    }
    free(L);
    R->hash = at ? 1u : 0u;
    R->s = tcs;
    R->failed = tc.failed;
    R->c1_jobs = (uint32_t)a;
    R->park_us = (uint32_t)calm;
    R->nblk = after;
    R->busb_c1 = young;
    return 1;
}

/* part 2 misses a block (b27): a steady part 2 goes to 0 over that block and comes back over the next, in the mix, the sends and the floors, with no step; a second missed
 * block in a row is silent; a part 2 that was not playing leaves nothing behind; part 1 is as it was */
static void fade_check(void)
{
    static const uint8_t SK[8] = {0, 1, 0, 0, 1, 1, 0, 0};
    const int32_t v = 1 << 20, p1 = 12345;
    blockstate_t bs;
    int32_t was[8], step = 0, *d[8];
    uint32_t b, i, k, at_v = 1, silent = 1;
    d[0] = mix_l, d[1] = mix_r, d[2] = send_c, d[3] = send_d, d[4] = send_r, d[5] = sp_fc, d[6] = sp_fd, d[7] = sp_fr;
    memset(&bs, 0, sizeof bs);
    memset(&p2h, 0, sizeof p2h);
    memset(far_v, 0, sizeof far_v), memset(far_d, 0, sizeof far_d);
    bs.sp_tap = 1;
    for (k = 0; k < 8u; k++)
        was[k] = v + p1;
    for (b = 0; b < 8u; b++) {
        for (k = 0; k < 8u; k++)
            for (i = 0; i < CTL; i++)
                (&pacc[0].l[0])[k * CTL + i] = p1, (&pacc[1].l[0])[k * CTL + i] = v;
        pacc_on[0] = pacc_on[1] = 31u;
        tcr.skip2 = SK[b];
        mix_gather(CTL, &bs);
        for (k = 0; k < 8u; k++)
            for (i = 0; i < CTL; i++) {
                int32_t x = d[k][i] - was[k];
                step = x > step ? x : -x > step ? -x : step;
                was[k] = d[k][i];
                at_v &= (b != 0u && b != 3u && b != 7u) || d[k][i] == v + p1;
                silent &= b != 5u || d[k][i] == p1;
            }
    }
    expect("a missed block: part 2 never steps by more than a block's ramp", step > 0 && step <= v / (int32_t)CTL + 1);
    expect("a missed block: the blocks away from it are as they were, to the bit", at_v);
    expect("a missed block: a second one in a row is part 1 alone", silent);
    pacc_on[1] = 0, tcr.skip2 = 0;
    mix_gather(CTL, &bs);
    pacc_on[1] = 31u, tcr.skip2 = 1;
    mix_gather(CTL, &bs);
    for (k = 0, silent = 1; k < 8u; k++)
        for (i = 0; i < CTL; i++)
            silent &= d[k][i] == p1;
    expect("a missed block after a part 2 that was not playing: nothing of it", silent);
    tcr.skip2 = 0, pacc_on[0] = pacc_on[1] = 0;
    memset(&p2h, 0, sizeof p2h);
}

int main(int argc, char **argv)
{
    uint32_t s, s0 = 0, s1 = NSCENE, f;
    int nomut = 0, tsan = 0, audit = 0, k;
    static res_t ref, r, rs;
    tc_stat_t tot[F_N];
    static tcb_stat_t k4tot[F_N];
    uint32_t ntot[F_N];
    for (k = 1; k < argc; k++) {
        if (argv[k][0] != '-')
            s0 = (uint32_t)atoi(argv[k]), s1 = s0 + 1u;
        else if (!strcmp(argv[k], "-nomut"))
            nomut = 1;
        else if (!strcmp(argv[k], "-audit"))
            audit = nomut = 1;                          /* (policy checks and all scenes without an injected fault: twocore_mut checks these first) */
        else if (!strcmp(argv[k], "-tsan"))
            tsan = nomut = 1;
    }
    R = mmap(0, sizeof *R, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    memset(tot, 0, sizeof tot);
    memset(ntot, 0, sizeof ntot);
    strict = getenv("TC_STRICT") != NULL && getenv("TC_STRICT")[0] == '1';
    policy_checks();
    xreset_check();
    fade_check();
    for (s = s0; s < s1; s++) {
        char what[240];
        uint64_t hr;
        run(s, -1, &ref);
        hr = ref.hash;
        snprintf(what, sizeof what, "scene %u (%s) is not silent", s, SCN[s]);
        expect(what, hr != 0);
        printf("twocore: scene %u (%s): reference %016llx, %u blocks\n", s, SCN[s], (unsigned long long)hr, ref.nblk);
        for (f = 0; f < F_N; f++) {
            int equal_ref = f != F_HANG_PRE && f != F_HANG_POST && f != F_PARK_STUCK && f != F_SILENT_LATE && f != F_SHARED && f != F_BUSB && f != F_VLONG && f != F_K4_VLONG && f != F_K4_HANG;
            const tc_stat_t *c;
            uint32_t sum;
            if (audit && f != F_NONE)
                continue;
            if (f == F_SHARED && (nomut || s != 0))
                continue;
            if (f == F_BUSB && nomut)
                continue;
            if ((f == F_TCMCLR || f == F_FLOOR || f == F_FLOORX || f == F_NOFLOOR || f == F_VRUN || f == F_VWIN) && !TC_MEAS)
                continue;
            if (tsan && (f == F_HANG_PRE || f == F_HANG_POST || f == F_PARK_STUCK || f == F_SILENT_LATE))
                continue;                               /* (a window in which core 0 runs the sends while core 1 still holds part 2 is not race free: docs "Job 5") */
            run(s, (int)f, &r);
            c = &r.s;
            printf("twocore:   %-11s blocks %4u in time %4u late %3u very late %3u silent %3u (waiting %3u) own %4u refused %u no answer %u | pauses %u (fault %u run %u window %u late %u) very late without pause %u resumes %u | rereads %u parks %u | "
                   "core 1 jobs %4u bus B writes %u of %u | no take-over %u | up %u strike %u record %u failed %u bad %u | %016llx\n",
                   FNAME[f], c->blocks, c->in_time, c->late, c->vlate, c->silent, c->wait, c->own, c->refused, c->noanswer, c->pauses, c->pause_fault, c->pause_run, c->pause_win, c->pause_late,
                   c->vlate_ok, c->resumes, r.reread, r.parks, r.c1_jobs,
                   r.busb_c1, r.busb_checks, r.nott, r.up, r.strike, r.nv_last, r.failed, r.bad_w, (unsigned long long)r.hash);
            if (f == F_NONE) {
                uint32_t k2;
                printf("twocore:   deadlines (mean, microseconds after the half's start, of the posted jobs; the half is %u):", TCR_HALF_TICKS / TC_TICKS_PER_US);
                for (k2 = 0; k2 < TCR_BLOCKS; k2++)
                    printf(" block %u: %u (%u jobs)", k2, r.dl_n[k2] ? (uint32_t)(r.dl_sum[k2] / r.dl_n[k2]) / TC_TICKS_PER_US : 0u, r.dl_n[k2]);
                printf("\n");
                printf("twocore:   wait limits (mean, microseconds after the half's start; the spare time core 0 gives a very late job = limit - deadline):");
                for (k2 = 0; k2 < TCR_BLOCKS; k2++)
                    printf(" block %u: %u (+%u)", k2, r.dl_n[k2] ? (uint32_t)(r.lim_sum[k2] / r.dl_n[k2]) / TC_TICKS_PER_US : 0u, r.dl_n[k2] ? (uint32_t)((r.lim_sum[k2] - r.dl_sum[k2]) / r.dl_n[k2]) / TC_TICKS_PER_US : 0u);
                printf("\n");
            }
            sum = c->in_time + c->late + c->vlate + c->refused + c->own + c->wait;
            snprintf(what, sizeof what, "scene %u %s: every block is counted once (blocks %u = %u)", s, FNAME[f], c->blocks, sum);
            expect(what, c->blocks == r.nblk && sum == c->blocks);
            snprintf(what, sizeof what, "scene %u %s: the pauses (%u) add up by reason (fault %u + run %u + window %u + late %u), and every very late block (%u) either paused, was a fault (silent %u at most) or is counted without a pause (%u)", s, FNAME[f], c->pauses,
                     c->pause_fault, c->pause_run, c->pause_win, c->pause_late, c->vlate, c->silent, c->vlate_ok);
            expect(what, c->pauses == c->pause_fault + c->pause_run + c->pause_win + c->pause_late && c->vlate_ok <= c->vlate && c->vlate_ok + c->pause_run + c->pause_win + c->silent + c->refused + c->noanswer >= c->vlate);
            snprintf(what, sizeof what, "scene %u %s: core 0 never waited past its wait limit nor past the half's end (%u of %u blocks with a job left the wait later than the limit, %u later than the half's end, the largest overrun %u ticks)", s, FNAME[f],
                     r.lim_over, r.lim_blocks, r.end_over, r.lim_max_over);
            expect(what, r.lim_over == 0 && r.end_over == 0);
            if (equal_ref && (strict || c->silent == 0u)) {   /* (a run with a silent block cannot equal the combined path; which blocks end silent is the host timing's: expect_t above) */
                snprintf(what, sizeof what, "scene %u %s: the output equals the old combined path bit for bit", s, FNAME[f]);
                expect(what, r.hash == hr);
            } else if (equal_ref) {
                uint32_t i, same = 1u;
                for (i = 0; i < r.nblk && i < MAXB && !r.skip[i]; i++)
                    same &= r.bh[i] == ref.bh[i];
                snprintf(what, sizeof what, "scene %u %s: every output block before the first silent block (%u) equals the reference", s, FNAME[f], i);
                expect(what, same);
            }
            {
                uint32_t i, silent = 0u;
                for (i = 0; i < r.nblk && i < MAXB; i++)
                    silent += r.skip[i] != 0;
                snprintf(what, sizeof what, "scene %u %s: silent output blocks (%u) equal the silent counter (%u)", s, FNAME[f], silent, c->silent);
                expect(what, silent == c->silent);
            }
            tot[f].blocks += c->blocks, tot[f].in_time += c->in_time, tot[f].late += c->late, tot[f].vlate += c->vlate, tot[f].silent += c->silent, tot[f].own += c->own;
            tot[f].refused += c->refused, tot[f].noanswer += c->noanswer, tot[f].pauses += c->pauses, tot[f].resumes += c->resumes, tot[f].wait += c->wait;
            ntot[f] += r.reread;
#if TC_MEAS
            {   /* BENCHT2: the timing figures. Every run: the own split adds up to own, the histograms to the jobs measured, the very late blocks to the very late jobs; then what each fault must show */
                const tcm_t *m = &r.m;
                uint32_t i, hs = 0, hr2 = 0, hm = 0, vb = 0, ow = 0;
                for (i = 0; i < TCM_NB; i++)
                    hs += m->hsd[i], hr2 += m->hrt[i], hm += m->hmg[i];
                for (i = 0; i < TCR_BLOCKS; i++)
                    vb += m->vblk[i];
                for (i = 0; i < TCM_OWN_N; i++)
                    ow += m->own[i];
                if (f == F_TCMCLR) {
                    snprintf(what, sizeof what, "scene %u tcmclr: the figures were cleared by the audio interrupt at the block after the request (b0 %u = 160 blocks), only the later jobs are in them (%u of %u blocks)", s, m->b0, m->posted, c->blocks);
                    expect(what, m->b0 == 160u && m->posted > 0 && m->posted <= c->blocks - 160u && m->n <= m->posted && !m->clr);
                } else {
                    snprintf(what, sizeof what, "scene %u %s: own split adds up to own (%u = %u), histograms to the jobs measured (%u %u %u = %u), very late jobs by block (%u) = very late jobs measured (%u), no impossible clock (%u)",
                             s, FNAME[f], ow, c->own, hs, hr2, hm, m->n, vb, m->nv, m->badclk);
                    expect(what, ow == c->own && hs == m->n && hr2 == m->n && hm == m->n && vb == m->nv && m->badclk == 0 && m->nv <= c->vlate && m->n <= m->posted);
                }
                if (c->pauses > 0 && (f == F_LATE_RUN || f == F_NOANS)) {   /* (the own split names the pause: with DUELL 1.1 item 142 no block has 'deadline already past' in these runs, so the pause is the reason that must show) */
                    snprintf(what, sizeof what, "scene %u %s: blocks with no job because the jobs are paused are counted as such (%u, pauses %u)", s, FNAME[f], m->own[TCM_OWN_PAUSE], c->pauses);
                    expect_t(what, m->own[TCM_OWN_PAUSE] > 0);
                }
                snprintf(what, sizeof what, "scene %u %s: no deadline was later than core 0's own latest moment to play part 2 (%u posted jobs over it)", s, FNAME[f], r.cap_viol);
                expect(what, r.cap_viol == 0);
                if (f == F_NONE) {
                    snprintf(what, sizeof what, "scene %u none: every job posted was measured (%u of %u = in time %u), the own blocks were all 'deadline already past' (%u of %u), no very late job, the margin never negative (%d), the run times and delays small (%u, %u ticks)",
                             s, m->n, m->posted, c->in_time, m->own[TCM_OWN_DL], c->own, m->mg_min, m->rt_max, m->sd_max);
                    expect(what, m->n == m->posted && m->n == c->in_time && m->own[TCM_OWN_DL] == c->own && m->nv == 0 && m->mg_min >= 0 && m->rt_max < TCR_HALF_TICKS && m->sd_max < TCR_HALF_TICKS && m->ev_n == 0);
                }
                if (f == F_NONE) {
                    uint32_t nbs = 0, same = 1;
                    for (i = 0; i < TCR_BLOCKS; i++)
                        nbs += m->nb[i], same &= m->dl_sum[i] == r.dl_sum[i] && m->nb[i] == r.dl_n[i] && m->st_sum[i] <= m->dl_sum[i];
                    snprintf(what, sizeof what, "scene %u none: per block of the half the measured deadlines and job counts are the ones the simulation recorded at the post (%u jobs), and no job started after its deadline", s, nbs);
                    expect(what, nbs == m->n && same);
                }
                if (f == F_LATE_PRE) {
                    snprintf(what, sizeof what, "scene %u late_pre: the jobs core 0 took back (late %u) have no figures: posted %u = measured %u + late %u", s, c->late, m->posted, m->n, c->late);
                    expect(what, m->posted == m->n + c->late);
                }
                if (f == F_LATE_POST) {
                    snprintf(what, sizeof what, "scene %u late_post: measured delayed jobs have a positive run time, a negative finish margin and one event each", s);
                    expect(what, !m->nv || (m->vrt_max > 0u && m->mg_min < 0 && m->ev_n == m->nv && m->hmg[0] + m->hmg[1] + m->hmg[2] >= m->nv));
                    snprintf(what, sizeof what, "scene %u late_post: every very late job (%u) was measured with its block and run time, finished after the deadline (margin %d <= -1000 ticks), ring entries %u", s, c->vlate, m->mg_min, m->ev_n);
                    expect_t(what, m->nv == c->vlate && c->vlate > 0 && m->mg_min <= -1000 && m->vrt_max >= 1000u && m->ev_n == m->nv && m->own[TCM_OWN_PAUSE] == 0 && m->hmg[0] + m->hmg[1] + m->hmg[2] >= m->nv);
                }
                if (f == F_LATE_RUN) {
                    snprintf(what, sizeof what, "scene %u late_run: the pause shows as 'paused' own blocks (%u)", s, m->own[TCM_OWN_PAUSE]);
                    expect_t(what, m->own[TCM_OWN_PAUSE] > 0);
                }
                if (f == F_PARK) {
                    snprintf(what, sizeof what, "scene %u park: the blocks of the flash park show as 'flash park' own blocks (%u)", s, m->own[TCM_OWN_PARK]);
                    expect(what, m->own[TCM_OWN_PARK] > 0);
                }
                if (f == F_UNARMED || f == F_NOANSWER) {
                    snprintf(what, sizeof what, "scene %u %s: every block is 'core 1 down' (%u of %u), nothing posted (%u)", s, FNAME[f], m->own[TCM_OWN_DOWN], c->blocks, m->posted);
                    expect(what, m->own[TCM_OWN_DOWN] == c->blocks && m->posted == 0 && m->n == 0);
                }
                if (f == F_TORNP || f == F_BADCHK) {
                    snprintf(what, sizeof what, "scene %u %s: after the strike the blocks are 'core 1 down' (%u)", s, FNAME[f], m->own[TCM_OWN_DOWN]);
                    expect(what, m->own[TCM_OWN_DOWN] > 0);
                }
            }
#endif
            if (f == F_LATE_PRE || f == F_LATE_POST || f == F_LATE_RUN || f == F_STALE || f == F_VOFF || f == F_VRUN || f == F_VWIN || f == F_NOANS || f == F_VLONG || f == F_SILENT_LATE ||
                f == F_FLOOR || f == F_FLOORX || f == F_NOFLOOR) {
                /* what holds whatever the host threads do (the counts of these scenes are expect_t below) */
                /* The one stop host scheduling can cause is the heartbeat watch (TCR_HANG: the core 1 thread was not run for 100 ms of simulated time); it is noted, nothing else may stop core 1 */
                int hang = r.failed == TCR_HANG && r.strike && !r.up;
                if (hang) {
                    printf("twocore: note scene %u %s: the heartbeat watch stopped core 1 (the host did not run its thread in time)\n", s, FNAME[f]);
                    notes++;
                }
                snprintf(what, sizeof what, "scene %u %s: nothing refused, no strike, core 1 still up, no failure recorded unless the host starved core 1's heartbeat (refused %u strike %u up %u failed %u)", s, FNAME[f], c->refused, r.strike, r.up, r.failed);
                expect(what, c->refused == 0 && (hang || (!r.strike && r.up && !r.failed)));
                snprintf(what, sizeof what, "scene %u %s: an unanswered take pauses as a fault", s, FNAME[f]);
                expect(what, !c->noanswer || (c->pauses > 0 && c->pause_fault > 0));
                snprintf(what, sizeof what, "scene %u %s: B15: a silent block of a core 1 that answered (late, alive) does not pause: every fault pause has an unanswered take (fault pauses %u, no answer %u, silent %u)", s, FNAME[f], c->pause_fault, c->noanswer, c->silent);
                expect(what, c->pause_fault <= c->noanswer);
            }
            if (k4_run((int)f)) {                       /* TIDE K4: every reverb job posted ended exactly one way */
                const tcb_stat_t *k = &r.k4;
                snprintf(what, sizeof what, "scene %u %s: K4, every reverb job counted once (posted %u = in time %u + late %u + very late %u + silent %u + refused %u); no fit %u", s, FNAME[f],
                         k->posted, k->in_time, k->late, k->vlate, k->silent, k->refused, k->nofit);
                expect(what, k->posted == k->in_time + k->late + k->vlate + k->silent + k->refused);
                k4tot[f].posted += k->posted, k4tot[f].in_time += k->in_time, k4tot[f].late += k->late, k4tot[f].vlate += k->vlate, k4tot[f].silent += k->silent,
                    k4tot[f].refused += k->refused, k4tot[f].nofit += k->nofit;
                printf("twocore:   %-11s K4 reverb jobs %u: in time %u late %u very late %u silent %u refused %u, no fit %u; core 1 %u..%u us, core 0 waited %u..%u us\n", FNAME[f], k->posted,
                       k->in_time, k->late, k->vlate, k->silent, k->refused, k->nofit, k->nm ? (uint32_t)(k->rt_sum / k->nm) / TC_TICKS_PER_US : 0u, k->rt_max / TC_TICKS_PER_US,
                       k->nm ? (uint32_t)(k->wt_sum / k->nm) / TC_TICKS_PER_US : 0u, k->wt_max / TC_TICKS_PER_US);
            }
            if (f == F_K4_VLONG || f == F_K4_HANG) {    /* the reverb silent in some blocks: equal up to the first, no click around any, never stuck */
                uint32_t i, first = MAXB, nsil = 0, last = 0, same = 1u;
                for (i = 0; i < r.nblk && i < MAXB; i++)
                    if (r.rsil[i]) {
                        first = first < i ? first : i;
                        last = i;
                        nsil++;
                    }
                for (i = 0; i < first && i < r.nblk && i < MAXB; i++)
                    same &= r.bh[i] == ref.bh[i];
                snprintf(what, sizeof what, "scene %u %s: the output equals the reference up to the first silent reverb block (%u; %u silent blocks)", s, FNAME[f], first, nsil);
                expect(what, same);
                /* No click. The dry path, the chorus and the delay are the reference's sample for sample in every block (only the reverb differs after a silent block), so the
                 * difference run - reference is the reverb alone, and a boundary of a silent run shows in it: going silent the reverb's last sample fades out (a cut steps by the
                 * reverb's whole level), coming back it fades in (an unfaded start steps by it too). At every entry into a silent run and every return, the difference's largest step
                 * over the boundary's first samples against the reference's largest step of the 0.25 s before (budget_test (d)'s calm) stays at most K4_CLICK */
#define K4_CLICK 1.0                                    /* (measured over the 12 scenes: the real fades up to 0.53 x (scene 7, a noise voice: the reverb's own step); a cut 1.36 x, an unfaded return 2.21 x (scene 0): twocore_mut) */
                {
                    double rin = 0, rout = 0;
                    uint32_t bin = 0, bout = 0;
                    for (i = 1; i < r.nblk && i < MAXB; i++)
                        if (r.rsil[i] != r.rsil[i - 1u] && i * CTL >= FS / 4u + CTL) {
                            uint32_t a0 = i * CTL, k;
                            int32_t mr = 1, md = 0;
                            double q;
                            for (k = a0 - FS / 4u; k < a0; k++) {
                                int32_t dr = abs(ref.L[k] - ref.L[k - 1u]);
                                mr = dr > mr ? dr : mr;
                            }
                            for (k = a0; k < a0 + 4u; k++) {
                                int32_t dd = abs((r.L[k] - ref.L[k]) - (r.L[k - 1u] - ref.L[k - 1u]));
                                md = dd > md ? dd : md;
                            }
                            q = (double)md / mr;
                            if (r.rsil[i] && q > rin)
                                rin = q, bin = i;
                            if (!r.rsil[i] && q > rout)
                                rout = q, bout = i;
                        }
                    printf("twocore:   %-11s the reverb's step at a silent run's boundary against the calm before: going silent %.3f x (block %u), coming back %.3f x (block %u)\n", FNAME[f], rin, bin, rout, bout);
                    snprintf(what, sizeof what, "scene %u %s: no click: at every boundary of a silent reverb run the reverb's step (run - reference) is at most %.2f x the reference's largest step of the 0.25 s before (going silent %.3f x at block %u, coming back %.3f x at block %u)",
                             s, FNAME[f], K4_CLICK, rin, bin, rout, bout);
                    expect(what, rin <= K4_CLICK && rout <= K4_CLICK);
                }
                if (f == F_K4_VLONG) {
                    snprintf(what, sizeof what, "scene %u k4_vlong: B15: a silent reverb block of a core 1 that answered does not pause: every fault pause has an unanswered take (fault pauses %u, part 2 no answer %u, reverb no answer %u)", s,
                             c->pause_fault, c->noanswer, r.k4.noans);
                    expect(what, c->pause_fault <= c->noanswer + r.k4.noans);
                    snprintf(what, sizeof what, "scene %u k4_vlong: a reverb job not done by its wait limit is a silent block (%u) and, B15, no pause unless a take had no answer (fault %u of %u pauses), the reverb back afterwards (jobs in time %u), never a stuck job (open at the end %u), no strike", s,
                             r.k4.silent, c->pause_fault, c->pauses, r.k4.in_time, r.k4_open, r.strike);
                    expect_t(what, r.k4.silent > 0 && nsil >= r.k4.silent && c->pause_fault <= c->noanswer && r.k4.in_time > r.k4.silent && !r.strike && r.up);
                } else {
                    snprintf(what, sizeof what, "scene %u k4_hang: core 1 hung in a reverb job: the reverb silent (%u blocks) until the heartbeat watch stopped core 1 (HANG %u, strike %u, up %u), then core 0's reverb again (last silent block %u of %u), no job open at the end (%u)", s,
                             nsil, r.failed == TCR_HANG, r.strike, r.up, last, r.nblk, r.k4_open);
                    expect(what, (r.k4.posted < 400u) || (nsil > 0 && r.failed == TCR_HANG && r.strike && !r.up && last + 10u < r.nblk && !r.k4_open));
                }
            }
            switch (f) {
            case F_K4_LATE_PRE:
                snprintf(what, sizeof what, "scene %u k4_late_pre: a reverb job core 1 had not started by its deadline was taken back (late %u) and played by core 0, no silent block, no strike", s, r.k4.late);
                expect_t(what, (r.k4.posted < 5u || r.k4.late > 0) && r.k4.silent == 0 && !r.strike && r.up);
                break;
            case F_K4_LATE_POST:
                snprintf(what, sizeof what, "scene %u k4_late_post: a reverb job done after its deadline but before its wait limit is very late (%u), added, no pause (%u), no strike", s, r.k4.vlate, c->pauses);
                expect_t(what, (r.k4.posted < 7u || r.k4.vlate > 0) && r.k4.silent == 0 && c->pauses == 0 && !r.strike && r.up);
                break;
            case F_K4_BADCHK:
                snprintf(what, sizeof what, "scene %u k4_badchk: the reverb job with a wrong check value is refused (%u), a strike (BADJOB), core 0 runs the reverb and part 2 from then on", s, r.k4.refused);
                expect(what, r.k4.posted < 50u || (r.k4.refused == 1u && r.failed == TCR_BADJOB && r.strike && !r.up));
                break;
            case F_NONE:
                snprintf(what, sizeof what, "scene %u none: K4, every reverb job in time (%u of %u); the audit: %u jobs, %u wrote core 0's state, %u posts after which core 0 wrote the reverb's", s, r.k4.in_time, r.k4.posted,
                         r.rv_checks, r.rv_c1_writes, r.rv_c0_writes);
                expect(what, r.k4.in_time == r.k4.posted && r.rv_c1_writes == 0 && r.rv_c0_writes == 0 && r.rv_checks == r.k4.posted);
                snprintf(what, sizeof what, "scene %u none: no fault, no late block, no refusal, no strike", s);
                expect(what, c->late == 0 && c->vlate == 0 && c->refused == 0 && !r.strike && r.up && !r.failed && c->pauses == 0);
                /* (DUELL 1.1 item 142: the wait limit at true cost (twocore_run.c tcr_deadline) is later, so scene 11's blocks of no take-over (305 a run before) now get the true-cost
                 * take-over deadline (tcr_deadline_true) and no scene has such blocks; the decision itself is checked for every setup in tests/deadline_test.c, KEPT / INSIDE) */
                snprintf(what, sizeof what, "scene %u none: jobs posted with no take-over (item 90: two-core numbers sound and core 0 can no longer take part 2 back in time): %u of %u; none in any scene since item 142's wait limit at true cost (scene 11 had 305)", s, r.nott, r.lim_blocks);
                expect(what, r.nott == 0);
                snprintf(what, sizeof what, "scene %u none: core 1 played part 2 in time in most blocks (%u of %u)", s, c->in_time, c->blocks);
                expect(what, c->in_time > c->blocks / 2u && r.c1_jobs >= c->in_time);
                snprintf(what, sizeof what, "scene %u none: core 1 wrote no bus B state in stage 1 (%u of %u jobs)", s, r.busb_c1, r.busb_checks);
                expect(what, r.busb_c1 == 0 && r.busb_checks >= c->in_time);
                snprintf(what, sizeof what, "scene %u none: core 1's job changed nothing of part 1's state (track, block scratch, accumulators): %u of %u jobs wrote, %u gate timeouts", s, r.own_writes, r.own_checks, r.own_timeouts);
                expect(what, r.own_writes == 0 && r.own_timeouts == 0 && r.own_checks >= c->in_time);
                break;
            case F_TORN1:
                snprintf(what, sizeof what, "scene %u torn1: re-read and run, counted (%u), no refusal", s, r.reread);
                expect(what, r.reread > 0 && c->refused == 0 && !r.strike && r.bad_w == 0);
                break;
            case F_TORNP:
                snprintf(what, sizeof what, "scene %u tornp: refused, a strike (BADJOB), core 1 held, core 0 plays part 2 from then on", s);
                expect(what, c->refused == 1 && r.failed == TCR_BADJOB && r.strike && !r.up && c->own > 0 && r.nv_last == TCR_BADJOB);
                break;
            case F_LATE_PRE:
                if (!r.nott) {
                    snprintf(what, sizeof what, "scene %u late_pre: the late path (take, yld) was taken and counted (%u), no strike", s, c->late);
                    expect_t(what, c->late > 0 && !r.strike && r.up && c->refused == 0 && c->vlate == 0);
                } else {   /* item 90 (tcr_part2, tcr.nott): in a block where core 0 cannot take part 2 back there is no take-over; a job not started at the wait limit is a silent block and a fault pause, a take that gets no answer is a very late fault */
                    snprintf(what, sizeof what, "scene %u late_pre (blocks with no take-over %u): the late path (take, yld) was taken where core 0 had time (late %u); where it had none a silent block and (B15) no pause unless a take had no answer (silent %u, pauses %u of which fault %u), every very late block an unanswered take (%u of %u), no strike", s, r.nott, c->late, c->silent, c->pauses, c->pause_fault, c->noanswer, c->vlate);
                    expect_t(what, c->late > 0 && c->silent > 0 && c->pauses <= c->noanswer && c->pause_fault == c->pauses && c->vlate == c->noanswer && c->vlate_ok == 0 && !r.strike && r.up && c->refused == 0);
                }
                break;
            case F_LATE_POST:
                if (!r.nott) {
                    snprintf(what, sizeof what, "scene %u late_post: single very late blocks that finished in their half are counted (%u) and pause nothing (pauses %u, without a pause %u), no silent block, no strike", s, c->vlate, c->pauses, c->vlate_ok);
                    expect_t(what, c->vlate > 0 && c->silent == 0 && c->pauses == 0 && c->vlate_ok == c->vlate && !r.strike && r.up);
                } else {   /* item 90: with no take-over the wait limit is the job's deadline, so a claimed job that is not done by it is a silent block and a fault pause; the others are single very late blocks that pause nothing */
                    snprintf(what, sizeof what, "scene %u late_post (blocks with no take-over %u): single very late blocks that finished in their half are counted without a pause (%u of %u), those not done by the limit are a silent block and (B15) no pause (silent %u, pauses %u, fault %u), no strike", s, r.nott, c->vlate_ok, c->vlate, c->silent, c->pauses, c->pause_fault);
                    expect_t(what, c->vlate > 0 && c->vlate_ok > 0 && c->silent > 0 && c->pauses <= c->noanswer && c->pause_fault == c->pauses && c->vlate_ok + c->silent + c->noanswer >= c->vlate && !r.strike && r.up);
                }
                break;
            case F_VOFF:
                if (!r.nott) {
                    snprintf(what, sizeof what, "scene %u voff: with the BENCHT4 defaults %u very late blocks (4 in a row, 8 within the window among them) paused nothing (pauses %u, without a pause %u), no silent block, no strike", s, c->vlate, c->pauses, c->vlate_ok);
                    expect_t(what, c->vlate >= 24u && c->pauses == 0 && c->vlate_ok == c->vlate && c->silent == 0 && !r.strike && r.up);
                } else {   /* item 90: the run and window rules stay off (no pause by them, however many very late blocks); a job not done by the limit of a block with no take-over is the one fault pause */
                    snprintf(what, sizeof what, "scene %u voff (blocks with no take-over %u): with the BENCHT4 defaults %u very late blocks (4 in a row, 8 within the window among them) never paused by a run or the window (run %u, window %u, late %u); (B15) a job not done by its limit pauses nothing either (fault %u of %u pauses), every other very late block counted without a pause (%u), no strike", s, r.nott, c->vlate, c->pause_run, c->pause_win, c->pause_late, c->pause_fault, c->pauses, c->vlate_ok);
                    expect_t(what, c->vlate >= 24u && c->pause_run == 0 && c->pause_win == 0 && c->pause_late == 0 && c->pause_fault == c->pauses && c->pauses <= c->noanswer && c->vlate_ok + c->silent + c->noanswer >= c->vlate && c->vlate_ok > 0 && !r.strike && r.up);
                }
                break;
            case F_NOANS:
                snprintf(what, sizeof what, "scene %u noans: a core 1 that answers the take later than 100 us is a real fault: no answer %u, then yld, a fault pause (%u of %u pauses), core 0 played part 2 (output equal), no strike, nothing counted as without a pause (%u)", s, c->noanswer, c->pause_fault, c->pauses, c->vlate_ok);
                if (r.nott) {   /* item 90: where core 0 had no time to take part 2 back, the unanswered take left part 2 silent for the block (a fault pause as well): silent blocks are expected, besides the blocks waiting for the open job */
                    snprintf(what, sizeof what, "scene %u noans (blocks with no take-over %u): no answer %u, a fault pause for each (%u of %u pauses), core 0 played part 2 where it could (own %u), part 2 silent where it could not (silent %u), no strike, nothing counted as without a pause (%u)", s, r.nott, c->noanswer, c->pause_fault, c->pauses, c->own, c->silent, c->vlate_ok);
                    expect_t(what, c->noanswer > 0 && c->pauses > 0 && c->pause_fault == c->pauses && c->vlate_ok == 0 && c->own > 0 && (r.noans_nott == 0u || c->silent > 0) && !r.strike && r.up);   /* (silent: only where a no-answer job fell on a block of no take-over, which the host thread timing decides: a run whose no-take-over blocks missed the jobs core 1 never answers has none, and is still right) */
                } else {
                    expect_t(what, c->noanswer > 0 && c->pauses > 0 && c->pause_fault == c->pauses && c->vlate_ok == 0 && c->silent == 0 && !r.strike && r.up);
                }
                break;
            case F_VLONG:
                snprintf(what, sizeof what, "scene %u vlong: a job that is not done by the wait limit makes part 2 silent for the block (silent %u) and, B15, pauses nothing (fault %u of %u pauses); core 0 left every wait at the limit (largest overrun %u ticks, %u of %u blocks over), none past the half's end (%u); no strike", s, c->silent, c->pause_fault, c->pauses, r.lim_max_over, r.lim_over, r.lim_blocks, r.end_over);
                expect_t(what, c->silent > 0 && c->pauses <= c->noanswer && c->pause_fault == c->pauses && c->vlate_ok == 0 && r.lim_over == 0 && r.end_over == 0 && !r.strike);
                break;
            case F_VRUN:
                snprintf(what, sizeof what, "scene %u vrun: 4 very late blocks in a row paused the jobs twice (run %u of %u pauses), 3 in a row did not; resumed (%u); the other very late blocks (%u of %u) paused nothing; no silent block, no strike", s, c->pause_run, c->pauses, c->resumes, c->vlate_ok, c->vlate);
                expect_t(what, c->vlate == 11u && c->pauses == 2u && c->pause_run == 2u && c->resumes + 1u >= c->pauses && c->vlate_ok == 9u && c->silent == 0 && !r.strike && r.up);
                break;
            case F_VWIN:
                snprintf(what, sizeof what, "scene %u vwin: 8 very late blocks within the window (never 2 in a row) paused the jobs once (window %u of %u pauses), 7 later did not (%u very late, %u without a pause); no silent block, no strike", s, c->pause_win, c->pauses, c->vlate, c->vlate_ok);
                expect_t(what, c->vlate == 15u && c->pauses == 1u && c->pause_win == 1u && c->vlate_ok == 14u && c->silent == 0 && !r.strike && r.up);
                break;
#if TC_MEAS
            case F_FLOOR:
                snprintf(what, sizeof what, "scene %u floor: the floor lifted the deadline of block 0 so the slow job finishes in time (core 1 learns it in the first half, and again after a deadline that moved too early left it unused for 128 to 256 blocks): very late %u in %u halves, no pause, no silent block", s, c->vlate, c->blocks / 4u);
                expect_t(what, c->vlate <= 2u + c->blocks / 150u && c->pauses == 0 && c->silent == 0 && !r.strike && r.up);
                break;
            case F_FLOORX:
                snprintf(what, sizeof what, "scene %u floorx: a job that cannot fit before the latest deadline is not given: own because of the floor %u blocks, or posted with no take-over because of it (DUELL 1.1 item 90: under the two-core rule a floor that does not fit leaves the job posted at the wait limit, nott %u), very late %u in %u halves (core 1 is tried again when the measured time has faded out), no pause, no silent block, no strike", s,
                         r.m.own[TCM_OWN_FL], r.nott, c->vlate, c->blocks / 4u);
                expect_t(what, r.m.own[TCM_OWN_FL] + r.nott >= c->blocks / 16u && c->vlate <= 2u + c->blocks / 150u && c->pauses == 0 && c->silent == 0 && !r.strike && r.up);
                break;
            case F_NOFLOOR:
                snprintf(what, sizeof what, "scene %u nofloor: with the floor off the same slow job is very late again and again (%u in %u halves), nothing pauses, no own because of the floor (%u)", s, c->vlate, c->blocks / 4u, r.m.own[TCM_OWN_FL]);
                expect_t(what, c->vlate >= 10u && c->pauses == 0 && c->silent == 0 && r.m.own[TCM_OWN_FL] == 0 && !r.strike && r.up);
                break;
#endif
            case F_LATE_RUN:
                snprintf(what, sizeof what, "scene %u late_run: a run of late blocks paused the jobs (%u) and they resumed (%u), no strike", s, c->pauses, c->resumes);
                expect_t(what, c->late >= 4u && c->pauses > 0 && c->resumes + 1u >= c->pauses && !r.strike && r.up);
                break;
            case F_BADCHK:
                snprintf(what, sizeof what, "scene %u badchk: refused, a strike (BADJOB), core 0 plays part 2", s);
                expect(what, c->refused == 1 && r.failed == TCR_BADJOB && r.strike && !r.up);
                break;
            case F_STALE:
                snprintf(what, sizeof what, "scene %u stale: a stale done word took the deadline path (very late %u), done after, no strike", s, c->vlate);
                expect_t(what, c->vlate > 0 && c->refused == 0 && !r.strike && r.up);
                break;
            case F_AHEAD:
                snprintf(what, sizeof what, "scene %u ahead: a done word ahead is BADWORD, a strike, core 1 held", s);
                expect(what, r.failed == TCR_BADWORD && r.strike && !r.up && c->refused == 1);
                break;
            case F_BADSNAP:
                snprintf(what, sizeof what, "scene %u badsnap: the snapshot that fits no hash is refused, a strike (BADJOB), core 0 plays part 2", s);
                expect(what, c->refused == 1 && r.failed == TCR_BADJOB && r.strike && !r.up);   /* (core 0 may see bad_job before core 1 wrote bad: it is held at once) */
                break;
            case F_HANG_PRE:
            case F_HANG_POST:
            case F_PARK_STUCK: {
                uint32_t first = 0, last = 0, nsk = 0, i, pre_ok = 1;
                static uint8_t sk[MAXB];
                res_t *ps = &rs;
                for (i = 0; i < r.nblk && i < MAXB; i++)
                    if (r.skip[i]) {
                        if (!nsk)
                            first = i;
                        last = i;
                        nsk++;
                    }
                snprintf(what, sizeof what, "scene %u %s: core 1 stopped (%s), a strike, part 2 silent in %u blocks (%u counted), then core 0 played it", s, FNAME[f],
                         f == F_PARK_STUCK ? "FLASH" : "HANG", nsk, c->silent);
                expect(what, nsk > 0 && nsk == c->silent && r.failed == (f == F_PARK_STUCK ? TCR_FLASH : TCR_HANG) && r.strike && !r.up && last + 1u < r.nblk && c->own > 0 &&
                                 nsk == last - first + 1u);
                for (i = 0; i < first; i++)
                    pre_ok &= r.bh[i] == ref.bh[i];
                snprintf(what, sizeof what, "scene %u %s: the output equals the reference up to the hang (block %u)", s, FNAME[f], first);
                expect(what, pre_ok);
                memcpy(sk, r.skip, sizeof sk);
                ref_skip = sk;
                ref_fade = f == F_HANG_PRE ? 0xFFFFFFFFu : last + 1u;
                run(s, -2, ps);
                snprintf(what, sizeof what, "scene %u %s: the whole output equals the one-core path with exactly those blocks silent%s", s, FNAME[f], f == F_HANG_PRE ? "" : " (and the fade)");
                expect(what, ps->hash == r.hash);
                if (f == F_PARK_STUCK) {
                    snprintf(what, sizeof what, "scene %u park_stuck: FLASH after 20 ms of simulated time (%u us)", s, r.park_us);
                    expect(what, r.park_us >= 20000u && r.park_us < 20100u);
                } else {
                    snprintf(what, sizeof what, "scene %u %s: the stop came from the 100 ms heartbeat watch (noanswer %u)", s, FNAME[f], c->noanswer);
                    expect(what, f == F_HANG_PRE ? c->noanswer > 0 : 1);
                }
                break;
            }
            case F_PARK:
                snprintf(what, sizeof what, "scene %u park: a flash park in the middle of play, counted (%u), part 2 played by core 0 meanwhile (own %u), core 1 still up", s, r.parks, c->own);
                expect(what, r.parks == 1u && c->own >= 3u && r.up && !r.strike);
                break;
            case F_SILENT_LATE:
                snprintf(what, sizeof what, "scene %u silent_late: part 2 silent in %u blocks while the late job ran, B15: no pause for a core 1 that answered (pauses %u, no answer %u), no strike", s, c->silent, c->pauses, c->noanswer);
                expect_t(what, c->vlate > 0 && c->silent > 0 && c->pauses <= c->noanswer && !r.strike);
                break;
            case F_UNARMED:
                snprintf(what, sizeof what, "scene %u unarmed: one core, every block on core 0 (own %u), the record says none (%u)", s, c->own, r.nv_last);
                expect(what, !r.up && c->own == c->blocks && r.nv_last == TCR_NONE && !r.failed && r.c1_jobs == 0);
                break;
            case F_NOANSWER:
                snprintf(what, sizeof what, "scene %u noanswer: the start failed, one core, the record says NOANSWER (%u), a strike", s, r.nv_last);
                expect(what, !r.up && c->own == c->blocks && r.nv_last == TCR_NOANSWER && r.failed == TCR_NOANSWER && r.strike);
                break;
            case F_SHARED:
                snprintf(what, sizeof what, "self-check: core 1 writing part 1's REVERB send changes the output (the test sees a shared write)");
                expect(what, r.hash != hr);
                break;
            case F_BUSB:
                snprintf(what, sizeof what, "self-check: core 1 writing bus B's delay half is seen by the bus B check (%u)", r.busb_c1);
                expect(what, r.busb_c1 >= 1u);
                break;
            default:
                break;
            }
        }
    }
    printf("twocore: totals over %u scenes (blocks, in time, late, very late, silent, own, refused, pauses, resumes):\n", s1 - s0);
    for (f = 0; f < F_N; f++)
        if (tot[f].blocks)
            printf("twocore:   %-11s %6u %6u %5u %5u %5u %6u %3u %4u %4u  rereads %u\n", FNAME[f], tot[f].blocks, tot[f].in_time, tot[f].late, tot[f].vlate, tot[f].silent, tot[f].own,
                   tot[f].refused, tot[f].pauses, tot[f].resumes, ntot[f]);
    if (!audit)
        expect("the late path was taken and counted in some blocks (late_pre)", tot[F_LATE_PRE].late > 0);
    expect("several hundred blocks per scene went through the hand-over (none)", tot[F_NONE].in_time >= 300u * (s1 - s0));
    printf("twocore: K4 reverb jobs over %u scenes (posted, in time, late, very late, silent, refused, no fit):\n", s1 - s0);
    for (f = 0; f < F_N; f++)
        if (k4tot[f].posted || k4tot[f].nofit)
            printf("twocore:   %-12s %6u %6u %5u %5u %5u %3u %6u\n", FNAME[f], k4tot[f].posted, k4tot[f].in_time, k4tot[f].late, k4tot[f].vlate, k4tot[f].silent, k4tot[f].refused, k4tot[f].nofit);
    if (s1 - s0 == NSCENE && !audit)
        expect("K4: the reverb went to core 1 in the STEREO / LAYER scenes (none: several hundred jobs a scene on average)", k4tot[F_NONE].posted >= 300u * 6u);
    if (!tsan && !audit && s1 - s0 == NSCENE) {
        expect("K4: the late path of the reverb job was taken (k4_late_pre)", k4tot[F_K4_LATE_PRE].late > 0);
        expect("K4: a very late reverb job was waited for (k4_late_post)", k4tot[F_K4_LATE_POST].vlate > 0);
        expect("K4: a reverb job past its wait limit went silent (k4_vlong)", k4tot[F_K4_VLONG].silent > 0);
    }
    if (!tsan && !audit) {
        /* B15 MPJ: the master pipelined against the master on core 0 */
        static res_t m[2];                              /* (static: a res_t holds a whole run's blocks, too big for the stack) */
        int on;
        for (on = 0; on < 2; on++) {
            pid_t pid;
            int st = 0;
            memset(R, 0, sizeof *R);
            fflush(stdout);
            pid = fork();
            if (pid == 0)
                _exit(mpipe_child(on) ? 0 : 1);
            waitpid(pid, &st, 0);
            m[on] = *R;
            if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0))
                m[on].hash = 0;
        }
        {
            char what[300];
            snprintf(what, sizeof what, "B15 MPJ: the master of blocks 0 .. 2 on core 1 during the next block (posted %u, waited %u, faults %u) gives the same output bit for bit as the master on core 0 (posted %u); core 1 up, no strike, no pause",
                     m[1].c1_jobs, m[1].busb_c1, m[1].nblk, m[0].c1_jobs);
            if (expect(what, m[1].hash && m[1].hash == m[0].hash && m[1].c1_jobs > 100u && m[0].c1_jobs == 0u && m[1].nblk == 0u && m[1].up && !m[1].strike && !m[1].s.pauses && !m[1].s.refused))
                printf("twocore: ok %s\n", what);
        }
    }
    if (!tsan && !audit) {
        /* the fallback fade (item 11) */
        int how;
        for (how = 0; how < 3; how++) {
            pid_t pid;
            int st = 0;
            res_t t;
            memset(R, 0, sizeof *R);
            fflush(stdout);
            pid = fork();
            if (pid == 0)
                _exit(trim_child(how) ? 0 : 1);
            waitpid(pid, &st, 0);
            t = *R;
            {
                char what[300];
                int32_t a = (int32_t)t.c1_jobs, calm = (int32_t)t.park_us;
                snprintf(what, sizeof what, "fade at once (%s): 8 notes held, the number drops to 3, then %s: %u fade out in the next block, %u sound 8 blocks later (the %u youngest kept), largest step %d vs %d before (%.2f x, limit 1.50 x)",
                         how ? "core 1 stops" : "the jobs pause", how ? "a wrong check value stops core 1" : "a very late block pauses the jobs", t.s.trims, t.nblk, t.busb_c1, a, calm,
                         calm ? (double)a / calm : 0.0);
                if (how == 2) {
                    snprintf(what, sizeof what, "store read (b7, review F1): 8 notes held on two-core numbers (one-core 3), a store read: %u trimmed, %u sound 8 blocks later, core 1 up (%u)",
                             t.s.trims, t.nblk, t.failed);
                    expect(what, WIFEXITED(st) && WEXITSTATUS(st) == 0 && t.s.trims == 0u && t.nblk == 8u && !t.failed);
                } else
                expect(what, WIFEXITED(st) && WEXITSTATUS(st) == 0 && t.hash == 1u && t.s.trims == 5u && t.nblk <= 3u && t.busb_c1 == 3u && a * 2 <= calm * 3 &&
                                 (how ? t.failed == TCR_BADJOB : t.s.pauses > 0));
            }
        }
    }
    printf("twocore: %d checks, %d failed%s\n", ncheck, bad, strict ? " (TC_STRICT=1: the timing counts are checks)" : "");
    if (notes)
        printf("twocore: %d timing counts differ from the exact ones of TC_STRICT=1 (notes above; not failures)\n", notes);
    return bad ? 1 : 0;
}
