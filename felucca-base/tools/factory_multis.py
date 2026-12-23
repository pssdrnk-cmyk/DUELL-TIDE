#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUELL factory multis (0.2.23; 0.2.24: the owner's multis back; 0.2.25: COLD CHAPEL in M13): the ONE source of the sixteen factory multis M01..M16 and the tool that builds them.

    tools/factory_multis.py verify     a rebuild equals the committed records byte for byte (writes nothing in tools/)
    tools/factory_multis.py build      the records tools/factory_multis/M01.bin..M16.bin (needs build/gen from DUELL/gen_only.py)
    tools/factory_multis.py check      the records against this list (version, name, sounds, MODE, split) and the similarity check
    tools/factory_multis.py list       the list as text (slot, name, mode, parts '#NN NAME', owner / mine)
    tools/factory_multis.py selftest   the similarity check catches each kind of pair (and lets an owner pair through, reported); the step grammar's rules (T1)

How a record is made: MULTIS below says, per slot, the two parts' factory sounds (by name), what the multi sets on top of each sound
(raw parameter values, core.h P_* ids; an engine EDIT value as "E:LABEL", e.g. "E:CUT" on an ANALOG part), the SEQUENCER arp patterns,
End B, the globals (core.h G_* ids), the output MODE, XFADE and SPLIT (item 157: BALANCE is no multi value; its record byte is a spare, 0). `build` writes that as a C table (build/gen_mm/factory_multis_def.h)
and runs tests/gen_factory_multis.c, which loads each sound with the firmware's own code (set_engine_of + apply_preset_to, as PATCHES loads it),
applies the table and saves with multi.c's packer (project_save_as): the records are byte for byte what a unit saves (version MU_VER 7; a kept record of an older version is converted by tools/multi_upgrade.py). A slot
marked `kept` is a record made earlier that is kept byte for byte (owner, 0.2.20: the factory multis do not follow reworked sounds): it is not
rebuilt, only checked and, when its slot moved, moved (git mv). A slot marked `owner` is a multi the owner made or edited himself (0.2.24, owner:
never drop or change them): kept, and exempt from the similarity check (a pair with one is reported, never a failure). The reverb LOW CUT of
every built multi is the unit's default (G_RLOCUT 75 = 299 Hz) unless the multi sets it; DUCK SRC is PUMP / PART / MIDI (0 / 1 / 2, MU_VER 6); MU_VER 7 adds, per part, the NX extension slots and the hand-set B edit list after the values (tools/multi_upgrade.py).

The owner's own edits of a multi come back into this list through tools/import_owner_edits.py (docs/OWNER_REFINE.md): it writes
tools/owner_multis.py, read below (apply_owner), whose entries replace a slot's record (kept, owner) and its line here.

Old one-off converters (factory_multis_levelsplit.py, _locut.py, _ducksrc.py, _delaymode.py, _lfo_free.py) are gone: every built
record is made in today's format, and the kept ones were converted by them before (0.2.14 .. 0.2.22).

