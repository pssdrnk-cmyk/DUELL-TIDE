#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""tools/gen_duell_sounds.py number_tables (b24): the numbers on the screen come from tools/sound_numbers.json, looked up by name. The list as it is builds; a sound that is
missing, twice, unknown, on another engine or of another type, a type in two runs, a place of the player's twice or in the wrong room of the store: the build stops and says
which one. And the list is what the owner decided: the types' runs, the last eight.   python3 -I tests/numbers_gen_test.py"""
import copy
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
spec = importlib.util.spec_from_file_location("gen", ROOT / "tools" / "gen_duell_sounds.py")
gen = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gen)

fails = 0


def check(what, ok):
    global fails
    print("numbers_gen: %-110s %s" % (what, "ok" if ok else "FAIL"))
    fails += 0 if ok else 1


sounds, lst, engines, cats, idname = gen.build(gen.load_data(str(ROOT / "tools" / "duell_sounds.py")))
D = json.loads((ROOT / "tools" / "sound_numbers.json").read_text(encoding="utf-8"))


def refused(change, *words):
    """the list with `change` made to it: the generator stops, and its message holds the words"""
    d = copy.deepcopy(D)
    change(d)
    try:
        gen.number_tables(sounds, lst, engines, d)
    except SystemExit as e:
        if all(w in str(e.code) for w in words):
            return True
        print("numbers_gen:   said: %s" % e.code)
    return False


show, own, save, first = gen.number_tables(sounds, lst, engines)
check("the list as it is: every factory sound once, 192 places of the player's, 150 to save, U26 the first new one",
      sorted(show) == list(range(len(sounds))) and len(show) == 188 and len(own) == 192 and (save, first) == (150, 25))
check("  #n is the sound the list names n-th", [sounds[g]["name"] for g in show] == [f[0] for f in D["factory"]])
runs = {}
for n, g in enumerate(show, 1):
    runs.setdefault(sounds[g]["cat"], []).append(n)
check("  the types' runs", {t: (v[0], v[-1], len(v)) for t, v in runs.items()} == {
    "BASS": (1, 24, 24), "ACID": (25, 32, 8), "LEAD": (33, 54, 22), "PAD": (55, 91, 37), "PLUCK": (92, 112, 21), "KEYS": (113, 151, 39), "FX": (152, 188, 37)})
check("  the last eight kept their numbers, #181 .. #188", [f[0] for f in D["factory"][180:]] == ["NIGHT STREET", "FLYOVER", "BLACK TIDE", "WHALE CALL", "SONAR ROOM", "WHISTLERS", "NOBODY", "ENDLESS"])

F = D["factory"]
check("a wrong name stops the build and is named", refused(lambda d: d["factory"][4].__setitem__(0, "BEEHIVE"), "#5", "BEEHIVE"))
check("a sound left out", refused(lambda d: d["factory"].pop(56), "no number for", F[56][0]))
check("a sound twice", refused(lambda d: d["factory"].insert(57, list(F[56])), F[56][0], "#57", "#58"))
check("a sound on another engine", refused(lambda d: d["factory"][0].__setitem__(1, "WAVE"), "#1", F[0][0], "WAVE"))
check("a sound of another type", refused(lambda d: d["factory"][0].__setitem__(2, "LEAD"), "#1", F[0][0], "LEAD"))


def swap(a, b):
    def f(d):
        d["factory"][a], d["factory"][b] = d["factory"][b], d["factory"][a]
    return f


check("two sounds of different types changed over: a type in two runs", refused(swap(23, 24), "unbroken run"))
check("a place of the player's twice", refused(lambda d: d["own"].__setitem__(3, d["own"][4]), "own"))


def far(d):
    d["own"][149], d["own"][191] = d["own"][191], d["own"][149]


check("a place past the store's room among the 150", refused(far, "own_save"))
print("numbers_gen: %s" % ("FAILED (%d)" % fails if fails else "all ok"))
sys.exit(1 if fails else 0)
