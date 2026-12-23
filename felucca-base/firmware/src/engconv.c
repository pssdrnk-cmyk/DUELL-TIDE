/* SPDX-License-Identifier: GPL-3.0-only */
/* b22: the stored sounds of an engine that was cut (core.h ENGI_CUT_MASK) become a sound of the nearest engine there is, here and nowhere else.
 *
 * What is stored stays as it is: the conversion happens in memory, once, as a sound leaves its store, and the owner's next SAVE writes the sound as it plays. Every reader of a stored
 * sound comes through one of these: a patch through upreset.c up_rec (its values), up_ldv (End B) and pt_engine (the lists' engine), so PATCHES, a program change, the editor's UP_GET,
 * a load and its UNDO; a multi and the project (the autosave, a backup) through project.c ec_project. A rename and the editor's raw copy of a record keep the stored bytes.
 *
 * What the engines have in common stays: the envelopes, the filters, the LFOs, the sends, the insert, the level, the name, the notes, the slot. The engine's own eight values go through
 * the table below, for the Original and for End B alike, and so does what names them: the matrix's routes, the locks in the pattern, End B's marks (one with no place on the new
 * engine is dropped: it would move a knob it never meant).
 *
 * The TABLE is rows, read top to bottom, a later one over an earlier one. OLD opens a cut engine's rows. A row reads `from`, a value of the OLD sound, and writes `to`, one of the NEW
 * sound (wide ids; K(1)..K(8) the engine's own eight):
 *   ENG  the engine it becomes, its eight at their defaults: the rows after it set them
 *   IF   .. FI: the rows between only if from is a..b. It asks the ORIGINAL, for End B too: the two ends stay the same kind of sound
 *   IFNT .. FI: only if from is not k more than `to`, both the Original's
 *   AT   to = lo if from is a (asks the Original too)
 *   SET  to = the straight line lo..hi over from a..b, outside its ends
 *   IN   .. only if from is inside a..b
 *   LOW  .. only if that is lower than what the sound has there
 *   ADD  lo more than the sound has there
 *   MOD  no value: where a matrix route to `from` goes and how far (for a knob whose values take several rows); from P_LD_SHP: where the routes to TIMBRE go
 * A route of the rows' own goes to slot 8 (PUT its SRC, DST and AMOUNT, if its SRC is 0): slot 8 is free when its AMOUNT is 0 (mod.c mod_preselect fills every slot with a pair), and ec_sound
 * moves the new route up to the first empty slot, where the load would pack it
 * Filter 2's COMB does not go through the table: where the new engine has none, ec_comb
 * The old engine's ranges are its ENGINES[] entry's (engines.c): the bits of a stored record rest on them, so that entry stays when the engine goes. */
