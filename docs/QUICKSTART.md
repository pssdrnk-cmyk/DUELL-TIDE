# TIDE quick start

**TIDE**: built on DUELL (OSCILL/R) and Felucca (Hügelton Instruments), GPL-3.0

DUELL turns the FM-1 into two synths in one box. This page is the short tour; [SPEC.md](../SPEC.md) is the full design, and [TIDE_GUIDE.md](TIDE_GUIDE.md) covers TIDE, the fork's auto-morph. TIDE runs on the FM-1 ([INSTALL.md](INSTALL.md)) and in the [web emulator](https://pssdrnk-cmyk.github.io/DUELL-TIDE/emu/). The page describes the development line (the `1.4.0` betas); the stable `1.3.0` has older pages, sounds and menus: read [its quick start](https://github.com/pssdrnk-cmyk/DUELL-TIDE/blob/tide-1.3.0/docs/QUICKSTART.md).

## The idea
- **Two parts**, 1 and 2. Each has its own sound, effects, EQ, ducker and arp. The **ALGORITHM** knob picks which part you are editing.
- **Three modes**, set by PLAY MODE, one of the last three rows of TIDE SETTINGS (with XFADE and SPLIT):
  - **DUEL**: part 1 hard left, part 2 hard right, kept apart, effects included. For playing two sounds into two channels.
  - **STEREO**: both parts in one stereo field, for headphones.
  - **LAYER** (default): both parts play on the keys together. XFADE (velocity crossfade) works only here; SPLIT (a key split point) works in all three modes.
- **MORPH**: every sound has two ends, A and B, and one fader between them.

## The first-start guide
The first time DUELL starts (and once after an update from an older build) a short guide follows the logo: five pages.

- Page 1 asks which mode you want (LAYER is the recommended one).
- Pages 2–4 explain:
  - the part marker in the header
  - what PRESETS, ALGORITHM, HOME (the sound) and a long press of HOME (the MENU) do
  - then PERFORM, QUICK EDIT and STOP ALL
  - then the OCT- reset, SAVE A PATCH and PARAMETER LOCK (REC armed, then a knob)
- Page 5 asks whether to set up MIDI now or later.

Turn **SELECT** (or press **OCT+** / **OCT-**) to go through it; on the two questions SELECT or a knob picks the answer. **HOME** closes it, and any page button closes it and opens its page. The keys play while it is shown. To see pages 2–4 again: MENU (hold HOME) > SYSTEM > GUIDE.

