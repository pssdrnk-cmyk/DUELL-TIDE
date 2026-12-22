# Known issues: TIDE 1.3.0

What is still open on 1.3.0. [KNOWN_LIMITS.md](KNOWN_LIMITS.md) lists the design limits. Report anything else on this fork's [issues](https://github.com/pssdrnk-cmyk/DUELL-TIDE/issues/new/choose).

Fixed in earlier builds: see [CHANGELOG-TIDE](../CHANGELOG-TIDE.md) (every beta's fixes) and [the builds page](BUILDS.md) (which build is which).

## Open in TIDE

- **The MORPH hint "OCT- + K1: ORIGINAL" is terse:** hold OCT- and click knob 1 to bring back the multi's own sound and pattern.
- **The new ACID filter's CPU cost** is not measured on the unit; by the computer model it costs about 10 % more than the 24 dB filter.
- **Whether the analog output stays clean at the louder level (+8 dB at the jacks)** is not checked yet.
- **Delay TIME changes sweep slowly** with the delay's wobble on: a big TIME change glides for about a second (up to five for a bar's worth). Small steps settle in about a tenth of a second.
- **Live recording on an ARP SEQ part:** a key sets one note per step (no chords), a 1- or 2-step pattern in REPLACE can split a chord across steps, and at a POLY stretch change a key can land one step off.
- **The step display can show a hit that doesn't play:** seen once in tens of thousands of look-aheads in the step test (ARC DROP under WANDER). Picture only.
- **Newer FM-1 units** (another flash chip, sold since autumn 2026): don't install TIDE 1.4.0-b6 or earlier on them. It plays but saves nothing, and it cannot start an update, so the only way out is the chip's own USB boot mode ([RECOVERY.md](RECOVERY.md)). Later builds support the chip; TIDE has not run on one yet.
- **One unit:** TIDE has run on one FM-1, the fork owner's. Other units, cables and USB hubs are untested; use a data cable straight into the computer, no hub.
- **Old backups:** a backup from before `1.0.0-b1` holds no TIDE settings; restoring it leaves the unit's TIDE settings as they are.

## Open from DUELL (OSCILL/R's notes that still hold)

- **The way back to the official firmware** has worked on the author's unit a few times; other units are untested. See [RECOVERY.md](RECOVERY.md).
- **Editor, backup and restore** are tested on few units and computers; restoring a backup on another unit has not been tried. The piano roll has not been used on a real unit yet.
- **Exporting or importing all 182 patches** is tested on the computer only. Don't import a whole bank while you play.
- **Rare missed audio blocks:** switching to a very heavy multi can make a short click once in a while.
- **CPU figures in the docs are a computer model;** the unit can read higher. Trust the CPU bar on your unit.
- **Unsaved slots follow the firmware:** a slot you never saved shows the factory sound of the installed version, so a new version can show another sound there. Sounds you saved stay put. RESTORE brings a factory sound back.
- **The patch store holds 150 patches** (182 slots): at most 126 among slots 1 to 128 and 24 among slots 129 to 182. A save over the limit shows STORE FULL and changes nothing; ERASE or RESTORE a slot to make room.
- **The second core is new:** part 2 runs on it with an automatic fallback to one core; there is no on-screen notice.
- **MIDI** is untested with most controllers, sequencers and DAWs.
- **User wavetables (USR1 to USR3)** are tested on the computer and one unit. A table is reduced to 19 frames x 64 harmonics, so sharp or noisy sources lose their top; ERASE DATA erases them.
- **The web editor cannot set** the output MODE, CROSSFADE, SPLIT, the MORPH fader and ROLL, SCALE, ROOT, OFF-SCALE or the MIDI channels. Set them on the unit.