The test scenes of the host tests (the CPU TEST multis of before 0.2.23 and the factory multis of 0.2.22) are in tests/scenes/,
not in a factory slot (tests/scenes.h). SPARE below lists multis made for 0.2.23 that left the sixteen in 0.2.24 (their records are in
tests/scenes/spare/, so they can come back: move the entry into MULTIS, give it a slot and run `build`).
"""
import importlib.util
import math
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIR = ROOT / "tools" / "factory_multis"
GEN = ROOT / "build" / "gen_mm"
REC_MAX, MU_G_AT, MB_N, PS_STEP, NAME_MAX = 1916, 20, 7, 9, 12
MU_VER, MU_STEP, NX, UPF_PK = 8, 7, 28, 112                # (NX: multi.c MU_NX, the dense slots; DISTANCE, X28, is bits 1..7 of the flags byte) multi.c MU_VER 8 (ROLL CHAINED storage, 2026-10-29): End B as values after a length byte, the NX slots dense, 7-byte steps, the FM6 patch packed 8 to 7, only the globals a multi loads
ENGINES = ["ANALOG", "DIGITAL", "-", "-", "SAMPLE", "-", "-", "WHEEL", "ATMOS", "PHYS", "DRUM", "NOISE", "FM6", "SLICE", "WAVE", "GROUND"]
MODES = {"DUEL": 0, "STEREO": 1, "LAYER": 2}           # core.h DM_SPLIT (shown DUEL), DM_STEREO, DM_LAYER: the record's byte 4
NOTE = {n: i for i, n in enumerate(["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"])}


def note(s):
    """'F3' -> 53 (C4 = 60)"""
    m = re.fullmatch(r"([A-G]#?)(-?\d)", s)
    return 12 * (int(m.group(2)) + 1) + NOTE[m.group(1)]


# ---- the multis ---------------------------------------------------------------------------------------------------------------
# A part: sound (factory sound name), set {P_id: value or 'NAME' of the parameter's list; "E:LABEL": the engine's EDIT value}, steps (the
# SEQUENCER arp's pattern: offsets in semitones from the held key, '.' a rest, '-' a tie (holds the note before it; after a rest or at step 0 it is
# an error), "vNN" after the note or offset a velocity 1..127 (default 100; order: notes, v, A), suffix A an accent; LEN = its length: 8 or 16
# steps, or 12 on a part with poly=True (a polymeter on purpose), or 32 on a part with bars=2 (two bars); any other count fails `check`), bseed / amt (End B rolled
# again with this seed / at this AMOUNT %; 0 the sound's own). A multi: g {G_id: value}, mode, xf (0..100), split (a note:
# below it part 1, at or above part 2; compared with the key as played, before any TRN: F3 is the lowest key at octave 0, so F4 is the middle
# of the keyboard), what (one line, the character).
# Units are the stored ones (params.c): sends / SAT / RES 0..127, LEVEL / TRIM 0..127 (112 = 0 dB), PAN -64..63, EQ dB -12..12,
# DUCK DEPTH 0..100, arp GATE 1..127, the lists by name. Owner rules (0.2.23): at most 2 or 3 tributes (none in the sixteen since 0.2.25: BASILDON is spare),
# no Moroder multi (it is a pattern), classic honest names, no two multis alike (check_similar). Owner (0.2.24): his own multis
# (COLD CHAPEL, ACID ETHER, GARGLE ACID of 0.2.22; DEAD BUFFER holds his edits) are never dropped: `owner` (D31, 2026-11-05: the owner took ACID ETHER, GARGLE ACID, DEAD BUFFER, WIRED SNAIL, REESE SWAMP and WOOD & SKIN out of the sixteen himself).
# In LAYER each part maps a played key with its own TRN (seq.c key_on, 0.2.23: until 0.2.22 part 2 got part 1's note and the split compared it),
# so an octave between the parts can be set with either part's TRN.
# Order (D31, audit G14, 2026-11-05): the curated dub / house order, a background layer for a bass synth and a drum machine (b9: the low end is welcome; the one rule is that the FM-1 does not take over the drums). 1-9 are the grooves
# of the set (BASIC CHORD, DUB CHORD, CELLAR TAPE, NIGHT ORGAN: chords and a sparse bass part where there is one; ORGAN SKANK, WARM ECHO, MINIMAL 12,
# TINE DUB, DEEP 332: the six new ones, built here), 10-16 the colour (the owner's pads and textures, kept byte for byte). The rules of the new
# ones: the reverb LOW CUT at the unit's default (299 Hz), the
# rhythmic part six hits a bar or fewer and the other sustained or sparse, no part above C6, the chord and pad sounds from the dub pack (centroid
# under about 1 kHz, so the hats keep 4-10 kHz). The patterns are the factory patterns' steps (engines.c PATTERNS: P03 DUB OFFBEAT, P04 HOUSE STAB,
# P05 DOT DELAY, P10 MINIMAL 12, P11 DUB HALFTIME, P13 DEEP 332, P15 PAD BREATH, P17 HALF PAD, P01 DUB CHORD, P29 TIED ROOTS), written here as the arps' offsets
# from the held key ("-" is a tie, which the SEQ arp honours). Left the sixteen: the three acid multis (REESE SWAMP, ACID ETHER, GARGLE ACID), WIRED SNAIL and
# DEAD BUFFER (FX arps up to C8), WOOD & SKIN (a percussion demo); their records are in the git history (integ bb730b0, tools/factory_multis/M01 M09 M10 M12 M14 M15.bin)
# and the older scenes in tests/scenes. The records kept move to their new slot byte for byte: DUB CHORD (was M04; its TIDAL SUB line was moved up an octave, C2 to C3,
# and its LEVEL down 4, in 0.2.25 for a rule that is gone: b9, the low end is welcome; the reel replaced the line), CELLAR TAPE (was M16), NIGHT ORGAN (M02), PAD SPLIT (M03), WHISPER TIDE (M05),
# TINE STRINGS (M06), COLD CHAPEL (M13), EERIE SIGNAL (M11), HAZY TENSOR (M08), FINAL REEL (M07); the first start loads M02 DUB CHORD (D5, tide.h TIDE_FIRST_MULTI).
SEND = ("P_CHOR", "P_DLY", "P_REV")
MULTIS = [
    # ---- 1-9: the grooves of the set ----
    # ---- the reel (10 November 2026, owner: "sounds good, go ahead with all changes"; the design, its research and the survey of the instrument: work/reel-2026-11-10/REEL.md,
    # RESEARCH.md, SOUNDS.md in the owner's notes): 18 multis as one curated programme, a genre each, the patterns written "in the manner of", the voices set for their roles
    # in the multi (no new factory sound). ARP SEQ parts play one chord shape in parallel on TIDE's stand-in C4 (the key is written in the offsets; a held key moves it by its
    # distance from C); an ARP SEQ step's vNN is not read (seq.c arp_seq_notes), so those parts have two loudnesses, plain and A. A pad is written at the coarsest ARP RATE that
    # fits (a chord held four bars is one step). A part with len=N says its own pattern length.
    dict(slot=1, name="DUB BASIC", mode="LAYER",
         what="dub techno, G minor: one minor-seventh chord in a low-pass haze, three hits a bar (steps 4, 7, 14) through tape into a long dark dotted echo with a wobbling delay time, the filter riding slowly, under a low held G minor bed with a root an octave down (122 BPM)",
         g=dict(G_BPM=122, G_DTIME="8D", G_DFDBK=110, G_DMIX=78, G_DMODE="DIGI", G_DCOLOR=26, G_DCLFO=5, G_DMDEP=24, G_RTYPE="PLATE", G_RSIZE=84, G_RDAMP=68),
         parts=[dict(sound="CHORD ECHO", set={"P_AMODE": "SEQ", "P_ARATE": "1/16", "P_AGATE": 90, "P_AHOLD": "OFF", "P_CHRD": "MIN7", "P_VOIC": "OPEN", "E:NOIS": 24, "P_FREEB": 18,
                                              "P_LRATE": 12, "P_LD_FLT": 9, "P_REL": 78, "P_SPRD": 50, "P_EQMG": -4, "P_EQMF": -9, "P_DKSRC": "PUMP", "P_DKRATE": "1/4", "P_DKDEP": 30, "P_DLY": 78, "P_REV": 54, "P_LEVEL": 112, "P_ITYPE": "TAPE", "P_IA": 40, "P_IB": 45, "P_IC": 110, "P_IMIX": 70},
                     steps=". . . -5A . . -5 . . . . . . -5 . .", bseed=56484, amt=30, b={"P_FREEA": 46, "P_FREEB": 30, "P_REL": 84}),
                dict(sound="WARM WASH", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="+OCT", P_DLY=20, P_REV=50, P_LEVEL=84),
                     steps="-17 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - -", len=64, bseed=4325, amt=20, b={"P_FREEA": 52})]),
    dict(slot=2, name="DUB CHORD", mode="LAYER",
         what="dub techno, C minor, the first start: the owner's FM minor-seventh stab on the off-beats (steps 3 and 11), an octave lower, C3 to B flat 3 (was C4 to B flat 4), dark and a little longer (b9 rework2: gate 60 -> 96), chorused, a wide dip of 5 dB around 600 Hz, the top rolled off from 4.5 kHz and a slow phaser (0.24 Hz) on it (b9 rework3, Attack Magazine dub techno chords; b10 round 5: the phaser half as deep and half as wet, the lows under 170 Hz down 9 dB, the high-pass of the recipe), thrown into a long dark dotted echo (feedback 110, drifting; its colour swings a little, CLFO 2, was 5), over a low analog pad holding C minor with its root an octave down through every bar (117 BPM)",
         g=dict(G_BPM=117, G_DTIME="8D", G_DFDBK=110, G_DMIX=90, G_DMODE="DIGI", G_DCOLOR=26, G_DCLFO=2, G_DMDEP=24, G_RTYPE="PLATE", G_RSIZE=78, G_RDAMP=66),
         parts=[dict(sound="BIG STAB", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=96, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="CLOSE", P_FREEA=40, P_SPRD=40, P_EQLG=-9, P_EQLF=6, **{"E:FB": 0, "E:MLVL": -14},
                                                 P_EQMG=-5, P_EQMF=-9, P_EQMQ=-3, P_EQHG=-4, P_EQHF=-10, P_ITYPE="PHASER", P_IA=30, P_IB=40, P_IC=50, P_IMIX=30,
                                                 P_CHOR=80, P_DLY=77, P_REV=56, P_LRATE=12, P_LD_FLT=9, P_TRIM=120, P_LEVEL=112),
                     steps=". . -12A . . . . . . . -12 . . . . .", bseed=26818, amt=12, b={"P_FREEA": 44}),
                dict(sound="SLOW TIDE", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="+OCT", P_FREEA=40, P_DLY=20, P_REV=60, P_LEVEL=82),
                     steps="-12 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - -", len=64, bseed=27687, amt=30, b={"P_FREEA": 50})]),
    # ---- b7 (lane TECHNO, owner 9 November 2026: "adjustments of the multis for techno, like berlin and such"; then: "a curated selection of electronic music and
    # genres, berlin school, idm, electro"): M03 acid, M04 electro, M07 techno, M13 IDM, M14 Berlin school, M15 Detroit, 120-130 BPM, two ARP SEQ parts each (both play on
    # PLAY with no key held), the motif's anchors accented and a few softer hits TIDE may thin.
    # Replaced: CELLAR TAPE (M03), NIGHT ORGAN (M04, the owner's), MINIMAL 12's blip and pad (M07), COLD CHAPEL, EERIE SIGNAL, HAZY TENSOR (M13-M15, the owner's);
    # their records are in the git history (b7/integ dc8f1d3, tools/factory_multis/M03 M04 M07 M13 M14 M15.bin).
    dict(slot=3, name="HSE JUNO", mode="LAYER",
         what="deep house, A minor, written notes (it stays in its key): three soft clustered chords held long (A minor add 9 two bars, F major 7, G add 9) on a chorused saw pad, a round analog bass line of six notes a bar doing the rhythm, each note closing its filter, A2 to A3 (116 BPM)",
         g=dict(G_BPM=116, G_DTIME="8D", G_DFDBK=45, G_DMIX=71, G_DMODE="DIGI", G_RTYPE="HALL", G_RSIZE=70, G_RDAMP=61),
         parts=[dict(sound="WARM WASH", set=dict(P_AMODE="OFF", P_SDIV="1/16", P_SGATE=127, P_ATK=62, P_REL=88, P_FREEA=48, P_CHOR=100, P_SPRD=64, P_LD_FLT=14, P_E2FLT=30, P_DLY=40, P_REV=64, P_LEVEL=96),
                     steps="n57+60+64+71v96 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "n57+60+64+67v92 - - - - - - - - - - - - - - - "
                           "n55+57+59+62v96 - - - - - - - - - - - - - - -", len=64, bseed=26818, amt=30, b={"P_FREEA": 56, "P_ATK": 72}),
                dict(sound="RUBBER BAND", set=dict(P_AMODE="OFF", P_SGATE=100, P_E2FLT=44, P_CHOR=30, P_SPRD=40, P_DLY=30, P_REV=18, P_LEVEL=100),
                     steps=". n45v110 . n45v90 . . n52v90 . . . n55v90 . . n57 . n52v80 "
                           ". n45v110 . n45v90 . . n52v90 . . . n55v90 . . n57 . n55v80 "
                           ". n41v110 . n41v90 . . n48v90 . . . n52v90 . . n53 . n48v80 "
                           ". n43v110 . n43v90 . . n50v90 . . . n50v90 . . n55 . n52v80", len=64, bseed=26818, amt=30, b={"P_FREEA": 36, "P_DEC": 88})]),
    dict(slot=4, name="HSE RHODES", mode="LAYER",
         what="deep house, F minor: electric-piano minor sevenths in one parallel shape, the next bar's chord arriving on the last 16th (F minor 7, C minor 7, a 2-bar loop, swing 57) into a dotted echo, high airy strings holding C minor above without a break (b13: was A flat major 7, whose A flat rubbed the Rhodes' G3 a minor 9th) (122 BPM)",
         g=dict(G_BPM=122, G_DTIME="8D", G_DFDBK=45, G_DMIX=71, G_DMODE="DIGI", G_RTYPE="PLATE", G_RSIZE=70, G_RDAMP=61),
         parts=[dict(sound="TINE ROOM", set={"P_AMODE": "SEQ", "P_ARATE": "1/16", "P_AGATE": 75, "P_ASWING": 57, "P_AHOLD": "OFF", "P_CHRD": "MIN7", "P_VOIC": "INV2", "E:MLVL": -8,
                                             "P_FREEA": 82, "P_E2FLT": 0, "P_M1AMT": 0, "P_M4AMT": 0, "P_KTRK": 0, "P_CHOR": 80, "P_SPRD": 50, "P_DLY": 48, "P_REV": 36, "P_LEVEL": 103},
                     steps=". . . -7 . . -7 . . . -7 - . . . -12A . . . -12 . . -12 . . . -12 - . . . -7A", bars=2, bseed=64940, amt=30, b={"E:MLVL": 0}),
                dict(sound="AIR SHIMMER", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="MIN", P_VOIC="CLOSE", P_SPRD=60, P_DLY=22, P_REV=70, P_LEVEL=85),
                     steps="12 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - -", len=64, bseed=25230, amt=30, b={"P_FREEA": 76, "P_CHOR": 100})]),
    # ---- b13-multis (2026-11-15, owner: real sounds, documented practice; the gap genres of work/b13/genres/MULTIS_VS_GENRES.md): M05 and M06 re-voiced. Pattern sources are
    # GENRES.md's source tags ([H3] = its section 4 line "Roles and register", [A8] = section 10 "Roles and register" / "Recipes"). Was: M05 HSE ORGAN (DUB DRAWBAR + ORGAN WASH,
    # house "near" only), M06 HSE FRENCH (MELLOW EP + FRETLESS, French house is outside the genre list); their records are in the git history (jam11 7af108b8).
    dict(slot=5, name="HSE CHICAGO", mode="LAYER",
         what="classic Chicago house, C minor (123 BPM, swing 54): an imported FM house piano stabbing two alternating minor-seventh chords on the off-beat eighths (C minor 7, F minor 7, a bar each, the last stab pushed a 16th early), into a dotted echo and a small room; under it an FM bass jacking in 16ths with octave jumps through the key, C2 to C3, never on the beat (the kick's)",
         # GENRES.md 4: 80s Chicago 120-125 BPM at 50-55 % swing [H21]; "an active bass moving through the key with an FM-type bite, two alternating ... minor chords" [H3];
         # the M1 piano stab of early-90s house [H32]; piano house on minor chords ("Move Your Body") [b9 S1]; dotted-1/8 delay [H4]; tape-style echo and reverb (Owens) [H4]
         g=dict(G_BPM=123, G_DTIME="8D", G_DFDBK=40, G_DMIX=60, G_DMODE="DIGI", G_DCOLOR=30, G_RTYPE="ROOM", G_RSIZE=50, G_RDAMP=61),
         parts=[dict(sound="HOUSE PIANO", set={"P_AMODE": "OFF", "P_SGATE": 64, "P_SSWING": 54, "P_CHOR": 40, "P_SPRD": 50, "P_DLY": 34, "P_REV": 26, "P_TRIM": 118, "P_LEVEL": 98},
                     steps=". . n55+58+60+63v112 . . . n55+58+60+63v92 . . . n55+58+60+63v104 . . . n55+58+60+63v90 . "
                           ". . n56+60+63+65v112 . . . n56+60+63+65v92 . . . n56+60+63+65v104 . . n56+60+63+65v98 - .", bars=2, bseed=13064, amt=30, b={"P_FREEA": 70}),
                dict(sound="FM BASS 2", set={"P_AMODE": "OFF", "P_SGATE": 72, "P_SSWING": 54, "P_TRANS": 0, "P_DKDEP": 0, "P_CHOR": 0, "P_SPRD": 0, "P_DLY": 0, "P_REV": 6, "P_TRIM": 115, "P_LEVEL": 102},
                     steps=". n36v110 n48v90 . . n36v104 n48v88 n36v96 . n36v108 n48v90 n46v84 . n36v104 n48v92 n36v86 "
                           ". n41v110 n53v90 . . n41v104 n53v88 n41v96 . n41v108 n53v90 n51v84 . n48v100 n46v92 n48v96", bars=2, bseed=13225, amt=30, b={"P_FREEA": 58})]),
    dict(slot=6, name="ELEC CRISP", mode="LAYER",
         what="IDM, the crisp side, D minor (125 BPM, swing 52): a detuned two-oscillator triangle bass that is the melody, mono with glide, D2 to F3, a 2-bar line of 16ths and rests that climbs and falls through D dorian, into a 1/8 ping-pong echo; above it an FM string pad holding D minor 9 and B flat major 7, a bar each, its low-pass at about 1.1 kHz, chorused into one big hall",
         # GENRES.md 10: Aphex "Ageispolis": "a detuned triangle bass that doubles as the melody, a square pluck, a DX7 string pad" [A8]; recipe: chords from DX7 STRINGS with
         # LP ~1.12 kHz, bass triangle, 2-voice unison [A8]; stab 1/8 ping-pong 29 % [A8]; Autechre "Bike" 125 with an 8th-note 52 swing [D16]; melody first [b9 1]
         g=dict(G_BPM=125, G_DTIME="1/8", G_DFDBK=40, G_DMIX=64, G_DMODE="PING", G_DCOLOR=30, G_RTYPE="HALL", G_RSIZE=96, G_RDAMP=64),
         parts=[dict(sound="FOLD BASS", set={"P_AMODE": "OFF", "P_SGATE": 90, "P_SSWING": 52, "P_TRANS": 0, "P_VOICE": "LEG", "E:WAVE": 2, "E:DTN": 14, "E:MIX": 64, "P_DKDEP": 0,
                                             "P_CHOR": 20, "P_SPRD": 30, "P_DLY": 40, "P_REV": 20, "P_LEVEL": 116},
                     steps="n38v112 . n45 n50v104 . n48 n45 . n43v108 . n41 n43 . n45 - n48 "
                           "n50v112 . n53 n50 . n48 n46 . n43v108 - n46 n48 . n50 n48 n46", bars=2, bseed=3697, amt=30, b={"P_FREEA": 56}),
                dict(sound="FM STRINGS", set={"P_AMODE": "OFF", "P_SDIV": "1/16", "P_SGATE": 127, "P_FREEA": 50, "P_CHOR": 80, "P_SPRD": 60, "P_DLY": 20, "P_REV": 70, "P_LEVEL": 92},
                     steps="n53+57+60+64v96 - - - - - - - - - - - - - - - "
                           "n46+50+53+57v92 - - - - - - - - - - - - - - -", len=32, bseed=32696, amt=30, b={"P_FREEA": 58})]),
    dict(slot=7, name="TECH DETROIT", mode="LAYER",
         what="Detroit techno, B minor: one saw minor-seventh block walking in parallel (B, F sharp, E), off the downbeats, each hit closing its filter gently and ringing into a long dotted echo, a 2-bar walk with its turnaround; under it, an octave below the stab (b13), a warm phase-distortion string chord swelling again every bar (E, A, B: the 11th, 7th and root of B minor, so no walk of the stab rubs it; b9 rework2: was square-ish string-machine fifths at B4 to F sharp 5) (125 BPM)",
         g=dict(G_BPM=125, G_DTIME="8D", G_DFDBK=55, G_DMIX=71, G_DMODE="PING", G_RTYPE="HALL", G_RSIZE=80, G_RDAMP=61),
         parts=[dict(sound="LOW STAB", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=112, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="CLOSE", P_FREEA=36, P_E2FLT=40, P_E2DEC=62, P_REL=74, P_SPRD=50, P_CHOR=50,
                                                 P_DKSRC="PUMP", P_DKRATE="1/4", P_DKDEP=24, P_DLY=60, P_REV=30, P_TRIM=110, P_LEVEL=103),
                     steps=". . -1A . . -1 . . . -6 . . -6A . . . . . -8A . . -8 . . . -1 . . . . -1A -1", bars=2, bseed=43134, amt=30, b={"P_FREEA": 44, "P_DEC": 80}),
                dict(sound="LAMPLIGHT", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="SUS4", P_VOIC="OPEN", P_ATK=70, P_REL=72, P_FREEA=50, P_CHOR=90, P_SPRD=60, P_DLY=32, P_REV=64, P_LEVEL=91),
                     steps="-20 - - - - - - - - - - - - - - - "
                           "-20 - - - - - - - - - - - - - - -", len=32, bseed=53501, amt=30, b={"P_FREEA": 52})]),
    dict(slot=8, name="TECH SOUL", mode="LAYER",
         what="Detroit, the jazz side, C sharp minor: two jobs (b9 rework2: was stacked fourths and an FM bell phrase in the same octave): soft minor-seventh chords low, C sharp 3 to F sharp 4, one a bar without a break (C sharp, F sharp, G sharp, F sharp), and a warm synth-brass line of eighths and held notes falling through C sharp minor pentatonic, B3 to B4, four bars, never a semitone against the chord (127 BPM)",
         g=dict(G_BPM=127, G_DTIME="8D", G_DFDBK=50, G_DMIX=71, G_DMODE="PING", G_RTYPE="HALL", G_RSIZE=84, G_RDAMP=61),
         parts=[dict(sound="SUNDAY KEYS", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=127, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="CLOSE", P_ATK=30, P_FREEA=34, P_E2FLT=18,
                                                    P_CHOR=96, P_SPRD=50, P_DLY=20, P_REV=56, P_LEVEL=96),
                     steps="-11A - - - - - - - -6A - - - - - - - "
                           "-4A - - - - - - - -6A - - - - - - -", len=32, bseed=25255, amt=30, b={"P_FREEA": 40, "P_E2FLT": 24}),
                dict(sound="SYNTH BRASS", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=120, P_AHOLD="OFF", P_CHRD="OFF", P_FREEA=40, P_CHOR=50, P_SPRD=50, P_DLY=50, P_REV=50, P_LEVEL=98),
                     steps="8A - - 6 4 - 1 . 1 - 4 - 6 - 1 . 11A - - 8 6 - -1 . 4 - 1 - -1 - 1 .", bars=2, bseed=64940, amt=30, b={"P_FREEA": 46})]),
    dict(slot=9, name="ACID HYPNO", mode="LAYER",
         what="hypnotic acid techno, A minor (b13-acid): the deep square 303 (SQUARE 303) on one note, A1, in sixteen 16ths that leave every kick free (rests on 1, 5, 9 and 13), accents on the off-beats 3, 7, 12 and 15, octave pops on 3, 8 and 14, the flat seventh G on 15 and one slide from C down into the accent on 12; a little overdrive, a dotted echo, the hand on the filter in the ride, over a dark fog pad holding A3 in fifths (128 BPM, straight, gate 58 %)",
         g=dict(G_BPM=128, G_DTIME="8D", G_DFDBK=64, G_DMIX=84, G_DMODE="DIGI", G_DCOLOR=40, G_RTYPE="HALL", G_RSIZE=84, G_RDAMP=64),
         parts=[dict(sound="SQUARE 303", set={"P_AMODE": "OFF", "P_SGATE": 74, "P_DIST": 20, "P_CHOR": 0, "P_SPRD": 0, "P_DLY": 45, "P_REV": 12, "P_LEVEL": 104},
                     steps=". n33 n45A n33 . n33 n33A n45 . n33 n36S n33A . n45 n43A n33", bseed=20216, amt=0, b={"P_FREEA": 38, "P_E2FLT": 26, "P_E2DEC": 106}),
                dict(sound="FOG BANK", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="MIN7", P_VOIC="OPEN", P_FREEA=40, P_L2RATE=10, P_L2FLT=30, P_CHOR=70, P_SPRD=60, P_DLY=40, P_REV=78, P_LEVEL=88),
                     steps="-3 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - -", len=64, bseed=26818, amt=30, b={"P_FREEA": 42})]),
    # ---- 10-16: colour: the owner's pads and textures, kept byte for byte (tools/owner_multis.py; their old slots in brackets) ----
    # 10 PAD SPLIT (M03), 11 WHISPER TIDE (M05), 12 TINE STRINGS (M06), 13 COLD CHAPEL (M13), 14 EERIE SIGNAL (M11), 15 HAZY TENSOR (M08), 16 FINAL REEL (M07)
    # b7 lane TECHNO: 13-15 are IDM, Berlin school and Detroit scenes now (the owner's COLD CHAPEL, EERIE SIGNAL and HAZY TENSOR left; see M03 above)
    dict(slot=13, name="ELEC DEEPSEA", mode="LAYER",
         what="electro, F sharp minor: a quick glassy wavetable arpeggio, each note closing its shape, chorused into a dotted echo, a little over the chords (b13); chorused pulse-width chords an octave below it (b13) inside the arpeggio's own F sharp minor pentatonic on a six-bar cycle (F sharp minor 7; B, E, F sharp, A; E, A, B, E; two bars each) that ignores the four-bar grid (133 BPM, straight)",
         g=dict(G_BPM=133, G_DTIME="8D", G_DFDBK=55, G_DMIX=78, G_DMODE="PING", G_DCOLOR=45, G_RTYPE="HALL", G_RSIZE=90, G_RDAMP=61, G_CDEPTH=80),
         parts=[dict(sound="DIGI PLUCK", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=90, P_AHOLD="OFF", P_CHRD="OFF", P_DKSRC="PUMP", P_DKRATE="1/4", P_DKDEP=20, P_CHOR=70, P_SPRD=60, P_DLY=55, P_REV=32, P_LEVEL=98),
                     steps="-6A . 1 6 . 1 -3 . -6 . 1 4 . 1 . 9", bseed=25230, amt=30, b={"P_FREEA": 68, "P_DEC": 96}),
                dict(sound="PWM PAD", set=dict(P_AMODE="OFF", P_SDIV="1/16", P_SGATE=127, P_CHOR=100, P_SPRD=60, P_DLY=25, P_REV=65, P_LEVEL=90),
                     steps="n42+45+49+52v90 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "n40+45+47+54v90 - - - - - - - - - - - - - - - "
                           "n40+45+47+52v90 - - - - - - - - - - - - - - -", len=64, bseed=50996, amt=30, b={"P_FREEA": 60})]),
    dict(slot=14, name="ELEC WARPED", mode="LAYER",
         what="IDM, D mixolydian: a music-box tune of long notes, two and a half bars long, into a dotted echo, over a detuned pad in bare suspended chords (D, C, G) that wobbles like worn tape (a TAPE insert) and turns over every six bars; the two meet differently each time (114 BPM)",
         g=dict(G_BPM=114, G_DTIME="8D", G_DFDBK=55, G_DMIX=80, G_DMODE="PING", G_DCOLOR=12, G_RTYPE="HALL", G_RSIZE=90, G_RDAMP=61),
         parts=[dict(sound="WAVE CHIMES", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AOCT=1, P_AGATE=110, P_AHOLD="OFF", P_CHRD="OFF", P_EQHG=-4, P_CHOR=55, P_SPRD=40, P_DLY=50, P_REV=50, P_LEVEL=102),
                     steps="9A . 6 4 . 2 . . 4 . 6 9 . 11A . 9 . . . .", len=20, bseed=27687, amt=30, b={"P_REL": 82}),
                dict(sound="TAPE CLOUD", set={"P_AMODE": "SEQ", "P_ARATE": "1/8", "P_AGATE": 127, "P_AHOLD": "OFF", "P_CHRD": "SUS2", "P_VOIC": "CLOSE", "P_ITYPE": "TAPE", "P_IA": 55, "P_IB": 40, "P_IC": 96,
                                              "E:DTN": 52, "P_FREEA": 46, "P_CHOR": 100, "P_DLY": 20, "P_REV": 66, "P_LEVEL": 94},
                     steps="2 - - - - - - - - - - - - - - - "
                           "-3 - - - - - - - - - - - - - - - "
                           "-8 - - - - - - - 2 - - - - - - -", len=48, bseed=64940, amt=30, b={"P_IA": 85, "E:DTN": 70, "P_FREEA": 40})]),
    dict(slot=15, name="AMB BERLIN", mode="LAYER",
         what="Berlin school, F minor: an eighth-note bass sequence on a round analog bass (b9 rework2: was a bright pluck), F2 to A flat 3, on root, fifth, flat seventh and fourth, every note closing its filter, a doubled hit at the turnaround, the dotted echo making sixteenths of it; a choir through a slow phaser holding fifths four bars at a time (F, F, E flat, B flat). Hold a key: the run transposes (112 BPM)",
         g=dict(G_BPM=112, G_DTIME="8D", G_DFDBK=58, G_DMIX=80, G_DMODE="PING", G_DCOLOR=12, G_RTYPE="HALL", G_RSIZE=100, G_RDAMP=61),
         parts=[dict(sound="RUBBER BAND", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AOCT=1, P_TRANS=0, P_ATK=10, P_AGATE=127, P_AHOLD="OFF", P_CHRD="OFF", P_VOICE="MONO", P_DEC=78, P_E2DEC=80, P_E2FLT=40, P_FREEA=30, P_FREEB=14, P_EQHG=-3,
                                                  P_CHOR=50, P_SPRD=50, P_DLY=64, P_REV=38, P_LEVEL=98),
                     steps="-7A . -7 . 0 . -7 . 3 . -7 . 0 . -14 . -7A . -7 . 0 . -7 . 8 . -7 . 3 . -12 -12", bars=2, bseed=26818, amt=30, b={"P_FREEA": 44, "P_E2FLT": 58, "P_DEC": 86}),
                dict(sound="CHOIR LOFT", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=127, P_AHOLD="OFF", P_CHRD="POW", P_VOIC="CLOSE", P_ITYPE="PHASER", P_IA=30, P_IB=80, P_IC=50, P_IMIX=90,
                                                   P_CHOR=70, P_SPRD=50, P_DLY=30, P_REV=78, P_LEVEL=110),
                     steps="-7 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "-9 - - - - - - - - - - - - - - - "
                           "-14 - - - - - - - - - - - - - - -", len=64, bseed=43134, amt=30, b={"P_IB": 110, "P_FREEA": 56})]),
    dict(slot=10, name="ACID TWO 303", mode="LAYER",
         what="acid techno, D minor, the Hardfloor / Josh Wink way (b13-acid): two 303s and no pad. SCREAM 303 (saw, resonance and env mod near the top, overdriven), slightly left, rolls under D2 and never touches a kick (rests on 1, 5, 9 and 13), its accents just before the kicks (4, 8, 12, 16), each but one slid into (the octave down to the flat seventh, the minor third up to the fourth, the octave drop at the end of the bar: the bend); SQUARE 303, slightly right and a little brighter (its cutoff opened to ~300 Hz), answers an octave up in the saw's rests: a slide from D4 down into the accent on C4, then a climb F3, G3 into the accent on A3, the long dotted echo carrying both (130 BPM, straight, gate 58 %)",
         g=dict(G_BPM=130, G_DTIME="8D", G_DFDBK=66, G_DMIX=84, G_DMODE="PING", G_DCOLOR=40, G_RTYPE="HALL", G_RSIZE=90, G_RDAMP=64),
         parts=[dict(sound="SCREAM 303", set={"P_AMODE": "OFF", "P_SGATE": 74, "P_PAN": -24, "P_CHOR": 0, "P_SPRD": 0, "P_DLY": 40, "P_REV": 10, "P_LEVEL": 114},
                     steps=". n38 n50S n48A . n38 n38 n50A . n38 n41S n43A . n38 n50S n38A", bseed=20216, amt=0, b={"P_FREEA": 38, "P_E2DEC": 108}),
                dict(sound="SQUARE 303", set={"P_AMODE": "OFF", "P_SGATE": 74, "P_FREEA": 40, "P_E2FLT": 24, "P_DIST": 20, "P_PAN": 24, "P_CHOR": 0, "P_SPRD": 0, "P_DLY": 55, "P_REV": 15, "P_LEVEL": 104},
                     steps=". . . . n50 n62S n60A n50 . . . . n53 n55 n57A n50", bseed=26818, amt=0, b={"P_FREEA": 36, "P_FREEB": 100})]),
    dict(slot=11, name="ACID LINES", mode="LAYER",
         what="Chicago acid house, E minor (b13-acid): the classic saw 303 (SAW 303), clean, sixteen 16ths around E2: root and octave, accents off the beat (4, 7, 11, 15), three slides into accents (E up to G, the octave drop E3 to E2: the bend, B down to A), F as the chromatic neighbour, rests on 3, 8, 13 and 16 for the bounce; the filter ride in End B; under it a slow dark pad holding A minor 7, F major 7 and G 6, its sends feeding the dotted echo (122 BPM, straight, gate 58 %)",
         g=dict(G_BPM=122, G_DTIME="8D", G_DFDBK=64, G_DMIX=84, G_DMODE="PING", G_DCOLOR=40, G_RTYPE="HALL", G_RSIZE=78, G_RDAMP=64),
         parts=[dict(sound="SAW 303", set={"P_AMODE": "OFF", "P_SGATE": 74, "P_DIST": 0, "P_CHOR": 0, "P_SPRD": 0, "P_DLY": 45, "P_REV": 10, "P_LEVEL": 100},
                     steps="n40 n52 . n50A n40 n40S n43A . n40 n52S n40A n41 . n47S n45A .", bseed=20216, amt=0, b={"P_FREEA": 46, "P_FREEB": 106, "P_E2DEC": 110}),
                dict(sound="DEEP BLUE", set=dict(P_AMODE="OFF", P_SDIV="1/16", P_SGATE=127, P_ATK=84, P_EQHG=-8, P_L2RATE=10, P_L2FLT=30, P_CHOR=90, P_SPRD=60, P_DLY=80, P_REV=80, P_LEVEL=98, **{"E:DTN": 6}),
                     steps="n57+60+64+67v90 - - - - - - - - - - - - - - - "
                           "- - - - - - - - - - - - - - - - "
                           "n52+55+59+62v90 - - - - - - - - - - - - - - - "
                           "n55+59+62+64v90 - - - - - - - - - - - - - - -", len=64, bseed=26818, amt=30, b={"P_FREEA": 58})]),
    dict(slot=12, name="ELEC ROBOT", mode="LAYER",
         what="electro, G minor: a round ladder-filter bass on the electro kick's own rhythm (steps 1, 7, 11, 14, one octave jump a bar), each note closing its filter, under a darker vowel-table choir in bare fifths holding every bar, G3 to B flat 4 (b9 rework2: was an octave up), its vowel moving slowly: G for two bars, B flat, F (128 BPM, straight)",
         g=dict(G_BPM=128, G_DTIME="8D", G_DFDBK=52, G_DMIX=80, G_DMODE="DIGI", G_DCOLOR=45, G_RTYPE="ROOM", G_RSIZE=72, G_RDAMP=64),
         parts=[dict(sound="LADDER BASS", set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=100, P_AHOLD="OFF", P_CHRD="OFF", P_E2ATK=0, P_E2FLT=44, P_E2DEC=70, P_FREEA=30, P_CHOR=45, P_SPRD=40, P_DLY=50, P_REV=32, P_LEVEL=104),
                     steps="-17A . . -17 . . -17A . . . -5A . . -7 . -10", bseed=6079, amt=30, b={"P_FREEA": 40, "P_E2FLT": 54}),
                dict(sound="VOWEL PAD", set={"P_AMODE": "SEQ", "P_ARATE": "1/16", "P_AGATE": 127, "P_AHOLD": "OFF", "P_CHRD": "POW", "P_VOIC": "CLOSE", "P_ATK": 52, "P_REL": 84, "P_FREEA": 38, "P_EQHG": -6,
                                             "P_M8SRC": "LFO2", "P_M8DST": "E2", "P_M8AMT": 24, "P_L2RATE": 30, "P_CHOR": 90, "P_DLY": 55, "P_REV": 78, "P_LEVEL": 100},
                     steps="-5A - - - - - - - - - - - - - - - "
                           "-5 - - - - - - - -5 - - - - - - - "
                           "-2A - - - - - - - - - - - - - - - "
                           "-7A - - - - - - - - - - - - - - -", len=64, bseed=64073, amt=30, b={"E:POS": 30, "P_FREEA": 46})]),
    dict(slot=16, name="AMB LOOPS", mode="LAYER",
         what="ambient, E flat major: two loops of unequal length that never meet the same way twice: four soft, dark FM bell notes on eleven half-notes, B flat 3 to G4 (b9 rework2: was an octave up and brighter), open suspended chords (E flat four bars, A flat three) held without a break on seven whole notes; long hall, long echo (100 BPM)",
         g=dict(G_BPM=100, G_DTIME="4D", G_DFDBK=64, G_DMIX=80, G_DMODE="PING", G_DCOLOR=14, G_RTYPE="HALL", G_RSIZE=115, G_RDAMP=50),
         parts=[dict(sound="FROST BELLS", set={"P_AMODE": "SEQ", "P_ARATE": "1/2", "P_AGATE": 127, "P_AHOLD": "OFF", "P_CHRD": "OFF", "E:MLVL": -8, "P_EQLG": -4, "P_EQLF": 7, "P_EQHG": -3, "P_CHOR": 55, "P_DLY": 65, "P_REV": 80, "P_LEVEL": 114},
                     steps="-2 . . 5 . . . 3 . 7 .", len=11, bseed=19366, amt=30, b={"E:MLVL": -12}),
                dict(sound="EVOLVING PAD", set=dict(P_AMODE="SEQ", P_ARATE="1/2", P_AGATE=127, P_AHOLD="OFF", P_CHRD="SUS2", P_VOIC="CLOSE", P_ATK=96, P_CHOR=60, P_SPRD=50, P_DLY=45, P_REV=90, P_LEVEL=90),
                     steps="-9 - - - - - - - -4 - - - - -", len=14, bseed=27687, amt=30, b={"E:POS": 90, "P_FREEA": 68})]),
]

# ---- spare multis (0.2.24): made for 0.2.23, out of the sixteen so the owner's COLD CHAPEL, ACID ETHER and GARGLE ACID could come back.
# Chosen by the similarity check's own measure against the restored and kept ones: VELVET TINES and SEVENOAKS are both a PAD + KEYS layer
# like the owner's EERIE SIGNAL (VESPERS + JAZZ CLUB), and the 0.2.23 drone shared SINGING BOWL with his COLD CHAPEL and took its name
# (renamed here). The 0.2.23 TINE STRINGS is VELVET TINES here since 0.2.25: the owner's M06 has that name (its record still says TINE STRINGS). Their records of 0.2.23 are tests/scenes/spare/ (rendered and hashed by tests/multi_render_test.c). Not built.
SPARE = [
    dict(name="VELVET TINES", scene="spare/M06_TINE_STRINGS", mode="LAYER", xf=37,
         what="electric piano over a string pad: harder notes bring the tines forward (XFADE), MORPH opens the strings (M06 in 0.2.23)",
         g=dict(G_BPM=77, G_DTIME="4D", G_DFDBK=27, G_DMIX=71, G_DMODE="DIGI", G_RTYPE="PLATE", G_RSIZE=77, G_RDAMP=61),
         parts=[dict(sound="VELVET BOW", set=dict(P_REV=47, P_M8SRC="MORPH", P_M8DST="CUT", P_M8AMT=21, P_LEVEL=101), bseed=25230, amt=27),
                dict(sound="TINE ROOM", set=dict(P_DLY=11, P_REV=31, P_LEVEL=112), amt=27)]),
    dict(name="BOWL & WIND", scene="spare/M07_BOWL_AND_WIND", mode="LAYER",
         what="cinematic drone: a bowed singing bowl an octave down over cold moor wind, both latched; MORPH opens them (M07 in 0.2.23, named COLD CHAPEL then: the record still says so)",
         g=dict(G_BPM=71, G_DTIME="4D", G_DFDBK=71, G_DMIX=97, G_RTYPE="HALL", G_RSIZE=117, G_RDAMP=57, G_DMODE="PING", G_DMDEP=17),
         parts=[dict(sound="SINGING BOWL", set=dict(P_AHOLD="ALL", P_TRANS=-24, P_REV=87, P_DLY=27, P_M8SRC="MORPH", P_M8DST="E3", P_M8AMT=17, P_LEVEL=95),
                     bseed=7869, amt=27),
                dict(sound="MOOR WIND", set=dict(P_AHOLD="ALL", P_REV=71, P_DLY=17, P_M8SRC="MORPH", P_M8DST="CUT", P_M8AMT=11, P_LEVEL=97), amt=27)]),
    dict(name="SEVENOAKS", scene="spare/M14_SEVENOAKS", mode="LAYER", tribute=True,
         what="tribute to Kent's rave-era duo: a 1/16 FM bell arpeggio over two octaves above a phase-distortion string pad (M14 in 0.2.23)",
         g=dict(G_BPM=127, G_DTIME="8D", G_DFDBK=41, G_DMIX=90, G_DMODE="PING", G_RTYPE="HALL", G_RSIZE=97, G_RDAMP=61),
         parts=[dict(sound="LAMPLIGHT", set=dict(P_CHRD="OFF", P_REV=57, P_M8SRC="MORPH", P_M8DST="SHP", P_M8AMT=17, P_LEVEL=90)),
                dict(sound="FROST BELLS", set=dict(P_AMODE="UP", P_ARATE="1/16", P_AOCT=2, P_AGATE=71, P_AHOLD="OFF", P_DLY=37, P_REV=47, P_LEVEL=93))]),
    dict(name="BASILDON", scene="spare/M13_BASILDON", mode="LAYER", tribute=True,
         what="tribute to Essex synth-pop: an 8th-note FM bass sequence under a ring-modulated metal riff, 80s plate (M13 in 0.2.23 .. 0.2.25)",
         g=dict(G_BPM=117, G_DTIME="8D", G_DFDBK=31, G_DMIX=77, G_DMODE="PING", G_RTYPE="PLATE", G_RSIZE=71, G_RDAMP=57),
         parts=[dict(sound="FM BASS 2", set=dict(P_AMODE="SEQ", P_ARATE="1/8", P_AGATE=71, P_AHOLD="OFF", P_TRANS=-12, P_LEVEL=109),
                     steps="0A 0 0 0 0 0 0 +7"),
                dict(sound="PIPE STAB", gone=("TIN TOLL", 6, 3), set=dict(P_AMODE="SEQ", P_ARATE="1/16", P_AGATE=57, P_AHOLD="OFF", P_DLY=31, P_REV=41, P_LEVEL=101),
                     steps="+12A . +19 +12 . +22 +19 . +12A . +15 +17 . +19 . +10")]),
    dict(name="MONO DUEL", scene="spare/M08_MONO_DUEL", mode="DUEL",
         what="two dry mono voices for outboard effects: a chip-Moog bass hard left, a square lead with glide hard right (M08 in 0.2.23 .. 0.2.25; the owner: Mono-dual is out; the only factory multi in DUEL)",
         g=dict(G_BPM=117, G_DTIME="1/8", G_DFDBK=31, G_DMIX=77, G_DMODE="DIGI", G_RTYPE="ROOM", G_RSIZE=51),
         parts=[dict(sound="LADDER BASS", gone=("BREADBIN", 6, 0), set=dict(P_VOICE="LEG", P_TRANS=-12, P_CHOR=0, P_DLY=0, P_REV=0, P_DKDEP=0, P_LEVEL=117)),
                dict(sound="SQUARE LEAD", set=dict(P_VOICE="LEG", P_CHOR=0, P_DLY=0, P_REV=0, P_LEVEL=117))]),
]


def apply_owner(multis):
    """tools/owner_multis.py (written by tools/import_owner_edits.py): OWNER_MULTIS = [dict(slot, name, mode, parts=[dict(sound), dict(sound)], what, ...)],
    each a record the owner saved on his unit, kept byte for byte in tools/factory_multis/Mnn.bin: it replaces the slot's entry here (kept, owner)"""
    f = ROOT / "tools" / "owner_multis.py"
    if not f.exists():
        return multis
    spec = importlib.util.spec_from_file_location("owner_multis", f)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    out = list(multis)
    for o in mod.OWNER_MULTIS:
        if o.get("slot") not in range(1, 17):
            sys.exit("factory_multis: owner_multis.py: slot %r" % o.get("slot"))
        e = dict(o, kept=True, owner=True)
        out = [m for m in out if m["slot"] != e["slot"]] + [e]
    return sorted(out, key=lambda m: m["slot"])


