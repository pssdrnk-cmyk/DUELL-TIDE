# SPDX-License-Identifier: GPL-3.0-only
"""DUELL factory sounds: the data (tools/gen_duell_sounds.py validates it and writes build/gen/duell_sounds.h).

DUELL 1.0 (owner, 2026-10-21): the 128 factory sounds are the owner's bank, the records of tools/factory_bank.duell-patches.json as exported (no refinement,
no retuning, the names of the file), written here by tools/import_bank.py. The earlier recipe list (SOUND_RECIPES.md, the refinement passes) is in git history.
Every sound: engine, idx (its factory index within the engine: the identity favourites and the shadows use; APPEND-ONLY per engine), name, cat, p: the
parameters that differ from INIT (params.c TP defaults and the engine's EDIT defaults; E1..E8 are the engine's eight; MOD1..MOD8 are (SRC, DST, AMT)
matrix slots; extension slots as "<group> <label>"), bseed / bamt: End B (the roll's seed and the AMOUNT %). text=True (FX only): a texture or drone, TIDE's JOURNEY family TEXT (an FX without it is a one-shot). Edited here since End B became exact values
(tools/import_bank.py --write is switched off: it would rebuild only the 128 from the bank file and drop the sounds after it). The sounds after N_BASE are the fork's (#129 on).
End B as exact values (2026-10-29, tools/convert_endb.py; the format is tools/endb.py's = the patch record's End B block): bend {label: End B value} (where it differs from the Original),
bpin [labels] (marks of values set by hand), bfm [65 FM6 bytes of End B]. The seeds stay until the firmware reads the blocks.
"""

# CONVERT_TWIN: the engine filters of the earlier sound lists are the twin filter's already (tools/convert_twin.py, a second run is refused).
CONVERT_TWIN = 1

# N_BASE: the first 128 sounds are the bank (the patch slots' factory places); the sounds after them are LISTED after those (gen_duell_sounds.py, upreset.c UP_NXTRA):
# no browse place of the 128 moves when sounds are appended (the identity of a sound is still (engine, idx), append-only per engine)
N_BASE = 128
N_LATE = 163  # (2026-11-06) the sounds from this one on (#164 ..) are listed after every earlier one, in file order: an added sound never moves #125 .. #163 (MIDI bank 2 programs)

