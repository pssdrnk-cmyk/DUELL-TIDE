# Known issues: TIDE 1.4.0-b24

What is still open on the beta `1.4.0-b24`. The stable `1.3.0` has [its own page](https://github.com/pssdrnk-cmyk/DUELL-TIDE/blob/tide-1.3.0/docs/KNOWN_ISSUES.md). [KNOWN_LIMITS.md](KNOWN_LIMITS.md) lists the design limits. Report anything else on this fork's [issues](https://github.com/pssdrnk-cmyk/DUELL-TIDE/issues/new/choose).

Fixed in earlier builds: see [CHANGELOG-TIDE](../CHANGELOG-TIDE.md) (every beta's fixes) and [the builds page](BUILDS.md) (which build is which).

## The FM-1s it has run on

- **Two units, both the fork owner's:** `1.4.0-b24` has run on the newer one only. The older one last ran `1.4.0-b6`, so nothing after b6 has been tried on an older FM-1. Other units, cables and USB hubs are untested; use a data cable straight into the computer, no hub.
- **Newer FM-1 units** (sold since autumn 2026; they can have another flash chip and another screen panel): don't install `1.4.0-b6` or anything before it on them, the stable `1.3.0` included. Those builds play but save nothing, and they cannot start an update, so the only way out is the chip's own USB boot mode ([RECOVERY.md](RECOVERY.md)). `1.4.0-b24` is made for both kinds. On the one newer unit it has run on, it starts, saves, reads back what it saved and takes updates, and the screen looks right. Which of the two chips that unit has is not known.
- **The first install on that newer unit took more than 40 seconds to come back,** longer than the installer waits. If the installer says "The FM-1 did not come back", give it a minute, then switch it off and on. Every update after that came back by itself.
- **Not judged by ear yet:** on the unit, a test build of the same code ran through all 188 sounds and 26 multis without sound output, and `1.4.0-b24` itself got 1,134 notes in 46 seconds, dense chords on ten of the sounds, and answered all 162 questions it was asked meanwhile. The fork owner has not listened through the new sounds and engines yet.

## Open in TIDE

- **A multi is forgotten when the FM-1 is switched off:** the sound and the pattern are back after power-on, the multi's name is not, and a drone multi comes back without its STYLE DRONE. Load it again on SAVE > MULTIS.
- **A step on the note you are holding** has no attack and no accent on a LEGATO or UNISON part: the held note just sounds on.
- **Held notes:** on a MONO, LEGATO or UNISON part the FM-1 remembers the last eight keys you hold. Press a ninth and the first one is forgotten: it does not come back when you let the others go. With HOLD ALL, a key held while you turn NOTES from BOX to UNIT may make the next key replace the chord.
- **A step that starts in the very moment of an undo, a redo or a sound change** can play once without its parameter lock.
- **Clicks that are left:** SPREAD or FDBK thrown over the whole range at once (a jump from a controller), the delay's TIME turned right after its MODE, and DUEL with DEPTH at 100 at one exact delay length.
- **GROUND on part 2** sounded on once after everything was let go, in one of many random test runs on the computer. If it happens to you, press STOP ALL and tell us what you did.
- **The hint "OCT- + K1: ORIGINAL" on AUTO TIDE is terse:** hold OCT- and turn knob 1 one click, and the sound you loaded is back.
- **Delay TIME changes sweep slowly** with the delay's wobble on: a big TIME change glides for about a second (up to five for a bar's worth). Small steps settle in about a tenth of a second.
- **Live recording on a part whose arp plays the pattern (ARP MODE SEQUENCE):** a key sets one note per step, so a chord is not recorded there.
- **Whether the analog output stays clean at the louder level (+8 dB at the jacks)** is not checked yet.
- **Old backups:** a backup from before `1.0.0-b1` holds no TIDE settings; restoring it leaves the unit's TIDE settings as they are.

## Open in the web editor

- **Undo:** a sound of the library dropped on a part that already plays the same engine has no undo. If that sound brings its own pattern, the undo leaves LENGTH, DIVISION, SWING, GATE and QUANTIZE as the sound set them. In the voice editor, the undo after OPEN and a change of SOURCE goes back in the wrong order.
- **It shows two FM6 settings the unit hides,** AMP ENV PITCH and SATURATION.
- **It cannot set** the output MODE, CROSSFADE, SPLIT, the MORPH fader and ROLL, AUTO TIDE and TIDE SETTINGS, SCALE, ROOT, OFF-SCALE or the MIDI channels. Set them on the unit.

## Open from DUELL (OSCILL/R's notes that still hold)

- **The way back to the official firmware** has worked on the author's unit a few times; other units are untested. See [RECOVERY.md](RECOVERY.md).
- **Editor, backup and restore** are tested on few units and computers. Saved sounds were carried from one FM-1 to another once, by a backup file, and read back equal.
- **Exporting or importing a whole bank of sounds** is tested on the computer only. Don't import a whole bank while you play.
- **Rare missed audio blocks:** switching to a very heavy multi can make a short click once in a while.
- **CPU figures in the docs are a computer model;** the unit can read higher. Trust the CPU bar on your unit.
- **Factory sounds follow the firmware:** a new version can have other factory sounds. The sounds you saved stay as they are.
- **The unit holds 150 sounds of your own**, U1 to U150. One more shows STORE FULL and changes nothing; delete one in the web editor to make room.
- **The second core:** part 2 runs on it. If it stops or pauses, the FM-1 says ONE CORE ONLY: FEWER VOICES once and goes on with one core and fewer notes; MENU > SYSTEM > ABOUT says how many cores run.
- **MIDI** is untested with most controllers, sequencers and DAWs.
- **User wavetables (USER 1 to USER 3)** are tested on the computer and one unit. A table is reduced to 19 frames x 64 harmonics, so sharp or noisy sources lose their top; ERASE DATA erases them.