MULTIS = apply_owner(MULTIS)
# The ORDER the unit lists the multis in (owner, 12 November 2026: genre by genre, not in the order they were made): the record numbers (M01 .. M24 as these tools, the tests' names and the
# docs call a record: the files tools/factory_multis/Mnn.bin and tools/drone_multis/Mnn.bin) in the order of the slots. tools/gen_duell_multis.py gives each record the slot of its place here (the unit's
# M01 .. M24, MIDI program changes 1 .. 24, DF_SLOT, multi_names.h); a record keeps its number in every tool. Slots 1 .. 16 can be saved over (flash objects), 17 .. 24 are ROM only, the last two the drones.
# The KEY of each multi (b10 round 9, live assist phase 2): record number -> "A min" / "F# maj", None where the multi has no key worth naming (a drone, a bed of two or three notes). TAKE + ANSWER
# (firmware/src/tide_take.c) takes the key from SCL, else from here, else from the take itself (the header then shows a ?). Read by tools/gen_duell_multis.py (DF_KEY in duell_multis.h, one byte
# a multi: 0xFF none, else the root 0 .. 11 | 16 for minor). The keys were read off each multi's own patterns (the key estimate of tide_take.c over both parts; M03, M06, M08, M15 agree with the
# design report's hand-made keys). The record format is untouched: a multi saved by the player carries no key (0xFF) until it is saved with SCL.
KEYS = {1: "G min", 2: "C min", 3: "A min", 4: "F min", 5: "C min", 6: "D min", 7: "E maj", 8: "C# min", 9: "A min", 10: "D min", 11: "E min", 12: "G min", 13: "F# min", 14: "D maj", 15: "F min",
        16: "D# maj", 17: "C min", 18: "C min", 19: "F# min", 20: "G min", 21: "G# min", 22: "A min", 23: "A min", 24: "A maj", 25: "G min", 26: "D min"}