## The controls in one minute
- **SELECT** switches sub-pages (and moves rows in lists). It never changes the tempo. **Knobs 1 to 4** adjust the four columns on screen. Every control does what its label says.
- **PRESETS** loads sounds for the selected part, on the sequencer pages (STEP, PARAMETER LOCKS) too: the steps and parameter locks stay.
  - It steps the list the way PATCHES' knob 1 does.
  - With KNOB ACCELERATION on, a fast turn loads only the sound where it stops.
  - **Hold OCT- and turn PRESETS to undo the last load** (the same again puts it back; "NOTHING TO UNDO" says there is none).
  - **A change of the sound drops what you turned on the one before and did not save**, its arp and its chord too; the undo brings it back. LEVEL, PAN, MUTE and the pattern (steps, LENGTH, DIVISION, SWING, GATE, QUANTIZE) are the part's and stay. GLO > MODULES, ARP on KEEPS RUNNING keeps the arp and the chord.
  - It works on the pages where PRESETS loads a sound, on AUTO TIDE and TIDE SETTINGS too (there OCT- plus knobs 1 to 4 is TIDE's own reset).
  - It does not work in PERFORM, a dialog or the menu.
  - It does not work on the SAVE list and action pages (PATTERNS, MULTIS).
  - A sound brings its own loudness (its **PATCH LEVEL**, saved with the patch, on EDIT > VOICE 2/2 knob 4).
  - Your volume on the mixer (the **LEVEL** cards of the GLO MIXER page, and MIDI CC7) is yours: loading a sound never changes it, and a multi remembers it.
  - The part plays at the patch level and the level together.
- **HOME** opens the HOME page you were last on (the first page after power-on; MENU > PANEL > HOME OPENS can fix it to SOUND, the first page, or SETTINGS); each tap goes on to the next page of HOME's round (SOUND, AUTO TIDE, TIDE SETTINGS). Hold HOME for the menu (ABOUT shows the version and credits).
- **MIXER** (GLO's first page):
  - Both parts are side by side, part 1 left and part 2 right, with the level meters between them.
  - Knob 1 is LEVEL 1, knob 2 LEVEL 2, knob 3 PAN 1, knob 4 PAN 2 (in DUEL the pans are fixed and not shown).
  - Each part's cell reads MUTE and is lit in the part's colour while the part is muted.
  - Hold GLO and press **OCT-** or **OCT+** to mute or unmute part 1 or part 2.
- **TEMPO** is on the GLO TEMPO page. It is the one after MIXER (a tap of GLO opens MIXER first). To set the levels and pans of both parts from any page hold GLO:
  - The keys play notes.
  - Knob 1 is LEVEL 1, knob 2 LEVEL 2, knob 3 PAN 1, knob 4 PAN 2 (in DUEL the pans are fixed and not shown).
  With GLO held, **OCT-** mutes or unmutes part 1 and **OCT+** part 2. Each cell reads MUTE, lit in the part's colour while muted.
- **OCT-/OCT+** change octave when you let go of them; in dialogs OCT- means back and OCT+ means do it. Hold **OCT-** and turn a knob to reset that knob's card to its default (the octave then does not change).

## The menu
Hold **HOME**. Five tabs:
- **DISPLAY** (COLOR, LIGHTS, SCALE LIGHTS, ANIMATION, SCREEN OFF)
- **PANEL** (MULTI LOAD, HOME OPENS, KNOB ACCELERATION, BUTTON HOLD, STEP KEYS, STEP PREVIEW, LEAVING PERFORM, KEY VELOCITY, AFTERTOUCH)
- **MIDI** (NOTES, MIDI IN, PART 1 and PART 2 CHANNEL, MIDI LEARN, CLEAR LEARNED, and the duck channel and note of both parts)
- **AUDIO** (CLICK, CLICK LEVEL, COUNT-IN, TUNE, INITIALIZE SOUND)
  - **TUNE** is the frequency of A4 in Hz like a Roland keyboard's: 415.3 to 466.2 Hz in steps of 0.1 Hz, 440.0 at first.
- **SYSTEM** (RESTORE LAST, BUTTON MAP, USB AUDIO, GUIDE, ABOUT, DELETE ALL MY SOUNDS, ERASE DATA)
  - **USB AUDIO** (OFF at first): with OFF the FM-1 shows up on the computer as a MIDI device only, so the editor, the installer and MIDI work and no audio is streamed over the cable (the jacks sound the same). Turn it ON to record the FM-1 over USB. A change makes the unit leave the USB bus for a moment and come back.

Turn **SELECT** to go from row to row (on through the tabs). Turn any knob or press OCT+ / OCT- to change the value. HOME closes it. A tab with more rows than fit shows a second page (1/2 at the bottom right). INITIALIZE SOUND, CLEAR LEARNED, DELETE ALL MY SOUNDS and ERASE DATA ask first. BUTTON MAP and ERASE DATA open with OCT+ only; the bottom line says so.

Defaults worth knowing: KNOB ACCELERATION ON, CLICK REC (the metronome only while you record on the sequencer pages), USB AUDIO OFF, and MULTI LOAD keeps your play mode (loading a multi keeps your PLAY MODE, XFADE and SPLIT; set it to take the multi's).

**BASS MONO** is a sound setting, so it is not in the MENU: see [the stereo picture](#playing-and-modulation).

## Make a first sound
1. Turn **PRESETS** to hear sounds. Turn **ALGORITHM** to select part 2 and load another.
2. On TIDE SETTINGS, the PLAY MODE row, try DUEL, STEREO, LAYER.
3. Press **HOME** for the first page: the sound you hear, by name, with its waves.
   - Its four knobs belong to that sound and say what they do: a bass has CUTOFF, RES, DECAY and SAT (its SATURATION), a pad CUTOFF, DRIFT, ATTACK and REVERB, an ATMOS sound the four of its place (rain has AMOUNT, CLOSE, SIZE and WIND).
   - Hold **OCT-** and turn a knob: that value goes back to how the sound was loaded.
   - Hold **OCT+** and click knob 1 for a new random End B; hold **OCT-** and turn **PRESETS** left to get the one before back (right: the new one again).
   - **MORPH is on the next page, AUTO TIDE:** knob 1 moves the sound from A to B by hand (two steps a click).
   - **Back to the original:** on AUTO TIDE hold **OCT-** and turn knob 1. The sound goes back to how the multi loaded it and the glide stops. Your knob edits stay.
   - On this page **ALGORITHM** has three positions, PART 1, the middle and PART 2.
   - The middle selects both parts (the knobs are CUTOFF, SAT, DELAY and REVERB and move both, each from its own value; both part numbers light up) and plays the mode of the PLAY MODE row on TIDE SETTINGS; the header names it, LAYER, STEREO or DUEL.
   - PART 1 and PART 2 play that part alone on every key.
   Tap HOME once for AUTO TIDE and once more for TIDE SETTINGS. TIDE SETTINGS has eight rows:
   - STYLE, MODE, ARC, AMOUNT, then REC, PLAY MODE, XFADE and SPLIT.
   - AMOUNT is how far a roll goes.
   - STYLE DUB is the default.

   To hear it: on AUTO TIDE hold **OCT+** and turn knob 1 right (stopped, this starts PLAY too): the parts' sounds evolve by themselves while the patterns play as stored. With no notes coming in TIDE plays its own chord on C; send or hold one note to set its key. The [TIDE guide](TIDE_GUIDE.md) has the rest.
4. Press **SAVE**. The first page is **PATCHES**: the 188 factory sounds, #1 to #188, then the sounds you saved, U1, U2 and so on.

   - The factory sounds are sorted by type: basses #1 to #24, acid #25 to #32, leads #33 to #54, pads #55 to #91, plucks #92 to #112, keys #113 to #151, effects #152 to #188. They always stay in the list. You can save up to 150 sounds of your own.
   - **Hold SAVE** asks where the sound goes. On a factory sound it makes a new one of yours at the next free number, `SAVE AS U26?`. On one of yours it asks `OVERWRITE U2 NAME?`.
     - Turn **knob 1** in the dialog to pick another number.
     - Turn **knob 2 (RENAME)** to give the sound a new name first: the NAME screen opens; OCT+ there brings you back to the dialog with the new name. OCT+ says yes.
   - A sound of yours at that number is replaced. A factory sound never is.
   - If TRAVEL has moved the part to another sound, the dialog adds "SAVES THE LOADED SOUND / KEEP FIRST = AS HEARD": SAVE stores the sound as loaded, so do KEEP first to save what you hear (TIDE guide, KEEP).
   - To delete one of your sounds, use **Delete** in the web editor. MENU > SYSTEM has DELETE ALL MY SOUNDS.
   **Tip:** a short press of SAVE opens the SAVE page you used last, with its list where you left it. From a sequencer page (STEP, PARAMETER LOCKS) it opens PATTERNS; the first press after power-on opens MULTIS in LAYER and PATCHES in DUEL and STEREO. SELECT moves between PATCHES, PATTERNS and MULTIS. Hold SAVE on PATTERNS or MULTIS saves over the slot you picked (`OVERWRITE P01 DUB CHORD?`, OCT+ yes); an empty multi slot asks for a name first.

## Saving things
- **PATCHES**: the 188 factory sounds, #1 to #188, then the sounds you saved, U1 and on ([every number, with its MIDI program](PATCH_NUMBERS.md)). Up to 150 sounds of your own fit; after that SAVE says STORE FULL. Every sound can have a star, yours and the factory one it began as each their own.
  - **The list order:** the numbers. An empty place is not listed. After the last of yours comes #1 again.
  - A new sound gets the next free number from U26 on, then from U1 on. A deleted number is free again; the others keep theirs.
  - **Knob 1 PATCH** steps the list you see and loads each sound.
  - **Knob 2 TYPE** filters by kind: ALL, BASS, ACID, LEAD, PAD, PLUCK, KEYS, FX, and FAV (your favourites) last.
  - **Knob 3**: a turn left puts the star on the sound or takes it off, a turn right opens the save window (the same as holding SAVE). One turn is one change; let the knob rest for a moment before the next. Both are for the sound that plays, also when the filters leave it out of the list.
  - **Knob 4 ENGINE** filters by engine: ALL, ANALOG, FM6, WHEEL, PHYSICAL, NOISE, WAVE, GROUND, ATMOS. TYPE and ENGINE work together (PAD with WAVE: the WAVE pads), and each only offers what has a sound under the other. Neither changes the sound that plays, and both are kept over a restart.
  - **MENU > SYSTEM** has DELETE ALL MY SOUNDS (the factory sounds stay), **MENU > AUDIO** has INITIALIZE SOUND, the plain sound of the engine for the selected part. Both ask first.
  - **A number is not a MIDI program.** The programs are in [PATCH_NUMBERS](PATCH_NUMBERS.md). Banks 3 and 4 always load a factory sound. Banks 0 to 2 load what is saved in a place, else its factory sound. The bank is CC32, with CC0 at 0. A program change to an empty place says so (`U26 EMPTY`) and leaves the sound as it is.
  - CC119 (any value but 0) just before a program change on a part's channel (STEREO or DUEL) makes that program change glide: a factory sound of the engine the part plays goes on the other MORPH end, and one AUTO TIDE trip glides there with AUTO TIDE's TIME and the STYLE's wash, from the next downbeat, while PLAY runs, or on an external MIDI clock that arrives without a Start (then from the next beat); notes are not cut, and the part's arp and chord stay as they are (a plain program change sets them to the new sound's). In banks 3 and 4 it glides into the factory sound of a place you saved in, too. Another engine or a sound of your own loads as before, and so does every program change while AUTO TIDE's own trip runs. CC119 0 cancels. Made for a sequencer that picks the FM-1's sounds.
  - Saving needs the transport stopped.
- **PATTERNS**: 32 named, overwritable step patterns (P01 to P32). P29 to P32 are USER slots (empty until saved); the default patterns they stand in for stay listed after them, read-only. The picked entry is opened with a preview of its 16 steps (or NO SEQUENCE). The page always opens with LOAD picked: knob 1 to the pattern, OCT+ loads it (knob 3 picks SAVE instead). **To save a pattern**, hold SAVE on the PATTERNS page: the picked slot is offered over itself (`OVERWRITE P01 DUB CHORD?`), OCT+ writes it and OCT- cancels. Saving does not need STOP: the pattern is kept at once, and it goes to flash when nothing plays.
- **MULTIS**: 27 slots (M01 to M26, and M27 EMPTY, a blank template) that hold both parts, effects, arps, patterns, mode and morph settings. The page always opens with LOAD picked.

  - **Factory multis**, a genre each: dub (M01 DUB BASIC, M02 DUB CHORD, M03 DUB MINIMAL, M04 DUB ROOTS), house (M05 HSE JUNO, M06 HSE RHODES, M07 HSE CHICAGO, M08 HSE LOFI), tech (M09 TECH DETROIT, M10 TECH SOUL, M11 TECH MINIMAL, M12 TECH HYPNO), acid (M13 ACID HYPNO, M14 ACID TWO 303, M15 ACID LINES), electro (M16 ELEC ROBOT, M17 ELEC DEEPSEA, M18 ELEC WARPED and M19 ELEC CRISP: IDM, M20 ELEC OUTRUN: synthwave), ambient (M21 AMB TECHNO, M22 AMB JUNGLE: atmospheric drum & bass, M23 AMB BERLIN, M24 AMB LOOPS) and two drones, M25 AMB DUNEHORN and M26 AMB GROWL.
  - Every slot M01 to M26 can be saved over, renamed and erased; ERASE brings the built-in multi back. TIDE plays the two drones as STYLE DRONE (hold a chord around C3, PLAY with AUTO TIDE on) while their slot still holds the built-in one.
  - **The preview:** the list shows three rows with the picked multi opened under them. Both parts' sound names, ARP / SEQ / OFF and their first 16 steps (or NO SEQUENCE) before you load. A record that does not load reads DAMAGED.
  - **Loading:** turn knob 1 to the multi you want, press OCT+ to load it. Knob 3 picks SAVE instead. Loading a multi sets its own levels, pan, mute and sends and the effects it stores (chorus, delay, reverb with their settings), whatever the mixer was. It leaves your MIDI settings, the clock source, TUNE and the master effect BASS MONO as they are. BASS MONO is a setting of your unit, not of the multi.
- To start from scratch (erases settings, patches, multis, patterns, the user wave tables and the FM6 voice bank): MENU (hold HOME) > SYSTEM > ERASE DATA. A reinstall alone keeps your data.
- **WAVE user tables:**
  - WAVE's TABLE knob has three positions for tables of your own near its end, just before FORMANT, BASIC SHAPES and CHORD STACK: **USER 1**, **USER 2**, **USER 3**.
  - A slot shows its table's name (USER 1 to 3 when the table has none), and **EMPTY** until filled; an empty slot plays a sine.
  - Create a table in the editor from a WAV file—a single-cycle wave, or a wavetable file like those Serum and Vital export—then send it to a slot on the unit. The unit keeps it: **ERASE DATA** erases it, an update does not.
  - **A user table is reduced to 19 frames and 64 harmonics and the phases are not kept**, so it sounds like the file's spectrum, not exactly like the file.
  - A patch that uses **USER 2** on a unit where **USER 2** is empty plays a sine.
  - The editor's **WAVETABLES** tab does all of this; see [EDITOR_LIBRARIAN.md](EDITOR_LIBRARIAN.md).
- **Patch library in the editor:** the editor's PATCHES tab exports one patch, a selection or the whole bank to a file, imports patch files and **DX7 `.syx` files** (each voice becomes an FM6 patch) with a preview and your choice of numbers, copies and swaps your sounds by dragging, and loads a dropped patch into a part without saving. The WAVETABLES tab takes dropped WAV files and shares tables as small files. See [EDITOR_LIBRARIAN.md](EDITOR_LIBRARIAN.md).
- The device backup lives on the installer page, and the editor's **Backup** page. It holds:
  - Patches, MULTIs, PATTERNs, the user wavetables, settings, and the current music.
  - **Back up before you update, and before you switch between the stable and the beta build.**
- The backup includes TIDE's own settings (the TIDE SETTINGS rows). A restore brings them back; a backup made by an older build holds none of them and leaves the unit's TIDE settings as they are.
- The FM6 voice bank (SLOT B1 to B32) is in the backup, too. A backup made by an older build has none of it and leaves the unit's bank as it is.
- A restore reports every object that failed and still restores the others. A full patch store (150 sounds of your own) reads **STORE FULL**.

## Playing and modulation
- **ARP**, **SEQ**, **PLAY/STOP**, **REC**:

  Each part has its own arp. The SEQUENCER arp mode plays a pattern of 1 to 64 steps (16 in a new pattern).

  - The arp plays the velocity of the newest key (an ACCENT step of ARP SEQ is **127**).
  - A key pressed while PLAY runs starts the arp on the next ARP RATE step of the transport, so it stays on the grid.
  - SWING (on ARP 2/3, the pattern page and the GLO TEMPO page) sets where the offbeat lands in a pair of steps: **50 %** is straight, **66 %** a triplet feel, **75 %** the most; a part's SWING and the global one add above 50 %.

  REC arms recording on the sequencer pages (STEP, PARAMETER LOCKS) and in the SEQ layer.
  On every other page (HOME too) a tap of REC is the HOLD switch for the part or parts the keys play (both in LAYER; its light is bright when HOLD is on).
  To record from HOME hold **SEQ** and tap **REC**.

  Once the selected part is armed, a tap of **REC** disarms it on every page and leaves HOLD alone.
  If only the other part is armed, that tap becomes the HOLD switch instead.

  On a part whose pattern plays without keys (ARP SEQ) the pattern keeps playing while REC is armed.
  The keys sound as you play them and are added to the pattern, to play back as played.

  - **ADD** (default): the REC row of TIDE SETTINGS adds the note to a step that already holds notes.
  - **REPLACE**: the first note you play into that step in a pass takes the place of the old ones (a chord played together stays).

  A key held for a whole loop on a part without an arp fills the pattern with that note.

  Hold **SEQ** and press **C4 SWELL** (a whole new wave) or **D4 RIPPLE** (a few notes move): it changes the part you press it on, at once, and leaves the other part as it plays; **OCT-** + a PRESETS turn takes it back. The header says how many steps changed (RIPPLE  3 STEPS).

  Holding **SEQ** shows the SEQ tools (QUICK SEQ  PART 1 or PART 2: the part they act on). Every tool is one undo: hold **OCT-** and turn **PRESETS**. **G4 KEEP** makes the sound TIDE plays now the part's own.

  **Clear one step:** on the SEQ > STEP page move the cursor with knob 1 and tap **EDIT**. The step and its parameter locks are cleared (STEP 5 CLEARED) and the cursor moves on; hold **OCT-** and turn **PRESETS** to bring it back. To clear the whole sequence, hold SEQ and press **F3 CLEAR**, or hold REC and turn knob 4.

  While a part is armed for recording, a red dot shows in the bottom row of every page, next to the page number.

  **PLAY/STOP** lights **green** when stopped and **red** when playing (it blinks red on each beat of the count-in).
  When stopped, a short press of PLAY/STOP starts on its release.
  Holding it for **0.6 s** (or pressing it twice) is **STOP ALL**: it silences everything, the delay, chorus and reverb tails too.
  A single press of STOP leaves the tails to ring out.
- Two envelopes, two LFOs and an 8-slot modulation matrix per part. AMP ENV is the amplitude envelope, ENV 2 the filter envelope.
- **Filters:** every engine has the multimode filter, on the page MULTI FILTER.
  - **MULTI FILTER:** CUTOFF, RES, MODE and SLOPE.
    - RES gives resonance over the whole knob. On the 12 dB slope the peak is about 1 dB at 25 %, 6 dB at 50 %, 11 dB at 75 % and 17 dB at 100 %.
    - CUTOFF is smoothed over a few milliseconds, so a sweep or CC74 does not zipper.
  - **What moves its cutoff** sits where it comes from:
    - **MULTI KEY TRACK**, SUB OSC's knob 4, makes the cutoff follow the note you play, from -100 to +100 %. A new or initialised sound starts at +51 %. Each factory sound has its own value, 0 for most basses.
    - The filter envelope's amount is FILTER ENV DEST's knob 1, LFO 1's is LFO 1 DEST's knob 2.
  - A second filter, the **TWIN FILTER**, comes after the first. TYPE is OFF at first; TWIN MOD and TWIN CHAIN show only while it is on.
- **Quick edit:** hold **EDIT**, **LFO**, **ENV**, **ARP** or **GLO** for a moment and the four knobs become performance controls.

  The header changes to show which quick layer is active: **QUICK EDIT**, **QUICK LFO**, **QUICK ENV**, **QUICK ARP** or **QUICK GLO** with a small bolt; it also shows the one part they edit.

  - **EDIT:** cutoff, resonance, filter mode (the multimode filter, the same on every engine), release.
  - **LFO:** each LFO's rate and its cutoff amount (LFO 2's goes to the **TWIN FILTER**).
  - **ENV:** attack, release, the filter envelope's amount and decay.
  - **ARP:** mode, rate, gate, octaves.
  - **GLO:** level and pan of part 1 and part 2, as on the **MIXER** (the mutes on **OCT- / OCT+**), with the level meters, also over **PERFORM**.

  In every quick layer the keys still play. Let go and you are back on your page; a short press opens the page as always.
- **FX** (the part's own pages: FX, INSERT, EQ, DUCK; the send levels are on the FX page; chorus, delay and reverb, being the instrument's, are pages of the GLO button):
  - **FX page**: KNOB 1 DISTANCE, KNOBS 2 to 4 how much of the part goes to the chorus, the delay and the reverb. DISTANCE moves the part back into the room: its own sound fades (half way about 3 dB, at the end 24 dB), what it sends stays, so more and more only its room is left: a pad stands behind a 303 without getting smaller. Give the part some REVERB or DELAY first. 0 is near, the sound as it was; it is saved with the patch, morphs, and CC 108 moves it. A factory sound picked by MIDI program change leaves the part where it stands, as it leaves the ducker; one loaded on the unit starts near.
  - **insert** — part-level insert effect
  - **EQ** (per-part, EQ 1/2 / EQ 2/2: LOW FREQ, LOW GAIN, MID FREQ, MID GAIN; EQ 2/2: MID Q, HIGH FREQ, HIGH GAIN and SATURATION, the part's warm distortion; a band at 0 dB runs no EQ code; the panel draws the curve of the three bands)
  - **ducker** (per-part: SOURCE — OFF, TEMPO PUMP (a built-in pulse), OTHER PART, or MIDI NOTE, a note on a channel, both set beside it on DUCK 1/2; a factory sound loaded by MIDI program change, a box glide and TRAVEL keep the part's ducker; a sound loaded on the unit, or a saved one, brings its own; a new sound starts at OFF and shows only SOURCE until you pick one; with MIDI NOTE, knob 2 of DUCK 1/2 is the CHANNEL and knob 4 the NOTE)
  - **chorus** (in STEREO and LAYER the chorus is stereo, the left and the right of the sound sweep a quarter turn apart; RATE and DEPTH work as before, but above a RATE of about 0.4 Hz DEPTH sets a pitch swing that stays the same as RATE rises, so a fast chorus stays a chorus; the delay's modulation does the same above a MOD RATE of about 0.5 Hz. In DUEL the chorus stays as it was, on each part's own side)
  - **delay** (DELAY 1/2 starts with MODE:
    - DIGITAL, the plain delay.
    - PING-PONG, the repeats alternate left and right.
    - RANDOM: on a random share of the beats the repeat is retriggered, reversed, or an octave up or down.
    - OCTAVE UP: octave-up repeats.
    - In RANDOM and OCTAVE UP the MOD DEPTH card on DELAY 2/2 (the delay's modulation depth) is CHANCE, the share of beats (40 % when you switch in with it at 0). The beat is the delay's TIME.
    - In those two modes the MOD RATE card is not shown, and the cards after it move up one knob. A hidden card never leaves a gap on a parameter page.
    - In those two modes the repeats do not alternate left and right, that is PING-PONG.
    - SPREAD is the stereo width. It is not shown in DIGITAL, nor in DUEL, where there is nothing to spread.
    - The pages run top-down: MODE, TIME, FDBK, COLOR, then SPREAD, MOD RATE, MOD DEPTH, MIX last.
    - **TAILS**, GLO's page 6, is what happens to the echoes. KNOB 2, ECHO TO ROOM, 0 to 100 %, sends the repeats into the reverb, so they melt into a room; 0 keeps them dry. It starts at 50 %. KNOB 3, KICK DUCK, 0 to 100 %, lets each kick push the echoes and the reverb down; they swell back in 200 ms. The kick is the duck note of MENU > MIDI (channel 10, note 36 on a new unit); it starts at 65 %, 0 is off, and without kicks over MIDI nothing changes. Both are settings of the unit, in no patch or multi. KNOB 1, COLOR LFO, 0 to 15, is a slow wave at 0.25 Hz that swings the echo's colour darker and brighter, 8 colour units a step each way, so the repeats move like a hand on a dub echo's tone control. 0 is off. DUB BASIC uses 5, DUB CHORD 2, and a multi stores it.
    - A TIME that does not fit the delay line (1/2 at 77 BPM, for example) is halved until it does, in every mode. The TIME card shows the note value that plays.
    - In DIGITAL and PING-PONG a change of TIME, TEMPO or an external clock bends the repeats like a tape instead of clicking.
    - In DUEL all four modes work, mono on each part's own side. PING-PONG sounds like DIGITAL there, because a ping-pong needs two sides. The RANDOM and OCTAVE UP events stay in the middle of the part's side.
  - **reverbs** (REVERB page, TYPE: ROOM, SPRING, HALL, SHIMMER, RESONATOR and PLATE: a smooth stereo plate; SIZE is how long the tail lasts, DAMPING how dark it gets, and LOW CUT on K4 cuts the bass that goes into the reverb so it does not get muddy: OFF or 20 Hz to 2 kHz, 299 Hz by default; it works on every reverb type). The SHIMMER and RESONATOR reverbs come from JIANT; RESONATOR's resonances stay in tune as DAMPING rises
  - **SHIMMER** (with TYPE SHIMMER, a second page SHIMMER follows REVERB (it is not shown for the other types, the GLO button and SELECT skip it): PITCH sets the shimmered part, UP (an octave up, as before) or DOWN (an octave down), and DRIFT (0 to 100 %, off by default) lets its pitch drift slowly so the shimmer does not stand still; 40 is a gentle drift, 100 a wide one. Both are saved with the multi.)

**PERFORM.** Hold **FX** for a moment (or hold FX and press a white key) to open the PERFORM page.

- The 16 white keys are effects that last while you hold them, four per group of keys:
  - 1/8, 1/16 and 1/32 (repeats), and REV (reverse);
  - TAPE (the tape stops), FREEZE, OCT+ and OCT- (an octave up or down);
  - FLG (flanger), PHS (phaser), DRV (drive) and PUMP;
  - GLIDE A and GLIDE B (they glide to A or B), MUTE 1 and MUTE 2.
- The black keys still play notes, and in PERFORM they play in the scale. They follow the SCALE and ROOT of the SCALE page even if OFF-SCALE says PLAY; with SCALE CHROMATIC they play as they are.
- Knob 1 is MORPH.
- Knob 2 is SPACE (left a smaller room, right a huge one).
- Knob 3 is KILL (left low-pass, right high-pass, OFF in the middle).
- Knob 4 is DEPTH (how strong the held effects are).
- Here ALGORITHM picks PART 1, the middle (both parts) or PART 2, the same setting as on the HOME pages. PRESETS changes the sound of that part, or of both, each from its own sound.
- SELECT is BALANCE between the two parts.
- Knob 2 SPACE is the only SPACE knob; the MIXER page has none.
- Tap FX to go back to where you were. SPACE and KILL then fade back to neutral in under half a second. They do the same when you load another patch or multi.
- If you want them to stay as you left them, set MENU > PANEL > LEAVING PERFORM to KEEP.

**MODULES.** On the GLO pages (tap GLO, then SELECT: MIXER, TEMPO, CHORUS + STEREO, DELAY 1/2, DELAY 2/2, TAILS, REVERB, SHIMMER with TYPE SHIMMER, COMPRESSOR, MODULES; these pages draw in a third colour of their own, neither part's; ALGORITHM still picks the part the keys and the other pages use, but nothing on these pages):
- Four switches turn whole parts of DUELL off for the unit: knob 1 ARP, knob 2 SEQ, knob 3 SENDS, knob 4 PART FX.
- Each is ON (the default) or OFF (turn left for OFF, right for ON).
- ARP OFF: the keys play directly, no arp.
- SEQ OFF: PLAY runs the tempo and the arps but no stored steps (you can still edit them).
- SENDS OFF: no chorus, delay or reverb, which saves a lot of CPU.
- PART FX OFF: no SATURATION, insert, EQ or ducker.
- They are kept when you power off but are not part of a patch or a multi.
- Your settings on the other pages stay as they are.
- A page of a module that is OFF shows a notice in place of its cards.
- Turning any knob there jumps to MODULES.

**The ducker's MIDI note.** A part whose DUCK source (FX > DUCK 1/2, SOURCE) is MIDI NOTE ducks when its note arrives on its channel. With that source DUCK 1/2 shows both: knob 2 CHANNEL (10 on a new unit), knob 4 NOTE (C2; ANY is every note), for the selected part. MENU > MIDI, page 2, has the four of both parts. They belong to your unit like the MIDI channels: a patch or a multi never changes them.

**NOTES: UNIT or BOX.** MENU > MIDI > NOTES says who plays the notes.

- **UNIT** (the default): everything works as this manual says.
- **BOX**: a sequencer outside plays and the FM-1 is the sound alone. Each note plays for as long as it is held, as it was sent: no arp, no steps, no scale, no chords and no HOLD, also with a sound that was saved with them. Their pages (ARP, STEP, PARAMETER LOCKS, SCALE, CHORD, PATTERNS) leave the round, the ARP, SEQ, SCL and REC buttons only say where the switch is, and MODULES shows ARP and SEQ as OFF.
- GROUND, which plays by itself on UNIT once a key started it, ends with the beat after its note.
- PLAY still runs the clock, so AUTO TIDE, the LFOs in sync and the delay go on as before, and the RESONATOR reverb keeps the scale it is tuned to.
- Nothing is deleted. Back on UNIT every sound, pattern and scale is as you left it.

**COMPRESSOR.** A compressor on the whole output, on its own GLO page (tap GLO, then SELECT). Four knobs:

- **RATIO** (OFF, 1.5:1, 2:1, 3:1, 4:1, 6:1, 8:1, 12:1, INF; knob 1).
- **THRESHOLD** (-40 to 0 dB).
- **ATTACK** (0.1 to 100 ms).
- **RELEASE** (20 ms to 2 s).

The two times are in fine steps (40 a decade; the defaults are 10 ms and 200 ms).

- It starts at **RATIO OFF**: the sound is exactly what it was, and only RATIO is shown.
- Turn RATIO up and the compressor is on and the other three appear.
- The panel draws the curve (input across, output up) and a bar of how much it turns the sound down right now.
- The makeup gain is automatic: half of the reduction a signal at -8 dB would get is given back, so switching it on does not make the music louder (the makeup is at most +6 dB).
- ATTACK and RELEASE are the times to cover 63 % of the change in dB.
- It squeezes the left and right together (one gain for both), with a soft knee.
- A slow ATTACK lets the start of a note through; a quick RELEASE can pump.
- Start with 2:1 or 3:1, THRESHOLD a little under your loudest peaks, ATTACK 10 ms, RELEASE 200 ms.
- It works in STEREO and LAYER, not in DUEL (the cards are not shown there).
- It belongs to the unit, not to a multi: it is kept when you power off but a multi load does not change it, and ERASE DATA resets it to off.

**The stereo picture.** The GLO page **CHORUS + STEREO** holds the chorus (knob 1 RATE, knob 2 DEPTH) and two controls of the whole output:

- **BASS MONO** (knob 3) makes the output mono below the frequency you pick (OFF, or 40 to 400 Hz; 100 to 150 Hz is the usual club setting), so wide effects do not smear the bass. It starts at 200 Hz on a new unit and belongs to the unit, not to a multi or a patch.
- **WIDTH** (knob 4).

The master's last stage is a limiter with a soft knee: up to the limiter's threshold (-5.2 dBFS) the sound passes exactly as it is. **WIDTH** (0 to 200 %) makes the stereo picture narrower or wider:

- 100 % is off,
- 0 % is mono,
- 200 % is twice as wide.

Wider only works above 125 Hz, so the bass is never spread, and the mono sum never changes. WIDTH starts off (the sound is exactly what it was). Both work in STEREO and LAYER (in DUEL they are not shown). It belongs to the unit like the COMPRESSOR:

- kept when you power off,
- not changed by a multi load,
- reset by ERASE DATA.

**Piano roll (editor).** In the web editor each part has a PIANO ROLL tab for its step pattern, and a ROLL button that opens it across the whole window. See [EDITOR_ROLL.md](EDITOR_ROLL.md).

## More ways to move a sound

- **WAVE** (the engine of the wavetables). Tap **EDIT** to go from page to page: first ENGINE with TABLE, POSITION and STEPS, then two pages titled WAVE.
  - **The first WAVE page:** HARD SYNC, DETUNE, **WARP AMOUNT** and **WARP MODE**. The mode says what the amount does: BEND (a pulse width for any wave), MIRROR (hollow), FM, QUANT (stepped, digital), FOLD, FLIP, PWM, AM or RM. At amount 0 every mode is the plain wave.
  - **The second WAVE page:** **POSITION SPREAD** (UNISON only: each voice reads the table at its own place, for wide moving pads), **FILTER ENV TO WARP** and **FILTER ENV TO POSITION** (how far the filter envelope moves them; each takes one of the matrix slots, and says MATRIX FULL when none is free), and **SPECTRAL**.
  - **SPECTRAL** makes the table's harmonics move as POSITION goes through it: STRETCH, COMB, DRIFT, SING, RISE or VOWEL, each from 1 (a little) to 4 (a lot), OFF at first. A held chord fades out and in for a moment when you turn it.
- **ANALOG**: **OSC 2 INTERVAL**, the last card of the page titled ANALOG (knob 3; knob 4 with the WAVE PWM), puts the second oscillator up to 24 semitones above or below the first, for fifths, octaves and stabs. On the 303 waves (ACID, ACSQ) the last card is ACCENT, and MODE and SLOPE of the MULTI FILTER do nothing: a 303 has neither.
- **LFO 1 and LFO 2, WAVE**: **CHAOS** is a smooth curve that never repeats; **CHAOS STEP** holds a new value each cycle, a pattern that never loops. RATE, SYNC, FADE and POLARITY work as with the other shapes.
- **MENU > DISPLAY > SCREEN OFF** (NEVER at first; 5 to 60 minutes): the screen, its light and all key and button lights go out. Sound, MIDI and the clock go on. A key, button, knob or a clear turn of MASTER wakes it, and that first press plays nothing and changes nothing. MIDI does not wake it.

## MIDI
Part 1 listens on channel 1 and part 2 on channel 2 (editable).
- On the device: clock in, program change and bank select.
- The mod wheel (CC1) moves the MORPH fader and is also a matrix source.
- **MENU > MIDI** (hold HOME, SELECT goes through the tabs) has all of it: who plays the notes (NOTES), MIDI IN (each part on its own channel, or every channel plays the selected part), the channels of both parts, MIDI LEARN with CLEAR LEARNED, and the duck channel and note of both parts.
- **MIDI LEARN:** set it to ON; the menu closes and learn stays on. Go to the page of the control, turn its knob, then move the knob or fader of your controller. The line at the bottom says what it waits for. OCT- clears the CC of the control you turned, OCT+ ends LEARN.
- CC 70 morph, 102 roll (0 to 42 rolls End A, 85 to 127 rolls End B), 103 amount.
- CC 108 DISTANCE (0 near, 127 far), beside the sends: CC 91 REVERB, 92 DELAY, 93 CHORUS, each for the part of the channel.
- In LAYER, program change 0 to 26 on part 1's channel recalls MULTIs M01 to M27, the built-in ones or what you saved over them (bank 0 only).
- With an external clock, MIDI Start plays step 0 on the first clock pulse after it.
- The tempo is averaged over four beats so a steady clock keeps the delay time and the TEMPO display still.
- PLAY on this unit while a master's clock is arriving waits for the master's next bar (STOP, STOP ALL or the master's Stop cancel the wait).
- With no clock arriving PLAY starts at once.
- Not yet tested with a range of real MIDI devices.

## Next
[TESTING.md](TESTING.md) lists what to try and report. [TROUBLESHOOTING.md](TROUBLESHOOTING.md) if something misbehaves.
