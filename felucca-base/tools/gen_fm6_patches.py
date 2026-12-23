#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FM6 factory patches (src/eng_fm6.c) -> a C header of packed 128-byte voices.

  tools/gen_fm6_patches.py OUT.h

Felucca's own patches, made for it (no factory ROM data of any instrument): written here as readable
operator settings, packed in the generic 128-byte 6-operator voice layout (the 32-voice bank's record).
Operators are listed as OP1..OP6; the packed record starts with OP6, as the format does.
"""
import sys
from pathlib import Path


def op(r=(99, 99, 99, 99), l=(99, 99, 99, 0), ol=0, fc=1, ff=0, det=7, mode=0, kvs=0, ams=0, rs=0,
       bp=39, ld=0, rd=0, lc=0, rc=0):
    return dict(r=r, l=l, ol=ol, fc=fc, ff=ff, det=det, mode=mode, kvs=kvs, ams=ams, rs=rs, bp=bp, ld=ld, rd=rd,
                lc=lc, rc=rc)


def voice(name, alg, ops, fb=0, oks=1, pr=(99, 99, 99, 99), pl=(50, 50, 50, 50), lfs=35, lfd=0, lpmd=0, lamd=0,
          lks=1, lfw=0, lpms=3, trnsp=24):
    """the 155-byte single-voice layout (OP6 first); alg 1..32"""
    assert len(ops) == 6 and 1 <= alg <= 32 and len(name) <= 10
    v = []
    for o in reversed(ops):                        # OP6 .. OP1
        v += list(o["r"]) + list(o["l"]) + [o["bp"], o["ld"], o["rd"], o["lc"], o["rc"], o["rs"], o["ams"],
                                            o["kvs"], o["ol"], o["mode"], o["fc"], o["ff"], o["det"]]
    v += list(pr) + list(pl) + [alg - 1, fb, oks, lfs, lfd, lpmd, lamd, lks, lfw, lpms, trnsp]
    v += [ord(c) for c in name.ljust(10)]
    assert len(v) == 155
    return v


def pack(v):
    """155 -> the 128-byte record (the C side: eng_fm6.c fm6_pack)"""
    b = []
    for k in range(6):
        o = v[k * 21:k * 21 + 21]
        b += o[0:11]
        b += [(o[11] & 3) | (o[12] & 3) << 2, (o[13] & 7) | (o[20] & 15) << 3, (o[14] & 3) | (o[15] & 7) << 2,
              o[16], (o[17] & 1) | (o[18] & 31) << 1, o[19]]
    b += v[126:135]
    b += [(v[135] & 7) | (v[136] & 1) << 3]
    b += v[137:141]
    b += [(v[141] & 1) | (v[142] & 7) << 1 | (v[143] & 7) << 4, v[144]]
    b += v[145:155]
    assert len(b) == 128 and all(0 <= x < 128 for x in b)
    return b


INIT = voice("INIT VOICE", 1, [op(ol=99)] + [op() for _ in range(5)], lpms=3)

# OP1..OP6. Algorithm 5 = three pairs (1<-2, 3<-4, 5<-6 with the feedback), 32 = six carriers.
PATCHES = [
    ("TINE EP", voice("TINE EP", 5, [
        op(r=(96, 25, 25, 67), l=(99, 96, 92, 0), ol=98, kvs=2, rs=3),
        op(r=(95, 50, 35, 78), l=(99, 75, 0, 0), ol=58, kvs=7, rs=3),
        op(r=(95, 20, 20, 50), l=(99, 97, 92, 0), ol=90, kvs=2, det=8, rs=2),
        op(r=(97, 62, 40, 60), l=(99, 60, 0, 0), ol=68, fc=14, kvs=6, rs=3),
        op(r=(95, 30, 20, 60), l=(99, 95, 90, 0), ol=78, det=6, kvs=1),
        op(r=(95, 40, 30, 60), l=(99, 80, 0, 0), ol=52, kvs=3)],
        fb=3, lfs=34, lfd=33, lfw=4, lpms=2)),
    ("BELL", voice("GLASS BELL", 5, [
        op(r=(99, 40, 25, 35), l=(99, 80, 0, 0), ol=96, kvs=1),
        op(r=(99, 35, 25, 35), l=(99, 70, 0, 0), ol=78, fc=3, ff=50, kvs=3),
        op(r=(99, 45, 30, 40), l=(99, 70, 0, 0), ol=84, fc=2, ff=38, det=9, kvs=1),
        op(r=(99, 50, 30, 40), l=(99, 60, 0, 0), ol=70, fc=5, kvs=3),
        op(r=(99, 60, 40, 45), l=(99, 50, 0, 0), ol=78, fc=5, ff=40, det=5),
        op(r=(99, 60, 40, 45), l=(99, 50, 0, 0), ol=60)],
        fb=0, lpms=0)),
    ("FM BASS", voice("ROUND BASS", 5, [
        op(r=(99, 40, 30, 75), l=(99, 96, 92, 0), ol=99, kvs=2),
        op(r=(99, 60, 40, 75), l=(99, 72, 55, 0), ol=80, kvs=5),
        op(r=(99, 55, 40, 75), l=(99, 92, 88, 0), ol=80, det=8, kvs=1),
        op(r=(99, 72, 50, 75), l=(99, 65, 40, 0), ol=78, fc=2, kvs=6),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
    ("BRASS", voice("BRASS SECT", 5, [
        op(r=(65, 50, 40, 60), l=(99, 92, 90, 0), ol=98, kvs=1),
        op(r=(55, 50, 40, 60), l=(99, 88, 85, 0), ol=80, kvs=3),
        op(r=(62, 50, 40, 60), l=(99, 92, 90, 0), ol=92, det=9, kvs=1),
        op(r=(50, 50, 40, 60), l=(99, 88, 85, 0), ol=78, kvs=3),
        op(r=(62, 50, 40, 60), l=(99, 92, 90, 0), ol=88, det=5, kvs=1),
        op(r=(52, 50, 40, 60), l=(99, 85, 82, 0), ol=72, kvs=2)],
        fb=5, pr=(80, 60, 99, 60), pl=(46, 50, 50, 50), lfs=33, lfd=50, lpmd=6, lfw=4, lpms=3)),
    ("PAD", voice("SOFT PAD", 5, [
        op(r=(40, 30, 40, 40), l=(99, 95, 90, 0), ol=92, det=5),
        op(r=(35, 30, 40, 40), l=(85, 90, 80, 0), ol=60, kvs=1),
        op(r=(40, 30, 40, 40), l=(99, 95, 90, 0), ol=92, det=10),
        op(r=(30, 25, 40, 40), l=(80, 90, 85, 0), ol=55, fc=2, kvs=1),
        op(r=(38, 30, 40, 40), l=(99, 95, 90, 0), ol=80, fc=2),
        op(r=(35, 30, 40, 40), l=(85, 90, 85, 0), ol=50)],
        fb=2, lfs=30, lfd=60, lpmd=4, lfw=4, lpms=2)),
    ("MARIMBA", voice("WOOD BARS", 5, [
        op(r=(99, 52, 40, 55), l=(99, 0, 0, 0), ol=99, kvs=2, rs=2),
        op(r=(99, 75, 50, 60), l=(99, 0, 0, 0), ol=70, fc=4, kvs=5, rs=3),
        op(r=(99, 70, 50, 60), l=(99, 0, 0, 0), ol=72, fc=4, kvs=3, rs=3),
        op(r=(99, 80, 50, 60), l=(99, 0, 0, 0), ol=45, kvs=3, rs=3),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
    ("ORGAN", voice("DRAWBARS", 32, [
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=90),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=84, fc=0),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=86, fc=2),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=76, fc=3),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=78, fc=4),
        op(r=(99, 99, 99, 85), l=(99, 99, 99, 0), ol=72, fc=1, ff=50)],
        fb=0, lfs=60, lpmd=3, lfw=4, lpms=3)),
    ("PLUCK", voice("NYLON PICK", 5, [
        op(r=(99, 45, 30, 60), l=(99, 60, 0, 0), ol=98, kvs=2, rs=2),
        op(r=(99, 70, 40, 60), l=(99, 40, 0, 0), ol=76, fc=3, kvs=4, rs=2),
        op(r=(99, 60, 40, 60), l=(99, 30, 0, 0), ol=74, fc=2, det=8, kvs=2, rs=2),
        op(r=(99, 75, 40, 60), l=(99, 30, 0, 0), ol=68, kvs=3, rs=2),
        op(ol=0),
        op(ol=0)],
        fb=0, lpms=0)),
]


# DUELL 0.2.17: factory patches AFTER the bank slots (SLOT 41 and up, "F9", "F10": eng_fm6.c FM6_XFACTORY). They go behind B32 so the stored
# SLOT values of F1..F8, OWN (8) and B1..B32 (9..40) keep their meaning. TUBE BELLS is our own (a tubular bell by FM: Chowning's 1973
# bell, carrier : modulator = 1 : 1.4 = 5 : 7, the index and the amplitude both falling); FM BASS 2 is a voice of the CC0 collection
# of aquanodemusic (Aquanode Soundscapes, CC0 1.0 Universal, https://github.com/aquanodemusic/aquanode-soundscapes), imported from its
# DX7 voice file (Aquanode Aquazone Dexed Presets, voice 12) as the packed 128-byte record; changed: the name bytes, the level 3 of the two carriers and OKS on (below).
FM_BASS_2 = [99, 99, 32, 99, 99, 99, 0, 0, 0, 0, 0, 3, 3, 28, 73, 0, 0, 99, 99, 46, 73, 99, 94, 99, 0, 41, 0, 0, 0, 58, 24, 0, 2, 0,
             99, 99, 68, 99, 99, 99, 51, 0, 34, 0, 0, 0, 57, 24, 0, 0, 0, 99, 99, 27, 99, 99, 97, 0, 0, 0, 0, 0, 0, 57, 4, 99, 0, 0,
             99, 99, 31, 30, 99, 99, 0, 0, 0, 0, 0, 0, 9, 4, 72, 0, 0, 99, 39, 17, 43, 99, 99, 0, 0, 0, 0, 0, 0, 2, 4, 90, 0, 0,
             99, 67, 95, 60, 50, 50, 50, 50, 21, 7, 30, 0, 0, 0, 56, 26, 68, 88, 32, 66, 97, 115, 115, 32, 49, 32]
assert len(FM_BASS_2) == 128
FM_BASS_2[111] |= 8   # OKS on (byte 111 bit 3; the CC0 voice has it off): the factory bass keeps its attack, now that FM6 honours OKS off (fm6_core.c fm6_note_init)
FM_BASS_2[118:128] = [ord(c) for c in "FM BASS 2 "]
# the two carriers (OP1, OP3) of the voice fall to nothing under a held key (level 3 = 0: a plucked bass); a factory BASS holds its note, so
# their level 3 is raised (OP1 90, OP3 85) and the strike's bright decay is the voice's own
FM_BASS_2[91] = 95
FM_BASS_2[57] = 96
EXTRA = [
    ("FM BASS 2", FM_BASS_2),
    ("TUBE BELLS", pack(voice("TUBE BELL", 5, [
        op(r=(99, 28, 24, 44), l=(99, 88, 0, 0), ol=98, kvs=2, rs=2),
        op(r=(99, 40, 28, 46), l=(99, 72, 0, 0), ol=78, fc=1, ff=40, kvs=4, rs=2),
        op(r=(99, 38, 26, 46), l=(99, 80, 0, 0), ol=74, fc=2, ff=76, kvs=2, rs=3),
        op(r=(99, 48, 30, 46), l=(99, 60, 0, 0), ol=62, fc=1, ff=40, kvs=4, rs=3),
        op(r=(99, 50, 32, 46), l=(99, 70, 0, 0), ol=62, fc=5, ff=40, kvs=1, rs=3),
        op(r=(99, 60, 40, 48), l=(99, 50, 0, 0), ol=50, fc=1, ff=40, kvs=3, rs=3)], fb=2, lpms=0))),
    # FRETLESS (F11, our own): a warm, sine-like bass for the 'mwah'. Pair 1: a sine carrier at 1:1 with a sine modulator at 1:1 whose level
    # opens slowly after the pluck (attack rate 52: the index swells over ~0.2 s, the vowel-like 'mwah') and settles low; pair 2: a quiet
    # carrier an octave down (ratio 0.5) with a soft 1:1 modulator for the round body; a little feedback on the pair-1 modulator side.
    ("FRETLESS", pack(voice("FRETLESS", 5, [
        op(r=(56, 40, 30, 55), l=(99, 94, 88, 0), ol=99, kvs=1),
        op(r=(52, 35, 30, 50), l=(86, 80, 76, 0), ol=78, kvs=3, det=8),
        op(r=(56, 40, 30, 55), l=(99, 94, 88, 0), ol=58, fc=0, kvs=1),
        op(r=(55, 35, 30, 50), l=(80, 70, 64, 0), ol=36, kvs=3),
        op(ol=0),
        op(ol=0)], fb=0, lpms=0))),
]


# b13 (2026-11-14): ready-made voices imported as their packed 128-byte records (a DX7 32-voice bank file holds 32 of them, this
# record byte for byte). Changed in each: the name bytes (TIDE's name), OKS on (byte 111 bit 3, as FM BASS 2:
# every note starts its operators in phase, so a strike sounds the same each time) and the bytes in `sets` (said at each voice: the carriers'
# output level, as the source voices sit ~10 dB under the factory set). Credits: NOTICE.md, SOUND_RECIPES.md.
def imported(b, name, sets=None):
    b = list(b)
    assert len(b) == 128 and all(0 <= x < 128 for x in b) and len(name) <= 10
    b[111] |= 8
    b[118:128] = [ord(c) for c in name.ljust(10)]
    for i, x in (sets or {}).items():
        b[i] = x
    return b


# F12 HOUSE PIANO: YM2612-Dexed-Presets (Nick Culbertson, MIT, https://github.com/NickCulbertson/YM2612-Dexed-Presets), bank
# YM2612_ROM2_KEYS_BELLS voice 17 "Keys_17": algorithm 1 with OP1 / OP2 off (a four-operator stack OP6 > OP5 > OP4 > OP3), feedback 7: a struck, bright FM piano that
# falls away under a held key: the house piano stab. Changed: its one sounding carrier OP3 output level 87 -> 99 (byte 65)
# and its levels 2 / 3 84 / 0 -> 95 / 90 (bytes 56, 57): the strike's body holds under the key, ~7 dB under the strike (a factory KEYS
# sustains; the modulators still fall, so it darkens); OP3's release rate 99 -> 70 (byte 54): a short, smooth release, so a low note
# ends at silence when the voice is culled (tests/cull_test.c: the tail under -54 dBFS).
HOUSE_PIANO = imported([
    99, 60, 0, 99, 99, 84, 84, 0, 0, 0, 0, 0, 40, 0, 68, 0, 0, 99, 48, 19, 99, 99, 84, 0, 0, 0, 0, 0, 0, 48, 0, 60, 20, 0, 99, 36, 19, 99,
    99, 84, 0, 0, 0, 0, 0, 0, 42, 0, 85, 0, 0, 99, 36, 16, 99, 99, 84, 0, 0, 0, 0, 0, 0, 42, 0, 87, 0, 0, 99, 99, 99, 99, 99, 99, 99, 0, 39,
    0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 99, 99, 99, 0, 39, 0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 50, 50, 50, 50, 0, 7, 0, 0, 0, 0,
    4, 24, 75, 101, 121, 115, 95, 49, 55, 32, 32, 32], "HSE PIANO", {65: 99, 56: 95, 57: 90, 54: 70})
# F13 BRASS STAB (b13 PR 2): the same collection (MIT), bank YM2612_ROM1_BASS_BRASS voice 24 "Brass_14": algorithm 22, four operators
# (OP1 / OP2 off), feedback 7: a short brass stab that holds (15 ms strike, 16 partials within 30 dB). Changed: the name and OKS only.
BRASS_STAB = imported([
    60, 99, 0, 99, 99, 99, 99, 0, 0, 0, 0, 0, 48, 0, 40, 4, 0, 57, 99, 0, 60, 99, 99, 99, 0, 0, 0, 0, 0, 48, 0, 68, 2, 0, 57, 33, 0, 60,
    99, 93, 93, 0, 0, 0, 0, 0, 50, 0, 81, 2, 0, 71, 99, 0, 65, 99, 99, 99, 0, 0, 0, 0, 0, 50, 0, 98, 2, 0, 99, 99, 99, 99, 99, 99, 99, 0,
    39, 0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 99, 99, 99, 0, 39, 0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 50, 50, 50, 50, 7, 7, 0, 0,
    0, 0, 4, 24, 66, 114, 97, 115, 115, 95, 49, 52, 32, 32], "BRASS STAB")
# F14 FM STRINGS (b13 PR 2): the same collection (MIT), bank YM2612_ROM4_SYNTH voice 4 "Synth_04": algorithm 5, two pairs (OP1 / OP2 off), a
# ~0.35 s swell to a held, saw-like body. Changed: the name, OKS, the two carriers OP3 and OP5 output level 78 -> 90 (bytes 65, 31) and
# release rate 87 / 76 -> 45 (bytes 54, 20): a smooth release, so a culled note ends at silence (tests/cull_test.c).
FM_STRINGS = imported([
    71, 30, 19, 0, 99, 93, 0, 0, 0, 0, 0, 0, 42, 0, 81, 2, 0, 74, 0, 0, 76, 99, 99, 99, 0, 0, 0, 0, 0, 74, 0, 78, 4, 0, 71, 30, 19, 0,
    99, 93, 0, 0, 0, 0, 0, 0, 74, 0, 87, 0, 0, 74, 0, 0, 87, 99, 99, 99, 0, 0, 0, 0, 0, 42, 0, 78, 0, 0, 99, 99, 99, 99, 99, 99, 99, 0,
    39, 0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 99, 99, 99, 0, 39, 0, 0, 0, 56, 0, 0, 2, 0, 99, 99, 99, 99, 50, 50, 50, 50, 4, 7, 0, 0,
    0, 0, 4, 24, 83, 121, 110, 116, 104, 95, 48, 52, 32, 32], "FM STRINGS", {65: 90, 31: 90, 54: 45, 20: 45})
EXTRA += [("HOUSE PIANO", HOUSE_PIANO), ("BRASS STAB", BRASS_STAB), ("FM STRINGS", FM_STRINGS)]
# b23 (F15 F16 F17, our own): FIRST LIGHT, FELT PIANO, REED PIANO.
# FIRST LGHT: pairs 1 and 2 (1 : 1 and an octave up 2 : 2, a few cents apart) are the body: slow attacks, held; pair 3 (4 : 14: partials 4, 10, 18) the glass in front: struck, gone in a second, velocity its level.
# FELT: pairs 1 and 2 two strings of one note (the second quieter and slightly sharp: a slow, shallow beat), low index, the modulators gone first; pair 3 a short thump an octave down. Attack rates in the 70s: no hammer.
# REED EP: pair 1 a 1 : 1 with a falling index (saw-like: the reed close to its pickup), pair 2 1 : 2 (the odd partials, the bark), pair 3 a short knock at the third partial; velocity mostly on the modulators.
EXTRA += [
    ("FIRST LIGHT", pack(voice("FIRST LGHT", 5, [
        op(r=(42, 30, 40, 40), l=(99, 95, 92, 0), ol=99, det=6, kvs=1),
        op(r=(36, 25, 40, 40), l=(94, 90, 86, 0), ol=85, kvs=1),
        op(r=(40, 30, 40, 40), l=(99, 95, 92, 0), ol=91, fc=2, det=9, kvs=1),
        op(r=(32, 25, 40, 40), l=(92, 90, 86, 0), ol=79, fc=2, kvs=1),
        op(r=(97, 36, 26, 42), l=(99, 72, 0, 0), ol=90, fc=4, kvs=4),
        op(r=(97, 44, 34, 45), l=(99, 60, 0, 0), ol=68, fc=14, kvs=3)], fb=0, lpms=0))),
    ("FELT PIANO", pack(voice("FELT", 5, [
        op(r=(70, 27, 21, 36), l=(99, 88, 0, 0), ol=99, kvs=3, rs=2),
        op(r=(74, 36, 22, 40), l=(99, 84, 0, 0), ol=77, kvs=2, rs=2),
        op(r=(66, 26, 20, 35), l=(99, 88, 0, 0), ol=78, det=8, kvs=2, rs=2),
        op(r=(74, 38, 24, 40), l=(99, 76, 0, 0), ol=74, fc=3, kvs=3, rs=2),
        op(r=(84, 60, 45, 60), l=(99, 0, 0, 0), ol=87, fc=0, kvs=2),
        op(r=(90, 60, 45, 60), l=(99, 40, 0, 0), ol=72, ff=37, kvs=2)], fb=5, lpms=0))),
    ("REED PIANO", pack(voice("REED EP", 5, [
        op(r=(97, 29, 24, 64), l=(99, 88, 0, 0), ol=98, kvs=2, rs=3),
        op(r=(97, 42, 28, 60), l=(99, 84, 0, 0), ol=86, kvs=4, rs=3),
        op(r=(97, 34, 26, 64), l=(99, 84, 0, 0), ol=86, det=8, kvs=3, rs=3),
        op(r=(97, 46, 30, 60), l=(99, 80, 0, 0), ol=86, fc=2, kvs=5, rs=3),
        op(r=(98, 60, 40, 66), l=(99, 50, 0, 0), ol=70, fc=3, kvs=5, rs=3),
        op(r=(98, 66, 40, 66), l=(99, 40, 0, 0), ol=74, fc=1, kvs=5, rs=3)], fb=3, lpms=0))),
]


def c_rows(b):
    return ",\n".join("     " + ", ".join(f"{x:3d}" for x in b[i:i + 16]) for i in range(0, len(b), 16))


def main(path):
    L = ["/* generated by tools/gen_fm6_patches.py: FM6's own factory patches, packed (128 bytes) */",
         "#pragma once", "#include <stdint.h>", f"#define FM6_NFACTORY {len(PATCHES)}",
         "static const uint8_t FM6_INIT[128] = {", c_rows(pack(INIT)), "};",
         f"static const uint8_t FM6_FACTORY[{len(PATCHES)}][128] = {{"]
    for name, v in PATCHES:
        L += [f"    {{/* {name} */", c_rows(pack(v)) + "},"]
    L += ["};", f"#define FM6_NXF {len(EXTRA)}   /* DUELL 0.2.17: the factory patches behind the bank slots (SLOT 41 and up) */",
          f"static const uint8_t FM6_XFACTORY[FM6_NXF][128] = {{"]
    for name, b in EXTRA:
        assert len(b) == 128 and all(0 <= x < 128 for x in b)
        L += [f"    {{/* {name} */", c_rows(b) + "},"]
    L += ["};"]
    Path(path).write_text("\n".join(L) + "\n")
    print(f"fm6 patches: {len(PATCHES)} -> {path}")


def js():
    """the same patches as the web editor's mock device holds them (web/editor/fm6voice.js FM6 INIT_PK)"""
    a = lambda b: "[" + ",".join(str(x) for x in b) + "]"
    print("  const INIT_PK = " + a(pack(INIT)) + ";")
    print("  const FACTORY_PK = [")
    for name, v in PATCHES:
        print("    " + a(pack(v)) + ",   /* " + name + " */")
    print("  ];")


if __name__ == "__main__":
    js() if sys.argv[1] == "--js" else main(sys.argv[1])