# b13-multis (2026-11-15): M06 ELEC CRISP and M22 ELEC OUTRUN join the ELEC run, M26 AMB JUNGLE the AMB run (they left the HSE and TECH runs); M05 HSE CHICAGO, M20 DUB ROOTS stay in place
DISPLAY_ORDER = [1, 2, 25, 20, 3, 4, 5, 21, 7, 8, 24, 19, 9, 10, 11, 12, 13, 14, 6, 22, 23, 26, 15, 16, 17, 18, 27]


# ---- the firmware's names --------------------------------------------------------------------------------------------------------
def _lists():
    src = (ROOT / "firmware" / "src" / "params.c").read_text()
    out = {}
    for m in re.finditer(r"static const char \*const (N_\w+)\[\]\s*=\s*\{(.*?)\};", src, re.S):
        body = re.sub(r"/\*.*?\*/", "", m.group(2), flags=re.S)
        out[m.group(1)] = [s.replace("\\n", " ") for s in re.findall(r'"((?:[^"\\]|\\.)*)"|\b0\b', body)]   # (DUELL 1.1: a shown name may break at a line (\n): the key is the words with a space, SOFT CLIP)
    return out


LISTS = _lists()
P_LIST = {"P_AMODE": "N_AMODE", "P_ARATE": "N_DIV", "P_AHOLD": "N_HOLD", "P_CHRD": "N_CHRD", "P_VOIC": "N_VOIC", "P_VOICE": "N_VOICE",
          "P_LSYNC": "N_LSYNC", "P_ITYPE": "N_ITYPE", "P_DKSRC": "N_DKSRC", "P_DKRATE": "N_DIV", "P_M8SRC": "N_MSRC", "P_M8DST": "N_MDST",
          "P_SDIV": "N_DIV"}