enum { EC_OLD, EC_ENG, EC_IF, EC_FI, EC_AT, EC_SET, EC_IN, EC_LOW, EC_ADD, EC_MOD };
typedef struct { uint8_t op, to, from; int8_t a, b, lo, hi; } ec_row_t;
#define K(n) (P_E0 + (n) - 1u)
#define X(n) (XW_BASE + (n))
#define OLD(e) {EC_OLD, e, 0, 0, 0, 0, 0}
#define ENG(e) {EC_ENG, e, 0, 0, 0, 0, 0}
#define IF(from, a, b) {EC_IF, 0, from, a, b, 0, 0}
#define IFNT(from, k, to) {EC_IF, to, from, k, 0, 0, 1}
#define FI {EC_FI, 0, 0, 0, 0, 0, 0}
#define AT(from, is, to, v) {EC_AT, to, from, is, is, v, v}
#define PUT(to, v) {EC_SET, to, 127, 0, 0, v, v}                             /* (127: no wide id, so no route and no lock comes here) */
#define SET(to, from, a, b, lo, hi) {EC_SET, to, from, a, b, lo, hi}
#define IN(to, from, a, b, v) {EC_IN, to, from, a, b, v, v}
#define LOW(to, from, a, b, lo, hi) {EC_LOW, to, from, a, b, lo, hi}
#define ADD(to, v) {EC_ADD, to, 127, 0, 0, v, v}
#define ADDS(to, from, a, b, lo, hi) {EC_ADD, to, from, a, b, lo, hi}
#define MOD(to, from, lo, hi) {EC_MOD, to, from, 0, 127, lo, hi}
static const ec_row_t EC[] = {
    /* PHASE. K1 WAVE 1 (0 SAW, SQUARE, PULSE, DOUBLE SINE, SAW PULSE, 5 RESONANT SAW, TRIANGLE, TRAPEZOID), K2 WAVE 2 (0 off, then the same eight: every other cycle), K3 DCW, K4 ENV (AMP ENV
     * on DCW), K5 DTN, K6 LINE (MIX, RING). A cosine read through a phase that DCW bends. On WAVE: a sine (BASIC at 0) that BEND squeezes in the same way (SAW, PULSE, SAW PULSE), or that SYNC
     * starts again (DOUBLE SINE: one cycle becomes two; the RESONANT ones: one to five, the peak DCW moves); SQUARE is ODD's scan. ENV is a route of its own to that knob, and TIMBRE's routes
     * go there. Another WAVE 2 sounds an octave down: the SUB. The places are measured (the harmonics of both) */
    OLD(2u), ENG(ENGI_WAVE), PUT(K(1), 30), SET(K(6), K(5), 0, 127, 0, 127),
    SET(P_LD_SHP, P_LD_SHP, -64, 63, -16, 16), SET(P_L2SHP, P_L2SHP, -64, 63, -16, 16), SET(P_ED_SHP, P_ED_SHP, -64, 63, -16, 16), SET(P_E2SHP, P_E2SHP, -64, 63, -16, 16),   /* (the depth cards have only POSITION) */
    IF(K(4), 1, 127), IF(P_M8SRC, 0, 0), PUT(P_M8SRC, 2), PUT(P_M8DST, 14), SET(P_M8AMT, K(4), 0, 127, 0, 63), LOW(P_M8AMT, K(3), 0, 127, 63, 0), FI, FI,   /* AMP ENV to DCW (ec_routes: to its place here), no further than DCW goes */
    IF(K(1), 0, 4), SET(K(3), K(3), 5, 100, 0, 43), ADDS(K(3), K(3), 100, 127, 0, 30), MOD(K(3), K(3), 0, 57), MOD(K(3), P_LD_SHP, 0, 28), ADD(P_TRIM, 18), FI,
    IF(K(1), 1, 1), PUT(K(1), 3), PUT(K(3), 0), SET(K(2), K(3), 10, 127, 0, 54), MOD(K(2), P_LD_SHP, 0, 28), ADD(P_TRIM, 3), FI,
    IF(K(1), 3, 3), PUT(K(3), 0), SET(K(4), K(3), 0, 40, 0, 28), ADDS(K(4), K(3), 40, 127, 0, 24), MOD(K(4), K(3), 0, 37), MOD(K(4), P_LD_SHP, 0, 18), FI,
    IF(K(1), 5, 7), SET(K(4), K(3), 0, 30, 0, 41), ADDS(K(4), K(3), 30, 70, 0, 30), ADDS(K(4), K(3), 70, 127, 0, 28), MOD(K(4), K(3), 0, 83), MOD(K(4), P_LD_SHP, 0, 41), ADD(P_TRIM, 1),
        AT(K(1), 5, K(2), 30), IF(K(1), 7, 7), ADD(P_TRIM, 5), FI, FI,
    IF(K(2), 1, 8), IFNT(K(2), 1, K(1)), IF(X(X_SUBLVL), 0, 0), PUT(X(X_SUBLVL), 74), PUT(X(X_SUBWAVE), 2), ADD(P_TRIM, -6), IF(K(1), 3, 3), ADD(P_TRIM, -4), FI, IF(P_FREEA, 0, 62), ADD(P_TRIM, -4), FI,
        IF(K(1), 0, 4), IFNT(K(1), 3, K(8)), IF(K(2), 6, 8), PUT(X(X_SUBLVL), 127), ADD(P_TRIM, -11), FI, FI, FI, FI, FI, FI,
    IF(K(6), 1, 1), ADD(K(3), 25), ADD(P_TRIM, -12), FI,                     /* RING, the two lines multiplied: softer and brighter */
    /* LOFI. K1 BITS (4BIT 4B/2 8BIT 1BIT STEP), K2 WAVE (0 PLS TRI SAW NOISE SIN, 5 SAW 2, BASS 1, BASS 2, ORGAN, HOLLOW, 10 AH OH EE BUZZ STAIR), K3 PULSE WIDTH, K4 CRSH (STEP: the
     * envelope), K5 SWP, K6 VIB, K7 ARP, K8 TONE. The plain waves are one oscillator of ANALOG; the stored ones the WAVE table and place with the nearest harmonics (measured, dB over
     * 32 of them); NOISE is engine NOISE's 15-bit register, the same generator */
    OLD(3u), ENG(0u), PUT(K(2), 0), PUT(K(3), 0),
    IF(K(2), 0, 0), PUT(K(1), 4),                                            /* PLS: PWM at its width, 12.5 .. 50 % (90 % sounds as 10 %) */
        IN(K(5), K(3), 0, 31, 119), IN(K(5), K(3), 32, 63, 79), IN(K(5), K(3), 64, 95, 40), MOD(K(5), K(3), 119, 0), FI,
    AT(K(2), 1, K(1), 2), AT(K(2), 4, K(1), 3), AT(K(2), 6, K(1), 1),        /* TRI, SIN, BASS 1 (a sloped square); SAW is ANALOG's first */
    AT(K(2), 5, K(3), 64), AT(K(2), 5, K(8), 12),                            /* SAW 2: a saw and its octave */
    IF(K(2), 1, 2), ADD(P_TRIM, -12), FI, IF(K(2), 4, 4), ADD(P_TRIM, -12), FI, IF(K(2), 5, 5), ADD(P_TRIM, -7), FI,   /* (ANALOG plays these louder; TRIM in 0.5 dB) */
    IF(K(1), 3, 3), IF(K(2), 1, 6), PUT(K(1), 1), PUT(K(3), 0), FI,          /* 1BIT: every one of them is a square */
        IF(K(2), 1, 2), ADD(P_TRIM, 12), FI, IF(K(2), 4, 5), ADD(P_TRIM, 12), FI, FI,
    IF(K(2), 0, 4), IF(K(7), 1, 3), PUT(K(3), 64), ADD(P_TRIM, 7),           /* the chip arp (50 steps a second): its first step as OSC 2's interval, held */
        AT(K(7), 1, K(8), 12), AT(K(7), 2, K(8), 4), AT(K(7), 3, K(8), 3), FI, FI,
    IF(K(2), 3, 3), ENG(11u), PUT(K(1), 2), PUT(K(2), 0), PUT(K(6), 52), FI,  /* NOISE: engine NOISE, DIGITAL, white, 15 BIT */
    IF(K(2), 7, 14), ENG(ENGI_WAVE),
        IF(K(2), 7, 7), PUT(K(1), 4), PUT(K(2), 42), ADD(P_TRIM, 7), FI,     /* BASS 2: ORGAN */
        AT(K(2), 8, K(1), 15),                                               /* ORGAN: DUAL */
        IF(K(2), 9, 9), PUT(K(1), 3), PUT(K(2), 49), ADD(P_TRIM, 8), FI,     /* HOLLOW: ODD */
        AT(K(2), 10, K(1), 29),                                              /* AH: FORMT */
        IF(K(2), 11, 11), PUT(K(1), 6), PUT(K(2), 35), ADD(P_TRIM, 3), FI,   /* OH: BRASS */
        AT(K(2), 12, K(1), 9), AT(K(2), 12, K(2), 64),                       /* EE: COMB */
        IF(K(2), 13, 13), PUT(K(1), 6), PUT(K(2), 127), ADD(P_TRIM, 3), FI,  /* BUZZ: BRASS at its thin end */
        IF(K(2), 14, 14), PUT(K(1), 7), ADD(P_TRIM, 17), FI, FI,              /* STAIR: BOWED */
    IF(P_FREEC, 0, 20), LOW(P_FREEA, K(8), 0, 96, 44, 82), FI,               /* TONE, a gentle low-pass: filter 1's CUT where that one is higher */
    IF(K(1), 0, 2), IF(P_ITYPE, 0, 0), IF(K(4), 8, 127),                     /* CRSH, a held sample: the BIT CRUSHER's RATE where the insert is free */
        PUT(P_ITYPE, 5), PUT(P_IA, 99), SET(P_IB, K(4), 8, 127, 114, 50), PUT(P_IC, 127), PUT(P_IMIX, 127), FI, FI, FI,
    IF(K(1), 4, 4), PUT(P_ATK, 0), PUT(P_SUS, 127),                          /* STEP: CRSH is the envelope: held, one fall (62 ms .. 1 s), or falls one after the other (held) */
        IF(K(4), 4, 67), PUT(P_SUS, 0), SET(P_DEC, K(4), 4, 67, 82, 112), FI, IN(P_SUS, K(4), 68, 127, 83),
        IF(K(2), 0, 0), IN(K(5), K(3), 64, 95, 0), IN(K(5), K(3), 96, 127, 79), FI, FI,   /* (and PLS is 12.5 25 50 75 %) */
    /* SWP: the pitch runs away downwards, five octaves in 0.7 s at the slowest, and leaves a rumble too low to hear. Here the CYCLE envelope, if it is free, pulls the note down an octave as fast and the AMP ENV
     * lets it die. A slow attack has hardly begun by then: a short, quiet note (TRIM: measured, by the attack and the wave; over 238 sounds within 8 dB of the old level, 170 within 3) */
    IF(K(5), 8, 127), IF(K(1), 0, 3), PUT(P_SUS, 0), LOW(P_ATK, K(5), 8, 127, 60, 40), SET(P_DEC, K(5), 8, 127, 96, 88), ADDS(P_TRIM, P_ATK, 60, 95, 0, -6),
            IF(K(2), 1, 1), ADDS(P_TRIM, P_ATK, 40, 95, -4, -14), FI, IF(K(2), 4, 4), ADDS(P_TRIM, P_ATK, 40, 95, -4, -14), FI, IF(K(2), 10, 13), ADD(P_TRIM, 8), FI, FI,
        IF(K(1), 4, 4), ADD(P_TRIM, -13), FI,
        IF(X(X_CYPIT), 0, 0), IF(X(X_CYCUT2), 0, 0), IF(X(X_CYPAN), 0, 0), PUT(X(X_CYPIT), -64), PUT(X(X_CYMODE), 1), PUT(X(X_CYSYNC), 0), PUT(X(X_CYCURVE), 0), PUT(X(X_CYFALL), 127),
            SET(X(X_CYRISE), K(5), 8, 40, 68, 48), ADDS(X(X_CYRISE), K(5), 40, 127, 0, -18), FI, FI, FI, FI,
    IF(K(6), 64, 127), IF(P_LD_PIT, 0, 0), IF(P_LD_FLT, 0, 0), IF(P_LD_SHP, 0, 0), IF(P_LD_AMP, 0, 0),
        PUT(P_LD_PIT, 1), PUT(P_LRATE, 89), PUT(P_LWAVE, 0), FI, FI, FI, FI, FI,     /* VIB from a quarter tone up and down: LFO 1, if it is free */
    /* TRIO. K1 WAVE, a set of three oscillators (0 3xSAW, 3xPULSE, 2xPULSE+TRI, 2xSAW+TRI, 3xTRI, 5 SAW&TRI, PULSE&SAW, PULSE&NOISE, NOISE, SAW SYNC, 10 PULSE SYNC, SAW+TRI SYNC, TRI RING,
     * RING+2xTRI, TRI+SAW RING SYNC, 15 TRI+PULSE RING SYNC), K2 INT2, K3 INT3, K4 DTN (cents, 2 up, 3 down), K8 PULSE WIDTH (64 = 50 %). Two oscillators of ANALOG and the SUB LAYER:
     * INT2 is oscillator 2's interval, or INT3 where INT2 is 0; INT3 at -12, its default, is the SUB, an octave down. (No TRANSPOSE here: only the unit's own keys follow it, not MIDI) */
    OLD(6u), ENG(0u),
    IF(K(1), 0, 8), SET(K(2), K(4), 0, 50, 0, 50), FI, IF(K(1), 12, 13), SET(K(2), K(4), 0, 50, 0, 50), FI,   /* (a SYNC set has no detune: DETUNE is the sync interval there) */
    IF(K(1), 14, 15), IF(K(2), 0, 0), SET(K(2), K(4), 0, 50, 0, 50), FI, FI,
    IF(K(1), 0, 6), SET(K(8), K(2), -24, 24, -24, 24), FI, IF(K(1), 9, 11), SET(K(8), K(2), -24, 24, -24, 24), FI,   /* (the other sets have no oscillator 2) */
    AT(P_ATGT, 3, P_ATGT, 2), AT(P_ATGT, 5, P_ATGT, 2), AT(P_ATGT, 6, P_ATGT, 1),   /* (the arp on 3 or 2+3: B; on 1+3: A) */
    IF(K(1), 0, 6), IF(K(2), 0, 0), SET(K(8), K(3), -24, 24, -24, 24), IF(K(3), -12, -12), PUT(K(8), 0), FI, FI,
        IF(K(3), -12, -12), IF(X(X_SUBLVL), 0, 60), PUT(X(X_SUBLVL), 60), PUT(X(X_SUBWAVE), 2), IF(K(1), 2, 6), PUT(X(X_SUBLVL), 95), PUT(X(X_SUBWAVE), 1), FI, FI, FI, FI,
    IF(K(1), 1, 7), PUT(K(1), 4), ADD(P_TRIM, 7),                            /* the sets with a pulse: PWM, a width below 50 % as its mirror; ANALOG's width moves a quarter as far for the same TIMBRE */
        IF(K(8), 64, 127), SET(K(5), K(8), 64, 115, 0, 127), SET(P_LD_SHP, P_LD_SHP, -16, 16, -63, 63), SET(P_L2SHP, P_L2SHP, -16, 16, -63, 63),
            SET(P_ED_SHP, P_ED_SHP, -16, 16, -63, 63), SET(P_E2SHP, P_E2SHP, -16, 16, -63, 63), FI,
        IF(K(8), 0, 63), SET(K(5), K(8), 13, 64, 127, 0), SET(P_LD_SHP, P_LD_SHP, -16, 16, 63, -63), SET(P_L2SHP, P_L2SHP, -16, 16, 63, -63),
            SET(P_ED_SHP, P_ED_SHP, -16, 16, 63, -63), SET(P_E2SHP, P_E2SHP, -16, 16, 63, -63), FI, FI,
    IF(K(1), 0, 0), ADD(P_TRIM, -4), FI,
    IF(K(1), 3, 5), PUT(K(1), 0), AT(K(1), 4, K(1), 2), ADD(P_TRIM, -11), FI,
    IF(K(1), 7, 7), PUT(K(3), 0), PUT(K(4), 60), ADD(P_TRIM, -7), FI,
    IF(K(1), 8, 8), ENG(11u), PUT(K(1), 2), PUT(K(2), 0), PUT(K(6), 52), PUT(K(8), 48), ADD(P_TRIM, 4), FI,   /* NOISE: engine NOISE, DIGITAL, white, 15 BIT, 16 values a cycle */
    IF(K(1), 9, 11), PUT(K(1), 5), PUT(K(2), 0), PUT(K(3), 85), IF(K(1), 10, 10), ADD(P_TRIM, 8), FI, FI,
    IF(K(1), 11, 11), ADD(P_TRIM, -4), IF(K(3), -12, -12), PUT(X(X_SUBLVL), 70), PUT(X(X_SUBWAVE), 1), FI, FI,
    IF(K(1), 12, 15), PUT(K(1), 1), AT(K(1), 14, K(1), 0), SET(K(8), K(3), -24, 12, 2, 19), IF(K(3), 13, 24), SET(K(8), K(3), 13, 24, 3, 19), FI,
        AT(K(1), 12, K(3), 110), IF(K(1), 13, 13), PUT(K(3), 100), SET(K(8), K(3), -24, 24, -24, 24), FI,
        IF(K(3), -12, -12), PUT(K(8), 7), PUT(X(X_SUBLVL), 90), PUT(X(X_SUBWAVE), 2), IF(K(1), 12, 13), PUT(K(3), 127), ADD(P_TRIM, -6), FI, AT(K(1), 13, K(1), 2), IF(K(1), 13, 13), ADD(P_TRIM, -4), FI, FI,
        IF(K(1), 12, 12), IF(K(3), 12, 12), PUT(K(3), 75), ADD(P_TRIM, 3), FI, FI,
        IF(K(1), 14, 15), IF(K(2), -24, -1), PUT(K(1), 5), PUT(K(2), 0), SET(K(8), K(2), -24, 24, -24, 24), FI, IF(K(2), 1, 24), PUT(K(1), 5), PUT(K(2), 0), SET(K(8), K(2), -24, 24, -24, 24), FI, FI, FI,
    /* VOICE. K1 VOWL 1 and K2 VOWL 2 (A E I O U over 0..127), K3 TALK (from 1 to 2 after the note starts; 0: stays on 1), K4 SHIFT, K5 BUZZ, K6 BRTH, K7 Q, K8 RAND. WAVE's table
     * VOWEL has the same five in the same order, so POS is the vowel; an A that stays plays FORMT, that vowel's formants moved by POS as SHIFT moves them. */
    OLD(5u), ENG(14u), PUT(K(1), 5), SET(K(2), K(1), 0, 127, 0, 127), PUT(K(6), 0), ADD(P_TRIM, 14),
    PUT(P_LD_SHP, 0), PUT(P_L2SHP, 0), PUT(P_ED_SHP, 0), PUT(P_E2SHP, 0), LOW(P_FREEA, K(5), 0, 127, 50, 60),   /* (SHP moved BUZZ; here it moves POS) */
    IF(X(X_SUBLVL), 0, 0), PUT(X(X_SUBLVL), 40), PUT(X(X_SUBWAVE), 0), PUT(X(X_SUBOCT), 2), FI,       /* (the voice's own fundamental) */
    IF(K(3), 1, 127), SET(K(2), K(2), 0, 127, 0, 127), ADDS(P_E2SHP, K(1), 0, 127, 0, 63), ADDS(P_E2SHP, K(2), 0, 127, 0, -63),   /* TALK: FILTER ENV holds POS off VOWL 2 as the note starts and lets go .. */
        IF(P_E2ATK, 30, 127), PUT(P_E2SHP, 0), FI, IF(P_E2SUS, 30, 127), PUT(P_E2SHP, 0), FI,       /* .. (an envelope with other work and other times: VOWL 2 from the start) */
        IF(P_E2FLT, 0, 0), IF(P_E2SHP, 0, 0), SET(K(2), K(2), 0, 127, 0, 127), PUT(P_E2SHP, 0), ADDS(P_E2SHP, K(1), 0, 127, 0, 63), ADDS(P_E2SHP, K(2), 0, 127, 0, -63),
            PUT(P_E2ATK, 0), SET(P_E2DEC, K(3), 1, 127, 1, 127), PUT(P_E2SUS, 0), FI, FI,
        IF(K(2), 0, 16), ADD(P_TRIM, 8), FI, FI,
    IF(K(3), 0, 0), IF(K(1), 0, 12), IF(K(8), 0, 7), PUT(K(1), 29), SET(K(2), K(4), -9, 12, 1, 97), ADD(P_TRIM, 10), ADDS(P_TRIM, K(5), 0, 64, -6, 0), FI, IF(K(8), 8, 127), ADD(P_TRIM, 2), FI, FI, FI,
    IF(K(8), 1, 127), IF(P_M8SRC, 0, 0), PUT(P_M8SRC, 5), PUT(P_M8DST, 12), SET(P_M8AMT, K(8), 0, 127, 0, 50), FI,
        IF(K(3), 0, 0), IF(K(1), 0, 40), ADDS(K(2), K(8), 0, 127, 0, 50), FI, IF(K(1), 87, 127), ADDS(K(2), K(8), 0, 127, 0, -36), FI, FI,    /* (RAND drew the vowel to a random one: on the average to the middle) */
        IF(K(3), 1, 127), IF(K(2), 0, 40), ADDS(K(2), K(8), 0, 127, 0, 50), FI, IF(K(2), 87, 127), ADDS(K(2), K(8), 0, 127, 0, -36), FI, FI, FI,
    ADDS(P_TRIM, K(5), 0, 64, -4, 0), IF(K(6), 96, 127), ADD(P_TRIM, -9), FI,     /* (VOICE is quieter with less BUZZ, and as a whisper: the breath itself is lost here) */
    MOD(K(2), K(1), 0, 127), MOD(K(2), K(2), 0, 127), MOD(P_FREEA, K(5), 50, 60),
};
#undef OLD
#undef ENG
#undef IF
#undef IFNT
#undef FI
#undef AT
#undef PUT
#undef SET
#undef IN
#undef LOW
#undef ADD
#undef ADDS
#undef X
#undef MOD
#undef K
static int16_t ec_in[EXT_P_LEN] SCRATCH_BSS;             /* a stored sound by wide id, for ec_sound (main loop only, as all of this) */
static int8_t ec_a[EXT_P_LEN] SCRATCH_BSS, ec_b[EXT_P_LEN] SCRATCH_BSS;   /* the old Original, the old End B */
static int16_t ec_nb[EXT_P_LEN] SCRATCH_BSS;             /* the new End B */

