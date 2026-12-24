/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The extension block (docs/design/CLOUD_FEAT_PLAN.md section 3, docs/design/EXTENSION_BLOCK_PLAN.md
 * section 2A): the names and sizes of the extension slots and their hooks.
 *
 * Included twice by core.h, on purpose: the first time (before the parameter ids) it gives the constants track_t needs; the second time
 * (after the types) it declares the hooks, which need track_t, voice_t and vmod_t. */
#ifndef DUELL_EXT_H_CONST
#define DUELL_EXT_H_CONST

/* --- extension slots: 15 stored values that have no old parameter id (EXTENSION_BLOCK_PLAN 2A) --------------------------------- */
#define NX 29                   /* slots in a part's value list: X0 .. X28 used (X15 .. X26 are the DEST cards and the LFO LEVELs, X27 the chord keys' STRUM, X28 DISTANCE) */
#define XW_BASE 128             /* wide id of slot 0: wide ids 0..126 are the core ids, 127 is reserved (the motion escape), 128.. the slots */
#define XWID(k) (XW_BASE + (k)) /* the wide id of slot k (X_ROUTE 128 .. X_LFO2LVL 154) */
#define EXT_P_LEN (XW_BASE + NX)    /* length of track_t.p[]: 157 (index 127 stays empty); P_COUNT stays 127, every store and format counts that */
#define XV(t, k) ((t)->p[XW_BASE + (k)])    /* extension value k of part t */
/* MX_AMT (also the direct depth cards ENV / LFO to PIT, FLT, SHP and TWIN ENV 2 / LFO 1 / LFO 2): a depth at the top of its knob is a true 100 %: +63 acts as 64 (the whole range, as the shifts take 64), so the +100 % shown is what happens.
 * Below 0 and at 0 nothing changes (-64 is already 100 %); +32 .. +63 grow by one step (63 -> 64 is +1.6 %, 32 -> 33 +3.1 %), +1 .. +31 are unchanged */
#define MX_AMT(a) ((a) > 0 ? (a) + (((a) + 32) >> 6) : (a))   /* (x 1.0156, rounded: 63 -> 64, 50 -> 51; one shift and one add) */
#define DEP_AMT(a) MX_AMT(a)                        /* the direct depth cards (voice.c, chain_f2.c): the same rule */

enum {                          /* slot numbers (the wide id is 128 + slot) */
    X_ROUTE,                    /* X0  128  TWIN ROUTE: SERIES, PARALLEL = 0..1 (SERIES) */
    X_LINK,                     /* X1  129  TWIN LINK: OFF, ON = 0..1 (ON) */
    X_KTRK2,                    /* X2  130  TWIN KEY TRK 2: -63..+63 (0) */
    X_ENV2,                     /* X3  131  TWIN ENV 2 (to CUTOFF 2): -64..+63 (0) */
    X_LFO1,                     /* X4  132  TWIN LFO 1 (to CUTOFF 2): -64..+63 (0) */
    X_LFO2,                     /* X5  133  TWIN LFO 2 (to CUTOFF 2): -64..+63 (0) */
    X_SUBLVL,                   /* X6  134  SUB LEVEL: 0..127 (0 = not run) */
    X_SUBOCT,                   /* X7  135  SUB OCTAVE: -2, -1, 0 stored 0..2 (-1) */
    X_SUBWAVE,                  /* X8  136  SUB WAVE: SINE, TRI, SQUARE, PULSE = 0..3 (SINE) */
    X_SPEC,                     /* X9  137  WAVE's SPECTRAL (b28; SUB HARMONICS before, never read): 0 OFF .. 24, stored as 0..127 */
    X_CYMODE,                   /* X10 138  CYCLE MODE: LOOP, ONCE = 0..1 */
    X_CYRISE,                   /* X11 139  CYCLE RISE: 0..127 */
    X_CYFALL,                   /* X12 140  CYCLE FALL: 0..127 */
    X_CYCURVE,                  /* X13 141  CYCLE CURVE: -64..+63 (0 = straight) */
    X_CYSYNC,                   /* X14 142  CYCLE SYNC: OFF, ON = 0..1 (OFF) */
    /* DEST pages: per-source depth cards that run through the matrix's smooth path (mod.c vr_t + VR[], the virtual routes), and the LFOs' LEVEL. All depths -64..+63 (0) */
    X_ESAT,                     /* X15 143  AMP ENV to SATURATION */
    X_E2BLD,                    /* X16 144  FILTER ENV to FILTER BLEND */
    X_E2DRV,                    /* X17 145  FILTER ENV to FILTER DRIVE */
    X_E2RES,                    /* X18 146  FILTER ENV to MULTI RES */
    X_CYCUT2,                   /* X19 147  CYCLE to TWIN CUTOFF */
    X_CYPAN,                    /* X20 148  CYCLE to PAN */
    X_CYPIT,                    /* X21 149  CYCLE to PITCH */
    X_L2RES2,                   /* X22 150  LFO 2 to TWIN RES */
    X_L2FMODE,                  /* X23 151  LFO 2 to MULTI MODE */
    X_L2BLD,                    /* X24 152  LFO 2 to FILTER BLEND */
    X_LFO1LVL,                  /* X25 153  LFO 1 LEVEL (its master depth): 0..127, default 127 = full depth */
    X_LFO2LVL,                  /* X26 154  LFO 2 LEVEL: 0..127, default 127 */
    /* X27: STRUM (item 144): the CHORD page's K3, the time between the tones of a chord one key (or one MIDI note) plays, low to high: 0 = OFF (all
     * tones at once, as before), 1..100 ms (seq.c strum_block). STORED WITH THE PATCH (no core id is free: P_COUNT is 127 and every store counts it; this slot is in every record,
     * multi, project and the editor protocol at its default 0). A save from a build that stored its KEY OFFSET here
     * plays that value as a STRUM time */
    X_STRUM,                    /* X27 155  STRUM: 0..100 ms (0 OFF) */
    /* X28: DISTANCE (b22): the FX page's K1, how far back the part stands: its dry sound goes down on cos (0 dB .. -24 dB at 127) while its sends stay (fx.c room_far). 0 = near, not run.
     * A record without it (every older one) reads 0. Morphs as the sends do, never rolled */
    X_FAR                       /* X28 156  DISTANCE: 0..127 */
};
_Static_assert(X_CYSYNC == 14 && X_LFO2LVL == 26 && X_STRUM == 27 && X_FAR == NX - 1 && XWID(X_ROUTE) == 128 && XWID(X_FAR) == 156, "ext slots: X0..X28 used (X28 DISTANCE), wide ids 128..156");

