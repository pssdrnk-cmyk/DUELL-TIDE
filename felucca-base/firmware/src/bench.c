/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* DUELL BENCH: what each stage really costs on the unit (developer builds only: DUELL_BENCH=1). The normal build has none of it (core.h
 * DUELL_BENCH 0; felucca.c includes this file only then, in sections of its own placed after everything else: app.ld, app_hot.ld, app_ram.ld).
 * The guide: docs/BENCH_GUIDE.md. Its host twin: tests/bench_sim.c (runs this file
 * on the Mac: the list, the table, the log, and the host model's figure of every row, firmware/src/bench_model.h).
 *
 * The automated bench suite: the bench of wip/bench0226 (BENCH-A2's rows and screen) on the two-core line
 * (stage1a: cloud/base's per-part state and NOTES budget, RAMPLACE). BENCH-B1's synthetic core 1 rows are left out (two-core stage 1's
 * twocore.c replaces them with real part 2 jobs); its STRESS 10M row stays, on one core (K3). New in the log: the NOTES budget's numbers of each
 * part and what limits them, whether the row held the budget open, the RAM code check (DUELL_RAMPLACE builds) and the restart counter.
 *
 * MENU > SYSTEM > BENCH (the GUIDE row's place: menu_items.c; ui_guide.c guide_open opens it). K4 (turned right) or OCT+ starts it; then no hand is
 * needed: the rows of BENCH_SCN run one after the other, each
 *   STOP   STOP ALL (every voice faded, the effect lines flushed), 150 ms
 *   SET    the row's setting, at once (both parts: their sound from INIT and the engine's dearest factory sound, bench_model.h BENCH_DEAR; every
 *          global value at its default; the mode; the master stages; the modules), in the main loop as the UI's own loads. The NOTES budget
 *          (budget.c): the cost rows hold it open (bench_bopen: no numbers, every voice the VOICE CAP and the pool give),
 *          the M16 rows play with it as the owner does
 *   SETTLE 700 ms (and until a WAVE table build is done): the engine fades, the mode's dip, the tables
 *   NOTES  the row's notes from an internal generator (USB-MIDI events into the MIDI-in ring, on the parts' own channels; LAYER: part 1's
 *          channel, both parts sound them), 500 ms for the attacks
 *   MEASURE 3 s: the audio interrupt's own time per half (audio.c fm1_alnk0_irq: the average is TIMER4 across the half less TIMER5 nested in it, the peak the ELAPSED time of the longest half (TIMER5 included: what the DMA
 *          deadline sees), the same figures as ABOUT and the TEST screen: cpu_sum / cpu_n / cpu_el_pk / cpu_miss), as a share of the half's time (CPU_BUDGET_US):
 *          the average, the peak, the DMA periods missed (K2: a half over 2 budgets counts 2); the voices sounding (the average); the
 *          voices the overload rule cut (audio.c shed_count) and the overload guard's LIGHT FX (fx.c ovl_lite): the audio path is the normal
 *          build's, nothing of it is held off for the bench. At its end the budget's numbers (part_notes_shown, part_notes_reason: what the
 *          budget gives this setting, also when it was held open) and, in RAMPLACE builds, the RAM code compared with its flash image (ramplace.c)
 * then the next row. K1 turns the pages of the table (page 1: the state). OCT- stops a run (what was measured stays). Every other button,
 * knob and key does nothing while it runs (the keys are silenced: kb_boot_hold), and nothing of it reaches the flash: the settings' 2 s save
 * timer is held (ui.mset_dirty), the autosave waits 10 s of silence, which a run never has. The level: the notes play at velocity 64 and the
 * screen asks for MASTER low before the start; the bench does not touch MASTER. At the end the session as it was is put back (project_capture /
 * project_restore_runtime, the device settings the rows touched); a power cycle does the same from the last autosave. Nothing starts by itself
 * at power-on. The run's clock is ui_input (ui_input.c: bench_input, many times a frame, in the main loop's wait too).
 * Each row's line goes to the USB serial console as it is done ("BENCH,..." CSV text, tools/bench_log.py), and K2 on the BENCH screen sends
 * them all again. K3: STRESS 10M (the heavy 8 + 8 DUEL scene for 10 minutes, the budget open), not in the automatic list. */

#ifndef BENCH_FN                                       /* (felucca.c: the sections of their own) */
#define BENCH_FN
#define BENCH_RO
#define BENCH_BSS
#endif
#include "bench_model.h"                               /* the host model's figure of every row, the dearest sounds (tests/bench_sim.c writes it) */
#define BU_FN static BENCH_FN
#include "bench_updl.c"                                /* `bench updl`: the way back from this build to the normal firmware (the update loader the normal firmware staged) */
#ifndef BENCH_TAG
#define BENCH_TAG "DEV"
#endif
#ifndef BENCH_BOOTS
#define BENCH_BOOTS felucca_dbg.boots                 /* the restart counter (main.c, .noinit: every start counts) */
#endif

/* ------------------------------------------------------------------ the rows --- */
enum { BG_IDLE, BG_VOICE, BG_PART, BG_FILT, BG_BUS, BG_MASTER, BG_SCENE, BG_M16, BG_C1, BG_STRESS, BG_N };
static const char *const BG_NAME[BG_N] BENCH_RO = {"IDLE", "VOICE", "PART", "FILTER", "BUS", "MASTER", "SCENE", "M16", "CORE1", "STRESS"};
typedef struct {
    const char *name;           /* the table's name (tests/bench_sim.c: it fits the column) */
    const char *ref;            /* the row it is compared with (its delta: this - ref), 0 none */
    const char *base;           /* tests/bench_baseline.txt's line of the same stage (the host bench's own delta), 0 none */
    uint8_t grp, mode;          /* BG_*, DM_* */
    uint8_t e[2];               /* engine + 1 (0: the part keeps its power-on sound and plays nothing) */
    uint8_t n[2];               /* notes asked for (LAYER: n[0] on part 1's channel; both parts sound them) */
    uint8_t ins, sat, eq, duck; /* INSERT type, SAT drive, EQ bands 0..3, DUCK on: part 1, both parts with `both` */
    uint8_t both;
    uint8_t cho, dly, rev;      /* sends of the sounding parts */
    uint8_t dmode, rtype, shp;  /* G_DMODE + 1, G_RTYPE + 1, G_SHPITCH + 1 (0: the default) */
    uint8_t shm;                /* G_SHMOD */
    uint8_t comp, width, bm;    /* COMP ratio index (0 off), WIDTH % (0: 100, neutral), BASS MONO (0 off, 1..BM_N) */
    uint8_t flt;                /* part 1's multimode filter: 0 as the sound has it, 1 open, 12 / 24: CUT 41 RES 40 LP at that slope */
    uint8_t sendsoff, m16;      /* GLO > MODULES SENDS OFF; the factory multi M16 STRESS TEST (n[0] keys) */
    uint16_t secs;              /* the measure, s (0: 3) */
} bench_scn_t;

#define E_ANALOG 1u
#define E_WHEEL 8u
#define E_PHYS 10u
#define E_NOISE 12u
#define E_FM6 13u
#define E_WAVE 15u
#define VX(nm, en, k, bs) {.name = nm, .ref = "IDLE ST", .base = bs, .grp = BG_VOICE, .mode = DM_STEREO, .e = {en, 0}, .n = {k, 0}}
#define PT(nm, bs, ...) {.name = nm, .ref = "ANALOG 1", .base = bs, .grp = BG_PART, .mode = DM_STEREO, .e = {E_ANALOG, 0}, .n = {1, 0}, __VA_ARGS__}
#define BS(nm, m, rf, bs, ...) {.name = nm, .ref = rf, .base = bs, .grp = BG_BUS, .mode = m, .e = {E_ANALOG, E_ANALOG}, .n = {1, 1}, __VA_ARGS__}
#define MS(nm, bs, ...) {.name = nm, .ref = "BUS ON ST", .base = bs, .grp = BG_MASTER, .mode = DM_STEREO, .e = {E_ANALOG, E_ANALOG}, .n = {1, 1}, __VA_ARGS__}
#define TYP .e = {E_ANALOG, E_ANALOG}, .ins = 6, .sat = 64, .eq = 1, .both = 1, .cho = 100, .dly = 100, .rev = 100, .dmode = DMD_DIGITAL + 1, \
            .rtype = 3, .comp = 4
#define HVY .e = {E_ANALOG, E_ANALOG}, .ins = 6, .sat = 64, .eq = 1, .both = 1, .cho = 100, .dly = 100, .rev = 100, .dmode = DMD_RAND + 1, \
            .rtype = 4, .shp = SHP_DOWN + 1, .shm = 50, .comp = 4, .width = 150, .bm = 5