G_LIST = {"G_DTIME": "N_DIV", "G_RTYPE": "N_RTYPE", "G_DMODE": "N_DMODE", "G_SHPITCH": "N_SHP"}
RETIRED = {("G_SHPITCH", "BOTH"): 2}               # 0.2.25 (owner): SHIM's PITCH BOTH removed; a stored 2 plays UP (project.c, fx_bus.c rev_shimx). M16 STRESS TEST holds it


def value(lists, key, v):
    if isinstance(v, int):
        return v
    if v.startswith("u_uf("):                      # the multimode filter's CUT for a frequency in Hz (tools/duell_sounds.py, core.h UF_STEPS 82)
        hz = float(v[5:-1])
        return max(0, min(82, round(82 * math.log(hz / 30) / math.log(16000 / 30))))
    names = LISTS[lists[key]]
    if (key, v) in RETIRED:                        # (0.2.25: a value the unit no longer offers; the record keeps its byte, the unit reads it as the stand-in)
        return RETIRED[(key, v)]
    if v not in names:
        sys.exit("factory_multis: %s has no value %r (%s)" % (key, v, ", ".join(names)))
    return names.index(v)


def _gen_sounds():
    spec = importlib.util.spec_from_file_location("gen_duell_sounds", ROOT / "tools" / "gen_duell_sounds.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def sounds():
    spec = importlib.util.spec_from_file_location("duell_sounds", ROOT / "tools" / "duell_sounds.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return _gen_sounds().with_owner(mod.SOUNDS)        # (0.2.24: the owner's edited sounds, tools/owner_sounds.py, as the build sees them)


def resolve(snd):
    by = {s["name"]: s for s in snd}
    for m in MULTIS + SPARE:
        for p in m["parts"]:
            if p["sound"] not in by:
                sys.exit("factory_multis: M%02d %s: no factory sound %r" % (m.get("slot", 0), m["name"], p["sound"]))
            s = by[p["sound"]]
            p["eng"], p["idx"] = ENGINES.index(s["engine"]), s["idx"]
            p["rate"] = part_rate(p, s)


def part_rate(p, s):
    """the step RATE a part's pattern plays at (b13-grid): ARP RATE for an ARP SEQ part, SEQ DIV for a plain pattern; the multi's value, else the
    sound's, else the default 1/16 (params.c: both PE(.., N_DIV, 2))"""
    st, sp, div = p.get("set", {}), s.get("p", {}), LISTS["N_DIV"]
    mode = st.get("P_AMODE", LISTS["N_AMODE"][sp.get("AMODE", 0)])
    if mode == "SEQ":
        return st.get("P_ARATE", div[sp.get("ARATE", 2)])
    return st.get("P_SDIV", div[sp.get("SDIV", 2)])


def check_grid(m):
    """b13-grid (owner, 2026-11-15: "disperse it over the same 16 notes as the other voice, so rolling in a change doesn't require such menu
    diving"): the parts with a pattern all step at one RATE; a slow pad is its notes held by ties on the partner's grid. -> the problem or None"""
    rates = {p["rate"] for p in m["parts"] if p.get("steps")}
    if len(rates) > 1:
        return "%s: its parts step at different RATEs (%s): put both on one grid (a held note: the note, then ties)" % (m["name"], ", ".join(
            "%s %s" % (p["sound"], p["rate"]) for p in m["parts"] if p.get("steps")))
    return None


_EDIT = {}


def edit_key(eng, label):
    """'E:CUT' on a part of engine eng -> 'P_E0 + k' (the engine's EDIT table, eng_*.c, read by tools/gen_duell_sounds.py)"""
    if not _EDIT:
        engines, _ = _gen_sounds().parse_engines()
        for i, e in engines.items():
            _EDIT[e["name"]] = {r[0]: k for k, r in enumerate(e["edit"])}
    labels = _EDIT.get(ENGINES[eng], {})
    if label not in labels:
        sys.exit("factory_multis: %s has no EDIT value %r (%s)" % (ENGINES[eng], label, ", ".join(labels)))
    return "P_E0 + %d" % labels[label]


# ---- the C table ------------------------------------------------------------------------------------------------------------------
def emit(path):
    lines = ["/* generated by tools/factory_multis.py: the factory multis built by tests/gen_factory_multis.c (do not edit) */",
             "static const multi_t MM[] = {"]
    for m in MULTIS:
        if m.get("kept"):
            continue
        if check_grid(m):
            sys.exit("factory_multis: " + check_grid(m))
        g = []
        for k, v in m.get("g", {}).items():
            g += [k, str(value(G_LIST, k, v))]
        split = note(m["split"]) + 1 if m.get("split") else 0
        lines.append('    {"%s", %d, %d, %d, %d, {%s}, {' % (m["name"], m["slot"] - 1, MODES[m["mode"]], m.get("xf", 0), split,
                                                         ", ".join(g + ["END"])))
        for p in m["parts"]:
            st = []
            for k, v in p.get("set", {}).items():
                if k.startswith("E:"):
                    st += [edit_key(p["eng"], k[2:]), str(v)]
                else:
                    st += [k, str(value(P_LIST, k, v))]
            steps = p.get("steps")
            if steps and check_steps(steps, bool(p.get("poly")), (("len", p["len"]) if p.get("len") else p.get("bars", 1))):
                sys.exit("factory_multis: %s: %s" % (m["name"], "; ".join(check_steps(steps, bool(p.get("poly")), (("len", p["len"]) if p.get("len") else p.get("bars", 1))))))
            n = len(steps.split()) if steps else 16
            bs = []                                     # (reel: b {P_id or "E:LABEL": value}: End B's value set by hand after the roll, as a player sets it at the B end; gen_factory_multis.c)
            for k, v in p.get("b", {}).items():
                bs += [edit_key(p["eng"], k[2:]) if k.startswith("E:") else k, str(value(P_LIST, k, v))]
            lines.append('        {%d, %d, "%s", {%s}, %s, %d, %d, %d, {%s}},' % (p["eng"], p["idx"], p["sound"], ", ".join(st + ["END"]),
                                                                             '"%s"' % steps if steps else "0", n, p.get("bseed", 0), p.get("amt", 0), ", ".join(bs + ["END"])))
        lines.append("    }},")
    lines.append("};")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n")


BOOT_H = """/* tools/factory_multis.py: no factory multis (the build of the generator itself) */
#define DF_TEST_MULTIS DUELL_TEST_MODE
#define DF_N 0u
static const uint8_t DF_SLOT[1] = {0};
static const uint8_t DF_KEY[1] = {255};
static const uint16_t DM_LEN[1] = {0};
static const uint16_t DM_AT[1] = {0};
static const uint8_t DM_REC[1] = {0};
static const uint8_t *dm_rec(uint32_t i, uint8_t *out) { (void)out; return DM_REC + i; }
"""


def _make(out):
    """builds the records of the list that are not `kept` into the folder `out` (the C tool's `build`); -> the sound table"""
    snd = sounds()
    resolve(snd)
    emit(GEN / "factory_multis_def.h")
    (GEN / "duell_multis.h").write_text(BOOT_H)
    exe = ROOT / "build" / "host" / "gen_factory_multis"
    exe.parent.mkdir(parents=True, exist_ok=True)
    cc = ["cc", "-O1", "-w", "-DDUELL_TEST_MODE=1", "-I" + str(GEN), "-Ibuild/gen", "-Ifirmware/src", "-Itests", '-DFELUCCA_VERSION="x"',
          "-o", str(exe), "tests/gen_factory_multis.c", "-lm"]
    if subprocess.run(cc, cwd=ROOT).returncode:
        sys.exit("factory_multis: tests/gen_factory_multis.c does not compile (run DUELL/gen_only.py first: build/gen)")
    if subprocess.run([str(exe), "build", str(out)], cwd=ROOT).returncode:
        sys.exit("factory_multis: the build failed")
    return snd


def build():
    snd = _make(DIR)
    want = {"M%02d.bin" % m["slot"] for m in MULTIS}
    for f in DIR.glob("M*.bin"):
        if f.name not in want:
            f.unlink()
            print("removed", f.name)
    check(snd)


def verify():
    """a rebuild from the list gives the committed records byte for byte (the records marked `kept` are not rebuilt: they are the source); nothing is written
    to tools/factory_multis. Since b8 this holds (End B AMOUNT included); this keeps it so."""
    import tempfile
    if os.name == "nt":                                 # (the record builder is a host program that includes <sys/wait.h>: not on Windows; CI and WSL run this)
        print("factory_multis: verify not run on Windows (tests/gen_factory_multis.c needs fork())")
        return True
    with tempfile.TemporaryDirectory() as tmp:
        _make(tmp)
        bad, n = [], 0
        for m in MULTIS:
            if m.get("kept"):
                continue
            name = "M%02d.bin" % m["slot"]
            made = Path(tmp) / name
            if not made.exists():
                bad.append("%s: not built" % name)
            elif made.read_bytes() != (DIR / name).read_bytes():
                a, b = made.read_bytes(), (DIR / name).read_bytes()
                at = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), min(len(a), len(b)))
                bad.append("%s: a rebuild differs from the committed record (%d B vs %d B, first difference at byte %d)" % (name, len(a), len(b), at))
            n += 1
    for b in bad:
        print("factory_multis: " + b)
    print("factory_multis: %d records rebuilt, %d differ from the committed ones" % (n, len(bad)))
    return not bad


