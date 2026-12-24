/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL NOTES budget (docs/CPU_PLAN.md section 5, MIXSPLIT job 4; the API and the units: budget.h). The number of notes each part may play at
 * once, from what is switched on in the settings, so that every note the budget allows can sound together without the audio running out of
 * time: the idle mix + the sends and master stages + each part's own stages + the voices of both parts <= BUDGET_LIMIT of the time budget.
 *
 *   notes(part) = floor((limit - global - other part's stages - this part's stages - other part's notes x their cost) / this part's cost)
 *
 * Here the "other part's notes" are the same number n (or its own limit, if lower): a part's number is the most notes it can play while the other part
 * plays as many (budget_solve). The worst case is taken over every way the shared voice pool can be split (a + b over NVOICE cannot all sound at once). That
 * makes the numbers depend on the settings only, not on the order of the calls, on what plays or on a half-solved other number, and switching an item on
 * can only lower them (an earlier version that gave the cheaper part the leftover notes raised one part's number when the other got dearer). A part that
 * is muted costs nothing. Never below 1 a part.
 * THE TWO-CORE RULE (release_drafts/TWO_CORE_DESIGN.md 3.4): while core 1 plays a part (bd_two_now), each part has its own core and its number
 * no longer depends on the other part: notes(part) = floor((limit - global - this part's stages) / this part's cost) (the hand-over BUDGET_HO is not charged). The globals are counted on BOTH cores:
 * core 0 runs them after it has waited for core 1's part (fx.c mix_block: post, part 1, wait, gather, sends, master), so they are on core 1's path too. The moment core 1
 * pauses or stops, the one-core numbers (bnotes1, always worked out) are in force again (voice.c trk_nvoice reads them while bd_one_now is set by the runner, which fades
 * the notes above them at once: twocore_run.c).
 * The one-core rule: one core runs everything. Nothing here runs per sample: flash code, called when a setting changes
 * (budget_poll, once a UI frame) and by the tests; the note-on path (voice.c trk_nvoice) reads the numbers it left in bnotes[].
 *
 * The cost table is ONE table, in host instructions a sample (the load bench's scale, tests/cpu_bench.c: 3281.25 = 100 % of a half); BD_U turns them into 1/100 % and
 * applies BUDGET_MARGIN. Measured on the 1.1 sources:
 *   (cal)    tests/poly_calib.c: the cost of ONE MORE note (5 notes less 1 note, over 4), every factory sound of the engine cleaned of TWIN / SUB / matrix, the dearest one;
 *            the filter and TWIN rows are the dearest paired difference (the same sound with and without). The part's own work that runs once while it sounds is BD_PART_ON
 *            (not every voice pays it);
 *   (bench)  tests/cpu_bench.c on the same sources (inserts, SAT, EQ, DUCK, the buses, the master stages);
 *   (lin)    measured on Linux with valgrind in the bench's way (a slot, an LFO, the arp): only the ratios were used;
 *   (old)    the VOICE CAP's figures (voice.c VC_MORPH, VC_FADE).
 * The unit: the one-core bench read 0.90 .. 1.08 x the same host model for every engine's voice rows (release_drafts/bench_results/
 * bench_B2_run1_core1off_2026-10-18.csv). The two-core runner's deadline (twocore_run.c tcr_deadline: part_fixed, part_cost, global_cost, i.e. BD_U with the margin) reads neither BUDGET_LIMIT
 * nor BUDGET_MARGIN (tests/deadline_test.c); it reads the _dl figures (BD_UDL, BUDGET_DL_MARGIN 1.15) and its wait limit is at true cost (budget.h). BUDGET_MARGIN 1.00: the caps charge the measured
 * cost; BUDGET_LIMIT is set so that model + BUDGET_PEAK (the allowance for the real per-second peak over the model, from the unit's own per-second peaks of the 16 factory multis) fits core 0 and core 1 (budget.h).
 * A part's MORPH ends are charged as they SOUND (bd_end: morph_apply on the live values), not as stored, so an edit after a load (TWIN OFF, 24 -> 12 dB) is not charged at both ends;
 * every factory patch and multi as loaded gives the same items as the stored values would (tests/budget_test.c).
 * SAT is charged like the filters and the TWIN, from its played value at the morph's ends (live on, or on at either end as it sounds), not from the live value only;
 * the cap may differ for a patch whose SAT is on at End B only (tests/budget_test.c).
 * WHAT THE TABLE DOES NOT CONTAIN, from the host (docs/BUDGET_HONEST.md has the evidence and the list of what only the unit can confirm; tests/budget_cal_probe.c and
 * an A/B of each commit against its parent, the same scene timed in both trees, as ratios to SAT and a three-band EQ):
 *   - rows that predate later DSP commits (COST-CAL is older): the SVF's precision below 100 Hz (85fb25d: about +5 instructions a sample and filter stage, BD_F12 / BD_F24 hold 89 / 123 for the COST-CAL filter),
 *     the master's soft knee (1eef615: +4 a sample, in BD_IDLE's world), the delay loop's low cut (67c2829) and HALL / PLATE's pre-delay (4ff3788): both below the probe's resolution (under 8 a sample).
 *     NOT folded into the table: the PEAK allowance below was fitted (30 + 0.74 x the model, bb730b0) on firmware that HAS these commits, so adding them would count them twice and take notes away
 *     that the sweep says are safe. They go in only together with a re-fit of BUDGET_PEAK on the unit (K9);
 *   - the blend of a moving fader is charged BD_MORPH a VOICE (16); it is a cost of the PART (morph_begin once a block), 15 .. 25 instructions a sample on the host for every factory morph, and ~70 us a block on the unit
 *     (BIG STAB, 6b6678f), which the host's ratio does not reach (x17). The sweep's fit covers it; the shape (per voice, not per part) is wrong for a part with few or many voices;
 *   - FELUCCA_MOVECOST: see bd_where. A parked fader is not "at rest" unless it is at an end.
 * The host figures are LOWER BOUNDS (the ratio method gives the unit's blend a seventeenth, fm6_xblock a fifth to a tenth): claim no free headroom from them. */

#include "budget.h"

#define BD_UM(i, m) ((((uint32_t)(i)) * 64u * (m) + 2099u) / 2100u)   /* host instructions a sample -> 1/100 % (3281.25 = 100 %), margin m (percent) applied, rounded up */
#define BD_U(i) BD_UM(i, BUDGET_MARGIN)                 /* the NOTES caps (margin 1.00) */
#define BD_UDL(i) BD_UM(i, BUDGET_DL_MARGIN)            /* the two-core runner's deadline and wait limit (1.15) */

/* ----------------------------------------------------------------- the table (host instructions a sample) --- */
/* one more note of an engine with the multimode filter bypassed (cal); the filter (MULTI) is added by the slope the part really has. BD_F12 holds the chain path too: with
 * CHAIN_ALL every note whose filter 1 runs goes through the voice chain (voice_chain.c), and the calibration measured them together */
#define BD_F12 89u              /* MULTI 12 dB a note, the chain path included (cal: the dearest paired difference, all engines 83 .. 89) */
#define BD_F24 123u             /* .. 24 dB (cal: 115 .. 123) */
#define BD_FACID 135u           /* .. WAVE ACID / ACSQ's diode ladder (voice.c acid_lad) in its place: its loop is 171 instructions a sample in the unit's build against filter 1's
                                 * 24 dB loop's ~168, charged as the 24 dB slope + 10 % (the block's coefficients, ACSQ's square); not on the unit's counter yet (K9) */
/* COST-CAL (bench_runs/cost_merged/cost_fit/report.txt, 625 + 124 runs on the unit's own counter): per engine the DEARER of the one-core row and the two-core
 * critical-path row, rounded up (the model charges one row on both paths; only WAVE differs by more than 3 %: 93 one core, 119 on the critical path) */
static const struct { const engine_t *e; uint16_t c; } BD_ENG[] = {   /* (cal) */
    {&ENG_ANALOG, 115}, {&ENG_FM6, 152},
    {&ENG_WHEEL, 154}, {&ENG_PHYS, 330}, {&ENG_NOISE, 87}, {&ENG_WAVE, 119}, {&ENG_GROUND, 120}, {&ENG_ATMOS, 120},   /* (GROUND, b22: not on the unit's counter yet. 145 instructions a sample in the unit's build, 0.64 x ANALOG and 0.25 x PHYS on the host: 75 .. 110 by either; charged above that) */
};
/* PHYS by MODEL (b27; 406 for all but STRING, 300, before). Measured on the unit, 2026-12-24: the load over 2 to 5 notes on both parts, the notes struck again twice a second. One more note on both parts costs
 * MODAL 9.5 % of a half with a 24 dB filter and a TWIN (10 with LFO 1 on the pitch, which has every mode worked out anew in every block), STRING 7.7 with a 12 dB filter, SYMP 8 .. 11; with the render switched off
 * the same MODAL sound costs 4. So 5.5 .. 6 % are MODAL's own, STRING's about the same, SYMP's 9: 197, 187 and 295 of the units here, 5 to 12 % on top. MEMB has fewer modes than MODAL and the same code */
static const uint16_t BD_PHYS[PM_COUNT] = {[PM_MODAL] = 210, [PM_STRING] = 210, [PM_MEMB] = 210, [PM_SYMP] = 330};
#define BD_ENG_DEF 200u         /* an engine not in the table: above the dearest of the normal ones */
#define BD_PART_ON 64u          /* the part's own work while it sounds, once whatever the number of notes (cal: the first note's extra over the next ones, 39 .. 64) */
#define BD_MORPH 16u            /* the MORPH a voice */
/* TIDE's audio DSP (audit A01), ESTIMATES until the unit gives the numbers (jam_dev.py measure: docs/TESTING.md; tests/tide_cost_probe.c prints the basis). Host instructions a sample, charged while
 * the part has a MORPH (the same condition as BD_MORPH: a crossing or a GLIDE can run on it any time, in the middle of a full chord, which is when a late job costs a silent block). Basis: the host's
 * time ratios against two stages whose cost the budget has from the unit (SAT 28.3, EQ x3 83.6; the two agree within 4 .. 29 %), times a safety factor of 1.5, rounded up. Measured on the host:
 * the spectral valley (morph_valley, two one-poles with 64 bit multiplies, the power meters, the make-up) 27 a sample, 43 with SPREAD's second buffer; the wash (noise, three one-poles, the power
 * meters) 37 .. 39 on top of it or alone (GLIDE's breath); morph_xcut 0.45 a voice; fm6_xblock 4.7 a note on the bridge. */
#define BD_TIDE_VALLEY 66u      /* the valley after the part's voices (the part, once; SPREAD's second buffer included): 43 x 1.5 */
#define BD_TIDE_WASH 60u        /* the wash, only while WASH is not OFF (the default is OFF): 39 x 1.5 */
#define BD_TIDE_DIP 1u          /* the filter dip, a voice: 0.45 x 1.5 */
#define BD_TIDE_FM6_IDLE 7u     /* .. the same part while no crossing runs (fm6_xt[].on 0): the bridge's state only */
#define BD_TIDE_WASH_REST 6u    /* the wash's power meter with WASH on and nothing moving - it runs on every block of a part with WASH on (morph_xfer.c morph_wash: the sum of squares before the "move" test): host 2 instructions a sample
                                 * (tests/budget_cal_probe.c (c)), charged 3 times that */
#define BD_TIDE_FM6 76u         /* FM6's bridge, a voice: during a crossing both sounds' operators run (unit, 9178086 probe: part 1's voice stage +35..45 % with the bridge on); half an FM6 voice */
#define BD_FADE 66u             /* .. an engine choice cross-faded, both shapes made */
/* the part's own stages */
static const uint8_t BD_INS[] = {0, 69, 65, 65, 70, 52, 68, 62, 65, 75, 88};   /* COST-CAL (rounded up; HARD CLIP .. VINYL slope -2 a voice: the mean over the key counts),  P_ITYPE order (N_ITYPE): OFF SOFT CLIP, HARD CLIP, FOLD, FUZZ, BIT CRUSHER, PHASER, FLANGER, CHORUS TAPE VINYL */
#define BD_INS_MAX 88u          /* a type out of the table: the dearest */
#define BD_SAT 29u              /* COST-CAL: SAT 64 a part 28.3 (OK) */
#define BD_EQ_BASE 11u          /* COST-CAL: EQ 1, 2, 3 bands measured 35.2, 61.9, 83.6 (GOOD): this + n x BD_EQ_BAND = 36, 61, 86 */
#define BD_EQ_BAND 25u          /* .. a band whose gain is not 0 (a flat band is not run) */
#define BD_DUCK 31u             /* COST-CAL: DUCK a part 30.5 (OK) */
#define BD_FAR 25u              /* DISTANCE up, a part (fx_room.c room_far; b22, not on the unit's counter yet): the host's 14 a sample in DUEL, 25 in STEREO */
#define BD_KTRK 1u              /* KEY TRK with the filter on: uf_test.c "under 1 instruction a sample" */
#define BD_MX_SLOT 8u           /* a matrix slot with SRC, DST and AMT set (lin: 7 a slot, 4 voices; the voice share is in the margin) */
#define BD_LFO 5u               /* an LFO that a slot reads (lin: under 5; LFO 1 / LFO 2) */
#define BD_ARP 18u              /* the arp's own step work a part (bench scene fixed, STEREO / DUEL: 36 for two parts) */
/* the mix with nothing playing, by MODE [0 STEREO and LAYER, 1 DUEL]: BD_IDLE is the mix with SENDS OFF (bench idle 455 less bench bus/STEREO/nothing_fed 221;
 * DUEL: CPU_PLAN section 1, 21.7 % less the bench's 492), then the buses (bench bus/<MODE>/<row>: the whole bus section against SENDS OFF with only that effect fed;
 * the delay and the reverb run whenever SENDS is ON, the chorus only while some part sends to it) */
/* (measured on the 1.1 sources, tests/cpu_bench.c and tests/poly_calib.c: idle with the power-on sends 501 STEREO, 745 DUEL, less the bus row) */
static const uint16_t BD_IDLE[2] = {317, 319};                                 /* COST-CAL (OK: one run spreads 21 %), rounded up */
static const uint16_t BD_BUS[2] = {238, 496};                                   /* nothing fed, HALL + DIGITAL (the power-on) */
static const uint16_t BD_CHO[2] = {305, 553};                                   /* + the chorus fed */
static const uint16_t BD_DLY[2][4] = {{295, 320, 365, 413}, {539, 537, 673, 712}};   /* DIGITAL PING-PONG RANDOM OCT UP, fed */
static const uint16_t BD_REV[2][6] = {{295, 272, 295, 289, 299, 312}, {535, 516, 535, 590, 555, 565}};   /* ROOM SPRING HALL SHIM(UP) RESO PLATE, fed */
static const uint16_t BD_SHD[2] = {386, 752};                                   /* SHIM PITCH DOWN */
static const uint16_t BD_SHM[2] = {390, 758};                                   /* SHIM PITCH UP + MOD 50 */
#define BD_SHDM 387u            /* SHIM PITCH DOWN + MOD 50, STEREO / LAYER (measured 386.8, GOOD; the DUEL row was not measured: its two extras are added) */
#define BD_REV_BYP 121u         /* the bus section (STEREO / LAYER) with the REVERB BYPASS on: HALL fed 294.9 less the 173.9 the bypass saved (DUEL not measured) */
#define BD_COMP 54u             /* bench master/COMP, WIDTH, BASSMONO (none runs in DUEL) */
#define BD_WIDTH 39u
#define BD_BMONO 38u
static const uint8_t BD_KDUCK[2] = {60, 84};                                    /* KICK DUCK while it ducks (fx_room.c; b22, not on the unit's counter yet): the host's 59 a sample in STEREO, 83 in DUEL. Charged
                                                                                 * from the first kick after the power-on: a player without one keeps his notes. ECHO TO ROOM is just under 1 % of a block (17 a sample in STEREO, 32 in DUEL): not charged */

/* ----------------------------------------------------------------- the parts --- */
typedef struct {                /* per-part CPU budget breakdown: engine + filter slope + morph extras; insert + sat + EQ + misc (ducker, keys, matrix, LFOs); base work; optional TIDE DSP; polyphony cap; mute flag */
    uint32_t eng, filt, ext;    /* a voice: the engine, the multimode filter's slope, the morph's extras */
    uint32_t ins, sat, eq, misc;/* fixed: INSERT, SAT, EQ, the rest (ducker, KEY TRK, matrix, LFOs, arp) */
    uint32_t base;              /* fixed: the part's own work while it sounds (BD_PART_ON; no ablation removes it) */
    uint32_t tide, tide_v;      /* what TIDE's DSP adds (A01; already inside misc and ext): fixed (valley, wash), and a voice (dip, FM6's bridge); the tests read them */
    uint32_t cap;               /* the most notes it can have: NOTES_MAX, the pool, the engine's own limit */
    uint32_t on;                /* sounds at all (not muted) */
} bd_part_t;
typedef struct { uint32_t idle, fx; bd_part_t p[2]; } bd_t;   /* the global items too */
#define BD_N 2u                  /* the parts the budget covers (the two shown ones; a test rig may have more live tracks) */
_Static_assert(NLIVE >= BD_N, "budget.c: two parts");
_Static_assert(BUDGET_LIMIT + BUDGET_PEAK == 90u, "budget.c: the limit and the peak allowance make 90 %");
#include "budget_feat.h"        /* the new features' items: TWIN FILTER, SUB, CYCLE (budget_feat.c) */

static uint32_t bd_slope(const engine_t *e, const int16_t *p)  /* filter 1, the multimode filter, on every engine: 0 bypassed or none, 1 12 dB, 2 24 dB, 3 ACID's diode ladder */
{
    uint32_t i, mc = e == &ENG_ANALOG && p[P_E0] >= (int16_t)ACID_WAVE;   /* (ACID's ladder runs at the open end too) */
    for (i = 0; i < NMSLOT; i++)
        mc |= p[MSLOT_ID(i)] && p[MSLOT_ID(i) + 1] == MD_CUT && p[MSLOT_ID(i) + 2];
    if (!e->ufilt || (p[P_FREEA] >= (int16_t)UF_STEPS && p[P_FREEC] <= 0 && !p[P_KTRK] &&   /* (as voice.c's real bypass, the effective cut at the open end: */
                      !p[P_LD_FLT] && !p[P_E2FLT] && !p[P_ED_FLT] && !p[P_L2FLT] && !mc && e != &ENG_NOISE))   /* no depth or route that moves the cut; NOISE's DRFT moves it) */
        return 0;
    return e == &ENG_ANALOG && p[P_E0] >= (int16_t)ACID_WAVE ? 3u : p[P_FREED] == 2 ? 2u : 1u;
}
/* end e (0 = A, 1 = B) of the part's MORPH as it SOUNDS: morph.c morph_apply on a copy of the live values with the fader at that end
 * and no ramp (= morph_effective_x). A continuous value is live + (end - Original); a choice the player changed (live != Original, not pinned at End B) stays the player's and is never
 * faded; a value End B holds by hand (pinned) is End B's. Not the ends' STORED values (morph_cur): a loaded patch edited to TWIN OFF / 12 dB would
 * still be charged its Original's TWIN and 24 dB at both ends, which can never sound. q: EXT_P_LEN values */
/* the FM6 bridge's charge (the notes thin while a crossing runs): from the moment the part's fader moves with a plan that will bridge
 * (mxs need XN_FM), held ~1 s after it stops, so the NOTES number is down before the fader reaches the bridge (budget_poll runs once a frame) */
static uint8_t bd_mv[NLIVE], bd_mvf[NLIVE];
static uint16_t bd_mvc[NLIVE];
/* where the part's transition is, as FELUCCA_MOVECOST charges it. "At rest" is NOT "the fader is still": a fader parked inside the arc (5 % .. 95 %, XW0 .. XW1) still runs the
 * valley (x->d) and the wash's noise (morph_wash: move), and a fader parked anywhere between its ends still makes both shapes of a cross-faded choice (morph_apply: xf.on while 0 < we < 1). So:
 *   moving  bd_mv (the fader stepped, a GLIDE runs), or the transition's place trails the fader (tp != the fader's weight: a hand or MIDI jump, the 1.1 s of morph_xstep)
 *   mid     the fader's weight is strictly between the ends (or moving): the engine cross-fade BD_FADE is charged
 *   arc     the plan has a transition (mxs need) and the fader's weight or the transition's place is inside the arc (or moving): the valley, the wash and the INSERT dip are charged
 * Read from the plan and the fader (not from mxs d, which morph_xrest clears), so a part that is silent now is charged for the notes it will play. Without FELUCCA_MOVECOST: both always */
static void bd_where(uint32_t pi, uint32_t *mid, uint32_t *arc)
{
    const mxs_t *x = &mxs[pi % NLIVE];
    uint32_t w = (uint32_t)morph_wb(mph[pi % NSHOWN].fader), tp = x->tp, mv = bd_mv[pi % NLIVE] || tp != w;
    *mid = !FELUCCA_MOVECOST || mv || (w > 0u && w < 32768u);
    *arc = !FELUCCA_MOVECOST || mv || (x->planned && x->need && ((w > XW0 && w < XW1) || (tp > XW0 && tp < XW1)));
}
static void bd_end(const track_t *t, const morph_part_t *mp, uint32_t e, int16_t *q)
{
    mxf_t xf;
    memcpy(q, t->p, EXT_P_LEN * sizeof q[0]);
    xf.on = 0;
    morph_apply(mp, q, e ? 32768 : 0, 0, &xf);          /* (at the ends nothing is cross-faded: xf is never written) */
}

#include "budget_feat.c"
static void bd_part(const track_t *t, bd_part_t *r)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];   /* (the sound's engine: a switch fades first, eng_req leads) */
    const int16_t *p = t->p;
    uint32_t i, sl, bands, pi = (uint32_t)(t - trk), by = pi < 2u ? byp_m[pi] : 0u;   /* by: the BYPASS switches of the part (SAT, INSERT and EQ bypassed measured as not running) */
    uint32_t phys;                                      /* PHYS: the price of its MODEL, the dearer of the morph's two ends: BD_PHYS */
    uint32_t tide = 0, tide_v = 0;                      /* TIDE's DSP items of the part (BD_TIDE_*) */
    uint32_t sat = p[P_DIST] != 0;                      /* SAT on in the live values or at either morph end as it sounds */
    bd_tw_t w = {0, 0, 0, 0, 0, 0, 0, 0, 0};            /* the TWIN FILTER of the morph's two ends as they sound (budget_feat.c adds the live one) */
    memset(r, 0, sizeof *r);
    r->cap = vc_eng_cap(e, p);                          /* (PHYS: by its MODEL, the fewer of the morph's two ends below) */
    r->cap = r->cap < NOTES_MAX ? r->cap : NOTES_MAX;
    r->cap = r->cap < NVOICE ? r->cap : NVOICE;
    if (p[P_MUTE])
        return;                                         /* a muted part costs nothing */
    r->on = 1;
    phys = BD_PHYS[(uint32_t)p[P_E0] % PM_COUNT];
    r->eng = BD_ENG_DEF;
    for (i = 0; i < NELEM(BD_ENG); i++)
        if (BD_ENG[i].e == e)
            r->eng = BD_ENG[i].c;
    sl = bd_slope(e, p);
    if (pi < NSHOWN && (mph[pi].nid || mph[pi].fnid) && !morph_stale(t, &mph[pi])) {   /* the MORPH on this part: each end as morph.c morph_apply plays it */
        const morph_part_t *mp = &mph[pi];
        int16_t q[EXT_P_LEN], d0 = 0, c0[8] = {0}, m0 = 0, w0 = 0;   /* (one end at a time: End A's slope, SLOPE and engine choices are kept for the comparison with End B; m0, w0: its filter MODE and TWIN TYPE) */
        uint32_t s0 = 0, s1, fade = 0, k, mid = 1, arc = 1;   /* (mid, arc: bd_where; charged when the build has no MOVECOST) */
        for (k = 0; k < 2u; k++) {
            const int16_t *v = q;
            if (!k && !memcmp(morph_cur(mp, 0), mp->base, P_COUNT) && !memcmp(morph_curx(mp, 0), mp->base + XW_BASE, NX))
                v = p;                                  /* End A is the Original (every load; a ROLL of B only): at the A end morph_apply gives the live values back (each kind at w 0 with A = the
                                                         * Original; only its range clamp could differ, for a live value already out of range). One blend less: tcr_deadline runs this at block 0 */
            else
                bd_end(t, mp, k, q);
            s1 = bd_slope(e, v);
            if (e == &ENG_PHYS) {
                r->cap = phys_cap(v) < r->cap ? phys_cap(v) : r->cap;
                phys = BD_PHYS[(uint32_t)v[P_E0] % PM_COUNT] > phys ? BD_PHYS[(uint32_t)v[P_E0] % PM_COUNT] : phys;
            }
            sat |= v[P_DIST] != 0;                      /* (SAT is charged from the played ends like the filters and the TWIN) */
            if (v != p)
                bd_tw_of(&w, e, v);                     /* (the live TWIN: bd_feat) */
            if (!k) {
                s0 = s1, d0 = v[P_FREED], m0 = v[P_FREEC], w0 = v[P_TWTYPE];
                memcpy(c0, &v[P_E0], sizeof c0);
                continue;
            }
            for (i = 0; i < mp->nid; i++)
                if ((mp->ent[i].kind & 0x7Fu) == MK_FADE && mp->ent[i].id >= P_E0 && mp->ent[i].id < P_E0 + 8u && q[mp->ent[i].id] != c0[mp->ent[i].id - P_E0])
                    fade = 1;                           /* an engine choice cross-faded between the ends as they sound: both shapes (a choice the player changed is his at both ends: none) */
        }
        sl = s0 > sl ? s0 : sl;
        sl = s1 > sl ? s1 : sl;
        if (s0 && s1 && d0 != q[P_FREED])
            sl = 2;                                     /* (the slopes cross-fade: both stages run) */
        bd_where(pi, &mid, &arc);
        r->ext += (fade && mid ? BD_FADE : 0u) + BD_MORPH;
        /* TIDE's valley (morph_xfer.c morph_xstep: x->d, x->bv) runs only where the voices' own filter cannot carry the dip: the filter is not a low-pass that runs (x->lp, x->vf: here sl, as the plan reads it),
         * or a value of the filters themselves differs between the ends (SLOPE, MODE, filter 2's TYPE: XN_FILT). The dip in the voices' filter (morph_xcut) is BD_TIDE_DIP a voice. The wash runs whenever WASH is on */
        tide_v = BD_TIDE_DIP + (e == &ENG_FM6 ? (pi < NLIVE && (fm6_xt[pi].on || (bd_mv[pi] && (mxs[pi].need & XN_FM))) ? BD_TIDE_FM6 : BD_TIDE_FM6_IDLE) : 0u);   /* (the notes thin only while a crossing runs) */
        tide = arc ? ((p[P_FREEC] <= 32 && e->ufilt && sl) && s1 == s0 && d0 == q[P_FREED] && m0 == q[P_FREEC] && w0 == q[P_TWTYPE] ? 0u : BD_TIDE_VALLEY) + (morph_wlvl ? BD_TIDE_WASH : 0u)
                   : (morph_wlvl ? BD_TIDE_WASH_REST : 0u);   /* (the part's fixed cost below; at rest only the wash's meter runs: bd_where) */
        r->ext += tide_v;
    }
    if (e == &ENG_PHYS)
        r->eng = phys;
    r->filt = sl == 3u ? BD_FACID : sl == 2u ? BD_F24 : sl ? BD_F12 : 0;
    if (mods_off & MODS_PFX)                            /* (GLO > MODULES, PART FX OFF: the part's DIST, INSERT, EQ and DUCK are skipped, fx.c: they cost nothing) */
        by |= BY_INS | BY_SAT | BY_EQ;
    i = (uint32_t)p[P_ITYPE];
    r->ins = i == 0 || (by & BY_INS) ? 0 : i < NELEM(BD_INS) ? BD_INS[i] : BD_INS_MAX;
    r->sat = sat && !(by & BY_SAT) ? BD_SAT : 0;
    bands = (p[P_EQLG] != 0) + (p[P_EQMG] != 0) + (p[P_EQHG] != 0);
    r->eq = bands && !(by & BY_EQ) ? BD_EQ_BASE + bands * BD_EQ_BAND : 0;
    r->misc = p[P_DKDEP] > 0 && !(mods_off & MODS_PFX) ? BD_DUCK : 0;
    r->misc += p[XW_BASE + X_FAR] > 0 ? BD_FAR : 0;
    r->misc += arp_mode(t) ? BD_ARP : 0;                /* (the arp as it plays now: MODULES' ARP OFF costs nothing) */
    r->base = BD_PART_ON;
    r->misc += tide;
    r->tide = tide, r->tide_v = tide_v;
    bd_feat(t, r, &w);                                  /* TWIN FILTER, SUB, CYCLE, the matrix slots, LFOs, KEY TRK: live, and the morph ends' from above (budget_feat.c) */
}

static uint32_t part_cost(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.eng + r.filt + r.ext);
}
static uint32_t part_fixed(const track_t *t)
{
    bd_part_t r;
    bd_part(t, &r);
    return BD_U(r.ins + r.sat + r.eq + r.misc + r.base);
}
static void part_dl(const track_t *t, uint32_t *fixed, uint32_t *voice)   /* the deadline's figures, BUDGET_DL_MARGIN (= part_fixed / part_cost with the 1.15 margin);
                                                         * both from ONE bd_part (it blends each morph end once: tcr_deadline asks it for both parts at every half's block 0) */
{
    bd_part_t r;
    bd_part(t, &r);
    *fixed = BD_UDL(r.ins + r.sat + r.eq + r.misc + r.base);
    *voice = BD_UDL(r.eng + r.filt + r.ext);
}

/* ----------------------------------------------------------------- the globals --- */
static void bd_global(uint32_t *idle, uint32_t *fx)     /* host instructions a sample: the idle mix, and what the sends and the master stages add */
{
    uint32_t m = duell_mode_req == DM_SPLIT, dm = (uint32_t)song.g[G_DMODE], rt = (uint32_t)song.g[G_RTYPE], p, cho = 0, mod;
    int32_t t = 0;
    *idle = BD_IDLE[m];
    for (p = 0; p < BD_N; p++)
        cho |= !trk[p].p[P_MUTE] && trk[p].p[P_CHOR] != 0;
    if (!(mods_off & MODS_SENDS)) {                     /* (SENDS OFF: the buses do not run) */
        dm = dm < 4u ? dm : 0u;                         /* (a value past OCT UP plays as DIGITAL, fx.c) */
        rt = rt < 6u ? rt : 2u;
        mod = (uint32_t)clamp(song.g[G_SHMOD], 0, 100);
        t = (int32_t)BD_BUS[m] + ((int32_t)BD_DLY[m][dm] - (int32_t)BD_BUS[m]);
        if (!m && (byp_sh & BYS_REV))                   /* the REVERB BYPASS skips the reverb (measured -173.9 of 294.9, STEREO / LAYER): the bus section is the rest; the chorus and delay BYPASS saved nothing (+16, +26) and stay charged. DUEL: not measured, charged in full */
            t += (int32_t)BD_REV_BYP - (int32_t)BD_BUS[m];
        else if (rt == 3u && song.g[G_SHPITCH] == SHP_DOWN && mod && !m)
            t += (int32_t)BD_SHDM - (int32_t)BD_BUS[m];   /* (SHIM DOWN + MOD measured) */
        else if (rt == 3u && song.g[G_SHPITCH] == SHP_DOWN)
            t += (int32_t)BD_SHD[m] - (int32_t)BD_BUS[m] + (mod ? (int32_t)BD_SHM[m] - (int32_t)BD_REV[m][3] : 0);
        else if (rt == 3u && mod)
            t += (int32_t)BD_SHM[m] - (int32_t)BD_BUS[m];
        else
            t += (int32_t)BD_REV[m][rt] - (int32_t)BD_BUS[m];
        t += cho ? (int32_t)BD_CHO[m] - (int32_t)BD_BUS[m] : 0;
        t += kd_sel && kd_seen ? (int32_t)BD_KDUCK[m] : 0;
    }
    if (!m) {                                           /* the master stages (none runs in DUEL) */
        t += (cmp_cfg & 0xF00u) && !(byp_sh & BYS_CMP) ? (int32_t)BD_COMP : 0;   /* (the master and compressor BYPASS measured as skipping all three, -146) */
        t += wd_sel != 100u && !(byp_sh & BYS_MST) ? (int32_t)BD_WIDTH : 0;
        t += bm_sel && !(byp_sh & BYS_MST) ? (int32_t)BD_BMONO : 0;
    }
#if DUELL_VELO
    t += sense_running() ? 57 : 0;                      /* KEY SENSE (after Velo's method; est.: the key scan is not in the meter's average): a fixed core-0 load of 2 % after the margin, 57 host instructions a sample, not measured */
#endif
    *fx = (uint32_t)t;
}
static uint32_t global_cost(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_U(i + f);
}
static uint32_t global_cost_dl(void)
{
    uint32_t i, f;
    bd_global(&i, &f);
    return BD_UDL(i + f);
}

/* ----------------------------------------------------------------- the pair --- */
static void bd_build(bd_t *b)
{
    uint32_t p;
    bd_global(&b->idle, &b->fx);
    for (p = 0; p < BD_N; p++)
        bd_part(&trk[p], &b->p[p]);
}
static uint32_t bd_worst(const uint32_t *c, const uint32_t *n)   /* both parts' notes (each part has its own NVOICE voices, no shared pool) */
{
    return n[0] * c[0] + n[1] * c[1];
}
/* The numbers of both parts. A part's number is the most notes it can play while the other part plays the same number (or its own limit, when that is
 * lower): the worst case of that pair, whatever way the shared pool is split, stays under the limit. So a pair (a, b) from here always fits: with a >= b,
 * the pair (a, min(a, cap of the other)) is the one a was checked with and b is not above it. Each number depends on the settings only (never on what
 * plays, on the order of the calls or on the other number), and switching an item on in a part can only lower the numbers: its stages and voices
 * make the pair dearer. Never below 1. */
static void budget_solve2(const bd_t *b, uint32_t *out, uint32_t two)
{
    uint32_t c[2], fx[2], g = BD_U(b->idle + b->fx), lim = BUDGET_LIMIT * 100u, p;
    for (p = 0; p < 2u; p++) {
        const bd_part_t *r = &b->p[p];
        c[p] = r->on ? BD_U(r->eng + r->filt + r->ext) : 0;
        fx[p] = r->on ? BD_U(r->ins + r->sat + r->eq + r->misc + r->base) : 0;
    }
    if (two) {                                          /* the two-core rule: each part on its own core, the globals on both paths (the hand-over BUDGET_HO is not charged:
                                                         * COST-CAL's estimate of it is -28, nothing) */
        for (p = 0; p < 2u; p++) {
            uint32_t k;
            for (k = b->p[p].cap; k > 1u; k--)
                if (g + fx[p] + k * c[p] <= lim)
                    break;
            out[p] = k;
        }
        return;
    }
    for (p = 0; p < 2u; p++) {
        uint32_t n[2], k;
        for (k = b->p[p].cap; k > 1u; k--) {            /* (the most that fits: a pair with more notes costs more) */
            n[p] = k;
            n[!p] = k < b->p[!p].cap ? k : b->p[!p].cap;
            if (g + fx[0] + fx[1] + bd_worst(c, n) <= lim)
                break;
        }
        out[p] = k;
    }
}
static void budget_solve(const bd_t *b, uint32_t *out) { budget_solve2(b, out, bd_two_now()); }   /* the rule in force */

/* the two-core rule is in force: core 1 answered at power-on, has not failed, its jobs are not paused (a store read, write or erase parks nothing: twocore.c tc_store_wait; only the update's flash park, tc.park, makes the runner trim to the one-core numbers) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static uint32_t bd_two_now(void)
{
#if DUELL_TWOCORE
    return tc.up && !tc.failed && !tcr.paused TCR_AND_NOT_NOCORE1;   /* (the bench word `core1 off`; the macro is empty outside the bench) */
#else
    return 0;
#endif
}