/* --- the matrix: new destinations 51..55 and source 15 (mod.c holds the lists and a _Static_assert ties them to these numbers; append-only) --------- */
#define EXT_MD_CUT2   51        /* destination CUTOFF 2 (per note) */
#define EXT_MD_RES2   52        /* destination RES 2 */
#define EXT_MD_DRIVE  53        /* destination DRIVE */
#define EXT_MD_BLEND  54        /* destination BLEND */
#define EXT_MD_SUBLVL 55        /* destination SUB LEVEL */
#define EXT_MS_CYCLE  15        /* source CYCLE (the CYCLE envelope) */
#endif /* DUELL_EXT_H_CONST */

/* --- hooks (declared here; cycle.c, chain_f2.c and chain_sub.c define them) -------------------------------------------- */
#if defined(DUELL_EXT_TYPES_DONE) && !defined(DUELL_EXT_H_HOOKS)
#define DUELL_EXT_H_HOOKS

/* --- the five ids of the TWIN FILTER (TWIN_FILTER_DESIGN_2 3.1) ---
 * The P_ enum (core.h) names them: P_TWTYPE 43, P_CUT2 106, P_RES2 25, P_DRV2 26, P_BLEND 101. */
_Static_assert(P_TWTYPE == 43 && P_CUT2 == 106 && P_RES2 == 25 && P_DRV2 == 26 && P_BLEND == 101, "ext.h: the five TWIN ids");
int32_t cycle_value(track_t *t, voice_t *v);   /* the CYCLE source for voice v (cycle.c) */
int twin_on(const track_t *t);                                   /* TWIN FILTER (job E, chain_f2.c) for the pages: TYPE is not OFF */
void twin_link_set(track_t *t, int on);                          /* LINK on / off, keeping the sound (CUTOFF 2 converted between OFFSET and CUTOFF with filter 1's knob) */
void twin_type_set(track_t *t, int type);                        /* TYPE (TT_*): refuses COMB on WAVE / PHYS; resets RES 2 and CUTOFF 2 to the new kind's defaults on entering or leaving COMB */
int32_t twin_graph_db(const track_t *t, int which, uint32_t hz); /* the graph: 1/16 dB of filter 1 (0), filter 2 (1) or the whole chain (2) at hz (twin_graph.c) */
void chain_sub(track_t *t, voice_t *v, int32_t *tmp, uint32_t n, const vmod_t *m);                 /* chain stage: SUB (job F) */
void chain_f2_pre(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n);                 /* chain stage: before filter 1, DRIVE in PARALLEL and the unfiltered signal kept in dry (job E) */
void chain_f2(track_t *t, voice_t *v, int32_t *tmp, int32_t *dry, uint32_t n, const vmod_t *m, int32_t uc);     /* chain stage: filter 2 and DRIVE (job E; dry is chain_f2_pre's) */
#endif