#define SC(nm, m, k, ...) {.name = nm, .grp = BG_SCENE, .mode = m, .n = {k, k}, __VA_ARGS__}
static const bench_scn_t BENCH_SCN[] BENCH_RO = {
    /* the idle mixer and the buses: nothing playing, the power-on sounds */
    {.name = "IDLE ST", .base = "idle", .grp = BG_IDLE, .mode = DM_STEREO},
    {.name = "IDLE LAYER", .ref = "IDLE ST", .grp = BG_IDLE, .mode = DM_LAYER},
    {.name = "IDLE DUEL", .ref = "IDLE ST", .grp = BG_IDLE, .mode = DM_SPLIT},
    {.name = "NO FX ST", .ref = "IDLE ST", .grp = BG_IDLE, .mode = DM_STEREO, .sendsoff = 1},
    /* each engine: its dearest factory sound, 1 and 4 notes on part 1 (STEREO, no part stage, no send) */
    VX("ANALOG 1", E_ANALOG, 1, "voice/ANALOG"), VX("ANALOG 4", E_ANALOG, 4, 0),
    VX("FM6 1", E_FM6, 1, "voice/FM6"), VX("FM6 4", E_FM6, 4, 0),
    VX("WHEEL 1", E_WHEEL, 1, "voice/WHEEL"), VX("WHEEL 4", E_WHEEL, 4, 0),
    VX("PHYS 1", E_PHYS, 1, "voice/PHYS"), VX("PHYS 4", E_PHYS, 4, 0),
    VX("NOISE 1", E_NOISE, 1, "voice/NOISE"), VX("NOISE 4", E_NOISE, 4, 0),
    VX("WAVE 1", E_WAVE, 1, "voice/WAVE"), VX("WAVE 4", E_WAVE, 4, 0),
    /* the part stages, on one ANALOG voice */
    PT("INS SOFT CLIP", "insert/SOFT_CLIP", .ins = 1), PT("INS HARD CLIP", "insert/HARD_CLIP", .ins = 2), PT("INS FOLD", "insert/FOLD", .ins = 3),
    PT("INS FUZZ", "insert/FUZZ", .ins = 4), PT("INS BIT CRUSH", "insert/BIT_CRUSHER", .ins = 5), PT("INS PHASER", "insert/PHASER", .ins = 6),
    PT("INS FLANGER", "insert/FLANGER", .ins = 7), PT("INS CHORUS", "insert/CHORUS", .ins = 8), PT("INS TAPE", "insert/TAPE", .ins = 9),
    PT("INS VINYL", "insert/VINYL", .ins = 10), PT("SAT 64", "part/SAT", .sat = 64),
    PT("EQ 1 BAND", 0, .eq = 1), PT("EQ 2 BANDS", 0, .eq = 2), PT("EQ 3 BANDS", "part/EQ", .eq = 3), PT("DUCK PUMP", "part/DUCK", .duck = 1),
    /* the multimode filter, 4 WAVE voices: open, 12 dB, 24 dB */
    {.name = "FLT OPEN", .grp = BG_FILT, .mode = DM_STEREO, .e = {E_WAVE, 0}, .n = {4, 0}, .flt = 1},
    {.name = "FLT 12DB", .ref = "FLT OPEN", .grp = BG_FILT, .mode = DM_STEREO, .e = {E_WAVE, 0}, .n = {4, 0}, .flt = 12},
    {.name = "FLT 24DB", .ref = "FLT OPEN", .grp = BG_FILT, .mode = DM_STEREO, .e = {E_WAVE, 0}, .n = {4, 0}, .flt = 24},
    /* the buses: both parts one ANALOG voice, one effect fed at 100, against SENDS OFF; STEREO, then DUEL (a bus per part) */
    BS("BUS OFF ST", DM_STEREO, 0, 0, .sendsoff = 1),
    BS("BUS ON ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/nothing_fed_(HALL,_DIGITAL:_pow"),
    BS("CHORUS ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/CHORUS_(STEREO:_the_stereo_chor", .cho = 100),
    BS("DL DIGI ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/DIGITAL", .dly = 100, .dmode = DMD_DIGITAL + 1),
    BS("DL PING ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/PING-PONG", .dly = 100, .dmode = DMD_PING + 1),
    BS("DL RAND ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/RANDOM", .dly = 100, .dmode = DMD_RAND + 1),
    BS("DL OCT+ ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/OCT_UP", .dly = 100, .dmode = DMD_OCTUP + 1),
    BS("RV ROOM ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/ROOM", .rev = 100, .rtype = 1, .shp = SHP_UP + 1),
    BS("RV SPRING ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/SPRING", .rev = 100, .rtype = 2, .shp = SHP_UP + 1),
    BS("RV HALL ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/HALL", .rev = 100, .rtype = 3, .shp = SHP_UP + 1),
    BS("RV SHIM ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/SHIM", .rev = 100, .rtype = 4, .shp = SHP_UP + 1),
    BS("RV RESO ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/RESO", .rev = 100, .rtype = 5, .shp = SHP_UP + 1),
    BS("RV PLATE ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/PLATE", .rev = 100, .rtype = 6, .shp = SHP_UP + 1),
    BS("SHIM DN ST", DM_STEREO, "BUS OFF ST", "bus/STEREO/SHIM_PITCH_DOWN", .rev = 100, .rtype = 4, .shp = SHP_DOWN + 1),
    BS("BUS OFF DU", DM_SPLIT, 0, 0, .sendsoff = 1),
    BS("BUS ON DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/nothing_fed_(HALL,_DIGITAL:_pow"),
    BS("CHORUS DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/CHORUS_(STEREO:_the_stereo_chor", .cho = 100),
    BS("DL DIGI DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/DIGITAL", .dly = 100, .dmode = DMD_DIGITAL + 1),
    BS("DL PING DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/PING-PONG", .dly = 100, .dmode = DMD_PING + 1),
    BS("DL RAND DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/RANDOM", .dly = 100, .dmode = DMD_RAND + 1),
    BS("DL OCT+ DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/OCT_UP", .dly = 100, .dmode = DMD_OCTUP + 1),
    BS("RV ROOM DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/ROOM", .rev = 100, .rtype = 1, .shp = SHP_UP + 1),
    BS("RV SPRING DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/SPRING", .rev = 100, .rtype = 2, .shp = SHP_UP + 1),
    BS("RV HALL DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/HALL", .rev = 100, .rtype = 3, .shp = SHP_UP + 1),
    BS("RV SHIM DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/SHIM", .rev = 100, .rtype = 4, .shp = SHP_UP + 1),
    BS("RV RESO DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/RESO", .rev = 100, .rtype = 5, .shp = SHP_UP + 1),
    BS("RV PLATE DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/PLATE", .rev = 100, .rtype = 6, .shp = SHP_UP + 1),
    BS("SHIM DN DU", DM_SPLIT, "BUS OFF DU", "bus/DUEL/SHIM_PITCH_DOWN", .rev = 100, .rtype = 4, .shp = SHP_DOWN + 1),
    /* the master stages (STEREO: none runs in DUEL) */
    MS("COMP 4:1", "master/COMP", .comp = 4), MS("WIDTH 150", "master/WIDTH", .width = 150), MS("BASS MONO", "master/BASSMONO", .bm = 5),
    /* the scenes: both parts ANALOG's dearest sound, typical and heavy effects, 4 + 4 and 8 + 8 notes asked for (the pool has 8 voices) */
    SC("TYP LAY 4+4", DM_LAYER, 4, TYP), SC("TYP LAY 8+8", DM_LAYER, 8, TYP),
    SC("TYP ST 4+4", DM_STEREO, 4, TYP), SC("TYP ST 8+8", DM_STEREO, 8, TYP),
    SC("TYP DUEL 4+4", DM_SPLIT, 4, TYP), SC("TYP DUEL 8+8", DM_SPLIT, 8, TYP),
    SC("HVY LAY 4+4", DM_LAYER, 4, HVY), SC("HVY LAY 8+8", DM_LAYER, 8, HVY),
    SC("HVY ST 4+4", DM_STEREO, 4, HVY), SC("HVY ST 8+8", DM_STEREO, 8, HVY),
    SC("HVY DUEL 4+4", DM_SPLIT, 4, HVY), SC("HVY DUEL 8+8", DM_SPLIT, 8, HVY),
    /* M16 STRESS TEST (the factory multi, LAYER) with 1, 2, 3 keys */
    {.name = "M16 1 KEY", .grp = BG_M16, .mode = DM_LAYER, .n = {1, 1}, .m16 = 1},
    {.name = "M16 2 KEYS", .grp = BG_M16, .mode = DM_LAYER, .n = {2, 2}, .m16 = 1},
    {.name = "M16 3 KEYS", .grp = BG_M16, .mode = DM_LAYER, .n = {3, 3}, .m16 = 1},
    /* (not in the automatic list: K3 on the BENCH screen) the 8 + 8 heavy DUEL scene for 10 minutes, one core, the budget open (BENCH-B3's
     * STRESS 10M without core 1's load) */
    {.name = "STRESS 10M", .ref = "HVY DUEL 8+8", .grp = BG_STRESS, .mode = DM_SPLIT, .n = {8, 8}, HVY, .secs = 600},
};
#define BENCH_NSCN (sizeof BENCH_SCN / sizeof BENCH_SCN[0])
#define BENCH_NAUTO (BENCH_NSCN - 1u)                  /* (the STRESS row is the last: only K3 runs it) */
#define BR_NONE 0xFFu

/* ------------------------------------------------------------------ the results --- */
enum { RF_DONE = 1, RF_SKIP = 2, RF_C1 = 4, RF_C1FAIL = 8, RF_ABORT = 16 };
typedef struct {
    uint16_t avg, pk;           /* x10 % of the half */
    uint16_t miss, shed;        /* halves missed, voices cut by the overload rule */
    uint16_t vox;               /* voices sounding, x10 */
    uint8_t lfx;                /* the share of the time LIGHT FX was engaged, % */
    uint8_t flags;              /* RF_* */
    uint16_t c1, c1pk;          /* core 1: its busy share of the halves, x10 % (average, the longest) */
    uint16_t late;              /* halves core 1 had not started (still busy with the one before) */
    uint16_t over;              /* halves core 1 needed more than 80 % of */
    uint32_t c1units;           /* core 1: units of its load done a half, x100 */
    uint16_t c1holds;           /* core 1 parked for a flash access during the row (FLASH HOLDS) */
    uint8_t bn[2], bw[2];       /* the NOTES budget's number of each part (part_notes_shown) and what limits it (NR_*), at the measure's end */
    uint8_t bopen;              /* the row held the budget open (a cost row) */
    uint8_t rp;                 /* the RAM code check at the row's end: 0 OK, bit 0 range X, bit 1 range Z differ; 0xFF: no RAM code (not RAMPLACE) */
} bench_res_t;
static bench_res_t bench_res[BENCH_NSCN] BENCH_BSS;
static uint8_t bench_refi[BENCH_NSCN] BENCH_BSS;                 /* the ref row's index (bench_resolve) */
static uint8_t bench_dear[NENGINES] BENCH_BSS;                   /* the dearest factory sound of each engine (bench_model.h; tests/bench_sim.c may set it) */