static uint32_t part_notes(int part)
{
    bd_t b;
    uint32_t n[2];
    if (part < 0 || part >= (int)BD_N)
        return 0;
    bd_build(&b);
    budget_solve(&b, n);
    return n[part];
}
static uint8_t part_notes_shown(int part)
{
    return (uint8_t)part_notes(part);
}

/* what limits part p: the item whose removal gives it the most notes (ties: the dearer item) */
static uint8_t part_notes_reason(int part)
{
    bd_t b, q;
    uint32_t n[2], m[2], k, best = 0, gain = 0, bcost = 0, o = part == 0;
    static const uint8_t WHY[7] = {NR_FILTER, NR_INSERT, NR_SAT, NR_EQ, NR_FX, NR_OTHER, NR_MISC};
    if (part < 0 || part >= (int)BD_N)
        return NR_NONE;
    bd_build(&b);
    budget_solve(&b, n);
    for (k = 0; k < 7u; k++) {
        uint32_t cost = 0;
        q = b;
        switch (k) {
        case 0: cost = q.p[part].filt > BD_F12 && q.p[part].filt != BD_FACID ? q.p[part].filt - BD_F12 : 0, q.p[part].filt = cost ? BD_F12 : q.p[part].filt; break;   /* (the 24 dB slope: down to 12 dB; ACID's ladder has none) */
        case 1: cost = q.p[part].ins, q.p[part].ins = 0; break;
        case 2: cost = q.p[part].sat, q.p[part].sat = 0; break;
        case 3: cost = q.p[part].eq, q.p[part].eq = 0; break;
        case 4: cost = q.fx, q.fx = 0; break;
        case 5: cost = q.p[o].eng + q.p[o].filt + q.p[o].ext, q.p[o].eng = q.p[o].filt = q.p[o].ext = 0; break;
        default: cost = q.p[part].misc + q.p[part].ext, q.p[part].misc = q.p[part].ext = 0; break;
        }
        if (!cost)
            continue;
        budget_solve(&q, m);
        if (m[part] > n[part] && (m[part] - n[part] > gain || (m[part] - n[part] == gain && cost > bcost))) {
            gain = m[part] - n[part];
            bcost = cost;
            best = WHY[k];
        }
    }
    if (best)
        return (uint8_t)best;
    if (n[part] >= b.p[part].cap)                       /* it has all it can have: the pool, NOTES_MAX, or the engine's own limit */
        return b.p[part].cap < NOTES_MAX && b.p[part].cap < NVOICE ? NR_ENGINE : NR_NONE;
    return NR_ENGINE;                                   /* the engine's own voices are what is left */
}

