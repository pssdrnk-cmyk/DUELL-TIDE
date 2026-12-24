#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Document checks that need no build: python3 jam/check_docs.py (from the repository root).

1. The STYLE table of docs/TIDE_GUIDE.md equals STY[] in tide_ui.c (the new-unit default is STY[0]).
2. No document that ships names a workspace path (`work/...`) or a local drive path.
3. docs/PATCH_NUMBERS.md has the tables tools/patch_numbers.py writes: each factory sound's number, name, engine, type, MIDI bank and program, and they are the firmware's.
4. The printed cheat sheet's TIDE rows (the TIDE SETTINGS rows and the AUTO TIDE knobs) carry the same names as docs/TIDE_GUIDE.md and tide_ui.c.
Exit 0 when all hold; each failure is one line."""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "felucca-base", "firmware", "src")
bad = []

# the names of each STY column, in the order of the C table (mode, time idx, wait idx, arc, wash; TURNS went in 1.0.0-b8, VARY, POLY and SYNC (OFFBEAT) in b21)
MODE = {"GM_ONCE": "ONCE", "GM_LOOP": "LOOP", "GM_DRIFT": "DRIFT", "GM_WANDER": "EVOLVE", "GM_JOURNEY": "TRAVEL"}   # (1.0.0-b9, K5: the two modes the unit offers are named EVOLVE and TRAVEL; the enum keeps the old names)
TIME = ["1", "2", "4", "8", "16", "32", "64"]
WAIT = ["OFF", "1", "2", "4", "8", "16"]
ARC = ["OFF", "RISE", "DROP"]
WASH = ["OFF", "LOW", "MID", "HIGH"]
NAMES = ["DUB", "DEEP", "MINIMAL", "AMBIENT", "PEAK", "DRONE"]


def code_styles():
    text = open(os.path.join(SRC, "tide_ui.c"), encoding="utf-8").read()
    m = re.search(r"STY\[6\]\[(?:\d+|STY_N)\]\s*=\s*\{(.*?)\};", text, re.S)
    rows = re.findall(r"\{([^{}]*)\}", m.group(1))
    out = []
    for r in rows:
        v = [x.strip() for x in r.split(",")]
        out.append([MODE[v[0]], TIME[int(v[1])], WAIT[int(v[2])], ARC[int(v[3])], WASH[int(v[4])]])
    return out


def norm(cell):
    return re.sub(r"\s*bars?$", "", cell.replace("**", "").strip())


def doc_styles(path):
    """rows of the table whose first cell is a STYLE name: the guide has one cell of the values (MODE, TIME, WAIT, ARC, wash)"""
    found = {}
    for line in open(os.path.join(ROOT, path), encoding="utf-8"):
        if not line.startswith("|"):
            continue
        cells = [norm(c) for c in line.strip().strip("|").split("|")]
        if cells[0] not in NAMES:
            continue
        vals = cells[1:]
        if len(vals) == 1:
            vals = [norm(c) for c in vals[0].split(", ")]
        found[cells[0]] = vals
    return found


want = code_styles()
for path in ("docs/TIDE_GUIDE.md",):  # the short README (b12) links the guide instead of copying the table
    got = doc_styles(path)
    for i, name in enumerate(NAMES):
        if name not in got:
            bad.append("%s: no STYLE row for %s" % (path, name))
        elif got[name] != want[i]:
            bad.append("%s: STYLE %s is %s, tide_ui.c says %s" % (path, name, got[name], want[i]))

# no workspace or local paths in the documents that ship (history pages are exempt)
for path in glob.glob(os.path.join(ROOT, "**", "*.md"), recursive=True):
    rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
    if rel.startswith(("work/", "docs/audits/", "felucca-base/build", "felucca-base/node_modules")) or "/history/" in rel:   # docs/audits: internal audit records, they name workspace paths
        continue
    for n, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
        if re.search(r"`work/|[(]work/|C:[/]Users|C:[^/a-z ]Users", line):
            bad.append("%s:%d: names a workspace or local path" % (rel, n))



# 3. PATCH_NUMBERS = what tools/patch_numbers.py writes, and that is what the firmware has: each row again from web/editor/layout.json (tests/editordump.c writes it from the C tables;
#    SHOW: the sounds by number, BROWSE: the factory sound of each slot, null at the four slots 124..127)
def patch_numbers():
    import importlib
    import json
    sys.path.insert(0, os.path.join(ROOT, "felucca-base", "tools"))
    pn = importlib.import_module("patch_numbers")
    doc = open(os.path.join(ROOT, "docs", "PATCH_NUMBERS.md"), encoding="utf-8").read()
    if pn.split(doc)[1] != pn.tables():
        bad.append("docs/PATCH_NUMBERS.md: the tables are not what felucca-base/tools/patch_numbers.py writes (run it)")
    lay = json.load(open(os.path.join(ROOT, "felucca-base", "web", "editor", "layout.json"), encoding="utf-8"))
    rows = re.findall(r"^\| #(\d+) \| (.+?) \| (.+?) \| (.+?) \| (\d+) \| (\d+) \|$", doc, re.M)
    if [int(r[0]) for r in rows] != list(range(1, len(lay["SHOW"]) + 1)):
        bad.append("docs/PATCH_NUMBERS.md: %d numbered rows, the firmware has %d factory sounds" % (len(rows), len(lay["SHOW"])))
    for (n, name, eng, _typ, bank, prog), (e, i) in zip(rows, lay["SHOW"]):
        slot = int(prog) + (132 if bank == "4" else 4 if int(prog) >= 124 else 0)
        if (name, eng) != (lay["ENG"][e]["sounds"][i][0], lay["ENG"][e]["name"]) or bank not in "34" or lay["BROWSE"][slot] != [e, i]:
            bad.append("docs/PATCH_NUMBERS.md: #%s %s is not what the firmware shows and plays there" % (n, name))
            break
    return len(lay["SHOW"])


try:
    count = patch_numbers()
except (Exception, SystemExit) as e:  # the generator must run: it is the source of the tables
    count = 0
    bad.append("docs/PATCH_NUMBERS.md: not checked (%s)" % e)
if count:
    for path in ("docs/PATCH_NUMBERS.md", "docs/DOCS_INDEX.md"):
        m = re.search(r"The (\d+) factory sounds", open(os.path.join(ROOT, path), encoding="utf-8").read())
        if not m or int(m.group(1)) != count:
            bad.append("%s: says %s factory sounds, the firmware has %d" % (path, m.group(1) if m else "no count for the", count))

# 4. the cheat sheet's TIDE rows carry the guide's names
def text_of(html):
    return re.sub(r"\s+", " ", re.sub(r"<[^>]+>", "", html)).strip()


def cheat_names(section_title):
    html = open(os.path.join(ROOT, "felucca-base", "web", "cheatsheet", "index.html"), encoding="utf-8").read()
    m = re.search(r"<h2>%s</h2>(.*?)</section>" % re.escape(section_title), html, re.S)
    if not m:
        return None
    out = set()
    for g in re.findall(r'<div class="g">(.*?)</div>', m.group(1), re.S):
        for part in text_of(g).split(" / "):
            out.add(part.strip())
    return out


guide = open(os.path.join(ROOT, "docs", "TIDE_GUIDE.md"), encoding="utf-8").read()
sec3 = guide[guide.index("## 3. TIDE SETTINGS"):guide.index("## 4. MODE")]
sec3 = sec3.split("The KNOBS sets")[0]   # (1.0.0-b9, K1: the KNOBS sets table below the rows has bold names of its own)
guide_rows = set(re.findall(r"^\| \*\*([A-Z0-9+ ]+)\*\* \|", sec3, re.M))
src = open(os.path.join(SRC, "tide_ui.c"), encoding="utf-8").read()
code_rows = set(re.findall(r'"([A-Z ]+)"', re.sub(r"JLK\([^)]*\)", "", re.search(r"JL_NAME\[JL_N\]\s*=\s*\{(.*?)\};", src, re.S).group(1))))   # (JLK(..): a row of the build without HOME as the sound only)
if guide_rows != code_rows:
    bad.append("docs/TIDE_GUIDE.md: TIDE SETTINGS rows %s, tide_ui.c JL_NAME says %s" % (sorted(guide_rows), sorted(code_rows)))
cheat_rows = cheat_names("TIDE: TIDE SETTINGS")
if cheat_rows is None:
    bad.append("cheat sheet: no TIDE SETTINGS section")
else:
    cheat_rows -= {"K1 picks the row"}
    # the cheat sheet may group rows on one line ("ARC / KNOBS"), never rename or drop one
    if cheat_rows != code_rows:
        bad.append("cheat sheet: TIDE SETTINGS rows %s, the rows are %s" % (sorted(cheat_rows), sorted(code_rows)))
guide_knobs = set(re.findall(r"^\| [1-4] \| \*\*([A-Z]+)\*\* \|", guide[guide.index("## 2. AUTO TIDE"):guide.index("## 3. TIDE SETTINGS")], re.M))
cheat_knobs = cheat_names("TIDE: AUTO TIDE")
if cheat_knobs is None:
    bad.append("cheat sheet: no AUTO TIDE section")
else:
    got = {re.sub(r"^K[1-4] ", "", c) for c in cheat_knobs if re.match(r"K[1-4] [A-Z]+$", c)}
    if got != guide_knobs:
        bad.append("cheat sheet: AUTO TIDE knobs %s, the guide says %s" % (sorted(got), sorted(guide_knobs)))

for b in bad:
    print("FAIL", b)
print("docs check: %s" % ("FAILED (%d)" % len(bad) if bad else "ok"))
sys.exit(1 if bad else 0)