enum { BS_IDLE, BS_STOP, BS_SET, BS_SETTLE, BS_ATTACK, BS_MEASURE, BS_END, BS_DONE };
static struct {
    uint8_t on;                 /* a run is going */
    uint8_t holds;              /* the sound is the bench's (until it is put back) */
    uint8_t phase;              /* BS_* */
    uint8_t row, last, first;   /* the row now; the run's last row; its first (STRESS: one row) */
    uint8_t page;               /* the page shown (0: the state) */
    uint8_t aborted, model_ok, done_once, dear_ok, persist;
    uint32_t t, t_run;          /* the phase's start, the run's (fm1_ms) */
    uint32_t n0, s0, m0, shed0; /* the meter's counters at the measure's start */
    uint32_t vsum, vn, lfn;     /* voices summed over the frames, frames, frames with LIGHT FX */
    uint8_t notes[16], nnotes, nsent, nch[16];
    uint32_t sig;               /* the screen's signature */
    uint32_t drawn;             /* when the screen was last drawn during a run (fm1_ms) */
} bench BENCH_BSS;
/* the session put back at the end */
static project_t bench_saved __attribute__((section(".pool.zbench")));
static struct {                                        /* the audio side's words the rows set (the UI's own syncs do not run while the BENCH screen is up) */
    uint32_t cmp;
    uint8_t wd, bm, mods, mode, xf, split, both;   /* (both: the part selection; no BALANCE word: the parts' levels are in the project restored with the session) */
    int8_t space;
} bench_keep BENCH_BSS;

static BENCH_FN int32_t bench_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }   /* (core.h clamp is inlined
                                                       * everywhere in the normal build: a call from here would make it a function of its own) */
static BENCH_FN void bench_tl_tick(void);              /* (stage 1, below) */
static BENCH_FN void bench_sess_end(void);
static BENCH_FN uint32_t bench_secs(const bench_scn_t *s) { return s->secs ? s->secs : 3u; }
static BENCH_FN uint32_t bench_sig_n(uint32_t n)      /* FNV-1a of the first n rows' names: bench_model.h's BENCH_MODEL_SIG (all of BENCH-B's), _SIGA (BENCH-A's) */
{
    uint32_t i, h = 2166136261u;
    const char *c;
    for (i = 0; i < n && i < BENCH_NSCN; i++)
        for (c = BENCH_SCN[i].name; ; c++) {
            h = (h ^ (uint8_t)*c) * 16777619u;
            if (!*c)
                break;
        }
    return h;
}
static BENCH_FN uint32_t bench_find(const char *name)
{
    uint32_t i;
    for (i = 0; name && i < BENCH_NSCN; i++)
        if (str_eq(BENCH_SCN[i].name, name))
            return i;
    return BR_NONE;
}
static BENCH_FN void bench_resolve(void)
{
    uint32_t i;
    for (i = 0; i < BENCH_NSCN; i++)
        bench_refi[i] = (uint8_t)bench_find(BENCH_SCN[i].ref);
    if (!bench.dear_ok) {                              /* (once: tests/bench_sim.c may set its own after) */
        for (i = 0; i < NENGINES && i < sizeof BENCH_DEAR; i++)
            bench_dear[i] = BENCH_DEAR[i];
        bench.dear_ok = 1;
    }
    bench.model_ok = (BENCH_NSCN == BENCH_MODEL_N && bench_sig_n(BENCH_NSCN) == BENCH_MODEL_SIG) ||
                     (BENCH_NSCN == BENCH_MODEL_NA && bench_sig_n(BENCH_NSCN) == BENCH_MODEL_SIGA);   /* (the header is BENCH-B's list; BENCH-A's is its start) */
}
static BENCH_FN uint32_t bench_model(uint32_t i) { return bench.model_ok && i < BENCH_MODEL_N ? BENCH_MODEL_AVG[i] : 0u; }

/* ------------------------------------------------------------------ BENCH-B: the second core --- */

/* ------------------------------------------------------------------ the log (USB serial console, CSV) --- */
#ifndef BENCH_OUT
#if FELUCCA_CDC
#define BENCH_OUT(s) do { if (cdc.dtr) { con.stalled = 0; con_puts(s); } } while (0)   /* (each line its own 20 ms if the Mac stops reading) */
#else
#define BENCH_OUT(s) ((void)0)
#endif
#endif
#ifndef BENCH_REPLY
#if FELUCCA_CDC
#define BENCH_REPLY(s) con_puts(s)                       /* (a console word's reply: inside console.c's command, so the console is open) */
#else
#define BENCH_REPLY(s) ((void)0)
#endif
#endif
static BENCH_FN char *bench_put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}
static BENCH_FN char *bench_num(char *d, int32_t v)
{
    fmt_int(d, v);
    return d + str_len(d);
}
static BENCH_FN char *bench_fixn(char *d, int32_t v, uint32_t dec)   /* v / 10^dec: "63.4", "0.0", "1.12", "-1.2" (libc.c fmt_fix leaves the 0 out: ".85") */
{
    uint32_t p = dec == 2u ? 100u : 10u, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    d = bench_num(d, (int32_t)(u / p));
    *d++ = '.';
    if (dec == 2u)
        *d++ = (char)('0' + u / 10u % 10u);
    *d++ = (char)('0' + u % 10u);
    *d = 0;
    return d;
}
static BENCH_FN char *bench_x10(char *d, int32_t v) { return bench_fixn(d, v, 1u); }
static const char *const BENCH_NR[NR_N] BENCH_RO = {"-", "ENGINE", "FILTER", "INSERT", "SAT", "EQ", "FX", "OTHER", "MISC"};   /* (budget.h NR_*) */
static BENCH_FN uint32_t bench_rp_now(void)            /* the RAM code compared with its flash image now (ramplace.c; about 1 ms): ABOUT's state too */
{
#if DUELL_RAMPLACE
    rp_state = (uint8_t)ramplace_check();
    return rp_state;
#else
    return 0xFFu;
#endif
}
static BENCH_FN const char *bench_rp_word(uint32_t rp)
{
    return rp == 0xFFu ? "-" : !rp ? "OK" : rp == 1u ? "FAIL X" : rp == 2u ? "FAIL Z" : "FAIL X Z";
}
static BENCH_FN void bench_line_head(char *b)
{
    char *d = bench_put(b, "BENCH,#,name,group,mode,notes,avg,peak,miss,shed,lfx,vox,model,ratio,ref,delta,model_delta,base,c1,c1pk,c1late,c1over,c1units,c1holds,busier,clean,notes1,notes2,why1,why2,budget,ramcode,boots\r\n");
    (void)d;
}
static BENCH_FN void bench_line(char *b, uint32_t i)            /* one row as CSV (b: 256 bytes) */
{
    static const char *const MN[DM_N] BENCH_RO = {"DUEL", "STEREO", "LAYER"};
    const bench_scn_t *s = &BENCH_SCN[i];
    const bench_res_t *r = &bench_res[i];
    uint32_t ri = bench_refi[i], m = bench_model(i), clean;
    char *d = b;
    d = bench_put(d, "BENCH,");
    d = bench_num(d, (int32_t)i + 1);
    d = bench_put(d, ",");
    d = bench_put(d, s->name);
    d = bench_put(d, ",");
    d = bench_put(d, BG_NAME[s->grp]);
    d = bench_put(d, ",");
    d = bench_put(d, MN[s->mode % DM_N]);
    d = bench_put(d, ",");
    d = bench_num(d, s->n[0]);                         /* (LAYER: part 1's notes, both parts sound them) */
    d = bench_put(d, "+");
    d = bench_num(d, s->mode == DM_LAYER ? s->n[0] : s->n[1]);
    d = bench_put(d, ",");
    if (!(r->flags & RF_DONE)) {
        d = bench_put(d, r->flags & RF_SKIP ? "SKIPPED" : "NOT RUN");
        d = bench_put(d, ",,,,,,");
    } else {
        d = bench_x10(d, r->avg);
        d = bench_put(d, ",");
        d = bench_x10(d, r->pk);
        d = bench_put(d, ",");
        d = bench_num(d, r->miss);
        d = bench_put(d, ",");
        d = bench_num(d, r->shed);
        d = bench_put(d, ",");
        d = bench_num(d, r->lfx);
        d = bench_put(d, ",");
        d = bench_x10(d, r->vox);
        d = bench_put(d, ",");
    }
    if (m)
        d = bench_x10(d, (int32_t)m);
    d = bench_put(d, ",");
    if (m && (r->flags & RF_DONE)) {                   /* device / model: "1.12" */
        d = bench_fixn(d, (int32_t)((r->avg * 100u + m / 2u) / m), 2u);
    }
    d = bench_put(d, ",");
    if (ri != BR_NONE) {
        d = bench_put(d, BENCH_SCN[ri].name);
        d = bench_put(d, ",");
        if ((r->flags & RF_DONE) && (bench_res[ri].flags & RF_DONE))
            d = bench_x10(d, (int32_t)r->avg - (int32_t)bench_res[ri].avg);
        d = bench_put(d, ",");
        if (m && bench_model(ri))
            d = bench_x10(d, (int32_t)m - (int32_t)bench_model(ri));
    } else
        d = bench_put(d, ",,");
    d = bench_put(d, ",");
    if (s->base) {                                     /* (a ',' in a baseline name is written ';': one CSV field) */
        const char *c;
        for (c = s->base; *c; c++)
            *d++ = *c == ',' ? ';' : *c;
        *d = 0;
    }
    d = bench_put(d, ",");
    if (r->flags & RF_C1) {
        d = bench_x10(d, r->c1);
        d = bench_put(d, ",");
        d = bench_x10(d, r->c1pk);
        d = bench_put(d, ",");
        d = bench_num(d, r->late);
        d = bench_put(d, ",");
        d = bench_num(d, r->over);
        d = bench_put(d, ",");
        d = bench_num(d, (int32_t)r->c1units);
        d = bench_put(d, ",");
        d = bench_num(d, r->c1holds);
        d = bench_put(d, ",");
        d = bench_x10(d, r->c1 > r->avg ? r->c1 : r->avg);   /* (the busier core) */
    } else
        d = bench_put(d, ",,,,,,");
    clean = (r->flags & RF_DONE) && !r->miss && !(r->flags & RF_C1FAIL);
    d = bench_put(d, ",");
    d = bench_put(d, !(r->flags & RF_DONE) ? "" : clean ? "CLEAN" : (r->flags & RF_C1FAIL) ? "C1 FAILED" : "MISSED");
    if (r->flags & RF_DONE) {                          /* (stage 0: the NOTES budget, the RAM code, the restart counter) */
        uint32_t p;
        for (p = 0; p < 2u; p++) {
            d = bench_put(d, ",");
            d = bench_num(d, r->bn[p]);
        }
        for (p = 0; p < 2u; p++) {
            d = bench_put(d, ",");
            d = bench_put(d, BENCH_NR[r->bw[p] % NR_N]);
        }
        d = bench_put(d, r->bopen ? ",OPEN," : ",ON,");
        d = bench_put(d, bench_rp_word(r->rp));
    } else
        d = bench_put(d, ",,,,,,");
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    bench_put(d, "\r\n");
}
/* ---- core 1 (a DUELL_TWOCORE build): the session's mode and the runner's counters, for the log and the Mac's verdicts.
 * bench_tc_get copies them (tcs: twocore_run.c; tc: twocore.c). The Mac twin has no core 1; bench_sim.c supplies bench_tc_get (BENCH_TC_SIM)
 * so the format and the runner's rules are tested. A build with neither prints "-" for the mode and nothing for the counters. */
