<p align="center"><img src="docs/tide-banner.png" alt="TIDE for FM-1: the TIDE wordmark on a night sea, with the line A morph that plays and evolves by itself. Firmware for the M-VAVE FM-1." width="960"></p>

# TIDE for FM-1

A morph that plays and evolves by itself. Firmware for the M-VAVE FM-1.

TIDE for FM-1 by pssdrnk. Built on DUELL (OSCILL/R) and Felucca (Hügelton Instruments). GPL-3.0. Not made or endorsed by OSCILL/R or M-VAVE.

This page describes the development line (the `1.4.0` betas). The stable `1.3.0` has older pages, sounds and numbers: [its README](https://github.com/pssdrnk-cmyk/DUELL-TIDE/blob/tide-1.3.0/README.md).

[Install](#install) · [Try it in the browser](https://pssdrnk-cmyk.github.io/DUELL-TIDE/emu/) · [Web editor](https://pssdrnk-cmyk.github.io/DUELL-TIDE/editor/) · [Play it](docs/TIDE_GUIDE.md) · [All documents](docs/DOCS_INDEX.md) · [Issues](https://github.com/pssdrnk-cmyk/DUELL-TIDE/issues)

## What TIDE is

- DUELL's MORPH glides a sound between two versions of itself, End A and End B, with one fader. **TIDE moves that fader for you**, in time with the music, each trip a little different, like a tide between two shores.
- It is made for playing the FM-1 as a **background**: set a tide going, then play your drum machine, bass or sampler over it. A hand on the knob can take over at any time.
- 26 factory multis in genre order plus a blank one for playing live (M27 EMPTY), six STYLE presets (DUB, DEEP, MINIMAL, AMBIENT, PEAK, DRONE), a live view of the sound as waves.

<p align="center"><img src="docs/tide/auto-tide-glide.gif" width="360" alt="The AUTO TIDE page during a glide to B and back, recorded from the emulator: each part's steps stand in water, pink above and green below, that rises toward B and falls back to A, and knob 1's line reads STARTS NEXT BAR, RISE TO B, RISE WAITING, RISE TO A"></p>
<p align="center"><em>AUTO TIDE during one glide to B and back, recorded from the firmware running in the emulator (TIME 2 bars so a round trip fits in a few seconds).</em></p>

## Start in 30 seconds

1. Press **HOME** until **AUTO TIDE** shows (HOME's round is the first page, AUTO TIDE, TIDE SETTINGS; after power-on that is one more tap).
2. Hold **OCT+** and turn **knob 1** right (to B). If the music is stopped, this starts PLAY; if it plays, the glide starts on the next bar.
3. Play over it. **STOP** pauses the glide; PLAY goes on from there.

A fresh unit comes up ready: multi **M02 DUB CHORD**, AUTO TIDE on EVOLVE, both parts, 16 bars. The whole guide is [docs/TIDE_GUIDE.md](docs/TIDE_GUIDE.md).

## How it works

Each block says what a function does for you and which control to use. The pictures are the unit's own screen on the beta `1.4.0-b24`, in the colours of a new unit (PINK MINT), shot from the emulator with the music playing (SAVE needs it stopped). On the stable `1.3.0` the first page, the colours and the SAVE dialog look different. The details of every row are in the [TIDE guide](docs/TIDE_GUIDE.md).

### AUTO TIDE: the glide

<img align="right" src="docs/tide/auto-tide.png" width="240" alt="AUTO TIDE, the water page, mid-glide: part 1's steps in pink above and part 2's in green below, each standing in water that is rising toward B; knob 1's line shows the A-B rail and RISE TO B 10/16, and MODE EVOLVE, TIME 16 BARS and WAIT 2 BARS are under the water">

AUTO TIDE moves the sound from A to B and back, bar by bar, while the music plays; the patterns play as stored. It is the page you live on, and it looks like a tide.
- **What you see:** each part's steps stand in water, part 1 above and part 2 below, each in its own colour. The water is **low at A and high at B** and rises and falls as the glide goes. While the tide waits at an end (WAIT) the water rolls slowly in moonlight; armed (waiting for PLAY) it holds still, dashed; stopped it holds still and dim.
- **Knob 1:** a turn is MORPH by hand, from A to B. **Hold OCT+ and turn it to start the glide**, right to B, left to A; it starts on the next bar. Turn two detents without OCT+ while it runs and it stops where it is. Its line says where the trip is, for example `RISE  TO B 2/16`.
- **PLAY and STOP:** the glide only moves while the transport plays. STOP pauses it; PLAY carries on from there.
- **Knob 2 MODE:** EVOLVE walks your own sounds; TRAVEL hops through factory sounds of the same kind. **Knob 3 TIME:** bars per trip, 1 to 64. **Knob 4 WAIT:** bars to rest at each end, OFF to 16.
- Hold **OCT-** and turn knob 1 to go back to your original sound.

More: [AUTO TIDE in the guide](docs/TIDE_GUIDE.md#2-auto-tide-the-page-you-live-on).<br clear="right">

### TIDE SETTINGS: set and forget

<img align="right" src="docs/tide/tide-settings.png" width="240" alt="TIDE SETTINGS: STYLE DUB, MODE EVOLVE, ARC RISE and AMOUNT 15 %, with two lines about the picked row (STYLE) and OCT- OCT+ CHANGE THE VALUE under the list">

How the tide behaves. **Knob 1** picks a row, **OCT+** and **OCT-** change its value (knobs 2 to 4 turn it too). A value that does nothing in the present setup is dim. The rows:
- **STYLE:** one pick for the whole feel: DUB, DEEP, MINIMAL, AMBIENT, PEAK or DRONE. It sets MODE, TIME, WAIT and ARC and how a trip breathes. Changing any of those by hand makes it CUSTOM.
- **MODE:** EVOLVE or TRAVEL, the same as knob 2 on AUTO TIDE.
- **ARC:** OFF, RISE or DROP. A long shape of 8-bar phrases: the sound rises brighter, holds a peak, eases into a softer breakdown and recovers (40 to 64 bars); the notes play as stored.
- **AMOUNT:** how far a new random End B may go (0 to 100 %, start at 15 %).
- Then **REC**, **PLAY MODE**, **XFADE** and **SPLIT**, covered below. Settings are saved over a power cycle.

More: [TIDE SETTINGS in the guide](docs/TIDE_GUIDE.md#3-tide-settings-set-and-forget).<br clear="right">

### The first page: the sound

<img align="right" src="docs/tide/morph.png" width="240" alt="The first page with both parts selected, while music plays: BIG STAB, an FM6 sound, in pink above its glowing wave and SLOW TIDE, an ANALOG sound, in green above its own; below, the four knobs CUTOFF, DRIVE, DELAY and REVERB with each part's value">

HOME's first page is the sound you hear: its name in large letters, its engine, and the sound itself as glowing waves, like an oscilloscope: a held note stands still, a chord beats. The **four knobs** belong to that sound and say what they do: a bass has CUTOFF, RES, DECAY and DRIVE, a pad CUTOFF, DRIFT, ATTACK and REVERB. With both parts selected they are CUTOFF, DRIVE, DELAY and REVERB and move both.
- **Hold OCT+ and click knob 1:** End B becomes a new random roll.
- **Hold OCT- and turn a knob:** that value goes back to how the sound was loaded.
- MORPH by hand is knob 1 of AUTO TIDE. **Hold SAVE** saves the patch.

More: [the first page in the guide](docs/TIDE_GUIDE.md#1-sound-the-first-page).<br clear="right">

### Multis and parts

<img align="right" src="docs/tide/multis.png" width="240" alt="The MULTIS page with M03 DUB MINIMAL picked and M02 marked as the one that plays: the list, and below it both parts' sounds with their first 16 steps">

The FM-1 has two **parts**, each a sound with its own pattern. A **multi** holds both parts, their effects, arps, patterns, mode and morph settings. There are 26 factory multis, in genre order (dub, house, techno, acid, electro, ambient, and two drones), and a blank one after them, **M27 EMPTY**, for playing live. You can save over the factory multis.
- **Load one:** short-press **SAVE** and pick **MULTIS** (SELECT moves between the SAVE pages), turn **knob 1** to the multi, press **OCT+**. The preview shows both parts' sounds and their first 16 steps before you load.
- **ALGORITHM** picks PART 1, both parts (the middle) or PART 2 on the HOME pages. The middle plays the mode set by the PLAY MODE row: **LAYER** (both parts on every key), **STEREO** or **DUEL** (part 1 left, part 2 right). **SPLIT** divides the keys between the parts; **XFADE** crossfades them by velocity in LAYER.

More: [the idea](docs/TIDE_GUIDE.md#the-idea) and [QUICKSTART](docs/QUICKSTART.md).<br clear="right">

### QUICK layers

<img align="right" src="docs/tide/quick-arp.png" width="240" alt="The QUICK ARP layer while music plays: the arp's step line, then MODE SEQUENCE, RATE 1/16, GATE 76 %, OCT 1">

Hold **EDIT**, **LFO**, **ENV**, **ARP** or **GLO** for a moment and the four knobs become performance controls for the selected part; the header says which layer (QUICK ARP, ...). The keys still play; let go and you are back on your page.
- **EDIT:** cutoff, resonance, filter mode, release. **LFO:** each LFO's rate and cutoff amount. **ENV:** attack, release, the filter envelope's amount and decay.
- **ARP:** mode, rate, gate, octaves.
- **GLO:** level and pan of both parts, with the meters.
- Hold **SEQ** for the sequence tools on the white keys (SWELL, RIPPLE and KEEP are below).

More: [QUICKSTART](docs/QUICKSTART.md).<br clear="right">

### Recording and the SEQ tools

Hold **SEQ** and tap **REC** to arm recording (a tap of REC disarms), press PLAY, and play: your notes go into the pattern and a red dot shows in the footer. **REC** ADD adds notes to a step that already has some; REPLACE takes their place (a row of TIDE SETTINGS).
- Hold **SEQ** for the sequence tools: **C4: SWELL** writes new notes in the key, **D4: RIPPLE** moves a few notes and keeps the rhythm. Both change the part at once and say how many steps changed.
- Every press is one undo step: **OCT-** and a turn of **PRESETS**. **G4: KEEP** (also with SEQ held) makes the sound you hear the part's own.
- TIDE plays your patterns as you wrote them: it evolves the sound, never the notes.

More: [REC in the guide](docs/TIDE_GUIDE.md#3-tide-settings-set-and-forget).

### The mixer

<img align="right" src="docs/tide/mixer.png" width="240" alt="The MIXER while music plays: part 1 and part 2 side by side, each with live H, M and L bars, LEVEL 1 0.0 dB, LEVEL 2 -15.0 dB, PAN 1 and PAN 2">

**GLO** opens the mixer (hold GLO and a knob sets levels and pans from any page). **Knob 1** is LEVEL 1, **knob 2** LEVEL 2, **knob 3** PAN 1, **knob 4** PAN 2. Hold GLO and press **OCT-** / **OCT+** to mute part 1 / part 2. Each part's card carries a three-bar meter: **L**ow (under about 250 Hz), **M**id and **H**igh (over about 2.5 kHz), each with a short peak mark, so you can see where a sound sits. Loading a sound never changes your levels; a multi remembers them.<br clear="right">

### Saving

<img align="right" src="docs/tide/save.png" width="240" alt="The SAVE question with both parts selected: SAVE BOTH SOUNDS? U26 + U27, with OCT- NO and OCT+ YES">

**Hold SAVE** on a page to save what it edits: a patch, a pattern or a multi; the dialog says where it goes, **OCT+** says yes, **OCT-** no, knob 1 picks another place. A sound that began as a factory sound becomes a new one of yours, U26 and on; the factory sound stays. A short press opens the SAVE page you used last (from a sequencer page PATTERNS); SELECT moves between PATCHES, PATTERNS and MULTIS. Saving a patch or a multi needs the transport stopped; a pattern does not. SAVE keeps the sound as you loaded it, not the one TRAVEL moved it to: to keep what you hear, use KEEP first. The 188 factory sounds are #1 to #188, up to 150 of yours come after them as U1, U2 and so on ([all numbers](docs/PATCH_NUMBERS.md)). [Back up](docs/RECOVERY.md) before you update.<br clear="right">

## Install

**Stable: [`1.3.0`](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.3.0)** (branch [`stable`](https://github.com/pssdrnk-cmyk/DUELL-TIDE/tree/stable); played and validated on the fork owner's unit). **Beta:** [`1.4.0-b24`](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.4.0-b24), under test. [Which is which, and building it yourself](docs/BUILDS.md).

Use the **installer page** (Chrome or Edge): <https://pssdrnk-cmyk.github.io/DUELL-TIDE/install/>. It offers both channels, saves a backup of the unit first, then writes the package. Use a **data** USB cable straight into the computer (no hub). Steps, the checklist and the way back: [docs/INSTALL.md](docs/INSTALL.md).

> **Use at your own risk.** TIDE has run on **two FM-1s, both the fork owner's**. **Newer FM-1 units** (sold since autumn 2026) need the beta `1.4.0-b24`: it runs on the one it was tried on. `1.4.0-b6` and earlier, the stable `1.3.0` too, must not go on such a unit: they save nothing there and cannot be updated ([KNOWN_ISSUES](docs/KNOWN_ISSUES.md)). The FM-1 has a single copy of its firmware and no known rollback; a failed write can leave it dark, and then only a hardware recovery helps ([docs/RECOVERY.md](docs/RECOVERY.md)). [Back up first](docs/RECOVERY.md). No warranty.

> **TIDE is by pssdrnk, not by OSCILL/R.** The links on OSCILL/R's site (installer, emulator, editor, releases) install and show plain DUELL, not TIDE. Please send TIDE problems to this fork's [issues](https://github.com/pssdrnk-cmyk/DUELL-TIDE/issues), not to the DUELL author.

## Read more

| I want to... | Read |
|---|---|
| Install or update | [docs/INSTALL.md](docs/INSTALL.md) |
| Play it | [docs/QUICKSTART.md](docs/QUICKSTART.md), [docs/TIDE_GUIDE.md](docs/TIDE_GUIDE.md), [docs/TIDE_QUICK_TABLE.md](docs/TIDE_QUICK_TABLE.md) |
| Edit sounds on the computer | The [web editor](https://pssdrnk-cmyk.github.io/DUELL-TIDE/editor/) (Chrome or Edge, USB data cable): edit sounds, sort your patches and save them as files. [Try it without a unit](https://pssdrnk-cmyk.github.io/DUELL-TIDE/editor/?mock=1). Guide: [docs/EDITOR_LIBRARIAN.md](docs/EDITOR_LIBRARIAN.md) |
| Fix a problem or recover | [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md), [docs/RECOVERY.md](docs/RECOVERY.md) |
| Know the limits | [docs/KNOWN_LIMITS.md](docs/KNOWN_LIMITS.md), [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) |
| See what changed | [CHANGELOG-TIDE.md](CHANGELOG-TIDE.md) |
| Know all the builds | [docs/BUILDS.md](docs/BUILDS.md) |
| Read the full design | [SPEC.md](SPEC.md) |
| Find any other document | [docs/DOCS_INDEX.md](docs/DOCS_INDEX.md) |
| Help build it | [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md), [docs/TESTING.md](docs/TESTING.md) |
| Report a bug | TIDE: this fork's [issues](https://github.com/pssdrnk-cmyk/DUELL-TIDE/issues/new/choose). Plain DUELL: OSCILL/R's [bug report form](https://github.com/oscillr/DUELL/issues/new/choose) |

## Credits and licence

TIDE for FM-1 by pssdrnk. Built on **DUELL** by OSCILL/R, which is a fork of **Felucca** by Leo Kuroshita (@kurogedelic), Hügelton Instruments. Licensed under the **GPL-3.0-only** ([LICENSE](LICENSE)). The full list of thanks and third-party parts: [CREDITS.md](CREDITS.md), [NOTICE.md](NOTICE.md), [felucca-base/LICENSING.md](felucca-base/LICENSING.md); the upstream commit is in [UPSTREAM_COMMIT.txt](UPSTREAM_COMMIT.txt). The DUELL logo and artwork are OSCILL/R's work and not under the GPL; they are not used here. TIDE is not affiliated with OSCILL/R or M-VAVE.
