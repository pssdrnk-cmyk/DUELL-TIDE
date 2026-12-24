#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes the tables of docs/PATCH_NUMBERS.md: every factory sound's number, name, engine, type, MIDI bank and program, and the program of each own sound U1 ..
The data: tools/sound_numbers.json (the numbers) and tools/duell_sounds.py in gen_duell_sounds.py's order (the memory places, which the MIDI programs call).
  python tools/patch_numbers.py            writes the tables between the two marks
  python tools/patch_numbers.py --check    exit 1 when the document differs (jam/check_docs.py asks the same)"""
import sys
from pathlib import Path

import gen_duell_sounds as gen

DOC = Path(__file__).resolve().parents[2] / "docs" / "PATCH_NUMBERS.md"
BEGIN, END = "<!-- the tables below are written by felucca-base/tools/patch_numbers.py -->", "<!-- end of the written tables -->"
USER0, BANK = 124, 128              # upreset.c UP_USER0, UP_BANK: slots 124..127 hold no factory sound of their own; the slots of one bank


def own_program(slot):
    """(bank, program) of the sound in a slot, saved or not (ui.c pc_recall, banks 0 and 2)"""
    return (0, slot) if slot < BANK else (2, slot - BANK - gen.N_USER) if slot >= BANK + gen.N_USER else (2, slot - gen.N_USER)


def factory_program(place):
    """(bank, program) that always gives the factory sound of a memory place, from 0 (ui.c pc_recall, banks 3 and 4)"""
    return (3, place) if place < BANK else (4, place - BANK)


def rows():
    """The factory sounds in number order: (number, name, engine, type, bank, program)"""
    sounds, lst, engines, _cats, _idname = gen.build(gen.load_data(str(Path(__file__).resolve().parent / "duell_sounds.py")))
    show, own, save, _first = gen.number_tables(sounds, lst, engines)
    place = {g: k for k, g in enumerate(lst)}
    typ = [t for _name, _eng, t in gen.json.loads(gen.NUMBERS.read_text(encoding="utf-8"))["factory"]]
    fac = [(n + 1, sounds[g]["name"], engines[sounds[g]["e"]]["name"], typ[n], *factory_program(place[g])) for n, g in enumerate(show)]
    return fac, [own_program(k) for k in own[:save]]


def tables():
    fac, own = rows()
    out = [f"## The {len(fac)} factory sounds", "", "| Number | Name | Engine | Type | MIDI bank | Program |", "|---|---|---|---|---|---|"]
    out += [f"| #{n} | {name} | {eng} | {typ} | {b} | {p} |" for n, name, eng, typ, b, p in fac]
    out += ["", f"## Your own sounds, U1 to U{len(own)}", "",
            "Bank and program of the sound saved there, written `bank:program`. Each line has ten places, the first one's number stands in front.", "",
            "| From | " + " | ".join(f"+{k}" for k in range(10)) + " |", "|---" * 11 + "|"]
    for a in range(0, len(own), 10):
        out.append(f"| U{a + 1} | " + " | ".join(f"{b}:{p}" for b, p in own[a:a + 10]) + " |")
    return "\n".join(out) + "\n"


def split(text):
    """(before, the tables, after) of the document"""
    a, b = text.index(BEGIN) + len(BEGIN), text.index(END)
    return text[:a] + "\n\n", text[a:b].strip("\n") + "\n", "\n" + text[b:]


def main():
    text = DOC.read_bytes().decode("utf-8")
    before, now, after = split(text)
    want = tables()
    if "--check" in sys.argv[1:]:
        if now != want:
            sys.exit(f"{DOC.name}: the tables are not what tools/patch_numbers.py writes (run it)")
        return print(f"{DOC.name}: the tables are right")
    DOC.write_bytes((before + want + after).encode("utf-8"))
    print(f"{DOC.name}: written")


if __name__ == "__main__":
    main()
