# What TIDE changes from DUELL 1.1

Moved here from the README.

**HOME's first page is the sound:** its name with its engine, its waves and four knobs that fit it, all in the part's colour; hold OCT+ and click knob 1 for a new random End B. **AUTO TIDE** runs the tide: knob 1 is MORPH by hand (A to B) and, with OCT+ held, starts the glide to B or to A, knob 2 picks the AUTO TIDE mode (EVOLVE or TRAVEL), knob 3 the TIME of a trip (1 to 64 bars), knob 4 the WAIT at each end, and ALGORITHM picks PART 1, both parts (the middle, playing the PLAY MODE row's LAYER, STEREO or DUEL) or PART 2. **TIDE SETTINGS** says how it behaves, in eight rows: STYLE, MODE (the tide's mode, the same as knob 2 on AUTO TIDE), ARC and AMOUNT (how far a roll goes), then REC (ADD or REPLACE for live recording), PLAY MODE, XFADE and SPLIT (the output mode, LAYER / STEREO / DUEL, and its two settings). VARY BARS, POLY, OFFBEAT and WASH have no rows: STYLE sets them. Every new End B is rolled MUSIC (ROLL TYPE is gone); ROLL ARP and ROLL PITCH have no row either (OFF unless a unit had them on). Every row, its values and when a change lands are in the [TIDE guide](TIDE_GUIDE.md). The STYLE presets:

| STYLE | AUTO TIDE MODE | TIME | WAIT | VARY BARS | POLY | OFFBEAT | ARC | WASH |
|---|---|---|---|---|---|---|---|---|
| **DUB** | EVOLVE | 16 bars | 2 bars | EVERY 4TH | GENTLE | SOFT | RISE | OFF |
| **DEEP** | EVOLVE | 32 bars | 4 bars | EVERY 4TH | OFF | SOFT | RISE | LOW |
| **MINIMAL** | EVOLVE | 8 bars | OFF | EVERY BAR | WIDE | PUSH | OFF | OFF |
| **AMBIENT** | TRAVEL | 64 bars | 8 bars | EVERY 4TH | OFF | OFF | OFF | HIGH |
| **PEAK** | TRAVEL | 8 bars | OFF | EVERY BAR | GENTLE | PUSH | DROP | OFF |
| **DRONE** | EVOLVE | 64 bars | OFF | EVERY 4TH | OFF | OFF | OFF | HIGH |

A new unit starts on DUB, so DUB's row (bold) is the default. A unit that had TIDE settings saved before STYLE existed keeps them and shows CUSTOM; the values it lacked load as POLY GENTLE, OFFBEAT SOFT and ARC OFF. A saved STYLE stays that style after an update (a b6 DUB reads as DUB with EVOLVE; a saved MODE of ONCE, LOOP, DRIFT or WANDER opens as EVOLVE, JOURNEY as TRAVEL). Only a hand edit of MODE, TIME, WAIT or ARC turns STYLE into CUSTOM.

The 188 factory sounds have one clean numbering, #1 to #188 by type, and the sounds you save are U1, U2 and so on (b24; [PATCH_NUMBERS](PATCH_NUMBERS.md)). Of the first 128 sounds, the 12 drums are tonal sounds since `1.0.0-b13`, 11 more are replaced and three are 303 voices (SAW 303, SQUARE 303, SCREAM 303); there are 26 genre multis (M01 to M26) plus M27 EMPTY, every factory sound and multi can be saved over, the live assist answers a REC take on the other part, and the output is 8 dB louder (`1.0.0-b13`). Also new: 43 more factory sounds (four of them FM6, eight drones) and ten chord and pad patterns for dub techno and deep house; four USER slots for patterns (P29 to P32); MULTIS and PATTERNS lists with a preview of the picked entry; live graphs on the ENV, LFO, CYCLE, filter, INSERT, MATRIX and CHORD pages; SEQ MORPH (a pattern has an End A and an End B too); ARP SEQ on PLAY; KEEP in the SEQ tools. Fixes that also hold with TIDE off (clock phase, FM6, UNISON, PHYS, CHORD keys, MODE / SPLIT) are in the [CHANGELOG](../CHANGELOG.md). To make room, the fonts are Huffman-coded and UI render paths no page reaches are gone; building with `DUELL_TIDE=0` gives DUELL 1.1 without any TIDE code, and `jam/check_off.sh` checks that.

DUELL 1.1 itself (the parts and modes, the ten engines, the factory content, effects, MIDI and the CC map) is in the [DUELL 1.1 reference](DUELL_1_1_REFERENCE.md).