/* the deadline's cost items for the audio side (budget.h): main loop only (from DUELL 1.2 by OSCILL/R, GPL-3.0) */
static void bd_dl_publish(void)
{
    bd_dl_t *d = &bd_dl_buf[bd_dl_i ^ 1u];
    part_dl(&trk[0], &d->c1f, &d->c1v);
    part_dl(&trk[1], &d->c2f, &d->c2v);
    d->g = global_cost_dl();
    d->ms = fm1_ms;
    RING_PUBLISH();                                     /* (the copy's stores before the byte: core.h's compiler barrier) */
    bd_dl_i = (uint8_t)(bd_dl_i ^ 1u);                  /* (one byte, written last: the audio interrupt reads either the previous whole copy or the new one) */
    bd_dl_ok = 1;
}

#if DUELL_TEST_MODE || DUELL_MEASURE
static uint8_t nc_force;                                /* the console's `ncap N`, MEASURE 3 N over USB (0: the model's numbers) */
#endif
static void budget_poll(void)                           /* main loop, every frame (main.c) */
{
    bd_t b;
    uint32_t n[2], p;
    bd_dl_publish();                                    /* (first, before the bench's way out below: the runner needs the items with the budget held open too) */
#if DUELL_BENCH
    if (bench_bopen) {                                 /* (bench builds: a cost row of src/bench.c holds the budget open: no numbers, every voice the
                                                        * VOICE CAP and the pool give, as the bench measures) */
        for (p = 0; p < BD_N; p++)
            bnotes[p] = bnotes1[p] = 0;
        return;
    }
#endif
    for (p = 0; p < NLIVE; p++) {                       /* (the fader moving: see bd_mv) */
        uint8_t f = (uint8_t)mph[p].fader;               /* (0 .. 127) */
        if (f != bd_mvf[p]) {                            /* (a step of the fader moving; a jump, as a load or the first poll, is not a move) */
            if ((f > bd_mvf[p] ? f - bd_mvf[p] : bd_mvf[p] - f) <= 12u)
                bd_mvc[p] = 60u;
            bd_mvf[p] = f;
        }
        else if (bd_mvc[p])
            bd_mvc[p]--;
        bd_mv[p] = bd_mvc[p] != 0 || morph_gliding;   /* (a running GLIDE waits at its ends: the number stays down for the whole glide) */
    }
    bd_build(&b);
    budget_solve2(&b, n, 0);
    for (p = 0; p < BD_N; p++)
        bnotes1[p] = (uint8_t)n[p];                     /* the one-core numbers, always (the runner falls back to them at once) */
    if (bd_two_now())
        budget_solve2(&b, n, 1);
    for (p = 0; p < BD_N; p++)
        bnotes[p] = (uint8_t)n[p];
#if DUELL_TEST_MODE || DUELL_MEASURE
    for (p = 0; p < BD_N && nc_force; p++)              /* (the console's `ncap N`: N notes a part whatever the model says, under the engine's own cap: how many the unit really plays) */
        bnotes[p] = bnotes1[p] = (uint8_t)(nc_force < b.p[p].cap ? nc_force : b.p[p].cap);
#endif
}
