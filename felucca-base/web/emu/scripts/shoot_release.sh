#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# One command per release: every public picture that shows the unit's screen, shot from the current sources and copied to its place.
#   sh felucca-base/web/emu/scripts/shoot_release.sh
# release_shots.txt is played on the emulator's device (web/emu/emu_run.sh: no browser, no sound; about 20 s with the generated headers), then
#   docs/tide/NAME.png                        the stills, 2x (480 x 480): README.md, web/landing.html
#   docs/tide/auto-tide-glide.gif             the film `glide`, 4x (960 x 960), 80 ms a picture
#   web/emu/img/auto-tide-both-parts.png      the web emulator's poster, 1x: the still auto-tide
# Whole-number scale, nearest neighbour. The raw screens stay in felucca-base/build/shots/. Look at every picture before you commit, and at the words
# around it: the alt texts and captions in README.md and web/landing.html name what it shows.
# Needs cc and python3 with Pillow (requirements-dev.txt); on Windows jam/env.sh brings both.
here="$(cd "$(dirname "$0")" && pwd)"
cd "$here/../../.." || exit 1             # felucca-base
if ! command -v cc >/dev/null 2>&1 || ! command -v python3 >/dev/null 2>&1; then
    # shellcheck disable=SC1091
    [ -f ../jam/env.sh ] && . ../jam/env.sh
fi
set -e                                    # (after env.sh: Emscripten's own script stops under it)
mkdir -p build/shots
rm -f build/shots/*.png
python3 tools/build.py --gen-only > build/shots/gen.log 2>&1 || { tail -20 build/shots/gen.log; exit 1; }     # (always anew: older headers show older sounds)
awk '$1 == "film" { for (i = 0; i < $3; i++) printf "wait 40\nshot %s_%03d\n", $2, i; next } { print }' web/emu/scripts/release_shots.txt > build/shots/script.txt
sh web/emu/emu_run.sh --run build/shots/script.txt --out build/shots
python3 - <<'PY'
import glob
import os
from PIL import Image, ImageChops

SHOTS, DOCS = "build/shots", "../docs/tide"
STILLS = ("auto-tide", "live-rec", "mixer", "morph", "multis", "quick-arp", "save", "swell-next", "tide-settings")


def screen(path):
    im = Image.open(path).convert("RGB")
    assert im.size == (240, 240), path
    return im


for name in STILLS:
    screen(f"{SHOTS}/{name}.png").resize((480, 480), Image.NEAREST).save(f"{DOCS}/{name}.png", optimize=True)
screen(f"{SHOTS}/auto-tide.png").save("web/emu/img/auto-tide-both-parts.png", optimize=True)

seq, dur = [], []                         # the film: equal neighbours are one picture that stands longer
for path in sorted(glob.glob(f"{SHOTS}/glide_*.png")):
    im = screen(path)
    if seq and ImageChops.difference(im, seq[-1]).getbbox() is None:
        dur[-1] += 80
    else:
        seq.append(im)
        dur.append(80)
strip = Image.new("RGB", (240, 240 * len(seq)))     # one palette for all pictures, or their colours flicker
for i, im in enumerate(seq):
    strip.paste(im, (0, 240 * i))
pal = strip.quantize(colors=255, method=Image.Quantize.MEDIANCUT, kmeans=1)
out = [im.quantize(palette=pal, dither=Image.Dither.NONE).resize((960, 960), Image.NEAREST) for im in seq]
gif = f"{DOCS}/auto-tide-glide.gif"
out[0].save(gif, save_all=True, append_images=out[1:], duration=dur, loop=0, optimize=True)
print(f"shoot_release: {len(STILLS)} stills, the poster, the GIF ({len(seq)} pictures, {sum(dur)} ms, {os.path.getsize(gif)} B)")
PY
