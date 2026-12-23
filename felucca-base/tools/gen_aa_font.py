#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Pre-rasterise TTF fonts into anti-aliased 4-bit alpha glyph tables for the UI (run by
tools/build.py generate() with --preset inter-tight).

  gen_aa_font.py OUT.h --preset standin|inter-tight [--tracking EM] [--gamma G] [--kern-min N]
  gen_aa_font.py OUT.h --face NAME=FONT[#index]:PX:FIRST-LAST[+0xNN,...] ...   (explicit faces)

Faces of the presets (S labels, M values/headers, L big numerals / titles):
  standin     an installed Inter (~/Library/Fonts/Inter.ttc, else Inter in fonts/ next to tools/) with
              -2.5 % tracking: a stand-in for Inter Tight, for previews only.
  inter-tight assets/fonts/InterTight[wght].ttf (SIL OFL 1.1, Google Fonts) at weights 400 / 500 / 600.
  barlow      DUELL 1.1 consolidated set (HANDOFF_V2 item 113; the role map is firmware/src/ui_tokens.h): S SemiBold 15, M Medium 15, L Bold 23,
              T Bold 15 capitals, D SemiBold 12 digits, N Bold 31 figures, X Bold 38, B Bold 64, P Bold 20 capitals (names). Every face PLAIN
              (no kerning, no OpenType features: as the design pictures set text). The layout engine still changes the output: without
              libraqm Pillow falls back to its basic layout (a warning) and the faces S M L T N X B come out different from the accepted
              build/gen/ui_fonts.h. Pillow's own Raqm needs libfribidi at run time; on a Mac with Homebrew's fribidi run the generator with
              DYLD_LIBRARY_PATH=/opt/homebrew/lib (then the output is byte for byte the accepted one).

Output (a C header; the glyph / font types live in the renderer, firmware/src/gfx.c):
  AF_<N>_DATA   4-bit alpha, trimmed to the ink box, rows back to back, each glyph a byte-aligned bit stream
                (MSB first) of canonical Huffman codes (AF_<N>_HC); a symbol is a value and a repeat count:
                a run of 1..16 zeros or 15s, or one value 1..14 (huff_pack; about 28 % less than 2 px per byte)
  AF_<N>_HC     the code: the number of codes of each length 1..15, then the symbols in code order
                ((count - 1) << 4 | value)
  AF_<N>_G      aag_t {off, shape} per glyph and phase (shape packs bx, width and vertical phase deltas;
                PHASES of S M, PHASES_L of L:
                the glyph drawn at a pen of +0, +1/phases .. px, next to each other), ASCII 32..126, then the
                extras (Latin-1 by their code; the ellipsis U+2026 as code 0x85, as in Windows-1252)
  AF_<N>_KERN / _KD  kerning pairs (key = a<<8|b, sorted) and their deltas in 1/16 px (GPOS of the weight)
  AF_<N>_METRICS shared advance (1/16 px), y bearing and height, once per character
  AF_<N>        aafont_t (includes phase count, bitmap code and shared metrics)
Prints the byte cost of every face.
"""
import argparse
import heapq
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import aa_raster as ar  # noqa: E402

FONTS = Path(__file__).resolve().parents[1] / "fonts"
LOCAL_INTER = os.path.expanduser("~/Library/Fonts/Inter.ttc")   # 4.001: 0 Regular, 10 Medium, 12 SemiBold
EXTRAS = [0xA9, 0xB0, 0xB7, 0xC4, 0xD6, 0xDC, 0xE4, 0xF6, 0xFC, 0x2026]  # (c) deg . A: O: U: a: o: u: (Latin-1), ...
CODE = {0x2026: 0x85}                  # characters outside Latin-1 -> their one-byte code in the firmware
PHASES, PHASES_L = 4, 2                # horizontal phases per glyph (aa_raster.raster_font): S M, L
PHASES_TXT = 2                         # barlow S M T (b10 font lever, owner 2026-11-12): 2 pen positions (1/2 px) instead of 4: -14.7 KB of flash, no visible change at 1x
# Keep the frequently drawn S labels and tiny D digits as nibbles. The other
# faces use the existing lossless decoder; glyph pixels and metrics stay exact.
HOME_PX = int(os.environ.get("HOME_PX", "28"))   # face Y: 20 px capitals; the widest factory name (HYPNO TUNNEL) and its engine fit one line
PLAIN = []             # (filled by main(): every face of the barlow preset is PLAIN: as the design pictures set text, no kerning, no OpenType features)
HUFF = [("S", "M", "L", "T", "D", "N", "X", "B", "P", "Y")]
CODES = {}             # each Huffman face's code (emit), for face_code
# L draws only "FELUCCA", the UPDATE MODE countdown digit, the calibration's control names (panel.c
# B_NAME / E_NAME) (until DUELL 0.2.2 also MENU > LARGE's card values and page titles: some glyphs of the set below were only for those, a later size trim): a sparse face of those glyphs, the
# space as its range and the rest as extras
# (ui_test.c checks that every L string is covered)
L_CHARS = " #+-./0123456789<=>ABCDEFGHIJKLMNOPQRSTUVWXYZ:?!&'(),"   # (DUELL 0.2.11: "<", "=", ">" for the GUIDE's MORPH A<>B and REC = HOLD)


def preset(name):
    if name == "barlow":                       # DUELL 1.1 CONSOLIDATED face set (item 113; owner's floor rule: no text under the size of the engine name, Medium 15).
        d = FONTS.parent / "assets" / "fonts"  # All faces PLAIN (no kerning, no OpenType features: as the design pictures set text; also what makes them reproducible without Raqm).
        sb, md, bd = (str(d / f"BarlowSemiCondensed-{w}.ttf") for w in ("SemiBold", "Medium", "Bold"))
        dig = [ord(c) for c in "0123456789"]
        return [("S", sb, 15, (32, 126), [0xFC, 0x2026], 0.0, PHASES_TXT),      # S: SemiBold 15, small text of every kind: capsule letters / numbers, footer, labels, hints, notes, legends, list rows (was S 12 and F 15)
                ("M", md, 15, (32, 126), [0x2026], 0.0, PHASES_TXT),            # M: Medium 15: engine name, units, patch numbers, menu rows (the design's M 15 / M 16 / M 18 roles)
                ("L", bd, 23, (32, 126), [], 0.0, PHASES_L),                # L: Bold 23: values and big headings (the design's S 20 / S 23 values, the guide's headings, the splash word)
                ("T", bd, 15, (32, 90), [], 0.0, PHASES_TXT),                   # T: Bold 15, capitals: the header's page title (a lower case letter shows as its capital: gfx.c glyph)
                ("D", sb, 12, (32, 32), dig, 0.0, PHASES),                  # D: SemiBold 12 digits only: the number inside a numbered dot (knob marks 1 .. 4; a 15 px digit does not fit the 11 px dot)
                ("N", bd, 31, (32, 32), [ord(c) for c in "0123456789.-+%"], 0.0, PHASES_L),   # N: Bold 31 figures only: the design's big values (ENGINE page, FINAL_V1_02); text values use L
                ("X", bd, 38, (32, 32), [ord(c) for c in "AB0123456789"], 0.0, PHASES_L),     # X: Bold 38: HOME's big MORPH value (A, B and figures)
                ("B", bd, 64, (32, 32), [ord(c) for c in "+-0123"], 0.0, PHASES_L),           # B: Bold 64: the OCTAVE page's big figure
                ("P", bd, 20, (32, 32), [ord(c) for c in "+-/0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"], 0.0, PHASES_L),   # P: Bold 20, capitals, figures, + - / and the space (owner, 2026-10-29): the TOOLS page's names and the big names of the PERFORM and QUICK SEQ boxes (role AF_NAME, firmware/src/ui_tokens.h); last in the list, so the faces before it come out byte for byte as before
                ("Y", bd, HOME_PX, (32, 32), [ord(c) for c in "&'-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"], 0.0, PHASES_L)]   # Y: Bold, capitals and figures: the sound's name on HOME (firmware/src/ui_home.c, TIDE_HOME 1 / 2; dropped by the compiler where no page draws it)
    if name == "inter-tight":
        v = str(FONTS.parent / "assets" / "fonts" / "InterTight[wght].ttf")   # SIL OFL 1.1, Google Fonts
        return [("S", v + "@400", 12, (32, 126), EXTRAS, 0.0, PHASES),
                ("M", v + "@500", 15, (32, 126), EXTRAS, 0.0, PHASES),
                ("L", v + "@600", 28, (32, 32), [ord(c) for c in L_CHARS[1:]], 0.0, PHASES_L)]
    if name == "standin":
        if os.path.exists(LOCAL_INTER):
            reg, med, semi = LOCAL_INTER + "#0", LOCAL_INTER + "#10", LOCAL_INTER + "#12"
        else:                                  # the repo's Inter 3.019 (only Regular + Light)
            reg = med = semi = str(FONTS / "Inter-Regular.ttf")
        t = -0.025                             # Inter Tight is Inter with tighter spacing
        return [("S", reg, 12, (32, 126), EXTRAS, t, PHASES), ("M", med, 15, (32, 126), EXTRAS, t, PHASES),
                ("L", semi, 28, (32, 32), [ord(c) for c in L_CHARS[1:]], t, PHASES_L)]
    raise SystemExit(f"unknown preset {name}")


def parse_face(s):
    name, _, rest = s.partition("=")
    font, px, rng = rest.rsplit(":", 2)
    extras = []
    if "+" in rng:
        rng, ex = rng.split("+", 1)
        extras = [int(x, 0) for x in ex.split(",") if x]
    a, b = rng.split("-")
    return (name, font, int(px), (int(a), int(b)), extras, None, PHASES)


HC_MAXLEN = 15


def huff_symbols(v):
    """a glyph's alpha values -> symbols (count - 1) << 4 | value: runs of 1..16 zeros or 15s, single others"""
    out, i = [], 0
    while i < len(v):
        j = i + 1
        if v[i] in (0, 15):
            while j < len(v) and v[j] == v[i] and j - i < 16:
                j += 1
        out.append((j - i - 1) << 4 | v[i])
        i = j
    return out


def huff_lengths(count):
    """symbol -> code length (Huffman), at most HC_MAXLEN"""
    heap = [(c, k, (s,)) for k, (s, c) in enumerate(sorted(count.items()))]
    heapq.heapify(heap)
    length = {s: 0 for s in count}
    if len(heap) == 1:
        return {s: 1 for s in count}
    k = len(heap)
    while len(heap) > 1:
        a, b = heapq.heappop(heap), heapq.heappop(heap)
        for s in a[2] + b[2]:
            length[s] += 1
        k += 1
        heapq.heappush(heap, (a[0] + b[0], k, a[2] + b[2]))
    assert max(length.values()) <= HC_MAXLEN, "code too long: limit the lengths"
    return length


def huff_pack(glyph_values):
    """[alpha values per glyph] -> (hc table bytes, [bytes per glyph]): canonical Huffman, MSB first"""
    syms = [huff_symbols(v) for v in glyph_values]
    count = {}
    for g in syms:
        for s in g:
            count[s] = count.get(s, 0) + 1
    length = huff_lengths(count)
    order = sorted(count, key=lambda s: (length[s], s))
    code, c, prev = {}, 0, length[order[0]]
    for s in order:                                    # canonical: by length, then symbol
        c <<= length[s] - prev
        prev = length[s]
        code[s] = c
        c += 1
    hc = [sum(1 for s in order if length[s] == n) for n in range(1, HC_MAXLEN + 1)] + order
    out = []
    for g in syms:
        acc, nb, b = 0, 0, bytearray()
        for s in g:
            acc, nb = (acc << length[s]) | code[s], nb + length[s]
            while nb >= 8:
                nb -= 8
                b.append((acc >> nb) & 255)
        if nb:
            b.append((acc << (8 - nb)) & 255)
        out.append(bytes(b))
    return hc, out


def huff_pack_with(hc, glyph_values):
    """[alpha values per glyph] -> [bytes per glyph] in an existing code hc (another face's AF_<N>_HC; the keycaps,
    tools/gen_aa_keycaps.py): each run of zeros or 15s split into the code's run symbols at the fewest bits; a value
    the code has no symbol for is an error"""
    order, ln = hc[HC_MAXLEN:], []
    for n in range(1, HC_MAXLEN + 1):
        ln += [n] * hc[n - 1]
    length, code, c, prev = dict(zip(order, ln)), {}, 0, ln[0]
    for s in order:                                    # canonical, as huff_pack
        c <<= length[s] - prev
        prev = length[s]
        code[s] = c
        c += 1
    out = []
    for v in glyph_values:
        syms, i = [], 0
        while i < len(v):
            j = i + 1
            if v[i] in (0, 15):
                while j < len(v) and v[j] == v[i]:
                    j += 1
                best = [(0, [])] + [None] * (j - i)     # fewest bits for the first a values of the run
                for a in range(1, j - i + 1):
                    for r in range(1, min(16, a) + 1):
                        s = (r - 1) << 4 | v[i]
                        if s in length and best[a - r] and (not best[a] or best[a - r][0] + length[s] < best[a][0]):
                            best[a] = (best[a - r][0] + length[s], best[a - r][1] + [s])
                assert best[j - i], f"a run of {j - i} x {v[i]} has no symbols in the code"
                syms += best[j - i][1]
            else:
                assert v[i] in length, f"value {v[i]} has no symbol in the code"
                syms.append(v[i])
            i = j
        acc, nb, b = 0, 0, bytearray()
        for s in syms:
            acc, nb = (acc << length[s]) | code[s], nb + length[s]
            while nb >= 8:
                nb -= 8
                b.append((acc >> nb) & 255)
        if nb:
            b.append((acc << (8 - nb)) & 255)
        out.append(bytes(b))
    return out


def face_code(name):
    """the Huffman code (AF_<name>_HC) of a face of the barlow preset, as main() makes it with build.py's arguments"""
    face = next(f for f in preset("barlow") if f[0] == name)
    if name not in PLAIN:
        PLAIN.append(name)
    emit(face, 0.0, 1.0, 1)
    return CODES[name]


def huff_unpack(hc, data, n):
    """the decoder (gfx.c cv_alpha_hc), for the self-check: n values from the bit stream data"""
    out, pos = [], 0
    while len(out) < n:
        code = first = idx = 0
        for ln in range(HC_MAXLEN):
            code |= (data[pos >> 3] >> (7 - (pos & 7))) & 1
            pos += 1
            if code - first < hc[ln]:
                break
            idx += hc[ln]
            first = (first + hc[ln]) << 1
            code <<= 1
        s = hc[HC_MAXLEN + idx + code - first]
        out += [s & 15] * ((s >> 4) + 1)
    assert len(out) == n
    return out


def emit(face, tracking, gamma, kern_min):
    name, font, px, (first, last), extras, ftrack, phases = face
    chars = [chr(c) for c in range(first, last + 1)] + [chr(c) for c in extras]
    r = ar.raster_font(font, px, chars, tracking if ftrack is None else ftrack, gamma, True, kern_min, phases, name in PLAIN)
    data, table, lines = bytearray(), [], []
    for ch in chars:
        adv16, ph = r["glyphs"][ch]
        off = len(data)
        for bx, by, bw, bh, b in ph:
            table.append((len(data), adv16, bx, by, bw, bh))
            data += b
        table += [(off,) + table[-1][1:]] * (phases - len(ph))   # one phase (aa_raster.FIXED): the same bitmap
    raw, hc = bytes(data), []
    if name in HUFF[0]:
        # Huffman-code every distinct bitmap (phases may share one), byte-aligned per glyph
        offs = sorted({e[0] for e in table if e[4]})
        vals = []
        for off in offs:
            e = next(t for t in table if t[0] == off and t[4])
            v = []
            for byte in raw[off:off + (e[4] * e[5] + 1) // 2]:
                v += [byte >> 4, byte & 15]
            vals.append(v[:e[4] * e[5]])
        hc, packed = huff_pack(vals)
        CODES[name] = hc
        data, newoff = bytearray(), {}
        for off, v, b in zip(offs, vals, packed):
            assert huff_unpack(hc, b, len(v)) == v
            newoff[off] = len(data)
            data += b
        table = [(newoff.get(off, 0),) + t[1:] for t in table for off in (t[0],)]
        data += bytes(2)                               # gfx.c cv_alpha_hc reads up to 2 bytes ahead
    assert len(data) < 65536, "glyph data over 64 KiB: split the face"
    kern = sorted(r["kern"].items())
    keys = [(ord(a) << 8) | ord(b) for (a, b), _ in kern if ord(a) < 256 and ord(b) < 256]
    deltas = [d for (a, b), d in kern if ord(a) < 256 and ord(b) < 256]
    order = sorted(range(len(keys)), key=lambda i: keys[i])
    keys, deltas = [keys[i] for i in order], [deltas[i] for i in order]
    psh = phases.bit_length() - 1
    lines.append(f"/* {name}: {os.path.basename(font.split('#')[0])} {px}px, h {r['h']}, baseline {r['asc']}, "
                 f"{len(chars)} glyphs x {phases} phases, {len(data)} B data"
                 + (f" (Huffman; {len(raw)} B as nibbles) */" if hc else " */"))
    lines.append(ar.c_array(f"AF_{name}_DATA", "uint8_t", list(data), 24, "0x{:02x}"))
    if hc:
        lines.append(ar.c_array(f"AF_{name}_HC", "uint8_t", hc, 24))
    lines.append(f"static const aag_t AF_{name}_G[{len(table)}] = {{")
    for i, (off, adv, bx, by, bw, bh) in enumerate(table):
        base = table[i - i % phases]
        dy, dh = by - base[3], bh - base[5]
        assert -32 <= bx <= 31 and 0 <= bw <= 63, "glyph geometry out of range"
        assert -1 <= dy <= 1 and -1 <= dh <= 1, "vertical phase delta out of range"
        shape = (bx & 63) | (bw << 6) | ((dy + 1) << 12) | ((dh + 1) << 14)
        lines.append(f"    {{{off}, {shape}}},")
    lines.append("};")
    metrics = []
    for i in range(0, len(table), phases):
        base = table[i]
        metrics.append((base[1], base[3], base[5]))
        for g in table[i:i + phases]:
            assert g[1] == base[1], "advance differs between phases"
    lines.append(f"static const aagm_t AF_{name}_METRICS[{len(metrics)}] = {{")
    for adv, by, bh in metrics:
        lines.append(f"    {{{adv}, {by}, {bh}}},")
    lines.append("};")
    if keys:
        lines.append(ar.c_array(f"AF_{name}_KERN", "uint16_t", keys, 12))
        lines.append(ar.c_array(f"AF_{name}_KD", "int8_t", deltas, 24))
    ex = ", ".join(str(CODE.get(c, c)) for c in extras) or "0"
    lines.append(f"static const uint8_t AF_{name}_EX[{max(1, len(extras))}] = {{{ex}}};")
    lines.append(f"static const aafont_t AF_{name} = {{{r['h']}, {r['asc']}, {first}, {last}, {len(extras)}, {len(keys)}, "
                 f"AF_{name}_G, AF_{name}_DATA, {'AF_%s_KERN' % name if keys else '0'}, "
                 f"{'AF_%s_KD' % name if keys else '0'}, AF_{name}_EX, {psh}, {'AF_%s_HC' % name if hc else '0'}, "
                 f"AF_{name}_METRICS}};")
    ref = "H" if "H" in chars else "0" if "0" in chars else None
    if ref:                                           # the capitals' band (gfx.c CAP_IN: centring text by it); a figures-only face: the band of 0
        cap = table[chars.index(ref) * phases]
        lines.append(f"#define AF_{name}_CAP_Y {cap[3]}   /* the ink of H: rows {cap[3]} .. {cap[3] + cap[5] - 1} of the line */")
        lines.append(f"#define AF_{name}_CAP_H {cap[5]}")
    cost = {"data": len(data) + len(hc), "glyph_table": 4 * len(table) + 4 * len(metrics), "kern": 3 * len(keys), "extras": len(extras),
            "glyphs": len(chars), "phases": phases, "pairs": len(keys), "h": r["h"], "asc": r["asc"], "px": px,
            "font": os.path.basename(font.split("#")[0]), "adv_digit": r["glyphs"]["0"][0] / 16}
    cost["total"] = cost["data"] + cost["glyph_table"] + cost["kern"] + cost["extras"]
    return "\n".join(lines) + "\n", cost


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--preset", choices=["standin", "inter-tight", "barlow"])
    ap.add_argument("--face", action="append", default=[])
    ap.add_argument("--plain", action="store_true", help="explicit --face faces PLAIN too (no kerning, no OpenType features)")
    ap.add_argument("--tracking", type=float, default=0.0, help="extra advance per glyph in em")
    ap.add_argument("--gamma", type=float, default=1.0, help="coverage curve; <1 thickens light-on-dark text")
    ap.add_argument("--kern-min", type=int, default=1, help="smallest kerning pair kept, in 1/16 px (0 pairs = no kerning)")
    ap.add_argument("--huff", default=",".join(HUFF[0]), help="faces stored Huffman-coded (comma list, '' = none)")
    a = ap.parse_args()
    HUFF[0] = tuple(x for x in a.huff.split(",") if x)
    faces = ([parse_face(s) for s in a.face] if a.face else []) or (preset(a.preset) if a.preset else None)
    if (a.preset == "barlow" and not a.face) or a.plain:
        PLAIN.extend(f[0] for f in faces)
    if not faces:
        ap.error("--preset or --face is required")
    out = ["/* generated by tools/gen_aa_font.py: 4-bit alpha glyphs (" + ("Barlow Semi Condensed, SIL OFL 1.1, Copyright 2017 The Barlow Project Authors; see assets/fonts/OFL_Barlow.txt"
                                                                 if a.preset == "barlow" else "Inter Tight, SIL OFL 1.1, Copyright 2022 The Inter Project Authors; see assets/fonts/OFL.txt") + ") */",
           "#pragma once", "#include <stdint.h>", "#pragma GCC diagnostic ignored \"-Wunused-const-variable\"   /* a face no page draws (yet) is dropped by the compiler */", ""]
    total = 0
    for f in faces:
        text, c = emit(f, a.tracking, a.gamma, a.kern_min)
        out.append(text)
        total += c["total"]
        print(f"face {f[0]}: {c['font']} {c['px']}px h{c['h']} base{c['asc']}  {c['glyphs']} glyphs x {c['phases']}  "
              f"data {c['data']} B + table {c['glyph_table']} B + kern {c['kern']} B ({c['pairs']} pairs) "
              f"= {c['total']} B   digit adv {c['adv_digit']:.2f}px")
    Path(a.out).write_text("\n".join(out))
    print(f"fonts total {total} B  -> {a.out}")


if __name__ == "__main__":
    main()