SOUNDS = [
    dict(engine='ANALOG', idx=2, name='BEHIVE', cat='BASS', bseed=58182,  # #1
         p={
            'ATK': 15, 'SUS': 127, 'REL': 44, 'LRATE': 51, 'LPHASE': 32, 'LD_FLT': 9, 'LD_AMP': 39, 'RES2': 33, 'DRV2': 61, 'KTRK': 13, 'TRANS': -12,
            'DIST': 19, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1, 'TWTYPE': 2, 'FREEA': 46, 'FREEB': 28, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 69, 'E2SUS': 0,
            'E2REL': 44, 'L2RATE': 23, 'CHRD': 9, 'VOIC': 1, 'LTRIG': 0, 'BLEND': -7, 'CUT2': 38, 'TRIM': 104, 'E2FLT': 6, 'L2FLT': 29, 'E2': 30,
            'E4': 4, 'E7': 48, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('CYCLE', 'RAT1', 55), 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0,
            'TWIN LFO1': -17, 'TWIN LFO2': 15, 'SUB LEVEL': 95, 'SUB WAVE': 1, 'CYCLE CURVE': -33, 'CYCLE SYNC': 1, 'CHOR': 30,
            'SPRD': 32,
         },
         bend={
            'ATK': 16, 'DEC': 72, 'SUS': 126, 'REL': 36, 'ED_SHP': 8, 'LRATE': 56, 'LPHASE': 30, 'LFADE': 8, 'LD_FLT': 2, 'LD_SHP': -4, 'LD_AMP': 44,
            'RES2': 34, 'DRV2': 64, 'KTRK': 6, 'DIST': 27, 'CHOR': 37, 'DLY': 3, 'REV': 7, 'DETUNE': 35, 'FREEA': 51, 'FREEB': 28, 'FREEC': 7,
            'M2AMT': 57, 'M3AMT': 23, 'E2ATK': 2, 'E2DEC': 61, 'E2SUS': 4, 'E2REL': 48, 'L2RATE': 17, 'L2PHASE': 5, 'L2FADE': 4, 'BLEND': -6,
            'CUT2': 36, 'E2FLT': 7, 'E2': 35, 'E3': 66, 'E4': 7, 'E7': 52, 'TWIN KTRK2': -8, 'TWIN ENV2': -3, 'TWIN LFO1': -25, 'TWIN LFO2': 14,
            'SUB LEVEL': 101, 'CYCLE RISE': 4, 'CYCLE FALL': 64, 'CYCLE CURVE': -39, 'AMPENV SATN': 2, 'FILTERENV FBLND': 8, 'FILTERENV FDRV': -7,
            'FILTERENV MRES': 4, 'CYCLE TCUT': 7, 'CYCLE PAN': -4, 'LFO2 TRES': -3, 'LFO2 MMODE': 2, 'LFO2 FBLND': -3,
         }),
    dict(engine='ANALOG', idx=16, name='FOLD BASS', cat='BASS', bseed=3697,  # #2
         p={
            'ATK': 0, 'DEC': 77, 'SUS': 114, 'REL': 51, 'RES2': 17, 'DRV2': 31, 'KTRK': 13, 'TRANS': -12, 'VOICE': 2, 'GLIDE': 46, 'GLMODE': 1,
            'TWTYPE': 1, 'FREEA': 44, 'FREEB': 10, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 77, 'E2SUS': 44, 'E2REL': 56, 'L2RATE': 27, 'L2WAVE': 1,
            'ITYPE': 3, 'IA': 46, 'IB': 100, 'EQHG': -4, 'EQHF': -8, 'CUT2': -7, 'DKDEP': 41, 'TRIM': 111, 'DKSRC': 0, 'E2FLT': 17, 'L2FLT': 4,
            'E1': 6, 'E2': 0, 'E3': 70, 'E7': 20, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('ENV2', 'INS A', 17), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1,
            'L2TRIG': 1, 'SUB LEVEL': 31, 'CYCLE RISE': 97, 'CYCLE FALL': 97,
         },
         bend={
            'ATK': 7, 'DEC': 73, 'SUS': 108, 'REL': 49, 'ED_SHP': 5, 'LRATE': 65, 'LPHASE': 7, 'LFADE': 4, 'LD_FLT': 8, 'LD_SHP': 5, 'LD_AMP': 7,
            'RES2': 9, 'DRV2': 39, 'KTRK': 14, 'DIST': 8, 'CHOR': 6, 'DLY': 2, 'REV': 3, 'DETUNE': 37, 'FREEB': 7, 'FREEC': 5, 'M2AMT': 21,
            'M3AMT': 14, 'M4AMT': 5, 'E2ATK': 8, 'E2DEC': 75, 'E2SUS': 41, 'E2REL': 52, 'L2RATE': 31, 'L2PHASE': 6, 'L2FADE': 4, 'IA': 45, 'IB': 108,
            'IC': 94, 'IMIX': 119, 'BLEND': 6, 'CUT2': -4, 'DKDEP': 37, 'E2FLT': 14, 'E2': 8, 'E3': 76, 'E4': 3, 'E7': 13, 'TWIN KTRK2': -4,
            'TWIN ENV2': -7, 'TWIN LFO1': 2, 'TWIN LFO2': 6, 'SUB LEVEL': 39, 'CYCLE RISE': 96, 'CYCLE FALL': 104, 'CYCLE CURVE': -8,
            'AMPENV SATN': -8, 'FILTERENV FBLND': 6, 'FILTERENV FDRV': -1, 'FILTERENV MRES': 2, 'CYCLE TCUT': 5, 'CYCLE PAN': 8, 'LFO2 TRES': 2,
            'LFO2 MMODE': -5, 'LFO2 FBLND': -7,
         }),
    dict(engine='ANALOG', idx=0, name='LADDER BASS', cat='BASS', bseed=26217,  # #3
         p={
            'DEC': 73, 'SUS': 108, 'REL': 54, 'KTRK': 13, 'TRANS': -12, 'VOICE': 2, 'FREEA': 24, 'FREEB': 8, 'FREED': 2, 'E2ATK': 32, 'E2DEC': 76,
            'E2SUS': 38, 'E2REL': 54, 'L2RATE': 27, 'L2WAVE': 1, 'TRIM': 96, 'E2FLT': 27, 'L2FLT': 4, 'E1': 6, 'E2': 6, 'E7': 24,
            'MOD1': ('AT', 'SAT', 14), 'MOD2': ('VEL', 'CUT', 6), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 31,
            'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 4, 'DEC': 77, 'SUS': 114, 'REL': 57, 'ED_SHP': -1, 'LRATE': 58, 'LPHASE': 8, 'LFADE': 4, 'LD_FLT': -1, 'LD_SHP': 2, 'LD_AMP': 8,
            'KTRK': 14, 'DIST': 7, 'CHOR': 2, 'DLY': 1, 'REV': 8, 'DETUNE': 41, 'FREEA': 28, 'FREEB': 11, 'FREEC': 5, 'M2AMT': 12, 'M3AMT': 14,
            'M4AMT': 3, 'E2ATK': 38, 'E2DEC': 79, 'E2SUS': 36, 'E2REL': 62, 'L2RATE': 22, 'L2PHASE': 2, 'L2FADE': 6, 'E2FLT': 21, 'E2': 12, 'E3': 66,
            'E4': 4, 'E7': 16, 'SUB LEVEL': 23, 'CYCLE RISE': 103, 'CYCLE FALL': 102, 'CYCLE CURVE': -3, 'AMPENV SATN': 5, 'FILTERENV MRES': -3,
            'CYCLE PAN': 2, 'LFO2 MMODE': 8,
         }),
    dict(engine='ANALOG', idx=3, name='RUBBER BAND', cat='BASS', bseed=46979,  # #4
         p={
            'ATK': 0, 'DEC': 82, 'SUS': 41, 'REL': 64, 'KTRK': 13, 'TRANS': -12, 'DIST': 22, 'REV': 6, 'VOICE': 2, 'FREEA': 27, 'FREEB': 20,
            'E2ATK': 0, 'E2DEC': 65, 'E2SUS': 0, 'E2REL': 65, 'L2RATE': 21, 'EQHG': -4, 'EQHF': -8, 'TRIM': 112, 'E2FLT': 37, 'L2FLT': 4, 'E1': 6,
            'E2': 0, 'E3': 25, 'E7': 18, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('VEL', 'CUT', 8), 'MOD3': ('CYCLE', 'FRES', 7), 'LTRIG': 1, 'L2TRIG': 1,
            'SUB LEVEL': 31, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 81,
         },
         bend={
            'ATK': 3, 'DEC': 83, 'SUS': 47, 'REL': 70, 'ED_SHP': 5, 'LRATE': 52, 'LPHASE': 6, 'LFADE': 6, 'LD_FLT': 8, 'LD_SHP': -7, 'LD_AMP': 1,
            'KTRK': 7, 'DIST': 18, 'CHOR': 4, 'DLY': 1, 'REV': 7, 'DETUNE': 37, 'FREEB': 23, 'FREEC': 5, 'M2AMT': 9, 'M3AMT': 9, 'M4AMT': 2,
            'E2ATK': 8, 'E2DEC': 61, 'E2SUS': 8, 'E2REL': 61, 'L2RATE': 16, 'L2PHASE': 1, 'L2FADE': 3, 'E2FLT': 43, 'E2': 8, 'E3': 18, 'E4': 1,
            'E7': 22, 'SUB LEVEL': 28, 'CYCLE RISE': 6, 'CYCLE FALL': 76, 'CYCLE CURVE': -2, 'AMPENV SATN': -3, 'FILTERENV MRES': -3, 'CYCLE PAN': 4,
            'LFO2 MMODE': 2,
         }),
    # b13-acid (2026-11-15, owner: "make the acid real"): was SQUELCH (a plain SAW: the 303 path never ran in the sound itself). The classic Chicago saw 303 on WAVE ACID:
    # one oscillator into ACID's diode ladder (voice.c acid_lad; b18: CUT 37 and E2FLT 26 put its harmonics within 2.5 dB of Open303's at the same 303 knobs), RES 90 (~70 %), ENV MOD ~50 %, filter decay tau ~270 ms
    # (E2DEC 98), 3 ms envelope attack, flat amp, short release, LEGATO + glide for the slides, dry (the echo comes from the multi). Open303 (Robin Schmidt, MIT) as ported in fm1-x0x bass303.c: cutoff knob 314 .. 2394 Hz, ENV MOD sweep 0.8 .. 4.6 octaves (Open303's measured mapping), filter decay a time constant of 200 .. 2000 ms, accent = the shortest decay, amp flat (tau 1230 ms), 1 ms release; no key tracking.
    # End B is the hand on the knobs: cutoff, resonance, env mod and decay up (the "Acid Tracks" ride).
    dict(engine='ANALOG', idx=4, name='SAW 303', cat='ACID', lcat='BASS', bseed=57877,  # #5 (b13-acid: was SQUELCH; the name keeps every browse number)
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'TRANS': -12, 'DIST': 0, 'DLY': 30, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 37, 'FREEB': 90, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 98, 'E2SUS': 0, 'E2REL': 98, 'TRIM': 104, 'E2FLT': 26,
            'E1': 7, 'E2': 0, 'E3': 0, 'E7': 0, 'MOD1': ('AT', 'SAT', 14), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 51, 'FREEB': 104, 'E2FLT': 32, 'E2DEC': 108}),
    # b13-acid (2026-11-15): was TIDAL SUB (a sine sub, no filter envelope). The deep, rubbery square 303 on WAVE ACSQ (Plastikman / hypnotic acid): the 303 square (eng_analog.c osc_acsq) into
    # ACID's diode ladder resting low (b18: CUT 34, within 2.5 dB of Open303's square), RES 84, little env mod (E2FLT 20, a 303 at ~35 %), the shortest decay (E2DEC 94 = tau 200 ms, the 303's minimum), flat amp, LEGATO + glide, dry. Open303 (Robin Schmidt, MIT) as ported in fm1-x0x bass303.c: cutoff knob 314 .. 2394 Hz, ENV MOD sweep 0.8 .. 4.6 octaves (Open303's measured mapping), filter decay a time constant of 200 .. 2000 ms, accent = the shortest decay, amp flat (tau 1230 ms), 1 ms release; no key tracking.
    # End B: cutoff, env mod and decay up (MORPH); TIDE rolls it from seed 19222 (x1.6 brighter, +1.2 dB, inside the audit's window).
    dict(engine='ANALOG', idx=1, name='SQUARE 303', cat='ACID', lcat='BASS', bseed=19222,  # #6 (b13-acid: was TIDAL SUB; the name keeps every browse number)
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'TRANS': -12, 'DIST': 0, 'DLY': 25, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 34, 'FREEB': 84, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 94, 'E2SUS': 0, 'E2REL': 94, 'TRIM': 103, 'E2FLT': 20,
            'E1': 8, 'E2': 0, 'E3': 0, 'E7': 0, 'MOD1': ('AT', 'SAT', 14), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 44, 'FREEB': 96, 'E2FLT': 26, 'E2DEC': 104}),
    dict(engine='FM6', idx=12, name='FM BASS 2', cat='BASS', bseed=13225,  # #7
         p={
            'LRATE': 30, 'LWAVE': 1, 'LD_FLT': 4, 'RES2': 21, 'KTRK': 0, 'TRANS': -12, 'REV': 6, 'VOICE': 2, 'TWTYPE': 1, 'FREEA': 51, 'FREEB': 4,
            'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 0, 'E2REL': 61, 'ITYPE': 1, 'IA': 40, 'IB': 127, 'IC': 112, 'IMIX': 90, 'EQHG': -4, 'EQHF': -8,
            'CUT2': -17, 'DKDEP': 51, 'DKSRC': 0, 'E2FLT': 17, 'E8': 41, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('ENV2', 'E3', 17),
            'MOD3': ('CYCLE', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 61, 'CYCLE RISE': 91, 'CYCLE FALL': 91,
         },
         bend={
            'ATK': 8, 'DEC': 7, 'SUS': 115, 'REL': 3, 'ED_SHP': -4, 'LRATE': 36, 'LPHASE': 6, 'LFADE': 6, 'LD_FLT': 9, 'LD_SHP': -6, 'LD_AMP': 8,
            'RES2': 14, 'DRV2': 8, 'KTRK': -2, 'DIST': 8, 'CHOR': 1, 'DLY': 1, 'REV': 3, 'DETUNE': 33, 'FREEA': 49, 'FREEB': 2, 'FREEC': 2,
            'M2AMT': 18, 'M3AMT': 3, 'E2ATK': 5, 'E2DEC': 70, 'E2SUS': 8, 'E2REL': 64, 'L2RATE': 56, 'L2PHASE': 7, 'L2FADE': 6, 'IA': 37, 'IB': 123,
            'IC': 108, 'IMIX': 82, 'BLEND': 1, 'CUT2': -15, 'DKDEP': 46, 'E2FLT': 10, 'E3': -8, 'E5': 6, 'E7': 2, 'TWIN KTRK2': -2, 'TWIN ENV2': 8,
            'TWIN LFO1': 1, 'TWIN LFO2': -3, 'SUB LEVEL': 62, 'CYCLE RISE': 83, 'CYCLE FALL': 83, 'CYCLE CURVE': -4, 'AMPENV SATN': -8,
            'FILTERENV FBLND': 2, 'FILTERENV FDRV': 3, 'FILTERENV MRES': 0, 'CYCLE TCUT': 7, 'CYCLE PAN': 4, 'LFO2 TRES': -4, 'LFO2 MMODE': 2,
            'LFO2 FBLND': -4,
         },
         bfm=[
            98, 94, 36, 97, 93, 96, 2, 6, 71, 95, 98, 45, 79, 98, 93, 98, 0, 1, 94, 97, 70, 98, 98, 98, 52, 0, 1, 95, 97, 25, 98, 98, 96, 97, 0, 98,
            93, 93, 36, 27, 96, 96, 3, 1, 74, 98, 37, 14, 47, 98, 98, 96, 0, 88, 99, 67, 95, 60, 50, 50, 50, 26, 2, 0, 1,
         ]),
    dict(engine='FM6', idx=11, name='FRETLESS', cat='BASS', bseed=1048, tamt=20,  # #8
         # tamt (b6, sound audit T2): its level rides on its decay; MUSICAL's AMOUNT 40 moved End B +3.2 dB (window +-2.5), 20: +2.2
         p={
            'KTRK': 0, 'TRANS': -12, 'DIST': 7, 'CHOR': 14, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1, 'FREEA': 47, 'FREEB': 8, 'E2ATK': 71, 'E2DEC': 87,
            'E2SUS': 41, 'E2REL': 51, 'L2RATE': 21, 'L2WAVE': 1, 'EQHG': -4, 'EQHF': -8, 'DKDEP': 14, 'TRIM': 120, 'DKSRC': 0, 'E2FLT': 27, 'L2FLT': 4,
            'E6': 2, 'E8': 43, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('ENV2', 'E3', 5), 'MOD3': ('CYCLE', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 57, 'DEC': 86, 'SUS': 106, 'REL': 53, 'ED_SHP': -1, 'LRATE': 61, 'LPHASE': 4, 'LFADE': 8, 'LD_FLT': -4, 'LD_SHP': 1, 'LD_AMP': 3,
            'KTRK': 8, 'DIST': 2, 'CHOR': 22, 'DLY': 4, 'REV': 4, 'DETUNE': 37, 'FREEA': 45, 'FREEB': 8, 'FREEC': 4, 'M2AMT': 1, 'M3AMT': -3,
            'M4AMT': 12, 'E2ATK': 70, 'E2DEC': 84, 'E2SUS': 37, 'E2REL': 57, 'L2RATE': 15, 'L2PHASE': 2, 'L2FADE': 1, 'DKDEP': 15, 'E2FLT': 25,
            'E3': 7, 'E5': -1, 'E7': 6, 'SUB LEVEL': 3, 'CYCLE RISE': 93, 'CYCLE FALL': 99, 'CYCLE CURVE': -1, 'AMPENV SATN': 6, 'FILTERENV MRES': 3,
            'CYCLE PAN': -6, 'LFO2 MMODE': -2,
         },
         bfm=[
            97, 95, 94, 98, 93, 98, 94, 3, 5, 96, 96, 93, 95, 98, 98, 98, 0, 1, 60, 34, 29, 46, 78, 72, 58, 4, 35, 54, 35, 34, 51, 98, 93, 89, 0, 59,
            53, 31, 35, 54, 89, 86, 71, 5, 81, 52, 34, 31, 53, 98, 93, 89, 0, 98, 99, 99, 99, 99, 50, 50, 50, 41, 4, 0, 3,
         ]),
    dict(engine='FM6', idx=0, name='SLAP DOCTOR', cat='BASS', bseed=10865,  # #9
         p={
            'KTRK': 0, 'TRANS': -12, 'DIST': 7, 'VOICE': 2, 'FREEA': 41, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 59, 'E2SUS': 0, 'E2REL': 56, 'L2RATE': 27,
            'L2WAVE': 1, 'EQHG': -4, 'EQHF': -8, 'DKDEP': 16, 'TRIM': 116, 'DKSRC': 0, 'E2FLT': 21, 'L2FLT': 4, 'E2': 1, 'E3': 10, 'E5': 24, 'E6': 3,
            'E8': 2, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('ENV2', 'E3', 11), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 41,
            'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 81,
         },
         bend={
            'ATK': 8, 'DEC': 92, 'SUS': 110, 'REL': 23, 'ED_SHP': 4, 'LRATE': 66, 'LPHASE': 3, 'LFADE': 7, 'LD_FLT': 2, 'LD_SHP': 4, 'LD_AMP': 5,
            'KTRK': -7, 'DIST': 0, 'CHOR': 5, 'DLY': 2, 'REV': 6, 'DETUNE': 46, 'FREEA': 43, 'FREEB': 4, 'FREEC': 1, 'M2AMT': 5, 'M3AMT': 13,
            'M4AMT': 5, 'E2ATK': 3, 'E2DEC': 56, 'E2SUS': 1, 'E2REL': 51, 'L2RATE': 35, 'L2PHASE': 5, 'L2FADE': 4, 'DKDEP': 23, 'E2FLT': 24, 'E3': 6,
            'E5': 27, 'E7': 8, 'SUB LEVEL': 48, 'CYCLE RISE': 6, 'CYCLE FALL': 79, 'CYCLE CURVE': -4, 'AMPENV SATN': 8, 'FILTERENV MRES': 0,
            'CYCLE PAN': 8, 'LFO2 MMODE': 4,
         },
         bfm=[
            98, 96, 95, 97, 98, 94, 94, 6, 4, 97, 95, 97, 97, 98, 98, 98, 0, 1, 93, 77, 54, 73, 95, 61, 41, 4, 73, 93, 51, 44, 72, 98, 93, 89, 0, 81,
            98, 64, 43, 77, 98, 68, 50, 4, 86, 97, 39, 26, 72, 98, 97, 93, 0, 98, 99, 99, 99, 99, 50, 50, 50, 34, 2, 0, 3,
         ]),
    # The four-operator bass of the Detroit records: patch ROUND BASS with its ratios moved up (MRAT 1), so the body is hollow (odd harmonics), a knock in front (CYCLE once on CUT) and a level
    # that falls a little (ENV2 on AMP: the patch's own envelope holds). Velocity opens the modulators. End B: the filter a little more open.
    dict(engine='FM6', idx=18, place=(2, 'ELASTIC BASS'), name='SOLID BASS', cat='BASS', bseed=63980, bamt=20,  # #10
         p={
            'TRANS': -12, 'VOICE': 2, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'KTRK': 10, 'E8': 2, 'E2': 2, 'E4': 1,
            'FREEA': 33, 'FREEB': 14, 'E2ATK': 0, 'E2DEC': 88, 'E2SUS': 0, 'E2REL': 50, 'E2FLT': 10, 'TRIM': 110, 'E3': 14, 'E5': 2,
            'MOD2': ('VEL', 'E3', 10), 'E1': 0, 'MOD3': ('CYCLE', 'CUT', 34), 'MOD4': ('ENV2', 'AMP', 12), 'CYCLE MODE': 1, 'CYCLE RISE': 0,
            'CYCLE FALL': 54,
         },
         bend={'FREEA': 43, 'E2FLT': 18, 'E3': 18}),
    # A 303 with a floor: the saw squelches at the played note, a sine an octave under it goes round the filter (SUB) and never moves. Slide and accent as SAW 303.
    # End B: much more open, a little room.
    dict(engine='ANALOG', idx=46, place=(2, 'FUZZ BASS'), name='SUB 303', cat='ACID', lcat='BASS', bseed=4431, bamt=20,  # #11
         p={
            'TRANS': 0, 'VOICE': 2, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0,
            'DLY': 20, 'GLIDE': 61, 'GLMODE': 1, 'FREEA': 42, 'FREEB': 108, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 102, 'E2SUS': 0, 'E2REL': 102,
            'E2FLT': 30, 'E1': 7, 'E2': 0, 'E3': 0, 'TRIM': 101, 'SUB LEVEL': 127,
         },
         bend={'FREEA': 43, 'FREEB': 114, 'E2FLT': 40, 'E2DEC': 110}),
    # Dub techno's soft floor: clean (DIRT 0), dark, a round push after every kick that is gone before the next, a second small one behind it (RUN 38); the band makes it breathe (ALIVE).
    # End B: the push hangs on longer (TAIL up).
    dict(engine='GROUND', idx=4, place=(3, 'ARP BASS'), name='DUB FLOOR', cat='BASS', bseed=42012, bamt=20,  # #12
         p={
            'ATK': 0, 'DEC': 100, 'SUS': 127, 'REL': 40, 'KTRK': 0, 'TRIM': 119, 'E1': 38, 'E2': 20, 'E3': 0, 'E4': 80, 'E5': 32,
            'MOD1': ('AT', 'SHP', 24), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E1': 20, 'E2': 24, 'E5': 58}),
    # Minimal acid without the drive: a square 303 an octave up whose cutoff wanders by itself (LFO 1 CHAOS), through a slow deep phaser and an echo. Hold one note and it keeps moving.
    # End B: more open, moves further.
    dict(engine='ANALOG', idx=39, place=(3, 'CARTRIDGE'), name='LIQUID 303', cat='ACID', lcat='BASS', bseed=15773, bamt=20,  # #13
         p={
            'TRANS': 0, 'VOICE': 2, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 40, 'KTRK': 0,
            'GLIDE': 61, 'GLMODE': 1, 'FREEA': 42, 'FREEB': 104, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 98, 'E2SUS': 0, 'E2REL': 98, 'E2FLT': 18, 'E1': 8,
            'E2': 0, 'E3': 0, 'LWAVE': 5, 'LRATE': 34, 'LD_FLT': 11, 'ITYPE': 6, 'IA': 26, 'IB': 70, 'IC': 60, 'IMIX': 90, 'DLY': 50, 'REV': 16,
            'TRIM': 100,
         },
         bend={'FREEA': 54, 'FREEB': 102, 'E2FLT': 20, 'LD_FLT': 17}),
    # Early deep house: one square almost closed (24 dB), a short soft opening at the front, a sine an octave under it, a breath of chorus. Round and quiet about it.
    # End B: the filter opens, a room, a wider chorus.
    dict(engine='ANALOG', idx=60, place=(5, 'WOW BASS'), name='SOFT SQUARE', cat='BASS', bseed=926, bamt=20,  # #14
         p={
            'TRANS': -12, 'VOICE': 2, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'ATK': 6, 'DEC': 84, 'SUS': 70, 'REL': 48, 'KTRK': 12,
            'E1': 1, 'E2': 0, 'E3': 0, 'FREEA': 34, 'FREEB': 14, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 72, 'E2SUS': 20, 'E2REL': 50, 'E2FLT': 9,
            'CHOR': 14, 'TRIM': 99, 'SUB LEVEL': 50,
         },
         bend={'FREEA': 46, 'E2FLT': 14, 'CHOR': 26, 'REV': 22}),
    # A reed blown by mouth: a narrow pulse through a dark 24 dB filter with a nasal bump at 1 kHz, a breath of noise at
    # the start, a pitch that scoops up into the note and a late tremolo. Mono, legato, long echo.
    dict(engine='ANALOG', idx=47, place=(6, 'BREADBIN'), name='MELODICA', cat='LEAD', lcat='BASS', bseed=4617, bamt=17,  # #15 (listed at its place: no number moves)
         p={
            'MOD6': ('KEY', 'AMP', -16), 'ATK': 56, 'DEC': 80, 'SUS': 108, 'REL': 54, 'KTRK': 30, 'DLY': 62, 'REV': 44, 'VOICE': 2, 'FREEA': 46, 'FREEB': 48, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 72, 'E2SUS': 0, 'E2REL': 50, 'L2RATE': 86, 'L2WAVE': 0, 'L2FADE': 86, 'EQMG': 8, 'EQMF': 0, 'EQMQ': 3, 'EQLG': -9, 'EQLF': 20, 'TRIM': 99,
            'E1': 'PWM', 'E2': 5, 'E3': 40, 'E4': 7, 'E5': 94, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 9), 'MOD3': ('ENV2', 'PITCH', -9),
            'MOD4': ('LFO2', 'AMP', 14), 'MOD5': ('ENV2', 'E4', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 52, 'REV': 60, 'DLY': 76, 'E4': 11,
         }),
    # A bass from an old tape: two detuned squares and a square an octave under them, a slow opening of the filter, the pitch swimming (the TAPE insert's wow alone: LFO 1 on PITCH took it out of tune under a chord).
    # End B: more open, more room.
    dict(engine='ANALOG', idx=58, place=(6, 'SID BASS'), name='FADED BASS', cat='BASS', bseed=926, bamt=20,  # #16
         p={
            'TRANS': -12, 'VOICE': 2, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'ATK': 34, 'DEC': 112, 'SUS': 56, 'REL': 72, 'KTRK': 20,
            'GLIDE': 45, 'GLMODE': 1, 'E1': 1, 'E2': 16, 'E3': 50, 'E4': 3, 'FREEA': 36, 'FREEB': 40, 'FREED': 2, 'E2ATK': 40, 'E2DEC': 108,
            'E2SUS': 0, 'E2REL': 80, 'E2FLT': 18, 'ITYPE': 9, 'IA': 104, 'IB': 50, 'IC': 72, 'IMIX': 127, 'LRATE': 54, 'LWAVE': 0, 'LD_FLT': 0,
            'REV': 14, 'TRIM': 100, 'SUB LEVEL': 70, 'SUB WAVE': 2, 'E5': 14, 'LD_SHP': 0, 'LD_PIT': 0,
         },
         bend={'FREEA': 42, 'E2FLT': 24, 'E2': 22, 'REV': 30}),
    dict(engine='ANALOG', idx=59, was=(6, 12), name='SYNC BASS', cat='BASS', bseed=60951,  # #17
         p={
            'DEC': 79, 'SUS': 102, 'REL': 44, 'RES2': 87, 'DRV2': 21, 'KTRK': 0, 'TRANS': -12, 'DIST': 31, 'VOICE': 2, 'GLIDE': 51, 'GLMODE': 1,
            'TWTYPE': 5, 'FREEA': 22, 'FREEB': 40, 'E2ATK': 0, 'E2SUS': 0, 'E2REL': 54, 'L2RATE': 30, 'L2WAVE': 1, 'EQHG': -4, 'EQHF': -8, 'CUT2': 40,
            'TRIM': 115, 'E2FLT': 31, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('VEL', 'CUT2', 6), 'MOD3': ('ENV2', 'E8', 17), 'MOD4': ('CYCLE', 'CUT', 7),
            'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 31, 'TWIN LFO2': 5, 'SUB LEVEL': 41, 'SUB WAVE': 2, 'CYCLE RISE': 41,
            'CYCLE FALL': 41, 'CYCLE SYNC': 1, 'E1': 5, 'E2': 0, 'E3': 85, 'E8': 7,
         },
         bend={
            'ATK': 4, 'DEC': 81, 'SUS': 107, 'REL': 51, 'ED_SHP': 6, 'LRATE': 56, 'LPHASE': 4, 'LFADE': 5, 'LD_FLT': 1, 'LD_SHP': 7, 'LD_AMP': 8,
            'RES2': 81, 'DRV2': 19, 'KTRK': -4, 'DIST': 36, 'CHOR': 2, 'DLY': 1, 'REV': 3, 'DETUNE': 41, 'FREEA': 23, 'FREEC': 3, 'M2AMT': 13,
            'M3AMT': 12, 'M4AMT': 14, 'E2ATK': 2, 'E2DEC': 74, 'E2SUS': 6, 'E2REL': 62, 'L2RATE': 25, 'L2PHASE': 6, 'L2FADE': 1, 'BLEND': -4,
            'CUT2': 45, 'E2FLT': 29, 'TWIN KTRK2': 8, 'TWIN ENV2': 35, 'TWIN LFO1': -8, 'TWIN LFO2': 6, 'SUB LEVEL': 35, 'CYCLE RISE': 37,
            'CYCLE FALL': 43, 'CYCLE CURVE': 5, 'AMPENV SATN': -3, 'FILTERENV FBLND': -6, 'FILTERENV FDRV': 6, 'FILTERENV MRES': -1, 'CYCLE TCUT': -2,
            'CYCLE PAN': 2, 'LFO2 TRES': -3, 'LFO2 MMODE': -2, 'LFO2 FBLND': -8,
         }),
    dict(engine='WHEEL', idx=0, name='PEDAL BASS', cat='BASS', bseed=14321,  # #18
         p={
            'DEC': 94, 'SUS': 127, 'REL': 44, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 0, 'TRANS': -12, 'DIST': 30, 'VOICE': 2, 'FREEA': 36,
            'FREEB': 4, 'E2ATK': 0, 'E2DEC': 62, 'E2SUS': 0, 'E2REL': 47, 'ITYPE': 9, 'IA': 18, 'IB': 90, 'IC': 40, 'EQHG': -4, 'EQHF': -8,
            'TRIM': 104, 'E2FLT': 11, 'E2SHP': 26, 'E1': 14, 'E3': -4, 'E4': -8, 'E6': 50, 'E7': 30, 'E8': 0, 'MOD1': ('AT', 'SAT', 14),
            'MOD2': ('CYCLE', 'CUT', 11), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 80, 'CYCLE CURVE': -21,
         },
         bend={
            'ATK': 2, 'DEC': 90, 'SUS': 124, 'REL': 47, 'ED_SHP': -2, 'LRATE': 13, 'LPHASE': 2, 'LFADE': 4, 'LD_FLT': 9, 'LD_SHP': -2, 'LD_AMP': 1,
            'KTRK': 3, 'DIST': 27, 'CHOR': 7, 'DLY': 3, 'REV': 6, 'DETUNE': 39, 'FREEA': 41, 'FREEB': 1, 'FREEC': 6, 'M2AMT': 18, 'M3AMT': 34,
            'E2ATK': 4, 'E2DEC': 54, 'E2SUS': 6, 'E2REL': 45, 'L2RATE': 66, 'L2PHASE': 6, 'L2FADE': 4, 'IA': 21, 'IB': 88, 'IC': 36, 'IMIX': 119,
            'E2FLT': 8, 'E3': -3, 'E4': -7, 'E6': 46, 'E7': 38, 'SUB LEVEL': 2, 'CYCLE RISE': 8, 'CYCLE FALL': 76, 'CYCLE CURVE': -15,
            'AMPENV SATN': -2, 'FILTERENV MRES': 3, 'CYCLE PAN': -4, 'LFO2 MMODE': 7,
         }),
    dict(engine='PHYS', idx=11, name='PLUCK BASS', cat='BASS', bseed=26514,  # #19
         p={
            'ATK': 0, 'SUS': 127, 'REL': 65, 'KTRK': 0, 'TRANS': -12, 'REV': 9, 'FREEA': 22, 'FREEB': 8, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 67,
            'E2SUS': 0, 'E2REL': 56, 'L2RATE': 27, 'L2WAVE': 1, 'ITYPE': 1, 'IA': 76, 'IB': 127, 'IC': 112, 'EQHG': -4, 'EQHF': -8, 'TRIM': 111,
            'E2FLT': 31, 'L2FLT': 4, 'E1': 1, 'E2': 41, 'E3': 47, 'E4': 118, 'E5': 41, 'E6': 127, 'E8': 11, 'MOD1': ('AT', 'SAT', 14),
            'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 5, 'DEC': 74, 'SUS': 119, 'REL': 68, 'ED_SHP': 5, 'LRATE': 67, 'LPHASE': 6, 'LFADE': 4, 'LD_FLT': -8, 'LD_SHP': -6, 'LD_AMP': 4,
            'KTRK': -3, 'DIST': 1, 'CHOR': 1, 'DLY': 1, 'REV': 3, 'DETUNE': 33, 'FREEA': 24, 'FREEB': 4, 'FREEC': 4, 'M2AMT': 3, 'M3AMT': 12,
            'E2ATK': 4, 'E2DEC': 65, 'E2SUS': 7, 'E2REL': 55, 'L2RATE': 35, 'L2PHASE': 6, 'L2FADE': 2, 'IA': 101, 'IB': 125, 'IC': 115, 'IMIX': 123,
            'E2FLT': 28, 'E2': 39, 'E3': 49, 'E4': 112, 'E5': 34, 'E6': 120, 'E7': 2, 'E8': 19, 'SUB LEVEL': 7, 'CYCLE RISE': 98, 'CYCLE FALL': 105,
            'CYCLE CURVE': -2, 'AMPENV SATN': -5, 'FILTERENV MRES': 4, 'CYCLE PAN': -4, 'LFO2 MMODE': 5,
         }),
    dict(engine='NOISE', idx=0, name='GEARBOX', cat='BASS', bseed=8726,  # #20
         p={
            'DEC': 73, 'SUS': 108, 'REL': 55, 'LWAVE': 3, 'LD_FLT': 7, 'RES2': 31, 'TRANS': -12, 'VOICE': 2, 'TWTYPE': 1, 'FREEA': 56, 'FREEB': 8,
            'E2ATK': 19, 'E2DEC': 76, 'E2SUS': 32, 'E2REL': 56, 'LSYNC': 8, 'EQHG': -4, 'EQHF': -8, 'CUT2': -11, 'DKDEP': 41, 'TRIM': 95, 'DKSRC': 0,
            'E2FLT': 0, 'E1': 3, 'E2': 0, 'E6': 48, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('VEL', 'CUT', 6), 'LTRIG': 1,
            'L2TRIG': 1, 'KTRK': 32, 'SUB LEVEL': 31, 'SUB WAVE': 2, 'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 8, 'DEC': 70, 'SUS': 106, 'REL': 62, 'ED_SHP': 3, 'LRATE': 66, 'LPHASE': 1, 'LFADE': 2, 'LD_FLT': 0, 'LD_SHP': 5, 'LD_AMP': 6,
            'RES2': 29, 'DRV2': 4, 'KTRK': 28, 'DIST': 2, 'CHOR': 8, 'DLY': 3, 'REV': 1, 'DETUNE': 42, 'FREEA': 55, 'FREEB': 10, 'FREEC': 3,
            'M2AMT': 15, 'M3AMT': 10, 'E2ATK': 15, 'E2DEC': 81, 'E2SUS': 35, 'E2REL': 52, 'L2RATE': 55, 'L2PHASE': 4, 'L2FADE': 8, 'BLEND': 2,
            'CUT2': -13, 'DKDEP': 45, 'E2FLT': -2, 'E2': 3, 'E7': 3, 'TWIN KTRK2': 6, 'TWIN ENV2': -4, 'TWIN LFO1': 6, 'TWIN LFO2': -3,
            'SUB LEVEL': 35, 'CYCLE RISE': 99, 'CYCLE FALL': 94, 'CYCLE CURVE': 3, 'AMPENV SATN': 6, 'FILTERENV FBLND': 4, 'FILTERENV FDRV': 1,
            'FILTERENV MRES': -3, 'CYCLE TCUT': -1, 'CYCLE PAN': -7, 'LFO2 TRES': -2, 'LFO2 MMODE': 4, 'LFO2 FBLND': 4,
         }),
    dict(engine='WAVE', idx=11, name='GROWL BASS', cat='BASS', bseed=27870,  # #21
         p={
            'DEC': 79, 'SUS': 127, 'REL': 56, 'LRATE': 32, 'LWAVE': 1, 'LD_FLT': 8, 'RES2': 31, 'DRV2': 21, 'KTRK': 0, 'TRANS': -12, 'DIST': 25,
            'VOICE': 2, 'GLIDE': 51, 'GLMODE': 1, 'TWTYPE': 5, 'FREEA': 21, 'FREEB': 12, 'E2ATK': 0, 'E2DEC': 73, 'E2SUS': 0, 'E2REL': 56,
            'L2SYNC': 4, 'LPOL': 1, 'CUT2': -7, 'DKDEP': 71, 'TRIM': 127, 'DKSRC': 0, 'E2FLT': 11, 'L2SHP': 19, 'E1': 20, 'E2': 40,
            'MOD1': ('AT', 'SAT', 14), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO1', 'E3', 13), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 62,
            'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 13, 'DEC': 73, 'SUS': 123, 'REL': 51, 'ED_SHP': 3, 'LRATE': 38, 'LPHASE': 4, 'LFADE': 5, 'LD_FLT': 11, 'LD_SHP': 6, 'LD_AMP': 2,
            'RES2': 27, 'DRV2': 15, 'KTRK': -5, 'DIST': 26, 'CHOR': 2, 'DLY': 4, 'REV': 2, 'DETUNE': 44, 'FREEB': 13, 'FREEC': 1, 'M2AMT': 10,
            'M3AMT': 10, 'M4AMT': 11, 'E2ATK': 3, 'E2DEC': 68, 'E2SUS': 4, 'E2REL': 53, 'L2RATE': 53, 'L2PHASE': 8, 'L2FADE': 4, 'BLEND': -8,
            'CUT2': -1, 'DKDEP': 66, 'E2FLT': 4, 'E2': 47, 'E3': 2, 'E4': 4, 'E6': 7, 'TWIN KTRK2': -5, 'TWIN ENV2': 3, 'TWIN LFO1': 7,
            'TWIN LFO2': -4, 'SUB LEVEL': 67, 'CYCLE RISE': 94, 'CYCLE FALL': 105, 'CYCLE CURVE': 6, 'AMPENV SATN': 3, 'FILTERENV FBLND': -3,
            'FILTERENV FDRV': -2, 'FILTERENV MRES': 3, 'CYCLE TCUT': -5, 'CYCLE PAN': -2, 'LFO2 TRES': -1, 'LFO2 MMODE': -8, 'LFO2 FBLND': -8,
         }),
    dict(engine='WAVE', idx=8, name='HARM BASS', cat='BASS', bseed=28664,  # #22
         p={
            'DEC': 79, 'SUS': 108, 'REL': 54, 'KTRK': 0, 'TRANS': -12, 'VOICE': 2, 'GLIDE': 51, 'GLMODE': 1, 'FREEA': 36, 'FREEB': 15, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 76, 'E2SUS': 25, 'E2REL': 56, 'L2RATE': 27, 'L2WAVE': 1, 'TRIM': 103, 'E2FLT': 21, 'E2SHP': 29, 'L2FLT': 4, 'E1': 2,
            'E2': 45, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('VEL', 'SHP', 13), 'MOD3': ('ENV2', 'E3', 11), 'MOD4': ('CYCLE', 'SHP', 11), 'LTRIG': 1,
            'L2TRIG': 1, 'SUB LEVEL': 70, 'CYCLE RISE': 100, 'CYCLE FALL': 100,
         },
         bend={
            'ATK': 14, 'DEC': 86, 'SUS': 116, 'REL': 61, 'ED_SHP': -4, 'LRATE': 58, 'LPHASE': 5, 'LFADE': 4, 'LD_FLT': -8, 'LD_SHP': 3, 'LD_AMP': 6,
            'KTRK': 7, 'DIST': 6, 'CHOR': 8, 'DLY': 3, 'REV': 4, 'DETUNE': 41, 'FREEB': 17, 'FREEC': 1, 'M2AMT': 12, 'M3AMT': 8, 'M4AMT': 18,
            'M5AMT': 34, 'M6AMT': 5, 'E2ATK': 1, 'E2DEC': 68, 'E2SUS': 20, 'E2REL': 57, 'L2RATE': 20, 'L2PHASE': 8, 'L2FADE': 4, 'E2FLT': 14, 'E2': 37,
            'E3': 5, 'E4': 7, 'E6': 2, 'SUB LEVEL': 67, 'CYCLE RISE': 102, 'CYCLE FALL': 104, 'CYCLE CURVE': -3, 'AMPENV SATN': -7,
            'FILTERENV MRES': 2, 'CYCLE PAN': -8, 'LFO2 MMODE': 2,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound; "a real sound"): was KICK BASS. Felucca's own factory preset WAVE ODD BASS
    # (eng_wave.c PRESETS, Leo Kuroshita / Hugelton Instruments, GPL-3.0) as the engine loads it; added only TRIM, AT, LFO triggers. End B from the seed.
    # b28: SPECTRAL COMB: every note starts with a phaser's sweep (FILTER ENV on POSITION).
    dict(engine='WAVE', idx=21, name='ODD BASS', cat='BASS', bseed=49890,  # #23 (listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 70, 'SUS': 90, 'REL': 30, 'KTRK': 0, 'DIST': 0, 'CHOR': 0, 'DLY': 10, 'REV': 10, 'VOICE': 2, 'E1': 3, 'E2': 50, 'E3': 0,
            'E4': 0, 'E5': 0, 'E6': 0, 'E7': 0, 'E8': 0, 'TRIM': 108, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'SAT', 14), 'E2ATK': 0, 'E2DEC': 78,
            'E2SUS': 0, 'E2REL': 60, 'MOD2': ('ENV2', 'E2', 60), 'WAVE SPECT': 6,
         }),
    dict(engine='WAVE', idx=12, name='REESE BASS', cat='BASS', bseed=2239,  # #24
         p={
            'ATK': 0, 'DEC': 79, 'SUS': 127, 'REL': 44, 'LRATE': 26, 'LWAVE': 1, 'LD_FLT': 8, 'LD_SHP': 13, 'RES2': 21, 'DRV2': 31, 'KTRK': 0,
            'TRANS': -12, 'DIST': 10, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1, 'TWTYPE': 1, 'FREEA': 46, 'FREEB': 8, 'E2ATK': 0, 'E2DEC': 69,
            'E2SUS': 0, 'E2REL': 56, 'L2RATE': 15, 'L2WAVE': 1, 'CUT2': -8, 'DKDEP': 41, 'TRIM': 110, 'DKSRC': 0, 'E2FLT': 11, 'E1': 18, 'E2': 20,
            'E6': 21, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO2', 'E6', 17), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 65,
            'CYCLE RISE': 90, 'CYCLE FALL': 90,
         },
         bend={
            'ATK': 6, 'DEC': 75, 'SUS': 126, 'REL': 38, 'ED_SHP': -4, 'LRATE': 19, 'LPHASE': 2, 'LFADE': 4, 'LD_FLT': 7, 'LD_SHP': 6, 'LD_AMP': 4,
            'RES2': 16, 'DRV2': 36, 'KTRK': 4, 'DIST': 15, 'CHOR': 4, 'DLY': 3, 'REV': 3, 'DETUNE': 37, 'FREEA': 45, 'FREEB': 9, 'FREEC': 7,
            'M2AMT': 2, 'M3AMT': 16, 'E2ATK': 6, 'E2DEC': 61, 'E2SUS': 8, 'E2REL': 50, 'L2RATE': 10, 'L2PHASE': 3, 'L2FADE': 4, 'BLEND': -4,
            'CUT2': -7, 'DKDEP': 38, 'E2FLT': 6, 'E2': 22, 'E3': 5, 'E4': 3, 'E6': 20, 'TWIN KTRK2': -7, 'TWIN ENV2': 2, 'TWIN LFO1': -3,
            'TWIN LFO2': -4, 'SUB LEVEL': 67, 'CYCLE RISE': 93, 'CYCLE FALL': 94, 'CYCLE CURVE': 6, 'AMPENV SATN': -4, 'FILTERENV FBLND': -3,
            'FILTERENV FDRV': -4, 'FILTERENV MRES': 4, 'CYCLE TCUT': 6, 'CYCLE PAN': -4, 'LFO2 TRES': -5, 'LFO2 MMODE': 2, 'LFO2 FBLND': 7,
         }),
    dict(engine='ANALOG', idx=19, name='DRIVEN SAW', cat='LEAD', bseed=53638,  # #25
         p={
            'ATK': 0, 'DEC': 71, 'SUS': 67, 'REL': 51, 'RES2': 17, 'DRV2': 71, 'DLY': 17, 'REV': 21, 'VOICE': 2, 'GLIDE': 46, 'GLMODE': 1,
            'TWTYPE': 3, 'FREEA': 71, 'FREEB': 18, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 31, 'E2REL': 51, 'CUT2': 11, 'TRIM': 105,
            'E2FLT': 47, 'E2': 37, 'E3': 107, 'E7': 17, 'MOD1': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'SUB LEVEL': 47,
            'SUB WAVE': 2, 'CYCLE RISE': 97, 'CYCLE FALL': 97, 'ED_FLT': 36,
         },
         bend={
            'ATK': 16, 'DEC': 84, 'SUS': 65, 'REL': 34, 'ED_SHP': -18, 'LRATE': 41, 'LPHASE': 4, 'LFADE': 16, 'LD_FLT': 1, 'LD_SHP': -10,
            'LD_AMP': 3, 'RES2': 35, 'DRV2': 62, 'KTRK': 45, 'DIST': 9, 'CHOR': 1, 'DLY': 36, 'REV': 37, 'DETUNE': 41, 'FREEA': 69, 'FREEB': 17,
            'FREEC': 11, 'M1AMT': -7, 'E2ATK': 15, 'E2DEC': 92, 'E2SUS': 44, 'E2REL': 46, 'L2RATE': 53, 'L2PHASE': 19, 'L2FADE': 13, 'BLEND': 9,
            'CUT2': 13, 'E2FLT': 58, 'E2': 42, 'E3': 91, 'E4': 14, 'E7': 28, 'TWIN KTRK2': 3, 'TWIN ENV2': -9, 'TWIN LFO1': -21, 'TWIN LFO2': -18,
            'SUB LEVEL': 29, 'CYCLE RISE': 112, 'CYCLE FALL': 82, 'CYCLE CURVE': -17, 'AMPENV SATN': 1, 'FILTERENV FBLND': -12,
            'FILTERENV FDRV': -19, 'FILTERENV MRES': 9, 'CYCLE TCUT': -17, 'CYCLE PAN': 2, 'LFO2 TRES': -14, 'LFO2 MMODE': -4, 'LFO2 FBLND': 4,
         }),
    dict(engine='ANALOG', idx=7, name='FUNFARE', cat='LEAD', bseed=63704,  # #26
         p={
            'ATK': 72, 'DEC': 79, 'SUS': 127, 'REL': 64, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'REV': 25, 'FREEA': 31, 'FREEB': 4, 'E2ATK': 87,
            'E2DEC': 91, 'E2SUS': 71, 'E2REL': 69, 'L2RATE': 87, 'L2WAVE': 1, 'L2FADE': 83, 'ITYPE': 8, 'IA': 40, 'IB': 80, 'IC': 20, 'IMIX': 70,
            'TRIM': 99, 'E2FLT': 37, 'L2PIT': 1, 'E2': 14, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'MOD3': ('CYCLE', 'CUT', 7),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 110, 'CYCLE FALL': 110,
         },
         bend={
            'ATK': 75, 'DEC': 90, 'SUS': 119, 'REL': 54, 'ED_SHP': 12, 'LRATE': 13, 'LPHASE': 19, 'LFADE': 9, 'LD_FLT': 18, 'LD_SHP': 13, 'LD_AMP': 1,
            'KTRK': 13, 'DIST': 17, 'CHOR': 3, 'DLY': 17, 'REV': 20, 'DETUNE': 55, 'FREEA': 34, 'FREEB': 8, 'FREEC': 1, 'M2AMT': -4, 'M3AMT': -9,
            'E2ATK': 90, 'E2DEC': 82, 'E2SUS': 63, 'E2REL': 56, 'L2RATE': 103, 'L2PHASE': 12, 'L2FADE': 93, 'IA': 29, 'IB': 95, 'IC': 13, 'IMIX': 55,
            'E2FLT': 50, 'E2': 5, 'E3': 63, 'E4': 13, 'E7': 19, 'SUB LEVEL': 8, 'CYCLE RISE': 109, 'CYCLE FALL': 114, 'CYCLE CURVE': -10,
            'AMPENV SATN': -3, 'FILTERENV MRES': -4, 'CYCLE PAN': 20, 'LFO2 MMODE': 6,
         }),
    # b13-acid (2026-11-15): was RAZORWIRE (a sync lead, one of four flat ANALOG leads). The screaming saw 303 (the Hardfloor / Josh Wink squelch): WAVE ACID, RES 118 (near the top,
    # never self-oscillating), ENV MOD at the 303's maximum (E2FLT 40; b18: CUT 34 on ACID's diode ladder, within 2 dB of Open303 dry), a little drive into the filter (DRV 24) and an overdrive after it (DIST 45: the pedal), decay tau ~300 ms,
    # flat amp, LEGATO + glide. Played where it sounds (TRANS 0): a 303 line an octave over the bass. Open303 (Robin Schmidt, MIT) as ported in fm1-x0x bass303.c: cutoff knob 314 .. 2394 Hz, ENV MOD sweep 0.8 .. 4.6 octaves (Open303's measured mapping), filter decay a time constant of 200 .. 2000 ms, accent = the shortest decay, amp flat (tau 1230 ms), 1 ms release; no key tracking. End B (TIDE rolls it from the seed): seed 45205, the one that opens it (x1.3 brighter, -1.2 dB) inside the audit's window.
    dict(engine='ANALOG', idx=6, name='SCREAM 303', cat='ACID', lcat='LEAD', bseed=45205,  # #27 (b13-acid: was RAZORWIRE; the name keeps every browse number)
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'DIST': 45, 'DLY': 35, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 34, 'FREEB': 118, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 100, 'E2SUS': 0, 'E2REL': 100, 'TRIM': 88, 'E2FLT': 40,
            'E1': 7, 'E2': 0, 'E3': 0, 'E7': 24, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 46, 'E2FLT': 44, 'E2DEC': 110, 'DIST': 60}),
    dict(engine='ANALOG', idx=17, name='SQUARE LEAD', cat='LEAD', bseed=64088,  # #28
         p={
            'ATK': 22, 'SUS': 57, 'REL': 73, 'LRATE': 40, 'LWAVE': 1, 'LD_FLT': 4, 'RES2': 107, 'DLY': 23, 'REV': 19, 'VOICE': 2, 'GLIDE': 61,
            'GLMODE': 1, 'TWTYPE': 1, 'FREEA': 44, 'FREEB': 40, 'E2ATK': 29, 'E2DEC': 86, 'E2SUS': 76, 'E2REL': 73, 'L2RATE': 30, 'L2WAVE': 1,
            'CUT2': 56, 'TRIM': 107, 'E1': 1, 'E2': 7, 'E3': 51, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 6), 'MOD3': ('CYCLE', 'CUT', 5),
            'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 17, 'TWIN LFO2': 4, 'CYCLE RISE': 97, 'CYCLE FALL': 97, 'ED_FLT': 42,
         },
         bend={
            'ATK': 10, 'DEC': 50, 'SUS': 49, 'REL': 76, 'ED_SHP': -20, 'LRATE': 30, 'LPHASE': 1, 'LFADE': 19, 'LD_FLT': -2, 'LD_SHP': 16,
            'LD_AMP': 4, 'RES2': 79, 'DRV2': 16, 'KTRK': 36, 'DIST': 16, 'CHOR': 18, 'DLY': 2, 'REV': 4, 'DETUNE': 49, 'FREEA': 57, 'FREEB': 30,
            'FREEC': 2, 'M2AMT': 20, 'M3AMT': 15, 'E2ATK': 30, 'E2DEC': 70, 'E2SUS': 86, 'E2REL': 61, 'L2RATE': 12, 'L2PHASE': 12, 'L2FADE': 8,
            'BLEND': -7, 'CUT2': 67, 'E2FLT': -13, 'E2': 2, 'E3': 57, 'E4': 9, 'E7': 21, 'TWIN KTRK2': 4, 'TWIN ENV2': -4, 'TWIN LFO1': -9,
            'TWIN LFO2': 5, 'SUB LEVEL': 3, 'CYCLE RISE': 113, 'CYCLE FALL': 95, 'CYCLE CURVE': -14, 'AMPENV SATN': -18, 'FILTERENV FBLND': 18,
            'FILTERENV FDRV': -3, 'FILTERENV MRES': 4, 'CYCLE TCUT': 12, 'CYCLE PAN': -3, 'LFO2 TRES': 4, 'LFO2 MMODE': 12, 'LFO2 FBLND': 20,
         }),
    dict(engine='ANALOG', idx=5, name='TORCH SONG', cat='LEAD', bseed=64073,  # #29
         p={
            'ATK': 44, 'SUS': 37, 'REL': 81, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'DIST': 7, 'CHOR': 38, 'REV': 51, 'VOICE': 2, 'GLIDE': 61,
            'GLMODE': 1, 'FREEA': 49, 'FREEB': 5, 'FREED': 2, 'E2ATK': 56, 'E2DEC': 88, 'E2SUS': 89, 'E2REL': 79, 'L2RATE': 87, 'L2WAVE': 1,
            'L2FADE': 86, 'TRIM': 113, 'E2FLT': 17, 'L2PIT': 1, 'E1': 2, 'E2': 7, 'E3': 32, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 6),
            'MOD3': ('CYCLE', 'CUT', 5), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 105, 'CYCLE FALL': 105, 'ED_FLT': 54,
         },
         bend={
            'ATK': 37, 'DEC': 87, 'SUS': 27, 'REL': 63, 'ED_SHP': -16, 'LRATE': 42, 'LPHASE': 3, 'LFADE': 11, 'LD_FLT': 13, 'LD_SHP': 4, 'LD_AMP': 4,
            'KTRK': 26, 'DIST': 27, 'CHOR': 57, 'DLY': 16, 'REV': 36, 'DETUNE': 28, 'FREEA': 45, 'FREEB': 10, 'FREEC': 1, 'M2AMT': 27, 'M3AMT': 15,
            'E2ATK': 64, 'E2DEC': 104, 'E2SUS': 81, 'E2REL': 78, 'L2RATE': 101, 'L2PHASE': 18, 'L2FADE': 96, 'E2FLT': 34, 'E2': 3, 'E3': 28,
            'E4': 15, 'E7': 5, 'SUB LEVEL': 1, 'CYCLE RISE': 95, 'CYCLE FALL': 98, 'CYCLE CURVE': 13, 'AMPENV SATN': -13, 'FILTERENV MRES': -5,
            'CYCLE PAN': -7, 'LFO2 MMODE': -16,
         }),
    dict(engine='ANALOG', idx=8, name='WALL OF SAW', cat='LEAD', bseed=10901, bamt=15,  # #30
         p={
            'ATK': 22, 'SUS': 127, 'REL': 76, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'CHOR': 64, 'DLY': 32, 'REV': 44, 'TWTYPE': 3, 'FREEA': 47,
            'FREEB': 4, 'E2ATK': 0, 'E2DEC': 79, 'E2SUS': 0, 'E2REL': 76, 'L2RATE': 18, 'SPRD': 51, 'ITYPE': 1, 'IA': 80, 'IB': 127, 'IC': 112,
            'BLEND': -16, 'CUT2': 56, 'TRIM': 85, 'E2FLT': 11, 'E2': 25, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7),
            'MOD3': ('LFO2', 'CUT', 2), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'CYCLE RISE': 110, 'CYCLE FALL': 110,
         },
         bend={
            'ATK': 41, 'DEC': 59, 'SUS': 121, 'REL': 91, 'ED_SHP': 2, 'LRATE': 32, 'LPHASE': 13, 'LFADE': 19, 'LD_FLT': -15, 'LD_SHP': 4, 'LD_AMP': 10,
            'RES2': 20, 'DRV2': 15, 'KTRK': 35, 'DIST': 4, 'CHOR': 60, 'DLY': 19, 'REV': 45, 'DETUNE': 49, 'FREEA': 50, 'FREEB': 5, 'FREEC': 19,
            'M2AMT': -2, 'M3AMT': -1, 'E2ATK': 14, 'E2DEC': 90, 'E2SUS': 15, 'E2REL': 57, 'L2RATE': 30, 'L2PHASE': 3, 'L2FADE': 10, 'IA': 97,
            'IB': 124, 'IC': 110, 'IMIX': 121, 'BLEND': -14, 'E2FLT': 3, 'E2': 31, 'E3': 57, 'E4': 2, 'E7': 1, 'TWIN KTRK2': -15, 'TWIN ENV2': -15,
            'TWIN LFO1': -7, 'TWIN LFO2': -17, 'SUB LEVEL': 10, 'CYCLE RISE': 121, 'CYCLE FALL': 101, 'CYCLE CURVE': -17, 'AMPENV SATN': 1,
            'FILTERENV FBLND': 1, 'FILTERENV FDRV': -18, 'FILTERENV MRES': 5, 'CYCLE TCUT': 3, 'CYCLE PAN': -17, 'LFO2 TRES': 18, 'LFO2 MMODE': -17,
            'LFO2 FBLND': -6,
         }),
    dict(engine='FM6', idx=1, name='HAN SOLO', cat='LEAD', bseed=62342,  # #31
         p={
            'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'DIST': 9, 'CHOR': 36, 'DLY': 28, 'REV': 19, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1, 'FREEA': 50,
            'FREEB': 8, 'E2ATK': 66, 'E2DEC': 91, 'E2SUS': 110, 'E2REL': 69, 'L2RATE': 87, 'L2WAVE': 1, 'L2FADE': 83, 'TRIM': 120, 'E2FLT': 0,
            'L2PIT': 1, 'E1': 16, 'E2': -1, 'E3': -1, 'E5': 20, 'E6': 3, 'E8': 3, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 5),
            'MOD3': ('ENV2', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 105, 'CYCLE FALL': 105,
         },
         bend={
            'ATK': 60, 'DEC': 78, 'SUS': 94, 'REL': 70, 'ED_SHP': 15, 'LRATE': 12, 'LPHASE': 11, 'LFADE': 14, 'LD_FLT': 7, 'LD_SHP': -7, 'LD_AMP': 3,
            'KTRK': 22, 'DIST': 17, 'CHOR': 42, 'DLY': 43, 'REV': 33, 'DETUNE': 20, 'FREEA': 45, 'FREEB': 8, 'FREEC': 3, 'M2AMT': 16, 'M3AMT': 10,
            'E2ATK': 71, 'E2DEC': 111, 'E2SUS': 90, 'E2REL': 52, 'L2RATE': 99, 'L2PHASE': 12, 'L2FADE': 62, 'E2FLT': 21, 'E2': -2, 'E3': -6,
            'E5': 21, 'E6': 4, 'E7': 1, 'SUB LEVEL': 4, 'CYCLE RISE': 90, 'CYCLE FALL': 98, 'CYCLE CURVE': 8, 'AMPENV SATN': -5, 'FILTERENV MRES': 0,
            'CYCLE PAN': -19, 'LFO2 MMODE': -20,
         },
         bfm=[
            50, 59, 45, 59, 96, 74, 75, 4, 68, 75, 51, 48, 47, 93, 82, 78, 5, 87, 61, 34, 34, 44, 92, 83, 77, 5, 70, 50, 44, 53, 76, 91, 99, 88, 9,
            88, 69, 55, 51, 72, 90, 85, 88, 8, 87, 56, 45, 39, 50, 98, 93, 91, 0, 97, 80, 60, 99, 60, 46, 50, 50, 21, 37, 6, 5,
         ]),
    # Two saws a few cents apart swell open slowly like brass and settle on a hump at 1.6 kHz, the pitch glides from note to note,
    # a slow vibrato comes in late, in a very large room. Mono.
    dict(engine='ANALOG', idx=55, place=(2, 'BRAZEN'), name='BLUE RAIN', cat='LEAD', bseed=4736, bamt=17,  # #32
         p={
            'EQMQ': 3, 'EQMF': 8, 'EQMG': 9, 'ATK': 62, 'DEC': 90, 'SUS': 112, 'REL': 94, 'KTRK': 34, 'CHOR': 34, 'DLY': 22, 'REV': 100, 'VOICE': 1, 'GLIDE': 70, 'GLMODE': 1,
            'FREEA': 36, 'FREEB': 60, 'FREED': 2, 'E2ATK': 86, 'E2DEC': 104, 'E2SUS': 74, 'E2REL': 92, 'E2FLT': 24, 'L2RATE': 86, 'L2WAVE': 0, 'L2FADE': 100, 'EQLG': -3,
            'EQLF': 18, 'TRIM': 86, 'E1': 'SAW', 'E2': 16, 'E3': 64, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'MOD3': ('LFO2', 'PITCH', 1), 'LTRIG': 1,
            'L2TRIG': 1,
         },
         bend={
            'FREEA': 40, 'E2': 22, 'CHOR': 54, 'E2FLT': 25,
         }),
    # A chord sampled and played back (after Inner City's "Good Life"): a plain minor triad, saw into square with an FM warp and its detuned twin, driven, then through the BIT CRUSHER as a sampler's grain.
    # ENV 2 bends the wave and opens the filter at the front only; velocity bends it further. `bend`: longer, wider, brighter.
    dict(engine='WAVE', idx=36, place=(3, 'PIXEL HERO'), name='SAMPLE CHORD', cat='KEYS', lcat='LEAD', bseed=8114, bamt=20,  # #33
         p={
            'CHRD': 4, 'VOIC': 0, 'ATK': 8, 'DEC': 76, 'SUS': 30, 'REL': 54, 'DIST': 44, 'KTRK': 24, 'CHOR': 44, 'DLY': 16, 'REV': 34, 'SPRD': 40,
            'FREEA': 62, 'FREEB': 10, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 66, 'E2SUS': 0, 'E2REL': 56, 'E2FLT': 34, 'ITYPE': 5, 'IA': 84, 'IB': 108,
            'IC': 102, 'IMIX': 127, 'TRIM': 123, 'E1': 0, 'E2': 30, 'E3': 8, 'E5': 2, 'E6': 42, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'E3', 24),
            'MOD3': ('ENV2', 'E3', 63), 'LTRIG': 1, 'L2TRIG': 1, 'EQLG': -3, 'EQLF': 8,
         },
         bend={
            'FREEA': 64, 'SUS': 48, 'CHOR': 84, 'REV': 54, 'E3': 24, 'TRIM': 122,
         }),
    # The high string of an old electronic organ: a pulse and its octave through a band-pass that follows the key, a slow
    # drift in the pulse width and pitch, a wide chorus. Polyphonic.
    dict(engine='ANALOG', idx=48, place=(6, 'BANSHEE'), name='VOX HUMANA', cat='LEAD', bseed=35897, bamt=17,  # #34
         p={
            'EQLF': 18, 'EQLG': -4, 'ATK': 68, 'DEC': 90, 'SUS': 127, 'REL': 90, 'KTRK': 63, 'CHOR': 84, 'REV': 62, 'FREEA': 50, 'FREEB': 16, 'FREEC': 56, 'FREED': 1,
            'LRATE': 84, 'LWAVE': 1, 'LD_PIT': 1, 'EQHG': -6, 'EQHF': -12, 'L2RATE': 50, 'L2WAVE': 1, 'TRIM': 110, 'E1': 'PWM', 'E2': 7, 'E3': 70, 'E5': 60, 'E8': 12,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 7), 'MOD3': ('LFO2', 'SHP', 20), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 50,
         },
         bend={
            'FREEA': 53, 'CHOR': 100, 'E3': 78,
         }),
    # A guitar held on feedback: no pick, a slow fade in, fuzz that keeps the level flat, and an overtone that creeps
    # up from the octave to the twelfth while the note lasts, louder as it comes (TRIM between a short note, a little soft, and a held one). Late vibrato, tape echo, mono.
    dict(engine='WAVE', idx=39, place=(6, 'OBOE-ISH'), name='LONG GUITAR', cat='LEAD', bseed=7363, bamt=17,  # #35
         p={
            'ATK': 80, 'DEC': 90, 'SUS': 127, 'REL': 88, 'KTRK': 40, 'DLY': 58, 'REV': 84, 'VOICE': 2, 'GLIDE': 58, 'GLMODE': 1, 'FREEA': 44, 'FREEB': 20, 'FREED': 1,
            'E2ATK': 104, 'E2DEC': 110, 'E2SUS': 127, 'E2REL': 86, 'L2RATE': 84, 'L2WAVE': 0, 'L2FADE': 104, 'ITYPE': 'FUZZ', 'IA': 90, 'IB': 76, 'IC': 90, 'IMIX': 127,
            'TRIM': 113, 'E1': 'RESO', 'E2': 0, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 6), 'MOD3': ('LFO2', 'PITCH', 1), 'MOD4': ('ENV2', 'SHP', 14), 'LTRIG': 1,
            'L2TRIG': 1,
         },
         bend={
            'FREEA': 50, 'E2': 12, 'REV': 104,
         }),
    dict(engine='WHEEL', idx=1, name='SMOKE RING', cat='LEAD', bseed=53342, bamt=11,  # #36
         p={
            'SUS': 47, 'REL': 51, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 31, 'DLY': 23, 'REV': 25, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 64, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 83, 'E2SUS': 51, 'L2RATE': 92, 'L2WAVE': 1, 'L2FADE': 76, 'TRIM': 114, 'E2FLT': 7,
            'E2SHP': 19, 'L2PIT': 1, 'E1': 13, 'E4': 1, 'E6': 30, 'E7': 55, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1,
            'L2TRIG': 1, 'CYCLE RISE': 100, 'CYCLE FALL': 100, 'ATK': 15, 'ED_FLT': 48,
         },
         bend={
            'ATK': 27, 'DEC': 82, 'SUS': 41, 'REL': 47, 'ED_SHP': -5, 'LRATE': 38, 'LPHASE': 6, 'LFADE': 6, 'LD_FLT': -3, 'LD_SHP': -5, 'LD_AMP': 12,
            'KTRK': 44, 'DIST': 9, 'CHOR': 13, 'DLY': 33, 'REV': 17, 'DETUNE': 39, 'FREEA': 72, 'FREEB': 8, 'FREEC': 1, 'M2AMT': 6, 'M3AMT': 14,
            'E2ATK': 12, 'E2DEC': 85, 'E2SUS': 62, 'E2REL': 54, 'L2RATE': 84, 'L2PHASE': 5, 'L2FADE': 67, 'E2FLT': 3, 'E3': 1, 'E4': 0, 'E6': 26,
            'E7': 68, 'SUB LEVEL': 9, 'CYCLE RISE': 105, 'CYCLE FALL': 112, 'CYCLE CURVE': 9, 'AMPENV SATN': -7, 'FILTERENV MRES': 1,
            'CYCLE PAN': -10, 'LFO2 MMODE': -13,
         }),
    dict(engine='PHYS', idx=0, name='PAN WHISTLE', cat='LEAD', bseed=35051,  # #37
         p={
            'ATK': 56, 'SUS': 57, 'REL': 70, 'LRATE': 32, 'LD_FLT': 4, 'KTRK': 31, 'CHOR': 19, 'DLY': 25, 'REV': 38, 'VOICE': 2, 'GLIDE': 51,
            'GLMODE': 1, 'FREEA': 61, 'FREEB': 8, 'E2ATK': 51, 'E2DEC': 81, 'E2SUS': 89, 'E2REL': 69, 'L2RATE': 87, 'L2WAVE': 1, 'L2FADE': 86,
            'ITYPE': 1, 'IA': 80, 'IB': 127, 'IC': 112, 'TRIM': 115, 'E2FLT': 7, 'L2PIT': 1, 'E2': 34, 'E3': 62, 'E4': 100, 'E5': 14, 'E6': 110,
            'E7': 110, 'E8': 40, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO1', 'E3', 5), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 103, 'CYCLE FALL': 103, 'ED_FLT': 42,
         },
         bend={
            'ATK': 52, 'DEC': 60, 'SUS': 46, 'REL': 91, 'ED_SHP': -9, 'LRATE': 18, 'LPHASE': 5, 'LFADE': 4, 'LD_FLT': -9, 'LD_SHP': 10, 'LD_AMP': 9,
            'KTRK': 50, 'DIST': 7, 'CHOR': 0, 'DLY': 21, 'REV': 36, 'DETUNE': 34, 'FREEA': 65, 'FREEB': 1, 'FREEC': 4, 'M2AMT': 6, 'M3AMT': 3,
            'E2ATK': 62, 'E2DEC': 68, 'E2SUS': 110, 'E2REL': 66, 'L2RATE': 105, 'L2PHASE': 11, 'L2FADE': 105, 'IA': 88, 'IB': 124, 'IC': 121,
            'IMIX': 113, 'E2FLT': 26, 'E2': 52, 'E3': 70, 'E4': 101, 'E5': 20, 'E6': 89, 'E7': 106, 'E8': 49, 'SUB LEVEL': 1, 'CYCLE RISE': 105,
            'CYCLE FALL': 85, 'CYCLE CURVE': 16, 'AMPENV SATN': 16, 'FILTERENV MRES': 7, 'CYCLE PAN': -1, 'LFO2 MMODE': 6,
         }),
    dict(engine='NOISE', idx=1, name='HORNET', cat='LEAD', bseed=33927, bamt=21,  # #38
         p={
            'ATK': 15, 'SUS': 127, 'REL': 59, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 63, 'DLY': 25, 'REV': 15, 'VOICE': 2, 'GLIDE': 61,
            'GLMODE': 1, 'FREEA': 61, 'FREEB': 12, 'FREEC': 11, 'E2ATK': 0, 'E2DEC': 79, 'E2SUS': 64, 'L2RATE': 87, 'L2WAVE': 1, 'L2FADE': 79,
            'TRIM': 91, 'E2FLT': 11, 'L2PIT': 1, 'E1': 2, 'E2': 0, 'E6': 112, 'E8': 84, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 97, 'CYCLE FALL': 97,
         },
         bend={
            'ATK': 27, 'DEC': 73, 'SUS': 122, 'REL': 66, 'ED_SHP': -12, 'LRATE': 2, 'LPHASE': 3, 'LFADE': 24, 'LD_FLT': 22, 'LD_SHP': -22, 'LD_AMP': 3,
            'KTRK': 38, 'DIST': 26, 'CHOR': 24, 'DLY': 50, 'REV': 37, 'DETUNE': 31, 'FREEA': 70, 'FREEB': 23, 'FREEC': 3, 'M2AMT': -13, 'E2ATK': 23,
            'E2DEC': 61, 'E2SUS': 65, 'E2REL': 57, 'L2RATE': 89, 'L2PHASE': 21, 'L2FADE': 80, 'E2FLT': -1, 'E2': 14, 'E7': 8, 'SUB LEVEL': 1,
            'CYCLE RISE': 77, 'CYCLE FALL': 73, 'CYCLE CURVE': -19, 'AMPENV SATN': -12, 'FILTERENV MRES': 15, 'CYCLE PAN': 25, 'LFO2 MMODE': -1,
         }),
    dict(engine='WAVE', idx=13, name='HOOVER', cat='LEAD', bseed=14898,  # #39
         p={
            'ATK': 22, 'DEC': 86, 'SUS': 127, 'REL': 73, 'LRATE': 32, 'LWAVE': 1, 'LD_FLT': 4, 'DIST': 13, 'CHOR': 89, 'REV': 25, 'TWTYPE': 3,
            'FREEA': 62, 'FREEB': 29, 'E2ATK': 0, 'E2DEC': 69, 'E2SUS': 0, 'E2REL': 56, 'L2RATE': 87, 'L2WAVE': 1, 'LPOL': 1, 'BLEND': -17, 'CUT2': 57,
            'TRIM': 112, 'E2FLT': 7, 'L2SHP': 16, 'E1': 19, 'E2': 50, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'PITCH', 5),
            'MOD3': ('LFO1', 'E6', 11), 'MOD4': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'CYCLE RISE': 97,
            'CYCLE FALL': 97,
         },
         bend={
            'ATK': 43, 'DEC': 97, 'SUS': 110, 'REL': 71, 'ED_SHP': -3, 'LRATE': 45, 'LPHASE': 10, 'LFADE': 15, 'LD_FLT': 16, 'LD_SHP': -8,
            'LD_AMP': 2, 'RES2': 11, 'DRV2': 8, 'KTRK': 16, 'DIST': 21, 'CHOR': 105, 'DLY': 5, 'REV': 24, 'DETUNE': 38, 'FREEA': 74, 'FREEC': 3,
            'M1AMT': 32, 'M3AMT': 3, 'M4AMT': 10, 'M5AMT': 8, 'E2ATK': 10, 'E2DEC': 49, 'E2SUS': 18, 'E2REL': 60, 'L2RATE': 84, 'L2PHASE': 15,
            'L2FADE': 14, 'BLEND': -4, 'CUT2': 34, 'E2FLT': -2, 'E2': 66, 'E3': 16, 'E4': 19, 'E6': 5, 'TWIN KTRK2': 17, 'TWIN ENV2': 11,
            'TWIN LFO1': 14, 'TWIN LFO2': -18, 'SUB LEVEL': 10, 'CYCLE RISE': 90, 'CYCLE FALL': 92, 'CYCLE CURVE': -16, 'AMPENV SATN': 20,
            'FILTERENV FBLND': -14, 'FILTERENV FDRV': -1, 'FILTERENV MRES': -2, 'CYCLE TCUT': -19, 'CYCLE PAN': 19, 'LFO2 TRES': 13,
            'LFO2 MMODE': -18, 'LFO2 FBLND': -9,
         }),
    # b28: SPECTRAL SING: a harmonic sings over the note and falls to its sixth (FILTER ENV on POSITION).
    dict(engine='WAVE', idx=19, name='LICORICE', cat='LEAD', bseed=14800,  # #40
         p={
            'ATK': 50, 'SUS': 37, 'REL': 65, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'DLY': 14, 'REV': 34, 'VOICE': 2, 'GLIDE': 51, 'GLMODE': 1,
            'FREEA': 61, 'FREEB': 11, 'E2ATK': 0, 'E2DEC': 78, 'E2SUS': 0, 'E2REL': 59, 'TRIM': 121, 'E2FLT': 11, 'E1': 3, 'E2': 37,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'SHP', 11), 'MOD3': ('ENV2', 'E2', 45), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'ED_FLT': 54, 'WAVE SPECT': 14,
         },
         bend={
            'ATK': 30, 'DEC': 55, 'SUS': 34, 'REL': 75, 'ED_SHP': 14, 'LRATE': 22, 'LPHASE': 12, 'LFADE': 12, 'LD_FLT': 17, 'LD_SHP': -12,
            'LD_AMP': 5, 'KTRK': 17, 'DIST': 20, 'CHOR': 20, 'DLY': 31, 'REV': 25, 'DETUNE': 35, 'FREEA': 52, 'FREEB': 9, 'FREEC': 3, 'M2AMT': 3,
            'M3AMT': 6, 'E2ATK': 6, 'E2DEC': 72, 'E2SUS': 19, 'E2REL': 77, 'L2RATE': 52, 'L2PHASE': 19, 'L2FADE': 12, 'E2FLT': -2, 'E2': 22,
            'E3': 16, 'E4': 9, 'E6': 10, 'SUB LEVEL': 2, 'CYCLE RISE': 86, 'CYCLE FALL': 90, 'CYCLE CURVE': 18, 'AMPENV SATN': -10,
            'FILTERENV MRES': 10, 'CYCLE PAN': -15, 'LFO2 MMODE': -8,
         }),
    dict(engine='WAVE', idx=18, name='PURPLE FLUTE', cat='LEAD', bseed=29345,  # #41
         p={
            'ATK': 59, 'SUS': 57, 'REL': 71, 'LRATE': 17, 'LWAVE': 1, 'LD_SHP': 7, 'DLY': 27, 'REV': 39, 'VOICE': 2, 'GLIDE': 51, 'GLMODE': 1,
            'FREEA': 56, 'FREEB': 12, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 0, 'E2REL': 59, 'L2RATE': 88, 'L2FADE': 86, 'TRIM': 115, 'E2FLT': 7,
            'L2FLT': 5, 'E1': 25, 'E2': 10, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('ENV2', 'E2', 17), 'LTRIG': 1,
            'L2TRIG': 1, 'CYCLE RISE': 103, 'CYCLE FALL': 103, 'ED_FLT': 42,
         },
         bend={
            'ATK': 78, 'DEC': 62, 'SUS': 41, 'REL': 62, 'ED_SHP': -6, 'LRATE': 32, 'LPHASE': 4, 'LFADE': 16, 'LD_FLT': -14, 'LD_SHP': 20,
            'LD_AMP': 8, 'KTRK': 24, 'DIST': 1, 'CHOR': 14, 'DLY': 13, 'REV': 50, 'DETUNE': 32, 'FREEA': 49, 'FREEB': 23, 'FREEC': 1, 'M2AMT': 22,
            'M3AMT': -1, 'M4AMT': 6, 'E2ATK': 11, 'E2DEC': 83, 'E2SUS': 8, 'E2REL': 60, 'L2RATE': 74, 'L2PHASE': 15, 'L2FADE': 91, 'E2FLT': 16,
            'E2': 3, 'E3': 15, 'E4': 13, 'E6': 2, 'SUB LEVEL': 2, 'CYCLE RISE': 101, 'CYCLE FALL': 86, 'CYCLE CURVE': -20, 'AMPENV SATN': 18,
            'FILTERENV MRES': -8, 'CYCLE PAN': 5, 'LFO2 MMODE': 16,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound; "a real sound"): was SCREAMER. Felucca's own factory preset WAVE SAW PAD
    # (eng_wave.c PRESETS, Leo Kuroshita / Hugelton Instruments, GPL-3.0) as the engine loads it; added only TRIM, AT, LFO triggers. End B from the seed.
    # b28: SPECTRAL DRIFT: every harmonic rises and falls on a way of its own while LFO 2 walks POSITION (4 bars); the plain saw pad no longer stands still.
    dict(engine='WAVE', idx=22, name='SAW PAD', cat='PAD', lcat='LEAD', bseed=63541,  # #42 (listed at its place: no number moves)
         p={
            'ATK': 40, 'DEC': 90, 'SUS': 100, 'REL': 70, 'KTRK': 0, 'DIST': 0, 'CHOR': 40, 'DLY': 20, 'REV': 50, 'E1': 0, 'E2': 64, 'E3': 0, 'E4': 0,
            'E5': 0, 'E6': 9, 'E7': 0, 'E8': 0, 'TRIM': 110, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12), 'L2RATE': 28, 'L2WAVE': 1, 'L2SYNC': 1,
            'MOD2': ('LFO2', 'E2', 63), 'WAVE SPECT': 10,
         }),
    dict(engine='WAVE', idx=7, name='SYNC LEAD', cat='LEAD', bseed=18235,  # #43
         p={
            'ATK': 0, 'DEC': 75, 'SUS': 47, 'REL': 69, 'LRATE': 50, 'LWAVE': 1, 'LD_FLT': 7, 'DIST': 13, 'DLY': 32, 'REV': 19, 'VOICE': 2,
            'GLIDE': 61, 'GLMODE': 1, 'FREEA': 61, 'FREEB': 15, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 86, 'E2SUS': 0, 'E2REL': 73, 'L2RATE': 87,
            'L2WAVE': 1, 'L2FADE': 86, 'L2PIT': 1, 'E4': 30, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'E4', 26), 'MOD3': ('ENV2', 'E6', 11),
            'MOD4': ('CYCLE', 'SHP', 17), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 91, 'CYCLE FALL': 91, 'ED_FLT': 48, 'TRIM': 120,
         },
         bend={
            'ATK': 17, 'DEC': 59, 'SUS': 44, 'REL': 65, 'ED_SHP': 4, 'LRATE': 54, 'LPHASE': 5, 'LFADE': 15, 'LD_FLT': 24, 'LD_SHP': -9, 'LD_AMP': 5,
            'KTRK': 35, 'DIST': 15, 'CHOR': 21, 'DLY': 41, 'REV': 32, 'DETUNE': 25, 'FREEA': 70, 'FREEB': 8, 'FREEC': 11, 'M2AMT': 27, 'M3AMT': 15,
            'M4AMT': 21, 'E2ATK': 2, 'E2DEC': 83, 'E2SUS': 13, 'E2REL': 79, 'L2RATE': 100, 'L2PHASE': 21, 'L2FADE': 90, 'E2FLT': -16, 'E2': 6,
            'E3': 1, 'E4': 39, 'E6': 6, 'SUB LEVEL': 17, 'CYCLE RISE': 105, 'CYCLE FALL': 109, 'CYCLE CURVE': 12, 'AMPENV SATN': 8,
            'FILTERENV MRES': 1, 'CYCLE PAN': -20, 'LFO2 MMODE': 11,
         }),
    dict(engine='ANALOG', idx=10, name='EMBER GLOW', cat='PAD', bseed=44167,  # #44
         p={
            'ATK': 86, 'SUS': 127, 'REL': 105, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 7, 'RES2': 61, 'KTRK': 27, 'CHOR': 32, 'REV': 44, 'TWTYPE': 1,
            'FREEA': 47, 'FREEB': 8, 'FREED': 2, 'E2ATK': 92, 'E2DEC': 105, 'E2SUS': 70, 'E2REL': 101, 'L2RATE': 15, 'ITYPE': 1, 'IA': 80, 'IB': 127,
            'IC': 112, 'CUT2': 51, 'TRIM': 80, 'E2FLT': 17, 'E2': 9, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT2', 9),
            'MOD3': ('LFO2', 'CUT', 3), 'MOD4': ('LFO2', 'E2', 3), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN LFO2': -11, 'CYCLE RISE': 113,
            'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 72, 'DEC': 68, 'SUS': 107, 'REL': 120, 'ED_SHP': 1, 'LRATE': 11, 'LPHASE': 7, 'LFADE': 6, 'LD_FLT': 26, 'LD_SHP': 1, 'LD_AMP': 12,
            'RES2': 52, 'DRV2': 31, 'KTRK': 43, 'DIST': 16, 'CHOR': 1, 'DLY': 17, 'REV': 76, 'DETUNE': 52, 'FREEA': 46, 'FREEB': 17, 'FREEC': 10,
            'M2AMT': 15, 'M3AMT': -8, 'M4AMT': 17, 'E2ATK': 116, 'E2DEC': 109, 'E2SUS': 38, 'E2REL': 114, 'L2RATE': 2, 'L2PHASE': 4, 'L2FADE': 23,
            'IA': 77, 'IB': 97, 'IC': 80, 'IMIX': 117, 'BLEND': 13, 'CUT2': 45, 'E2FLT': 7, 'E2': 3, 'E3': 48, 'E4': 2, 'E7': 21, 'TWIN KTRK2': -4,
            'TWIN ENV2': 4, 'TWIN LFO1': -30, 'TWIN LFO2': 9, 'SUB LEVEL': 13, 'CYCLE CURVE': -3, 'AMPENV SATN': 10, 'FILTERENV FBLND': -8,
            'FILTERENV FDRV': -27, 'FILTERENV MRES': -3, 'CYCLE TCUT': -19, 'CYCLE PAN': -12, 'LFO2 TRES': 19, 'LFO2 MMODE': 21, 'LFO2 FBLND': -15,
         }),
    dict(engine='ANALOG', idx=9, name='SILK CHORUS', cat='PAD', bseed=33289,  # #45
         p={
            'ATK': 15, 'DEC': 127, 'SUS': 102, 'REL': 101, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 17, 'CHOR': 102, 'REV': 25, 'FREEA': 51,
            'FREEB': 5, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 127, 'E2SUS': 89, 'E2REL': 101, 'L2RATE': 57, 'L2WAVE': 1, 'TRIM': 88, 'E2FLT': 7,
            'L2SHP': 38, 'E1': 4, 'E2': 0, 'E3': 0, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 2,
         },
         bend={
            'ATK': 41, 'DEC': 103, 'SUS': 101, 'REL': 113, 'ED_SHP': 18, 'LRATE': 52, 'LPHASE': 5, 'LFADE': 33, 'LD_FLT': 26, 'LD_SHP': 24,
            'LD_AMP': 8, 'KTRK': -12, 'DIST': 25, 'CHOR': 101, 'DLY': 22, 'REV': 18, 'DETUNE': 20, 'FREEA': 67, 'FREEB': 8, 'FREEC': 15, 'M2AMT': -7,
            'M3AMT': 21, 'E2ATK': 32, 'E2DEC': 113, 'E2SUS': 85, 'E2REL': 103, 'L2RATE': 33, 'L2PHASE': 7, 'L2FADE': 3, 'E2FLT': 34, 'E2': 9,
            'E3': 14, 'E4': 5, 'E7': 29, 'SUB LEVEL': 15, 'CYCLE CURVE': 14, 'AMPENV SATN': 30, 'FILTERENV MRES': -4, 'CYCLE PAN': -24,
            'LFO2 MMODE': 27,
         }),
    dict(engine='ANALOG', idx=11, name='VELVET BOW', cat='PAD', bseed=34517,  # #46
         p={
            'ATK': 76, 'SUS': 127, 'REL': 88, 'LRATE': 27, 'KTRK': 17, 'CHOR': 108, 'REV': 38, 'FREEA': 43, 'FREEB': 4, 'E2ATK': 90, 'E2DEC': 101,
            'E2SUS': 108, 'E2REL': 88, 'L2RATE': 65, 'L2WAVE': 1, 'TRIM': 89, 'E2FLT': 17, 'L2SHP': 26, 'E1': 4, 'E2': 8, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO1', 'CUT', 4), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1,
            'LSYNC': 2,
         },
         bend={
            'ATK': 43, 'DEC': 69, 'SUS': 123, 'REL': 82, 'ED_SHP': 4, 'LRATE': 22, 'LPHASE': 1, 'LFADE': 25, 'LD_FLT': -29, 'LD_SHP': -30, 'LD_AMP': 3,
            'KTRK': 37, 'DIST': 34, 'CHOR': 96, 'DLY': 14, 'REV': 32, 'DETUNE': 69, 'FREEA': 45, 'FREEB': 9, 'FREEC': 10, 'M2AMT': 39, 'M3AMT': -3,
            'M4AMT': 4, 'E2ATK': 65, 'E2DEC': 112, 'E2SUS': 92, 'E2REL': 108, 'L2RATE': 40, 'L2PHASE': 6, 'L2FADE': 31, 'E2FLT': 49, 'E2': 7, 'E3': 62,
            'E4': 3, 'E7': 22, 'SUB LEVEL': 17, 'CYCLE CURVE': 25, 'AMPENV SATN': -34, 'FILTERENV MRES': -5, 'CYCLE PAN': -19, 'LFO2 MMODE': 25,
         }),
    dict(engine='FM6', idx=2, name='GLASS HALL', cat='PAD', bseed=1100,  # #47
         p={
            'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 5, 'CHOR': 70, 'REV': 70, 'FREEA': 64, 'FREEB': 4, 'E2ATK': 101, 'E2DEC': 108, 'E2SUS': 70,
            'E2REL': 101, 'L2RATE': 34, 'L2WAVE': 1, 'CHRD': 6, 'VOIC': 1, 'ITYPE': 1, 'IA': 100, 'IB': 127, 'IC': 112, 'TRIM': 84, 'E2FLT': 11,
            'E2': 1, 'E3': -8, 'E4': 2, 'E5': 14, 'E7': 38, 'E8': 4, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E3', 5), 'MOD3': ('LFO2', 'E3', 3),
            'MOD4': ('ENV2', 'E3', 5), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 55, 'DEC': 77, 'SUS': 92, 'REL': 95, 'ED_SHP': -27, 'LRATE': 49, 'LPHASE': 32, 'LFADE': 7, 'LD_FLT': 12, 'LD_SHP': -4, 'LD_AMP': 3,
            'KTRK': 22, 'DIST': 11, 'CHOR': 95, 'DLY': 11, 'REV': 46, 'DETUNE': 25, 'FREEA': 75, 'FREEB': 9, 'FREEC': 6, 'M2AMT': 28, 'M3AMT': -5,
            'M4AMT': 22, 'E2ATK': 71, 'E2DEC': 93, 'E2SUS': 82, 'E2REL': 91, 'L2RATE': 9, 'L2PHASE': 26, 'L2FADE': 2, 'IA': 104, 'IB': 118, 'IC': 115,
            'IMIX': 93, 'E2FLT': 14, 'E2': 4, 'E3': 3, 'E5': 21, 'E6': -2, 'E7': 14, 'SUB LEVEL': 20, 'CYCLE CURVE': 17, 'AMPENV SATN': 23,
            'FILTERENV MRES': 13, 'CYCLE PAN': 22, 'LFO2 MMODE': 4,
         },
         bfm=[
            43, 25, 62, 41, 92, 93, 97, 4, 54, 57, 36, 38, 45, 98, 94, 91, 0, 78, 55, 42, 60, 26, 79, 84, 93, 8, 61, 63, 27, 32, 42, 98, 96, 89, 0,
            90, 28, 31, 14, 33, 76, 83, 87, 2, 72, 60, 26, 35, 48, 98, 96, 91, 0, 90, 99, 99, 99, 99, 50, 50, 50, 7, 74, 4, 11,
         ]),
    dict(engine='WAVE', idx=40, was=(2, 2), name='LAMPLIGHT', cat='PAD', bseed=8602,  # #48
         p={
            'ATK': 92, 'DEC': 103, 'SUS': 117, 'REL': 102, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 5, 'RES2': 21, 'CHOR': 70, 'REV': 42, 'TWTYPE': 1,
            'FREEA': 57, 'FREEB': 4, 'E2ATK': 97, 'E2DEC': 105, 'E2SUS': 76, 'E2REL': 98, 'L2RATE': 37, 'L2WAVE': 1, 'CHRD': 2, 'SPRD': 38,
            'ITYPE': 1, 'IA': 70, 'IB': 127, 'IC': 112, 'CUT2': -11, 'TRIM': 87, 'E2FLT': 11, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E3', 1),
            'MOD3': ('LFO2', 'E3', 1), 'MOD4': ('ENV2', 'E3', 2), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1,
            'LSYNC': 1, 'L2SYNC': 2, 'MOD5': ('AENV', 'E3', 8), 'E1': 30, 'E3': 19, 'E6': 13, 'SUB LEVEL': 74, 'SUB WAVE': 2,
         },
         bend={
            'ATK': 80, 'DEC': 76, 'SUS': 94, 'REL': 77, 'ED_SHP': 1, 'LRATE': 35, 'LPHASE': 22, 'LFADE': 3, 'LD_FLT': 21, 'LD_SHP': 3, 'LD_AMP': 6,
            'RES2': 30, 'DRV2': 24, 'KTRK': 61, 'DIST': 21, 'CHOR': 39, 'DLY': 19, 'REV': 26, 'DETUNE': 20, 'FREEA': 50, 'FREEB': 2, 'FREEC': 18,
            'M2AMT': -1, 'M3AMT': 2, 'M4AMT': -5, 'M5AMT': 3, 'E2ATK': 63, 'E2DEC': 109, 'E2SUS': 92, 'E2REL': 96, 'L2RATE': 35, 'L2PHASE': 8,
            'L2FADE': 7, 'IA': 72, 'IB': 117, 'IC': 116, 'IMIX': 123, 'BLEND': -33, 'CUT2': -7, 'E2FLT': 37, 'E3': 24, 'E6': 4, 'TWIN KTRK2': -15,
            'TWIN ENV2': -2, 'TWIN LFO1': 15, 'TWIN LFO2': -30, 'CYCLE CURVE': -7, 'AMPENV SATN': -24, 'FILTERENV FBLND': -13, 'FILTERENV FDRV': -14,
            'FILTERENV MRES': -1, 'CYCLE TCUT': 12, 'CYCLE PAN': 24, 'LFO2 TRES': 32, 'LFO2 MMODE': -18, 'LFO2 FBLND': -1,
         }),
    # AIR (b22): sounds for one long note under the music (a sequencer holds the root for bars). They live by themselves, come and go in about a second, and leave the lows to the bass.
    # End B on TIDE comes from the seed (chosen a little brighter and at most 2.5 dB louder); `bend` is what a build without MUSICAL's rolls plays.
    # Air in a metal shaft: soft brown noise in a comb tuned an octave over the note (root and fifth lead its row of partials), a phaser that turns at a speed that wanders (LFO 2 CHAOS on its RATE)
    # and a fan's flutter (CYCLE on the level). Dark: nothing much over 2 kHz, the lows trimmed at 270 Hz. `bend`: the shaft opens and turns faster, a bigger hall.
    dict(engine='NOISE', idx=13, place=(3, 'WOW FLUTTER'), name='VENT SHAFT', cat='FX', lcat='PAD', text=True, bseed=5962, bamt=25,  # #49
         p={
            'ATK': 90, 'SUS': 127, 'REL': 97, 'LWAVE': 5, 'LSYNC': 1, 'LD_FLT': 14, 'KTRK': 0, 'CHOR': 30, 'REV': 70, 'RES2': 57, 'TWTYPE': 6, 'FREEA': 31, 'FREEB': 14, 'FREEC': 64,
            'L2WAVE': 5, 'L2SYNC': 1, 'ITYPE': 6, 'IA': 16, 'IB': 100, 'IC': 70, 'IMIX': 90, 'EQLG': -9, 'EQLF': 14, 'CUT2': 12, 'TRIM': 111, 'E1': 0, 'E2': 74,
            'MOD1': ('CYCLE', 'AMP', -8), 'MOD2': ('LFO2', 'INS A', 40), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 68, 'CYCLE FALL': 72,
         },
         bend={
            'IA': 34, 'FREEA': 40, 'REV': 95, 'CHOR': 50,
         }),
    # One long key is the pulse (dub techno, after Vainqueur): a minor eleventh in fourths on two saws under a 24 dB filter that LFO 1 closes and opens in eighths (a saw, on the beat from PLAY, not restarted by the key),
    # while LFO 2 lifts it over four bars. Filter only: no arp, no gate. `bend`: deeper pulses, a longer echo, a bigger room.
    dict(engine='ANALOG', idx=40, place=(5, 'PLATE CHOIR'), name='PULSE CHORD', cat='KEYS', lcat='PAD', bseed=28023, bamt=20,  # #50
         p={
            'CHRD': 14, 'VOIC': 0, 'ATK': 20, 'DEC': 92, 'SUS': 112, 'REL': 86, 'LWAVE': 2, 'LSYNC': 6, 'LTRIG': 1, 'LD_FLT': -32, 'KTRK': 12,
            'CHOR': 60, 'DLY': 44, 'REV': 70, 'SPRD': 40, 'FREEA': 34, 'FREEB': 40, 'FREED': 2, 'L2SYNC': 1, 'L2FLT': 8, 'L2WAVE': 0, 'L2TRIG': 1,
            'TRIM': 90, 'E1': 0, 'E2': 18, 'E7': 14, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8),
         },
         bend={
            'FREEA': 40, 'FREEB': 50, 'LD_FLT': -30, 'CHOR': 90, 'DLY': 74, 'REV': 96, 'TRIM': 89,
         }),
    # Hiss that rings at the held note and its fifth: noise from about 1 kHz up in three combs (a power chord on one key), its brightness drifting. It swells between the kicks: LFO 2, one round a
    # beat, lowest where the note starts (TRIG NOTE, as only DUB SIREN has too: FREE, the swell sat wherever the sound was loaded, off the beat with a clock but no START. A root that
    # changes while the old one is held goes on without a restart). Not its DUCKER: a program change over MIDI keeps the part's own, and that one stays free for the player. `bend`: brighter and wider, a bigger hall.
    dict(engine='NOISE', idx=6, place=(5, 'VESPERS'), name='HISS CHORD', cat='FX', lcat='PAD', text=True, bseed=62046, bamt=25,  # #51
         p={
            'ATK': 90, 'SUS': 127, 'REL': 98, 'LWAVE': 5, 'LSYNC': 1, 'LD_FLT': 8, 'KTRK': 0, 'CHOR': 36, 'REV': 60, 'RES2': 62, 'TWTYPE': 6, 'FREEA': 57, 'FREEB': 0, 'FREEC': 64, 'FREED': 2,
            'CHRD': 'POW', 'CUT2': 24, 'L2WAVE': 0, 'L2SYNC': 5, 'L2PHASE': 95, 'MOD1': ('LFO2', 'AMP', 40), 'TRIM': 115, 'E1': 0, 'E2': 20, 'LTRIG': 1, 'L2TRIG': 0,
         },
         bend={
            'FREEA': 66, 'LD_FLT': 14, 'CHOR': 60, 'REV': 90,
         }),
    # The glass of a first light over a slow warm body (after the D-50's FANTASIA, softer): FM6 patch FIRST LGHT, a pair at the note and a pair an octave up that swell and stay, a third pair (4 : 14) struck, gone in a second.
    # A harder key gives more glass. End B: a little brighter and wider, a longer tail.
    dict(engine='FM6', idx=20, place=(5, 'WHISPER PAD'), name='FIRST LIGHT', cat='PAD', bseed=18433, bamt=25,  # #52
         p={
            'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 8, 'KTRK': 16, 'CHOR': 66, 'DLY': 18, 'REV': 78, 'SPRD': 40, 'FREEA': 50, 'FREEB': 0, 'E2ATK': 0, 'E2DEC': 92, 'E2SUS': 0, 'E2REL': 90, 'E2FLT': 26, 'TRIM': 110, 'E7': 24, 'E8': 47,
            'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1, 'LSYNC': 1,
         }),
    # Rain on a big city at night (ATMOS, the scene RAIN): a wash, far drops as puffs of dark noise and near ones whose bubble rings, half pulled onto the note; it comes in gusts. Nothing under 300 Hz.
    # One voice (LEG): a held note is the place, a new one goes on without a gap. `bend`: a downpour, close by.
    dict(engine='ATMOS', idx=0, place=(6, 'CHIP CHAPEL'), name='CITY RAIN', cat='FX', lcat='PAD', text=True, bseed=33974, bamt=25,  # #53
         p={
            'ATK': 92, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'CHOR': 30, 'REV': 55, 'VOICE': 'LEG', 'TWTYPE': 3, 'FREEA': 74, 'CUT2': 30, 'TRIM': 116, 'E1': 0, 'E2': 76, 'E3': 72, 'E4': 58, 'E5': 60,
            'E6': 64, 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0,
         },
         bend={
            'E2': 112, 'E3': 104, 'REV': 75,
         }),
    # A string machine through one slow phaser (after Jarre's Eminent 310 and Small Stone): two saws an octave apart, a wide ensemble chorus, the notches take six seconds up and down.
    # End B: a brighter top, a little wider and longer.
    dict(engine='ANALOG', idx=56, place=(6, 'STRING MACH'), name='SLOW PHASER', cat='PAD', bseed=926, bamt=25,  # #54
         p={
            'ATK': 86, 'DEC': 100, 'SUS': 122, 'REL': 99, 'KTRK': 10, 'CHOR': 80, 'DLY': 22, 'REV': 62, 'SPRD': 40, 'FREEA': 57, 'FREEB': 4, 'ITYPE': 6, 'IA': 22, 'IB': 112, 'IC': 88, 'IMIX': 127, 'EQLG': -5, 'EQMG': 3,
            'TRIM': 96, 'E1': 0, 'E2': 7, 'E3': 96, 'E8': 12, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'MOD3': ('CYCLE', 'CUT', 5), 'CYCLE RISE': 108, 'CYCLE FALL': 108, 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE SYNC': 1,
         }),
    dict(engine='WHEEL', idx=2, name='CHOIR LOFT', cat='PAD', bseed=63541,  # #55
         p={
            'ATK': 90, 'SUS': 127, 'REL': 100, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'CHOR': 51, 'REV': 70, 'FREEA': 47, 'FREEB': 4, 'E2ATK': 98,
            'E2DEC': 105, 'E2SUS': 76, 'E2REL': 98, 'L2RATE': 31, 'L2WAVE': 1, 'CHRD': 1, 'TRIM': 102, 'E2FLT': 14, 'E2SHP': 16, 'L2SHP': 3, 'E1': 12,
            'E4': 2, 'E6': 0, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 6), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 113, 'CYCLE FALL': 113,
            'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 70, 'DEC': 39, 'SUS': 105, 'REL': 78, 'ED_SHP': 33, 'LRATE': 16, 'LPHASE': 14, 'LFADE': 19, 'LD_FLT': -15, 'LD_SHP': -31,
            'LD_AMP': 4, 'KTRK': 3, 'DIST': 20, 'CHOR': 62, 'DLY': 25, 'REV': 60, 'DETUNE': 36, 'FREEA': 45, 'FREEB': 18, 'FREEC': 4, 'M2AMT': -27,
            'M3AMT': 26, 'M4AMT': -7, 'E2ATK': 100, 'E2DEC': 119, 'E2SUS': 61, 'E2REL': 122, 'L2RATE': 35, 'L2PHASE': 24, 'L2FADE': 29, 'E2FLT': -16,
            'E3': 1, 'E4': 4, 'E6': 21, 'E7': 19, 'SUB LEVEL': 5, 'CYCLE CURVE': 31, 'AMPENV SATN': 20, 'FILTERENV MRES': -1, 'CYCLE PAN': 6,
            'LFO2 MMODE': 20,
         }),
    dict(engine='PHYS', idx=1, name='SINGING BOWL', cat='PAD', bseed=7821,  # #56
         p={
            'ATK': 69, 'SUS': 127, 'REL': 103, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'CHOR': 38, 'DLY': 19, 'REV': 76, 'FREEA': 57, 'FREEB': 4,
            'E2ATK': 79, 'E2DEC': 108, 'E2SUS': 89, 'E2REL': 101, 'L2RATE': 21, 'L2WAVE': 1, 'CHRD': 9, 'VOIC': 1, 'TRANS': -12, 'TRIM': 120, 'E2FLT': 14,
            'L2FLT': 4, 'E2': 92, 'E3': 66, 'E4': 105, 'E5': 10, 'E6': 80, 'E7': 120, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7),
            'MOD3': ('LFO2', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 74, 'DEC': 51, 'SUS': 102, 'REL': 116, 'ED_SHP': 6, 'LRATE': 46, 'LPHASE': 5, 'LFADE': 25, 'LD_FLT': 11, 'LD_SHP': 30, 'LD_AMP': 7,
            'KTRK': 12, 'DIST': 2, 'CHOR': 14, 'DLY': 44, 'REV': 77, 'DETUNE': 48, 'FREEA': 50, 'FREEB': 6, 'FREEC': 18, 'M2AMT': -15, 'M3AMT': 32,
            'M4AMT': -22, 'E2ATK': 45, 'E2DEC': 127, 'E2SUS': 97, 'E2REL': 119, 'L2RATE': 54, 'L2PHASE': 16, 'L2FADE': 27, 'E2FLT': -5, 'E2': 89,
            'E3': 71, 'E4': 73, 'E5': 34, 'E6': 106, 'E7': 97, 'E8': 30, 'SUB LEVEL': 30, 'CYCLE CURVE': -26, 'AMPENV SATN': -33, 'FILTERENV MRES': 6,
            'CYCLE PAN': 17, 'LFO2 MMODE': -23,
         }),
    dict(engine='NOISE', idx=2, name='SEA ORGAN', cat='PAD', bseed=12709,  # #57
         p={
            'ATK': 97, 'SUS': 127, 'REL': 108, 'LRATE': 27, 'RES2': 61, 'KTRK': 63, 'CHOR': 51, 'REV': 83, 'TWTYPE': 2, 'FREEA': 47, 'FREEB': 53,
            'FREEC': 64, 'E2ATK': 101, 'E2DEC': 105, 'E2SUS': 76, 'E2REL': 98, 'L2RATE': 23, 'L2WAVE': 1, 'CHRD': 1, 'VOIC': 1, 'SPRD': 51, 'CUT2': 41,
            'TRIM': 99, 'E2FLT': 7, 'L2FLT': 4, 'E7': 47, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT2', 14), 'MOD3': ('LFO1', 'E2', 2),
            'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'TWIN KTRK2': 63, 'TWIN LFO2': 8, 'CYCLE RISE': 113, 'CYCLE FALL': 113,
            'CYCLE SYNC': 1, 'LSYNC': 2, 'L2SYNC': 1,
         },
         bend={
            'ATK': 70, 'DEC': 74, 'SUS': 111, 'REL': 118, 'ED_SHP': 3, 'LRATE': 55, 'LPHASE': 24, 'LFADE': 18, 'LD_FLT': 32, 'LD_SHP': -19,
            'LD_AMP': 8, 'RES2': 102, 'KTRK': 52, 'DIST': 22, 'CHOR': 42, 'DLY': 14, 'REV': 91, 'DETUNE': 33, 'FREEA': 30, 'FREEB': 30, 'FREEC': 88,
            'M2AMT': 9, 'M3AMT': 1, 'M4AMT': -21, 'E2ATK': 77, 'E2DEC': 97, 'E2SUS': 103, 'E2REL': 95, 'L2RATE': 9, 'L2PHASE': 25, 'L2FADE': 13,
            'BLEND': -26, 'CUT2': 50, 'E2FLT': 4, 'E2': 70, 'E6': 18, 'E7': 61, 'E8': 15, 'TWIN KTRK2': 50, 'TWIN ENV2': -15, 'TWIN LFO1': 13,
            'TWIN LFO2': -15, 'SUB LEVEL': 32, 'CYCLE CURVE': 10, 'AMPENV SATN': 31, 'FILTERENV FBLND': 7, 'FILTERENV FDRV': 34, 'FILTERENV MRES': -9,
            'CYCLE TCUT': -34, 'CYCLE PAN': -18, 'LFO2 TRES': -25, 'LFO2 MMODE': 28, 'LFO2 FBLND': 23,
         }),
    # b28: SPECTRAL RISE: the octave above grows out of the pad with every CYCLE.
    dict(engine='WAVE', idx=20, name='BRASS PAD', cat='PAD', bseed=17892,  # #58
         p={
            'ATK': 82, 'DEC': 101, 'SUS': 127, 'REL': 98, 'LRATE': 23, 'LWAVE': 1, 'CHOR': 47, 'REV': 65, 'FREEA': 41, 'FREEB': 4, 'E2ATK': 88,
            'E2DEC': 101, 'E2SUS': 76, 'E2REL': 97, 'L2RATE': 87, 'L2FADE': 100, 'CHRD': 9, 'VOIC': 1, 'SPRD': 34, 'TRIM': 108, 'E2FLT': 24,
            'E2SHP': 24, 'L2PIT': 1, 'E1': 6, 'E2': 31, 'E6': 9, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'SHP', 50), 'MOD3': ('LFO1', 'E6', 11),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 91, 'CYCLE FALL': 127, 'LSYNC': 1, 'WAVE SPECT': 19,
         },
         bend={
            'ATK': 53, 'DEC': 88, 'SUS': 115, 'REL': 86, 'ED_SHP': -32, 'LRATE': 24, 'LPHASE': 16, 'LFADE': 9, 'LD_FLT': 12, 'LD_SHP': -10,
            'LD_AMP': 8, 'KTRK': 27, 'DIST': 33, 'CHOR': 29, 'DLY': 9, 'REV': 53, 'DETUNE': 71, 'FREEA': 45, 'FREEB': 4, 'FREEC': 24, 'M2AMT': -12,
            'M3AMT': 32, 'M4AMT': 0, 'E2ATK': 92, 'E2DEC': 83, 'E2SUS': 51, 'E2REL': 63, 'L2RATE': 111, 'L2PHASE': 11, 'L2FADE': 89, 'E2FLT': 14,
            'E2': 64, 'E3': 21, 'E4': 19, 'E6': 12, 'SUB LEVEL': 22, 'CYCLE RISE': 119, 'CYCLE FALL': 99, 'CYCLE CURVE': 21, 'AMPENV SATN': 7,
            'FILTERENV MRES': -2, 'CYCLE PAN': -18, 'LFO2 MMODE': -18,
         }),
    # b28: SPECTRAL VOWEL: the breath forms a vowel, A to U and back, with LFO 1.
    dict(engine='WAVE', idx=15, name='BREATH PAD', cat='PAD', bseed=60243,  # #59
         p={
            'ATK': 79, 'DEC': 101, 'SUS': 127, 'REL': 94, 'LRATE': 23, 'LWAVE': 1, 'DIST': 7, 'CHOR': 32, 'REV': 70, 'FREEA': 51, 'FREEB': 17,
            'E2ATK': 84, 'E2DEC': 101, 'E2SUS': 89, 'E2REL': 94, 'L2RATE': 89, 'L2FADE': 88, 'SPRD': 32, 'TRIM': 104, 'E2FLT': 14, 'L2FLT': 1,
            'E1': 25, 'E2': 60, 'E6': 6, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 6), 'MOD3': ('LFO1', 'E2', 55), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'LSYNC': 1, 'WAVE SPECT': 23,
         },
         bend={
            'ATK': 56, 'DEC': 115, 'SUS': 125, 'REL': 112, 'ED_SHP': -1, 'LRATE': 55, 'LPHASE': 8, 'LFADE': 8, 'LD_FLT': 6, 'LD_SHP': -32, 'LD_AMP': 5,
            'KTRK': 20, 'DIST': 30, 'CHOR': 58, 'DLY': 22, 'REV': 81, 'DETUNE': 11, 'FREEA': 45, 'FREEB': 10, 'FREEC': 11, 'M2AMT': 18, 'M3AMT': 52,
            'M4AMT': 13, 'E2ATK': 108, 'E2DEC': 126, 'E2SUS': 88, 'E2REL': 120, 'L2RATE': 99, 'L2PHASE': 15, 'L2FADE': 93, 'E2FLT': 9, 'E2': 36,
            'E3': 16, 'E4': 3, 'E6': 16, 'SUB LEVEL': 7, 'CYCLE CURVE': -27, 'AMPENV SATN': 8, 'FILTERENV MRES': -5, 'CYCLE PAN': 18, 'LFO2 MMODE': 26,
         }),
    # b28: SPECTRAL STRETCH: the harmonics spread apart and close again as POSITION moves.
    dict(engine='WAVE', idx=14, name='DIGITAL PAD', cat='PAD', bseed=56298,  # #60
         p={
            'ATK': 83, 'DEC': 105, 'SUS': 127, 'REL': 101, 'LRATE': 27, 'CHOR': 44, 'REV': 64, 'FREEA': 57, 'FREEB': 8, 'FREED': 2, 'E2ATK': 108,
            'E2DEC': 110, 'E2SUS': 64, 'E2REL': 105, 'L2RATE': 17, 'L2WAVE': 1, 'LPOL': 1, 'SPRD': 38, 'E2FLT': 17, 'E2SHP': 38, 'L2SHP': 36,
            'E1': 14, 'E2': 50, 'E6': 7, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO1', 'E3', 13), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 2, 'L2SYNC': 1, 'WAVE SPECT': 1, 'TRIM': 103,
         },
         bend={
            'ATK': 57, 'DEC': 114, 'SUS': 113, 'REL': 70, 'ED_SHP': 5, 'LRATE': 9, 'LPHASE': 11, 'LFADE': 28, 'LD_FLT': 5, 'LD_SHP': 28, 'LD_AMP': 6,
            'KTRK': 47, 'DIST': 25, 'CHOR': 77, 'DLY': 18, 'REV': 54, 'DETUNE': 39, 'FREEA': 50, 'FREEB': 16, 'FREEC': 2, 'M2AMT': -14, 'M3AMT': 9,
            'M4AMT': 10, 'M5AMT': 27, 'E2ATK': 105, 'E2DEC': 77, 'E2SUS': 48, 'E2REL': 81, 'L2RATE': 21, 'L2PHASE': 10, 'L2FADE': 23, 'E2FLT': 48,
            'E2': 36, 'E3': 21, 'E4': 18, 'E6': 13, 'SUB LEVEL': 31, 'CYCLE CURVE': 31, 'AMPENV SATN': 21, 'FILTERENV MRES': 14, 'CYCLE PAN': -3,
            'LFO2 MMODE': 18,
         }),
    dict(engine='WAVE', idx=3, name='EVOLVING PAD', cat='PAD', bseed=23462,  # #61
         p={
            'ATK': 105, 'DEC': 110, 'SUS': 127, 'REL': 117, 'LRATE': 6, 'LWAVE': 1, 'LD_SHP': 19, 'DLY': 32, 'REV': 76, 'FREEA': 61, 'FREEB': 4,
            'E2ATK': 108, 'E2DEC': 110, 'E2SUS': 89, 'E2REL': 110, 'L2RATE': 23, 'SPRD': 38, 'TRIM': 111, 'E2FLT': 11, 'L2FLT': 10, 'L2SHP': 13,
            'E1': 9, 'E2': 64, 'E6': 7, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E3', 12), 'MOD3': ('LFO1', 'SUBLV', 24), 'LTRIG': 1, 'L2TRIG': 1,
            'SUB LEVEL': 39, 'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 96, 'DEC': 82, 'SUS': 125, 'REL': 114, 'ED_SHP': -3, 'LRATE': 17, 'LPHASE': 9, 'LFADE': 11, 'LD_FLT': 10, 'LD_SHP': 2, 'LD_AMP': 9,
            'KTRK': 44, 'DIST': 23, 'CHOR': 33, 'DLY': 12, 'REV': 56, 'DETUNE': 64, 'FREEA': 71, 'FREEB': 9, 'FREEC': 6, 'M2AMT': 13, 'M3AMT': 55,
            'M4AMT': 35, 'M5AMT': 16, 'E2ATK': 95, 'E2DEC': 78, 'E2SUS': 91, 'E2REL': 84, 'L2RATE': 24, 'L2PHASE': 32, 'L2FADE': 14, 'E2FLT': 1,
            'E2': 73, 'E3': 19, 'E4': 28, 'E6': 13, 'SUB LEVEL': 19, 'CYCLE CURVE': -4, 'AMPENV SATN': -1, 'FILTERENV MRES': -3, 'CYCLE PAN': -2,
            'LFO2 MMODE': -13,
         }),
    dict(engine='WAVE', idx=2, name='GLASS PAD', cat='PAD', bseed=10501,  # #62
         p={
            'ATK': 90, 'DEC': 105, 'SUS': 127, 'REL': 105, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'CHOR': 38, 'REV': 57, 'FREEA': 61, 'FREEB': 3,
            'E2ATK': 101, 'E2DEC': 108, 'E2SUS': 51, 'E2REL': 101, 'L2RATE': 32, 'L2POL': 1, 'SPRD': 32, 'TRIM': 103, 'E2FLT': 11, 'E2SHP': 13,
            'E1': 11, 'E2': 34, 'E6': 6, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'SHP', 8), 'MOD3': ('LFO2', 'E3', 13), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 68, 'DEC': 121, 'SUS': 120, 'REL': 77, 'ED_SHP': -22, 'LRATE': 2, 'LPHASE': 14, 'LFADE': 26, 'LD_FLT': -2, 'LD_SHP': -32,
            'LD_AMP': 11, 'KTRK': 40, 'DIST': 5, 'CHOR': 68, 'DLY': 22, 'REV': 68, 'DETUNE': 46, 'FREEA': 67, 'FREEB': 15, 'FREEC': 4, 'M2AMT': 30,
            'M3AMT': 25, 'M4AMT': -5, 'E2ATK': 127, 'E2DEC': 104, 'E2SUS': 84, 'E2REL': 108, 'L2RATE': 10, 'L2PHASE': 17, 'L2FADE': 6, 'E2FLT': 36,
            'E2': 64, 'E3': 23, 'E4': 23, 'E6': 13, 'SUB LEVEL': 31, 'CYCLE CURVE': -3, 'AMPENV SATN': 28, 'FILTERENV MRES': -1, 'CYCLE PAN': 30,
            'LFO2 MMODE': -28,
         }),
    dict(engine='WAVE', idx=0, name='PWM PAD', cat='PAD', bseed=44102,  # #63
         p={
            'ATK': 79, 'DEC': 101, 'SUS': 127, 'REL': 92, 'LRATE': 23, 'LWAVE': 1, 'CHOR': 57, 'REV': 44, 'FREEA': 51, 'FREEB': 4, 'E2ATK': 94,
            'E2DEC': 105, 'E2SUS': 89, 'E2REL': 98, 'L2RATE': 47, 'L2WAVE': 1, 'LPOL': 1, 'SPRD': 38, 'TRIM': 117, 'E2FLT': 14, 'L2SHP': 19, 'E1': 1,
            'E2': 40, 'E6': 8, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 8), 'MOD3': ('LFO1', 'E3', 17), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 3,
         },
         bend={
            'ATK': 80, 'DEC': 120, 'SUS': 106, 'REL': 75, 'ED_SHP': 24, 'LRATE': 41, 'LPHASE': 8, 'LFADE': 28, 'LD_FLT': -16, 'LD_SHP': -34,
            'LD_AMP': 5, 'KTRK': 53, 'DIST': 34, 'CHOR': 81, 'DLY': 22, 'REV': 77, 'DETUNE': 31, 'FREEA': 50, 'FREEB': 2, 'FREEC': 23, 'M1AMT': 34,
            'M2AMT': 14, 'M3AMT': -15, 'M4AMT': 51, 'E2ATK': 92, 'E2DEC': 121, 'E2SUS': 56, 'E2REL': 109, 'L2RATE': 31, 'L2PHASE': 28, 'L2FADE': 16,
            'E2FLT': 21, 'E2': 58, 'E3': 28, 'E4': 10, 'E6': 4, 'SUB LEVEL': 25, 'CYCLE CURVE': -4, 'AMPENV SATN': -21, 'FILTERENV MRES': 11,
            'CYCLE PAN': -29, 'LFO2 MMODE': 2,
         }),
    dict(engine='WAVE', idx=1, name='VOWEL PAD', cat='PAD', bseed=40913,  # #64
         p={
            'ATK': 88, 'DEC': 101, 'SUS': 127, 'REL': 98, 'LRATE': 18, 'LWAVE': 1, 'CHOR': 51, 'REV': 76, 'FREEA': 57, 'FREEB': 4, 'E2ATK': 97,
            'E2DEC': 105, 'E2SUS': 89, 'E2REL': 98, 'L2RATE': 21, 'L2WAVE': 1, 'LPOL': 1, 'SPRD': 38, 'TRIM': 109, 'E2FLT': 11, 'L2SHP': 8, 'E1': 5,
            'E2': 8, 'E6': 10, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO1', 'SUBLV', 17), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 58, 'DEC': 72, 'SUS': 113, 'REL': 78, 'ED_SHP': 21, 'LRATE': 1, 'LPHASE': 26, 'LFADE': 29, 'LD_FLT': -27, 'LD_SHP': 32, 'LD_AMP': 6,
            'KTRK': 31, 'DIST': 34, 'CHOR': 75, 'DLY': 18, 'REV': 64, 'DETUNE': 28, 'FREEA': 45, 'FREEB': 13, 'FREEC': 4, 'M2AMT': 28, 'M3AMT': 38,
            'M4AMT': 29, 'E2ATK': 121, 'E2DEC': 83, 'E2SUS': 115, 'E2REL': 107, 'L2RATE': 13, 'L2PHASE': 29, 'L2FADE': 15, 'E2FLT': 23, 'E2': 16,
            'E3': 17, 'E4': 4, 'E6': 4, 'SUB LEVEL': 19, 'CYCLE CURVE': -31, 'AMPENV SATN': 1, 'FILTERENV MRES': -7, 'CYCLE PAN': 11,
            'LFO2 MMODE': -26,
         }),
    dict(engine='ANALOG', idx=18, name='ARP PLUCK', cat='PLUCK', bseed=60869,  # #65
         p={
            'ATK': 0, 'DEC': 77, 'SUS': 0, 'REL': 61, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 5, 'AMODE': 1, 'AOCT': 2, 'AGATE': 76, 'RES2': 46, 'KTRK': 27,
            'CHOR': 18, 'DLY': 20, 'REV': 23, 'TWTYPE': 5, 'FREEA': 41, 'FREEB': 8, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 61, 'E2SUS': 0, 'E2REL': 61,
            'L2RATE': 17, 'L2WAVE': 1, 'CUT2': 40, 'TRIM': 117, 'E2FLT': 31, 'E2': 17, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8),
            'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 26, 'TWIN LFO2': 7, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'DIST': 24,
         },
         bend={
            'ATK': 13, 'DEC': 80, 'SUS': 2, 'REL': 70, 'ED_SHP': 3, 'LRATE': 15, 'LPHASE': 12, 'LFADE': 9, 'LD_FLT': 14, 'LD_SHP': -5, 'LD_AMP': 7,
            'RES2': 60, 'DRV2': 1, 'KTRK': 25, 'DIST': 2, 'CHOR': 31, 'DLY': 28, 'REV': 19, 'DETUNE': 49, 'FREEB': 9, 'FREEC': 4, 'M2AMT': 19,
            'M3AMT': 14, 'E2ATK': 2, 'E2DEC': 69, 'E2SUS': 12, 'E2REL': 59, 'L2RATE': 18, 'L2PHASE': 1, 'L2FADE': 10, 'BLEND': -10, 'CUT2': 49,
            'E2FLT': 29, 'E2': 24, 'E3': 61, 'E4': 9, 'E7': 13, 'TWIN KTRK2': 4, 'TWIN ENV2': 29, 'TWIN LFO1': 9, 'TWIN LFO2': 3, 'SUB LEVEL': 6,
            'CYCLE RISE': 95, 'CYCLE FALL': 105, 'CYCLE CURVE': -1, 'AMPENV SATN': -5, 'FILTERENV FBLND': -10, 'FILTERENV FDRV': -12,
            'FILTERENV MRES': -1, 'CYCLE TCUT': 8, 'CYCLE PAN': 2, 'LFO2 TRES': -5, 'LFO2 MMODE': -1, 'LFO2 FBLND': -11,
         }),
    dict(engine='ANALOG', idx=12, name='PIZZICATO', cat='PLUCK', bseed=46741,  # #66
         p={
            'ATK': 0, 'DEC': 95, 'SUS': 0, 'REL': 73, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 27, 'CHOR': 38, 'REV': 32, 'FREEA': 43, 'FREEB': 5,
            'FREED': 2, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 0, 'E2REL': 61, 'TRIM': 99, 'E2FLT': 31, 'E2': 0, 'E3': 0, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('VEL', 'CUT', 10), 'MOD3': ('CYCLE', 'CUT', 11), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71,
         },
         bend={
            'ATK': 6, 'DEC': 98, 'SUS': 2, 'REL': 60, 'ED_SHP': -11, 'LRATE': 28, 'LPHASE': 1, 'LFADE': 6, 'LD_FLT': 16, 'LD_SHP': -1, 'LD_AMP': 11,
            'KTRK': 16, 'DIST': 13, 'CHOR': 44, 'DLY': 8, 'REV': 41, 'DETUNE': 41, 'FREEB': 9, 'FREEC': 6, 'M2AMT': 6, 'M3AMT': 17, 'E2ATK': 8,
            'E2DEC': 81, 'E2SUS': 6, 'E2REL': 68, 'L2RATE': 68, 'L2PHASE': 6, 'L2FADE': 6, 'E2FLT': 37, 'E2': 6, 'E3': 8, 'E4': 12, 'E7': 10,
            'SUB LEVEL': 11, 'CYCLE RISE': 1, 'CYCLE FALL': 64, 'CYCLE CURVE': -3, 'AMPENV SATN': 12, 'FILTERENV MRES': -5, 'CYCLE PAN': -2,
            'LFO2 MMODE': 12,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound): was ISLAND STEEL (REVIEW_ALL: inharmonic, narrow). An imported FM brass stab (FM6
    # factory voice F13 BRASS STAB: the YM2612-Dexed-Presets voice Brass_14, MIT, tools/gen_fm6_patches.py), with a little chorus spread and a room.
    dict(engine='FM6', idx=9, name='BRASS STAB', cat='KEYS', lcat='PLUCK', bseed=19220,  # #67 (listed at its place: no number moves)
         p={
            'KTRK': 20, 'CHOR': 40, 'REV': 24, 'SPRD': 40, 'TRIM': 112, 'E8': 45, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    dict(engine='FM6', idx=3, name='MALLET WOOD', cat='PLUCK', bseed=12489, tamt=20,  # #68
         # tamt (b6, sound audit T2): its level rides on its decay; MUSICAL's AMOUNT 40 moved End B -4.5 dB (window +-2.5), 20: -1.9
         p={
            'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 31, 'REV': 15, 'FREEA': 58, 'FREEB': 4, 'E2ATK': 0, 'E2DEC': 61, 'E2SUS': 0, 'E2REL': 51,
            'TRIM': 124, 'E2FLT': 11, 'E3': 14, 'E5': 25, 'E6': 4, 'E8': 5, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E3', 7), 'LTRIG': 1,
            'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71,
         },
         bend={
            'ATK': 5, 'DEC': 61, 'SUS': 2, 'REL': 69, 'ED_SHP': 5, 'LRATE': 16, 'LPHASE': 11, 'LFADE': 9, 'LD_FLT': 17, 'LD_SHP': 2, 'LD_AMP': 12,
            'KTRK': 39, 'DIST': 8, 'CHOR': 9, 'DLY': 11, 'REV': 25, 'DETUNE': 37, 'FREEA': 49, 'FREEB': 6, 'FREEC': 1, 'M2AMT': -2, 'E2ATK': 10,
            'E2DEC': 65, 'E2SUS': 9, 'E2REL': 52, 'L2RATE': 61, 'L2PHASE': 7, 'L2FADE': 10, 'E2FLT': 7, 'E2': -1, 'E3': 18, 'E5': 33, 'E6': 3,
            'E7': 12, 'SUB LEVEL': 13, 'CYCLE RISE': 7, 'CYCLE FALL': 81, 'CYCLE CURVE': 12, 'AMPENV SATN': -4, 'FILTERENV MRES': 6, 'CYCLE PAN': 11,
            'LFO2 MMODE': 8,
         },
         bfm=[
            98, 94, 93, 98, 96, 98, 96, 8, 4, 97, 95, 96, 93, 98, 98, 98, 0, 2, 93, 75, 45, 63, 96, 10, 4, 4, 52, 89, 73, 51, 54, 98, 1, 1, 0, 74,
            97, 65, 55, 58, 96, 4, 8, 4, 73, 97, 49, 43, 48, 98, 1, 1, 0, 97, 99, 99, 99, 99, 50, 50, 50, 31, 5, 0, 3,
         ]),
    dict(engine='WAVE', idx=32, was=(2, 8), name='FAKE KOTO', cat='PLUCK', bseed=36321,  # #69
         p={
            'ATK': 0, 'DEC': 97, 'SUS': 0, 'REL': 77, 'LRATE': 21, 'LWAVE': 1, 'LD_SHP': 1, 'KTRK': 31, 'DLY': 14, 'REV': 34, 'FREEA': 64, 'FREEB': 8,
            'E2ATK': 0, 'E2DEC': 59, 'E2SUS': 0, 'E2REL': 47, 'L2RATE': 27, 'L2WAVE': 1, 'TRIM': 113, 'E2FLT': 11, 'L2FLT': 4,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'PITCH', 7), 'MOD3': ('CYCLE', 'E3', 2), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1,
            'CYCLE RISE': 0, 'CYCLE FALL': 77, 'MOD4': ('AENV', 'E3', 16), 'E1': 30, 'E3': 14,
         },
         bend={
            'ATK': 10, 'DEC': 100, 'SUS': 2, 'REL': 79, 'ED_SHP': -1, 'LRATE': 32, 'LPHASE': 1, 'LFADE': 11, 'LD_FLT': -7, 'LD_SHP': -2, 'LD_AMP': 1,
            'KTRK': 18, 'DIST': 6, 'CHOR': 6, 'DLY': 27, 'REV': 35, 'DETUNE': 45, 'FREEA': 71, 'FREEB': 6, 'FREEC': 4, 'M3AMT': 4, 'M4AMT': 14,
            'E2ATK': 6, 'E2DEC': 71, 'E2SUS': 3, 'E2REL': 51, 'L2RATE': 28, 'L2PHASE': 4, 'L2FADE': 10, 'E2FLT': 21, 'E3': 20, 'E6': 8,
            'SUB LEVEL': 2, 'CYCLE RISE': 8, 'CYCLE FALL': 87, 'CYCLE CURVE': 11, 'AMPENV SATN': -13, 'FILTERENV MRES': 6, 'CYCLE PAN': 3,
            'LFO2 MMODE': -4,
         }),
    # The offbeat guitar (reggae, dub), made for the echo: a minor triad on the STRING model in its second inversion, the root in the middle, plucked and cut short by the amp envelope, SAT for the amp.
    # PHYS plays three notes at most with these few extras: KTRK stays 0 and no insert, or it is two. `bend`: the hand lets go, the strings ring on.
    dict(engine='PHYS', idx=12, place=(2, 'WIRE HARP'), name='GUITAR CHOP', cat='KEYS', lcat='PLUCK', bseed=42660, bamt=20,  # #70
         p={
            'CHRD': 4, 'VOIC': 3, 'ATK': 0, 'DEC': 90, 'SUS': 0, 'REL': 44, 'KTRK': 0, 'DIST': 64, 'DLY': 64, 'REV': 30, 'FREEA': 56, 'TRIM': 124,
            'E1': 1, 'E2': 32, 'E3': 45, 'E4': 92, 'E5': 70, 'E6': 120, 'E7': 0, 'E8': 16, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
            'SPRD': 30,
         },
         bend={
            'E4': 106, 'DEC': 100, 'DLY': 94, 'REV': 48, 'TRIM': 119,
         }),
    # A worn tape melody: saw and square a few cents apart, a dark resonant filter that says 'wah' on every note,
    # the slow pitch wobble of the tape and its lost top.
    dict(engine='ANALOG', idx=42, place=(3, 'MARBLE RUN'), name='SUNBLEACHED', cat='LEAD', lcat='PLUCK', bseed=4872, bamt=17,  # #71 (listed at its place: no number moves)
         p={
            'EQMQ': 3, 'EQMF': -5, 'EQMG': 7, 'ATK': 40, 'DEC': 84, 'SUS': 92, 'REL': 74, 'KTRK': 40, 'CHOR': 20, 'DLY': 30, 'REV': 46, 'VOICE': 2, 'GLIDE': 46, 'GLMODE': 1,
            'FREEA': 30, 'FREEB': 62, 'FREED': 2, 'E2ATK': 68, 'E2DEC': 80, 'E2SUS': 36, 'E2REL': 70, 'E2FLT': 21, 'L2RATE': 46, 'L2WAVE': 0, 'ITYPE': 'TAPE', 'IA': 50,
            'IB': 74, 'IC': 80, 'IMIX': 127, 'TRIM': 94, 'E1': 'SUB', 'E2': 8, 'E3': 84, 'E8': 12, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8),
            'MOD3': ('LFO2', 'PITCH', 1), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 34, 'IA': 84, 'REV': 64,
         }),
    # A trumpet with a harmon mute, close to the microphone: thin fundamental, a formant at 1 to 2 kHz, breath in the tone,
    # a soft attack and a slight vibrato, far back in a big room. Mono, legato.
    dict(engine='ANALOG', idx=62, place=(5, 'DOO WOP'), name='MUTED HORN', cat='LEAD', lcat='PLUCK', bseed=8728, bamt=17,  # #72 (listed at its place: no number moves)
         p={
            'MOD4': ('KEY', 'AMP', -16), 'ATK': 58, 'DEC': 86, 'SUS': 104, 'REL': 66, 'KTRK': 14, 'REV': 96, 'DLY': 24, 'VOICE': 2, 'GLIDE': 40, 'GLMODE': 1, 'FREEA': 37,
            'FREEB': 46, 'FREEC': 64, 'FREED': 1, 'E2ATK': 62, 'E2DEC': 80, 'E2SUS': 76, 'E2REL': 60, 'E2FLT': 9, 'L2RATE': 87, 'L2WAVE': 0, 'L2FADE': 100, 'EQHG': -8,
            'EQHF': -14, 'TRIM': 111, 'E1': 'PWM', 'E2': 0, 'E3': 0, 'E4': 13, 'E5': 104, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'MOD3': ('LFO2', 'PITCH', 1),
            'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 46, 'REV': 104,
         }),
    # A deep-house minor ninth (root, minor third, minor seventh, ninth) on an FM electric piano: velocity drives the modulator, so a soft key is a round sine and a hard one barks.
    # A slow chorus and a light tremolo from LFO 2; no SAT, over four notes it only makes mud. `bend`: more tine, a wider chorus, more room.
    dict(engine='FM6', idx=19, place=(6, 'PEBBLE POP'), name='NINTH CHORD', cat='KEYS', lcat='PLUCK', bseed=3053, bamt=20,  # #73
         p={
            'CHRD': 10, 'VOIC': 0, 'KTRK': 20, 'CHOR': 62, 'DLY': 20, 'REV': 40, 'SPRD': 44, 'FREEA': 48, 'FREEB': 3, 'E2ATK': 0, 'E2DEC': 94,
            'E2SUS': 0, 'E2REL': 76, 'E2FLT': 26, 'L2RATE': 70, 'TRIM': 101, 'E3': 9, 'E4': 2, 'E7': 12, 'E8': 0, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('VEL', 'E3', 10), 'MOD3': ('LFO2', 'AMP', 8), 'LTRIG': 1, 'L2TRIG': 1, 'E5': 20,
         },
         bend={
            'E3': 12, 'CHOR': 96, 'REV': 64, 'FREEA': 54, 'DLY': 40, 'TRIM': 98,
         }),
    dict(engine='WHEEL', idx=4, name='NIGHT BOX', cat='PLUCK', bseed=1503,  # #74
         p={
            'ATK': 15, 'DEC': 81, 'SUS': 0, 'REL': 72, 'EQLG': -6, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 5, 'AMODE': 1, 'ARATE': 1, 'AOCT': 2,
            'KTRK': 31, 'DLY': 25, 'REV': 51, 'FREEA': 66, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 76, 'E2SUS': 0, 'E2REL': 64, 'L2RATE': 21, 'L2WAVE': 1,
            'TRIM': 111, 'E2FLT': 11, 'E2SHP': 19, 'L2SHP': 2, 'E1': 8, 'E3': -4, 'E4': 2, 'E6': 20, 'E8': 0, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('CYCLE', 'CUT', 11), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71,
         },
         bend={
            'ATK': 25, 'DEC': 84, 'SUS': 1, 'REL': 65, 'ED_SHP': -8, 'LRATE': 26, 'LPHASE': 5, 'LFADE': 2, 'LD_FLT': 12, 'LD_SHP': 5, 'LD_AMP': 10,
            'KTRK': 22, 'DIST': 5, 'CHOR': 10, 'DLY': 24, 'REV': 58, 'DETUNE': 29, 'FREEA': 63, 'FREEB': 3, 'FREEC': 1, 'M2AMT': 13, 'M3AMT': 26,
            'M4AMT': -5, 'E2ATK': 12, 'E2DEC': 79, 'E2SUS': 10, 'E2REL': 52, 'L2RATE': 22, 'L2PHASE': 1, 'L2FADE': 11, 'E2FLT': 0, 'E3': -3, 'E4': 1,
            'E6': 30, 'E7': 13, 'SUB LEVEL': 5, 'CYCLE RISE': 2, 'CYCLE FALL': 64, 'CYCLE CURVE': -5, 'AMPENV SATN': -8, 'FILTERENV MRES': -2,
            'CYCLE PAN': -5, 'LFO2 MMODE': 9,
         }),
    dict(engine='PHYS', idx=2, name='GHOST HARP', cat='PLUCK', bseed=10920,  # #75
         p={
            'ATK': 0, 'SUS': 127, 'REL': 76, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 31, 'CHOR': 25, 'REV': 51, 'FREEA': 62, 'FREEB': 4,
            'E2ATK': 0, 'E2DEC': 79, 'E2SUS': 0, 'E2REL': 73, 'L2RATE': 10, 'L2WAVE': 1, 'TRIM': 87, 'E2FLT': 7, 'E1': 3, 'E2': 8, 'E3': 67, 'E4': 104,
            'E5': 70, 'E7': 30, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'E3', 5), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 110, 'CYCLE FALL': 110,
         },
         bend={
            'ATK': 13, 'DEC': 64, 'SUS': 119, 'REL': 68, 'ED_SHP': -12, 'LRATE': 22, 'LPHASE': 3, 'LFADE': 1, 'LD_FLT': -7, 'LD_SHP': 12, 'LD_AMP': 5,
            'KTRK': 26, 'DIST': 11, 'CHOR': 23, 'DLY': 3, 'REV': 56, 'DETUNE': 38, 'FREEA': 56, 'FREEB': 0, 'FREEC': 5, 'M2AMT': -8, 'M3AMT': 12,
            'E2ATK': 11, 'E2DEC': 84, 'E2SUS': 3, 'E2REL': 83, 'L2RATE': 8, 'L2PHASE': 11, 'L2FADE': 3, 'E2FLT': 6, 'E3': 71, 'E4': 106, 'E5': 64,
            'E6': 82, 'E7': 29, 'E8': 2, 'SUB LEVEL': 3, 'CYCLE RISE': 114, 'CYCLE FALL': 106, 'CYCLE CURVE': -2, 'AMPENV SATN': 12,
            'FILTERENV MRES': 4, 'CYCLE PAN': 9, 'LFO2 MMODE': -9,
         }),
    dict(engine='PHYS', idx=9, name='NURSERY KEYS', cat='PLUCK', bseed=26279,  # #76
         p={
            'ATK': 15, 'SUS': 127, 'REL': 71, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 17, 'DLY': 14, 'REV': 27, 'FREEA': 67, 'FREEB': 6,
            'E2ATK': 0, 'E2DEC': 61, 'E2SUS': 0, 'E2REL': 51, 'L2RATE': 30, 'L2WAVE': 1, 'TRANS': -24, 'TRIM': 116, 'E2FLT': 11, 'E2': 124, 'E3': 91, 'E4': 71,
            'E5': 10, 'E6': 107, 'E8': 21, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'E4', 5), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1,
            'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71, 'CHOR': 45, 'SPRD': 48,
         },
         bend={
            'ATK': 16, 'DEC': 77, 'SUS': 124, 'REL': 74, 'ED_SHP': -9, 'LRATE': 22, 'LPHASE': 8, 'LFADE': 4, 'LD_FLT': -3, 'LD_SHP': 13, 'LD_AMP': 7,
            'KTRK': 13, 'DIST': 9, 'CHOR': 53, 'DLY': 5, 'REV': 38, 'DETUNE': 48, 'FREEA': 76, 'FREEB': 10, 'FREEC': 2, 'M2AMT': -8, 'M3AMT': 4,
            'E2ATK': 8, 'E2DEC': 52, 'E2SUS': 6, 'E2REL': 50, 'L2RATE': 19, 'L2PHASE': 1, 'L2FADE': 3, 'E2FLT': 2, 'E2': 118, 'E3': 92, 'E4': 73,
            'E5': 7, 'E6': 114, 'E7': 13, 'E8': 11, 'SUB LEVEL': 3, 'CYCLE RISE': 9, 'CYCLE FALL': 82, 'CYCLE CURVE': -13, 'AMPENV SATN': 4,
            'FILTERENV MRES': 6, 'CYCLE PAN': 4, 'LFO2 MMODE': -7,
         }),
    dict(engine='PHYS', idx=3, name='NYLON GUT', cat='PLUCK', bseed=52646,  # #77
         p={
            'ATK': 0, 'SUS': 127, 'LRATE': 27, 'LWAVE': 1, 'LD_FLT': 5, 'AMODE': 1, 'AOCT': 2, 'AGATE': 108, 'KTRK': 31, 'CHOR': 23, 'REV': 32,
            'FREEA': 56, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 79, 'E2SUS': 0, 'E2REL': 69, 'L2RATE': 17, 'L2WAVE': 1, 'TRIM': 113, 'E2FLT': 11, 'E1': 1,
            'E2': 56, 'E3': 58, 'E4': 110, 'E5': 40, 'E6': 120, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'E5', 5), 'MOD3': ('CYCLE', 'CUT', 11),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71,
         },
         bend={
            'ATK': 2, 'DEC': 57, 'SUS': 126, 'REL': 56, 'ED_SHP': -8, 'LRATE': 39, 'LPHASE': 4, 'LFADE': 9, 'LD_FLT': 3, 'LD_SHP': 1, 'LD_AMP': 4,
            'KTRK': 24, 'DIST': 13, 'CHOR': 25, 'DLY': 6, 'REV': 25, 'DETUNE': 42, 'FREEA': 55, 'FREEB': 5, 'FREEC': 2, 'M2AMT': -2, 'M3AMT': 18,
            'E2ATK': 12, 'E2DEC': 89, 'E2SUS': 12, 'E2REL': 61, 'L2RATE': 25, 'L2PHASE': 3, 'L2FADE': 2, 'E2FLT': -2, 'E2': 58, 'E3': 56, 'E4': 106,
            'E5': 53, 'E6': 109, 'E7': 13, 'E8': 5, 'SUB LEVEL': 11, 'CYCLE RISE': 7, 'CYCLE FALL': 79, 'CYCLE CURVE': 1, 'AMPENV SATN': 6,
            'FILTERENV MRES': 2, 'CYCLE PAN': 8, 'LFO2 MMODE': 2,
         }),
    dict(engine='WAVE', idx=6, name='DIGI PLUCK', cat='PLUCK', bseed=1732,  # #78
         p={
            'ATK': 0, 'DEC': 90, 'SUS': 0, 'REL': 76, 'ED_SHP': 51, 'LRATE': 27, 'LWAVE': 1, 'LD_SHP': 9, 'KTRK': 27, 'CHOR': 25, 'DLY': 23, 'REV': 32,
            'FREEA': 58, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 84, 'E2SUS': 0, 'E2REL': 69, 'L2RATE': 27, 'L2WAVE': 1, 'TRIM': 124, 'E2FLT': 11, 'L2FLT': 5,
            'E1': 10, 'E2': 20, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'SHP', 16), 'MOD3': ('ENV2', 'E6', 17), 'MOD4': ('CYCLE', 'SHP', 9),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 77,
         },
         bend={
            'ATK': 2, 'DEC': 92, 'SUS': 2, 'REL': 65, 'ED_SHP': 46, 'LRATE': 17, 'LPHASE': 8, 'LFADE': 3, 'LD_FLT': -2, 'LD_SHP': 18, 'LD_AMP': 4,
            'KTRK': 22, 'DIST': 11, 'CHOR': 26, 'DLY': 26, 'REV': 25, 'DETUNE': 52, 'FREEA': 63, 'FREEB': 3, 'FREEC': 9, 'M2AMT': 19, 'M3AMT': 19,
            'M4AMT': 2, 'M5AMT': 1, 'E2ATK': 6, 'E2DEC': 71, 'E2SUS': 7, 'E2REL': 82, 'L2RATE': 33, 'L2PHASE': 10, 'L2FADE': 3, 'E2FLT': 20, 'E2': 16,
            'E3': 5, 'E4': 4, 'E6': 3, 'SUB LEVEL': 5, 'CYCLE RISE': 1, 'CYCLE FALL': 66, 'CYCLE CURVE': -5, 'AMPENV SATN': -7, 'FILTERENV MRES': -2,
            'CYCLE PAN': -2, 'LFO2 MMODE': -10,
         }),
    dict(engine='ANALOG', idx=13, name='SFORZANDO', cat='KEYS', bseed=50979,  # #79
         p={
            'ATK': 22, 'DEC': 79, 'SUS': 70, 'REL': 66, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 17, 'CHOR': 77, 'REV': 25, 'FREEA': 31,
            'FREEB': 6, 'E2ATK': 32, 'E2DEC': 76, 'E2SUS': 57, 'E2REL': 66, 'TRIM': 101, 'E2FLT': 37, 'E2': 7, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('VEL', 'CUT', 10), 'MOD3': ('CYCLE', 'CUT', 5), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 88, 'CYCLE FALL': 88, 'CYCLE SYNC': 1,
            'LSYNC': 1, 'SPRD': 48,
         },
         bend={
            'ATK': 20, 'DEC': 87, 'SUS': 82, 'REL': 75, 'ED_SHP': -3, 'LRATE': 29, 'LPHASE': 10, 'LFADE': 3, 'LD_FLT': 13, 'LD_SHP': -2, 'LD_AMP': 5,
            'KTRK': 21, 'DIST': 5, 'CHOR': 76, 'DLY': 12, 'REV': 14, 'DETUNE': 53, 'FREEA': 38, 'FREEB': 2, 'FREEC': 7, 'M2AMT': -2, 'M3AMT': -6,
            'E2ATK': 27, 'E2DEC': 71, 'E2SUS': 60, 'E2REL': 76, 'L2RATE': 63, 'L2PHASE': 7, 'L2FADE': 2, 'E2FLT': 38, 'E2': 4, 'E3': 73, 'E4': 9,
            'E7': 6, 'SUB LEVEL': 7, 'CYCLE CURVE': 11, 'AMPENV SATN': 1, 'FILTERENV MRES': 4, 'CYCLE PAN': 9, 'LFO2 MMODE': 10,
         }),
    dict(engine='FM6', idx=5, name='BIG STAB', cat='KEYS', bseed=16934,  # #80
         p={
            'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 17, 'DIST': 25, 'CHOR': 32, 'REV': 25, 'FREEA': 64, 'FREEB': 4, 'E2ATK': 22, 'E2DEC': 86,
            'E2SUS': 76, 'E2REL': 66, 'TRIM': 111, 'E2FLT': 17, 'E2': 1, 'E3': -8, 'E6': 4, 'E8': 3, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('ENV2', 'E3', 17), 'MOD3': ('CYCLE', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 88, 'CYCLE FALL': 88, 'CYCLE SYNC': 1,
            'LSYNC': 1,
         },
         bend={
            'ATK': 36, 'DEC': 59, 'SUS': 120, 'REL': 37, 'ED_SHP': -7, 'LRATE': 31, 'LPHASE': 5, 'LFADE': 7, 'LD_FLT': -4, 'LD_SHP': 6, 'LD_AMP': 11,
            'KTRK': 24, 'DIST': 36, 'CHOR': 21, 'DLY': 3, 'REV': 23, 'DETUNE': 35, 'FREEA': 72, 'FREEB': 9, 'FREEC': 9, 'M2AMT': 20, 'M3AMT': -1,
            'E2ATK': 18, 'E2DEC': 92, 'E2SUS': 64, 'E2REL': 55, 'L2RATE': 67, 'L2PHASE': 5, 'L2FADE': 2, 'E2FLT': 13, 'E2': 2, 'E3': 2, 'E5': 8,
            'E6': 3, 'E7': 4, 'SUB LEVEL': 4, 'CYCLE CURVE': -12, 'AMPENV SATN': -5, 'FILTERENV MRES': -4, 'CYCLE PAN': 12, 'LFO2 MMODE': 13,
         },
         bfm=[
            61, 58, 35, 63, 97, 93, 80, 8, 78, 69, 54, 46, 57, 98, 91, 91, 0, 89, 41, 46, 38, 67, 97, 78, 80, 3, 73, 58, 53, 37, 62, 98, 91, 91, 0,
            90, 61, 45, 30, 50, 97, 87, 83, 8, 81, 74, 43, 48, 67, 98, 93, 91, 0, 96, 80, 60, 99, 60, 46, 50, 50, 34, 45, 6, 10,
         ]),
    dict(engine='FM6', idx=6, name='FROST BELLS', cat='KEYS', bseed=13613,  # #81
         p={
            'EQLG': -5, 'CHOR': 13, 'REV': 70, 'FREEB': 17, 'E2ATK': 0, 'E2DEC': 98, 'E2SUS': 0, 'E2REL': 88, 'ITYPE': 1, 'IA': 40, 'IB': 127,
            'IC': 112, 'TRIM': 97, 'E6': 2, 'E7': 13, 'E8': 1, 'MOD1': ('AT', 'SHP', 12), 'MOD2': ('CYCLE', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1,
            'SUB LEVEL': 51, 'SUB OCTAVE': 0, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 100, 'CYCLE CURVE': -21,
         },
         bend={
            'ATK': 3, 'DEC': 93, 'SUS': 1, 'REL': 81, 'ED_SHP': -13, 'LRATE': 63, 'LPHASE': 8, 'LFADE': 10, 'LD_FLT': 6, 'LD_SHP': -5, 'LD_AMP': 4,
            'KTRK': 29, 'DIST': 2, 'CHOR': 11, 'DLY': 7, 'REV': 79, 'DETUNE': 51, 'FREEA': 80, 'FREEB': 18, 'FREEC': 1, 'M2AMT': -8, 'E2ATK': 12,
            'E2DEC': 102, 'E2SUS': 2, 'E2REL': 82, 'L2RATE': 73, 'L2PHASE': 2, 'L2FADE': 4, 'IA': 41, 'IB': 119, 'IC': 114, 'IMIX': 124, 'E2FLT': 9,
            'E2': -1, 'E3': -5, 'E5': 11, 'E6': 1, 'E7': 8, 'SUB LEVEL': 60, 'CYCLE RISE': 1, 'CYCLE FALL': 97, 'CYCLE CURVE': -15, 'AMPENV SATN': 2,
            'FILTERENV MRES': -6, 'CYCLE PAN': 9, 'LFO2 MMODE': -8,
         },
         bfm=[
            95, 61, 44, 41, 90, 57, 1, 1, 53, 91, 58, 42, 53, 98, 51, 1, 0, 79, 93, 58, 38, 42, 94, 65, 8, 9, 74, 96, 47, 29, 48, 98, 71, 1, 0, 83,
            89, 36, 29, 34, 92, 69, 1, 9, 86, 89, 41, 28, 40, 98, 81, 1, 0, 97, 99, 99, 99, 99, 50, 50, 50, 28, 8, 0, 1,
         ]),
    dict(engine='FM6', idx=10, name='SALOON KEYS', cat='KEYS', bseed=48523,  # #82
         p={
            'KTRK': 27, 'CHOR': 84, 'REV': 18, 'FREEA': 57, 'FREEB': 4, 'E2ATK': 0, 'E2DEC': 83, 'E2SUS': 0, 'E2REL': 71, 'L2RATE': 27, 'TRIM': 110,
            'E2FLT': 17, 'E3': 7, 'E6': 3, 'E7': 71, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'E3', 7), 'MOD3': ('LFO2', 'E7', 5),
            'MOD4': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'L2SYNC': 2, 'SPRD': 80,
         },
         bend={
            'ATK': 8, 'DEC': 89, 'SUS': 111, 'REL': 38, 'ED_SHP': -11, 'LRATE': 55, 'LPHASE': 8, 'LFADE': 8, 'LD_FLT': 11, 'LD_SHP': -7, 'LD_AMP': 2,
            'KTRK': 35, 'DIST': 6, 'CHOR': 87, 'DLY': 13, 'REV': 19, 'DETUNE': 41, 'FREEA': 60, 'FREEB': 9, 'FREEC': 6, 'M2AMT': 8, 'M3AMT': 7,
            'M4AMT': 3, 'E2ATK': 7, 'E2DEC': 84, 'E2SUS': 5, 'E2REL': 61, 'L2RATE': 35, 'L2PHASE': 3, 'L2FADE': 6, 'E2FLT': 13, 'E2': -1, 'E3': 18,
            'E5': 9, 'E6': 4, 'E7': 84, 'SUB LEVEL': 13, 'CYCLE CURVE': 12, 'AMPENV SATN': -3, 'FILTERENV MRES': -3, 'CYCLE PAN': -4,
            'LFO2 MMODE': 13,
         },
         bfm=[
            96, 32, 35, 59, 98, 71, 3, 4, 45, 89, 31, 28, 69, 98, 94, 89, 0, 76, 89, 61, 30, 52, 93, 64, 7, 1, 75, 96, 14, 24, 43, 98, 96, 91, 0, 92,
            96, 54, 30, 74, 97, 71, 1, 1, 61, 87, 17, 31, 69, 98, 95, 93, 0, 96, 99, 99, 99, 99, 50, 50, 50, 33, 30, 0, 4,
         ]),
    dict(engine='FM6', idx=4, name='TINE ROOM', cat='KEYS', bseed=14977,  # #83
         p={
            'KTRK': 27, 'CHOR': 51, 'REV': 28, 'FREEA': 64, 'FREEB': 3, 'E2ATK': 0, 'E2DEC': 86, 'E2SUS': 0, 'E2REL': 73, 'L2RATE': 81, 'TRIM': 107,
            'E2FLT': 11, 'E5': 30, 'E6': 3, 'E7': 13, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'E3', 7), 'MOD3': ('LFO2', 'AMP', 9),
            'MOD4': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 51, 'SUB OCTAVE': 0, 'CYCLE RISE': 88, 'CYCLE FALL': 88,
            'CYCLE SYNC': 1,
         },
         bend={
            'ATK': 0, 'DEC': 90, 'SUS': 105, 'REL': 38, 'ED_SHP': 2, 'LRATE': 73, 'LPHASE': 9, 'LFADE': 1, 'LD_FLT': -3, 'LD_SHP': 1, 'LD_AMP': 9,
            'KTRK': 30, 'DIST': 10, 'CHOR': 64, 'DLY': 9, 'REV': 15, 'DETUNE': 50, 'FREEA': 66, 'FREEB': 2, 'FREEC': 5, 'M2AMT': 3, 'M3AMT': -4,
            'M4AMT': 19, 'E2ATK': 6, 'E2DEC': 85, 'E2SUS': 13, 'E2REL': 79, 'L2RATE': 83, 'L2PHASE': 6, 'L2FADE': 2, 'E2FLT': 6, 'E2': 1, 'E3': -5,
            'E5': 24, 'E6': 2, 'E7': 26, 'SUB LEVEL': 43, 'CYCLE CURVE': 12, 'AMPENV SATN': -7, 'FILTERENV MRES': 2, 'CYCLE PAN': -12, 'LFO2 MMODE': 8,
         },
         bfm=[
            88, 43, 32, 62, 96, 87, 9, 6, 59, 92, 22, 15, 63, 98, 96, 91, 0, 76, 88, 61, 44, 62, 95, 55, 9, 3, 58, 89, 25, 23, 55, 98, 98, 93, 0, 89,
            85, 53, 43, 88, 95, 68, 1, 10, 49, 86, 32, 31, 64, 98, 97, 93, 0, 99, 99, 99, 99, 99, 50, 50, 50, 25, 34, 0, 2,
         ]),
    dict(engine='FM6', idx=13, name='TUBE BELLS', cat='KEYS', bseed=52410,  # #84
         p={
            'CHOR': 8, 'REV': 38, 'FREEB': 17, 'TRIM': 107, 'E8': 42, 'MOD1': ('AT', 'SHP', 12), 'MOD2': ('CYCLE', 'E3', 4), 'LTRIG': 1, 'L2TRIG': 1,
            'SUB LEVEL': 41, 'SUB OCTAVE': 0, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 105, 'CYCLE CURVE': -31,
         },
         bend={
            'ATK': 7, 'DEC': 97, 'SUS': 2, 'REL': 62, 'ED_SHP': 9, 'LRATE': 69, 'LPHASE': 4, 'LFADE': 2, 'LD_FLT': -12, 'LD_SHP': 10, 'LD_AMP': 6,
            'KTRK': 21, 'DIST': 7, 'CHOR': 1, 'DLY': 1, 'REV': 44, 'DETUNE': 36, 'FREEA': 77, 'FREEB': 22, 'FREEC': 6, 'M2AMT': 3, 'E2ATK': 23,
            'E2DEC': 67, 'E2SUS': 100, 'E2REL': 61, 'L2RATE': 65, 'L2PHASE': 11, 'L2FADE': 6, 'E2FLT': 2, 'E2': -1, 'E3': 4, 'E5': 1, 'E6': 1, 'E7': 7,
            'SUB LEVEL': 54, 'CYCLE RISE': 13, 'CYCLE FALL': 92, 'CYCLE CURVE': -19, 'AMPENV SATN': -2, 'FILTERENV MRES': 9, 'CYCLE PAN': -13,
            'LFO2 MMODE': 6,
         },
         bfm=[
            90, 53, 48, 46, 89, 44, 7, 5, 40, 98, 52, 30, 42, 98, 69, 1, 0, 64, 90, 54, 28, 51, 92, 57, 3, 6, 64, 97, 40, 23, 44, 98, 81, 1, 0, 75,
            90, 37, 21, 54, 89, 62, 5, 6, 85, 96, 30, 27, 54, 98, 89, 1, 0, 99, 99, 99, 99, 99, 50, 50, 50, 44, 7, 0, 7,
         ]),
    # A very soft piano, felt between hammer and string (after Budd and Eno, The Pearl): FM6 patch FELT, the strike rounded, its overtones gone first, a quiet second string that beats slowly, half a pedal, a room around it.
    # End B: brighter and wider, a shorter ring.
    dict(engine='FM6', idx=21, place=(2, 'CLAVICLE'), name='FELT PIANO', cat='KEYS', bseed=2836, bamt=20,  # #85
         p={
            'KTRK': 20, 'CHOR': 14, 'DLY': 10, 'REV': 58, 'SPRD': 30, 'FREEA': 58, 'FREEB': 0, 'TRIM': 112, 'E7': 4, 'E8': 48,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    # A hollow tube struck once and drowned in the hall (after Plastikman's "Consumed"): a burst of noise and square rings in the TWIN comb tuned to the note, its feedback negative (odd partials: a pipe closed at one end).
    # Root, fifth and octave, no third, so it fits over any bass line. `bend`: the pipe rings longer in a bigger hall.
    dict(engine='ANALOG', idx=50, place=(6, 'TIN TOLL'), name='PIPE STAB', cat='KEYS', bseed=38194, bamt=20,  # #86
         p={
            'CHRD': 9, 'VOIC': 0, 'ATK': 10, 'DEC': 86, 'SUS': 0, 'REL': 62, 'KTRK': 10, 'CHOR': 20, 'DLY': 30, 'REV': 96, 'SPRD': 40, 'TWTYPE': 6,
            'CUT2': 12, 'RES2': -54, 'FREEA': 12, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 40, 'E2SUS': 0, 'E2REL': 40, 'E2FLT': 52, 'TRIM': 108, 'E1': 1,
            'E2': 6, 'E3': 0, 'E4': 60, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'DEC': 96, 'FREEA': 17, 'RES2': -60, 'REV': 116, 'CHOR': 44, 'TRIM': 109,
         }),
    dict(engine='WHEEL', idx=3, name='JAZZ CLUB', cat='KEYS', bseed=33695,  # #87
         p={
            'SUS': 127, 'REL': 44, 'REV': 19, 'FREEA': 67, 'E2ATK': 0, 'E2DEC': 73, 'E2SUS': 0, 'E2REL': 47, 'L2RATE': 23, 'E2SHP': 8, 'E5': 2,
            'E6': 45, 'E7': 12, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO2', 'SHP', 3), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'L2SYNC': 1, 'ATK': 15, 'CHOR': 75, 'SPRD': 80,
         },
         bend={
            'ATK': 22, 'DEC': 57, 'SUS': 125, 'REL': 51, 'ED_SHP': 11, 'LRATE': 71, 'LPHASE': 8, 'LFADE': 13, 'LD_FLT': 8, 'LD_SHP': -2, 'LD_AMP': 7,
            'KTRK': 31, 'DIST': 7, 'CHOR': 81, 'DLY': 13, 'REV': 28, 'DETUNE': 39, 'FREEA': 64, 'FREEB': 3, 'FREEC': 1, 'M2AMT': -6, 'M3AMT': -2,
            'M4AMT': -2, 'E2ATK': 8, 'E2DEC': 68, 'E2SUS': 6, 'E2REL': 58, 'L2RATE': 20, 'L2PHASE': 9, 'L2FADE': 7, 'E2FLT': -3, 'E3': 1, 'E4': 1,
            'E6': 42, 'E7': 19, 'SUB LEVEL': 3, 'CYCLE CURVE': 6, 'AMPENV SATN': -13, 'FILTERENV MRES': -2, 'CYCLE PAN': 2, 'LFO2 MMODE': -4,
         }),
    dict(engine='PHYS', idx=10, name='FAUX HARPSI', cat='KEYS', bseed=5068,  # #88
         p={
            'ATK': 15, 'SUS': 127, 'REL': 59, 'KTRK': 27, 'REV': 22, 'FREEA': 64, 'FREEB': 4, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 0, 'E2REL': 56,
            'L2RATE': 23, 'ITYPE': 1, 'IA': 76, 'IB': 127, 'IC': 112, 'TRIM': 109, 'E2FLT': 11, 'L2FLT': 4, 'E1': 1, 'E2': 71, 'E3': 107, 'E4': 44,
            'E5': 11, 'E6': 127, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E5', 11), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 0,
            'CYCLE FALL': 77, 'L2SYNC': 1, 'CHOR': 60, 'SPRD': 64,
         },
         bend={
            'ATK': 18, 'DEC': 60, 'SUS': 124, 'REL': 71, 'ED_SHP': -2, 'LRATE': 56, 'LPHASE': 8, 'LFADE': 10, 'LD_FLT': 11, 'LD_SHP': -3,
            'LD_AMP': 8, 'KTRK': 37, 'DIST': 13, 'CHOR': 61, 'DLY': 2, 'REV': 28, 'DETUNE': 53, 'FREEA': 63, 'FREEB': 8, 'FREEC': 13, 'M2AMT': 3,
            'M3AMT': -1, 'E2ATK': 8, 'E2DEC': 64, 'E2SUS': 8, 'E2REL': 47, 'L2RATE': 13, 'L2PHASE': 4, 'L2FADE': 5, 'IA': 92, 'IB': 122, 'IC': 122,
            'IMIX': 119, 'E2FLT': 19, 'E2': 74, 'E3': 114, 'E4': 49, 'E5': 23, 'E6': 119, 'E7': 2, 'E8': 3, 'SUB LEVEL': 4, 'CYCLE RISE': 13,
            'CYCLE FALL': 85, 'CYCLE CURVE': -12, 'AMPENV SATN': -12, 'FILTERENV MRES': 0, 'CYCLE PAN': 13, 'LFO2 MMODE': -7,
         }),
    dict(engine='PHYS', idx=5, name='MOTOR VIBES', cat='KEYS', bseed=33642,  # #89
         p={
            'ATK': 0, 'SUS': 84, 'REL': 83, 'EQLG': -4, 'KTRK': 27, 'DLY': 18, 'REV': 38, 'FREEA': 60, 'FREEB': 4, 'E2ATK': 0, 'E2DEC': 103,
            'E2SUS': 0, 'E2REL': 83, 'L2RATE': 89, 'TRANS': -24, 'TRIM': 127, 'E2FLT': 17, 'E2': 110, 'E3': 77, 'E4': 127, 'E5': 18, 'E6': 80, 'E8': 7,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'AMP', 17), 'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'ED_FLT': 30,
         },
         bend={
            'ATK': 13, 'DEC': 65, 'SUS': 66, 'REL': 71, 'ED_SHP': -8, 'LRATE': 58, 'LPHASE': 13, 'LFADE': 6, 'LD_FLT': 2, 'LD_SHP': 2, 'LD_AMP': 7,
            'KTRK': 16, 'DIST': 9, 'CHOR': 12, 'DLY': 8, 'REV': 37, 'DETUNE': 50, 'FREEA': 61, 'FREEB': 3, 'FREEC': 9, 'M2AMT': 6, 'M3AMT': -2,
            'E2ATK': 1, 'E2DEC': 113, 'E2SUS': 11, 'E2REL': 91, 'L2RATE': 102, 'L2PHASE': 8, 'L2FADE': 4, 'E2FLT': 26, 'E2': 104, 'E3': 78,
            'E4': 126, 'E5': 25, 'E6': 76, 'E7': 10, 'E8': 15, 'SUB LEVEL': 2, 'CYCLE CURVE': -9, 'AMPENV SATN': -4, 'FILTERENV MRES': -2,
            'CYCLE PAN': -7, 'LFO2 MMODE': 2,
         }),
    dict(engine='PHYS', idx=4, name='ROSEWOOD', cat='KEYS', bseed=18159,  # #90
         p={
            'ATK': 0, 'SUS': 127, 'REL': 59, 'LRATE': 40, 'LD_FLT': 4, 'RES2': 21, 'KTRK': 27, 'REV': 14, 'TWTYPE': 1, 'FREEA': 41, 'FREEB': 8,
            'FREED': 2, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 0, 'E2REL': 56, 'L2RATE': 23, 'CUT2': 47, 'TRANS': -24, 'TRIM': 127, 'E2FLT': 31, 'E2': 116, 'E3': 47,
            'E4': 57, 'E5': 24, 'E6': 100, 'E8': 47, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'E5', 17), 'MOD3': ('LFO2', 'E3', 4), 'LTRIG': 1,
            'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 17, 'CYCLE MODE': 1, 'CYCLE RISE': 0, 'CYCLE FALL': 71, 'LSYNC': 3, 'L2SYNC': 1,
         },
         bend={
            'ATK': 9, 'DEC': 79, 'SUS': 116, 'REL': 56, 'ED_SHP': -7, 'LRATE': 39, 'LPHASE': 12, 'LFADE': 5, 'LD_FLT': -4, 'LD_SHP': -5, 'LD_AMP': 12,
            'RES2': 14, 'DRV2': 3, 'KTRK': 35, 'DIST': 3, 'CHOR': 5, 'DLY': 10, 'REV': 17, 'DETUNE': 34, 'FREEA': 46, 'FREEB': 5, 'FREEC': 2,
            'M2AMT': 9, 'M3AMT': -4, 'E2ATK': 4, 'E2DEC': 69, 'E2SUS': 4, 'E2REL': 49, 'L2RATE': 13, 'L2PHASE': 10, 'L2FADE': 13, 'BLEND': 13,
            'CUT2': 45, 'E2FLT': 29, 'E2': 103, 'E3': 48, 'E4': 54, 'E5': 36, 'E6': 99, 'E7': 13, 'E8': 59, 'TWIN KTRK2': 10, 'TWIN ENV2': 21,
            'TWIN LFO1': -12, 'TWIN LFO2': -7, 'SUB LEVEL': 4, 'CYCLE RISE': 10, 'CYCLE FALL': 83, 'CYCLE CURVE': -10, 'AMPENV SATN': 8,
            'FILTERENV FBLND': -10, 'FILTERENV FDRV': 1, 'FILTERENV MRES': 2, 'CYCLE TCUT': 3, 'CYCLE PAN': 12, 'LFO2 TRES': -8, 'LFO2 MMODE': 9,
            'LFO2 FBLND': 5,
         }),
    dict(engine='WAVE', idx=4, name='DRAWBARS', cat='KEYS', bseed=64558,  # #91
         p={
            'DEC': 64, 'SUS': 47, 'REL': 44, 'LRATE': 32, 'LD_SHP': 6, 'DIST': 7, 'CHOR': 89, 'REV': 25, 'FREEA': 67, 'E2ATK': 0, 'E2DEC': 79,
            'E2SUS': 0, 'E2REL': 47, 'TRIM': 115, 'E2SHP': 16, 'E1': 4, 'E2': 32, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'E3', 11),
            'MOD3': ('CYCLE', 'CHO', 11), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 98, 'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1,
            'LSYNC': 2, 'ATK': 15, 'SPRD': 48, 'ED_FLT': 48,
         },
         bend={
            'ATK': 28, 'DEC': 68, 'SUS': 45, 'REL': 31, 'ED_SHP': -4, 'LRATE': 38, 'LPHASE': 7, 'LFADE': 11, 'LD_FLT': -1, 'LD_SHP': 13, 'LD_AMP': 7,
            'KTRK': 24, 'DIST': 17, 'CHOR': 88, 'DLY': 4, 'REV': 23, 'DETUNE': 47, 'FREEA': 71, 'FREEB': 3, 'FREEC': 5, 'M2AMT': 16, 'M3AMT': 17,
            'M4AMT': 9, 'E2ATK': 4, 'E2DEC': 70, 'E2SUS': 3, 'E2REL': 60, 'L2RATE': 71, 'L2PHASE': 11, 'L2FADE': 2, 'E2FLT': -9, 'E2': 22, 'E3': 2,
            'E4': 12, 'E6': 3, 'SUB LEVEL': 105, 'CYCLE CURVE': 6, 'AMPENV SATN': 4, 'FILTERENV MRES': -2, 'CYCLE PAN': -1, 'LFO2 MMODE': 4,
         }),
    dict(engine='WAVE', idx=16, name='PLATE BELL', cat='KEYS', bseed=43471,  # #92
         p={
            'ATK': 0, 'DEC': 109, 'SUS': 0, 'REL': 106, 'ED_SHP': 45, 'KTRK': 27, 'CHOR': 15, 'REV': 64, 'FREEA': 55, 'FREEB': 4, 'E2ATK': 0,
            'E2DEC': 100, 'E2SUS': 0, 'E2REL': 88, 'L2RATE': 23, 'TRIM': 108, 'E2FLT': 21, 'L2SHP': 5, 'E1': 23, 'E2': 30, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('VEL', 'SHP', 13), 'MOD3': ('AENV', 'E3', 13), 'MOD4': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1,
            'CYCLE RISE': 0, 'CYCLE FALL': 100, 'CYCLE CURVE': -21, 'L2SYNC': 1,
         },
         bend={
            'ATK': 7, 'DEC': 112, 'SUS': 2, 'REL': 101, 'ED_SHP': 46, 'LRATE': 65, 'LPHASE': 5, 'LFADE': 11, 'LD_FLT': 13, 'LD_SHP': -13, 'LD_AMP': 1,
            'KTRK': 23, 'DIST': 13, 'CHOR': 2, 'DLY': 6, 'REV': 77, 'DETUNE': 43, 'FREEA': 57, 'FREEB': 4, 'FREEC': 8, 'M2AMT': 15, 'M3AMT': 10,
            'M4AMT': 14, 'M5AMT': 18, 'E2ATK': 10, 'E2DEC': 93, 'E2SUS': 9, 'E2REL': 100, 'L2RATE': 18, 'L2PHASE': 1, 'L2FADE': 12, 'E2FLT': 30,
            'E2': 18, 'E3': 6, 'E4': 3, 'E6': 9, 'SUB LEVEL': 7, 'CYCLE RISE': 8, 'CYCLE FALL': 110, 'CYCLE CURVE': -25, 'AMPENV SATN': 5,
            'FILTERENV MRES': -1, 'CYCLE PAN': 13, 'LFO2 MMODE': -3,
         }),
    dict(engine='WAVE', idx=9, name='SYNTH BRASS', cat='KEYS', bseed=32560,  # #93
         p={
            'ATK': 44, 'DEC': 83, 'SUS': 114, 'REL': 64, 'LRATE': 27, 'LD_FLT': 4, 'KTRK': 27, 'CHOR': 62, 'REV': 25, 'FREEA': 44, 'FREEB': 4,
            'E2ATK': 56, 'E2DEC': 83, 'E2SUS': 64, 'E2REL': 69, 'L2RATE': 87, 'L2FADE': 100, 'TRIM': 111, 'E2FLT': 24, 'E2SHP': 32, 'L2PIT': 1,
            'E1': 6, 'E2': 30, 'E6': 8, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'SHP', 10), 'MOD3': ('ENV2', 'E6', 11),
            'MOD4': ('CYCLE', 'SHP', 11), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1, 'CYCLE RISE': 91, 'CYCLE FALL': 127, 'LSYNC': 2, 'SPRD': 32,
         },
         bend={
            'ATK': 45, 'DEC': 81, 'SUS': 125, 'REL': 76, 'ED_SHP': -13, 'LRATE': 35, 'LPHASE': 11, 'LFADE': 10, 'LD_FLT': -3, 'LD_SHP': 8,
            'LD_AMP': 9, 'KTRK': 39, 'DIST': 12, 'CHOR': 72, 'DLY': 11, 'REV': 28, 'DETUNE': 49, 'FREEB': 1, 'FREEC': 4, 'M2AMT': -1, 'M3AMT': 16,
            'M4AMT': 8, 'M5AMT': 35, 'E2ATK': 66, 'E2DEC': 76, 'E2SUS': 57, 'E2REL': 60, 'L2RATE': 96, 'L2PHASE': 9, 'L2FADE': 88, 'E2FLT': 20,
            'E2': 32, 'E3': 6, 'E4': 8, 'E6': 4, 'SUB LEVEL': 4, 'CYCLE RISE': 81, 'CYCLE FALL': 119, 'CYCLE CURVE': -4, 'AMPENV SATN': 3,
            'FILTERENV MRES': 1, 'CYCLE PAN': 1, 'LFO2 MMODE': 13,
         }),
    dict(engine='WAVE', idx=5, name='WAVE CHIMES', cat='KEYS', bseed=22320,  # #94
         p={
            'ATK': 0, 'DEC': 109, 'SUS': 0, 'REL': 106, 'ED_SHP': 61, 'KTRK': 27, 'CHOR': 15, 'REV': 64, 'FREEA': 70, 'FREEB': 3, 'E2ATK': 0,
            'E2DEC': 100, 'E2SUS': 0, 'E2REL': 88, 'L2RATE': 27, 'TRIM': 105, 'E2FLT': 11, 'L2FLT': 5, 'E1': 12, 'E2': 30, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('VEL', 'SHP', 13), 'MOD3': ('AENV', 'E3', 17), 'MOD4': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'CYCLE MODE': 1,
            'CYCLE RISE': 0, 'CYCLE FALL': 95, 'L2SYNC': 2,
         },
         bend={
            'ATK': 13, 'DEC': 111, 'SUS': 1, 'REL': 99, 'ED_SHP': 48, 'LRATE': 71, 'LPHASE': 13, 'LFADE': 5, 'LD_FLT': 6, 'LD_SHP': 4, 'LD_AMP': 1,
            'KTRK': 37, 'DIST': 13, 'CHOR': 16, 'DLY': 13, 'REV': 62, 'DETUNE': 47, 'FREEA': 65, 'FREEB': 5, 'FREEC': 5, 'M2AMT': 22, 'M3AMT': 25,
            'M4AMT': 6, 'M5AMT': 14, 'E2ATK': 9, 'E2DEC': 93, 'E2SUS': 3, 'E2REL': 85, 'L2RATE': 14, 'L2PHASE': 10, 'L2FADE': 5, 'E2FLT': 19, 'E2': 34,
            'E3': 5, 'E4': 1, 'E6': 4, 'SUB LEVEL': 4, 'CYCLE RISE': 4, 'CYCLE FALL': 88, 'CYCLE CURVE': -7, 'AMPENV SATN': -1, 'FILTERENV MRES': 6,
            'CYCLE PAN': 2, 'LFO2 MMODE': -10,
         }),
    # b13 (2026-11-14, owner: the factory drums removed): The Reese of Clipper's HYBRID patch REESE (isod89/clipper-fm1, GPL-3.0; firmware/src/hybrid_patches.h): two saws 27 cents apart (WAVE 1 and 2 SAW,
    # DTN 27), a sine sub an octave under at 70, a 24 dB low-pass at 56 with a slow drift on it, drive: the beating DnB / dub bass, held.
    # From ELASTIC BASS's values; End B from the seed.
    dict(engine='WAVE', idx=44, was=(2, 6), name='NIGHT REESE', cat='BASS', lcat='PERC', bseed=55474,  # #95 (b13: was DEEP KICK, a drum; listed at its place: no number moves)
         p={
            'DEC': 76, 'SUS': 127, 'REL': 55, 'KTRK': 0, 'TRANS': -12, 'DIST': 20, 'VOICE': 2, 'GLIDE': 40, 'GLMODE': 1, 'FREEA': 56, 'FREEB': 20,
            'FREED': 2, 'E2ATK': 0, 'E2DEC': 71, 'E2SUS': 13, 'E2REL': 54, 'L2RATE': 27, 'L2WAVE': 1, 'EQHG': -4, 'EQHF': -8, 'DKDEP': 14,
            'TRIM': 112, 'DKSRC': 0, 'E2FLT': 27, 'L2FLT': 4, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 100, 'CYCLE FALL': 100, 'SUB LEVEL': 70, 'MOD3': ('AENV', 'E3', 9), 'E1': 30, 'E3': 29, 'E6': 27,
         }),
    # b13 (2026-11-14, owner: the factory drums removed; "a real sound"): Felucca's own factory preset PHASE ORGAN (eng_*.c PRESETS, Leo Kuroshita /
    # Hugelton Instruments, GPL-3.0), its values as the engine's preset loads them; added only AT -> CUT (non-FX) and TRIM. End B from the seed.
    dict(engine='WAVE', idx=35, was=(2, 10), name='PHASE ORGAN', cat='KEYS', lcat='PERC', bseed=14853,  # #96 (b13: was HARD KICK, a drum; listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 127, 'SUS': 127, 'REL': 30, 'KTRK': 0, 'DIST': 0, 'CHOR': 40, 'DLY': 0, 'REV': 30, 'TRIM': 100, 'LTRIG': 1, 'L2TRIG': 1,
            'MOD1': ('AT', 'CUT', 12), 'E1': 30, 'E4': 28,
         }),
    # b13 (2026-11-14, owner: the factory drums removed): Clipper's MOOG BASS (GPL-3.0, hybrid_patches.h) on TRIO: three saws, two of them an octave under, into the low-pass with a snappy filter
    # envelope and drive, mono with glide: the classic mono bass (synthwave 16ths, Detroit, house).
    # From BREADBIN's values; End B from the seed.
    dict(engine='ANALOG', idx=54, was=(6, 7), name='FAT MONO', cat='BASS', lcat='PERC', bseed=8464,  # #97 (b13: was FIELD CLANK, a drum; listed at its place: no number moves)
         p={
            'DEC': 74, 'SUS': 58, 'REL': 55, 'RES2': 41, 'KTRK': 0, 'TRANS': -12, 'VOICE': 2, 'GLIDE': 40, 'GLMODE': 1, 'TWTYPE': 1, 'FREEA': 40,
            'FREEB': 20, 'E2ATK': 19, 'E2DEC': 75, 'E2SUS': 28, 'E2REL': 56, 'L2RATE': 27, 'L2WAVE': 1, 'EQHG': -4, 'EQHF': -8, 'CUT2': 37,
            'DKDEP': 15, 'TRIM': 108, 'DKSRC': 0, 'MOD1': ('AT', 'SAT', 14), 'MOD2': ('VEL', 'CUT2', 6), 'MOD3': ('CYCLE', 'CUT2', 7), 'LTRIG': 1,
            'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 19, 'TWIN LFO2': 4, 'SUB LEVEL': 60, 'CYCLE RISE': 100, 'CYCLE FALL': 100, 'DIST': 20, 'E2': 4,
            'E8': -12, 'SUB WAVE': 2,
         }),
    # b13 (2026-11-14, owner: the factory drums removed; "a real sound"): Felucca's own factory preset PHYS KALIMBA (eng_*.c PRESETS, Leo Kuroshita /
    # Hugelton Instruments, GPL-3.0), its values as the engine's preset loads them; added only AT -> CUT (non-FX) and TRIM. End B from the seed.
    dict(engine='PHYS', idx=8, name='KALIMBA', cat='PLUCK', lcat='PERC', bseed=11677,  # #98 (b13: was FLOOR THUD, a drum; listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 100, 'SUS': 127, 'REL': 60, 'KTRK': 0, 'DIST': 0, 'CHOR': 10, 'DLY': 20, 'REV': 40, 'E1': 0, 'E2': 34, 'E3': 16, 'E4': 56, 'E5': 100, 'E6': 90, 'E7': 0, 'E8': 48, 'TRIM': 120, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12),
         }),
    # Wind round a house at night (ATMOS, the scene WIND): it comes and goes, and where it finds an edge it sings, softly, on the note and its fifth. A high-pass at about 260 Hz keeps it out of the bass's way.
    # The number is Felucca's factory preset NOISE WIND's of before (b13: was OPEN SIZZLE, a drum). `bend`: a storm.
    dict(engine='ATMOS', idx=3, place=(11, 'NIGHT WIND'), name='NIGHT WIND', cat='FX', lcat='PERC', text=True, bseed=28032, bamt=25,  # #99 (listed at its place: no number moves)
         p={
            'ATK': 90, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'CHOR': 30, 'DLY': 20, 'REV': 80, 'VOICE': 'LEG', 'TWTYPE': 3, 'CUT2': 28, 'TRIM': 105, 'E1': 1, 'E2': 108, 'E3': 92, 'E4': 60, 'E5': 12,
            'E6': 110, 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0,
         },
         bend={
            'E2': 104, 'E4': 84, 'E5': 30,
         }),
    # b13 (2026-11-14, owner: the factory drums removed; "a real sound"): Felucca's own factory preset NOISE ARCADE (eng_*.c PRESETS, Leo Kuroshita /
    # Hugelton Instruments, GPL-3.0), its values as the engine's preset loads them; added only AT -> CUT and TRIM. A pitched chip note that decays: PLUCK. End B from the seed.
    dict(engine='NOISE', idx=7, name='RETRO ZAP', cat='PLUCK', lcat='PERC', bseed=58051,  # #100 (b13: was STATIC SNARE, a drum; listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 80, 'SUS': 0, 'REL': 50, 'KTRK': 0, 'DIST': 0, 'CHOR': 0, 'DLY': 10, 'REV': 20, 'E1': 2, 'E2': 0, 'E3': 0, 'E4': 0, 'E5': 0, 'E6': 112, 'E7': 0, 'E8': 84, 'TRIM': 120, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12),
         }),
    # b13 (2026-11-14, owner: the factory drums removed; "a real sound"): Felucca's own factory preset NOISE METAL (eng_*.c PRESETS, Leo Kuroshita /
    # Hugelton Instruments, GPL-3.0), its values as the engine's preset loads them; added only AT -> CUT (non-FX) and TRIM. End B from the seed.
    dict(engine='NOISE', idx=5, name='STEEL NOISE', cat='FX', lcat='PERC', bseed=20021,  # #101 (b13: was TIZZ HAT, a drum; listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 75, 'SUS': 40, 'REL': 60, 'KTRK': 0, 'DIST': 0, 'CHOR': 20, 'DLY': 30, 'REV': 45, 'ED_FLT': 10, 'E1': 3, 'E2': 0, 'E3': 0, 'E4': 0, 'E5': 0, 'E6': 32, 'E7': 0, 'E8': 0, 'TRIM': 109, 'LTRIG': 1, 'L2TRIG': 1,
         }),
    dict(engine='ANALOG', idx=14, name='STORM FRONT', cat='FX', text=True, bseed=36047, bamt=14,  # #102
         p={
            'ATK': 97, 'SUS': 127, 'REL': 79, 'LRATE': 23, 'LWAVE': 1, 'LD_FLT': 2, 'RES2': 41, 'KTRK': 0, 'DIST': 7, 'DLY': 20, 'REV': 25,
            'TWTYPE': 2, 'FREEA': 37, 'FREEB': 12, 'E2ATK': 111, 'E2DEC': 0, 'E2SUS': 127, 'E2REL': 79, 'ITYPE': 1, 'IA': 40, 'IB': 127, 'IC': 112,
            'BLEND': -17, 'CUT2': 17, 'TRIM': 84, 'E2FLT': 31, 'E1': 3, 'E3': 0, 'E4': 127, 'MOD1': ('AT', 'FRES', 17), 'MOD2': ('ENV2', 'REV', 32),
            'MOD3': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'LSYNC': 1,
         },
         bend={
            'ATK': 90, 'DEC': 72, 'SUS': 123, 'REL': 92, 'ED_SHP': 5, 'LRATE': 36, 'LPHASE': 14, 'LFADE': 17, 'LD_FLT': 6, 'LD_SHP': 11, 'LD_AMP': 10,
            'RES2': 64, 'DRV2': 6, 'KTRK': 9, 'DIST': 15, 'CHOR': 14, 'DLY': 5, 'REV': 18, 'DETUNE': 37, 'FREEA': 45, 'FREEB': 14, 'FREEC': 11,
            'M1AMT': 50, 'M2AMT': 44, 'M3AMT': 5, 'E2ATK': 95, 'E2DEC': 2, 'E2SUS': 115, 'E2REL': 70, 'L2RATE': 51, 'L2PHASE': 4, 'L2FADE': 15,
            'IA': 49, 'IB': 121, 'IC': 125, 'IMIX': 125, 'BLEND': -25, 'CUT2': 7, 'E2FLT': 47, 'E2': 11, 'E3': 12, 'E4': 119, 'E7': 16,
            'TWIN KTRK2': -15, 'TWIN ENV2': 5, 'TWIN LFO1': -12, 'TWIN LFO2': 15, 'SUB LEVEL': 5, 'CYCLE CURVE': 7, 'AMPENV SATN': 16,
            'FILTERENV FBLND': 5, 'FILTERENV FDRV': -9, 'FILTERENV MRES': -7, 'CYCLE TCUT': 6, 'CYCLE PAN': 16, 'LFO2 TRES': 13, 'LFO2 MMODE': -17,
            'LFO2 FBLND': -1,
         }),
    dict(engine='FM6', idx=7, name='ALIEN CHIMES', cat='FX', bseed=50400,  # #103
         p={
            'EQLG': -6, 'AMODE': 4, 'ARATE': 1, 'AOCT': 2, 'AGATE': 44, 'DLY': 64, 'REV': 76, 'TWTYPE': 4, 'FREEA': 67, 'FREEB': 8, 'E2ATK': 0,
            'E2DEC': 94, 'E2SUS': 0, 'E2REL': 86, 'L2RATE': 26, 'L2WAVE': 1, 'CUT2': 47, 'TRIM': 112, 'L2FLT': 4, 'E1': 4, 'E2': 2, 'E4': 5, 'E7': 70,
            'E8': 1, 'MOD1': ('AT', 'E3', 9), 'MOD2': ('CYCLE', 'CUT2', 9), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 16, 'DEC': 87, 'SUS': 2, 'REL': 92, 'ED_SHP': -38, 'LRATE': 58, 'LPHASE': 26, 'LFADE': 2, 'LD_FLT': -1, 'LD_SHP': 19, 'LD_AMP': 9,
            'DRV2': 32, 'KTRK': 38, 'DIST': 39, 'CHOR': 2, 'DLY': 53, 'REV': 112, 'DETUNE': 58, 'FREEA': 73, 'FREEB': 24, 'FREEC': 6, 'M1AMT': -26,
            'M2AMT': 4, 'M3AMT': -9, 'E2ATK': 27, 'E2DEC': 69, 'E2SUS': 3, 'E2REL': 72, 'L2RATE': 49, 'L2PHASE': 34, 'L2FADE': 22, 'BLEND': 30,
            'CUT2': 56, 'E2FLT': 21, 'E2': -2, 'E3': -1, 'E5': -26, 'E6': 1, 'E7': 45, 'TWIN KTRK2': -15, 'TWIN ENV2': -9, 'TWIN LFO1': 28,
            'TWIN LFO2': -30, 'SUB LEVEL': 16, 'CYCLE CURVE': 27, 'AMPENV SATN': 38, 'FILTERENV FBLND': 7, 'FILTERENV FDRV': -12, 'FILTERENV MRES': 27,
            'CYCLE TCUT': -2, 'CYCLE PAN': -12, 'LFO2 TRES': -2, 'LFO2 MMODE': -8, 'LFO2 FBLND': -29,
         },
         bfm=[
            93, 53, 25, 32, 94, 58, 9, 9, 63, 77, 80, 36, 25, 88, 60, 2, 7, 76, 84, 51, 32, 66, 98, 61, 1, 0, 71, 82, 36, 36, 53, 94, 61, 11, 7, 78,
            95, 15, 16, 56, 96, 59, 4, 1, 81, 92, 39, 23, 61, 98, 81, 1, 0, 97, 99, 99, 99, 99, 50, 50, 50, 59, 25, 0, 23,
         ]),
    # A short bowed string chord with a hard front and some grain (Detroit, after "Strings of Life" and its 12-bit sampler): a minor triad on the BOWED table with the root an octave below, detuned, a deep chorus over it,
    # through SAT and the BIT CRUSHER. ENV 2 and velocity move the bow. `bend`: a longer stroke, wider.
    dict(engine='WAVE', idx=43, place=(2, 'PHASE BRASS'), name='STRING STAB', cat='KEYS', lcat='FX', bseed=8114, bamt=20,  # #104
         p={
            'CHRD': 4, 'VOIC': 4, 'ATK': 14, 'DEC': 92, 'SUS': 0, 'REL': 62, 'DIST': 54, 'KTRK': 20, 'CHOR': 70, 'DLY': 16, 'REV': 44, 'SPRD': 56,
            'FREEA': 58, 'FREEB': 6, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 66, 'E2SUS': 20, 'E2REL': 56, 'E2FLT': 20, 'ITYPE': 5, 'IA': 70, 'IB': 104,
            'IC': 100, 'IMIX': 127, 'TRIM': 127, 'E1': 7, 'E2': 24, 'E6': 40, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'E2', 36),
            'MOD3': ('ENV2', 'E2', 30), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'SUS': 54, 'REL': 74, 'CHOR': 96, 'REV': 70, 'E2': 50, 'TRIM': 118,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound; "a real sound"): was SONAR PING. Felucca's own factory preset PHASE STRING
    # (eng_phase.c PRESETS, Leo Kuroshita / Hugelton Instruments, GPL-3.0) as the engine loads it; added only TRIM, AT, LFO triggers. End B from the seed.
    dict(engine='WAVE', idx=30, was=(2, 7), name='PHASE STRING', cat='PAD', lcat='FX', bseed=64729,  # #105 (listed at its place: no number moves)
         p={
            'ATK': 40, 'DEC': 90, 'SUS': 100, 'REL': 70, 'KTRK': 0, 'DIST': 0, 'CHOR': 50, 'DLY': 20, 'REV': 60, 'TRIM': 102, 'LTRIG': 1, 'L2TRIG': 1,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('AENV', 'E3', 9), 'E1': 30, 'E3': 20, 'E6': 12, 'SUB LEVEL': 74, 'SUB WAVE': 2,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound; "a real sound"): was DIVE BOMB. Felucca's own factory preset LOFI WAVE LEAD
    # (eng_lofi.c PRESETS, Leo Kuroshita / Hugelton Instruments, GPL-3.0) as the engine loads it; added only TRIM, AT, LFO triggers. End B from the seed.
    # A plain grey tone for a sequence: a 20 % pulse has no 5th harmonic (the major third), so it is neither major nor minor.
    # A sine an octave below, a short filter blip, no vibrato, nearly dry.
    dict(engine='WAVE', idx=28, place=(3, 'CHIP LEAD'), name='GREY LINE', cat='LEAD', lcat='FX', bseed=5665, bamt=17,  # #106 (listed at its place: no number moves)
         p={
            'ATK': 4, 'DEC': 78, 'SUS': 52, 'REL': 52, 'KTRK': 30, 'REV': 14, 'VOICE': 1, 'FREEA': 42, 'FREEB': 34, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 68, 'E2SUS': 0,
            'E2REL': 50, 'E2FLT': 20, 'TRIM': 123, 'E1': 'PWM', 'E2': 85, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1, 'SUB LEVEL': 34,
         },
         bend={
            'FREEA': 48, 'REV': 36,
         }),
    # The dub sound system's siren box: one oscillator swept up and down by a triangle LFO, thrown into a long echo.
    # The key sets where it sits, letting go makes it fall, aftertouch makes it faster.
    dict(engine='WAVE', idx=33, place=(5, 'GHOST VOICES'), name='DUB SIREN', cat='FX', bseed=4850, bamt=20,  # #107
         p={
            'ATK': 12, 'DEC': 90, 'SUS': 127, 'REL': 80, 'KTRK': 0, 'DLY': 90, 'REV': 40, 'VOICE': 2, 'FREEA': 48, 'FREEB': 20, 'FREED': 1, 'LRATE': 66, 'LWAVE': 1,
            'LD_PIT': 34, 'LPHASE': 96, 'DIST': 20, 'ED_PIT': 32, 'TRANS': 0, 'TRIM': 98, 'E1': 'BASIC', 'E2': 28, 'MOD1': ('AT', 'RAT1', 12), 'MOD2': ('VEL', 'CUT', 8),
            'LTRIG': 0, 'L2TRIG': 1,
         },
         bend={
            'LRATE': 84, 'FREEA': 54,
         }),
    # The soft analogue chord of the long hypnotic records: two detuned pulses, a filter that shuts over half a second and leaves a dark rest, chorus. Four notes and more.
    # End B: brighter, rings longer.
    dict(engine='ANALOG', idx=61, place=(5, 'YO YA'), name='CHESS PLUCK', cat='PLUCK', lcat='FX', bseed=4591, bamt=20,  # #108
         p={
            'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12), 'ATK': 20, 'DEC': 96, 'SUS': 16, 'REL': 78, 'KTRK': 30, 'E1': 4, 'E2': 14, 'E3': 64,
            'FREEA': 40, 'FREEB': 24, 'FREED': 1, 'E2ATK': 8, 'E2DEC': 84, 'E2SUS': 0, 'E2REL': 80, 'E2FLT': 20, 'MOD2': ('VEL', 'CUT', 8),
            'CHOR': 44, 'DLY': 16, 'REV': 30, 'TRIM': 108, 'E5': 30,
         },
         bend={'FREEA': 49, 'E2FLT': 24, 'DEC': 102, 'E2DEC': 90}),
    # A muted clavinet for short answers in dub and funky house (after Augustus Pablo): a narrow pulse (a string struck and picked up close to its end), a filter that shuts in a tenth of a second
    # with a nasal edge, the damper on, thrown into the echo. ANALOG and not PHYS: six notes a part, not two. End B: the damper half off, a brighter pickup, a little wider.
    dict(engine='ANALOG', idx=52, place=(6, 'BELL RING'), name='DUB CLAV', cat='KEYS', lcat='FX', bseed=24466, bamt=20,  # #109
         p={
            'ATK': 0, 'DEC': 85, 'SUS': 0, 'REL': 38, 'KTRK': 30, 'DIST': 30, 'CHOR': 10, 'DLY': 56, 'REV': 30, 'SPRD': 30, 'FREEA': 44, 'FREEB': 30, 'FREEC': 24, 'E2ATK': 0, 'E2DEC': 70, 'E2SUS': 0, 'E2REL': 50, 'E2FLT': 30,
            'TRIM': 118, 'E1': 4, 'E2': 0, 'E3': 0, 'E4': 0, 'E5': 104, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    dict(engine='WHEEL', idx=5, name='LESLIE STORM', cat='FX', bseed=30012,  # #110
         p={
            'ATK': 95, 'SUS': 127, 'REL': 103, 'LRATE': 23, 'LWAVE': 1, 'DIST': 19, 'DLY': 23, 'REV': 42, 'TWTYPE': 4, 'FREEA': 56, 'FREEB': 8,
            'E2ATK': 98, 'E2DEC': 0, 'E2SUS': 127, 'E2REL': 92, 'L2RATE': 17, 'L2WAVE': 1, 'ITYPE': 1, 'IA': 40, 'IB': 127, 'IC': 112, 'CUT2': 51,
            'TRIM': 90, 'E2FLT': 17, 'E2SHP': 32, 'L2SHP': 19, 'E1': 15, 'E6': 0, 'E7': 90, 'E8': 2, 'MOD1': ('AT', 'E7', 11),
            'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN LFO1': 9, 'CYCLE RISE': 113, 'CYCLE FALL': 113,
            'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 93, 'DEC': 93, 'SUS': 124, 'REL': 71, 'ED_SHP': 33, 'LRATE': 53, 'LPHASE': 37, 'LFADE': 14, 'LD_FLT': 15, 'LD_SHP': 33, 'LD_AMP': 6,
            'DRV2': 29, 'KTRK': 18, 'DIST': 12, 'CHOR': 13, 'DLY': 6, 'REV': 11, 'DETUNE': 48, 'FREEA': 45, 'FREEB': 17, 'FREEC': 39, 'M1AMT': -18,
            'M2AMT': 1, 'M3AMT': 3, 'M4AMT': 20, 'E2ATK': 106, 'E2DEC': 26, 'E2SUS': 124, 'E2REL': 54, 'L2RATE': 42, 'L2PHASE': 36, 'L2FADE': 5,
            'IA': 36, 'IB': 122, 'IC': 126, 'IMIX': 93, 'BLEND': -24, 'CUT2': 58, 'E2FLT': 3, 'E3': -4, 'E4': 2, 'E6': 35, 'E7': 84, 'TWIN KTRK2': 27,
            'TWIN ENV2': 7, 'TWIN LFO1': 34, 'TWIN LFO2': -18, 'SUB LEVEL': 16, 'CYCLE CURVE': 11, 'AMPENV SATN': -28, 'FILTERENV FBLND': 16,
            'FILTERENV FDRV': -33, 'FILTERENV MRES': -8, 'CYCLE TCUT': -5, 'CYCLE PAN': -20, 'LFO2 TRES': -6, 'LFO2 MMODE': 15, 'LFO2 FBLND': -27,
         }),
    dict(engine='WHEEL', idx=6, name='TAPE DRONE', cat='FX', text=True, bseed=58896,  # #111
         p={
            'ATK': 100, 'SUS': 127, 'REL': 105, 'LRATE': 17, 'LWAVE': 1, 'CHOR': 32, 'REV': 64, 'TWTYPE': 4, 'FREEA': 58, 'FREEB': 4, 'L2RATE': 21,
            'L2WAVE': 1, 'CHRD': 9, 'VOIC': 1, 'ITYPE': 9, 'IA': 50, 'IB': 71, 'IC': 110, 'CUT2': 52, 'TRIM': 102, 'L2FLT': 3, 'E1': 12, 'E6': 0,
            'E7': 20, 'E8': 0, 'MOD1': ('AT', 'E4', 17), 'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN LFO1': 11,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 86, 'DEC': 107, 'SUS': 102, 'REL': 72, 'ED_SHP': -31, 'LRATE': 51, 'LPHASE': 12, 'LFADE': 14, 'LD_FLT': -17, 'LD_SHP': 30,
            'LD_AMP': 6, 'DRV2': 30, 'KTRK': 2, 'DIST': 8, 'CHOR': 46, 'DLY': 2, 'REV': 57, 'DETUNE': 31, 'FREEA': 45, 'FREEB': 5, 'FREEC': 4,
            'M1AMT': 1, 'M2AMT': -10, 'M3AMT': -21, 'E2ATK': 30, 'E2DEC': 91, 'E2SUS': 97, 'E2REL': 59, 'L2RATE': 2, 'L2PHASE': 23, 'L2FADE': 10,
            'IA': 17, 'IB': 73, 'IC': 91, 'IMIX': 92, 'BLEND': 24, 'CUT2': 29, 'E2FLT': 38, 'E3': 3, 'E4': -3, 'E6': 6, 'E7': 57, 'TWIN KTRK2': 31,
            'TWIN ENV2': -4, 'TWIN LFO1': 34, 'TWIN LFO2': -29, 'SUB LEVEL': 29, 'CYCLE CURVE': 22, 'AMPENV SATN': 31, 'FILTERENV FBLND': 23,
            'FILTERENV FDRV': 1, 'FILTERENV MRES': 19, 'CYCLE TCUT': -23, 'CYCLE PAN': 29, 'LFO2 TRES': -8, 'LFO2 MMODE': 26, 'LFO2 FBLND': -6,
         }),
    dict(engine='PHYS', idx=6, name='RAIN CHIMES', cat='FX', bseed=23020,  # #112
         p={
            'ATK': 0, 'SUS': 127, 'REL': 86, 'EQLG': -6, 'AMODE': 4, 'ARATE': 1, 'AOCT': 3, 'AGATE': 38, 'APROB': 108, 'RES2': 41, 'DLY': 57,
            'REV': 76, 'TWTYPE': 2, 'FREEA': 64, 'FREEB': 6, 'E2ATK': 0, 'E2DEC': 94, 'E2SUS': 0, 'E2REL': 86, 'L2RATE': 31, 'L2WAVE': 1, 'CUT2': 61,
            'TRANS': -12, 'TRIM': 113, 'E2FLT': 9, 'E2': 70, 'E3': 100, 'E4': 120, 'E5': 12, 'E6': 100, 'E8': 6, 'MOD1': ('AT', 'E5', 21),
            'MOD2': ('CYCLE', 'CUT2', 9), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'TWIN LFO2': 5, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 32, 'DEC': 93, 'SUS': 122, 'REL': 97, 'ED_SHP': -18, 'LRATE': 49, 'LPHASE': 18, 'LFADE': 10, 'LD_FLT': 21, 'LD_SHP': 21,
            'LD_AMP': 6, 'RES2': 0, 'DRV2': 31, 'KTRK': 0, 'DIST': 14, 'CHOR': 14, 'DLY': 20, 'REV': 69, 'DETUNE': 31, 'FREEA': 45, 'FREEB': 21,
            'FREEC': 10, 'M1AMT': 6, 'M2AMT': 12, 'E2ATK': 21, 'E2DEC': 123, 'E2SUS': 24, 'E2REL': 81, 'L2RATE': 12, 'L2PHASE': 2, 'L2FADE': 6,
            'BLEND': 2, 'E2FLT': 27, 'E2': 73, 'E3': 127, 'E4': 113, 'E5': 46, 'E6': 94, 'E7': 34, 'E8': 22, 'TWIN KTRK2': -21, 'TWIN ENV2': -35,
            'TWIN LFO1': -1, 'TWIN LFO2': 4, 'SUB LEVEL': 28, 'CYCLE CURVE': -6, 'AMPENV SATN': 1, 'FILTERENV FBLND': -28, 'FILTERENV FDRV': -16,
            'FILTERENV MRES': -5, 'CYCLE TCUT': -1, 'CYCLE PAN': -23, 'LFO2 TRES': -22, 'LFO2 MMODE': -31, 'LFO2 FBLND': -20,
         }),
    # b22: half of it lay under 150 Hz (now 3 %: a deep low shelf, filter 1 as a band-pass), and its slow movements came round every 16 s: both LFOs are CHAOS and LFO 2 lets the phaser's speed wander (alone it came round every 13 s).
    dict(engine='NOISE', idx=4, name='MOOR WIND', cat='FX', text=True, bseed=31000, bamt=27,  # #113
         p={
            'ATK': 92, 'SUS': 127, 'REL': 101, 'EQLG': -12, 'EQLF': 12, 'LRATE': 23, 'LWAVE': 5, 'RES2': 51, 'KTRK': 0, 'DLY': 11, 'REV': 53, 'TWTYPE': 2, 'FREEA': 31,
            'FREEB': 35, 'FREEC': 64, 'E2ATK': 105, 'E2DEC': 108, 'E2SUS': 89, 'E2REL': 101, 'L2RATE': 15, 'L2WAVE': 5, 'ITYPE': 6, 'IA': 12, 'IB': 90,
            'IC': 50, 'IMIX': 76, 'BLEND': -17, 'CUT2': 51, 'TRIM': 120, 'E2FLT': 5, 'L2FLT': 12, 'E2': 100, 'E7': 90, 'MOD1': ('AT', 'E2', 17),
            'MOD2': ('CYCLE', 'CUT2', 9), 'MOD3': ('LFO1', 'FRES', 5), 'MOD4': ('LFO2', 'INS A', 40), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'TWIN LFO2': 9,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 81, 'DEC': 97, 'SUS': 112, 'REL': 100, 'ED_SHP': -6, 'LRATE': 19, 'LPHASE': 23, 'LFADE': 22, 'LD_FLT': -6, 'LD_SHP': 8, 'LD_AMP': 4,
            'RES2': 3, 'DRV2': 21, 'KTRK': 32, 'DIST': 17, 'CHOR': 25, 'DLY': 36, 'REV': 69, 'DETUNE': 43, 'FREEA': 45, 'FREEB': 33, 'FREEC': 14,
            'M1AMT': 40, 'M2AMT': 33, 'M3AMT': 0, 'M4AMT': 15, 'E2ATK': 74, 'E2DEC': 83, 'E2SUS': 64, 'E2REL': 104, 'L2RATE': 41, 'L2PHASE': 11,
            'L2FADE': 27, 'IA': 37, 'IB': 100, 'IC': 62, 'IMIX': 57, 'BLEND': -50, 'CUT2': 36, 'E2FLT': -14, 'E2': 70, 'E6': 18, 'E7': 108, 'E8': 16,
            'TWIN KTRK2': -31, 'TWIN ENV2': 21, 'TWIN LFO1': -11, 'TWIN LFO2': 31, 'SUB LEVEL': 28, 'CYCLE CURVE': 12, 'AMPENV SATN': 14,
            'FILTERENV FBLND': 34, 'FILTERENV FDRV': -28, 'FILTERENV MRES': 1, 'CYCLE TCUT': -18, 'CYCLE PAN': -20, 'LFO2 TRES': -29, 'LFO2 MMODE': 21,
            'LFO2 FBLND': 29,
         }),
    dict(engine='NOISE', idx=10, name='REV CYMBAL', cat='FX', bseed=57441,  # #114
         p={
            'ATK': 97, 'SUS': 127, 'REL': 50, 'EQLG': -6, 'RES2': 17, 'KTRK': 8, 'REV': 47, 'TWTYPE': 3, 'FREEA': 47, 'FREEB': 21, 'FREEC': 17,
            'FREED': 2, 'E2ATK': 97, 'E2DEC': 0, 'E2SUS': 127, 'E2REL': 47, 'CUT2': 41, 'TRIM': 109, 'E2FLT': 25, 'E2': 0, 'MOD1': ('AT', 'E8', 17),
            'MOD2': ('CYCLE', 'CUT2', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'CYCLE RISE': 59, 'CYCLE FALL': 60,
         },
         bend={
            'ATK': 70, 'DEC': 90, 'SUS': 103, 'REL': 38, 'ED_SHP': -9, 'LRATE': 79, 'LPHASE': 35, 'LFADE': 28, 'LD_FLT': -6, 'LD_SHP': 39,
            'LD_AMP': 4, 'RES2': 11, 'DRV2': 22, 'KTRK': -2, 'DIST': 24, 'CHOR': 1, 'DLY': 26, 'REV': 76, 'DETUNE': 46, 'FREEA': 50, 'M1AMT': 45,
            'M2AMT': 4, 'E2ATK': 110, 'E2DEC': 5, 'E2SUS': 90, 'E2REL': 12, 'L2RATE': 42, 'L2PHASE': 35, 'L2FADE': 31, 'BLEND': -29, 'E2FLT': 18,
            'E2': 2, 'E6': 20, 'E7': 2, 'E8': 33, 'TWIN KTRK2': 24, 'TWIN ENV2': -6, 'TWIN LFO1': -26, 'TWIN LFO2': -16, 'SUB LEVEL': 3,
            'CYCLE RISE': 76, 'CYCLE FALL': 43, 'CYCLE CURVE': 7, 'AMPENV SATN': -29, 'FILTERENV FBLND': 13, 'FILTERENV FDRV': -10,
            'FILTERENV MRES': 9, 'CYCLE TCUT': 4, 'CYCLE PAN': -15, 'LFO2 TRES': -8, 'LFO2 MMODE': -6, 'LFO2 FBLND': -31,
         }),
    dict(engine='NOISE', idx=3, name='WHITE OUT', cat='FX', text=True, bseed=38918, bamt=12,  # #115
         p={
            'ATK': 94, 'SUS': 127, 'REL': 83, 'EQLG': -4, 'KTRK': 0, 'DLY': 20, 'REV': 30, 'FREEA': 0, 'FREEB': 27, 'FREEC': 20, 'FREED': 2,
            'E2ATK': 100, 'E2DEC': 0, 'E2SUS': 127, 'E2REL': 79, 'L2RATE': 27, 'L2WAVE': 1, 'ITYPE': 1, 'IA': 100, 'IB': 127, 'IC': 112, 'TRIM': 83,
            'E2FLT': 51, 'L2FLT': 5, 'E2': 14, 'MOD1': ('AT', 'FRES', 22), 'MOD2': ('ENV2', 'REV', 32), 'LTRIG': 1, 'L2TRIG': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 81, 'DEC': 77, 'SUS': 115, 'REL': 82, 'ED_SHP': 9, 'LRATE': 68, 'LPHASE': 13, 'LFADE': 10, 'LD_FLT': -12, 'LD_SHP': 8,
            'LD_AMP': 12, 'KTRK': -10, 'DIST': 4, 'CHOR': 3, 'DLY': 11, 'REV': 39, 'DETUNE': 46, 'FREEA': 5, 'FREEB': 21, 'M1AMT': 12, 'M2AMT': 41,
            'M3AMT': -9, 'E2ATK': 91, 'E2DEC': 9, 'E2SUS': 124, 'E2REL': 84, 'L2RATE': 15, 'L2PHASE': 3, 'L2FADE': 11, 'IA': 94, 'IB': 124,
            'IC': 122, 'IMIX': 124, 'E2FLT': 37, 'E2': 8, 'E6': 12, 'E7': 7, 'E8': 11, 'SUB LEVEL': 13, 'CYCLE RISE': 0, 'CYCLE FALL': 68,
            'CYCLE CURVE': 11, 'AMPENV SATN': 12, 'FILTERENV MRES': 2, 'CYCLE PAN': -11, 'LFO2 MMODE': -3,
         }),
    # b28: SPECTRAL COMB: notches wander through the air with LFO 2.
    dict(engine='WAVE', idx=17, name='FROZEN AIR', cat='FX', text=True, bseed=26635, bamt=17,  # #116
         p={
            'ATK': 88, 'SUS': 127, 'REL': 113, 'EQLG': -3, 'LRATE': 18, 'LWAVE': 1, 'RES2': 41, 'DLY': 32, 'REV': 102, 'TWTYPE': 2, 'FREEA': 57,
            'FREEB': 12, 'E2ATK': 114, 'E2DEC': 0, 'E2SUS': 127, 'E2REL': 86, 'L2RATE': 11, 'L2WAVE': 1, 'BLEND': -17, 'CUT2': 63, 'TRIM': 114,
            'E2SHP': 19, 'L2SHP': 50, 'E1': 25, 'E2': 60, 'E6': 7, 'MOD1': ('AT', 'E3', 8), 'MOD2': ('LFO1', 'CUT', 11), 'MOD3': ('LFO1', 'E6', 11),
            'MOD4': ('LFO2', 'CUT', 7), 'MOD5': ('CYCLE', 'CUT2', 11), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN ROUTE': 1, 'TWIN LINK': 0, 'CYCLE RISE': 113,
            'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1, 'WAVE SPECT': 7,
         },
         bend={
            'ATK': 83, 'DEC': 56, 'SUS': 123, 'REL': 94, 'ED_SHP': -12, 'LRATE': 19, 'LPHASE': 14, 'LFADE': 19, 'LD_FLT': -3, 'LD_SHP': -6,
            'LD_AMP': 12, 'RES2': 51, 'DRV2': 8, 'KTRK': 19, 'DIST': 2, 'CHOR': 1, 'DLY': 47, 'REV': 89, 'DETUNE': 44, 'FREEA': 68, 'FREEB': 20,
            'FREEC': 6, 'M1AMT': -6, 'M2AMT': 10, 'M3AMT': 13, 'M4AMT': 10, 'M5AMT': 27, 'M6AMT': 26, 'M7AMT': 29, 'E2ATK': 106, 'E2DEC': 6,
            'E2SUS': 107, 'E2REL': 76, 'L2RATE': 28, 'L2PHASE': 11, 'L2FADE': 1, 'BLEND': -29, 'E2FLT': -1, 'E2': 14, 'E3': 2, 'E4': 21, 'E6': 9,
            'TWIN KTRK2': 8, 'TWIN ENV2': -20, 'TWIN LFO1': 18, 'TWIN LFO2': -18, 'SUB LEVEL': 6, 'CYCLE CURVE': -9, 'AMPENV SATN': -4,
            'FILTERENV FBLND': -13, 'FILTERENV FDRV': 10, 'FILTERENV MRES': 3, 'CYCLE TCUT': 19, 'CYCLE PAN': -10, 'LFO2 TRES': -17, 'LFO2 MMODE': 13,
            'LFO2 FBLND': 5,
         }),
    dict(engine='WAVE', idx=10, name='RESO SWEEP', cat='FX', bseed=36742,  # #117
         p={
            'ATK': 73, 'DEC': 105, 'SUS': 127, 'REL': 101, 'LRATE': 18, 'LWAVE': 1, 'DLY': 44, 'REV': 57, 'TWTYPE': 4, 'FREEA': 67, 'FREEB': 11,
            'L2RATE': 13, 'L2WAVE': 1, 'LPOL': 1, 'CUT2': 51, 'TRIM': 113, 'L2SHP': 45, 'E1': 8, 'E2': 64, 'E6': 6, 'MOD1': ('AT', 'SHP', 17),
            'MOD2': ('CYCLE', 'CUT', 9), 'MOD3': ('LFO1', 'SUBLV', 17), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN LFO1': 11, 'CYCLE RISE': 103,
            'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 1,
         },
         bend={
            'ATK': 77, 'DEC': 94, 'SUS': 116, 'REL': 116, 'ED_SHP': -27, 'LRATE': 6, 'LPHASE': 11, 'LFADE': 13, 'LD_FLT': 3, 'LD_SHP': 30, 'LD_AMP': 6,
            'DRV2': 32, 'KTRK': 19, 'DIST': 22, 'CHOR': 30, 'DLY': 55, 'REV': 66, 'DETUNE': 51, 'FREEA': 50, 'FREEB': 1, 'FREEC': 22, 'M1AMT': 52,
            'M2AMT': -3, 'M3AMT': -2, 'M4AMT': 38, 'E2ATK': 31, 'E2DEC': 35, 'E2SUS': 110, 'E2REL': 33, 'L2RATE': 50, 'L2PHASE': 23, 'L2FADE': 10,
            'BLEND': 15, 'CUT2': 15, 'E2FLT': 11, 'E2': 88, 'E3': 12, 'E4': 18, 'E6': 9, 'TWIN KTRK2': -21, 'TWIN ENV2': 9, 'TWIN LFO1': -18,
            'TWIN LFO2': 29, 'SUB LEVEL': 37, 'CYCLE CURVE': 32, 'AMPENV SATN': -11, 'FILTERENV FBLND': 18, 'FILTERENV FDRV': 6, 'FILTERENV MRES': -1,
            'CYCLE TCUT': 30, 'CYCLE PAN': 25, 'LFO2 TRES': -15, 'LFO2 MMODE': -32, 'LFO2 FBLND': -13,
         }),
    dict(engine='ANALOG', idx=15, name='GLASS SHARDS', cat='FX', lcat='OTHER', bseed=17703,  # #118
         p={
            'ATK': 0, 'DEC': 74, 'SUS': 0, 'REL': 64, 'AMODE': 3, 'AOCT': 3, 'AGATE': 83, 'APROB': 102, 'RES2': 77, 'KTRK': 13, 'DIST': 32, 'DLY': 51,
            'TWTYPE': 2, 'FREEA': 51, 'FREEB': 17, 'E2ATK': 0, 'E2DEC': 56, 'E2SUS': 0, 'E2REL': 56, 'L2RATE': 27, 'L2WAVE': 1, 'ITYPE': 5, 'IA': 90,
            'IB': 100, 'IMIX': 64, 'CUT2': 57, 'TRIM': 118, 'E2FLT': 21, 'L2FLT': 5, 'E1': 1, 'E2': 0, 'E3': 0, 'E7': 127, 'MOD1': ('AT', 'CUT2', 17),
            'MOD2': ('CYCLE', 'CUT2', 7), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN ENV2': 11, 'CYCLE RISE': 41, 'CYCLE FALL': 41,
            'CYCLE SYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 13, 'DEC': 73, 'SUS': 2, 'REL': 81, 'ED_SHP': 9, 'LRATE': 45, 'LPHASE': 20, 'LFADE': 15, 'LD_FLT': -12, 'LD_SHP': 13, 'LD_AMP': 7,
            'RES2': 69, 'DRV2': 5, 'KTRK': 25, 'DIST': 42, 'CHOR': 1, 'DLY': 58, 'REV': 20, 'DETUNE': 42, 'FREEA': 63, 'FREEB': 14, 'FREEC': 12,
            'M1AMT': 24, 'M2AMT': 4, 'M3AMT': 25, 'E2ATK': 18, 'E2DEC': 60, 'E2SUS': 8, 'E2REL': 63, 'L2RATE': 48, 'L2PHASE': 10, 'L2FADE': 13,
            'IA': 88, 'IB': 88, 'IC': 75, 'IMIX': 58, 'BLEND': 9, 'E2FLT': 6, 'E2': 2, 'E3': 18, 'E4': 18, 'E7': 124, 'TWIN KTRK2': -3,
            'TWIN ENV2': -2, 'TWIN LFO1': -13, 'TWIN LFO2': -3, 'SUB LEVEL': 19, 'CYCLE RISE': 52, 'CYCLE FALL': 52, 'CYCLE CURVE': -18,
            'AMPENV SATN': -20, 'FILTERENV FBLND': -18, 'FILTERENV FDRV': 1, 'FILTERENV MRES': -7, 'CYCLE TCUT': -11, 'CYCLE PAN': 18,
            'LFO2 TRES': 12, 'LFO2 MMODE': -21, 'LFO2 FBLND': -16,
         }),
    # b13 (2026-11-14, owner: the factory drums removed): was TEMPLE BLOCK. An imported FM piano (FM6 factory voice F12 HSE PIANO: the YM2612-Dexed-Presets
    # voice Keys_17, MIT, tools/gen_fm6_patches.py): a struck, bright four-operator piano that falls away under the key, with a little chorus spread and a
    # short room: the classic house piano stab (chords on the offbeat). End B from the seed.
    dict(engine='FM6', idx=8, name='HOUSE PIANO', cat='KEYS', lcat='OTHER', bseed=13064,  # #119 (listed where TEMPLE BLOCK was: no number moves)
         p={
            'KTRK': 20, 'CHOR': 40, 'REV': 24, 'SPRD': 40, 'TRIM': 118, 'DKSRC': 0, 'E8': 44, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    # A line that bubbles: a square through a resonant filter that turns about eight times a second inside every note (CYCLE on CUT), a little sine an octave under it, slides when played LEGATO.
    # End B: the gurgle sits higher, a little more room.
    dict(engine='ANALOG', idx=43, place=(3, 'CHIP PULSE'), name='SPIN CYCLE', cat='LEAD', lcat='OTHER', bseed=926, bamt=20,  # #120
         p={
            'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12), 'ATK': 0, 'DEC': 92, 'SUS': 52, 'REL': 48, 'KTRK': 24, 'VOICE': 2, 'GLIDE': 40,
            'GLMODE': 1, 'E1': 1, 'E2': 0, 'E3': 0, 'FREEA': 28, 'FREEB': 112, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 92, 'E2SUS': 0, 'E2REL': 70,
            'E2FLT': 10, 'MOD2': ('CYCLE', 'CUT', 24), 'MOD3': ('VEL', 'CUT', 8), 'DLY': 24, 'REV': 12, 'TRIM': 98, 'CYCLE RISE': 30,
            'CYCLE FALL': 30, 'CYCLE CURVE': 20, 'E7': 0, 'SUB LEVEL': 40, 'CYCLE SYNC': 1,
         },
         bend={'FREEA': 42, 'FREEB': 102, 'E2FLT': 14}),
    dict(engine='ANALOG', idx=45, was=(3, 7), name='DUSTY DRONE', cat='PAD', lcat='OTHER', bseed=40486,  # #121
         p={
            'ATK': 95, 'SUS': 127, 'REL': 103, 'EQLG': -3, 'LRATE': 17, 'LWAVE': 1, 'DLY': 34, 'REV': 47, 'TWTYPE': 4, 'FREEA': 57, 'FREEB': 6,
            'L2RATE': 32, 'L2WAVE': 1, 'ITYPE': 10, 'IA': 40, 'IB': 36, 'IC': 18, 'CUT2': 51, 'TRIM': 90, 'MOD1': ('AT', 'CUT', 12),
            'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO2', 'CUT', 4), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0, 'TWIN LFO1': 11, 'CYCLE RISE': 113,
            'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1, 'L2SYNC': 2, 'E2': 0, 'E3': 0,
         },
         bend={
            'ATK': 75, 'DEC': 82, 'SUS': 124, 'REL': 99, 'ED_SHP': -2, 'LRATE': 36, 'LPHASE': 9, 'LFADE': 21, 'LD_FLT': 9, 'LD_SHP': 10, 'LD_AMP': 1,
            'DRV2': 5, 'KTRK': 50, 'DIST': 20, 'CHOR': 8, 'DLY': 32, 'REV': 66, 'DETUNE': 32, 'FREEA': 59, 'FREEB': 11, 'FREEC': 3, 'M2AMT': 9,
            'M3AMT': -3, 'E2ATK': 20, 'E2DEC': 69, 'E2SUS': 72, 'E2REL': 42, 'L2RATE': 13, 'L2PHASE': 1, 'L2FADE': 16, 'IA': 25, 'IB': 32, 'IC': 4,
            'IMIX': 118, 'BLEND': -7, 'CUT2': 49, 'E2FLT': -20, 'TWIN KTRK2': -12, 'TWIN ENV2': 4, 'TWIN LFO1': 10, 'TWIN LFO2': 12, 'SUB LEVEL': 6,
            'CYCLE CURVE': -13, 'AMPENV SATN': 6, 'FILTERENV FBLND': -5, 'FILTERENV FDRV': 11, 'FILTERENV MRES': 10, 'CYCLE TCUT': 4, 'CYCLE PAN': 8,
            'LFO2 TRES': -11, 'LFO2 MMODE': -7, 'LFO2 FBLND': 15,
         }),
    # A step of a big modular: a saw and one an octave under it that drift against each other (LFO 2 CHAOS on DETUNE), a multi filter into a driven ladder, short, with an echo. For a line of 16ths.
    # End B: more open, more room.
    dict(engine='ANALOG', idx=44, place=(3, 'PIXEL ARP'), name='MODULAR SEQ', cat='PLUCK', lcat='OTHER', bseed=4431, bamt=20,  # #122
         p={
            'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12), 'ATK': 0, 'DEC': 88, 'SUS': 0, 'REL': 58, 'KTRK': 24, 'VOICE': 1, 'E1': 0, 'E2': 9,
            'E3': 56, 'E7': 20, 'FREEA': 35, 'FREEB': 44, 'TWTYPE': 0, 'CUT2': 40, 'RES2': 52, 'DRV2': 60, 'E2ATK': 0, 'E2DEC': 78, 'E2SUS': 0,
            'E2REL': 60, 'MOD2': ('VEL', 'CUT2', 10), 'L2WAVE': 5, 'L2RATE': 24, 'DLY': 36, 'REV': 18, 'TRIM': 107, 'TWIN LINK': 0, 'TWIN ENV2': 24,
            'FREED': 2, 'E2FLT': 22, 'E8': -12, 'MOD3': ('LFO2', 'E2', 14),
         },
         bend={'FREEA': 45, 'CUT2': 46, 'REV': 27}),
    # A keys chord played backwards: one key, a minor seventh that swells and opens for one bar of the tempo (ENV SYNC), then stops dead: for the way into a drop. FM keys on WAVE (a sine pushed by a sine),
    # the level the cube of the ramp, as a struck chord dies turned round. End B: wider, a touch brighter.
    dict(engine='WAVE', idx=34, place=(5, 'AAH CHOIR'), name='REVERSE KEYS', cat='FX', lcat='OTHER', bseed=27695, bamt=20,  # #123
         p={
            'ESYNC': 1, 'ATK': 105, 'DEC': 6, 'SUS': 0, 'REL': 6, 'E2ATK': 105, 'E2DEC': 6, 'E2SUS': 0, 'E2REL': 6, 'CHRD': 7, 'VOIC': 1, 'KTRK': 16, 'CHOR': 50, 'REV': 14, 'SPRD': 60, 'FREEA': 50, 'FREEB': 6, 'TRIM': 110,
            'E1': 30, 'E2': 0, 'E3': 8, 'E5': 2, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('AENV', 'AMP', 63), 'MOD3': ('ENV2', 'AMP', 63), 'MOD4': ('AENV', 'E3', 40), 'MOD5': ('ENV2', 'CUT', 20), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    # b13 PR 2 (2026-11-14, owner: replace any weak sound; "a real sound"): was DIAL TONE. Felucca's own factory preset TRIO ARP LEAD
    # (eng_trio.c PRESETS, Leo Kuroshita / Hugelton Instruments, GPL-3.0) as the engine loads it; added only TRIM, AT, LFO triggers. End B from the seed.
    # Root and fifth on one key, for Detroit stabs: a saw with a square a fifth above, some drive, and a resonant 24 dB
    # filter that closes after the hit. Polyphonic; the drive adds a tone an octave under the root.
    dict(engine='ANALOG', idx=57, place=(6, 'ARP LEAD'), name='FIFTH LEAD', cat='LEAD', lcat='OTHER', bseed=5243, bamt=17,  # #124 (listed at its place: no number moves)
         p={
            'ATK': 6, 'DEC': 82, 'SUS': 40, 'REL': 58, 'KTRK': 30, 'DLY': 24, 'REV': 20, 'CHOR': 16, 'FREEA': 42, 'FREEB': 60, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 86,
            'E2SUS': 0, 'E2REL': 58, 'E2FLT': 27, 'TRIM': 99, 'E1': 'SUB', 'E2': 8, 'E3': 64, 'E7': 104, 'E8': 19, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 12),
            'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 48, 'DLY': 40, 'E7': 96,
         }),
    # b13 (2026-11-14, owner: the factory drums removed): Clipper's STRINGS (GPL-3.0, hybrid_patches.h) on TRIO: pulses an octave apart, 8 cents of detune, the width moved by a slow LFO, a slow attack
    # and a wide chorus: the string machine of synthwave and Detroit.
    # From STRING MACH's values; End B from the seed.
    dict(engine='ANALOG', idx=53, was=(6, 6), name='PWM STRINGS', cat='PAD', lcat='OTHER', bseed=7996,  # #125 (b13: was GRAVEL SNARE, a drum; listed at its place: no number moves)
         p={
            'ATK': 77, 'DEC': 101, 'SUS': 127, 'REL': 97, 'LRATE': 40, 'LWAVE': 1, 'LD_SHP': -47, 'KTRK': 0, 'CHOR': 60, 'REV': 52, 'TWTYPE': 3,
            'FREEA': 61, 'FREEB': 3, 'E2ATK': 85, 'E2DEC': 101, 'E2SUS': 89, 'E2REL': 94, 'L2RATE': 23, 'SPRD': 34, 'CUT2': 11, 'TRIM': 97,
            'E2FLT': 7, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('LFO2', 'E5', -25), 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0,
            'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'LSYNC': 3, 'L2SYNC': 1, 'E1': 4, 'E2': 8, 'E5': 35, 'E8': 12,
         }),
    # b13 (2026-11-14, owner: the factory drums removed; "a real sound"): Felucca's own factory preset PHYS MARIMBA (eng_*.c PRESETS, Leo Kuroshita /
    # Hugelton Instruments, GPL-3.0), its values as the engine's preset loads them; added only AT -> CUT (non-FX) and TRIM. End B from the seed.
    dict(engine='PHYS', idx=7, name='MARIMBA', cat='PLUCK', lcat='OTHER', bseed=40371,  # #126 (b13: was TABLA TALK, a drum; listed at its place: no number moves)
         p={
            'ATK': 0, 'DEC': 90, 'SUS': 127, 'REL': 52, 'KTRK': 0, 'DIST': 0, 'CHOR': 0, 'DLY': 15, 'REV': 30, 'E1': 0, 'E2': 116, 'E3': 38, 'E4': 40, 'E5': 24, 'E6': 90, 'E7': 0, 'E8': 30, 'TRANS': -24, 'TRIM': 124, 'LTRIG': 1, 'L2TRIG': 1, 'MOD1': ('AT', 'CUT', 12),
         }),
    dict(engine='NOISE', idx=8, name='GEIGER', cat='FX', lcat='OTHER', bseed=56918,  # #127
         p={
            'ATK': 19, 'SUS': 127, 'REL': 73, 'KTRK': 0, 'DIST': 57, 'DLY': 32, 'REV': 38, 'FREEA': 61, 'FREEB': 49, 'FREEC': 63, 'L2RATE': 34,
            'L2WAVE': 1, 'TRIM': 97, 'L2FLT': 8, 'E1': 1, 'E2': 0, 'E6': 110, 'E7': 20, 'MOD1': ('AT', 'E6', 19), 'MOD2': ('CYCLE', 'E6', 9),
            'LTRIG': 1, 'L2TRIG': 1, 'CYCLE RISE': 103, 'CYCLE FALL': 103, 'CYCLE SYNC': 1, 'L2SYNC': 2,
         },
         bend={
            'ATK': 0, 'DEC': 68, 'SUS': 111, 'REL': 89, 'ED_SHP': -4, 'LRATE': 53, 'LPHASE': 9, 'LFADE': 2, 'LD_FLT': 4, 'LD_SHP': -12, 'LD_AMP': 3,
            'KTRK': 14, 'DIST': 55, 'CHOR': 8, 'DLY': 33, 'REV': 25, 'DETUNE': 59, 'FREEA': 51, 'FREEC': 58, 'M1AMT': 23, 'M2AMT': -1, 'M3AMT': 15,
            'E2ATK': 11, 'E2DEC': 71, 'E2SUS': 92, 'E2REL': 74, 'L2RATE': 13, 'L2PHASE': 9, 'L2FADE': 7, 'E2FLT': 19, 'E2': 17, 'E6': 93, 'E7': 33,
            'E8': 12, 'SUB LEVEL': 9, 'CYCLE CURVE': 3, 'AMPENV SATN': -2, 'FILTERENV MRES': 8, 'CYCLE PAN': -12, 'LFO2 MMODE': -3,
         }),
    dict(engine='NOISE', idx=9, name='MODEM', cat='FX', lcat='OTHER', bseed=7821,  # #128
         p={
            'ATK': 0, 'DEC': 62, 'SUS': 0, 'REL': 56, 'AMODE': 3, 'AOCT': 3, 'AGATE': 57, 'APROB': 108, 'KTRK': 63, 'DLY': 51, 'REV': 25, 'FREEA': 71,
            'FREEB': 12, 'FREEC': 15, 'E2ATK': 0, 'E2DEC': 60, 'E2SUS': 0, 'E2REL': 51, 'TRIM': 114, 'E2FLT': 8, 'E1': 2, 'E2': 0, 'E6': 48, 'E8': 60,
            'MOD1': ('AT', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'ATK': 4, 'DEC': 66, 'SUS': 2, 'REL': 42, 'ED_SHP': -2, 'LRATE': 65, 'LPHASE': 13, 'LFADE': 16, 'LD_FLT': -9, 'LD_SHP': 20, 'LD_AMP': 4,
            'KTRK': 56, 'DIST': 15, 'CHOR': 6, 'DLY': 72, 'REV': 8, 'DETUNE': 41, 'FREEA': 82, 'FREEB': 15, 'FREEC': 7, 'M1AMT': 17, 'E2ATK': 16,
            'E2DEC': 68, 'E2SUS': 11, 'E2REL': 54, 'L2RATE': 77, 'L2PHASE': 3, 'L2FADE': 12, 'E2FLT': 29, 'E2': 5, 'E7': 20, 'SUB LEVEL': 10,
            'CYCLE RISE': 26, 'CYCLE FALL': 50, 'CYCLE CURVE': 1, 'AMPENV SATN': 8, 'FILTERENV MRES': -7, 'CYCLE PAN': 7, 'LFO2 MMODE': -13,
         }),
    # DUB PACK (tools/dub_pack/pack.py, which reads these records): a saw chord through the 24 dB multimode filter, the filter envelope snapping it open and shut,
    # chorus + a long delay + a room behind it. End B: thrown into the echo: darker, more resonant, the snap gone, the delay and the reverb up.
    dict(engine='ANALOG', idx=20, name='CHORD ECHO', cat='KEYS', bamt=20,  # #147
         p={
            'CHRD': 7, 'VOIC': 1, 'ATK': 15, 'DEC': 72, 'SUS': 34, 'REL': 70, 'LRATE': 30, 'LWAVE': 1, 'LD_FLT': 3, 'KTRK': 20, 'CHOR': 68,
            'DLY': 70, 'REV': 48, 'FREEA': 38, 'FREEB': 23, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 68, 'E2SUS': 0, 'E2REL': 66, 'E2FLT': 26, 'TRIM': 107,
            'E2': 24, 'E7': 18, 'MOD1': ('VEL', 'CUT', 14), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 26, 'FREEB': 38, 'E2FLT': 6, 'DLY': 108, 'REV': 84, 'CHOR': 94, 'REL': 88, 'DEC': 80, 'SUS': 40,
         }),
    # DUB PACK: a square chord, closed filter, a little drive and tape wobble: the dark minor seventh that sits under a hat.
    # End B: the filter opens, the drive comes up, the delay and the reverb deepen (a lift into the break).
    dict(engine='ANALOG', idx=21, name='DARK MIN7', cat='KEYS', bamt=20, bseed=40202,  # #148
         p={
            'CHRD': 7, 'VOIC': 1, 'ATK': 15, 'DEC': 78, 'SUS': 26, 'REL': 80, 'LRATE': 24, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 16, 'CHOR': 36,
            'DLY': 60, 'REV': 62, 'DIST': 22, 'FREEA': 30, 'FREEB': 30, 'FREED': 2, 'E2DEC': 74, 'E2SUS': 0, 'E2REL': 72, 'E2FLT': 18, 'ITYPE': 9,
            'IA': 50, 'IB': 71, 'IC': 110, 'TRIM': 109, 'E1': 1, 'E2': 16, 'E7': 30, 'MOD1': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 46, 'FREEB': 17, 'DIST': 54, 'DLY': 86, 'REV': 96, 'E2FLT': 30, 'DEC': 84,
         }),
    # DUB PACK: a drawbar organ with second-harmonic percussion and key click, snapped by the filter envelope, slow rotor, a dub delay.
    # End B: a mellower registration, the filter closed, the rotor FAST, the delay and the reverb up.
    dict(engine='WHEEL', idx=7, name='ORGAN SKANK', cat='KEYS', bamt=20,  # #159
         p={
            'ATK': 15, 'DEC': 62, 'SUS': 52, 'REL': 50, 'KTRK': 20, 'CHOR': 74, 'DLY': 64, 'REV': 36, 'FREEA': 56, 'FREEB': 12, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 60, 'E2SUS': 0, 'E2REL': 56, 'E2FLT': 22, 'TRIM': 113, 'E1': 4, 'E5': 1, 'E6': 55, 'E7': 18, 'E8': 1,
            'MOD1': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 64,
         },
         bend={
            'FREEA': 36, 'E2FLT': 6, 'E1': 1, 'E8': 2, 'DLY': 96, 'REV': 70, 'E7': 40,
         }),
    # DUB PACK: detuned saws, a slow swell, a low-pass that breathes with a slow LFO, a thick chorus and a long room.
    # End B: the filter opens, the detune doubles, the chorus and the room fill the space.
    dict(engine='ANALOG', idx=22, name='WARM WASH', cat='PAD', bamt=20,  # #132
         p={
            'ATK': 84, 'DEC': 100, 'SUS': 127, 'REL': 100, 'LRATE': 20, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 24, 'CHOR': 92, 'DLY': 22, 'REV': 76,
            'EQLG': -2, 'FREEA': 44, 'FREEB': 5, 'FREED': 2, 'E2ATK': 90, 'E2DEC': 100, 'E2SUS': 96, 'E2REL': 96, 'L2RATE': 14, 'L2WAVE': 1,
            'E2FLT': 12, 'TRIM': 88, 'E2': 34, 'E4': 3, 'E7': 12, 'MOD1': ('VEL', 'CUT', 8), 'MOD2': ('LFO2', 'CUT', 4), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 58, 'E2': 60, 'CHOR': 112, 'REV': 100, 'DLY': 58, 'ATK': 96, 'E2FLT': 22,
         }),
    # DUB PACK: two phase-distortion voices, the DCW swept slowly by an LFO and the envelope, high-shelf lift, wide spread, a very long room and a late echo.
    # End B: the DCW opens to a brighter, glassier tone with more detune, spread and room.
    dict(engine='WAVE', idx=37, was=(2, 11), name='AIR SHIMMER', cat='PAD', bseed=12867, bamt=20,  # #134
         p={
            'ATK': 78, 'DEC': 100, 'SUS': 127, 'REL': 104, 'LRATE': 18, 'LWAVE': 1, 'LD_SHP': 1, 'KTRK': 30, 'CHOR': 84, 'DLY': 46, 'REV': 100,
            'FREEA': 68, 'FREEB': 3, 'FREED': 1, 'E2ATK': 84, 'E2DEC': 100, 'E2SUS': 80, 'E2REL': 98, 'L2RATE': 21, 'L2WAVE': 1, 'EQHG': 4,
            'SPRD': 70, 'TRIM': 96, 'MOD1': ('LFO2', 'E4', 3), 'MOD2': ('ENV2', 'E4', 2), 'MOD3': ('VEL', 'CUT', 6), 'LTRIG': 1, 'L2TRIG': 1,
            'MOD4': ('AENV', 'E4', 6), 'E1': 30, 'E4': 31, 'E6': 12, 'SUB LEVEL': 74, 'SUB WAVE': 2,
         },
         bend={
            'ATK': 92, 'CHOR': 110, 'DLY': 70, 'REV': 127, 'FREEA': 74, 'SPRD': 100, 'E4': 41, 'E6': 40,
         }),
    # DUB PACK: a pulse-width pad that never sits still: a very slow LFO, a slow second LFO and the cycle envelope (about 20 s) move the filters and the oscillator mix
    # against each other; a band-pass twin filter on top. Hold a chord and leave it. End B: the same motion, faster and the other way round, filter lower, room deeper.
    dict(engine='ANALOG', idx=23, name='SLOW TIDE', cat='PAD', bamt=25,  # #131
         p={
            'ATK': 100, 'DEC': 100, 'SUS': 127, 'REL': 108, 'LRATE': 5, 'LWAVE': 1, 'LD_FLT': 10, 'KTRK': 22, 'CHOR': 66, 'DLY': 50, 'REV': 96,
            'RES2': 20, 'TWTYPE': 1, 'FREEA': 52, 'FREEB': 12, 'FREED': 2, 'E2ATK': 104, 'E2DEC': 110, 'E2SUS': 70, 'E2REL': 100, 'L2RATE': 9,
            'L2WAVE': 1, 'E2FLT': 20, 'CUT2': 6, 'TRIM': 91, 'E1': 4, 'E2': 40, 'E3': 70, 'E4': 6, 'MOD1': ('CYCLE', 'CUT', 16),
            'MOD2': ('LFO2', 'E3', 24), 'MOD3': ('LFO1', 'CUT2', 10), 'MOD4': ('VEL', 'CUT', 6), 'CYCLE RISE': 127, 'CYCLE FALL': 127, 'LTRIG': 1,
            'L2TRIG': 1,
         },
         bend={
            'FREEA': 40, 'LRATE': 16, 'L2RATE': 22, 'M1AMT': -16, 'E2': 70, 'REV': 110, 'CHOR': 90, 'E2FLT': 6,
         }),
    # DUB PACK: a sine pluck with the sub oscillator an octave below, mono legato with a short glide, a filter that pops and closes; play it low.
    # End B: rings longer, the filter and the sub open, the echo up (a held bass note in the break).
    dict(engine='ANALOG', idx=24, name='SUB PLUCK', cat='PLUCK', bamt=20, bseed=35683,  # #142
         p={
            'ATK': 0, 'DEC': 68, 'SUS': 0, 'REL': 58, 'KTRK': 22, 'DIST': 30, 'DLY': 36, 'REV': 16, 'FREEA': 34, 'FREEB': 13, 'FREED': 2, 'E2ATK': 0,
            'E2DEC': 62, 'E2SUS': 0, 'E2REL': 56, 'E2FLT': 30, 'VOICE': 2, 'GLIDE': 42, 'GLMODE': 1, 'TRIM': 113, 'E1': 3, 'E2': 6, 'E7': 20,
            'SUB LEVEL': 96, 'SUB OCTAVE': 1, 'SUB WAVE': 0, 'MOD1': ('VEL', 'CUT', 14), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'DEC': 86, 'FREEA': 48, 'DLY': 66, 'E2FLT': 12, 'SUB LEVEL': 112, 'REL': 74,
         }),
    # DUB PACK: crackle (DUST) through a drifting band-pass, vinyl insert, a long room and an echo: a bed to lay under the chords. Any key starts it.
    # End B: denser and darker, the crush up, the room fuller. b22: its filter drifts on CHAOS (it was a 10.6 s triangle: the same 32 s came back); the insert's
    # crackle and noise are lower (DUST 60, NOISE 80 before): they stood there from the first sample and for 4 s after the release. The held sound is the same.
    dict(engine='NOISE', idx=11, name='DUST BED', cat='FX', text=True, bamt=25,  # #162
         p={
            'ATK': 92, 'DEC': 100, 'SUS': 127, 'REL': 98, 'LRATE': 12, 'LWAVE': 5, 'LD_FLT': 8, 'KTRK': 0, 'CHOR': 48, 'DLY': 56, 'REV': 94,
            'RES2': 20, 'TWTYPE': 2, 'FREEA': 44, 'FREEB': 28, 'FREED': 1, 'ITYPE': 10, 'IA': 40, 'IB': 40, 'IC': 70, 'CUT2': 24, 'TRIM': 121,
            'E1': 1, 'E2': 58, 'E6': 115, 'E7': 36, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 30, 'E6': 127, 'E8': 30, 'FREEA': 34, 'REV': 110, 'LRATE': 30,
         }),
    # ---- the sounds added for TIDE's JRNY (dub techno / deep house groups: pads, chords, stabs, plucks, textures), after the dub pack
    # a bright saw chord for the house stab: the filter snapped open and shut fast, a short room, a little echo. Dry next to CHORD ECHO.
    # End B: the lift: the filter up, the drive up, the room opens a little.
    dict(engine='ANALOG', idx=25, name='SOUL STAB', cat='KEYS', bamt=20,  # #150
         p={
            'CHRD': 7, 'VOIC': 1, 'ATK': 15, 'DEC': 86, 'SUS': 0, 'REL': 52, 'LRATE': 40, 'LWAVE': 1, 'LD_FLT': 2, 'KTRK': 30, 'CHOR': 40, 'DLY': 36,
            'REV': 30, 'FREEA': 64, 'FREEB': 10, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 56, 'E2SUS': 0, 'E2REL': 52, 'E2FLT': 34, 'TRIM': 108, 'E2': 14,
            'E7': 6, 'MOD1': ('VEL', 'CUT', 16), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 70, 'E7': 30, 'E2FLT': 44, 'REV': 44,
         }),
    # a soft sustained square chord: slow-ish attack, mellow filter, wide chorus, a long release into the room. The warm side of the keys.
    # End B: the filter opens, the chorus and the room widen, the attack leans in.
    dict(engine='ANALOG', idx=26, name='SUNDAY KEYS', cat='KEYS', bamt=20,  # #151
         p={
            'ATK': 26, 'DEC': 75, 'SUS': 34, 'REL': 82, 'LRATE': 22, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 20, 'CHOR': 96, 'DLY': 20, 'REV': 56,
            'FREEA': 30, 'FREEB': 5, 'FREED': 2, 'E2ATK': 30, 'E2DEC': 80, 'E2SUS': 40, 'E2REL': 76, 'E2FLT': 10, 'TRIM': 114, 'E1': 1, 'E2': 22,
            'MOD1': ('VEL', 'CUT', 10), 'MOD2': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 110, 'CYCLE FALL': 110, 'LTRIG': 1, 'L2TRIG': 1, 'ED_FLT': 30,
         },
         bend={
            'FREEA': 44, 'CHOR': 110, 'REV': 86, 'ATK': 50,
         }),
    # a low saw + sub chord an octave down: the dub-techno chord that sits under the kick, a quick filter pluck, echo behind it.
    # End B: the filter shuts and the echo grows (the chord goes into the delay).
    dict(engine='ANALOG', idx=27, name='LOW STAB', cat='KEYS', bamt=20,  # #149
         p={
            'CHRD': 7, 'VOIC': 1, 'ATK': 15, 'DEC': 72, 'SUS': 60, 'REL': 54, 'KTRK': 12, 'DIST': 12, 'CHOR': 54, 'DLY': 52, 'REV': 36, 'FREEA': 44,
            'FREEB': 15, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 60, 'E2SUS': 0, 'E2REL': 52, 'E2FLT': 30, 'TRIM': 105, 'E1': 6, 'E7': 20,
            'MOD1': ('VEL', 'CUT', 14), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 32,
         },
         bend={
            'FREEA': 24, 'DLY': 90, 'E2FLT': 12, 'REV': 60,
         }),
    # a very dark, nearly still pad: square waves, a veil of noise, the filter low, a huge room. A fog under the chords.
    # End B: the filter lifts a little, more noise, the room as big as it goes.
    dict(engine='ANALOG', idx=28, name='FOG BANK', cat='PAD', bamt=25,  # #129
         p={
            'ATK': 100, 'DEC': 100, 'SUS': 127, 'REL': 110, 'LRATE': 8, 'LWAVE': 1, 'LD_FLT': 5, 'L2RATE': 12, 'KTRK': 24, 'CHOR': 84, 'DLY': 24,
            'REV': 100, 'SPRD': 60, 'EQHG': -3, 'FREEA': 28, 'FREEB': 9, 'FREED': 2, 'E2ATK': 96, 'E2DEC': 100, 'E2SUS': 80, 'E2REL': 100,
            'E2FLT': 14, 'TRIM': 94, 'E1': 1, 'E2': 36, 'E4': 14, 'MOD1': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 112, 'CYCLE FALL': 112, 'LTRIG': 1,
            'L2TRIG': 1,
         },
         bend={
            'FREEA': 44, 'E4': 40, 'REV': 120, 'CHOR': 100,
         }),
    # a brighter pulse-width pad that drifts: the width and the filter wander on slow LFOs, a bright chorus, a light echo.
    # End B: more detune, the filter opens, wider chorus and echo.
    dict(engine='ANALOG', idx=29, name='NEON DRIFT', cat='PAD', bamt=25,  # #130
         p={
            'ATK': 74, 'DEC': 100, 'SUS': 127, 'REL': 96, 'LRATE': 18, 'LWAVE': 1, 'LD_FLT': 8, 'L2RATE': 11, 'KTRK': 30, 'CHOR': 80, 'DLY': 36,
            'REV': 62, 'SPRD': 54, 'FREEA': 58, 'FREEB': 12, 'FREED': 2, 'E2ATK': 80, 'E2DEC': 100, 'E2SUS': 90, 'E2REL': 90, 'E2FLT': 18, 'TRIM': 95,
            'E1': 4, 'E2': 30, 'MOD1': ('LFO2', 'SHP', 10), 'MOD2': ('CYCLE', 'CUT', 7), 'MOD3': ('AT', 'CUT', 11), 'CYCLE RISE': 108,
            'CYCLE FALL': 108, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 74, 'E2': 55, 'CHOR': 100, 'DLY': 56,
         }),
    # a short square blip for the echo: the filter pops and shuts, the delay does the rest.
    # End B: more echo and a longer tail, the filter lower.
    dict(engine='ANALOG', idx=30, name='DUB BLIP', cat='PLUCK', bamt=20,  # #140
         p={
            'ATK': 0, 'DEC': 80, 'SUS': 0, 'REL': 44, 'KTRK': 34, 'CHOR': 65, 'DLY': 92, 'REV': 28, 'FREEA': 50, 'FREEB': 20, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 50, 'E2SUS': 0, 'E2REL': 46, 'E2FLT': 44, 'TRIM': 114, 'E1': 1, 'E2': 8, 'E7': 8, 'MOD1': ('VEL', 'CUT', 16),
            'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 48,
         },
         bend={
            'DLY': 110, 'FREEA': 28, 'REV': 60, 'DEC': 62,
         }),
    # a soft triangle pluck with a touch of tape drive and chorus, a medium decay, a warm tail.
    # End B: brighter, more chorus, a bigger room.
    dict(engine='ANALOG', idx=31, name='TAPE PLUCK', cat='PLUCK', bamt=20,  # #143
         p={
            'ATK': 0, 'DEC': 98, 'SUS': 0, 'REL': 70, 'LRATE': 24, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 28, 'DIST': 8, 'CHOR': 56, 'DLY': 44, 'REV': 40,
            'FREEA': 50, 'FREEB': 6, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 70, 'E2SUS': 0, 'E2REL': 62, 'E2FLT': 28, 'TRIM': 107, 'E1': 0, 'E2': 20,
            'MOD1': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 58, 'CHOR': 80, 'REV': 66,
         }),
    # a hollow pulse-width pluck: the width falls with the envelope, an echo in the gaps.
    # End B: the filter shuts, the envelope bites less, the echo deepens.
    dict(engine='ANALOG', idx=32, name='HOLLOW POP', cat='PLUCK', bamt=20,  # #141
         p={
            'ATK': 15, 'DEC': 92, 'SUS': 0, 'REL': 56, 'KTRK': 30, 'CHOR': 30, 'DLY': 56, 'REV': 30, 'FREEA': 60, 'FREEB': 15, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 56, 'E2SUS': 0, 'E2REL': 50, 'E2FLT': 36, 'TRIM': 112, 'E1': 4, 'E2': 16, 'MOD1': ('ENV2', 'SHP', 16),
            'MOD2': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 36, 'DLY': 90, 'E2FLT': 20,
         }),
    # a slow dark drone: two saws wide-detuned an octave down, a low filter that breathes, drive and a long room. Hold a key and leave it.
    # End B: the filter breathes faster and higher, the room as big as it goes.
    dict(engine='ANALOG', idx=33, name='NIGHT DRONE', cat='FX', text=True, bamt=25,  # #161
         p={
            'ATK': 100, 'DEC': 100, 'SUS': 127, 'REL': 110, 'LRATE': 6, 'LWAVE': 1, 'LD_FLT': 10, 'L2RATE': 9, 'KTRK': 0, 'TRANS': -12, 'DIST': 20,
            'CHOR': 60, 'DLY': 40, 'REV': 110, 'FREEA': 24, 'FREEB': 15, 'FREED': 2, 'E2ATK': 100, 'E2DEC': 100, 'E2SUS': 90, 'E2REL': 100,
            'E2FLT': 10, 'TRIM': 92, 'E2': 50, 'E7': 30, 'MOD1': ('LFO2', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 40, 'LRATE': 14, 'REV': 127,
         }),
    # a full drawbar chord organ for the house bed: third-harmonic percussion, slow rotor, a gentle filter, a bit of echo.
    # End B: the rotor goes FAST, the filter opens, more room.
    dict(engine='WHEEL', idx=8, name='DEEP ORGAN', cat='KEYS', bamt=20,  # #157
         p={
            'ATK': 15, 'DEC': 100, 'SUS': 127, 'REL': 56, 'KTRK': 24, 'CHOR': 10, 'DLY': 36, 'REV': 44, 'FREEA': 48, 'FREEB': 6, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 80, 'E2SUS': 40, 'E2REL': 60, 'E2FLT': 12, 'TRIM': 104, 'E1': 15, 'E5': 2, 'E6': 30, 'E7': 24, 'E8': 1,
            'MOD1': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E8': 2, 'FREEA': 66, 'REV': 66,
         }),
    # a soft flute-and-mellow organ chord: no percussion, a slow rotor, a dark filter, a warm room. The quiet organ.
    # End B: the filter opens, the room grows, the rotor speeds up.
    dict(engine='WHEEL', idx=9, name='SOFT ORGAN', cat='KEYS', bamt=20,  # #160
         p={
            'ATK': 15, 'DEC': 75, 'SUS': 47, 'REL': 70, 'KTRK': 20, 'CHOR': 85, 'DLY': 20, 'REV': 56, 'FREEA': 40, 'FREEB': 4, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 80, 'E2SUS': 50, 'E2REL': 60, 'E2FLT': 8, 'TRIM': 118, 'E1': 1, 'E5': 0, 'E6': 10, 'E7': 0, 'E8': 1,
            'MOD1': ('VEL', 'CUT', 8), 'MOD2': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 110, 'CYCLE FALL': 110, 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 48,
            'ED_FLT': 48,
         },
         bend={
            'FREEA': 56, 'REV': 90, 'E8': 2,
         }),
    # a bright house organ stab-and-hold: the BRITE registration, second-harmonic percussion and click, driven a little, a short echo.
    # End B: more drive, the rotor fast, a longer echo.
    dict(engine='WHEEL', idx=10, name='HOUSE ORGAN', cat='KEYS', bamt=20,  # #158
         p={
            'ATK': 15, 'DEC': 60, 'SUS': 100, 'REL': 40, 'KTRK': 24, 'CHOR': 48, 'DLY': 30, 'REV': 26, 'FREEA': 70, 'FREEB': 8, 'FREED': 2,
            'E2ATK': 0, 'E2DEC': 56, 'E2SUS': 0, 'E2REL': 50, 'E2FLT': 20, 'TRIM': 104, 'E1': 13, 'E5': 1, 'E6': 70, 'E7': 40, 'E8': 1,
            'MOD1': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 32,
         },
         bend={
            'E8': 2, 'E7': 70, 'DLY': 60,
         }),
    # a string-registration organ pad: a long swell, slow rotor, chorus, a big room.
    # End B: the rotor fast, the filter up, the room as large as it goes.
    dict(engine='WHEEL', idx=11, name='ORGAN WASH', cat='PAD', bamt=25,  # #138
         p={
            'ATK': 80, 'DEC': 100, 'SUS': 127, 'REL': 100, 'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 24, 'CHOR': 70, 'DLY': 20, 'REV': 90,
            'FREEA': 52, 'FREEB': 4, 'FREED': 2, 'E2ATK': 90, 'E2DEC': 100, 'E2SUS': 76, 'E2REL': 96, 'E2FLT': 10, 'TRIM': 95, 'E1': 11, 'E4': 2,
            'E8': 1, 'MOD1': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 112, 'CYCLE FALL': 112, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E8': 2, 'FREEA': 66, 'REV': 110,
         }),
    # a bright resonant-saw pad that glitters: the DCW moves on a slow LFO and the envelope, a lifted top, a late echo.
    # End B: the DCW settles lower, the filter closes a touch, the room grows.
    dict(engine='WAVE', idx=38, was=(2, 12), name='STAR FIELD', cat='PAD', bseed=23381, bamt=25,  # #136
         p={
            'ATK': 70, 'DEC': 100, 'SUS': 127, 'REL': 96, 'LRATE': 19, 'LWAVE': 1, 'LD_FLT': 4, 'L2RATE': 23, 'KTRK': 30, 'CHOR': 64, 'DLY': 52,
            'REV': 70, 'SPRD': 50, 'EQHG': 2, 'FREEA': 70, 'FREEB': 6, 'FREED': 2, 'E2ATK': 76, 'E2DEC': 100, 'E2SUS': 80, 'E2REL': 94, 'E2FLT': 12,
            'TRIM': 102, 'MOD1': ('LFO2', 'E4', 9), 'MOD2': ('ENV2', 'E4', 5), 'MOD3': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 108, 'CYCLE FALL': 108,
            'LTRIG': 1, 'L2TRIG': 1, 'MOD4': ('AENV', 'E4', 7), 'E1': 30, 'E2': 30, 'E4': 81, 'E6': 30,
         },
         bend={
            'REV': 100, 'FREEA': 56, 'E4': 64,
         }),
    # A Wurlitzer: a steel reed, not a tine: FM6 patch REED EP, strong second to sixth partials that bark when the key is hit hard and are gone in half a second, the even tremolo of the old portables.
    # End B: brighter and wider, dies sooner, the tremolo slow.
    dict(engine='FM6', idx=22, place=(2, 'MELLOW EP'), name='REED PIANO', cat='KEYS', bseed=3874, bamt=20,  # #155
         p={
            'LRATE': 90, 'LD_AMP': 44, 'KTRK': 24, 'DIST': 16, 'CHOR': 14, 'DLY': 16, 'REV': 30, 'SPRD': 24, 'EQLG': -3, 'EQMG': 5, 'FREEA': 66, 'FREEB': 0, 'TRIM': 115, 'E7': 6, 'E8': 49,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'SAT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         }),
    # a plucked comb wavetable: the position falls with the envelope, a plucked string without a body.
    # End B: the position higher, more echo.
    dict(engine='WAVE', idx=23, name='COMB PLUCK', cat='PLUCK', bamt=20,  # #146
         p={
            'ATK': 0, 'DEC': 98, 'SUS': 0, 'REL': 70, 'KTRK': 28, 'CHOR': 22, 'DLY': 40, 'REV': 38, 'FREEA': 74, 'FREEB': 5, 'FREED': 2, 'E2ATK': 0,
            'E2DEC': 70, 'E2SUS': 0, 'E2REL': 60, 'E2FLT': 14, 'TRIM': 112, 'E1': 9, 'E2': 20, 'MOD1': ('VEL', 'SHP', 16), 'MOD2': ('ENV2', 'E2', 20),
            'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 70, 'DLY': 80, 'REV': 60,
         }),
    # tape hiss: brownish noise through a soft low-pass, a few clicks, the cutoff drifting; a quiet floor to lay under the chords.
    # End B: darker and denser, more drift, the room fuller. b22: the EQ takes out what lay under 400 Hz (37 % of it, in the bass's way).
    dict(engine='NOISE', idx=12, name='TAPE HISS', cat='FX', text=True, bamt=25,  # #163
         p={
            'ATK': 92, 'DEC': 100, 'SUS': 127, 'REL': 104, 'LRATE': 10, 'LWAVE': 1, 'KTRK': 0, 'CHOR': 30, 'DLY': 20, 'REV': 80, 'FREEA': 62,
            'FREEB': 6, 'FREED': 1, 'EQLG': -12, 'EQLF': 20, 'TRIM': 104, 'E1': 0, 'E2': 30, 'E6': 14, 'E7': 40, 'E8': 0, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 110, 'E6': 40, 'E7': 70, 'REV': 100,
         }),
    # a deep phase-distortion pad that never sits still: resonant triangle, the DCW swept by a slow LFO and the 20 s cycle, a very deep room.
    # End B: the DCW opens, the LFO speeds up, the room as big as it goes.
    dict(engine='WAVE', idx=42, was=(2, 14), name='DEEP BLUE', cat='PAD', bseed=45011, bamt=25,  # #135
         p={
            'ATK': 100, 'DEC': 100, 'SUS': 127, 'REL': 108, 'LRATE': 6, 'LWAVE': 1, 'LD_FLT': 6, 'L2RATE': 10, 'KTRK': 24, 'CHOR': 70, 'DLY': 36,
            'REV': 104, 'SPRD': 64, 'FREEA': 48, 'FREEB': 7, 'FREED': 2, 'E2ATK': 104, 'E2DEC': 100, 'E2SUS': 70, 'E2REL': 100, 'E2FLT': 14,
            'TRIM': 101, 'MOD1': ('LFO2', 'E4', 12), 'MOD2': ('CYCLE', 'E4', 9), 'CYCLE RISE': 125, 'CYCLE FALL': 125, 'LTRIG': 1, 'L2TRIG': 1,
            'MOD3': ('AENV', 'E4', 24), 'E1': 30, 'E4': 49, 'E6': 12,
         },
         bend={
            'REV': 116, 'FREEA': 60, 'M3AMT': 18, 'L2RATE': 18, 'E4': 71,
         }),
    # a warm detuned pad, two square voices, a wow on the filter and a very wide chorus: the tape-machine pad.
    # End B: more detune, the filter and the DCW open, the chorus fills the width.
    dict(engine='WAVE', idx=41, was=(2, 15), name='TAPE CLOUD', cat='PAD', bseed=49482, bamt=25,  # #137
         p={
            'ATK': 84, 'DEC': 100, 'SUS': 127, 'REL': 100, 'LRATE': 22, 'LWAVE': 1, 'LD_FLT': 7, 'L2RATE': 15, 'KTRK': 26, 'CHOR': 100, 'DLY': 30,
            'REV': 62, 'SPRD': 48, 'EQHG': -2, 'FREEA': 56, 'FREEB': 4, 'FREED': 2, 'E2ATK': 86, 'E2DEC': 100, 'E2SUS': 84, 'E2REL': 96, 'E2FLT': 10,
            'TRIM': 105, 'MOD1': ('CYCLE', 'CUT', 7), 'CYCLE RISE': 112, 'CYCLE FALL': 112, 'LTRIG': 1, 'L2TRIG': 1, 'MOD2': ('AENV', 'E2', 9),
            'E1': 3, 'E2': 20, 'E6': 40,
         },
         bend={
            'CHOR': 110, 'FREEA': 66, 'E2': 28, 'E6': 70,
         }),
    # The big wide stab: a minor ninth, two saws an octave apart in every note (the second one below, for the weight), the notes spread right across the stereo field and a deep chorus over it.
    # ENV 2 opens the filter at the front, to 2 to 4 kHz and no further. `bend`: open longer, more detune, more room.
    dict(engine='ANALOG', idx=51, place=(2, 'ICE STAB'), name='WIDE STAB', cat='KEYS', bseed=3053, bamt=20,  # #154
         p={
            'CHRD': 10, 'VOIC': 0, 'ATK': 8, 'DEC': 86, 'SUS': 62, 'REL': 74, 'KTRK': 24, 'CHOR': 100, 'DLY': 34, 'REV': 50, 'SPRD': 127,
            'FREEA': 46, 'FREEB': 10, 'FREED': 1, 'E2ATK': 0, 'E2DEC': 80, 'E2SUS': 10, 'E2REL': 60, 'E2FLT': 50, 'TRIM': 98, 'E1': 0, 'E2': 36,
            'E3': 44, 'E7': 14, 'E8': -12, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 26), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 58, 'E2': 52, 'REV': 74, 'DEC': 94, 'E3': 36, 'TRIM': 93,
         }),
    # a soft phase-distortion electric piano that holds: a double-sine bell, chorus, a slow shimmer on the shape.
    # End B: a brighter bite, wider chorus, a bigger room.
    dict(engine='WAVE', idx=31, was=(2, 17), name='SOFT EP', cat='KEYS', bseed=15007, bamt=20,  # #156
         p={
            'ATK': 15, 'DEC': 100, 'SUS': 70, 'REL': 76, 'LRATE': 36, 'LWAVE': 1, 'LD_SHP': 1, 'KTRK': 28, 'CHOR': 80, 'DLY': 24, 'REV': 56,
            'FREEA': 60, 'FREEB': 4, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 80, 'E2SUS': 10, 'E2REL': 66, 'E2FLT': 12, 'TRIM': 104,
            'MOD1': ('VEL', 'E4', 1), 'LTRIG': 1, 'L2TRIG': 1, 'MOD2': ('AENV', 'E4', 10), 'E1': 30, 'E4': 29,
         },
         bend={
            'CHOR': 100, 'REV': 80, 'M2AMT': 9, 'E4': 34,
         }),
    # a breathy plucked air table: the position sweeps with the envelope, a medium echo and room.
    # End B: the position higher, a longer echo and room.
    dict(engine='WAVE', idx=24, name='AIR POP', cat='PLUCK', bamt=20,  # #144
         p={
            'ATK': 0, 'DEC': 90, 'SUS': 0, 'REL': 70, 'KTRK': 28, 'CHOR': 40, 'DLY': 50, 'REV': 50, 'FREEA': 70, 'FREEB': 4, 'FREED': 2, 'E2ATK': 0,
            'E2DEC': 70, 'E2SUS': 0, 'E2REL': 60, 'E2FLT': 12, 'TRIM': 116, 'E1': 25, 'E2': 40, 'MOD1': ('ENV2', 'E2', 18),
            'MOD2': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 80, 'REV': 80, 'DLY': 80,
         }),
    # a glassy plucked table, bright and short with a long room: a bottle tapped in a hall.
    # End B: the position higher, the room larger, the chorus fuller.
    dict(engine='WAVE', idx=25, name='BOTTLE TAP', cat='PLUCK', bamt=20,  # #145
         p={
            'ATK': 0, 'DEC': 96, 'SUS': 0, 'REL': 76, 'KTRK': 30, 'CHOR': 24, 'DLY': 36, 'REV': 56, 'FREEA': 78, 'FREEB': 4, 'FREED': 2, 'E2ATK': 0,
            'E2DEC': 74, 'E2SUS': 0, 'E2REL': 62, 'E2FLT': 10, 'TRIM': 110, 'E1': 11, 'E2': 30, 'MOD1': ('ENV2', 'E2', 24),
            'MOD2': ('VEL', 'SHP', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 70, 'CHOR': 50, 'REV': 80,
         }),
    # a smooth-registration organ pad with the rotor FAST: a shimmer on a slow swell, a lifted top, a big room.
    # End B: the rotor goes slow, the filter opens, the room larger.
    dict(engine='WHEEL', idx=12, name='ROTOR HAZE', cat='PAD', bamt=25,  # #139
         p={
            'ATK': 60, 'DEC': 100, 'SUS': 127, 'REL': 96, 'LRATE': 21, 'LWAVE': 1, 'LD_FLT': 5, 'KTRK': 24, 'CHOR': 40, 'DLY': 24, 'REV': 82,
            'FREEA': 56, 'FREEB': 4, 'FREED': 2, 'E2ATK': 80, 'E2DEC': 100, 'E2SUS': 80, 'E2REL': 90, 'E2FLT': 8, 'TRIM': 103, 'E1': 3, 'E4': 3,
            'E8': 2, 'MOD1': ('CYCLE', 'CUT', 6), 'CYCLE RISE': 112, 'CYCLE FALL': 112, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E8': 1, 'FREEA': 68, 'REV': 100, 'E4': 5,
         }),
    # FM6 DUB VOICES (2026-11-05, audit G10): the FM engine in the dub register, on the factory patches F5 PAD, F7 ORGAN and F2 BELL (SLOT);
    # each darkened by the multimode filter and the modulator level (MLVL), thrown into the delay and the room (b9: the low shelf they had "for the bass gear" is gone; the low end is welcome).
    # A soft FM pad, two detuned pairs breathing under a slow low-pass: the filter rises and falls over four bars, a wide chorus and a long room.
    # b13 PR 2 (2026-11-14): was FM HAZE (its voice the shared F5 SOFT PAD). FM6 factory voice F14 FM STRINGS (YM2612-Dexed-Presets Synth_04, MIT),
    # FM HAZE's own chorus, room and slow motion kept: M19 TECH HYPNO's pad part plays it (rendered once: work notes).
    dict(engine='FM6', idx=14, name='FM STRINGS', cat='PAD', bseed=32696,  # #133
         p={
            'LRATE': 17, 'LWAVE': 1, 'LD_FLT': 4, 'KTRK': 24, 'CHOR': 72, 'DLY': 28, 'REV': 90, 'FREEA': 62, 'FREEB': 5, 'FREED': 2,
            'TRIM': 110, 'E7': 20, 'E8': 46, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('CYCLE', 'CUT', 7), 'LTRIG': 1, 'L2TRIG': 1,
            'CYCLE RISE': 113, 'CYCLE FALL': 113, 'CYCLE SYNC': 1, 'LSYNC': 1,
         }),
    # A drawbar organ by FM (six sine carriers), the top cut so it sits under the hats, a slow chorus for the rotor and a dub delay: the skank organ.
    dict(engine='FM6', idx=15, name='DUB DRAWBAR', cat='KEYS',  # #153
         p={
            'KTRK': 20, 'CHOR': 79, 'DLY': 64, 'REV': 30, 'FREEA': 60, 'FREEB': 4, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 62, 'E2SUS': 0, 'E2REL': 56,
            'E2FLT': 14, 'TRIM': 111, 'E8': 6, 'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 48,
         }),
    # A dark bell stab: the glass bell with less modulator, low-passed, its ring thrown into a dotted delay and a plate: one hit an offbeat.
    dict(engine='FM6', idx=16, name='BELL STAB', cat='KEYS', bseed=31891,  # #152
         p={
            'KTRK': 22, 'CHOR': 57, 'DLY': 70, 'REV': 44, 'FREEA': 64, 'FREEB': 4, 'FREED': 2, 'TRIM': 111, 'E3': -8, 'E8': 1,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 10), 'LTRIG': 1, 'L2TRIG': 1, 'SPRD': 48,
         }),
    # ---- W15 DRONES (owner, 2026-11-05: "dune, blade runner, and space related drones. big fat ones", a fourth theme cyberpunk): eight drones for the
    # background layer under a drum machine and an external bass. Hold one key or a 2-3 note chord around C3 (the DRONE lane 48-67) for minutes. Fat in the low
    # mids (130-400 Hz) and a soft sub under the key where it helps (SAND THROAT, GRID HUM, and since b9 HORN SWELL, VOID SHIMMER, SOLAR WIND: the lows are welcome, owner 11 November; no low cuts;
    # the sub is an octave or two under the key); every one moves by itself over tens of seconds (a LOOP CYCLE and a free LFO on different periods, so the pattern repeats only after minutes);
    # chorus, delay and the room do the width, no UNISON (one voice a note: a 3-note chord stays inside the NOTES budget, each part alone and in a LAYER with a pad).
    # The pitched ones are PAD (JRNY travels among the engine's pads); the two textures are FX TEXT (SOLAR WIND among ANALOG's drones, GRID HUM alone on LOFI).
    # DESERT 1: the throat. A saw under a man's vowels (WAVE GROWL), the vowel drifting U -> AH over a 14 s cycle, a sine sub an octave under the key (the weight),
    # a 24 dB low-pass at ~400 Hz breathing on a 13 s LFO, saturation for the grit, a deep room. Ominous, dry, close.
    # End B: the throat opens into a roar: the vowel further (AE), the filter up, more saturation, less sub, the room as big as it goes.
    dict(engine='WAVE', idx=26, name='SAND THROAT', cat='PAD', bseed=37388, bamt=25,  # #164
         p={
            'ATK': 84, 'DEC': 100, 'SUS': 127, 'REL': 108, 'L2RATE': 8, 'L2WAVE': 1, 'LRATE': 5, 'LWAVE': 1, 'KTRK': 12, 'DIST': 28, 'CHOR': 40,
            'DLY': 30, 'REV': 96, 'SPRD': 50, 'FREEA': 40, 'FREEB': 24, 'FREED': 2, 'E2ATK': 100, 'E2DEC': 100, 'E2SUS': 90, 'E2REL': 100,
            'E2FLT': 10, 'TRIM': 110, 'E1': 20, 'E2': 16, 'E6': 4, 'MOD1': ('CYCLE', 'E2', 18), 'MOD2': ('LFO2', 'CUT', 8), 'MOD3': ('LFO1', 'SUBLV', 6),
            'MOD4': ('AT', 'CUT', 12), 'SUB LEVEL': 46, 'SUB WAVE': 0, 'SUB OCTAVE': 1, 'CYCLE RISE': 120, 'CYCLE FALL': 124, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 48, 'DIST': 46, 'E2': 56, 'SUB LEVEL': 30, 'REV': 112, 'M1AMT': 14,
         }),
    # DESERT 2: the horns. An FM brass section (F4), its carriers spread 36 cents apart (the ensemble), the modulators held dark and swelled by a 12 s cycle that
    # lingers low and then blooms (CURVE +): the brass grows its growl every cycle, as a braam-like body does, under a 12 dB low-pass breathing on a 14 s LFO;
    # saturation for the rasp, the lows left full (a sub under the key), a long room.
    # End B: the horns bare their teeth: the modulators at full, more saturation, the filter up, the carriers wider, the room larger.
    dict(engine='FM6', idx=17, name='HORN SWELL', cat='PAD', bseed=37424, bamt=27,  # #165 (b10 Later 19: was 48240, its End B peaked over -1 dBFS once FM6's roll moved the envelope only once)
         p={
            'L2RATE': 7, 'L2WAVE': 1, 'KTRK': 16, 'DIST': 24, 'CHOR': 50, 'DLY': 30, 'REV': 100,
            'SPRD': 40, 'SUB LEVEL': 72, 'SUB OCTAVE': 1, 'FREEA': 50, 'FREEB': 10, 'FREED': 1, 'TRIM': 117, 'E3': 0, 'E5': 0, 'E7': 48, 'E8': 3,
            'MOD1': ('CYCLE', 'E3', 10), 'MOD2': ('LFO2', 'CUT', 10), 'MOD3': ('AT', 'CUT', 12), 'CYCLE RISE': 118, 'CYCLE FALL': 122, 'CYCLE CURVE': 10,
            'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E3': 4, 'DIST': 40, 'FREEA': 54, 'E7': 70, 'REV': 115,
         }),
    # NEON CITY 1: the brass-string pad of the 80s polysynth. Two pulse-width oscillators 14 cents apart, the width wandering on a 7 s LFO, the mixer driven a
    # little; a resonant 24 dB low-pass that blooms with a slow filter envelope and keeps swelling on a 12 s LFO; a wide chorus, a late echo, a long dark room.
    # End B: the swell deeper and faster, more resonance and detune, the width wider, the room and the chorus as full as they go.
    dict(engine='ANALOG', idx=34, name='NEON BRASS', cat='PAD', bseed=37388, bamt=27,  # #166
         p={
            'ATK': 88, 'DEC': 100, 'SUS': 127, 'REL': 108, 'LRATE': 9, 'LWAVE': 1, 'L2RATE': 20, 'L2WAVE': 1, 'KTRK': 24, 'CHOR': 100, 'DLY': 44,
            'REV': 112, 'SPRD': 64, 'EQHG': -3, 'FREEA': 36, 'FREEB': 30, 'FREED': 2, 'E2ATK': 104, 'E2DEC': 110, 'E2SUS': 70, 'E2REL': 100,
            'E2FLT': 22, 'TRIM': 90, 'E1': 4, 'E2': 14, 'E5': 40, 'E7': 20, 'MOD1': ('LFO1', 'CUT', 14), 'MOD2': ('LFO2', 'SHP', 12),
            'MOD3': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'FREEA': 48, 'FREEB': 44, 'E2': 24, 'E5': 60, 'CHOR': 118, 'REV': 124, 'LRATE': 16, 'M1AMT': 16,
         }),
    # NEON CITY 2: the string machine in the rain. Three saws in one voice (TRIO), the third an octave down for the body, 9 cents apart; a 24 dB low-pass
    # at ~640 Hz swelling on a 9 s cycle and a 14 s LFO, a very wide chorus (the ensemble), a late echo, the deepest room. Warm and lush, nothing above 3 kHz.
    # End B: the filter opens, the detune doubles, the swell deeper, the chorus and the room fill the space.
    dict(engine='ANALOG', idx=49, was=(6, 13), name='RAIN STRINGS', cat='PAD', bseed=17523, bamt=27,  # #167
         p={
            'ATK': 92, 'DEC': 100, 'SUS': 127, 'REL': 110, 'L2RATE': 6, 'L2WAVE': 1, 'KTRK': 24, 'CHOR': 110, 'DLY': 36, 'REV': 108, 'SPRD': 70,
            'EQHG': -2, 'FREEA': 42, 'FREEB': 16, 'FREED': 2, 'E2ATK': 100, 'E2DEC': 100, 'E2SUS': 90, 'E2REL': 100, 'E2FLT': 12, 'TRIM': 89,
            'MOD1': ('CYCLE', 'CUT', 10), 'MOD2': ('LFO2', 'CUT', 6), 'MOD3': ('AT', 'CUT', 12), 'CYCLE RISE': 116, 'CYCLE FALL': 116, 'LTRIG': 1,
            'L2TRIG': 1, 'E2': 11,
         },
         bend={
            'CHOR': 124, 'REV': 120, 'FREEA': 50, 'M1AMT': 18, 'E2': 16,
         }),
    # SPACE 1: shimmer in the void. The GLASS table (FM 1:7: a near sine that grows sparse high partials as the position rises), scanned by a 20 s cycle, a second
    # read 2 cents off (a beat every 7 s or so, its rate wandering on a 20 s LFO), a 12 dB low-pass with a soft resonant peak near 1 kHz breathing on a 17 s LFO;
    # the widest spread, a long echo, the room at full. Vast, slow, nothing repeats for minutes.
    # End B: more partials and brighter, the beat faster, the echo as long as it goes, the chorus fuller.
    dict(engine='WAVE', idx=27, name='VOID SHIMMER', cat='PAD', bseed=37388, bamt=27,  # #168
         p={
            'ATK': 80, 'DEC': 100, 'SUS': 127, 'REL': 118, 'LRATE': 0, 'LWAVE': 1, 'L2RATE': 3, 'L2WAVE': 1, 'KTRK': 20, 'CHOR': 80, 'DLY': 60,
            'REV': 127, 'SPRD': 100, 'FREEA': 46, 'FREEB': 20, 'FREED': 1, 'TRIM': 104, 'E1': 11, 'E2': 18, 'E6': 7, 'MOD1': ('CYCLE', 'E2', 24),
            'MOD2': ('LFO2', 'CUT', 12), 'MOD3': ('LFO1', 'E6', 4), 'MOD4': ('AT', 'CUT', 12), 'SUB LEVEL': 72, 'SUB WAVE': 0, 'SUB OCTAVE': 1,
            'CYCLE RISE': 127, 'CYCLE FALL': 127, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 32, 'FREEA': 54, 'DLY': 90, 'E6': 9, 'CHOR': 100,
         }),
    # SPACE 2: the solar wind. Two triangles 3 cents apart (a slow beat under everything; a chord beats at three rates) and a loud noise in the same voice,
    # through a 12 dB filter between low-pass and band-pass whose cutoff rides an 18 s LFO and whose resonance breathes with a 14 s cycle: the wind swells and
    # thins over the soft beating tone; the widest spread, a long echo, the room at full, the lows left full (a sub under the key). A texture (JRNY: with NIGHT DRONE and STORM FRONT).
    # End B: the wind takes over: more noise, the filter higher and more band-pass, faster, the beat wider, the room as big as it goes.
    dict(engine='ANALOG', idx=35, name='SOLAR WIND', cat='FX', text=True, bseed=33367, bamt=25,  # #169
         p={
            'ATK': 88, 'DEC': 100, 'SUS': 127, 'REL': 118, 'LRATE': 2, 'LWAVE': 1, 'KTRK': 0, 'CHOR': 50, 'DLY': 56, 'REV': 120, 'SPRD': 90, 'SUB LEVEL': 72, 'SUB OCTAVE': 1,
            'FREEA': 46, 'FREEB': 30, 'FREEC': 40, 'FREED': 1, 'TRIM': 116, 'E1': 2, 'E2': 4, 'E4': 52, 'MOD1': ('LFO1', 'CUT', 8), 'MOD2': ('CYCLE', 'FRES', 8),
            'MOD3': ('AT', 'CUT', 12), 'CYCLE RISE': 124, 'CYCLE FALL': 118, 'LTRIG': 1, 'L2TRIG': 1, 'LPHASE': 32, 'E3': 40,
         },
         bend={
            'FREEA': 50, 'E4': 80, 'LRATE': 8, 'E2': 6, 'REV': 127,
         }),
    # CYBERPUNK 1: the hum of the grid. A 4-bit chip buzz (LOFI BUZZ: a spike and a ring) with a sample-and-hold crush that wanders on an 11 s LFO, a square sub an
    # octave under the key (the mains hum), through a resonant 24 dB low-pass whose cutoff steps to a new random place every 4 s (a sample-and-hold LFO: the glitch)
    # while the resonance breathes with a 10 s cycle; a FUZZ insert and saturation on top, a short room. Industrial, digital, close. A texture (alone on LOFI).
    # End B: the aggressive filter: the cutoff up and the resonance screaming, the steps twice as fast and wider, the crush and the fuzz up.
    # b28: SPECTRAL DRIFT: each random step of LFO 1 lights another set of harmonics.
    dict(engine='WAVE', idx=29, was=(3, 9), name='GRID HUM', cat='FX', text=True, bseed=11709, bamt=25,  # #170
         p={
            'ATK': 80, 'DEC': 100, 'SUS': 127, 'REL': 96, 'LRATE': 30, 'LWAVE': 4, 'L2RATE': 10, 'L2WAVE': 1, 'KTRK': 8, 'DIST': 30, 'CHOR': 24,
            'DLY': 44, 'REV': 70, 'SPRD': 30, 'FREEA': 40, 'FREEB': 40, 'FREED': 2, 'ITYPE': 4, 'IA': 40, 'IB': 100, 'IC': 100, 'IMIX': 70,
            'TRIM': 104, 'MOD1': ('LFO1', 'CUT', 10), 'MOD2': ('CYCLE', 'FRES', 10), 'MOD4': ('AT', 'CUT', 12), 'SUB LEVEL': 56, 'SUB WAVE': 2,
            'SUB OCTAVE': 1, 'CYCLE RISE': 118, 'CYCLE FALL': 118, 'LTRIG': 1, 'L2TRIG': 1, 'E1': 6, 'E2': 64, 'MOD3': ('LFO1', 'E2', 40),
            'WAVE SPECT': 11,
         },
         bend={
            'LRATE': 48, 'REV': 90, 'FREEA': 48, 'FREEB': 56, 'M1AMT': 16, 'IA': 50,
         }),
    # CYBERPUNK 2: the iron works. TRIO's ring modulation (RING + 2 x TRI): a triangle rung by a third oscillator a tritone up (inharmonic sidebands: the clang)
    # over a second triangle an octave down (the body), 14 cents apart; a BIT CRUSHER insert for the digital grit, saturation, a resonant 24 dB low-pass whose
    # cutoff steps to a random place every 5 s (the glitch) and opens slowly with the filter envelope; a long echo, a mid room. Metallic, hard, held. A texture (alone on TRIO).
    # End B: the aggressive filter: the cutoff up and the resonance high, the steps faster and wider, more saturation and crush, the echo as long as it goes.
    dict(engine='ANALOG', idx=41, was=(6, 14), name='IRON WORKS', cat='FX', text=True, bseed=37388, bamt=25,  # #171
         p={
            'ATK': 84, 'DEC': 100, 'SUS': 127, 'REL': 100, 'LRATE': 26, 'LWAVE': 4, 'KTRK': 10, 'DIST': 36, 'CHOR': 30, 'DLY': 60, 'REV': 80,
            'SPRD': 50, 'FREEA': 50, 'FREEB': 30, 'FREED': 2, 'E2ATK': 104, 'E2DEC': 100, 'E2SUS': 90, 'E2REL': 100, 'E2FLT': 16, 'ITYPE': 5,
            'IA': 30, 'IB': 70, 'IC': 110, 'IMIX': 60, 'TRIM': 90, 'MOD1': ('LFO1', 'CUT', 12), 'MOD2': ('CYCLE', 'E2', 8), 'MOD3': ('AT', 'CUT', 12),
            'CYCLE RISE': 122, 'CYCLE FALL': 122, 'LTRIG': 1, 'L2TRIG': 1, 'E1': 1, 'E2': 14, 'E8': 10,
         },
         bend={
            'LRATE': 44, 'DLY': 90, 'FREEA': 58, 'FREEB': 72, 'FREEC': 44, 'M1AMT': 24, 'IA': 50, 'E8': 12,
         }),
    # ACID library (b18): three more 303s beside SAW 303, SQUARE 303 and SCREAM 303 (research on the 303: the 303 gives the squelch,
    # an overdrive after it the loudness and grit, the player's slow ride of cutoff, env mod and decay the arc). All WAVE ACID / ACSQ: the diode ladder, the accent
    # sweep and level, the RC slide; one voice, LEGATO + glide, flat amp, short release, dry (the echo comes from the multi). End B is the knob ride; TIDE rolls each
    # from its seed (the sound audit's search: one that opens it, x1.5 .. x1.8 brighter, within 0.6 dB).
    # The London / acid techno 303 (the TD-3's DS-1-style distortion, MusicRadar's Tube Screamer): the saw a little driven into the ladder (DRV 30), RES 100, ENV MOD
    # a little past half, then a hard overdrive (DIST 62). End B: cutoff and resonance up, the drive harder.
    dict(engine='ANALOG', idx=36, name='DIRTY 303', cat='ACID', lcat='BASS', bseed=20637,  # #172
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'TRANS': -12, 'DIST': 62, 'DLY': 30, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 36, 'FREEB': 100, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 100, 'E2SUS': 0, 'E2REL': 100, 'TRIM': 96, 'E2FLT': 30,
            'E1': 7, 'E2': 0, 'E3': 0, 'E7': 30, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 46, 'FREEB': 112, 'E2FLT': 36, 'DIST': 76}),
    # The talking 303 (the cutoff and resonance ride of Phuture's Acid Tracks): RES high (112, short of the whistle), little ENV MOD (14) and a long decay (E2DEC 112),
    # the cutoff in the vowel range (CUT 44): each note says "ow", the accents "yow". A touch of drive (DRV 8). End B: the cutoff opens and the decay grows.
    dict(engine='ANALOG', idx=37, name='TALK 303', cat='ACID', lcat='BASS', bseed=41926,  # #173
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'TRANS': -12, 'DIST': 0, 'DLY': 30, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 44, 'FREEB': 112, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 112, 'E2SUS': 0, 'E2REL': 112, 'TRIM': 100, 'E2FLT': 14,
            'E1': 7, 'E2': 0, 'E3': 0, 'E7': 8, 'MOD1': ('AT', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 50, 'FREEB': 116, 'E2FLT': 17, 'E2DEC': 118}),
    # The deep 303 (dub / deep acid under the pads): the square (ACSQ), the cutoff low (CUT 26), RES 60 (round, no squelch), some ENV MOD (18) and a medium decay:
    # the body of the bass line with the 303's accent bump and slide. A touch of drive (DRV 8). End B: opens to a mild squelch.
    dict(engine='ANALOG', idx=38, name='DEEP 303', cat='ACID', lcat='BASS', bseed=46856,  # #174
         p={
            'ATK': 15, 'DEC': 110, 'SUS': 110, 'REL': 28, 'KTRK': 0, 'TRANS': -12, 'DIST': 0, 'DLY': 25, 'VOICE': 2, 'GLIDE': 61, 'GLMODE': 1,
            'FREEA': 26, 'FREEB': 60, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 104, 'E2SUS': 0, 'E2REL': 104, 'TRIM': 100, 'E2FLT': 18,
            'E1': 8, 'E2': 0, 'E3': 0, 'E7': 8, 'MOD1': ('AT', 'SAT', 14), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 30, 'FREEB': 70, 'E2FLT': 20}),
    # GROUND (b22; eng_ground.c, ground_run.c): the deep layer. Four corners of one engine. A note starts it, it runs with the transport, the kick (the part's SIDECHAIN channel and
    # note) shapes it, the band moves it. All dry but the drone (a low end wants no room), one voice, the envelope only opens and closes it. Aftertouch on TONE: press to growl.
    # (On TIDE End B is the MUSICAL roll of 'bseed', morph_music.c MM_ENG: the seeds are picked for more roll, brighter, shorter; 'bend' is what plain DUELL loads.)
    # The warehouse rumble: RUN at 0 (all tail), dark, driven, long. End B is the same room rolling: the MORPH fader goes from the rumble to the 16ths.
    dict(engine='GROUND', idx=0, name='WAREHOUSE', cat='BASS', bseed=1421, bamt=20,  # #175
         p={
            'ATK': 0, 'DEC': 100, 'SUS': 127, 'REL': 40, 'KTRK': 0, 'TRIM': 105, 'E1': 0, 'E2': 34, 'E3': 62, 'E4': 70, 'E5': 88,
            'MOD1': ('AT', 'SHP', 24), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E1': 84, 'E2': 46, 'E5': 70}),
    # Hypnotic: half rumble, half 16ths, so the roll shows through the tail; TONE open enough for a small speaker (8 to 10 % of it at 120 .. 400 Hz), the band pulls it about. End B: tighter and a little brighter.
    dict(engine='GROUND', idx=1, name='HYPNO TUNNEL', cat='BASS', bseed=1421, bamt=20,  # #176
         p={
            'ATK': 0, 'DEC': 100, 'SUS': 127, 'REL': 40, 'KTRK': 0, 'TRIM': 106, 'E1': 62, 'E2': 62, 'E3': 44, 'E4': 90, 'E5': 74,
            'MOD1': ('AT', 'SHP', 24), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E1': 100, 'E2': 76, 'E5': 50}),
    # The psy roll: RUN high, short notes; the drive high, so the sub has the harmonics a small speaker plays (about 9 % of it at 120 .. 400 Hz). End B: the growl.
    dict(engine='GROUND', idx=2, name='PSY RUNNER', cat='BASS', bseed=1639, bamt=20,  # #177
         p={
            'ATK': 0, 'DEC': 100, 'SUS': 127, 'REL': 30, 'KTRK': 0, 'TRIM': 114, 'E1': 120, 'E2': 92, 'E3': 104, 'E4': 40, 'E5': 24,
            'MOD1': ('AT', 'SHP', 24), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E2': 114, 'E3': 122, 'E5': 40}),
    # The drone under everything: the tail as long as it goes, ALIVE high (the kick and the slow drift do the moving), a little of the hall. A texture. End B: brighter and rougher.
    dict(engine='GROUND', idx=3, name='BEDROCK', cat='FX', text=True, bseed=973, bamt=20,  # #178
         p={
            'ATK': 60, 'DEC': 100, 'SUS': 127, 'REL': 96, 'KTRK': 0, 'TRIM': 104, 'REV': 20, 'E1': 0, 'E2': 52, 'E3': 40, 'E4': 118, 'E5': 127,
            'MOD1': ('AT', 'SHP', 24), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E2': 78, 'E3': 76, 'REV': 40}),
    # A warm night (ATMOS, the scene INSECTS): seven that sing, each with its own tone (4.2 to 5.4 kHz, a low one at 2.1), pulse and rests, never in step; the held note moves the whole swarm. A kick they do
    # not expect silences them. One voice (LEG). `bend`: few are left, far off, and the night's air comes up.
    dict(engine='ATMOS', idx=1, name='INSECT NIGHT', cat='FX', text=True, bseed=1537, bamt=25,  # #179
         p={
            'ATK': 100, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'CHOR': 20, 'REV': 40, 'VOICE': 'LEG', 'TWTYPE': 3, 'CUT2': 34, 'TRIM': 119, 'E1': 2, 'E2': 104, 'E3': 60, 'E4': 36, 'E5': 44,
            'E6': 90, 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0,
         },
         bend={
            'E2': 50, 'E4': 76, 'E5': 84, 'REV': 60,
         }),
    # Wind in leaves (ATMOS, the scene WIND without its whistle): a rustle that swells in gusts, faster up than down, no two alike, and single leaves that crackle close by. Nothing under 700 Hz.
    # One voice (LEG). `bend`: a storm in the crown.
    dict(engine='ATMOS', idx=2, name='LEAVES', cat='FX', text=True, bseed=57027, bamt=25,  # #180
         p={
            'ATK': 98, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'CHOR': 24, 'REV': 30, 'VOICE': 'LEG', 'TWTYPE': 3, 'FREEA': 74, 'CUT2': 41, 'TRIM': 113, 'E1': 1, 'E2': 118, 'E3': 90, 'E4': 0, 'E5': 127,
            'E6': 100, 'LTRIG': 1, 'L2TRIG': 1, 'TWIN LINK': 0,
         },
         bend={
            'E2': 110, 'E5': 127, 'REV': 50,
         }),
    # Cars that pass on a wet road at night: each one's fall ends on the held note; between them the city hums (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=4, name='NIGHT STREET', cat='FX', text=True, bseed=1611, bamt=20,  # #181
         p={
            'ATK': 80, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 34, 'VOICE': 'LEG', 'TRIM': 111, 'E1': 3, 'E2': 58, 'E3': 52, 'E4': 46, 'E5': 70, 'E6': 110, 'E7': 6, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 112, 'E5': 116, 'REV': 56,
         }),
    # A plane over the house: its echo from the ground sweeps down to the note and up again (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=5, name='FLYOVER', cat='FX', text=True, bseed=1648, bamt=20,  # #182
         p={
            'ATK': 80, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 34, 'VOICE': 'LEG', 'TRIM': 113, 'E1': 4, 'E2': 85, 'E3': 60, 'E4': 80, 'E5': 50, 'E6': 110, 'E7': 7, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E4': 110, 'E5': 127, 'REV': 70,
         }),
    # The sea in the dark: waves, each another, and the suck back over the stones (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=6, name='BLACK TIDE', cat='FX', text=True, bseed=1685, bamt=20,  # #183
         p={
            'ATK': 80, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 30, 'VOICE': 'LEG', 'TRIM': 102, 'E1': 5, 'E2': 80, 'E3': 86, 'E4': 72, 'E5': 25, 'E6': 110, 'E7': 7, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E3': 50, 'E5': 104, 'REV': 72,
         }),
    # Whales far down: calls that glide and land on the root, the fifth, the octave, with long rests (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=7, name='WHALE CALL', cat='FX', text=True, bseed=1722, bamt=20,  # #184
         p={
            'ATK': 80, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 58, 'VOICE': 'LEG', 'TRIM': 104, 'E1': 6, 'E2': 64, 'E3': 64, 'E4': 44, 'E5': 75, 'E6': 110, 'E7': 0, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 104, 'E3': 96, 'E5': 112,
         }),
    # Inside a submarine: a ping, its returns, and the hull that hums and creaks (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=8, name='SONAR ROOM', cat='FX', text=True, bseed=1759, bamt=20,  # #185
         p={
            'ATK': 80, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 40, 'VOICE': 'LEG', 'TRIM': 112, 'E1': 7, 'E2': 48, 'E3': 80, 'E4': 60, 'E5': 65, 'E6': 110, 'E7': 6, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E3': 112, 'E4': 110, 'E5': 108,
         }),
    # The space round the earth as the probes hear it: whistlers that fall onto the note over tones made of noise (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=9, name='WHISTLERS', cat='FX', text=True, bseed=1796, bamt=20,  # #186
         p={
            'ATK': 92, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 48, 'VOICE': 'LEG', 'TRIM': 116, 'E1': 8, 'E2': 48, 'E3': 85, 'E4': 72, 'E5': 70, 'E6': 110, 'E7': 6, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E2': 112, 'E4': 110, 'REV': 70,
         }),
    # Someone asleep beside you: each in-breath ends on the 2 bar line, each out-breath hums the held note; now and then a breath does not come. End B: it stops breathing, the note goes on (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=10, name='NOBODY', cat='FX', text=True, bseed=1833, bamt=20,  # #187
         p={
            'ATK': 60, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'REV': 48, 'VOICE': 'LEG', 'TRIM': 120, 'E1': 9, 'E2': 60, 'E3': 56, 'E4': 60, 'E5': 68, 'E6': 110, 'E7': 6, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E4': 24, 'E5': 127,
         }),
    # A climb that never arrives: the note stays, the light on it climbs (ATMOS). One voice (LEG).
    dict(engine='ATMOS', idx=11, name='ENDLESS', cat='FX', text=True, bseed=1870, bamt=20,  # #188
         p={
            'ATK': 92, 'SUS': 127, 'REL': 98, 'KTRK': 0, 'CHOR': 30, 'REV': 50, 'VOICE': 'LEG', 'TRIM': 117, 'E1': 10, 'E2': 100, 'E3': 80, 'E4': 72, 'E5': 64, 'E6': 110, 'E7': 6, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={
            'E3': 12, 'E4': 108, 'REV': 70,
         }),
    # ---- ten sounds after a comparison with the FM-1 firmware PEAK (work of ArchivOne, MPL-2.0): the roles this list had empty. Built from TIDE's own engines with values of their own.
    # One key is an open minor seventh: the power chord's root, fifth and octave, and in every note the second saw a minor tenth up (INT2 15), so a third never sits low. Two slow filters, a wide room.
    dict(engine='ANALOG', idx=63, name='OPEN WATER', cat='PAD', bseed=2101, bamt=25,  # #189
         p={
            'CHRD': 'POW', 'VOIC': 0, 'ATK': 84, 'DEC': 100, 'SUS': 120, 'REL': 100, 'KTRK': 16, 'CHOR': 84, 'DLY': 16, 'REV': 70, 'SPRD': 70, 'FREEA': 36, 'FREEB': 8, 'FREED': 2,
            'E2ATK': 92, 'E2DEC': 104, 'E2SUS': 80, 'E2REL': 98, 'E2FLT': 10, 'LRATE': 14, 'LWAVE': 1, 'LD_FLT': 7, 'TRIM': 91, 'E1': 0, 'E2': 12, 'E3': 60, 'E8': 15,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 54, 'E2': 24, 'REV': 92}),
    # One key is a wide ninth with no third: root, fifth and octave, a ninth over each (INT2 14), on triangles: open, it goes under any chord played above it. LFO 2 leans from one oscillator to the other.
    dict(engine='ANALOG', idx=64, name='NINTH SKY', cat='PAD', bseed=2102, bamt=25,  # #190
         p={
            'CHRD': 'POW', 'VOIC': 0, 'ATK': 92, 'DEC': 100, 'SUS': 124, 'REL': 104, 'KTRK': 24, 'CHOR': 60, 'DLY': 30, 'REV': 92, 'SPRD': 90, 'FREEA': 74, 'FREEB': 4, 'FREED': 1,
            'L2RATE': 12, 'L2WAVE': 1, 'TRIM': 87, 'E1': 2, 'E2': 8, 'E3': 60, 'E8': 14,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'E3', 14), 'MOD3': ('LFO2', 'CUT', 6), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 74, 'CHOR': 96, 'REV': 110}),
    # A pad that breathes with the beat by itself: LFO 1, a saw on every beat, holds the LEVEL 12 dB down where the kick is and lets it swell back (counted from PLAY, not from the key); LFO 2 opens the filter over four bars.
    dict(engine='ANALOG', idx=65, name='NIGHT TRAIN', cat='PAD', bseed=2103, bamt=25,  # #191
         p={
            'ATK': 60, 'DEC': 100, 'SUS': 124, 'REL': 92, 'KTRK': 20, 'CHOR': 50, 'DLY': 26, 'REV': 34, 'SPRD': 60, 'FREEA': 54, 'FREEB': 16, 'FREED': 2,
            'LWAVE': 2, 'LSYNC': 5, 'L2WAVE': 1, 'L2SYNC': 1, 'L2FLT': 20, 'TRIM': 99, 'E1': 0, 'E2': 22, 'E3': 58, 'E8': 0,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'MOD3': ('LFO1', 'AMP', 63), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 58, 'DLY': 66, 'E2': 34}),
    # A soft minor seventh on triangles in falling dust: noise over the chord whose level jumps at random (LFO 2, sample and hold), so the grit crackles and never repeats.
    dict(engine='ANALOG', idx=66, name='DUST CHORD', cat='KEYS', bseed=917, bamt=20,  # #192
         p={
            'CHRD': 'MIN7', 'VOIC': 1, 'ATK': 30, 'DEC': 100, 'SUS': 90, 'REL': 88, 'KTRK': 12, 'CHOR': 60, 'DLY': 34, 'REV': 66, 'SPRD': 50, 'FREEA': 60, 'FREEB': 18, 'FREED': 1,
            'LWAVE': 1, 'LRATE': 20, 'LD_FLT': 8, 'L2WAVE': 4, 'L2RATE': 104, 'TRIM': 93, 'E1': 2, 'E2': 18, 'E4': 60, 'E7': 20,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('LFO2', 'E4', 63), 'MOD3': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 50, 'REV': 90, 'E4': 48}),
    # A gate on one key: a suspended second, pulse and saw, LFO 1 (a square, two a beat) switching the LEVEL: silent on the beat, there between the beats; LFO 2 leaning on the filter over a bar; the echo fills the holes.
    dict(engine='ANALOG', idx=67, name='SUS GATE', cat='KEYS', bseed=2105, bamt=20,  # #193
         p={
            'CHRD': 'SUS2', 'VOIC': 1, 'ATK': 6, 'DEC': 100, 'SUS': 120, 'REL': 60, 'KTRK': 20, 'CHOR': 44, 'DLY': 58, 'REV': 40, 'SPRD': 60, 'FREEA': 46, 'FREEB': 26, 'FREED': 2,
            'LWAVE': 3, 'LSYNC': 6, 'LD_AMP': 127, 'L2WAVE': 1, 'L2SYNC': 2, 'L2FLT': 16, 'TRIM': 98, 'E1': 4, 'E2': 14, 'E3': 56, 'E5': 24, 'E8': 12,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 12), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 56, 'DLY': 88}),
    # The wrong note on purpose: a power chord whose second oscillator sits a minor ninth up (INT2 13), on squares, driven, through a filter leaning to band-pass that snaps shut, into the echo. Short: the rub, then the space.
    dict(engine='ANALOG', idx=68, name='CLASH STAB', cat='KEYS', bseed=2106, bamt=20,  # #194
         p={
            'CHRD': 'POW', 'VOIC': 0, 'ATK': 4, 'DEC': 84, 'SUS': 0, 'REL': 62, 'KTRK': 20, 'CHOR': 30, 'DLY': 92, 'REV': 74, 'SPRD': 50, 'FREEA': 36, 'FREEB': 40, 'FREEC': 30, 'FREED': 1,
            'E2ATK': 0, 'E2DEC': 62, 'E2SUS': 0, 'E2REL': 60, 'E2FLT': 26, 'TRIM': 116, 'E1': 1, 'E2': 14, 'E3': 70, 'E7': 44, 'E8': 13,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 20), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 54, 'E7': 84, 'DLY': 108}),
    # Lamps on black water: a small round bell an octave up, the table CHIME struck by a sine (warp FM, ENV 2) and softened at once, long in the echo and the room; each strike a little different (RAND).
    dict(engine='WAVE', idx=45, name='PIER LIGHTS', cat='KEYS', bseed=2107, bamt=20,  # #195
         p={
            'ATK': 0, 'DEC': 104, 'SUS': 0, 'REL': 94, 'KTRK': 30, 'CHOR': 30, 'DLY': 84, 'REV': 88, 'SPRD': 90, 'FREEA': 62, 'FREEB': 2, 'FREED': 1,
            'E2ATK': 0, 'E2DEC': 84, 'E2SUS': 0, 'E2REL': 70, 'TRIM': 126, 'E1': 12, 'E2': 44, 'E3': 10, 'E5': 2, 'E6': 6,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('ENV2', 'E3', 30), 'MOD3': ('VEL', 'E3', 16), 'MOD4': ('RAND', 'E3', 8), 'TRANS': 12, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'E3': 16, 'REV': 110, 'DLY': 100}),
    # Strings off a tape that has been played too often: two saws, no deep end and a closed top, the pitch wandering by itself (LFO 1 CHAOS) and the tape's own flutter (INSERT TAPE).
    dict(engine='ANALOG', idx=69, name='WORN TAPE', cat='PAD', bseed=2108, bamt=25,  # #196
         p={
            'ATK': 78, 'DEC': 100, 'SUS': 118, 'REL': 96, 'KTRK': 20, 'CHOR': 84, 'DLY': 14, 'REV': 74, 'SPRD': 76, 'FREEA': 46, 'FREEB': 10, 'FREED': 1,
            'LWAVE': 5, 'LRATE': 40, 'LD_PIT': 4, 'L2WAVE': 1, 'L2RATE': 12, 'L2FLT': 6, 'ITYPE': 'TAPE', 'IA': 60, 'IB': 60, 'IC': 100, 'TRIM': 104, 'E1': 0, 'E2': 26, 'E3': 64, 'E8': 0,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'FREEC': 36, 'EQLG': -4, 'EQLF': 16, 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 60, 'E2': 44, 'REV': 92}),
    # Hold a chord and it walks: LFO 1 jumps to another place of the table on every eighth (CHAOS STEP), LFO 2 leans on the filter over two bars. The colour is the rhythm, the level stays.
    dict(engine='WAVE', idx=46, name='TIDE STEPS', cat='PAD', bseed=2109, bamt=25,  # #197
         p={
            'ATK': 50, 'DEC': 100, 'SUS': 122, 'REL': 90, 'KTRK': 24, 'CHOR': 60, 'DLY': 50, 'REV': 56, 'SPRD': 70, 'FREEA': 64, 'FREEB': 14, 'FREED': 1,
            'LWAVE': 6, 'LSYNC': 6, 'LD_SHP': 60, 'L2WAVE': 1, 'L2SYNC': 2, 'L2FLT': 10, 'TRIM': 105, 'E1': 14, 'E2': 60, 'E6': 16,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 8), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 64, 'DLY': 76}),
    # The rolling line under a techno kick, for 16ths on one note: saw and pulse, driven hard, a short closed snap, the filter leaning in and out once a bar so no two bars are alike.
    dict(engine='ANALOG', idx=70, name='LOW ROLLER', cat='BASS', bseed=4153, bamt=20,  # #198
         p={
            'VOICE': 1, 'ATK': 0, 'DEC': 78, 'SUS': 56, 'REL': 34, 'KTRK': 10, 'REV': 6, 'FREEA': 30, 'FREEB': 28, 'FREED': 2, 'E2ATK': 0, 'E2DEC': 50, 'E2SUS': 0, 'E2REL': 40, 'E2FLT': 16,
            'LWAVE': 1, 'LSYNC': 3, 'LD_FLT': 8, 'TRIM': 98, 'E1': 0, 'E2': 7, 'E3': 50, 'E7': 84, 'SUB LEVEL': 42, 'SUB OCTAVE': 0,
            'MOD1': ('AT', 'CUT', 12), 'MOD2': ('VEL', 'CUT', 16), 'LTRIG': 1, 'L2TRIG': 1,
         },
         bend={'FREEA': 34, 'E7': 104}),
]