#if !DUELL_TWOCORE   /* (bench_tc_why needs TCR_NAMES in every bench build, also the RAM1 + bench build) */
#include "twocore_reasons.h"
#endif
enum { BTC_BLOCKS, BTC_INTIME, BTC_LATE, BTC_VLATE, BTC_SILENT, BTC_WAIT, BTC_OWN, BTC_REFUSED, BTC_NOANS, BTC_PAUSES, BTC_RESUMES, BTC_TRIMS, BTC_PARKS, BTC_VLOK, BTC_PFAULT, BTC_PRUN, BTC_PWIN, BTC_PLATE, BTC_N };   /* (BENCHT3: the last five: very late blocks that paused nothing; pauses by reason) */
typedef struct { uint32_t c[BTC_N]; uint32_t stack; uint8_t up, failed, armed, boot_last, nocore1; } bench_tcv_t;   /* (nocore1: the bench word `core1 off` is in force, HANDOFF_V2 item 112) */
#if DUELL_TWOCORE
#define BENCH_TC 1
static BENCH_FN void bench_tc_get(bench_tcv_t *v)
{
    v->c[BTC_BLOCKS] = tcs.blocks, v->c[BTC_INTIME] = tcs.in_time, v->c[BTC_LATE] = tcs.late, v->c[BTC_VLATE] = tcs.vlate;
    v->c[BTC_SILENT] = tcs.silent, v->c[BTC_WAIT] = tcs.wait, v->c[BTC_OWN] = tcs.own, v->c[BTC_REFUSED] = tcs.refused;
    v->c[BTC_NOANS] = tcs.noanswer, v->c[BTC_PAUSES] = tcs.pauses, v->c[BTC_RESUMES] = tcs.resumes, v->c[BTC_TRIMS] = tcs.trims;
    v->c[BTC_PARKS] = tc.parks;
    v->c[BTC_VLOK] = tcs.vlate_ok, v->c[BTC_PFAULT] = tcs.pause_fault, v->c[BTC_PRUN] = tcs.pause_run, v->c[BTC_PWIN] = tcs.pause_win, v->c[BTC_PLATE] = tcs.pause_late;
    v->stack = tc_stack_peak(fm1_c1_stack, FM1_C1_STACK_WORDS + 64u);
    v->up = tc.up, v->failed = tc.failed, v->armed = tc.armed, v->boot_last = tc.boot_last;
#if TC_MEAS
    v->nocore1 = (uint8_t)(tcm_cfg.nocore1 != 0u);
#endif
}
#elif defined(BENCH_TC_SIM)
#define BENCH_TC 1
static void bench_tc_get(bench_tcv_t *v);
#else
#define BENCH_TC 0
#endif
/* ---- BENCHT2: core 1's timing, the own split and the runtime switches (twocore_run.c tcm_*, tcm_cfg), for the result line, `bench tcm` and `bench info`. The Mac twin supplies
 * the same functions (BENCH_TC_SIM) so the format and the words are tested. Times in us; the histograms' edges are in twocore_run.c (delay, run, margin). */
#define BTM_NB 8
#define BTM_NEV 16u
typedef struct {
    uint32_t posted, own[5], n, badclk;                /* jobs posted; no job because core 1 was down / a flash park / paused / the deadline was past / (BENCHT3) the floor: the measured run time does not fit; jobs measured, impossible clocks */
    int32_t sd_max, sd_mean, rt_max, rt_mean, mg_min, mg_mean;   /* start delay, run time, finish margin (us) */
    uint32_t nv, vrt_max, vrt_mean, vsd_max, vblk[4];  /* the very late jobs that were measured: their run time, delay, block in the half */
    uint32_t hsd[BTM_NB], hrt[BTM_NB], hmg[BTM_NB];
    uint32_t st_max, st_mean[4], dl_mean[4];           /* where in the half (us after its start): the latest start of a job; per block of the half the mean start and the mean deadline */
    uint32_t c1x10, c1pkx10;                           /* core 1's busy share (x10 %) over the test, and of its busiest half */
    uint32_t slack, calm_ms, lrun, vrun;               /* the settings in force (slack in ticks) */
    uint32_t nocore1;                                  /* item 112: `core1 off` in force (core 1 is treated as down: core 0 plays part 2, the one-core budget) */
    uint32_t vwin_k, vwin_ms, floor;                   /* BENCHT3: very late blocks (K) within the window (ms) that pause the jobs (K 0: off); the deadline's floor on / off */
    uint32_t ev_n, ev_k;                               /* very late jobs seen, kept in the ring */
    struct { uint32_t blk, at_ms, a1, a2; int32_t sd, rt, mg; } ev[BTM_NEV];
} bench_tmv_t;
#if DUELL_TWOCORE && TC_MEAS
#define BENCH_TM 1
_Static_assert(BTM_NEV == TCM_NEV, "bench.c: the ring of very late jobs");
static BENCH_FN void bench_tm_get(bench_tmv_t *v)
{
    uint32_t n = tcm.n, i, blocks = tcs.blocks - tcm.b0, k = tcm.ev_n < BTM_NEV ? tcm.ev_n : BTM_NEV;
    memset(v, 0, sizeof *v);
    v->posted = tcm.posted, v->n = n, v->badclk = tcm.badclk;
    for (i = 0; i < 5u; i++)
        v->own[i] = tcm.own[i];
    for (i = 0; i < 4u; i++)
        v->vblk[i] = tcm.vblk[i];
    if (n) {
        v->sd_max = (int32_t)(tcm.sd_max / 24u), v->sd_mean = (int32_t)(tcm.sd_sum / n / 24u);
        v->rt_max = (int32_t)(tcm.rt_max / 24u), v->rt_mean = (int32_t)(tcm.rt_sum / n / 24u);
        v->mg_min = tcm.mg_min / 24, v->mg_mean = (int32_t)(tcm.mg_sum / (int64_t)n / 24);
    }
    v->st_max = tcm.st_max / 24u;
    for (i = 0; i < 4u; i++)
        if (tcm.nb[i])
            v->st_mean[i] = (uint32_t)(tcm.st_sum[i] / tcm.nb[i] / 24u), v->dl_mean[i] = (uint32_t)(tcm.dl_sum[i] / tcm.nb[i] / 24u);
    v->nv = tcm.nv, v->vrt_max = tcm.vrt_max / 24u, v->vsd_max = tcm.vsd_max / 24u;
    v->vrt_mean = tcm.nv ? (uint32_t)(tcm.vrt_sum / tcm.nv / 24u) : 0u;
    for (i = 0; i < 8u; i++)
        v->hsd[i] = tcm.hsd[i], v->hrt[i] = tcm.hrt[i], v->hmg[i] = tcm.hmg[i];
    if (blocks) {
        v->c1x10 = (uint32_t)(tcm.rt_sum * 1000u / ((uint64_t)blocks * TCR_BLOCK_TICKS));
        v->c1pkx10 = tcm.hpk * 1000u / TCR_HALF_TICKS;
    }
    v->slack = tcm_cfg.slack, v->calm_ms = tcm_cfg.calm_ticks / (1000u * TC_TICKS_PER_US), v->lrun = tcm_cfg.lrun, v->vrun = tcm_cfg.vrun;
    v->vwin_k = tcm_cfg.vwin_k, v->vwin_ms = tcm_cfg.vwin_ticks / (1000u * TC_TICKS_PER_US), v->floor = tcm_cfg.floor, v->nocore1 = tcm_cfg.nocore1;
    v->ev_n = tcm.ev_n, v->ev_k = k;
    for (i = 0; i < k; i++) {                          /* oldest first */
        const tcm_ev_t *e = &tcm.ev[(tcm.ev_n - k + i) % BTM_NEV];
        v->ev[i].blk = e->blk, v->ev[i].at_ms = (uint32_t)((uint64_t)e->at * TCR_BLOCK_TICKS / (1000u * TC_TICKS_PER_US));
        v->ev[i].a1 = e->a1, v->ev[i].a2 = e->a2, v->ev[i].sd = e->sd / 24, v->ev[i].rt = e->rt / 24, v->ev[i].mg = e->mg / 24;
    }
}
static BENCH_FN void bench_tm_clear(void) { tcm.clr = 1; }
/* what: 0 slack (ticks), 1 calm (ms), 2 late run, 3 very late run, 4 window K, 5 window (ms), 6 floor (0 / 1), 7 core 1 off (0 / 1; item 112); val 0xFFFFFFFF: the default */
static BENCH_FN void bench_tm_set(uint32_t what, uint32_t val)
{
    uint32_t d = val == 0xFFFFFFFFu;
    if (what == 0)
        tcm_cfg.slack = d ? TCR_SLACK_TICKS : val;
    else if (what == 1)
        tcm_cfg.calm_ticks = d ? TCR_CALM_TICKS : val * 1000u * TC_TICKS_PER_US;
    else if (what == 2)
        tcm_cfg.lrun = d ? TCR_LATE_RUN : val;
    else if (what == 3)
        tcm_cfg.vrun = d ? TCR_VLATE_RUN : val;
    else if (what == 4)
        tcm_cfg.vwin_k = d ? TCR_VWIN_K : val;
    else if (what == 5)
        tcm_cfg.vwin_ticks = d ? TCR_VWIN_TICKS : val * 1000u * TC_TICKS_PER_US;
    else if (what == 6)
        tcm_cfg.floor = d ? 0u : val;                  /* (BENCHT4: the floor is off by default) */
    else
        tcm_cfg.nocore1 = d ? 0u : val;                /* (item 112: core 1 is on by default) */
}
#elif defined(BENCH_TC_SIM)
#define BENCH_TM 1
static void bench_tm_get(bench_tmv_t *v);
static void bench_tm_clear(void);
static void bench_tm_set(uint32_t what, uint32_t val);
#else
#define BENCH_TM 0
#endif

