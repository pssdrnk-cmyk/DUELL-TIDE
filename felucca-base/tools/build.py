#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build Felucca: the app, the update loader and an installable .fwsc package.

  tools/build.py [--release]

Outputs in build/: felucca.bin (app), loader/ota.bin (update loader),
and the package, named from TIDE's version (TIDE_VERSION): tide-beta-1.0.0-b12.fwsc for a beta, tide-stable-1.0.0.fwsc for a release
(b12: the names the GitHub releases and the installer use; DUELL's duell-<VERSION>.fwsc before). A release build (--release) also writes
a folder release-tide-<TIDE version>/ with the package, the app, SHA256SUMS and the licence files (DUELL 0.2.9: no sample data, no sample
attribution any more); the device
reports the version of the VERSION file at the DUELL root ("DUELL 1.1") on the wire; ABOUT shows the TIDE version from TIDE_VERSION, or DUELL_TIDE_ID
(identity FM-1_901). Every build also writes tide-latest.fwsc (the same bytes) and tide-version.json {"version": "1.0.0-b12", "duell": "1.1"}.
See BUILDING.md for the toolchain and the SDK.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.

Compiler flags (DUELL bench builds; the defaults are unchanged): FELUCCA_OPT replaces the app's "-Os" (e.g. "-O2 -mcpu=r3 -mfprev1 -flto";
the update loader always keeps -Os), FELUCCA_LLVM adds -mllvm options (e.g. "-pi32v2-enable-simd=true"; with -flto they go to the
link's LLVM plugin instead). -flto: felucca.o is LLVM bitcode, linked through the toolchain's LLVMgold.so with the same -O level and
-mcpu. DUELL_VELO_CAPTURE=1 (only with FELUCCA_CDC=1, never --release; the velocity capture build, src/velocap.h and velocap.c, docs/VELO_CSV.md) sends the
raw key readings over the USB serial console; it is never in a release or a normal test build. BENCH_TAG (with DUELL_BENCH=1, DUELL_TEST_MODE=1): the device shows "DUELL <VERSION> bench <TAG>" and the package is
tide-<TIDE version>-bench-<TAG>.fwsc (no tide-latest.fwsc / tide-version.json then: a bench package is never the latest).
DUELL_BENCH=1 builds MENU > SYSTEM > BENCH (src/bench.c, docs/BENCH_GUIDE.md; bench suite stage 0: e.g. BENCH_TAG=BENCHC0 with
DUELL_RAMPLACE=1). DUELL_CORE1_PROBE=1 (BENCH-B's core 1 probe) is not in this line (core.h stops such a build).
DUELL_TWOCORE (default 1 in every non-bench build since 1.0, with DUELL_RAMPLACE=1; 0 = one core; not with DUELL_CORE1_PROBE): the second core plays part 2, started at every power-on and left alone for the session after a fault (docs/TWOCORE_STAGE1.md, CPU_PLAN.md).
DUELL_HOTRAM (default 3 in every build since 0.2.14; 0 = all in flash; 1, 2, 4..8 need a BENCH_TAG: the experiment builds R1..R8; 4..6 are R3 without some functions, 7 = group 1 only padded to R3's size, 8 = R3 without group 1): the functions of tools/hot_fns.py's groups 1..n run from RAM:
felucca.c is compiled as always, their sections .text.<name> are renamed .hotx.<name> in felucca_hot.o, and the link uses
firmware/app_hot.ld instead of app.ld (the RAM code block at the top of RAM, in call reach of the flash); the no-calls rule of
.ram_text then covers the flash driver only (below _hot_start), and tools/elfcheck.py checks the block.

DUELL_RAMPLACE=1 (two-core stage 1a; needs a BENCH_TAG and DUELL_HOTRAM 3): part 2's voice code in two unused RAM ranges, link-time only
(tools/ram_place.py): the functions of tools/ram_fns_x.py go to range X (0x01C00000, .ramx.*), those of tools/ram_fns_z.py to range Z
(after the pool, .ramz.*); the link uses firmware/app_ram.ld; -DDUELL_RAMPLACE=1 builds in the start-up copy and check (src/ramplace.c),
the wider PC window (hal/fm1_guard.h) and ABOUT's RAM CODE line. tools/elfcheck.py check_ramplace checks the result. Unset: nothing of it.

Every build (device, test, bench, release) ends with the start-up layout check (tools/elfcheck.py: the .noinit objects
whole and of their C size, no LTO-split "bootguard.0", the .noinit size, the entry point, the app slot) and the reach of
every direct call of the link (ram_place.call_sites, elfcheck.check_calls); it only reads the ELF and the objects, the package
bytes are unchanged.
"""
import argparse
import bisect
import hashlib
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

if os.environ.get("DUELL_BENCH") != "1":        # DUELL 1.0: a release (or any non-bench) build runs part 2 on core 1 by default (the automatic one-core fallback is in twocore.c);
    os.environ.setdefault("DUELL_TWOCORE", "1")  # DUELL_TWOCORE=0 / DUELL_RAMPLACE=0 in the environment give the one-core build (the reference of the tests); set before the
    os.environ.setdefault("DUELL_RAMPLACE", "1") # tools imported below read the environment at import (tools/ram_place.py, hot_fns.py)
    os.environ.setdefault("DUELL_HOTRAM", "3")
    os.environ.setdefault("FELUCCA_UAC_48K", "0")   # TIDE B14 (owner 16 Nov, ROADMAP Later 37): the USB audio input at 44.1 kHz only, +4,404 B of flash; FELUCCA_UAC_48K=1 gives 48 kHz back
    os.environ.setdefault("AUDIO_RING", "1")        # B15 (owner 17 Nov: +2.9 ms latency approved): render one half ahead (audio.c AUDIO_RING); AUDIO_RING=0 gives the old ping-pong

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import bootpack  # noqa: E402
import elfcheck  # noqa: E402
import stack_depth  # noqa: E402
import hot_reach  # noqa: E402
import hot_fns  # noqa: E402
import ram_place  # noqa: E402
import fm1pkg_make  # noqa: E402
import lz4blk  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function"]
if os.environ.get("DUELL_WERROR") == "1":   # DUELL_WERROR=1: a compiler warning fails the build (a gate for CI; the default build only prints them)
    CFLAGS.append("-Werror")
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_900"                # package identity; release builds are FM-1_9XY
VERSION = None                      # unused: the version string comes from build/gen/duell_version.h (the VERSION file)


def read_version():
    """the single source of truth: DUELL/VERSION (0.MINOR.BUILD)"""
    v = (SRC.parent / "VERSION").read_text().strip()
    if not re.fullmatch(r"0\.\d+\.\d+|[1-9]\d*\.\d+|[1-9]\d*\.\d+\.\d+-(?:test|velocapture)\d+", v):   # DUELL 1.1: 1.1.0-testN, N counts up with each distinct build
        raise SystemExit(f"build: {SRC.parent / 'VERSION'} must hold 0.MINOR.BUILD or MAJOR.MINOR (1.0), found {v!r}")
    return v


def tide_version():
    """TIDE's own version: the one line of TIDE_VERSION at the repository root (1.0.0-b1 = a beta; 1.0.0 = a release)"""
    p = SRC.parent / "TIDE_VERSION"
    v = p.read_text().strip() if p.is_file() else ""
    if not re.fullmatch(r"\d{1,2}\.\d{1,2}\.\d{1,2}(?:-b\d{1,2})?", v):
        raise SystemExit(f"build: {p} must hold MAJOR.MINOR.PATCH or MAJOR.MINOR.PATCH-bN (1.0.0, 1.0.0-b1), found {v!r}")
    return v


def tide_is_release(v):
    """True when this tree is exactly the release v: clean tracked files, and HEAD is the commit of the tag tide-<v>.
    Anything else (changes, other commit, tag not made yet, no git, a snapshot inside another repository) is not."""
    try:
        git = lambda *c: subprocess.run(["git", *c], cwd=SRC, capture_output=True, text=True, check=True).stdout.strip()
        if (Path(git("rev-parse", "--show-toplevel")) / "felucca-base").resolve() != SRC:
            return False
        return git("rev-parse", "HEAD") == git("rev-parse", "--verify", "-q", f"refs/tags/tide-{v}^{{commit}}") and not git("status", "--porcelain", "--untracked-files=no")
    except Exception:
        return False


def tide_id():
    """the build id ABOUT shows next to the version: DUELL_TIDE_ID (any text), else TIDE_VERSION, with a trailing "+" unless the tree is exactly that release"""
    v = os.environ.get("DUELL_TIDE_ID")
    if v is None:
        v = tide_version()
        if not tide_is_release(v):
            v += "+"
    if not re.fullmatch(r"[A-Za-z0-9.+-]{1,10}", v):
        raise SystemExit(f"build: the TIDE build id must be 1 to 10 of A-Z a-z 0-9 . + - (ABOUT has room for that), found {v!r}")
    return v


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not ((Path(tc) / "pi32v2" / "bin" / "clang").exists() or (Path(tc) / "bin" / "clang.exe").exists()):
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain (the directory with pi32v2/ and common/; "
                         "see tools/get_toolchain.sh) or at the Windows toolchain's pi32 directory (bin/clang.exe)")
    return Path(tc).resolve()


# JAM: the Windows toolchain keeps every tool in one bin/ directory, under its own names
WIN_TOOLS = {"pi32v2/bin/clang": "clang.exe", "pi32v2/bin/ld": "pi32v2-ld.exe",
             "common/bin/objcopy": "llvm-objcopy.exe", "common/bin/objdump": "llvm-objdump.exe"}


def windows_toolchain():
    return platform.system() == "Windows" and (toolchain() / "bin" / "clang.exe").exists()


# The app is built with the open pi32v2-llvm (clang, ld.lld, llvm-objcopy, llvm-objdump; tools/get_open_toolchain.sh) since TIDE
# 1.4.0-b17: 26 KB less flash, the same sound to the bit, less load on the unit (docs/DEVELOPING.md). The update loader stays with
# JieLi's compiler, so both toolchains are needed. FELUCCA_TOOLCHAIN=jieli: the app with JieLi's too, as every build before b17.
TOOLCHAIN = os.environ.get("FELUCCA_TOOLCHAIN", "open")
if TOOLCHAIN not in ("open", "jieli"):
    raise SystemExit(f"build: FELUCCA_TOOLCHAIN is open or jieli, found {TOOLCHAIN!r}")
OPEN = TOOLCHAIN == "open"
OPEN_REV = "3f7699382a22adfd05226322ca4dcc31869b5a3e"  # pi32v2-llvm 23.1.8-5, the one version tried on a unit: another one is a new trial
OPEN_DROP = ("-mfprev1", "-integrated-as")          # JieLi's flags the open clang has no use for
OPEN_TOOLS = {"pi32v2/bin/clang": "clang", "pi32v2/bin/ld": "ld.lld", "common/bin/objcopy": "llvm-objcopy", "common/bin/objdump": "llvm-objdump"}


def open_exe(name):
    exe = Path(os.environ.get("FELUCCA_OPEN_TC") or Path.home() / ".jieli" / "open" / "bin") / (name + (".exe" if platform.system() == "Windows" else ""))
    if not exe.is_file():
        raise SystemExit(f"build: no pi32v2-llvm at {exe} (tools/get_open_toolchain.sh fetches it; FELUCCA_OPEN_TC: its bin/)")
    return exe


def open_version():
    """the open compiler is the pinned one, or the build stops"""
    out = subprocess.run([str(open_exe("clang")), "--version"], capture_output=True, text=True).stdout
    if OPEN_REV not in out:
        raise SystemExit(f"build: another pi32v2-llvm than the pinned {OPEN_REV[:12]}:\n{out}")


def open_cmd(tool, rel):
    exe = open_exe(OPEN_TOOLS[tool])
    args = [a for a in rel if a not in OPEN_DROP]
    if tool == "pi32v2/bin/clang":
        args += os.environ.get("FELUCCA_OPEN_CFLAGS", "").split()      # every unit, the size pass's IR too
        if any(str(a).endswith(".c") for a in args):
            args.append("-DFELUCCA_OPEN=1")
    if tool == "common/bin/objdump":
        args = ["--mcpu=r3", *[a for a in args if not a.startswith("-mcpu=")]]
    if tool == "pi32v2/bin/ld":
        args += os.environ.get("FELUCCA_OPEN_LDFLAGS", "").split()
    return [os.path.abspath(exe), *args]        # (never resolve(): on Linux ld.lld is a link to lld, which goes by the name it is called with)


def open_dis(text, syms):
    """llvm-objdump -d's text in the form the checks read (JieLi's objdump's): a label "name:" alone on its line (local .L labels
    inside a function dropped: they start no function), "call / goto N <name : address >" with the absolute target (address +
    length + N), and on a 4 or 6 byte constant load the value in decimal with "<name : value >" (the nearest symbol at or below):
    check()'s ROM-address test and tools/hot_reach.py's taken function addresses are read from that."""
    table = [(int(m[1], 16), m[2], int(m[3], 16), m[4]) for m in
             re.finditer(r"^([0-9a-f]+) .{7} (\S+)\t([0-9a-f]+) (?:\.hidden )?(\S+)$", syms, re.M)]
    named = sorted((a, n) for a, sec, _, n in table if sec != "*ABS*" and not n.startswith(".L"))
    at = [a for a, _ in named]
    fns = sorted((a, a + size) for a, _, size, _ in table if size)

    def inside(a):
        i = bisect.bisect_right(fns, (a, 1 << 40)) - 1
        return i >= 0 and fns[i][0] < a < fns[i][1]

    def ref(v):
        i = bisect.bisect_right(at, v) - 1
        return f"<{named[i][1] if i >= 0 else '0'} : {v:x} >"
    label = re.compile(r"^([0-9a-f]+) <([^>]+)>:$")
    line = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
    branch = re.compile(r"\b(call|goto) (-?(?:0x[0-9a-fA-F]+|\d+))(?: <[^<>]*>)?\s*$")
    load = re.compile(r"^(\w+) = (-?(?:0x[0-9a-fA-F]+|\d+))\s*$")
    # the switch tables: "rA = TABLE; rB = [rA+rN<<2]; goto rB", then words, each a target in the function. They are data, and one word
    # may read as a call: the table runs up to the lowest target after it
    rows = [(int(m[1], 16), bytes.fromhex(m[2]), m[3].split("#")[0].strip()) for m in map(line.match, text.splitlines()) if m]
    mem = {a + i: b for a, raw, _ in rows for i, b in enumerate(raw)}
    data = set()
    for k, (a, raw, ins) in enumerate(rows):
        if not re.fullmatch(r"goto r\d+", ins):
            continue
        for _, _, prev in rows[max(k - 4, 0):k]:
            m = load.match(prev)
            t = int(m[2], 0) & 0xFFFFFFFF if m else 0
            if not a < t <= a + 8:
                continue
            p, end = t, 1 << 40
            while p < end and p in mem:
                w = int.from_bytes(bytes(mem.get(p + i, 0) for i in range(4)), "little")
                if t < w:
                    end = min(end, w)
                data.update(range(p, p + 4))
                p += 4
    out = []
    for ln in text.splitlines():
        m = label.match(ln)
        if m:
            if not (m[2].startswith(".L") and inside(int(m[1], 16))):
                out += ["", f"{m[2]}:"]
            continue
        m = line.match(ln)
        if not m:
            out.append(ln)
            continue
        addr, raw, ins = int(m[1], 16), m[2], m[3].split("#")[0].strip()   # (llvm-objdump ends some lines with an empty "#" comment)
        size = len(raw.split())
        if addr in data:
            out.append(f" {addr:x}:    {raw:<18}\t.word")
            continue
        b, ld = branch.search(ins), load.match(ins)
        if b:
            ins = f"{ins[:b.start()]}{b[1]} {int(b[2], 0)} {ref((addr + size + int(b[2], 0)) & 0xFFFFFFFF)}"
        elif ld and size >= 4:
            v = int(ld[2], 0)
            ins = f"{ld[1]} = {v} {ref(v & 0xFFFFFFFF)}"
        out.append(f" {addr:x}:    {raw:<18}\t{ins}")
    return "\n".join(out) + "\n"


def use_docker():
    native = (platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")) or windows_toolchain()
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if OPEN and not any(isinstance(a, Path) and LDR in a.parents for a in args):      # (the update loader: JieLi's)
        cmd = open_cmd(tool, rel)
    elif use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    elif windows_toolchain():
        cmd = [str(toolchain() / "bin" / WIN_TOOLS[tool]), *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers (UI fonts, icons, keycaps, palettes, tables, factory sounds and multis; DUELL 0.2.9: no samples)"""
    GEN.mkdir(parents=True, exist_ok=True)
    for old in ("felucca_font.h", "felucca_icons.h", "felucca_samples.h"):   # headers of the bitmap font and icon atlas, the samples (0.2.9)
        (GEN / old).unlink(missing_ok=True)
    tools = SRC / "tools"
    cmds = [[tools / "gen_version.py", GEN / "duell_version.h"],   # the VERSION file -> DUELL_VERSION, DUELL_VERSION_STR
            [tools / "gen_aa_font.py", GEN / "ui_fonts.h", "--preset", "barlow"],
            [tools / "gen_aa_icons.py", GEN / "ui_icons.h"],
            [tools / "gen_aa_keycaps.py", GEN / "ui_keycaps.h"],
            [tools / "gen_ui_palettes.py", GEN / "ui_palettes.h"],
            [tools / "gen_splash_logo.py", GEN / "splash_logo.h"],   # the splash lockup mask (assets/splash_logo.svg)
            [tools / "gen_tables.py", GEN / "felucca_tables.h"],
            [tools / "gen_fm6_patches.py", GEN / "felucca_fm6.h"],
            [tools / "gen_duell_sounds.py", GEN / "duell_sounds.h"],   # DUELL factory sounds (tools/duell_sounds.py)
            [tools / "gen_midi_map.py", GEN / "midi_map_defaults.h"],   # the shipped MIDI map (docs/MIDI_MAP_DEFAULTS.csv; cloud job C: gen_only.py had it, this list did not)
            [tools / "gen_duell_multis.py", GEN / "duell_multis.h"]]  # DUELL factory multis M01..M04 (tools/factory_multis); M13..M16 too with DUELL_TEST_MODE=1 (env, as the -D below)
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def ldr_screen():
    """DUELL_LOADER_SCREEN=0: the loader without its screen (firmware/loader/ldr_screen.c compiles to nothing), the package named -noscreen"""
    return os.environ.get("DUELL_LOADER_SCREEN", "1") != "0"


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, "-Ifirmware/hal", "-Ifirmware/src", f"-DLDR_SCREEN={1 if ldr_screen() else 0}"]
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

def hotram():
    """DUELL_HOTRAM: 3 by default, in every build (0.2.14: R3, tools/hot_fns.py groups 1..3, the hottest audio functions run from RAM;
    DUELL_HOTRAM=0 builds the all-flash layout for a comparison). 1..2 and 4..8: the bench builds R1..R8 (hot_fns.WITHOUT / ONLY / PAD)"""
    v = os.environ.get("DUELL_HOTRAM", "3")
    if v not in ("0", "1", "2", "3", "4", "5", "6", "7", "8"):
        raise SystemExit(f"build: DUELL_HOTRAM {v!r}: 0..8")
    return int(v)


def ramplace():
    """DUELL_RAMPLACE: 1 = the two-core stage 1a RAM placement (tools/ram_place.py, firmware/app_ram.ld); unset or 0: none"""
    v = os.environ.get("DUELL_RAMPLACE", "0")
    if v not in ("0", "1"):
        raise SystemExit(f"build: DUELL_RAMPLACE {v!r}: 0 or 1")
    return v == "1"


def app_ld():
    """the app's linker script: app.ld, or app_hot.ld for a DUELL_HOTRAM build, app_ram.ld for DUELL_RAMPLACE=1"""
    if ramplace():
        return FW / "app_ram.ld"
    return FW / ("app_hot.ld" if hotram() else "app.ld")


def app_objs():
    """the app link's objects (build_app): crt0, the vectors, the interrupt entries and felucca.o as placed (hot set, ranges X / Z)"""
    main = "felucca_ram.o" if ramplace() else "felucca_hot.o" if hotram() else "felucca.o"
    return [OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / main]


def ld_regions():
    """the app linker script's MEMORY regions (app_ld()): name -> (origin, length)"""
    regs = {}
    for m in re.finditer(r"^\s*(\w+)\s*\([rwx]+\)\s*:\s*ORIGIN\s*=\s*(\w+),\s*LENGTH\s*=\s*(\w+)",
                         app_ld().read_text(), re.M):
        n = m.group(3)
        regs[m.group(1)] = (int(m.group(2), 0), int(n[:-1], 0) * 1024 if n.endswith("K") else int(n, 0))
    return regs


# none. (b25 tried -global-merge-ignore-single-use=false -pi32v2-merge-max-offset=31: 2,212 B less flash, but 1 to 4 points more load on the
# unit in every one of 21 sound pairs, 24 December; without it the load is that of 1.4.0-b15. Measure on the unit before using it again)
LLVM_DEFAULT = ""


def opt_flags():
    """the app's optimisation flags: FELUCCA_OPT (default -Os) and FELUCCA_LLVM (-mllvm options)"""
    opt = os.environ.get("FELUCCA_OPT", "").split() or ["-Os"]
    llvm = os.environ.get("FELUCCA_LLVM", LLVM_DEFAULT).split()
    return opt, llvm


def opt_cpu(opt):
    return next((f.split("=", 1)[1] for f in opt if f.startswith("-mcpu=")), None)


def bench_tag():
    t = os.environ.get("BENCH_TAG", "")
    if t and not re.fullmatch(r"[A-Z0-9][A-Z0-9-]{0,6}", t):
        raise SystemExit(f"build: BENCH_TAG {t!r}: 1..7 of A-Z 0-9 -")
    if t and os.environ.get("DUELL_BENCH") != "1":
        raise SystemExit("build: BENCH_TAG needs DUELL_BENCH=1 (and DUELL_TEST_MODE=1)")
    if os.environ.get("DUELL_CORE1_PROBE") == "1" and not t:
        raise SystemExit("build: DUELL_CORE1_PROBE=1 is a bench build: set BENCH_TAG (and DUELL_BENCH=1, DUELL_TEST_MODE=1)")
    if os.environ.get("DUELL_TWOCORE") == "1" and os.environ.get("DUELL_CORE1_PROBE") == "1":
        raise SystemExit("build: DUELL_TWOCORE=1 and DUELL_CORE1_PROBE=1 both drive core 1: one at a time")
    if hotram() not in (0, 3) and not t:
        raise SystemExit("build: DUELL_HOTRAM 1, 2, 4..8 are bench builds: set BENCH_TAG (and DUELL_BENCH=1, DUELL_TEST_MODE=1)")
    if ramplace() and hotram() != 3:
        raise SystemExit("build: DUELL_RAMPLACE=1 needs the hot layout: DUELL_HOTRAM 3")
    return t


def build_app():
    opt, llvm = opt_flags()
    lto = "-flto" in opt
    base = [g for f in CFLAGS for g in (opt if f == "-Os" else [f])] + [a for o in ([] if lto else llvm) for a in ("-mllvm", o)]
    flags = [*base, "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen"]
    tag = bench_tag()
    if tag:
        flags += [f'-DBENCH_TAG="{tag}"', f'-DBENCH_FLAGS="{" ".join(opt + llvm)}"',
                  f'-DFELUCCA_VERSION="DUELL {read_version()} bench {tag}"']
    for flag in ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_OTA_RAMONLY", "FELUCCA_CDC",
                 "FELUCCA_UART", "FELUCCA_UAC", "FELUCCA_UAC_TONE", "FELUCCA_UAC_48K", "FELUCCA_ICONS",
                 "FELUCCA_CDC_DEFAULT", "DUELL_TEST_MODE", "DUELL_BENCH", "DUELL_CORE1_PROBE", "DUELL_TWOCORE", "DUELL_RAMPLACE", "DUELL_MEASURE",
                 "DUELL_TIDE", "DUELL_K4", "AUDIO_RING"):   # (DUELL_TIDE=0: plain DUELL, no JAM code; firmware/src/tide.h. DUELL_K4=0: TIDE without the reverb job on core 1, twocore.h TCB_ON)
        v = os.environ.get(flag)    # unset: the default in firmware/src/felucca.c (DUELL_TEST_MODE: core.h, 0 = release: no TEST screen, no M13..M16)
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    v = os.environ.get("DUELL_NOTES_STEP")    # TIDE 1.0.0-b6 N1 (firmware/src/budget.h): the NOTES limit step of a unit-sweep build; every other build keeps the branch's default
    if v:
        if v not in ("72", "76", "80", "84"):
            raise SystemExit(f"build: DUELL_NOTES_STEP={v}: one of 72, 76, 80, 84")
        if os.environ.get("DUELL_TEST_MODE") != "1":
            raise SystemExit("build: DUELL_NOTES_STEP is for test-mode builds (DUELL_TEST_MODE=1): a release build has the branch's default step")
        flags.append(f"-DDUELL_NOTES_STEP={v}")
    v = os.environ.get("DUELL_LCD_BAUD")    # TIDE 1.0.0-b6 (lcdspeed): the LCD's SPI1 divider, src/lcd.c LCD_BAUD (lsb 60 MHz / (BAUD + 1): 4 = 12 MHz; 2 = 20 MHz, the default since b6; 1 = 30 MHz;
    if v:                                       # the ST7789V takes a serial write clock up to ~62 MHz, tSCYCW 16 ns). For test-mode builds tried on the unit; a release keeps lcd.c's default
        if v not in ("1", "2", "3", "4"):
            raise SystemExit(f"build: DUELL_LCD_BAUD={v}: one of 1 (30 MHz), 2 (20 MHz), 3 (15 MHz), 4 (12 MHz)")
        if os.environ.get("DUELL_TEST_MODE") != "1":
            raise SystemExit("build: DUELL_LCD_BAUD is for test-mode builds (DUELL_TEST_MODE=1): a release has lcd.c's default")
        flags.append(f"-DLCD_BAUD={v}u")
    if os.environ.get("DUELL_PRESETS") != "1":   # Felucca's engine preset tables (engine_t.presets): no firmware code reads them (sounds.c's factory sounds replaced them), only the host tests do
        flags.append("-DDUELL_PRESETS=0")
    v = os.environ.get("DUELL_VELO", "1")   # KEY SENSE (key velocity and aftertouch, sense.c): ON in every build since 0.2.30 (owner, 2026-10-21; before: developer builds only, build.py passed nothing and felucca.c's default 0 held).
    if v in ("0", "1"):                     # DUELL_VELO=0 in the environment builds the old velocity-free shape (host tests compile without the switch: felucca.c's default stays 0)
        flags.append(f"-DDUELL_VELO={v}")
    if os.environ.get("DUELL_VELO_CAPTURE") == "1":   # the raw key readings over the USB serial console (src/velocap.h, velocap.c): a developer build ONLY
        if os.environ.get("FELUCCA_CDC") != "1" or os.environ.get("DUELL_VELO", "1") != "1" or "--release" in sys.argv:
            raise SystemExit("build: DUELL_VELO_CAPTURE=1 is a developer build: FELUCCA_CDC=1 (the USB serial console) and DUELL_VELO on, never --release")
        flags.append("-DDUELL_VELO_CAPTURE=1")
    v = os.environ.get("FELUCCA_HANDSKIP", "1")     # firmware/src/morph.c (Later 9): 1 = a hand- or MIDI-moved morph fader blends every other block, as a GLIDE's does; unset or 1: every other block (ON in the rc3.1 package, 0 turns it off; host tests compile without it)  [was: unset or 0: every block (the default until the unit sweep)
    if v in ("0", "1"):
        flags.append(f"-DFELUCCA_HANDSKIP={v}")
    if os.environ.get("DUELL_WAVE_ROWS", "1") == "1":   # ROADMAP Later 21: the wave page sends only the screen rows that changed (ui_scope.c wl_rows); ON by default since the rc3.1 package (0 turns it off), +188 B
        flags.append("-DWL_ROWS_DIFF=1")
    v = os.environ.get("DUELL_HOME", "2")   # firmware/src/tide.h TIDE_HOME (b22): HOME as the sound (2, the default there too); 0: the MORPH page of before
    if v in ("0", "2"):
        flags.append(f"-DTIDE_HOME={v}")
    v = os.environ.get("DUELL_GLOW", "3")   # firmware/src/ui_scope.c WL_GLOW (b22): the wave's front line glows, 1 subtle, 2 medium, 3 strong (the default there too); 0: no glow
    if v in ("0", "1", "2", "3"):
        flags.append(f"-DWL_GLOW={v}")
    v = os.environ.get("FELUCCA_USB_LAYOUT")   # firmware/src/usb.c: how the USB composite presents itself (#67), 0..3
    if v in ("0", "1", "2", "3"):
        flags.append(f"-DFELUCCA_USB_LAYOUT={v}")
    v = os.environ.get("FELUCCA_MOVECOST", "1")     # firmware/src/core.h (Later 10 + 13): 1 = a part's morph costs charged only while a transition moves, the INSERT dip's blend in 1/256 steps; unset or 0: as before (the default until the unit sweep)
    if v in ("0", "1"):
        flags.append(f"-DFELUCCA_MOVECOST={v}")
    v = os.environ.get("FELUCCA_GUARDS", "1")     # firmware/src/core.h (b10 round 7): 1 = morph_xrest and vs_block run only when their inputs are live (same sound, bit for bit); 0 = every block as before
    if v in ("0", "1"):
        flags.append(f"-DFELUCCA_GUARDS={v}")
    v = os.environ.get("DUELL_BUILD_DATE")   # ABOUT's date ("Nov  1 2026", __DATE__'s form): unset, the day of the build
    if not v and "--release" in sys.argv:    # a release carries the date of its commit, so a rebuild of the same commit is byte-identical
        try:
            d = subprocess.run(["git", "log", "-1", "--format=%cd", "--date=format:%Y %m %d"], cwd=SRC, capture_output=True, text=True, check=True).stdout.split()
            v = "%s %2d %s" % ("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()[int(d[1]) - 1], int(d[2]), d[0])
        except Exception:
            v = None                          # (no git: the day of the build, as before)
    if v and re.fullmatch(r"[A-Z][a-z]{2} [ 123]\d \d{4}", v):
        flags.append(f'-DDUELL_BUILD_DATE="{v}"')
    v = tide_id()                            # ABOUT's build id: DUELL_TIDE_ID, else the TIDE version ("+" when the tree is not exactly the tagged release)
    if v:
        flags.append(f'-DDUELL_TIDE_ID="{v}"')
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    # felucca.c goes to LLVM IR without the optimizer, the main-loop functions (UI, stores, editor) are
    # marked minsize (tools/size_fns.py), then the IR is compiled at -Os. FELUCCA_SIZE=0: -Os everywhere
    size = os.environ.get("FELUCCA_SIZE") != "0"
    cmain = (("cc", *flags, "-S", "-emit-llvm", "-Xclang", "-disable-llvm-optzns", "-c",
              FW / "src" / "felucca.c", "-o", OUT / "felucca.ll") if size else
             ("cc", *flags, "-c", FW / "src" / "felucca.c", "-o", OUT / "felucca.o"))
    tc_all(("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
           ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
           ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
           cmain)
    if size:
        subprocess.run([sys.executable, SRC / "tools" / "size_fns.py", OUT / "felucca.ll", OUT / "felucca_size.ll"],
                       check=True)
        tc("cc", *[f for f in flags if not f.startswith(("-I", "-D", "-W"))], "-c",
           OUT / "felucca_size.ll", "-o", OUT / "felucca.o")
    obj = OUT / "felucca.o"
    if hotram():                    # DUELL_HOTRAM: the hot functions' sections renamed for app_hot.ld (tools/hot_fns.py)
        data, done, missing = hot_fns.hot_place(obj.read_bytes(), hotram())
        obj = OUT / "felucca_hot.o"
        obj.write_bytes(data)
        print(f"hotram:  level {hotram()}: {len(done)} functions to RAM" +
              (f"; inlined on the device (no section, they go with their callers): {', '.join(missing)}" if missing else ""))
    if ramplace():                  # DUELL_RAMPLACE: ranges X and Z (tools/ram_place.py), after the hot set
        data, done, missing = ram_place.place(obj.read_bytes())
        if missing:
            raise SystemExit(f"ramplace: no section of their own (inlined on the device; take them off the lists): {', '.join(missing)}")
        perr, pnotes = ram_place.check_object(data, hot_fns.names(hotram()))
        for n in pnotes:
            print(f"ramplace: {n}")
        if perr:
            raise SystemExit("ramplace: " + "; ".join(perr))
        obj = OUT / "felucca_ram.o"
        obj.write_bytes(data)
        print(f"ramplace: {len(done['X'])} functions to range X, {len(done['Z'])} to range Z")
    elf = OUT / "felucca.elf"
    plugin = []
    if lto:                         # felucca.o is bitcode: the LLVM plugin optimises and generates it at the link
        level = next((f[2:] for f in opt if re.fullmatch(r"-O[0-3sz]", f)), "2")
        plugin = ["-plugin", "/opt/jieli/pi32v2/bin/LLVMgold.so" if use_docker() else str(toolchain() / "pi32v2/bin/LLVMgold.so"),
                  f"-plugin-opt=O{level if level in '0123' else '2'}"]
        if opt_cpu(opt):
            plugin.append(f"-plugin-opt=mcpu={opt_cpu(opt)}")
        plugin += [f"-plugin-opt={o}" for o in llvm]
    pad = [f"--defsym=_hot_pad={hot_fns.PAD[hotram()]}"] if hotram() in hot_fns.PAD else []   # R7: the hot block padded to R3's size
    if app_objs()[-1] != obj:
        raise SystemExit(f"build: app_objs() does not name {obj.name}")
    tc("pi32v2/bin/ld", *plugin, *pad, "-T", app_ld(), *app_objs(), "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin", "ramx.bin", "ramz.bin"):
        (OUT / sect).unlink(missing_ok=True)
    dcpu = [f"-mcpu={opt_cpu(opt)}"] if opt_cpu(opt) else []   # (the disassembler knows that core's instructions only when told)
    rp = [("common/bin/objcopy", "-O", "binary", "-j", s, elf, OUT / b) for s, b in ((".ramx", "ramx.bin"), (".ramz", "ramz.bin"))
          ] if ramplace() else []
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               *rp,
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", *dcpu, elf),
                               ("common/bin/objdump", "-d", *dcpu, "-j", ".ram_text", elf))
    if OPEN:
        dis, rt = open_dis(dis, syms), open_dis(rt, syms)
    (OUT / "felucca.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    if ramplace():                  # the boot pack (src/ramplace.c): one LZMA stream instead of the four load images
        img = boot_pack(img, symv)
        (OUT / "felucca.bin").write_bytes(img)
        return bytes(img), syms, dis, rt
    # .ram_text and .data follow .text at their load addresses; crt0 copies them by words
    loads = [("ramtext.bin", "_rt_load"), ("data.bin", "_data_load")]
    for sect, lname in loads:
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "felucca.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


BOOT_BINS = {".ram_text": "ramtext.bin", ".data": "data.bin", ".ramz": "ramz.bin", ".ramx": "ramx.bin"}   # (build_app's objcopy files)


def boot_pack(img, symv):
    """the app image with the boot pack (tools/bootpack.py) from _boot_pack on (the four load images are linked after .text, the first
    at _boot_pack)"""
    at = symv("_boot_pack")
    if at - APP_XIP < len(img) or at % 4:
        raise SystemExit(f"_boot_pack {at:#x} overlaps .text or is not word aligned")
    blobs = [(symv(tag + "_start"), (OUT / BOOT_BINS[name]).read_bytes() if (OUT / BOOT_BINS[name]).exists() else b"")
             for name, tag in bootpack.SECTIONS]
    try:
        img += b"\xff" * (at - APP_XIP - len(img)) + bootpack.pack(blobs)
    except ValueError as e:
        raise SystemExit(str(e))
    img += b"\xff" * (-len(img) % 4)
    return img


POOL_TAIL_MIN = 8192        # the pool-tail rule: pool end (or range Z's end) to the stack guard keeps this much spare
POOL_TAIL_MIN_BENCH = 4096  # 4,096 B again (owner, 2026-10-19; it was 2,816 B for BENCHM1 until the T0229 ramp code was shrunk and mix_ramp moved to range X, join0234) ... in a DUELL_BENCH developer build ONLY (owner's decision 2026-10-19: the bench's 4.4 KB session copy and the
                            # two-core RAM code share the pool; BENCHT1 keeps 4,788 B). A normal or non-bench build keeps POOL_TAIL_MIN.


POOL_TAIL_MIN_MEASURE = 7168  # a DUELL_MEASURE=1 build (load readings over USB, never released: --release refuses the switch): 1 KB under the rule, for the probes and the block trace
POOL_TAIL_MIN_TEST = 7936  # a DUELL_TEST_MODE=1 measurement build (unit sweeps, never released): 256 B under the rule, for the test-mode code in the
                            # range-Z functions (b5: +44 B; the release build kept 8,208 B, the test build 8,164 B). Release and normal builds keep POOL_TAIL_MIN.


RAM_HEADROOM_MIN = 4096      # the RAM rule: .data + .bss keep this much of RAM spare (state the audio side touches)
RAM_HEADROOM_MIN_TEST = 3840  # a DUELL_TEST_MODE=1 measurement build (unit sweeps, never released): 256 B under the rule, as POOL_TAIL_MIN_TEST, for the
                              # test-mode console's 264 B of .bss (TIDE b6: the release build keeps 4,104 B, the test build 3,840 B). Release and normal builds keep RAM_HEADROOM_MIN.


def ram_headroom_min(env=None):
    env = os.environ if env is None else env
    return RAM_HEADROOM_MIN_TEST if env.get("DUELL_TEST_MODE") == "1" else RAM_HEADROOM_MIN


def pool_tail_min(env=None):
    env = os.environ if env is None else env
    if env.get("DUELL_BENCH") == "1" and env.get("BENCH_TAG"):
        return POOL_TAIL_MIN_BENCH
    if env.get("DUELL_MEASURE") == "1":
        return POOL_TAIL_MIN_MEASURE
    return POOL_TAIL_MIN_TEST if env.get("DUELL_TEST_MODE") == "1" else POOL_TAIL_MIN


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    hm = re.search(r"^([0-9a-f]+) .*\s_hot_start$", syms, re.M)
    hot = int(hm.group(1), 16) if hm else None     # (DUELL_HOTRAM: the hot audio code follows the flash driver in .ram_text)
    drv = [ln for ln in rt.splitlines() if LINE.match(ln) and (hot is None or int(LINE.match(ln).group(1), 16) < hot)]
    rt_calls = [ln for ln in drv if re.search(r"\bcall(?:ns)?\b", ln)]
    if rt_calls:                    # the flash driver runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len(drv)} insns, no calls" + ("" if hot is None else
                     f" (the flash driver; then {len([ln for ln in rt.splitlines() if LINE.match(ln)]) - len(drv)} insns of hot audio code)"))
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    region = ld_regions()
    ram_org, ram_len = region["RAM"]
    pool_len = region["POOL"][1]
    bss = sym("_bss_end") - ram_org
    pool = sym("_pool_end") - sym("_pool_start")
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of {ram_len}; pool {pool} B of {pool_len}")
    if region["RAM"][0] + ram_len != region["POOL"][0]:
        errors.append("app.ld: POOL does not start where RAM ends")
    bss_min = ram_headroom_min()
    if bss_min != RAM_HEADROOM_MIN:
        notes.append(f"RAM headroom rule lowered to {bss_min} B for this DUELL_TEST_MODE measurement build (normal builds keep {RAM_HEADROOM_MIN} B)")
    if os.environ.get("DUELL_BENCH") == "1" and os.environ.get("BENCH_BSS_MIN"):   # HANDOFF_V2 item 107: OPT-IN, a DUELL_BENCH developer build only; unset = the 4,096 B rule as ever
        bss_min = int(os.environ["BENCH_BSS_MIN"])
        notes.append(f".bss headroom rule lowered to {bss_min} B by BENCH_BSS_MIN for this DUELL_BENCH developer build (normal builds keep 4096 B)")
    if ram_len - bss < bss_min:                   # keep >= 4 KiB of .bss spare (state the audio side touches)
        errors.append(f"RAM headroom {ram_len - bss} B < {bss_min} B")
    if sym("_rz_end"):                            # DUELL_RAMPLACE: range Z takes the pool's spare end
        notes.append(f"pool + range Z {sym('_rz_end') - sym('_pool_start')} B of {pool_len} (range Z {sym('_rz_end') - sym('_rz_start')} B)")
        pool = sym("_rz_end") - sym("_pool_start")
    need = pool_tail_min()
    if pool_len - pool < need:                    # keep >= 8 KiB of the pool spare (4 KiB in a DUELL_BENCH developer build)
        errors.append(f"pool headroom {pool_len - pool} B < {need} B")
    elif need != POOL_TAIL_MIN:
        notes.append(f"pool tail rule lowered to {need} B for this DUELL_BENCH or DUELL_TEST_MODE developer build (normal builds keep {POOL_TAIL_MIN} B)")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


DEV_SWITCHES = ("FELUCCA_CDC", "DUELL_TEST_MODE", "DUELL_BENCH", "FELUCCA_OTA_DRYRUN", "FELUCCA_OTA_RAMONLY")


def release_guard(argv, env):
    """TIDE b7 (review E5): a --release build stops when a developer switch is set to 1 in the environment (the serial console, the TEST screen,
    the bench, the update dry runs): a release is never built with them"""
    if "--release" not in argv:
        return
    on = [f for f in DEV_SWITCHES if env.get(f) == "1"]
    if on:
        raise SystemExit(f"build: --release with {', '.join(f + '=1' for f in on)} set: a release is built without the developer switches")


def main():
    global PRODUCT
    release_guard(sys.argv, os.environ)
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", nargs="?", const="", metavar="X.Y", help="release build: a folder release-<VERSION>-beta/ too. The version is always the VERSION file; an X.Y given here is ignored")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    ap.add_argument("--gen-only", action="store_true", help="only the generated headers (build/gen): what the host tests need, no toolchain or SDK")
    a = ap.parse_args()
    if a.gen_only:
        generate()
        return
    if OPEN:
        open_version()
    ver = read_version()
    tv = tide_version()                                     # the package is named from TIDE's version (b12), DUELL's VERSION is what the unit reports
    chan = "beta" if "-b" in tv else "stable"               # (1.0.0-b12 = a beta, 1.0.0 = a release: web/releases.py reads tide-<channel>-<version>.fwsc)
    if a.release:
        print(f"note: --release {a.release} ignored; the version is {ver} (the VERSION file)")
    btag = bench_tag()
    if btag and a.release:
        raise SystemExit("build: a bench build (BENCH_TAG) is never a release")
    name = f"tide-{tv}-bench-{btag}.fwsc" if btag else f"tide-{chan}-{tv}.fwsc"   # (before b12: duell-<VERSION>.fwsc)
    if not ldr_screen():
        name = name.replace(".fwsc", "-noscreen.fwsc")
    PRODUCT = "FM-1_901"                        # package identity (one digit each: the identity has room for two)
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    img, syms, dis, rt = build_app()
    errors, notes = check(img, syms, dis, rt)
    elf = elfcheck.read_elf((OUT / "felucca.elf").read_bytes())     # the start-up layout (tools/elfcheck.py)
    lay_err = elfcheck.check(elf, elfcheck.source_noinit(FW), "1" in (os.environ.get("DUELL_CORE1_PROBE"), os.environ.get("DUELL_TWOCORE")), len(img),
                             ld_regions()["NOINIT"])
    exact = "-flto" not in opt_flags()[0]   # the reach of every call (an LTO build's felucca.o is bitcode: the conservative bound instead)
    ram_err, ram_notes = elfcheck.check_ramcode(elf, bool(hotram()), ramplace(), exact)
    lay_err += ram_err
    notes += ram_notes
    if ramplace():                  # the RAM ranges X and Z (tools/elfcheck.py check_ramplace)
        rp_err, rp_notes = elfcheck.check_ramplace(elf, img, dis, APP_XIP)
        lay_err += rp_err
        notes += rp_notes
        hp_err, hp_notes = hot_reach.check(dis, elf=elf)   # the audio path runs from RAM, not the flash, unless tools/ram_allow.py says why (CPU audit K6)
        lay_err += hp_err
        notes += hp_notes
    st_err, st_notes = stack_depth.check(dis)          # core 1's stack at its deepest (tools/stack_depth.py)
    lay_err += st_err
    notes += st_notes
    if exact:                       # every call / goto relocation of the link at its address (tools/ram_place.py, elfcheck.py check_calls)
        sites, s_err = ram_place.call_sites([(o.name, o.read_bytes()) for o in app_objs()], elf)
        c_err, c_note = elfcheck.check_calls(elf, sites, dis, APP_SLOT - len(img))
        lay_err += s_err + c_err
        notes.append(c_note)
    errors += lay_err
    if not lay_err:
        nsect = elf["sections"][".noinit"]
        notes.append(f"start-up layout: .noinit {nsect[1]:#x} B, " +
                     ", ".join(f"{n} {sz}" for _, n, sz in elfcheck.noinit_table(elf)) + "; entry, slot ok")
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    if not btag:
        (OUT / "tide-latest.fwsc").write_bytes(pkg)                  # the newest package under one name
        (OUT / "tide-version.json").write_text(json.dumps({"version": tv, "duell": ver}) + "\n")
    opt, llvm = opt_flags()
    print(f"compiler {'pi32v2-llvm 23.1.8-5' if OPEN else 'JieLi'} (the app), JieLi (the update loader)")
    print(f"flags    {' '.join(opt + llvm)}" + (f"  (bench {btag}: DUELL {ver} bench {btag})" if btag else ""))
    print(f"app      {OUT / 'felucca.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}")
    if a.release:                   # what a release carries: the package, the app and every licence they need
        rel = OUT / f"release-tide-{tv}"
        shutil.rmtree(rel, ignore_errors=True)
        (rel / "LICENSES").mkdir(parents=True)
        app = f"tide-{tv}-app.bin"
        (rel / name).write_bytes(pkg)
        (rel / app).write_bytes(img)
        (rel / "SHA256SUMS").write_text("".join(f"{hashlib.sha256(b).hexdigest()}  {n}\n"
                                                for n, b in ((name, pkg), (app, bytes(img)))))
        for f in sorted((SRC / "LICENSES").glob("*.txt")):
            shutil.copy(f, rel / "LICENSES" / f.name)
        for doc in ("LICENSE", "LICENSING.md"):
            shutil.copy(SRC / doc, rel / doc)
        print(f"release  {rel}/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