# ---- checks -------------------------------------------------------------------------------------------------------------------------
def parts_of(b):
    """the (engine, factory index, part start) of both parts of record b (MU_VER 8), the end position (after the automation)"""
    np_, pos, out = b[1], MU_G_AT + 2 * b[2], []
    for _ in range(2):
        out.append((b[pos], b[pos + 1], pos))
        flags, nb = b[pos + 3], b[pos + 4]
        pos += 5 + nb + np_ + NX                        # engine, preset, AMOUNT, flags, End B's length; End B (morph.c MBV); the values; the slots
        pos += 8 + MU_STEP * sum(bin(x).count("1") for x in b[pos:pos + 8]) + (UPF_PK if flags & 1 else 0)
    return out, pos


def g_ids():
    core = re.sub(r"//[^\n]*", " ", re.sub(r"/\*.*?\*/", " ", (ROOT / "firmware" / "src" / "core.h").read_text(), flags=re.S))
    m = re.search(r"enum\s*\{\s*G_BPM\b(.*?)G_COUNT", core, re.S)
    names = ["G_BPM"] + re.findall(r"\b(G_\w+)\b", m.group(1))
    ids = {}
    for i, n in enumerate(names):
        ids.setdefault(n, i)
    for a, b in re.findall(r"#define\s+(G_\w+)\s+(G_\w+)\b", core):   # (the ids taken over under another name: G_DMDEP is G_SYNC, ..)
        if b in ids and a not in ids:
            ids[a] = ids[b]
    return ids