/* the session's mode as a word: "2" and why "OK", or "1" and the reason: NOANSWER (core 1 did not answer at the start), FAIL-<R> (stopped during
 * this session: HANG, BADJOB, FLASH ..), PREV-<R> (the last session ended in a strike: this power-on is one core, the next tries again),
 * SKIPBOOT (the boot guard), NOTARMED (no start armed) */
static BENCH_FN char *bench_tc_why(char *d, const bench_tcv_t *v)
{
    static const char *const nm[] = TCR_NAMES;
    uint32_t r;
#if BENCH_TC
    if (v->nocore1)
        return bench_put(d, "CORE1OFF");             /* (item 112: switched off by the test with `core1 off`, not a fault) */
    if (v->up && !v->failed)
        return bench_put(d, "OK");
    if (v->failed == TCR_NOANSWER)
        return bench_put(d, "NOANSWER");
    if (v->failed)
        return bench_put(bench_put(d, "FAIL-"), nm[v->failed % TCR_N]);
    r = v->boot_last;
    if (r == TCR_SKIPBOOT)
        return bench_put(d, "SKIPBOOT");
    if (tc_is_strike(r))
        return bench_put(bench_put(d, "PREV-"), nm[r % TCR_N]);
    return bench_put(d, "NOTARMED");
#else
    (void)nm, (void)r, (void)v;
    return bench_put(d, "NOTBUILT");
#endif
}
static BENCH_FN char *bench_tc_mode(char *d, const bench_tcv_t *v)   /* "2" or "1" ("-": a build without core 1) */
{
#if BENCH_TC
    return bench_put(d, v->up && !v->failed && !v->nocore1 ? "2" : "1");
#else
    (void)v;
    return bench_put(d, "-");
#endif
}
/* how deep core 0's stack has been, in bytes: the first word from the bottom that is no longer the paint (main.c c0_stack_paint at start-up) */
static BENCH_FN uint32_t c0_stack_peak(const uint32_t *lo, const uint32_t *top)
{
    while (lo < top && *lo == C0_STK_FILL)
        lo++;
    return (uint32_t)(((uintptr_t)top - (uintptr_t)lo));
}
static BENCH_FN void bench_line_info(char *b)
{
    char *d = bench_put(b, "BENCH,INFO,");
    d = bench_put(d, FELUCCA_VERSION);
    d = bench_put(d, ",tag ");
    d = bench_put(d, BENCH_TAG);
    d = bench_put(d, ",model ");
    d = bench_put(d, bench.model_ok ? "ok" : "stale");
    d = bench_put(d, ",half_us ");
    d = bench_num(d, (int32_t)CPU_BUDGET_US);
    d = bench_put(d, ",ramcode ");
    d = bench_put(d, bench_rp_word(bench_rp_now()));
#if DUELL_RAMPLACE
    d = bench_put(d, " ");
    d = bench_num(d, (int32_t)((ramplace_bytes() + 512u) / 1024u));
    d = bench_put(d, " KB");
#endif
    d = bench_put(d, ",boots ");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    d = bench_put(d, ",c0stack ");                   /* core 0's stacks, deepest use so far: user / exception, of 24,320 / 7,936 B */
    {
        uint32_t *sb[4];
        c0_stack_bounds(sb);
        d = bench_num(d, (int32_t)c0_stack_peak(sb[0], sb[1]));
        d = bench_put(d, "/");
        d = bench_num(d, (int32_t)c0_stack_peak(sb[2], sb[3]));
    }
    {
        bench_tcv_t v;
        memset(&v, 0, sizeof v);
#if BENCH_TC
        bench_tc_get(&v);
#endif
        d = bench_put(d, ",cores ");
        d = bench_tc_mode(d, &v);
        d = bench_put(d, ",why ");
        d = bench_tc_why(d, &v);
    }
#if BENCH_TM
    {
        bench_tmv_t m;
        bench_tm_get(&m);
        d = bench_put(d, ",slack ");
        d = bench_num(d, (int32_t)m.slack);
        d = bench_put(d, ",calm ");
        d = bench_num(d, (int32_t)m.calm_ms);
        d = bench_put(d, ",lrun ");
        d = bench_num(d, (int32_t)m.lrun);
        d = bench_put(d, ",vrun ");
        d = bench_num(d, (int32_t)m.vrun);
        d = bench_put(d, ",vwin ");
        d = bench_num(d, (int32_t)m.vwin_k);
        d = bench_put(d, "/");
        d = bench_num(d, (int32_t)m.vwin_ms);
        d = bench_put(d, ",floor ");
        d = bench_num(d, (int32_t)m.floor);
        d = bench_put(d, ",core1 ");
        d = bench_put(d, m.nocore1 ? "off" : "on");
    }
#endif
    bench_put(d, "\r\n");
}
static BENCH_FN void bench_line_end(char *b)
{
    char *d = bench_put(b, "BENCH,END,");
    d = bench_num(d, bench.last + 1);
    d = bench_put(d, " rows,");
    d = bench_num(d, (int32_t)((fm1_ms - bench.t_run) / 1000u));
    d = bench_put(d, " s,");
    bench_put(d, bench.aborted ? "STOPPED\r\n" : "DONE\r\n");
}
static BENCH_FN void bench_con_dump(void)              /* K2 on the BENCH screen: every row again (USB serial console) */
{
    char b[256];
    uint32_t i;
    bench_resolve();
    bench_line_info(b);
    BENCH_OUT(b);
    bench_line_head(b);
    BENCH_OUT(b);
    for (i = 0; i < BENCH_NSCN; i++) {
        bench_line(b, i);
        BENCH_OUT(b);
    }
    bench_put(b, "BENCH,END\r\n");
    BENCH_OUT(b);
}