/* the next row that counts for the sound whose old Original is ec_a, from *i on (every IF asked on the way); 0: the engine's rows are over */
static const ec_row_t *ec_next(uint32_t *i)
{
    while (*i < NELEM(EC) && EC[*i].op != EC_OLD) {
        const ec_row_t *r = &EC[(*i)++];
        int32_t x = ec_a[r->from], in = r->op == EC_IF && r->hi ? x - ec_a[r->to] != r->a : x >= r->a && x <= r->b;
        uint32_t depth = 1;
        if (r->op == EC_FI || (r->op == EC_IF && in) || (r->op == EC_AT && !in))
            continue;
        if (r->op != EC_IF)
            return r;
        while (depth && *i < NELEM(EC)) {
            depth += EC[*i].op == EC_IF;
            depth -= EC[*i].op == EC_FI;
            (*i)++;
        }
    }
    return 0;
}
static uint32_t ec_start(uint32_t e)                     /* engine e's first row (past OLD) */
{
    uint32_t i;
    for (i = 0; i < NELEM(EC); i++)
        if (EC[i].op == EC_OLD && EC[i].to == e)
            return i + 1u;
    return NELEM(EC);
}
static int32_t ec_line(const ec_row_t *r, int32_t x)
{
    int32_t w = r->b - r->a;
    return w ? r->lo + ((clamp(x, r->a, r->b) - r->a) * (r->hi - r->lo) * 2 + (r->hi < r->lo ? -w : w)) / (2 * w) : r->lo;
}
/* what the old sound's value `from` = x (an engine's own) is on the new engine: 1, its id and value; 0: nothing there takes it (nor a route's amount: ec_slot8 and the load move the slots) */
static int ec_value(uint32_t e, uint32_t from, int32_t x, uint32_t *to, int32_t *v)
{
    uint32_t i = ec_start(e);
    const ec_row_t *r;
    int got = 0;
    while ((r = ec_next(&i)) != 0) {
        if (r->op == EC_ENG)
            got = got && *to < P_E0;                     /* (the eight start again) */
        if (r->from == from && r->op == EC_ADD && got && r->to == *to)
            *v += ec_line(r, x);
        if (r->from != from || r->to == P_M8AMT || r->op < EC_SET || r->op > EC_LOW || (r->op == EC_IN && (x < r->a || x > r->b)))
            continue;
        *to = r->to;
        *v = ec_line(r, x);
        if (r->op == EC_LOW && *v > ec_a[r->to])
            *v = ec_a[r->to];
        got = 1;
    }
    return got;
}
/* 1: the old sound s plays filter 2's COMB and engine ne has none (it would run as a low-pass that reads TUNE as its cutoff: silence, with LINK off) */
static int ec_comb(const int8_t *s, uint32_t ne) { return s[P_TWTYPE] == TT_COMB && ENGI_NO_COMB(ne); }
/* the matrix's routes to one of the old engine's own values: to where that value went, as far as it went; none: the slot is free */
static void ec_routes(uint32_t e, uint32_t ne, int16_t *p)
{
    const int comb = ec_comb(ec_a, ne);
    uint32_t k, i, d, to;
    const ec_row_t *r;
    for (k = 0; k < NMSLOT; k++) {
        int16_t *s = &p[MSLOT_ID(k)];
        int32_t n = 0, w = 1;
        const uint32_t from = MD_ENGINE(s[1]) ? P_E0 + (uint32_t)s[1] - MD_E1 : s[1] == MD_SHP ? P_LD_SHP : 0u;
        if (comb && (s[1] == MD_CUT2 || s[1] == MD_RES2))    /* (TUNE, FEEDBACK) */
            s[0] = s[1] = s[2] = 0;
        if (!from)
            continue;
        for (i = ec_start(e), to = 0; (r = ec_next(&i)) != 0;) {
            if (r->op == EC_ENG && to >= P_E0)
                to = 0;
            if (r->from == from && r->op >= (from < P_E0 ? EC_MOD : EC_SET) && r->b > r->a && r->hi != r->lo) {
                const param_desc_t *od = param_desc_of(e, r->from), *nd = param_desc_of(ne, r->to);
                to = r->to;                              /* (a route's amount is a share of the whole range) */
                n = (r->hi - r->lo) * (od->max - od->min);
                w = (r->b - r->a) * (nd->max - nd->min);
            }
        }
        if (from < P_E0 && !to)
            continue;                                    /* (TIMBRE is TIMBRE there too) */
        d = to ? mod_lock_dst(to) : 0u;
        n = d ? clamp((s[2] * n + (s[2] * n < 0 ? -w : w) / 2) / w, -64, 63) : 0;
        if (n)
            s[1] = (int16_t)d, s[2] = (int16_t)n;
        else
            s[0] = s[1] = s[2] = 0;
    }
}
/* the rows on s (the old Original or the old End B) into o: the engine it becomes */
static uint32_t ec_run(uint32_t e, const int8_t *s, int16_t *o)
{
    uint32_t i, k, ne = 0;
    const ec_row_t *r;
    for (i = 0; i < EXT_P_LEN; i++)
        o[i] = s[i];
    for (i = ec_start(e); (r = ec_next(&i)) != 0;) {
        int32_t x = s[r->from], v = ec_line(r, x);
        if (r->op == EC_ENG)
            for (ne = r->to, k = 0; k < 8u; k++)
                o[P_E0 + k] = ENGINES[ne]->edit[k].def;
        else if (r->op == EC_ADD)
            o[r->to] = (int16_t)(o[r->to] + v);
        else if (r->op != EC_MOD && (r->op != EC_IN || (x >= r->a && x <= r->b)) && (r->op != EC_LOW || v < o[r->to]))
            o[r->to] = (int16_t)v;
    }
    if (ec_comb(s, ne)) {                                /* no COMB there: a low-pass wide open that nothing moves, so DRIVE, ROUTE and BLEND act as they did; a negative FEEDBACK made it quieter (measured) */
        o[P_TWTYPE] = TT_LP;
        o[P_CUT2] = UF_STEPS;
        o[P_RES2] = 0;
        for (i = X_LINK; i <= X_LFO2; i++)               /* LINK, KEY TRK 2, ENV 2, LFO 1, LFO 2 */
            o[XW_BASE + i] = 0;
        o[XW_BASE + X_CYCUT2] = o[XW_BASE + X_L2RES2] = 0;
        o[P_TRIM] = (int16_t)(o[P_TRIM] + (s[P_RES2] < 0 ? s[P_RES2] / 6 : 0));
    }
    ec_routes(e, ne, o);
    for (i = 0; i < EXT_P_LEN; i++)
        if (mbv_wid(i))
            o[i] = (int16_t)param_fit(param_desc_of(ne, i), o[i]);
    return ne;
}
/* the rows' own matrix route, in slot 8, to the first empty slot (End B b, if there is one, keeps its own amount) */
static void ec_slot8(int16_t *a, int16_t *b)
{
    uint32_t k, i;
    for (k = 0; k < NMSLOT - 1u; k++)
        if (a[MSLOT_ID(NMSLOT - 1u)] && !a[MSLOT_ID(k)]) {
            for (i = 0; i < 3u; i++) {
                a[MSLOT_ID(k) + i] = a[MSLOT_ID(NMSLOT - 1u) + i];
                a[MSLOT_ID(NMSLOT - 1u) + i] = 0;
                if (b) {
                    b[MSLOT_ID(k) + i] = b[MSLOT_ID(NMSLOT - 1u) + i];
                    b[MSLOT_ID(NMSLOT - 1u) + i] = 0;
                }
            }
            return;
        }
}
/* THE CONVERSION: a stored sound of cut engine e, its values by wide id in v, its End B block in bv (*bvn bytes of a buffer of MBV_MAX; bv 0: none asked), into the engine returned */
static uint32_t ec_sound(uint32_t e, int16_t *v, uint8_t *bv, uint32_t *bvn)
{
    uint32_t i, ne, at = 0, n;
    const int endb = bv && *bvn && morph_bv_size(bv, *bvn, e) == *bvn;
    for (i = 0; i < EXT_P_LEN; i++)
        ec_a[i] = mbv_wid(i) ? (int8_t)v[i] : 0;
    memcpy(ec_b, ec_a, sizeof ec_b);
    if (endb)
        at = morph_bv_get(e, bv, ec_b) / 8u;
    if (!ec_a[P_M8AMT] && !ec_b[P_M8AMT])                /* (a preselected pair, not a route: the slot is free) */
        ec_a[P_M8SRC] = ec_a[P_M8DST] = ec_b[P_M8SRC] = ec_b[P_M8DST] = 0;
    ne = ec_run(e, ec_a, v);
    if (endb) {
        uint8_t pin[PIN_BYTES], pn[PIN_BYTES], f = bv[0], amt = bv[1];
        memset(pin, 0, sizeof pin);
        memset(pn, 0, sizeof pn);
        if (f & MBV_PINS)
            memcpy(pin, bv + at, PIN_BYTES);
        ec_run(e, ec_b, ec_nb);
        ec_slot8(v, ec_nb);
        memset(bv, 0, MBV_MAX);
        bv[0] = MBV_W4;
        bv[1] = amt;
        n = morph_bv_put(ne, ec_nb, v, bv) / 8u;
        for (i = 0; i < EXT_P_LEN; i++)                 /* the marks of the values set by hand, an engine's own to where the value went */
            if (pin[i / 8u] >> (i % 8u) & 1u) {
                uint32_t to = i;
                int32_t x;
                if (i < P_E0 || i > P_E7 || ec_value(e, i, ec_b[i], &to, &x))
                    pn[to / 8u] |= (uint8_t)(1u << (to % 8u)), bv[0] |= MBV_PINS;
            }
        if (bv[0] & MBV_PINS) {
            memcpy(bv + n, pn, PIN_BYTES);
            n += PIN_BYTES;
        }
        *bvn = n;
    } else {
        ec_slot8(v, 0);
    }
    return ne;
}
/* the locks and the automation of part k (its sound just went through ec_sound, from engine e to ne): the ones on the old engine's own values, and on a COMB's that is gone */
static void ec_motion(motion_store_t *m, uint32_t k, uint32_t e, uint32_t ne)
{
    const int comb = ec_comb(ec_a, ne);
    uint32_t i, n = 0, to;
    int32_t v;
    for (i = 0; i < m->count; i++) {
        motion_event_t ev = m->event[i];
        uint32_t id = MOTION_TID(&ev);
        if (comb && MOTION_TRK(&ev) == k && (id == P_CUT2 || id == P_RES2))
            continue;
        if (MOTION_TRK(&ev) == k && id >= P_E0 && id <= P_E7) {
            if (!ec_value(e, id, ev.value, &to, &v))
                continue;
            ev.place = MOTION_PLACE(k, MOTION_STEP(&ev), to);
            ev.param = MOTION_PARAM(to, ev.param & MOTION_LOCK);
            ev.value = (int8_t)v;
        }
        m->event[n++] = ev;
    }
    memset(m->event + n, 0, (MOTION_MAX - n) * sizeof m->event[0]);
    m->count = (uint8_t)n;
}
