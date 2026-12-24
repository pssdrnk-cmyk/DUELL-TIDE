# SPDX-License-Identifier: GPL-3.0-only
"""The deepest stack of core 1, read from the listing of a build (build/felucca.dis): build.py runs it after every link.

Core 1 has 2,816 B of stack and nothing under it that would notice an overflow: a render that ran past its end stopped the core for
good (DUELL, December 2026). Counted: the pushes and the "sp += -N" of every function along the direct calls; a call through a
pointer is taken as the deepest render function of the engines. An estimate from above, not a measurement; interrupts do not run there.

  python tools/stack_depth.py build/felucca.dis     the deepest path and the engines' depths
"""
import re
import sys

CORE1_STACK = 2816
CORE1_LIMIT = 2560                              # 256 B stay free
ROOTS = ("fm1_c1_main",)
REND = re.compile(r"_render$|^render_|_rend$")


def functions(dis):
    fns, fn = {}, None
    for line in dis.splitlines():
        m = re.match(r"^(\w[\w.]*):$", line)
        if m:
            fn = fns.setdefault(m[1], {"frame": 0, "calls": set(), "ptr": False})
            name = m[1]
            continue
        m = re.match(r"^ [0-9a-f]{7}:\s+(?:[0-9a-f]{2} )+\s*(.*)$", line)
        if not m or fn is None:
            continue
        t = m[1].strip()
        p = re.match(r"\[--sp\] = \{(.*)\}", t)
        if p:
            for r in p[1].split(","):
                q = re.match(r"\s*r(\d+)-r(\d+)", r)
                fn["frame"] += 4 * (abs(int(q[1]) - int(q[2])) + 1 if q else 1)
        elif re.match(r"\[--sp\] = \w+", t):                  # one register, without braces: [--sp] = rets
            fn["frame"] += 4
        p = re.match(r"sp \+= -(\d+)", t) or re.match(r"sp = sp - (\d+)", t)
        if p:
            fn["frame"] += int(p[1])
        p = re.search(r"\bcall -?\d+ <([\w.]+)(?:\+0x[0-9a-fA-F]+)? :", t)
        if p:
            fn["calls"].add(p[1])
        elif re.search(r"\bcall(?:ns)? (r\d+|\[)", t):
            fn["ptr"] = True
        else:
            p = re.search(r"goto -?\d+ <([\w.]+) :", t)      # a tail call to the start of another function
            if p and p[1] != name:
                fn["calls"].add(p[1])
    return fns


def deepest(fns, root):
    rend, memo = sorted(f for f in fns if REND.search(f)), {}

    def depth(f, seen):
        if f not in fns or f in seen:
            return 0, []
        if f in memo:
            return memo[f]
        d = fns[f]
        nxt = d["calls"] | (set(rend) if d["ptr"] and not REND.search(f) else set())
        best = max((depth(c, seen | {f}) for c in sorted(nxt)), key=lambda x: x[0], default=(0, []))
        memo[f] = (d["frame"] + best[0], [f"{f} {d['frame']}"] + best[1])
        return memo[f]

    return depth(root, frozenset())


def check(dis):
    """(errors, notes) for build.py; a build without core 1 has no root and nothing to check"""
    fns, errors, notes = functions(dis), [], []
    for root in ROOTS:
        if root not in fns:
            continue
        n, path = deepest(fns, root)
        if n < 1000:                            # (part_voice's own path alone is deeper: the listing's form has changed)
            errors.append(f"core 1's stack: only {n} B found under {root}: the listing is not understood (tools/stack_depth.py)")
        elif n > CORE1_LIMIT:
            errors.append(f"core 1's stack: {n} B at the deepest, the limit is {CORE1_LIMIT} of {CORE1_STACK}: " + " > ".join(path))
        else:
            notes.append(f"core 1's stack: {n} B of {CORE1_STACK} at the deepest (limit {CORE1_LIMIT}): " + " > ".join(path[:5]) + " ..")
    return errors, notes


if __name__ == "__main__":
    text = open(sys.argv[1], errors="replace").read()
    F = functions(text)
    print("engines:", ", ".join(f"{f} {deepest(F, f)[0]}" for f in sorted((f for f in F if REND.search(f)), key=lambda f: -deepest(F, f)[0])))
    err, note = check(text)
    print("\n".join(err + note) or "no core 1 in this build")
    sys.exit(bool(err))