def stored_globals():
    """the global ids a multi stores, in order (multi.c MU_GLOBAL)"""
    g = g_ids()
    one = {g[n] for n in ("G_BPM", "G_SWING", "G_RTYPE", "G_RLOCUT", "G_PINGSPREAD", "G_DMDEP", "G_DMRATE", "G_DMODE", "G_SHPITCH", "G_SHMOD")}
    one |= set(range(g["G_DTIME"], g["G_CDEPTH"] + 1))
    return sorted(one)


def check_record(m, b, by_idx, P):
    slot, err = m["slot"], []
    if len(b) > REC_MAX or len(b) < MU_G_AT or b[0] != MU_VER or b[2] != len(stored_globals()):
        return ["M%02d: not a version %d record of at most %d bytes" % (slot, MU_VER, REC_MAX)]
    raw = b[8:20].split(b"\0")[0]
    if raw.decode("ascii", "replace") != m["name"] or any(not 32 <= c <= 126 for c in raw) or len(m["name"]) > NAME_MAX:
        err.append("M%02d: name is %r, expected %r" % (slot, raw, m["name"]))
    if b[4] != MODES[m["mode"]]:
        err.append("M%02d: MODE byte %d, expected %d (%s)" % (slot, b[4], MODES[m["mode"]], m["mode"]))
    parts, pos = parts_of(b)
    for t, (eng, idx, at) in enumerate(parts):
        have = by_idx.get((ENGINES[eng] if eng < len(ENGINES) else "?", idx))
        if have != m["parts"][t]["sound"]:
            err.append("M%02d part %d: engine %d sound %d is %r, expected %r" % (slot, t + 1, eng, idx, have, m["parts"][t]["sound"]))
        v = at + 5 + b[at + 4]                          # (the P_COUNT values follow the End B block and its length byte)
        if not b[at + 4]:
            err.append("M%02d part %d: no End B block" % (slot, t + 1))
        if b[v + P["P_FREED"]] - 64 not in (1, 2):
            err.append("M%02d part %d: the multimode filter's SLOPE is not 1 or 2" % (slot, t + 1))
        if b[v + P["P_DKSRC"]] - 64 not in (0, 1, 2, 3):          # (3 = OFF, 0.2.24: the default of a new sound)
            err.append("M%02d part %d: DUCK SRC is not PUMP / PART / MIDI / OFF" % (slot, t + 1))
    n = b[pos]
    if pos + 1 + 3 * n + 2 != len(b):
        err.append("M%02d: record length does not match its parts" % slot)
    else:
        split = b[-1]
        want = note(m["split"]) + 1 if m.get("split") else 0
        if not m.get("kept") and split != want:
            err.append("M%02d: SPLIT byte %d, expected %d" % (slot, split, want))
    gi = stored_globals().index(g_ids()["G_RLOCUT"])     # (MU_VER 8: only the stored globals, in id order)
    locut = b[MU_G_AT + 2 * gi] | b[MU_G_AT + 2 * gi + 1] << 8
    if locut != 75 and not m.get("owner"):          # (an owner's record keeps whatever he set)
        err.append("M%02d: reverb LOW CUT %d, not the default 75" % (slot, locut))
    return err


def p_ids():
    core = re.sub(r"//[^\n]*", " ", re.sub(r"/\*.*?\*/", " ", (ROOT / "firmware" / "src" / "core.h").read_text(), flags=re.S))
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    names = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(names)}


STEP_TOKEN = re.compile(r"(?P<rest>\.)|(?P<tie>-)|(?:n\d+(?:\+\d+){0,3}|[+-]?\d+)(?:v(?P<vel>\d+))?[AS]*")


def check_steps(steps, poly=False, bars=1):
    """T1: the problems of a SEQUENCER arp pattern as text (an empty list: it is fine): every token is a rest '.', a tie '-', a note
    ('+7', '-5', '0', or 'n60+64' absolute) with an optional 'vNN' velocity 1..127 then any 'A' accents; a tie needs a note before it
    (not a rest, not step 0); the step count is 8 or 16, or 12 with poly, or 32 with bars=2"""
    err, prev = [], None
    toks = steps.split()
    for i, tok in enumerate(toks):
        m = STEP_TOKEN.fullmatch(tok)
        if not m:
            err.append("step %d '%s': not a rest, a tie, or a note with an optional vNN then A" % (i + 1, tok))
            prev = "bad"
            continue
        if m.group("vel") is not None and not 1 <= int(m.group("vel")) <= 127:
            err.append("step %d '%s': velocity %s is not 1..127" % (i + 1, tok, m.group("vel")))
        if m.group("tie") and prev in (None, "rest"):
            err.append("step %d: tie without a note" % (i + 1))
        prev = "rest" if m.group("rest") else "note"
    allowed = [8, 16] + ([12] if poly else []) + ([32] if bars == 2 else [])
    if isinstance(bars, tuple):                     # (reel, 2026-11-10: a part with len=N says its own length, 1..64: a 7-step loop, a 6-bar pad at 1/1, a 4-bar written line)
        allowed = [bars[1]] if 1 <= bars[1] <= 64 else []
    if len(toks) not in allowed:
        err.append("the pattern has %d steps, not %s (12 needs poly=True, 32 needs bars=2)" % (len(toks), " or ".join(str(n) for n in allowed)))
    return err


def check_similar(entries):
    """No two multis alike (owner, 0.2.23: "no two multis near-duplicates"). entries: (slot, name, mode, (sound 1, sound 2), split,
    ((engine, category) of part 1, of part 2), owner). Alike: the same two sounds (either order); one sound in the same place with the same
    MODE and split; or the same kind: both parts of the same engines and categories (either order) in the same MODE. Returns (bad, allowed):
    the clashes as text; a pair with an owner multi (0.2.24: his are never dropped or changed) is `allowed`, reported and not a failure."""
    bad, allowed = [], []
    for i, a in enumerate(entries):
        for b in entries[i + 1:]:
            why = None
            if set(a[3]) == set(b[3]):
                why = "the same two sounds"
            elif any(a[3][t] == b[3][t] for t in (0, 1)) and a[2] == b[2] and a[4] == b[4]:
                why = "the same part %d sound (%s) in the same MODE and split" % (1 if a[3][0] == b[3][0] else 2, a[3][0] if a[3][0] == b[3][0] else a[3][1])
            elif sorted(a[5]) == sorted(b[5]) and a[2] == b[2]:
                why = "the same kind: %s + %s in the same MODE" % ("/".join(a[5][0]), "/".join(a[5][1]))
            if why:
                line = "M%02d %s and M%02d %s: %s" % (a[0], a[1], b[0], b[1], why)
                owner = (len(a) > 6 and a[6]) or (len(b) > 6 and b[6])
                (allowed if owner else bad).append(line + (" (allowed: the owner's)" if owner else ""))
    return bad, allowed