/* ------------------------------------------------------------------ a row's setting --- */
static BENCH_FN void bench_note(uint32_t ch, uint32_t note, uint32_t on)
{
    uint32_t pkt = (on ? 0x09u : 0x08u) | ((on ? 0x90u : 0x80u) | (ch & 15u)) << 8 | (note & 127u) << 16 | (on ? 64u : 0u) << 24;
    (void)midi_enqueue(pkt, 1u);
}
static const uint8_t BENCH_N8[8] BENCH_RO = {48, 52, 55, 59, 62, 65, 69, 72};
static BENCH_FN void bench_part(uint32_t p, const bench_scn_t *s)   /* a part from INIT, then the row's sound and stages (as tests/cpu_bench.c setpart) */
{
    track_t *t = &trk[p];
    uint32_t i, e = s->e[p] ? s->e[p] - 1u : TRK_DEF[p][0], st = s->e[p] && (p == 0u || s->both);
    for (i = 0; i < P_E0; i++)                         /* every common value at its default: the mixer, the arp, the matrix, the stages */
        t->p[i] = TP[i].def;
    init_engine_of(t, e);
    apply_preset_to(t, s->e[p] ? bench_dear[e % NENGINES] : TRK_DEF[p][1]);
    t->p[P_LEVEL] = TP[P_LEVEL].def;
    t->p[P_PAN] = TP[P_PAN].def;
    t->p[P_MUTE] = 0;
    if (!s->e[p])
        return;                                        /* (a part that plays nothing keeps its power-on sound with its sends, as on the host) */
    t->p[P_SUS] = 127;
    t->p[P_CHRD] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    t->p[P_CHOR] = s->cho, t->p[P_DLY] = s->dly, t->p[P_REV] = s->rev;
    t->p[P_ITYPE] = st ? s->ins : 0;
    if (st && s->ins)
        t->p[P_IA] = t->p[P_IB] = t->p[P_IC] = 64, t->p[P_IMIX] = 127;
    t->p[P_DIST] = st ? s->sat : 0;
    t->p[P_EQLG] = t->p[P_EQMG] = t->p[P_EQHG] = 0;
    if (st && s->eq >= 1u)
        t->p[P_EQLG] = 5, t->p[P_EQLF] = -4;
    if (st && s->eq >= 2u)
        t->p[P_EQMG] = -4, t->p[P_EQMF] = 5, t->p[P_EQMQ] = 3;
    if (st && s->eq >= 3u)
        t->p[P_EQHG] = 6, t->p[P_EQHF] = 2;
    t->p[P_DKDEP] = 0;
    if (st && s->duck)
        t->p[P_DKDEP] = 90, t->p[P_DKATK] = 20, t->p[P_DKRLS] = 70, t->p[P_DKSRC] = 0;
    if (p == 0u && s->flt == 1u)
        t->p[P_FREEA] = UF_STEPS, t->p[P_FREEC] = 0, t->p[P_KTRK] = 0;
    else if (p == 0u && (s->flt == 12u || s->flt == 24u))
        t->p[P_FREEA] = 41, t->p[P_FREEB] = 40, t->p[P_FREEC] = 0, t->p[P_KTRK] = 0, t->p[P_FREED] = s->flt == 24u ? 2 : 1;
}
#ifndef BENCH_LOAD_M16
#define BENCH_LOAD_M16() project_load(21u)             /* (the host twin loads the STRESS TEST scene instead: M16 is CELLAR TAPE) */
#endif
static BENCH_FN void bench_load_m16(void)              /* the "M16" rows: slot 16 as a multi LOAD has it (multi.c project_load: as stored, the factory one unless
                                                        * the owner saved over it), then LAYER whatever MULTI LOAD says. The rows
                                                        * measure the factory CELLAR TAPE; the STRESS TEST record is tests/scenes/M16_STRESS_TEST.bin */
{
    BENCH_LOAD_M16();
}
static BENCH_FN void bench_set(const bench_scn_t *s)            /* the row's whole setting (main loop). The UI's per-frame syncs (ui_input.c:
                                                        * cmp_sync, ms_sync, mods_apply, mode_settings) are not running while the BENCH screen is up, so
                                                        * the audio side's words are set here directly, as tests/cpu_bench.c does; the settings stay */
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = GP[i].def;
    song.g[G_RLOCUT] = 0;                              /* (as tests/cpu_bench.c) */
    bench_bopen = (uint8_t)(s->grp != BG_M16);         /* (the cost rows: the NOTES budget held open from the next frame on, before the notes;
                                                        * the M16 rows: the budget as the owner plays it) */
    mods_off = (uint8_t)(s->sendsoff ? MODS_SENDS : 0u);
    perf_space = 0;
    mix_xf = 0, mix_split = 0;
    if (s->m16)
        bench_load_m16();
    else
        for (i = 0; i < 2u; i++)
            bench_part(i, s);
    if (s->dmode) song.g[G_DMODE] = (int16_t)(s->dmode - 1u);
    if (s->rtype) song.g[G_RTYPE] = (int16_t)(s->rtype - 1u);
    if (s->shp) song.g[G_SHPITCH] = (int16_t)(s->shp - 1u);
    song.g[G_SHMOD] = (int16_t)s->shm;
    cmp_cfg = (uint32_t)CMP_THR_DEF | (uint32_t)s->comp << 8 | (uint32_t)CMP_ATK_DEF << 16 | (uint32_t)CMP_REL_DEF << 24;
    wd_sel = (uint8_t)(s->width ? s->width : 100u);
    bm_sel = s->bm;
    duell_mode_req = s->mode;
    song.both = s->mode == DM_LAYER;                    /* (LAYER plays in ALGORITHM's middle only, both parts selected; seq.c MODE_WANT) */
    ui_redraw();
}
static BENCH_FN void bench_notes_on(const bench_scn_t *s)
{
    uint32_t p, i;
    bench.nnotes = 0;
    if (s->m16) {                                      /* M16: keys C4 E4 G4 on part 1's channel (LAYER: both parts) */
        static const uint8_t K[3] BENCH_RO = {60, 64, 67};
        for (i = 0; i < s->n[0] && i < 3u; i++)
            bench.notes[bench.nnotes] = K[i], bench.nch[bench.nnotes++] = midi_pch[0];
    } else
        for (p = 0; p < 2u; p++) {
            if (!s->e[p] || (s->mode == DM_LAYER && p == 1u))
                continue;                              /* (LAYER: part 2 takes part 1's notes; its own channel is ignored there) */
            for (i = 0; i < s->n[p] && i < 8u; i++)
                bench.notes[bench.nnotes] = (uint8_t)(BENCH_N8[i] + 7u * p), bench.nch[bench.nnotes++] = midi_pch[p];
        }
    for (i = 0; i < bench.nnotes; i++)
        bench_note(bench.nch[i], bench.notes[i], 1u);
}
static BENCH_FN void bench_notes_off(void)
{
    uint32_t i;
    for (i = 0; i < bench.nnotes; i++)
        bench_note(bench.nch[i], bench.notes[i], 0u);
    bench.nnotes = 0;
}

/* ------------------------------------------------------------------ COST-CAL: what a console test sets beyond `set` and `scene` (tools/gen_cost_suite.py) --- */
/* A console session runs the UI's frame (ui_input.c: mods_apply, cmp_sync, ms_sync, the sense settings are read every frame), so the audio side's words (mods_off, cmp_cfg, wd_sel,
 * bm_sel, sense_enable) cannot be written here: the settings they come from are. The session's own values are kept at its start and put back by `bench reset` and at its end. The
 * BYPASS switches (byp_m, byp_sh) are plain RAM flags (editor_bypass.c): they start every test at 0. */
static struct { uint8_t mods, ks, wash, mp1, mp2, route; int16_t cp1, ms0, bm, rm0, rm1; } bench_xk BENCH_BSS;   /* (mp1, mp2, route: MENU > MIDI as the owner has it: the console tests play on channels 1 and 2, see bench_midi_std) */
static struct { uint8_t pending, time; uint32_t after_h; } bench_tg BENCH_BSS;   /* `tide glide on TIME AFTER_MS`: GLIDE starts that long after the run's start (the held notes have been heard a while: the wash has learnt its level) */
static BENCH_FN void bench_extras_keep(void)
{
    bench_xk.mods = (uint8_t)mods_get();
    bench_xk.cp1 = song.cp[1], bench_xk.ms0 = song.ms[0], bench_xk.bm = song.bm, bench_xk.rm0 = song.rm[0], bench_xk.rm1 = song.rm[1];
    song.rm[0] = song.rm[1] = 0;                       /* (ECHO TO ROOM and KICK DUCK off: the cost figures are of a scene's own sends) */
    bench_xk.mp1 = ui_midi_p1, bench_xk.mp2 = ui_midi_p2, bench_xk.route = (uint8_t)song.g[G_ROUTE];
    bench_xk.wash = morph_wlvl;
#if DUELL_VELO
    bench_xk.ks = (uint8_t)(ui_idle & (KEYVEL_ON_BIT | AFTERT_OFF_BIT));
#endif
}
static BENCH_FN void bench_extras_back(void)
{
    uint32_t b;
    for (b = 0; b < 4u; b++)
        mods_put(1u << b, (uint32_t)(bench_xk.mods >> b) & 1u);
    song.cp[1] = bench_xk.cp1, song.ms[0] = bench_xk.ms0, song.bm = bench_xk.bm, song.rm[0] = bench_xk.rm0, song.rm[1] = bench_xk.rm1;
    ui_midi_p1 = bench_xk.mp1, ui_midi_p2 = bench_xk.mp2, song.g[G_ROUTE] = bench_xk.route;   /* (the owner's MIDI channels and MIDI IN back) */
    midi_ch_sync();
    byp_m[0] = byp_m[1] = 0;
    byp_sh = 0;
    if (tide_drone_on) {                               /* (a built-in drone multi (M25, M26) had TIDE on STYLE DRONE: the rows it kept come back, as when another multi is loaded; a reset leaves no multi, and a drone multi loaded next
                                                        * then plays DRONE again, not as the one before it left things: a drone played another WASH after one multi than after another: the note cap, the repeat check) */
        tide_rows_set(tide_drone_keep);
        tide_style = tide_drone_keep[STY_N];
        tide_drone_on = 0;
    }
    morph_wlvl = bench_xk.wash;                        /* (TIDE: WASH as the session began; GLIDE stopped; the forced valley off, the stage timers cleared: `tide` words) */
    glide_stop();
    memset(mxf, 0, sizeof mxf);
    memset(mxt, 0, sizeof mxt);
    bench_tg.pending = 0;
#if DUELL_VELO
    ui_idle = (uint8_t)((ui_idle & ~(KEYVEL_ON_BIT | AFTERT_OFF_BIT)) | bench_xk.ks);
#endif
}
/* A console test plays its notes on channels 1 and 2 (`ev .. on 1 ..`, the suites: part 1, part 2) and the unit's MIDI IN listens only to the channels MENU > MIDI gives the parts (ROUT PARTS; in LAYER
 * only part 1's): on a unit whose parts are on other channels (the owner's: 3 and 4) no note of a test would sound, and every cost, stage timer and PHYS figure would be the idle unit's. A session (`bench reset`) puts the parts on channels 1 and 2 and MIDI IN on PARTS; the owner's settings come back with bench_extras_back (a
 * session's end, the next `bench reset` first). Nothing here reaches the flash: the settings' save is held while a session runs (bench_tl_tick) */
