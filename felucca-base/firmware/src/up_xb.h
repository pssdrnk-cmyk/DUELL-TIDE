/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* DUELL: the EXTENSION SLOTS' stored defaults and the type of one hand-set B value (docs/design/EXTENSION_BLOCK_PLAN.md, EDITABLE_B_DESIGN.md).
 * Included by core.h after ext.h (NX); morph.c, project.c and upreset.c use it.
 *
 * Wide id: one byte for every stored value. 0..126 the parameter ids, 127 RESERVED (the motion escape, core.h MOTION_ESC),
 * 128..255 the extension slots (ext.h XWID(k): slot k = 128 + k; 128 + NX .. 255 are slots a newer firmware may have).
 * Values are stored as value + 64, a byte (-64 .. +127). The patch records, the multis and the project hold the slots densely, XORed with or
 * next to these defaults (upreset.c, multi.c, project.c): a record that does not name a slot means its default. tools/multi_upgrade.py reads
 * XB_DEFS from this file by its text. */
#ifndef DUELL_UP_XB_H
#define DUELL_UP_XB_H

typedef struct { uint8_t wid; int16_t val; } xb_edit_t;     /* one hand-set B value: wide id, absolute value (-64 .. +127) */
#define XB_MAX 32                                           /* hand-set B edits at most */

/* the stored default of slot k (value + 64): what a record or multi that does not name the slot means. Job B: keep this equal to the
 * descriptors' defaults of the slots (TWIN LINK is ON and SUB OCTAVE is -1 = stored 1 by EXTENSION_BLOCK_PLAN 2A; CYCLE RISE / FALL are
 * "open" there; job B picked ENV 2's: RISE 10, FALL 70, stored 74 and 134; the store only needs the table to be the same on the way in and out) */
#define XB_DEFS {64u, 65u, 64u, 64u, 64u, 64u, 64u, 65u, 64u, 64u, 64u, 74u, 134u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 191u, 191u, 64u, 64u}   /* (X15..X24 depths 0, X25 / X26 the LFO LEVELs 127 = stored 191, X27 STRUM 0 (OFF) = stored 64) */
_Static_assert(NX == 29, "up_xb.h: XB_DEFS lists the 29 slots");
static uint8_t xb_def(uint32_t k) { static const uint8_t D[NX] = XB_DEFS; return D[k]; }   /* slot k's default, value + 64 */
#endif /* DUELL_UP_XB_H */
