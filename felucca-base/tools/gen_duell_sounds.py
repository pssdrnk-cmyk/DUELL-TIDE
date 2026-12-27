#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUELL factory sounds: validate tools/duell_sounds.py and write build/gen/duell_sounds.h.

    tools/gen_duell_sounds.py build/gen/duell_sounds.h      (tools/build.py generate(), DUELL/gen_only.py)
    tools/gen_duell_sounds.py --check                       (validate and print the table only)

A sound is a SPARSE list of (parameter, value) pairs on top of INIT: the track parameters' defaults (params.c TP)
and the engine's EDIT defaults (eng_*.c .edit). The names an author writes are resolved here, from the sources:
  - the engine's EDIT labels (eng_*.c .edit: ANALOG WAVE DTN MIX NOIS CUT RES DRV KTR), or E1..E8;
  - the P_ ids of core.h without the P_ (ATK DEC SUS REL TRIM GLIDE VOICE CHOR DLY REV FTYPE E2FLT L2PIT ...);
  - the aliases in ALIAS below (ENV2 FLT, LFO2 RATE, ARP MODE, ...);
  - MOD1..MOD8: a matrix slot, (SRC, DST, AMT) with N_MSRC / N_MDST names (DST may also be an EDIT label: RES = E6).
Values: an int (range-checked against TP / the EDIT table), or a value name of that parameter (SAW, LP, LEG, UPDN, 1/16).
Errors (unknown name, value out of range, unknown value name, a parameter twice, a track-only parameter, MODW in the
matrix, a name over 12 characters, a bad category or engine, factory indices not 0..n-1 per engine) stop the build.