static BENCH_FN void bench_midi_std(void)
{
    ui_midi_p1 = ui_midi_p2 = 0;                       /* (0 = the default: channel 1 for part 1, 2 for part 2) */
    song.g[G_ROUTE] = 0;
    midi_ch_sync();
}
/* ------------------------------------------------------------------ the run --- */
static BENCH_FN void bench_keep_session(void)
{
    project_capture(&proj_scratch);                    /* (through proj_scratch, as every other caller: a new pointer here would change */
    memcpy(&bench_saved, &proj_scratch, sizeof bench_saved);   /* how the compiler builds project.c's functions for the normal code) */
    bench_keep.cmp = cmp_cfg;
    bench_keep.wd = wd_sel, bench_keep.bm = bm_sel, bench_keep.mods = mods_off;
    bench_keep.mode = duell_mode_req;
    bench_keep.both = song.both;
    bench_keep.xf = mix_xf, bench_keep.split = mix_split;
    bench_keep.space = perf_space;
    bench_extras_keep();
}
static BENCH_FN void bench_restore_session(void)
{
    transport_req = 4;                                 /* STOP ALL first */
    memcpy(&proj_scratch, &bench_saved, sizeof proj_scratch);
    (void)project_restore_runtime(&proj_scratch);
    cmp_cfg = bench_keep.cmp;
    wd_sel = bench_keep.wd, bm_sel = bench_keep.bm, mods_off = bench_keep.mods;
    duell_mode_req = bench_keep.mode;
    song.both = bench_keep.both;
    mix_xf = bench_keep.xf, mix_split = bench_keep.split;
    perf_space = bench_keep.space;
    bench_extras_back();
    bench_bopen = 0;                                   /* (the NOTES budget as before the run) */
    ui_redraw();
}
static BENCH_FN void bench_start(uint32_t first, uint32_t last)
{
    uint32_t i;
    bench_sess_end();                                  /* (a console session ends first: the owner's session back, then kept again) */
    bench_resolve();
    for (i = first; i <= last; i++)
        memset(&bench_res[i], 0, sizeof bench_res[i]);
    if (!bench.holds)
        bench_keep_session();
    bench.on = bench.holds = 1;
    bench.first = bench.row = (uint8_t)first;
    bench.last = (uint8_t)last;
    bench.aborted = 0;
    bench.phase = BS_STOP;
    bench.t = bench.t_run = fm1_ms;
    bench.page = 0;
    transport_req = 4;
    {
        char b[256];
        bench_line_info(b);
        BENCH_OUT(b);
        bench_line_head(b);
        BENCH_OUT(b);
    }
    ui_redraw();
}
static BENCH_FN void bench_finish(void)
{
    char b[256];
    bench_notes_off();
    bench_restore_session();
    bench.on = 0;
    bench.holds = 0;
    bench.phase = BS_DONE;
    kb_boot_hold = 0;                                  /* (the keys sound again) */
    if (bench.persist) {                               /* (the settings write held during the run, now) */
        persist_pending = 1;
        bench.persist = 0;
    }
    bench.done_once = 1;
    bench_line_end(b);
    BENCH_OUT(b);
    ui_message(bench.aborted ? "BENCH STOPPED" : "BENCH DONE");
    ui_redraw();
}
static BENCH_FN int bench_skip(const bench_scn_t *s)            /* a row that cannot run now */
{
    (void)s;
    return 0;
}
static BENCH_FN uint32_t bench_voices(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NLIVE; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active != 0;
    return n;
}
static BENCH_FN void bench_measure_begin(void)
{
    (void)cpu_win_take(CPU_W_BENCH);                    /* (K2: the bench's own peak window starts; the snapshot's counters are the window's start) */
    bench.n0 = cpu_snap.n;
    bench.s0 = cpu_snap.sum;
    bench.m0 = cpu_snap.miss;
    bench.shed0 = shed_count;
    bench.vsum = bench.vn = bench.lfn = 0;
}
static BENCH_FN void bench_measure_end(bench_res_t *r)
{
    uint32_t n, sum, pk = cpu_win_take(CPU_W_BENCH);   /* (the elapsed peak: the figure ABOUT and TEST show) */
    n = cpu_snap.n - bench.n0;
    sum = cpu_snap.sum - bench.s0;
    r->avg = (uint16_t)(n ? bench_clamp((int32_t)((uint64_t)sum * 1000u / ((uint64_t)n * CPU_BUDGET_US)), 0, 9999) : 0);
    r->pk = (uint16_t)bench_clamp((int32_t)((uint64_t)pk * 1000u / CPU_BUDGET_US), 0, 9999);
    r->miss = (uint16_t)bench_clamp((int32_t)(cpu_snap.miss - bench.m0), 0, 65535);
    r->shed = (uint16_t)bench_clamp((int32_t)(shed_count - bench.shed0), 0, 65535);
    r->vox = (uint16_t)(bench.vn ? bench.vsum * 10u / bench.vn : 0u);
    r->lfx = (uint8_t)(bench.vn ? bench.lfn * 100u / bench.vn : 0u);
    {
        uint32_t p;
        for (p = 0; p < 2u; p++) {                     /* (what the budget gives this setting, also when the row held it open) */
            r->bn[p] = part_notes_shown((int)p);
            r->bw[p] = part_notes_reason((int)p);
        }
    }
    r->bopen = bench_bopen;
    r->rp = (uint8_t)bench_rp_now();                   /* (after the counters: its 1 ms is not in the row) */
    r->flags |= RF_DONE;
}
/* every ui_input pass (bench_input): the run's next step. 1 = the sound is the bench's */
static BENCH_FN int bench_main_tick(void)
{
    const bench_scn_t *s;
    uint32_t dt;
    if (!bench.on) {
        bench_tl_tick();                               /* (stage 1: a console session's holds, its result line) */
        return bench.holds;
    }
    s = &BENCH_SCN[bench.row];
    dt = fm1_ms - bench.t;
    kb_boot_hold = 1;                                  /* (the keys silent while it runs) */
    scrn.idle = fm1_ms;                                /* (MENU > SCREEN OFF: awake while it runs) */
    ui.mset_dirty = 0;                                 /* (the settings' save timer held: nothing of a row is written) */
    as.t = fm1_ms;                                     /* (the autosave's 10 s of quiet never pass: rows without notes, IDLE and the core 1
                                                        * IDL rows, ran into it: project.c autosave_poll wrote 0xE5000 mid-row) */
    if (persist_pending == 1u) {                       /* (a settings write asked for before the run: after it) */
        bench.persist = 1;
        persist_pending = 0;
    }
    switch (bench.phase) {
    case BS_STOP:
        if (dt >= 150u) {
            if (bench_skip(s)) {
                bench_res[bench.row].flags |= RF_SKIP;
                bench.phase = BS_END;
            } else {
                bench_set(s);
                bench.phase = BS_SETTLE;
            }
            bench.t = fm1_ms;
        }
        break;
    case BS_SETTLE:
        if ((dt >= 700u && !wvj.on) || dt >= 3000u) {
            bench_notes_on(s);
            bench.phase = BS_ATTACK;
            bench.t = fm1_ms;
        }
        break;
    case BS_ATTACK:
        if (dt >= 500u) {
            bench_measure_begin();
            bench.phase = BS_MEASURE;
            bench.t = fm1_ms;
        }
        break;
    case BS_MEASURE:
        bench.vsum += bench_voices();
        bench.vn++;
        bench.lfn += ovl_lite != 0u;
        if (dt >= bench_secs(s) * 1000u) {
            bench_measure_end(&bench_res[bench.row]);
            bench.phase = BS_END;
            bench.t = fm1_ms;
        }
        break;
    case BS_END:
        {
            char b[256];
            bench_line(b, bench.row);
            BENCH_OUT(b);
        }
        bench_notes_off();
        if (bench.row >= bench.last) {
            bench_finish();
            break;
        }
        bench.row++;
        transport_req = 4;
        bench.phase = BS_STOP;
        bench.t = fm1_ms;
        break;
    default:
        break;
    }
    return 1;
}