def selftest():
    """check_similar must catch each kind of pair, pass distinct ones, and let an owner pair through (reported)"""
    k = lambda e1, c1, e2, c2: ((e1, c1), (e2, c2))
    base = (1, "A", 2, ("REESE BASS", "SQUELCH"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), False)
    cases = [((2, "B", 2, ("SQUELCH", "REESE BASS"), 0, k("ANALOG", "BASS", "WAVE", "BASS"), False), 1, 0),      # the same two sounds, swapped
             ((2, "B", 2, ("REESE BASS", "DRAWBARS"), 0, k("WAVE", "BASS", "WAVE", "KEYS"), False), 1, 0),        # part 1's sound, same MODE and split
             ((2, "B", 2, ("GROWL BASS", "LADDER BASS"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), False), 1, 0),   # the same kind
             ((2, "B", 0, ("REESE BASS", "DRAWBARS"), 0, k("WAVE", "BASS", "WAVE", "KEYS"), False), 0, 0),        # the sound shared, another MODE
             ((2, "B", 2, ("TINE ROOM", "VELVET BOW"), 0, k("FM6", "KEYS", "ANALOG", "PAD"), False), 0, 0),       # nothing shared
             ((2, "B", 2, ("GROWL BASS", "SQUELCH"), 0, k("WAVE", "BASS", "ANALOG", "BASS"), True), 0, 1)]        # the owner's: allowed, reported
    ok = True
    for e, want_bad, want_allowed in cases:
        bad, allowed = check_similar([base, e])
        ok &= len(bad) == want_bad and len(allowed) == want_allowed
    print("factory_multis: selftest of the similarity check %s" % ("ok" if ok else "FAILED"))
    ok_steps = True
    n16 = lambda head: head + " ." * (16 - len(head.split()))
    step_cases = [(n16("0A - - 3v90A"), {}, 0),                       # a tie after a note, a velocity before the accent
                  (n16("0 . - 3"), {}, 1),                            # a tie after a rest
                  (n16("- 0"), {}, 1),                                # a tie at step 0
                  (n16("0 - -"), {}, 0),                              # a chain of ties
                  (n16("0v0"), {}, 1),                                # velocity under 1
                  (n16("0v128"), {}, 1),                              # velocity over 127
                  (n16("0v127 +7v1A n60+64v64A"), {}, 0),             # the bounds, offsets, absolute notes
                  (n16("0Av90"), {}, 1),                              # the accent before the velocity
                  (n16("0v"), {}, 1),                                 # a velocity without a number
                  (" ".join(["0"] * 8), {}, 0),                       # LEN 8
                  (" ".join(["0"] * 12), {}, 1),                      # LEN 12 without poly
                  (" ".join(["0"] * 12), dict(poly=True), 0),         # LEN 12 with poly
                  (" ".join(["0"] * 32), {}, 1),                      # LEN 32 without bars
                  (" ".join(["0"] * 32), dict(bars=2), 0),            # LEN 32 with bars=2
                  (" ".join(["0"] * 15), dict(poly=True, bars=2), 1)] # any other count
    for pat, kw, want in step_cases:
        got = len(check_steps(pat, **kw))
        if bool(got) != bool(want):
            print("factory_multis: selftest step case %r %r: %d problems, wanted %s" % (pat, kw, got, "some" if want else "none"))
            ok_steps = False
    print("factory_multis: selftest of the step rules %s" % ("ok" if ok_steps else "FAILED"))
    pt = lambda rate, steps=True: dict(sound="X", rate=rate, steps="0" if steps else None)   # (b13-grid: one RATE for the parts with a pattern)
    grid_cases = [((pt("1/16"), pt("1/16")), 0), ((pt("1/16"), pt("4BAR")), 1), ((pt("1/8"), pt("1/16", False)), 0)]
    ok_grid = all(bool(check_grid(dict(name="T", parts=list(ps)))) == bool(want) for ps, want in grid_cases)
    print("factory_multis: selftest of the one-grid rule %s" % ("ok" if ok_grid else "FAILED"))
    return ok and ok_steps and ok_grid


def check(snd=None):
    snd = snd or sounds()
    resolve(snd)
    by_idx = {(s["engine"], s["idx"]): s["name"] for s in snd}
    cat = {s["name"]: ("%s (was %d)" % (s["engine"], s["was"][0]) if s.get("was") else s["engine"], s["cat"]) for s in snd}   # (b22: a sound of an engine that was cut is another kind than its new engine's own)
    acid = {s["name"] for s in snd if s["engine"] == "ANALOG" and s["p"].get("E1") in (7, 8)}   # (b13-acid: the 303 voices are ACID in the sound itself, not by a part's WAVE)
    P = p_ids()
    err, entries = [], []
    if len({m["slot"] for m in MULTIS}) != len(MULTIS) or len({m["name"] for m in MULTIS + SPARE}) != len(MULTIS) + len(SPARE):
        err.append("two multis share a slot or a name (the spare ones counted)")
    if sum(1 for m in MULTIS if m.get("tribute")) > 3:
        err.append("more than three tribute multis (owner: at most 2 or 3)")
    for m in MULTIS:                                  # (T1: a pattern is 8 or 16 steps, or 12 on a part with poly=True (a polymeter on purpose), or 32 on a part with bars=2 (two bars): one token short drifts a 16th a bar against the other part, M16 had 15; and the step grammar: ties, velocities)
        for t, p in enumerate(m["parts"]):
            if p.get("steps"):
                err += ["M%02d part %d: %s" % (m["slot"], t + 1, e) for e in check_steps(p["steps"], bool(p.get("poly")), (("len", p["len"]) if p.get("len") else p.get("bars", 1)))]
    for m in MULTIS:
        f = DIR / ("M%02d.bin" % m["slot"])
        if not f.exists():
            err.append("M%02d: %s missing" % (m["slot"], f.name))
            continue
        b = f.read_bytes()
        err += check_record(m, b, by_idx, P)
        if not m.get("stress"):
            snds = (m["parts"][0]["sound"], m["parts"][1]["sound"])
            kinds = [cat[x] for x in snds]
            for t, p in enumerate(m["parts"]):      # (b8: an ANALOG part set to WAVE 7 ACID / 8 ACID SQR is another sound and another kind (ANALOG/ACID: a 303), not the saw bass it is loaded from)
                if p.get("set", {}).get("E:WAVE") in (7, 8) or (snds[t] in acid and "E:WAVE" not in p.get("set", {})):
                    snds, kinds[t] = (snds if snds[t] in acid else snds[:t] + ("%s+WAVE%d" % (snds[t], p["set"]["E:WAVE"]),) + snds[t + 1:]), (kinds[t][0], "ACID")
            entries.append((m["slot"], m["name"], b[4], snds, b[-1], tuple(kinds), bool(m.get("owner"))))
    was = {s["was"]: s["name"] for s in snd if s.get("was")}   # (b22: a spare record may hold the sound by the number it had on an engine that was cut)
    for m in SPARE:                                   # (the spare records exist and name their sounds)
        for t, p in enumerate(m["parts"]):
            if p.get("steps"):
                err += ["spare %s part %d: %s" % (m["name"], t + 1, e) for e in check_steps(p["steps"], bool(p.get("poly")), (("len", p["len"]) if p.get("len") else p.get("bars", 1)))]
        f = ROOT / "tests" / "scenes" / (m["scene"] + ".bin")
        if not f.exists():
            err.append("spare %s: %s missing" % (m["name"], f.name))
        else:
            parts, _ = parts_of(f.read_bytes())
            for t, (eng, idx, _at) in enumerate(parts):
                have = by_idx.get((ENGINES[eng], idx)) or was.get((eng, idx))
                if have is None and m["parts"][t].get("gone", ())[1:] == (eng, idx):   # (b23: the stored record plays a sound that left the list, `gone`: name, engine, index; built again it takes `sound`)
                    continue
                if have != m["parts"][t]["sound"]:
                    err.append("spare %s part %d: the record holds %r, the list says %r" % (m["name"], t + 1, have, m["parts"][t]["sound"]))
    sim, allowed = check_similar(entries)
    for e in err + sim + allowed:
        print("factory_multis:", e)
    print("factory_multis: %d multis checked, %d record problems, multi similarity: %d pairs of %d alike, %d allowed (the owner's); %d spare" % (
        len(MULTIS), len(err), len(sim), len(entries) * (len(entries) - 1) // 2, len(allowed), len(SPARE)))
    return not err and not sim


def listing():
    snd = sounds()
    resolve(snd)
    num = patch_numbers(snd)
    for m in MULTIS:
        print("M%02d %-12s %-6s %-5s %s + %s%s | %s" % (m["slot"], m["name"], m["mode"], "owner" if m.get("owner") else "kept" if m.get("kept") else "mine",
                                                       *("#%d %s" % (num[p["sound"]], p["sound"]) for p in m["parts"]),
                                                       "  split " + m["split"] if m.get("split") else "", m.get("what", "")))
    for m in SPARE:
        print("--  %-12s %-6s spare %s + %s | %s" % (m["name"], m["mode"], *("#%d %s" % (num[p["sound"]], p["sound"]) for p in m["parts"]), m.get("what", "")))


def patch_numbers(snd):
    """sound name -> #NN, from docs/PATCH_NUMBERS.md (the PATCHES list)"""
    out = {}
    for line in (ROOT.parent / "docs" / "PATCH_NUMBERS.md").read_text().splitlines():
        m = re.match(r"\|\s*(\d+)\s*\|\s*(.+?)\s*\|", line)
        if m:
            out[m.group(2).replace(" (NEW)", "")] = int(m.group(1))
    return out


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    os.chdir(ROOT)
    if cmd == "build":
        build()
        sys.exit(0 if check() else 1)
    if cmd == "check":
        sys.exit(0 if check() else 1)
    if cmd == "verify":
        sys.exit(0 if verify() else 1)
    if cmd == "selftest":
        sys.exit(0 if selftest() else 1)
    if cmd == "list":
        listing()
        sys.exit(0)
    sys.exit(__doc__)