End B AS VALUES (owner 2026-10-29: a pre-loaded patch carries its End B exactly like a saved patch, PT_VER 4): 'bend' {label: End B value} (only the values that differ from
the Original; the labels are bend_labels()'s: a P_ name without P_, E1..E8, "<group> <label>" for an extension slot), 'bpin' [labels] (the values set by hand: the marks),
'bfm' [65 FM6 bytes of End B] (FM6 only). They are packed into the End B block of the patch record (tools/endb.py = morph.c morph_bv_make's format) and written as
DS_ENDB / DS_ENDB_AT. The AMOUNT in the block is 'bamt' (the category's if absent).
'lcat' (optional): the category the generator's defaults (End B AMOUNT, KEY TRK 0 of a bass or hit) and the browse order were made with; a sound re-filed under another 'cat' (a role for JRNY and the TYPE filter) keeps its sound, its End B and its place in the list. A sound with 'bend' has its End B from the block; one without keeps the seed (below).
End B by a seed (morph.c morph_rebase_part): 'bamt' (the AMOUNT %, default by category: CAT_BAMT) and 'bseed' (1..65535, chosen by
tests/sound_audit.c SOUND_BSEED=1 so End B keeps A's loudness and roughly its brightness; absent: the hash of (engine, idx)).
'was' (optional): (engine number, factory index) the sound had on an engine that was cut (b22, firmware engconv.c): it keeps its number (its place in the list is made with that engine's
rank, PLACE_ENGINES), and what a multi, the project or a favourite stored of it finds it (DS_MOVED).
'place' (optional): (engine number, name) of an earlier sound whose number a NEW sound takes (with that sound's 'lcat'). Only the number: a star or a multi of the earlier sound does not become the
new one. Both are for the list only.
'tamt' (optional, TIDE only): the MUSICAL AMOUNT (1..40) TIDE rolls this factory sound's End B at, instead of MUSICAL's own 40 (tide.h
TIDE_FACTORY_BAMT; the part's AMOUNT knob stays 40). For a sound whose level rides on its decay, where AMOUNT 40's SHAPE dial moves
the level out of the End B window (b6, sound audit T2). Plain DUELL never reads it.

Output (firmware/src/sounds.c reads it): DS_PACKED (bitstream of signed value bytes and lossless ID deltas), DS_SOUNDS (engine-major: sound k of engine e is
DS_SOUNDS[DS_ENG_AT[e] + k], k = its 'idx', the identity favourites, shadows and the End B seed use: append-only per
engine), DS_LIST (the memory places: category, then engine in ENGINE_ORDER, then name; pinned) and DS_SHOW / OWN_SLOT (the numbers shown: #1.. and U1.., from
tools/sound_numbers.json: number_tables).
The first N_BASE sounds of duell_sounds.py (the 128 of the bank: the patch slots' factory places, upreset.c) keep their browse places; a sound after them ('late') is
listed after those, in the same order among themselves, so no place of the 128 moves when sounds are added (upreset.c UP_NXTRA: read-only places after the USER slots').
"""
import importlib.util
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import endb                       # tools/endb.py: the End B block (the firmware's format)

ALIAS = {
    "ENV2 ATK": "E2ATK", "ENV2 DEC": "E2DEC", "ENV2 SUS": "E2SUS", "ENV2 REL": "E2REL",
    "ENV2 FLT": "E2FLT", "ENV2 SHP": "E2SHP",
    "AMP FLT": "ED_FLT", "AMP PIT": "ED_PIT", "AMP SHP": "ED_SHP",
    "LFO RATE": "LRATE", "LFO WAVE": "LWAVE", "LFO PHS": "LPHASE", "LFO FADE": "LFADE",
    "LFO TRIG": "LTRIG", "LFO POL": "LPOL", "LFO PIT": "LD_PIT", "LFO FLT": "LD_FLT", "LFO SHP": "LD_SHP", "LFO AMP": "LD_AMP",
    "LFO2 RATE": "L2RATE", "LFO2 WAVE": "L2WAVE", "LFO2 PHS": "L2PHASE", "LFO2 FADE": "L2FADE",
    "LFO2 SYNC": "L2SYNC", "LFO2 TRIG": "L2TRIG", "LFO2 POL": "L2POL",
    "LFO2 PIT": "L2PIT", "LFO2 FLT": "L2FLT", "LFO2 SHP": "L2SHP",
    "ARP MODE": "AMODE", "ARP RATE": "ARATE", "ARP OCT": "AOCT", "ARP GATE": "AGATE", "ARP SWING": "ASWING",
    "ARP PROB": "APROB", "ARP HOLD": "AHOLD", "ARP ORDER": "AORDER",
    "SAT": "DIST", "DST": "DIST", "CHO": "CHOR", "INSERT": "ITYPE", "INS A": "IA", "INS B": "IB", "INS C": "IC", "INS MIX": "IMIX",
    "UF CUT": "FREEA", "UF RES": "FREEB", "UF MODE": "FREEC", "UF SLOPE": "FREED",   # DUELL 0.2.9: the multimode filter's CUT (0..82, 82 open: the default), RES, MODE
                                                # (0 LP .. 64 BP .. 127 HP), SLOPE (1 12 dB, 2 24 dB), on every engine (engine_t.ufilt)
    "STEREO SPRD": "SPRD", "REVERB": "REV",   # (GRAIN, retired in 0.2.9, had an EDIT label SPRD)
}
# a sound load leaves these to the track (ui.c param_kept), so a sound may not set them (0.2.19: nor the MIXER LEVEL, P_LEVEL: it is the player's);
# TRIM (the PATCH TRIM, its loudness), the arp (AMODE.. AORDER) and the chord keys (CHRD VOIC) are the exceptions: a factory sound sets its trim
# and may set the arp and the keys (ui.c ds_arp, ds_keys; one that does not sets them OFF)
TRACK_ONLY = {"LEVEL", "PAN", "MUTE", "QUANT", "SLEN", "SDIV", "SSWING", "SGATE", "SQNT"}   # (DUELL 1.1, owner 2026-10-27: TRANS, the TRANSPOSE, is the sound's now: a sound may set it; ROOT and SCALE are the instrument's, no ids: 25 and 26 are the TWIN FILTER's RES 2 and DRIVE)
KEY_IDS = ["CHRD", "VOIC"]               # as the arp (ui.c ds_keys): a pad may set chord keys. No SCALE: the scale is the instrument's (core.h)
ARP_IDS = ["AMODE", "ARATE", "AOCT", "AGATE", "ASWING", "APROB", "AHOLD", "AORDER"]
CATS = ["BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ACID"]
MAX_PAIRS = 64
# the engines' order the browse numbers were made with (engine numbers: ENGINE_ORDER as it was with PHASE 2, LOFI 3, VOICE 5 and TRIO 6 in it). A cut engine keeps its rank here, for the sounds that
# 'was' on it; a new engine is appended
PLACE_ENGINES = [0, 12, 2, 3, 5, 6, 7, 9, 11, 14, 15, 8]
# a factory sound's End B AMOUNT (%) by category (owner, 2026-10-11): conventional sounds move a little, pads (drones too)
# and effects more. A sound's own 'bamt' overrides it (by a small step, the reason in its recipe comment)
CAT_BAMT = {"BASS": 7, "KEYS": 11, "PLUCK": 11, "PERC": 11, "LEAD": 17, "PAD": 27, "FX": 31, "OTHER": 17, "ACID": 7}
NENG_TABLE = 16                   # DS_ENG_AT covers engine numbers 0..15 (favorites.c: 16 engines)


def die(msg):
    raise SystemExit(f"gen_duell_sounds: {msg}")


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)


def name_arrays(text):
    """static const char *const N_X[] = {"A", "B", ...}; -> {N_X: [..]} (0-terminated lists end at the 0)"""
    out = {}
    for m in re.finditer(r"static const char \*const (\w+)\[[^\]]*\]\s*=\s*\{(.*?)\};", text, re.S):
        body = re.sub(r"wv_uname\[(\d)\]", lambda u: '"USR%d"' % (int(u.group(1)) + 1), strip_comments(m.group(2)))   # (WAVE's TABLE list: the user slots' names are variables)
        if "#" in body:
            continue
        out[m.group(1)] = [x.replace("\\n", " ") for x in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]   # (DUELL 1.1: a shown name may break at a line: SOFT\nCLIP is SOFT CLIP)
    return out


def parse_ids():
    core = strip_comments((SRC / "core.h").read_text())
    m = re.search(r"enum\s*\{\s*P_LEVEL\b(.*?)P_COUNT", core, re.S)
    if not m:
        die("core.h: the P_ enum not found")
    ids = ["P_LEVEL"] + re.findall(r"\b(P_\w+)\b", m.group(1))
    return {n: i for i, n in enumerate(ids)}


XW_BASE = 128           # ext.h: the extension slots' wide ids (a pair of a factory sound names one as 128 + slot)
XGROUP = {"ROUTE": "TWIN", "LINK": "TWIN", "KTRK2": "TWIN", "ENV2": "TWIN", "LFO1": "TWIN", "LFO2": "TWIN",
          "SUBLVL": "SUB", "SUBOCT": "SUB", "SUBWAVE": "SUB", "SPEC": "WAVE",
          "CYMODE": "CYCLE", "CYRISE": "CYCLE", "CYFALL": "CYCLE", "CYCURVE": "CYCLE", "CYSYNC": "CYCLE",
          # DUELL 1.1: the DEST cards, the LFO LEVELs (ext.h X15..X26; X27 is STRUM, item 144: a chord-key setting, no factory sound sets it)
          "ESAT": "AMPENV", "E2BLD": "FILTERENV", "E2DRV": "FILTERENV", "E2RES": "FILTERENV",
          "CYCUT2": "CYCLE", "CYPAN": "CYCLE", "CYPIT": "CYCLE", "L2RES2": "LFO2", "L2FMODE": "LFO2", "L2BLD": "LFO2",
          "LFO1LVL": "LFO1", "LFO2LVL": "LFO2",
          "STRUM": "CHORD",       # (item 144: X27, the CHORD page's STRUM; no factory sound sets it)
          "FAR": "SENDS"}         # (b22: X28, the FX page's DISTANCE; no factory sound sets it)


def parse_xtp(names):
    """ext.h X_* enum and params.c XTP[]: {name: (wide id, label, lo, hi, default, names)} for each extension slot. A factory sound writes a slot as
    its enum name (X_SUBLVL), as "<group> <label>" (TWIN LINK, SUB LEVEL, SUB WAVE, CYCLE MODE, CYCLE SYNC ..) or, when no other name takes it, as the label (LINK, KTRK2, RISE)"""
    ext = strip_comments((SRC / "ext.h").read_text())
    m = re.search(r"enum\s*\{\s*(X_ROUTE.*?)\}", ext, re.S)
    if not m:
        die("ext.h: the X_ enum not found")
    slots = re.findall(r"\b(X_\w+)\b", m.group(1))
    text = (SRC / "params.c").read_text()
    body = text[text.index("static const param_desc_t XTP[NX]"):]
    body = body[:body.index("\n};")]
    out = {}
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        k = slots.index(m.group(1))
        n = names[m.group(3)]
        out[m.group(1)] = (XW_BASE + k, m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(X_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):   # the brace form (none today; the KEY OFFSET had it)
        k = slots.index(m.group(1))
        out[m.group(1)] = (XW_BASE + k, m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    if len(out) != len(XGROUP):
        die(f"params.c XTP[]: {len(out)} slots read, {len(XGROUP)} expected")
    return out


def xtp_names(xtp):
    """every spelling of a slot -> its enum name"""
    out = {}
    for xn, (wid, label, lo, hi, df, nl) in xtp.items():
        grp = XGROUP[xn[2:]]
        out[xn] = xn
        out[f"{grp} {label}"] = xn
        out.setdefault(label, xn)
    return out


def parse_tp(ids):
    """params.c TP[]: {P_id: (label, lo, hi, default, names or None)}"""
    text = (SRC / "params.c").read_text()
    names = name_arrays(text)
    tp = {}
    body = text[text.index("static const param_desc_t TP[P_COUNT]"):]
    body = body[:body.index("\n};")]
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PD\(\"([^\"]*)\",\s*\w+,\s*(-?\w+),\s*(-?\w+),\s*(-?\w+)\)", body):
        def num(x):
            try:
                return int(x)
            except ValueError:
                return {"NSTEP": 64, "UF_STEPS": 82, "UF_HP": 127}.get(x)
        tp[m.group(1)] = (m.group(2), num(m.group(3)), num(m.group(4)), num(m.group(5)), None)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*PE\(\"([^\"]*)\",\s*(\w+),\s*(-?\d+)\)", body):
        n = names[m.group(3)]
        tp[m.group(1)] = (m.group(2), 0, len(n) - 1, int(m.group(4)), n)
    for m in re.finditer(r"\[(P_\w+)\]\s*=\s*\{\"([^\"]*)\",\s*\w+,\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),", body):
        tp[m.group(1)] = (m.group(2), int(m.group(3)), int(m.group(4)), int(m.group(5)), None)
    for k in range(1, 9):
        tp[f"P_M{k}SRC"] = (f"SRC{k}", 0, len(names["N_MSRC"]) - 1, 0, names["N_MSRC"])
        tp[f"P_M{k}DST"] = (f"DST{k}", 0, len(names["N_MDST"]) - 1, 0, names["N_MDST"])
        tp[f"P_M{k}AMT"] = (f"AMT{k}", -64, 63, 0, None)
    return tp, names


def parse_engines():
    """engines.c ENGINES[] and ENGINE_ORDER, the eng_*.c tables: {index: {name, edit: [(label, lo, hi, def, names)]}}"""
    etext = (SRC / "engines.c").read_text()
    block = etext[etext.index("ENGINES[NENGINES] = {"):]
    block = block[:block.index("};")]
    sym = {}
    for m in re.finditer(r"&ENG_(\w+),\s*/\*\s*(\d+)", block):
        sym.setdefault(int(m.group(2)), []).append(m.group(1))
    ob = etext[etext.index("ENGINE_ORDER[NENG_SHOWN] = {"):]
    ob = strip_comments(ob[ob.index("{") + 1:ob.index("};")])
    order = [int(x) for x in re.findall(r"^\s*([\d, ]+)", ob, re.M) for x in re.findall(r"\d+", x)]
    tables = {}
    for f in sorted(SRC.glob("eng_*.c")):
        text = f.read_text()
        arrays = name_arrays(text)
        for m in re.finditer(r"static const engine_t ENG_(\w+)\s*=\s*\{(.*?)\n\};", text, re.S):
            b = m.group(2)
            nm = re.search(r"\.name\s*=\s*\"([^\"]+)\"", b)
            ed = b[b.index(".edit"):] if ".edit" in b else ""
            rows = []
            for r in re.finditer(r"\{\"([^\"]*)\",\s*(F_\w+),\s*\w+,\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*(\w+)", ed):   # {label, fmt, unit, lo, hi, def, names} (SP4)
                lab, lo, hi, df, nl = r.group(1), r.group(3).strip(), r.group(4).strip(), r.group(5).strip(), r.group(6)
                nlist = arrays.get(nl) if nl != "0" else None

                def num(x):
                    try:
                        return int(x)
                    except ValueError:
                        return None
                lo_, hi_, df_ = num(lo), num(hi), num(df)
                if hi_ is None and nlist:
                    hi_ = len(nlist) - 1
                rows.append((lab, lo_, hi_, df_, nlist))
                if len(rows) == 8:
                    break
            tables[m.group(1)] = {"name": nm.group(1) if nm else m.group(1), "edit": rows}
    engines = {}
    for idx, syms in sym.items():
        for s in syms:
            if s in tables:
                engines[idx] = tables[s]
                break
    return engines, order


def parse_cats():
    text = strip_comments((SRC / "category.c").read_text())
    m = re.search(r"enum\s*\{\s*(CAT_NONE.*?)\}", text, re.S)
    lst = [x.strip() for x in m.group(1).split(",") if x.strip()]
    return {n[4:]: i for i, n in enumerate(lst) if n != "CAT_N"}


def bend_labels(ids, xtp):
    """{wide id: label} of every wide value End B can differ in (not endb.MBV_NEVER): the P_ name without P_, E1..E8 for the engine's EDIT values,
    "<group> <label>" for an extension slot (the spelling a sound's 'p' uses). Two wide ids with one label stop the build"""
    out = {}
    for n, i in ids.items():
        if i < endb.E0 and i not in endb.MBV_NEVER and n != "P_COUNT":
            out[i] = n[2:]
    for k in range(8):
        out[endb.E0 + k] = "E%d" % (k + 1)
    for xn, (wid, label, *_r) in xtp.items():
        if wid not in endb.MBV_NEVER:
            out[wid] = "%s %s" % (XGROUP[xn[2:]], label)
    if len(set(out.values())) != len(out):
        die("bend labels: two wide values with one label")
    return out


def load_data(path):
    spec = importlib.util.spec_from_file_location("duell_sounds", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def with_owner(sounds, path=None):
    """DUELL 0.2.24: the owner's own edits of factory sounds (docs/OWNER_REFINE.md). tools/owner_sounds.py, written by
    tools/import_owner_edits.py from what his unit saved, holds OWNER_SOUNDS: sound dicts in duell_sounds.py's form; each replaces the
    sound of the same (engine, idx) here, whole (its name, category, every value, End B). duell_sounds.py keeps the recipes; the
    overlay is what the build sounds like. Absent: the list as it is. The result is what every consumer of the factory list sees."""
    path = path or Path(__file__).resolve().parent / "owner_sounds.py"
    if not path.exists():
        return list(sounds)
    own = load_data(path).OWNER_SOUNDS
    by = {(s["engine"], s["idx"]): s for s in sounds}
    out = list(sounds)
    for o in own:
        key = (o.get("engine"), o.get("idx"))
        if key not in by:
            die(f"owner_sounds.py: {o.get('name', '?')}: no factory sound {key} to replace")
        out[out.index(by[key])] = o
    return out


def resolve_value(where, label, v, lo, hi, names):
    if isinstance(v, bool):
        v = int(v)
    if isinstance(v, str):
        if not names or v not in names:
            die(f"{where}: {label}: no value named {v!r}" + (f" (one of {', '.join(names)})" if names else ""))
        v = names.index(v)
    if not isinstance(v, int):
        die(f"{where}: {label}: value {v!r} is not an int or a value name")
    if lo is None or hi is None:
        die(f"{where}: {label}: the range could not be read from the sources: cannot validate")
    if not lo <= v <= hi:
        die(f"{where}: {label}: {v} out of range {lo}..{hi}")
    if not -128 <= v <= 127:
        die(f"{where}: {label}: {v} does not fit a byte")
    return v


def build(data):
    ids = parse_ids()
    tp, names = parse_tp(ids)
    xtp = parse_xtp(names)
    xnames = xtp_names(xtp)
    engines, order = parse_engines()
    cats = parse_cats()
    eng_by_name = {e["name"]: i for i, e in engines.items()}
    wlabel = bend_labels(ids, xtp)
    wof = {v: k for k, v in wlabel.items()}
    hidden = set()   # (DUELL 0.2.14: DRUM and DIGITAL are retired engines with no name here, so no sound can name them)
    sounds = []
    seen = {}
    for n, s in enumerate(data.SOUNDS if getattr(data, "NO_OWNER", False) else with_owner(data.SOUNDS)):
        where = f"sound {n} ({s.get('name', '?')})"
        for key in ("engine", "idx", "name", "cat", "p"):
            if key not in s:
                die(f"{where}: no '{key}'")
        unknown = set(s) - {"engine", "idx", "name", "cat", "p", "mono", "recipe", "bamt", "bseed", "tamt", "bend", "bpin", "bfm", "lcat", "text", "was", "place"}
        if unknown:
            die(f"{where}: unknown keys {sorted(unknown)}")
        if "text" in s and (s["text"] is not True or s["cat"] != "FX"):
            die(f"{where}: 'text' is True and only on an FX sound (a texture or drone; TIDE's JOURNEY family TEXT, the DSF_TEXT flag)")
        was = s.get("was")
        if was is not None and not (isinstance(was, tuple) and len(was) == 2 and was[0] in PLACE_ENGINES and was[0] not in order and 0 <= was[1] < 255):
            die(f"{where}: 'was' is (number of a cut engine, its factory index)")
        name = s["name"]
        if not 0 < len(name) <= 12 or not all(32 <= ord(c) < 127 for c in name) or '"' in name or "\\" in name:
            die(f"{where}: the name must be 1..12 plain characters")
        if s["engine"] not in eng_by_name or s["engine"] in hidden:
            die(f"{where}: engine {s['engine']!r} unknown or hidden ({', '.join(sorted(eng_by_name))})")
        e = eng_by_name[s["engine"]]
        place = s.get("place")
        if place is not None and not (isinstance(place, tuple) and len(place) == 2 and place[0] in PLACE_ENGINES and isinstance(place[1], str)):
            die(f"{where}: 'place' is (engine number, name) of the sound whose number it takes")
        if s["cat"] not in CATS:
            die(f"{where}: category {s['cat']!r} not one of {CATS}")
        if s.get("lcat", s["cat"]) not in CATS:
            die(f"{where}: lcat {s['lcat']!r} not one of {CATS}")
        edit = engines[e]["edit"]
        if len(edit) != 8:
            die(f"{where}: {s['engine']}'s EDIT table could not be read (8 rows)")
        elabels = {r[0]: k for k, r in enumerate(edit)}
        for k, r in enumerate(edit):              # "WAVE 1" / "WAVE 2" on the unit: the sound data keeps writing WAVE / WAVE2 (VOWL / VOWL2)
            if " " in r[0] and r[0][-2:] in (" 1", " 2"):
                elabels.setdefault(r[0].replace(" ", ""), k)
                if r[0].endswith(" 1"):
                    elabels.setdefault(r[0][:-2], k)
        pairs = {}

        def put(pid, v, label):
            if pid in pairs:
                die(f"{where}: {label} set twice")
            pairs[pid] = v

        for label, v in s["p"].items():
            m = re.fullmatch(r"MOD([1-8])", label)
            if m:
                k = int(m.group(1))
                if not (isinstance(v, tuple) and len(v) == 3):
                    die(f"{where}: {label} must be (SRC, DST, AMT)")
                src, dst, amt = v
                if src == "MODW":
                    die(f"{where}: {label}: MODW moves the MORPH fader now: no MODW routes in factory sounds")
                if isinstance(dst, str) and dst not in names["N_MDST"] and dst in elabels:   # (CUT SHP ...: the matrix's own)
                    dst = f"E{elabels[dst] + 1}"
                put(ids[f"P_M{k}SRC"], resolve_value(where, label + " SRC", src, *tp[f"P_M{k}SRC"][1:3],
                                                     names["N_MSRC"]), label)
                put(ids[f"P_M{k}DST"], resolve_value(where, label + " DST", dst, *tp[f"P_M{k}DST"][1:3],
                                                     names["N_MDST"]), label)
                put(ids[f"P_M{k}AMT"], resolve_value(where, label + " AMT", amt, -64, 63, None), label)
                continue
            em = re.fullmatch(r"E([1-8])", label)
            if label in elabels or em:
                k = elabels[label] if label in elabels else int(em.group(1)) - 1
                if label in elabels and (label in ALIAS or f"P_{label}" in ids):
                    die(f"{where}: {label!r} is both an EDIT label and a track parameter: write E{k + 1}")
                lab, lo, hi, df, nl = edit[k]
                put(ids["P_E0"] + k, resolve_value(where, label, v, lo, hi, nl), label)
                continue
            if label in xnames and not (f"P_{ALIAS.get(label, label)}" in ids or label in elabels):   # an extension slot (ext.h): wide id 128 + slot
                wid, xl, lo, hi, df, nl = xtp[xnames[label]]
                put(wid, resolve_value(where, label, v, lo, hi, nl), label)
                continue
            pname = "P_" + ALIAS.get(label, label)
            if pname not in ids or pname.startswith("P_E") and re.fullmatch(r"P_E\d", pname):
                die(f"{where}: unknown parameter {label!r}")
            if pname not in tp or tp[pname][1] == tp[pname][2] == 0 and tp[pname][0] == "-":
                die(f"{where}: {label!r} is a free / retired id")
            if pname[2:] in TRACK_ONLY:
                die(f"{where}: {label!r} belongs to the track (ui.c param_kept): a sound does not set it")
            lab, lo, hi, df, nl = tp[pname]
            put(ids[pname], resolve_value(where, label, v, lo, hi, nl), label)
        if s.get("mono"):
            vid = ids["P_VOICE"]
            if vid not in pairs:
                pairs[vid] = names["N_VOICE"].index("LEG")      # as the old presets' mono flag: LEGATO
        if (s.get("lcat", s["cat"]) in ("BASS", "PERC") or "KICK" in name) and ids["P_KTRK"] not in pairs:
            pairs[ids["P_KTRK"]] = 0       # 0.2.22: KEY TRK defaults to +51 %; a bass, kick or percussion hit must not close its low notes: explicit 0
        # 0.2.24 (owner): the matrix stays PACKED: a sound's used slots (SRC not OFF) move up in their order, the rest is left out
        # (sound-identical: the firmware sums the slots in slot order; it packs a sound with gaps as it loads anyway, mod.c mod_compact)
        slots = []
        for k in range(1, 9):
            ks, kd, ka = ids[f"P_M{k}SRC"], ids[f"P_M{k}DST"], ids[f"P_M{k}AMT"]
            if pairs.get(ks, 0):
                slots.append((pairs[ks], pairs.get(kd), pairs.get(ka)))
            for i in (ks, kd, ka):
                pairs.pop(i, None)
        for i, (src, dst, amt) in enumerate(slots):
            k = i + 1
            pairs[ids[f"P_M{k}SRC"]] = src
            if dst is not None:
                pairs[ids[f"P_M{k}DST"]] = dst
            if amt is not None:
                pairs[ids[f"P_M{k}AMT"]] = amt
        if len(pairs) > MAX_PAIRS:
            die(f"{where}: {len(pairs)} pairs, at most {MAX_PAIRS}")
        idx = s["idx"]
        key = (e, idx)
        if key in seen:
            die(f"{where}: {s['engine']} idx {idx} also used by {seen[key]}")
        seen[key] = name
        arp = any(ids["P_" + a] in pairs for a in ARP_IDS)
        keys = any(ids["P_" + a] in pairs for a in KEY_IDS)
        bamt, bseed = s.get("bamt", CAT_BAMT[s.get("lcat", s["cat"])]), s.get("bseed", 0)
        if not isinstance(bamt, int) or isinstance(bamt, bool) or not (0 <= bamt <= 100 if "bend" in s else 1 <= bamt <= 40):
            die(f"{where}: bamt {bamt!r}: the End B AMOUNT is 1..40 (%); 0..100 for a sound with 'bend' (its block holds the knob exactly)")
        if not isinstance(bseed, int) or isinstance(bseed, bool) or not 0 <= bseed <= 65535:
            die(f"{where}: bseed {bseed!r}: 1..65535 (0 / absent: the hash of (engine, idx))")
        tamt = s.get("tamt", 0)
        if not isinstance(tamt, int) or isinstance(tamt, bool) or not 0 <= tamt <= 40:
            die(f"{where}: tamt {tamt!r}: TIDE's End B AMOUNT is 1..40 (0 / absent: MUSICAL's own, 40)")
        block = None
        if "bend" in s or "bpin" in s or "bfm" in s:
            if "bend" not in s:
                die(f"{where}: 'bpin' / 'bfm' need 'bend' (use bend={{}} for no differing value)")
            vals = {}
            for label, v in s["bend"].items():
                if label not in wof:
                    die(f"{where}: bend: unknown or never-differing value {label!r}")
                w = wof[label]
                lo, hi = endb.rng(e, w)
                if isinstance(v, bool) or not isinstance(v, int) or not lo <= v <= hi:
                    die(f"{where}: bend: {label}: {v!r} is not an int in {lo}..{hi}")
                vals[w] = v
            marks = []
            for label in s.get("bpin", []):
                if label not in wof:
                    die(f"{where}: bpin: unknown value {label!r}")
                marks.append(wof[label])
            fm = s.get("bfm")
            try:
                block = endb.encode(e, bamt + 1, vals, None, marks, fm)   # (no Original here: the firmware adds routes at a load, mod.c; tools/convert_endb.py checks against the firmware's own)
            except ValueError as x:
                die(f"{where}: {x}")
        sounds.append({"e": e, "idx": idx, "name": name, "cat": s["cat"], "lcat": s.get("lcat", s["cat"]), "mono": bool(s.get("mono")), "arp": arp, "late": n >= getattr(data, "N_BASE", 1 << 30), "tail": (n - getattr(data, "N_LATE", 1 << 30)) if n >= getattr(data, "N_LATE", 1 << 30) else -1,
                       "keys": keys, "text": bool(s.get("text")), "pairs": sorted(pairs.items()), "recipe": s.get("recipe", ""), "bamt": bamt,
                       "bseed": bseed, "tamt": tamt, "endb": block, "was": was, "place": place or (was[0] if was else e, name)})
    for e in {x["e"] for x in sounds}:
        got = sorted(x["idx"] for x in sounds if x["e"] == e)
        if got != list(range(len(got))):
            die(f"{engines[e]['name']}: factory idx must be 0..{len(got) - 1} (append-only), got {got}")
    if len(sounds) > 255:
        die("more than 255 sounds: widen DS_LIST / DS_ENG_AT")
    sounds.sort(key=lambda x: (x["e"], x["idx"]))
    rank = {e: i for i, e in enumerate(PLACE_ENGINES)}
    if [e for e in PLACE_ENGINES if e in order] != order:
        die(f"PLACE_ENGINES {PLACE_ENGINES} does not follow ENGINE_ORDER {order}")
    moved = [x["was"] for x in sounds if x["was"]]
    if len(set(moved)) != len(moved):
        die("'was': two sounds with one old identity")
    lst = sorted(range(len(sounds)), key=lambda g: (sounds[g]["late"], sounds[g]["tail"], CATS.index(sounds[g]["lcat"]), rank[sounds[g]["place"][0]],
                                                    sounds[g]["place"][1]))
    idname = {v: k for k, v in ids.items()}
    for xn, (wid, *_rest) in xtp.items():
        idname[wid] = f"XW_BASE + {xn}"
    return sounds, lst, engines, cats, idname


NUMBERS = Path(__file__).resolve().parent / "sound_numbers.json"
TYPE_ORDER = ["BASS", "ACID", "LEAD", "PAD", "PLUCK", "KEYS", "FX"]   # the TYPE knob's (ui.c LIST_ORDER)
N_USER = 4                                        # the USER slots after place 124 (tide.h UP_NUSER)
N_SLOTS = 192                                     # the places a saved sound can have (core.h UP_SLOTS): fixed. Factory sounds past #188 have a place in the list and a MIDI program, no slot of their own
ROOM_LOW, ROOM_HIGH = 126, 24                      # the saved sounds each of the store's two rooms holds: slots 1..128, and the ones past them (tide.h)


def number_tables(sounds, lst, engines, d=None):
    """The numbers the sounds show, from sound_numbers.json (or its content d), looked up by NAME: (show, own, own_save, own_first). show[n] = the DS_SOUNDS index of #n+1,
    own[n] = the slot of Un+1. Stops when a sound is missing, twice, or on another engine or of another type than the list says: a wrong number would name another sound."""
    d = json.loads(NUMBERS.read_text(encoding="utf-8")) if d is None else d
    at = {s["name"]: g for g, s in enumerate(sounds)}
    if len(at) != len(sounds):
        die(f"{NUMBERS.name}: two sounds share a name")
    show, types = [], []
    for n, (name, eng, typ) in enumerate(d["factory"], 1):
        g = at.get(name)
        if g is None:
            die(f"{NUMBERS.name}: #{n} {name}: no such factory sound")
        if (engines[sounds[g]["e"]]["name"], sounds[g]["cat"]) != (eng, typ):
            die(f"{NUMBERS.name}: #{n} {name} is {sounds[g]['cat']} on {engines[sounds[g]['e']]['name']}, listed as {typ} on {eng}")
        if g in show:
            die(f"{NUMBERS.name}: {name} is #{show.index(g) + 1} and #{n}")
        show.append(g)
        types.append(typ)
    if len(show) != len(sounds):
        die(f"{NUMBERS.name}: no number for {', '.join(s['name'] for g, s in enumerate(sounds) if g not in show)}")
    if types != sorted(types, key=TYPE_ORDER.index):
        die(f"{NUMBERS.name}: a type is not one unbroken run, in the order {' '.join(TYPE_ORDER)}")
    own, save, first = d["own"], d["own_save"], d["own_first"]
    if sorted(own) != list(range(N_SLOTS)):
        die(f"{NUMBERS.name}: own must name each of the {N_SLOTS} slots once")
    low = sum(k < 128 for k in own[:save])
    if (low, save - low) != (ROOM_LOW, ROOM_HIGH) or not 0 <= first < save:
        die(f"{NUMBERS.name}: own_save / own_first: the first {save} places must be {ROOM_LOW} below slot 128 and {ROOM_HIGH} from it on (what the store holds)")
    return show, own, save, first


def emit(path, sounds, lst, engines, cats, idname, numbers=None):   # numbers: number_tables' result (a test's list with a sound more brings its own)
    show, own, own_save, own_first = numbers or number_tables(sounds, lst, engines)
    L = ["/* generated by tools/gen_duell_sounds.py from tools/duell_sounds.py: DUELL's factory sounds (read by",
         " * firmware/src/sounds.c). Do not edit: edit tools/duell_sounds.py */", "#pragma once", "",
         f"#define DS_N {len(sounds)}u", f"#define DS_NENG {NENG_TABLE}u"]
    npairs = sum(len(s["pairs"]) for s in sounds)
    bits = []

    def put_bits(value, n):
        for shift in range(n - 1, -1, -1):
            bits.append((value >> shift) & 1)

    for s in sounds:
        s["at"] = len(bits)
        pairs = s["pairs"]
        if pairs:
            put_bits(pairs[0][0], 8)                   # first parameter ID is absolute
            for j, (pid, value) in enumerate(pairs):
                if j:
                    delta = pid - pairs[j - 1][0]
                    if not 1 <= delta <= 255:
                        die(f"{s['name']}: parameter IDs must be strictly increasing bytes")
                    if delta <= 15:
                        put_bits(delta - 1, 4)           # nibble 15 is reserved for an absolute-ID escape
                    else:
                        put_bits(15, 4)
                        put_bits(pid, 8)
                put_bits(value & 0xFF, 8)                # exact two's-complement byte representation
    packed_bits = len(bits)
    if packed_bits > 0xFFFFFF:
        die(f"packed ID/value stream is {packed_bits} bits; ds_sound_t.at is limited to 24 bits")
    packed = [sum(bits[i + j] << (7 - j) for j in range(min(8, len(bits) - i)))
              for i in range(0, len(bits), 8)]
    L += [f"#define DS_NPAIRS {npairs}u", f"#define DS_PACKED_BITS {packed_bits}u",
          f"#define DS_PACKED_BYTES {len(packed)}u", "",
          "/* Per sound: first ID (8 bits), then each exact value byte; before values after the first, a 4-bit delta minus one (1..15),",
          " * or nibble 15 followed by an absolute ID byte. The final partial byte is zero padded; the pair count bounds every reader. */",
          "static const uint8_t DS_PACKED[DS_PACKED_BYTES ? DS_PACKED_BYTES : 1u] = {"]
    for i in range(0, len(packed), 20):
        L.append("    " + ", ".join(map(str, packed[i:i + 20])) + ",")
    if not packed:
        L.append("    0")
    L += ["};", "", "/* engine-major: sound k of engine e = DS_SOUNDS[DS_ENG_AT[e] + k] (k: the factory index) */",
          "static const ds_sound_t DS_SOUNDS[DS_N ? DS_N : 1u] = {"]
    name_at = 0
    for s in sounds:
        fl = " | ".join(f for f, on in (("DSF_MONO", s["mono"]), ("DSF_ARP", s["arp"]), ("DSF_KEYS", s["keys"]), ("DSF_TEXT", s["text"])) if on) or "0"
        L.append(f"    {{{s['at']}u, {len(s['pairs'])}, {name_at}, {s['bseed']}u, {s['e']}, {cats[s['cat']]}, {fl}, "
                 f"{s['bamt']}" + (f" DS_TAMT({s['tamt']})" if s['tamt'] else "") + "},"
                 f"   /* {s['name']}; {s['cat']}; {s['recipe']} */")
        name_at += len(s["name"]) + 1
    L += ["};", "static const char DS_NAMES[] ="] + [f"    \"{s['name']}\\0\"" for s in sounds] + ["    \"\";"]
    L += ["", "/* Test-only independent reference: original uncompressed (ID, signed value) pairs. */",
          "#ifdef DS_PACK_EQUIV_TEST",
          "static const ds_pair_t DS_REF_PAIR[DS_NPAIRS ? DS_NPAIRS : 1u] = {"]
    ref_at = 0
    ref_offsets = []
    for s in sounds:
        ref_offsets.append(ref_at)
        row = [f"{{{idname[i]}, {v}}}" for i, v in s["pairs"]]
        for i in range(0, len(row), 6):
            L.append("    " + ", ".join(row[i:i + 6]) + ",")
        ref_at += len(s["pairs"])
    L += ["};", f"static const uint16_t DS_REF_AT[DS_N + 1u] = {{" + ", ".join(map(str, ref_offsets + [ref_at])) + "};",
          "#endif", ""]
    L += ["", "/* End B as exact values (tools/endb.py = morph.c's End B block, MBV, as a patch record carries it): DS_ENDB_AT[g]..DS_ENDB_AT[g + 1] are sound g's block bytes",
          " * in DS_ENDB (g = its DS_SOUNDS index); equal = the sound has no block (its End B is rolled from its seed). Load: morph.c morph_bv_load. */"]
    at, offs, flat = 0, [], []
    for s in sounds:
        offs.append(at)
        if s["endb"]:
            flat += list(s["endb"])
            at += len(s["endb"])
    offs.append(at)
    L += [f"#define DS_NENDB {at}u", f"static const uint8_t DS_ENDB[DS_NENDB ? DS_NENDB : 1u] = {{"]
    for i in range(0, len(flat), 24):
        L.append("    " + ", ".join(map(str, flat[i:i + 24])) + ",")
    if not flat:
        L.append("    0")
    L += ["};", f"static const uint16_t DS_ENDB_AT[DS_N + 1u] = {{" + ", ".join(map(str, offs)) + "};", ""]
    moved = [f"{{{s['was'][0]}, {s['was'][1]}, {s['e']}, {s['idx']}}}" for s in sounds if s["was"]]
    L += ["/* the sounds of the engines that were cut: old engine, old factory index, engine, factory index (sounds.c ds_moved) */",
          f"#define DS_NMOVED {len(moved)}u", "static const uint8_t DS_MOVED[DS_NMOVED ? DS_NMOVED : 1u][4] = {" + (", ".join(moved) or "{0}") + "};", ""]
    eng_at = [sum(1 for s in sounds if s["e"] < e) for e in range(NENG_TABLE + 1)]
    L += ["static const uint8_t DS_ENG_AT[DS_NENG + 1u] = {" + ", ".join(map(str, eng_at)) + "};",
          "/* the memory places (BASS LEAD PAD PLUCK KEYS FX OTHER; within one by ENGINE_ORDER, then name; the sounds past N_BASE after those, the same way): DS_SOUNDS indices.",
          " * A saved sound's slot and a MIDI program are a place; the number shown is not (DS_SHOW) */",
          "static const uint8_t DS_LIST[DS_N ? DS_N : 1u] = {" + ", ".join(map(str, lst)) + "};",
          "/* the numbers shown (tools/sound_numbers.json): DS_SHOW[n] = the DS_SOUNDS index of #n + 1; OWN_SLOT[n] = the slot of Un + 1, the first OWN_SAVE of them can hold a saved sound at",
          " * once, a new one takes the first free after OWN_FIRST */",
          "static const uint8_t DS_SHOW[DS_N ? DS_N : 1u] = {" + ", ".join(map(str, show)) + "};",
          f"#define OWN_SAVE {own_save}u", f"#define OWN_FIRST {own_first}u",
          f"static const uint8_t OWN_SLOT[{len(own)}] = {{" + ", ".join(map(str, own)) + "};", ""]
    Path(path).write_text("\n".join(L))
    return npairs, len(packed)


def table(sounds, lst, engines):
    number = {g: n for n, g in enumerate(number_tables(sounds, lst, engines)[0], 1)}
    print(f"{'PLACE':>5} {'#':>4} {'NAME':<13}{'CAT':<6} {'ENGINE':<7}{'IDX':>4} {'PAIRS':>5}  ARP MONO TEXT BAMT BSEED")
    for n, g in enumerate(lst):
        s = sounds[g]
        print(f"{n + 1:>5} {number[g]:>4} {s['name']:<13}{s['cat']:<6} {engines[s['e']]['name']:<7}{s['idx']:>4} {len(s['pairs']):>5}"
              f"  {'ON ' if s['arp'] else '-  '} {'Y' if s['mono'] else '-'}    {'Y' if s['text'] else '-'}    {s['bamt']:>4} {s['bseed'] or 'hash':>5}")
    flagged = [sounds[g]["name"] for g in lst if sounds[g]["text"]]
    print(f"TEXT (DSF_TEXT, TIDE's JOURNEY texture family): {len(flagged)} sounds: {', '.join(flagged)}")


PIN = Path(__file__).resolve().parent / "sound_numbering.pin"
N_PIN = 198                       # places 1 .. 198: shipped (the bank's 128 slots, MIDI programs, the saved sounds' slot numbers): append-only, never moved. Not the number shown: sound_numbers.json


def pin_lines(sounds, lst, engines):
    return [f"{n + 1} {engines[sounds[g]['e']]['name']} {sounds[g]['idx']} {sounds[g]['name']}" for n, g in enumerate(lst[:N_PIN])]


def check_pin(sounds, lst, engines):
    """Finding 10 (audit 2026-11-08): the memory places 1..198 (n, engine, idx, name) equal tools/sound_numbering.pin. A new sound
    goes at the END of duell_sounds.py (a later place, the next idx of its engine); changing the pin is a change of what a user has stored
    and of what a MIDI program calls. The number a sound SHOWS is another table (number_tables), free to change."""
    got = pin_lines(sounds, lst, engines)
    want = PIN.read_text().splitlines()
    want = [x for x in want if x and not x.startswith("#")]
    bad = [(w, g) for w, g in zip(want, got) if w != g]
    if len(got) != len(want) or bad:
        die(f"the memory places 1..{N_PIN} differ from {PIN.name} (append-only): " + (f"first: pinned {bad[0][0]!r}, now {bad[0][1]!r}" if bad else f"{len(got)} sounds, {len(want)} pinned"))


def main(argv):
    data = load_data(Path(__file__).resolve().parent / "duell_sounds.py")
    sounds, lst, engines, cats, idname = build(data)
    if len(argv) > 1 and argv[1] == "--print-pin":
        for line in pin_lines(sounds, lst, engines):
            print(line)
        return
    check_pin(sounds, lst, engines)
    if len(argv) > 1 and argv[1] != "--check":
        n, packed_bytes = emit(argv[1], sounds, lst, engines, cats, idname)
        size = packed_bytes + len(sounds) * 12 + sum(len(s["name"]) + 1 for s in sounds) + NENG_TABLE + 1
        print(f"gen_duell_sounds: {len(sounds)} sounds, {n} pairs, ~{size} B flash -> {argv[1]}")
    else:
        table(sounds, lst, engines)


if __name__ == "__main__":
    main(sys.argv)