/* ------------------------------------------------------------------ the screen --- */
#define BENCH_ROWS 13u                                 /* table rows a page */
static BENCH_FN uint32_t bench_pages(void) { return 1u + (BENCH_NSCN + BENCH_ROWS - 1u) / BENCH_ROWS; }
static BENCH_FN void bench_open(void)
{
    bench_resolve();
    bench.page = 0;
    bench.sig = 0;
}
static BENCH_FN void bench_pct(char *b, uint32_t x10, int dec)  /* x10 % -> "63" or "63.4" */
{
    if (dec)
        bench_fixn(b, (int32_t)x10, 1u);
    else
        fmt_int(b, (int32_t)((x10 + 5u) / 10u));
}
static BENCH_FN const char *bench_state(char *b)
{
    char *d;
    if (bench.on) {
        d = bench_put(b, "RUN ");
        d = bench_num(d, bench.row + 1);
        d = bench_put(d, "/");
        bench_num(d, bench.last + 1);
    } else
        bench_put(b, bench.done_once ? (bench.aborted ? "STOPPED" : "DONE") : "READY");
    return b;
}
static BENCH_FN void bench_draw_state(int32_t y0)               /* page 1: what it is, where it stands */
{
    char b[48], v[16];
    const bench_scn_t *s = &BENCH_SCN[bench.row];
    uint32_t done = 0, i, left;
    int32_t y = 22 - y0;
    for (i = 0; i < BENCH_NAUTO; i++)
        done += (bench_res[i].flags & (RF_DONE | RF_SKIP)) != 0u;
    cv_text_on(10, y, &AF_S, "DEVELOPER BENCH BUILD", T_REC, T_BG);
    y += 15;
    cv_text_on(10, y, &AF_S, FELUCCA_VERSION, T_MID, T_BG);
    y += 18;
    cv_text_on(10, y, &AF_M, bench_state(b), bench.on ? T_ACCENT : T_TEXT, T_BG);
    y += 22;
    cv_rect(10, y, 220, 6, T_RAISE);
    cv_rect(10, y, (int32_t)(220u * done / BENCH_NAUTO), 6, T_THEME);
    y += 12;
    if (bench.on) {
        cv_text_on(10, y, &AF_S, s->name, T_TEXT, T_BG);
        left = 0;
        for (i = bench.row; i <= bench.last; i++)
            left += 1350u + bench_secs(&BENCH_SCN[i]) * 1000u;
        bench_put(v, "~");
        bench_num(v + 1, (int32_t)(left / 60000u + 1u));
        bench_put(v + str_len(v), " MIN LEFT");
        cv_text_r(230, y, &AF_S, v, T_MID, T_BG);
        y += 15;
        bench_put(b, "NOW ");
        bench_pct(b + 4, (uint32_t)(song.cpu_q8 * 1000u / 256u), 0);
        bench_put(b + str_len(b), " %");
        cv_text_on(10, y, &AF_S, b, T_MID, T_BG);
        y += 15;
    } else {
        cv_text_on(10, y, &AF_S, bench.done_once ? "K1: THE TABLE. K4 OR OCT +: AGAIN" : "K4 OR OCT +: START (ABOUT 7 MIN)", T_TEXT, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "TURN MASTER LOW FIRST. HANDS OFF", T_MID, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "K2: SEND THE LOG (USB SERIAL)", T_MID, T_BG);
        y += 15;
        cv_text_on(10, y, &AF_S, "K3: STRESS 10 MIN (HEAVY 8+8 DUEL)", T_MID, T_BG);
        y += 15;
    }
    cv_text_on(10, y, &AF_S, bench.model_ok ? "MODEL: HOST, SAME ROWS" : "MODEL: STALE (NOT SHOWN)", bench.model_ok ? T_MID : T_REC, T_BG);
    y += 15;
#if BENCH_TC
    {
        bench_tcv_t tv;
        volatile uint8_t *tz = (volatile uint8_t *)&tv;   /* (no memset call: it is in RAM range Z and this function sits at the very end of the flash, exactly 4 MB (the jump's reach) from it: any growth of the code before it broke the link, 1.0 job F1) */
        uint32_t zi;
        for (zi = 0; zi < sizeof tv; zi++)
            tz[zi] = 0;
        bench_tc_get(&tv);
        bench_put(b, tv.up && !tv.failed ? "TWO CORES: CORE 1 RUNS PART 2" : "ONE CORE: ");
        if (!(tv.up && !tv.failed))
            bench_tc_why(b + str_len(b), &tv);
        cv_text_on(10, y, &AF_S, b, tv.up && !tv.failed ? T_ACCENT : T_REC, T_BG);
        y += 15;
    }
#endif
}
static BENCH_FN int bench_is_c1_page(uint32_t first)
{
    return first < BENCH_NSCN && BENCH_SCN[first].grp == BG_C1;
}
static BENCH_FN void bench_draw_table(uint32_t pg, int32_t y0)  /* a page of the table: NAME AVG PEAK MISS MODEL RATIO (B1 rows: C0 PEAK MISS C1 LATE) */
{
    char v[16];
    uint32_t first = (pg - 1u) * BENCH_ROWS, i, c1p = 0;
    int32_t y = 20 - y0;
    for (i = first; i < first + BENCH_ROWS && i < BENCH_NSCN; i++)
        c1p |= bench_is_c1_page(i);
    cv_text_on(4, y, &AF_S, "ROW", T_MID, T_BG);
    cv_text_r(126, y, &AF_S, c1p ? "C0" : "AVG", T_MID, T_BG);
    cv_text_r(156, y, &AF_S, "PEAK", T_MID, T_BG);
    cv_text_r(184, y, &AF_S, "MISS", T_MID, T_BG);
    cv_text_r(210, y, &AF_S, c1p ? "C1" : "MDL", T_MID, T_BG);
    cv_text_r(238, y, &AF_S, c1p ? "LATE" : "X", T_MID, T_BG);
    y += 14;
    for (i = first; i < first + BENCH_ROWS && i < BENCH_NSCN; i++, y += 14) {
        const bench_res_t *r = &bench_res[i];
        uint32_t m = bench_model(i), c1r = BENCH_SCN[i].grp == BG_C1;
        uint16_t nc = !(r->flags & RF_DONE) ? T_DIM : (r->flags & RF_C1FAIL) || r->miss ? T_REC : (r->shed || r->lfx) ? cpu_col(1u, T_BG) : T_TEXT;
        if (bench.on && i == bench.row)
            cv_rect(0, y - 1, 240, 14, T_RAISE);
        cv_text_on(4, y, &AF_S, BENCH_SCN[i].name, nc, bench.on && i == bench.row ? T_RAISE : T_BG);
        if (!(r->flags & RF_DONE)) {
            cv_text_r(238, y, &AF_S, r->flags & RF_SKIP ? "SKIP" : "--", T_DIM, T_BG);
            continue;
        }
        bench_pct(v, r->avg, r->avg < 100u);
        cv_text_r(126, y, &AF_S, v, T_TEXT, T_BG);
        bench_pct(v, r->pk, 0);
        cv_text_r(156, y, &AF_S, v, r->pk >= 1000u ? T_REC : T_TEXT, T_BG);
        fmt_int(v, r->miss > 9999u ? 9999 : (int32_t)r->miss);
        cv_text_r(184, y, &AF_S, v, r->miss ? T_REC : T_MID, T_BG);
        if (c1r) {
            if (r->flags & RF_C1) {
                bench_pct(v, r->c1, 0);
                cv_text_r(210, y, &AF_S, v, T_TEXT, T_BG);
                fmt_int(v, r->late > 9999u ? 9999 : (int32_t)r->late);
                cv_text_r(238, y, &AF_S, v, r->late ? T_REC : T_MID, T_BG);
            }
        } else if (m) {
            bench_pct(v, m, m < 100u);
            cv_text_r(210, y, &AF_S, v, T_MID, T_BG);
            bench_fixn(v, (int32_t)((r->avg * 100u + m / 2u) / m), 2u);
            cv_text_r(238, y, &AF_S, v, T_TEXT, T_BG);
        }
    }
}
static BENCH_FN uint32_t bench_screen_sig(void)
{
    uint32_t h = 2166136261u, i;
    h = (h ^ bench.page) * 16777619u;
    h = (h ^ (bench.on * 7u + bench.phase * 131u + bench.row * 4099u + bench.done_once * 3u + bench.aborted * 5u)) * 16777619u;
    for (i = 0; i < BENCH_NSCN; i++)
        h = (h ^ (bench_res[i].flags + bench_res[i].avg * 3u)) * 16777619u;
    if (bench.on && bench.page == 0u)
        h = (h ^ (fm1_ms / 500u)) * 16777619u;         /* (page 1 while it runs: twice a second) */
    return h;
}
static BENCH_FN void bench_draw(void)
{
    char t[24];
    uint32_t sig = bench_screen_sig(), band;
    if (!ui.force && sig == bench.sig)
        return;
    if (bench.on && !ui.force && fm1_ms - bench.drawn < 250u)
        return;                                        /* (while it runs at most 4 frames a second: the measure sees the screen's work too) */
    bench.sig = sig;
    bench.drawn = fm1_ms;
    ui.force = 0;
    for (band = 0; band < 2u; band++) {
        int32_t y0 = (int32_t)band * 120;
        CV_BANDS(120) {
            cv_begin(240, 120, T_BG);
            if (band == 0u) {
                cv_text_on(4, 2, &AF_S, "BENCH " BENCH_TAG, T_THEME, T_BG);
                bench_put(t, "PAGE ");
                bench_num(t + 5, bench.page + 1);
                bench_put(t + str_len(t), "/");
                bench_num(t + str_len(t), (int32_t)bench_pages());
                cv_text_r(236, 2, &AF_S, t, T_MID, T_BG);
                cv_rect(0, 17, 240, 1, T_RAISE);
            }
            if (bench.page == 0u)
                bench_draw_state(y0);
            else
                bench_draw_table(bench.page, y0);
            if (band == 1u)
                cv_text_on(4, 224 - y0, &AF_S, bench.on ? "K1 PAGE   OCT - STOP" : "K1 PAGE   K4/OCT + START   OCT - BACK", T_DIM, T_BG);
            cv_blit(0, (uint32_t)y0);
        }
    }
}

/* ------------------------------------------------------------------ the keys --- */
static BENCH_FN void bench_page_step(int32_t s)
{
    int32_t p = (int32_t)bench.page + (s > 0 ? 1 : -1);
    uint32_t n = bench_pages();
    bench.page = (uint8_t)(p < 0 ? 0 : p >= (int32_t)n ? (int32_t)n - 1 : p);
    ui_redraw();
}
/* every ui_input pass, first (ui_input.c): the run's clock; on the BENCH screen (ui.menu 5) it takes the frame: the UI's own syncs, keys
 * and knobs wait. Not running: OCT+ or K4 right start; K1 the pages; OCT- back to the menu's tabs; HOME and the page buttons do nothing
 * here (OCT- first). K2 sends the log again, K3 the STRESS run (10 minutes). Running: OCT- stops it, K1 the pages */
static BENCH_FN int bench_input(uint32_t pressed, uint32_t notes)
{
    int32_t s;
    uint32_t up = (pressed >> panel.btn[B_OCTUP]) & 1u, dn = (pressed >> panel.btn[B_OCTDN]) & 1u;
    (void)notes;
    bench_main_tick();
    if (ui.menu != 5u)
        return 0;
    scrn.idle = fm1_ms;                                /* (MENU > SCREEN OFF: awake on this screen) */
    if ((s = panel_enc(EN_K1)) != 0)
        bench_page_step(s);
    if (bench.on) {
        if (dn) {
            bench.aborted = 1;
            bench_res[bench.row].flags |= RF_ABORT;
            bench_finish();
        }
    } else if (dn) {
        ui.menu = 1, ui_redraw();
    } else if (up || panel_enc(EN_K4) > 0) {
        bench_start(0, BENCH_NAUTO - 1u);
    } else if (panel_enc(EN_K2) > 0) {
        bench_con_dump();                              /* SEND LOG: every row again to the USB serial console */
        ui_message(cdc.dtr ? "LOG SENT" : "NO SERIAL CONSOLE OPEN");
    } else if (panel_enc(EN_K3) > 0) {
        bench_start(BENCH_NSCN - 1u, BENCH_NSCN - 1u);   /* STRESS 10 MIN (one core) */
    }
    enc_drop();
    return 1;
}

#include "bench_con.c"                               /* the console words and the timeline player */
