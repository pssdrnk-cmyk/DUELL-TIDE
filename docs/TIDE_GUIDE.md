# TIDE: a player's guide

Five minutes. This guide describes the development line (the `1.4.0` betas, branch `jam11`). The stable `1.3.0` has older pages, sounds and engines; read [the guide at its tag](https://github.com/pssdrnk-cmyk/DUELL-TIDE/blob/tide-1.3.0/docs/TIDE_GUIDE.md) for it. The version of your unit is in MENU > SYSTEM > ABOUT; the [builds page](BUILDS.md) lists the builds.

Values marked *start* are suggestions for dub and house techno backgrounds, not defaults. Defaults are named as such.

## The idea

Every sound has two ends, **A** (your sound) and **B** (a variation of it), and a fader between them. TIDE moves that fader by itself, bar by bar, while the music plays; the pattern plays as you wrote it (your sequencer, or the box that plays the FM-1, plays the notes; TIDE evolves the sound). Over minutes the part evolves; nothing needs your hands. You can touch it whenever you like.

HOME's round, one tap of **HOME** each: **SOUND → AUTO TIDE → TIDE SETTINGS** (a tap of **HOME** from another page brings back the HOME page you were last on; after power-on that is SOUND, the first page). **ALGORITHM** picks PART 1, both parts or PART 2 on all of them.

**Header and footer.** AUTO TIDE and TIDE SETTINGS are titled by their name. The first page is titled by the kind and the number of the sound you hear, `LEAD #33`. A part's capsule shows its number and its letter, `1 A`, with no voices count. On AUTO TIDE and TIDE SETTINGS the tempo is on the footer's first line, `117 BPM`, right-aligned above the page number and the battery; the second line holds part 2's name, whole. The first page has one footer line: the other part's sound and its engine, the tempo, the page number and the battery.

**Is it running?** Every page has a small sign just before the tempo (before the REC mark when that takes the tempo's place): a grey square while stopped, a white triangle while the music plays (the theme colour with MIDI clock in), and two waves in the part's accent colour while AUTO TIDE moves. REC armed shows the red REC mark, as before.

**The A-B rail.** On AUTO TIDE, knob 1's line shows the fader as a rail: `A`, a track, `B`. The track fills in the part's colour from A to where the fader is, one track for each part knob 1 moves (two, part 1 above, when ALGORITHM is in the middle). A letter is white while the fader sits at that end, and in the accent colour while the glide is heading there. On the first page the colour tells you: the sound's name and values go from the part's A colour to its B colour (GREY has one colour for both).

**ALGORITHM and the play mode.** On the three HOME pages and in PERFORM it has three positions, a click each: PART 1, the middle, PART 2. The middle selects both parts and plays the mode the **PLAY MODE** row of TIDE SETTINGS is set to, and it is named after it: PART 1, LAYER, PART 2 (or PART 1, STEREO, PART 2; PART 1, DUEL, PART 2).

| Position | The keys play | The knobs, the fader and the glide act on |
|---|---|---|
| **PART 1** | part 1 alone, on every key, whatever PLAY MODE says | part 1 |
| **the middle: LAYER** | both parts on every key (with SPLIT set: below the split part 1, from it part 2) | both parts, each from its own value |
| **the middle: STEREO** | with SPLIT set: below the split part 1, from it part 2; SPLIT OFF: the last single part you picked | both parts |
| **the middle: DUEL** | as STEREO, with part 1 hard left and part 2 hard right | both parts |
| **PART 2** | part 2 alone, on every key | part 2 |

In the middle the header's title is LAYER, STEREO or DUEL, and both part numbers light.
- Changing the PLAY MODE row also moves ALGORITHM to the middle, so you hear the new mode at once.
- A multi saved in LAYER loads in the middle.
- **With PLAY MODE on LAYER, a move between a side and the middle lets go of the notes you hold** (a short dip): a held chord stops, play it again.
- With STEREO or DUEL the held notes stay.
- The edit pages still pick PART 1 or PART 2 only.

On these three pages a small dim pill beside part 1's capsule shows the busiest audio block of the last 4 seconds, in % of its time. A red badge beside part 2's capsule shows audio blocks missed recently (a click or dropout was possible); it goes away after a minute with no new miss.

## 1. SOUND (the first page)

The first page is the sound you hear: its name in large letters with its engine beside it, the sound itself as waves, and four knobs that belong to it, in whole words with their values. Everything on it has the colour of its part. MORPH is knob 1 of AUTO TIDE (section 2).

The four knobs follow the kind of sound. On an ANALOG sound:

| Sound | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Bass | CUTOFF | RES | DECAY | SAT |
| Lead | CUTOFF | RES | SAT | DELAY |
| Pad | CUTOFF | DRIFT | ATTACK | REVERB |
| Pluck, keys, percussion | CUTOFF | RES | DECAY | DELAY |
| FX | CUTOFF | RES | RELEASE | DELAY |
| A 303 (WAVE ACID, ACSQ) | CUTOFF | RES | ENV MOD | DECAY |

SAT is the part's saturation, warm distortion; EQ 2/2, knob 4, is the same value and writes the word in full. DRIVE on an engine's own page (ANALOG, WHEEL) is another control.

The other engines bring their own control:
- **WAVE** has POSITION on knob 2, the place in the wavetable. WARP is on the WAVE page.
- **FM6** has BRIGHT on knob 2 (an organ-like FM6 sound with nothing to brighten has CUTOFF, SAT, DELAY, REVERB).
- **PHYSICAL** has BRIGHT and DAMPING on knobs 2 and 3: how hard it is struck and how long it rings.
- **WHEEL** has BARS on knob 2, the drawbars.
- **NOISE** has COLOR.
- **GROUND** has RUN, TONE, ALIVE and TAIL.
- **ATMOS** has the four knobs of its scene, for the rain AMOUNT, CLOSE, SIZE and WIND. See below.

**ATMOS, places you play.** Hold one long note, low in the mix, and pick a SCENE on the ENGINE page. The part is one place, however many keys you hold.

| SCENE | What it is | Its four knobs |
|---|---|---|
| RAIN | a far wash, near drops | AMOUNT, CLOSE (far or beside you), SIZE (small high drops or big low ones), WIND (gusts) |
| WIND | gusts that whistle | FORCE, GUSTS, WHISTLE (it sings on your note), LEAVES |
| INSECTS | a warm night | SWARM (up to seven), SPEED, FAR, AIR (the night behind them) |
| CITY | cars going past | TRAFFIC (cars in bunches, or a stream), SPEED (faster falls further), FAR (the kerb or behind the houses), WET |
| PLANE | right over the house | JET (propellers or a jet), HEIGHT, HOLLOW (a plain roar or a ringing one), HOLD (it passes, or it hangs overhead as a drone) |
| SEA | waves on stones | SWELL (small and quick or big and slow), BREAK (heaves or crashes), PEBBLES, FAR |
| WHALE | calls that get answers | CALLS (a moan or a whole song), BEND (how far they glide), ROUGH, DEPTH (how far away) |
| SONAR | inside a submarine | PING (soft and rare or loud and often), ECHO (its returns: how loud, how far apart), HULL (hum and creaks), DEPTH |
| SPACE | falling radio whistlers | STORM (lightning), FALL (how long they fall), TONES (the chord under them), HISS |
| UNCANNY | someone asleep beside you, humming your note on each breath out | VOWEL, SIZE (a slow giant or a quick doll), AIR (sung or only air), WRONG (a breath held too long, then breaths that do not come while the note goes on) |
| ENDLESS | climbs, never arrives | CLIMB (down, still, up), ANCHOR (the pitch climbs, or only the light on it), BODY, SPLIT (middle: one climb; left: a second one a step ahead; right: a second one the other way) |

- **KEY** (EDIT page): how much of the place is in tune with your note. 0 is as in nature. Turned up, more and more of what happens (a drop, a call, a ping) lands exactly on the note's root, fifth or octave, and what sounds on (a whistle, an engine) bends there. From 100 up everything is on the note.
- **BEAT** (EDIT page): FREE lets things happen by themselves. From 1/16 to 4 BAR they fall on that line of the clock: the car is beside you, the wave breaks, the call lands. A new note sets something off soon, in the new key; the insects only take its pitch.
- **TIMBRE** of an LFO or an envelope moves the scene's first knob: a slow LFO 1 TIMBRE makes the rain come and go. The matrix reaches all four knobs, not SCENE, KEY and BEAT.
- **The kick:** one the insects do not expect silences them, a steady one they get used to. In SPACE it can be the lightning that starts a whistler.

**Both parts selected** (ALGORITHM's middle): each sound stands above its own wave, and the knobs are always CUTOFF, SAT, DELAY and REVERB. A turn moves both sounds by the same steps, each from its own value, and shows both values. PRESETS changes the part you had selected alone last; its number is the bright one.

These are the sound's own settings: they record into the pattern with REC armed, MIDI LEARN picks them, SAVE keeps them, and turning them never holds TIDE's glide. The values are what you hear now, also while a glide moves them. A value is dim while its knob does nothing, for example DELAY with GLO > MODULES SENDS OFF or the delay's MIX at 0.

**Hold OCT+ and click knob 1** (either way): End B becomes a new random roll; the fader stays where it is and the octave doesn't move. A roll replaces its end; **hold OCT- and turn PRESETS left** to get the End B from before the roll back (right: the roll again; UNDO ROLL B / REDO ROLL B). One step: of two rolls in a row only the last is undone, and the undo is gone as soon as something newer happens (a load, a lock edit, a SEQ tool, an edit of End B by hand, OCT- + K1 on AUTO TIDE). How far a roll goes is the AMOUNT row of TIDE SETTINGS.

**Hold OCT- and turn a knob:** that one value goes back to how the sound was loaded, at MORPH A, at B and anywhere between. To get the whole sound back, hold OCT- and turn knob 1 on AUTO TIDE.

- The waves show the sound like an oscilloscope:
  - a held note stands still,
  - a chord beats,
  - the selected sound's wave is the large one, the other sound's stands smaller behind it,
  - the newest wave in front, glowing (not in GREY, PAPER and MONO); a note makes it brighter,
  - the older ones fainter behind it;
  - at rest the lines lie flat.
- ALGORITHM picks whose: PART 1 or PART 2 bright with the other part dim, or both alike (the middle).
- A tap of **SAVE** opens the SAVE page you used last (PATCHES, PATTERNS or MULTIS), with its list where you left it.
- **Hold SAVE** saves the sound: a factory sound as a new one of yours (`SAVE AS U26?`), one of yours over itself (`OVERWRITE U2 NAME?`). With both parts selected each part is saved, and the dialog names the two numbers. Knob 1 picks another number.

## 2. AUTO TIDE (the page you live on)

The page is the water page: it always shows both parts, part 1 above part 2, and each part's steps stand in water.

- the water is **low at A and high at B**: it rises toward B as the glide goes and falls back toward A
- the surface is a gentle swell with three flat tones, darker lower down; in WAIT (slack water) it rolls at half the pace in moonlight; armed it holds still and dashed, stopped still and dim
- a step is a bar standing in the water, 6 to 32 px tall by its pitch
- the status is on knob 1's line, for example `RISE  TO B 2/16`

The part the knobs act on is drawn in full colour; the other part is dimmed.

In the steps:

- a hit is a bar standing in the water, taller the higher its pitch (a chord: its top note)
- a tie is a short bar
- the steps are drawn as stored (TIDE plays them as written)

The glide only moves while the transport plays. **STOP** pauses it; **PLAY** carries on from there.

| Knob | Name | What it does to the sound | Start |
|---|---|---|---|
| 1 | **GLIDE** | **A turn is MORPH by hand:** it moves the fader between A and B, two steps a click, and the header says where it is (`MORPH A`, `MORPH 64`, `MORPH B`). **Hold OCT+ and turn: the glide starts**, right to B, left to A. While the music plays it starts on the next bar; while stopped it starts PLAY too (not with an external clock or REC armed). **Turn two detents without OCT+ while it runs and it stops where it is**; turn on and you move the fader from there. The A-B rail shows where the sound is and lights the end it goes to. | OCT+ and right |
| 2 | **MODE** (K2) | What happens at each arrival (below). The MODE row of TIDE SETTINGS is the same setting. | EVOLVE (default, from STYLE DUB) |
| 3 | **TIME** | How many bars one trip takes: 1, 2, 4, 8, 16, 32 or 64. Longer trips also breathe more: the filter dips and the sends swell more over a long trip (full depth from 16 bars). Default 16. | 16 or 32 |
| 4 | **WAIT** | Bars to hold at each arrival before the next trip: OFF, 1, 2, 4, 8 or 16. Default 2. | 2 to 8 |

**MODE**

| Mode | Heard as |
|---|---|
| EVOLVE | Every dial steps one position toward its bound and turns around at each edge, never drifting further; step size grows at longer phrase boundaries (16, 32, 64, 128 bars). Always computed from your original, so it can't run away. |
| TRAVEL | Travels through factory sounds of the part's own engine (FM6 too); it never changes engine. It stays in the starting sound's role family: pads and keys; bass; lead and pluck; hits (PERC); textures and drones (26 marked sounds); the other FX, one-shots (a USER record in FX counts as one). It also keeps the starting sound's attack: a pad (AMP ENV's ATTACK at 78 ms or more) goes to other pads, a stab (SUSTAIN at 16 % or less) to other stabs, keys to keys; where the family has no other sound of that attack it takes any sound of the family. A sound with no other in its family rolls a new End B of itself, it does not leave its role. Never the other part's sound, and it skips the last 4 destinations where it can. Of those, it keeps to the 2 to 4 that play nearest your sound in loudness, so a swapped sound plays at the multi's level and the background keeps its level. |

STYLE DUB, DEEP, MINIMAL and DRONE use EVOLVE; AMBIENT and PEAK use TRAVEL. On the AUTO TIDE page knob 1's line says where the glide goes: TO B, or in TRAVEL the sound.

**The text on knob 1's line.** `TO B  3/16`: the glide goes to End B, bar 3 of 16. With an ARC running its phase comes first where both fit: `RISE  TO B  2/16` (the arc has no picture of its own); `RISE  DROP NEXT` after a drop by hand. In TRAVEL the number and the name of the sound it goes to, as much as fits. `WAITING  1/2` while the trip is held. `HAND  5 BARS`: your hand moved the fader, and TIDE takes the part back in 5 bars. `STARTS NEXT BAR` or, while stopped, `PRESS PLAY`: the glide is armed. `PAUSED`: STOP has paused it, PLAY goes on. At rest the line says how to start: `OCT+ + K1: GLIDE`.

**TAILS.** GLO's page 6 is TAILS, what happens to the echoes. ECHO TO ROOM (KNOB 2, 0 to 100 %, 50 % on a new unit) sends the delay's repeats into the reverb: a stab's echoes melt into a room. KICK DUCK (KNOB 3, 0 to 100 %, 65 % on a new unit) lets each kick (the duck note of MENU > MIDI) push the echoes and the reverb down; they swell back in 200 ms. Both belong to the unit, no multi changes them. COLOR LFO (KNOB 1, 0 to 15) is a slow 0.25 Hz wave that swings the delay's colour, so the repeats breathe. 0 is off; DUB BASIC uses 5, DUB CHORD 2, and a multi stores the value.

**DISTANCE.** The FX page's KNOB 1, for each part: how far back in the room it stands. Turning it up fades the part's own sound (about 3 dB half way, 24 dB at the end) and leaves its sends, so a pad with some reverb steps behind the 303 instead of getting quieter all over. 0 is near. It is saved with the patch and the multi, CC 108 moves it, and an End B you set by hand can stand further away than the Original: then the trip walks the part back into the room. No roll touches it. SATURATION is on EQ 2/2, KNOB 4.

Where two very different sounds cross, a short filter dip hides the change (the STYLE's wash, below). On a trip of 8 bars or more the sound closes over 2 bars, stays closed for 1 and opens over 2 (on a 1 to 4 bar trip, across the trip); FM6 sounds keep their sparkle through it. TRAVEL is the mode of STYLE AMBIENT and PEAK, or yours by hand; DUB, DEEP, MINIMAL and DRONE EVOLVE.

**OCT- + knob**: K1 goes back to your original sound (the glide stops), K2 drops the ARC at the next phrase (see ARC), K3 and K4 reset TIME and WAIT to the values of the STYLE on TIDE SETTINGS (the style you last chose, DUB if none: 16 bars, 2 bars). The page says what it set: TIME 16 or WAIT 2 (WAIT OFF). **OCT- + PRESETS** undoes the last sound you loaded, here as on every page where PRESETS loads a sound (UNDO/REDO PART 1).

## 3. TIDE SETTINGS (set and forget)

Eight rows: STYLE, MODE, ARC and AMOUNT for the tide, then REC, PLAY MODE, XFADE and SPLIT.
- K1 picks the row.
- **OCT+** the next value, **OCT-** the one before. Hold **OCT-** and turn **PRESETS** to undo the last sound you loaded; the value stays.
- Knobs 2 to 4 turn it too, one step a click.
- On AMOUNT, PLAY MODE, XFADE and SPLIT a knob moves by the clicks you turn.
- OCT+ and OCT- step AMOUNT by 5 %, XFADE by 10 % and SPLIT by an octave.
- Out of SPLIT OFF the first **OCT+** lands on MIDDLE, the next on the middle key's note.
- Four rows show at a time; a mark at the right edge shows where they are in the list.
- Under the rows, one or two lines say in plain words what the picked row does to the music.
- A value that does nothing in the present setup is dim, and knob 1's line says why.
- Saved over a power cycle (about 2 s after the change while stopped).
- Changes made during a running set are written at its next STOP, so switching the unit off mid-set loses them.

| Row | Values (default first) | What it does | Start |
|---|---|---|---|
| **STYLE** | DUB, DEEP, MINIMAL, AMBIENT, PEAK, DRONE, CUSTOM | The top row. One pick sets MODE, TIME, WAIT and ARC, and the wash, which has no row of its own (below). Changing MODE, TIME, WAIT or ARC by hand turns STYLE into CUSTOM and keeps your values and the wash of the style you came from. Step onto a style and back to CUSTOM, and CUSTOM brings your values back (until a power cycle). The presets are in the table below. | DUB |
| **MODE** | EVOLVE, TRAVEL (default EVOLVE) | The AUTO TIDE mode, the same setting as K2 on AUTO TIDE (section 2). The default comes from STYLE DUB: EVOLVE. | EVOLVE |
| **ARC** | OFF, RISE, DROP | In automatic EVOLVE / TRAVEL the tide follows a long shape made of 8-bar phrases: it rises (brighter sounds), holds a peak, then eases into a breakdown (softer sounds), and recovers. One arc is 40 to 64 bars in 8-bar steps: RISE 16 to 32 bars, PEAK 8 to 16, BREAK 8 to 16 (a DROP is its first 8), RECOVER 8. ARC changes the sound, never the notes: the parts play their patterns as stored. The arc moves PERFORM's FILTER while your K3 is at rest: the rise starts muffled (a low-pass near 400 Hz; on the first arc after PLAY only near 2.5 kHz) and opens bar by bar, its last 2 bars pull the low end out like a riser, the peak lands with the full low end on its first beat, and the breakdown keeps its notes without their weight (a high-pass near 140 Hz). Turn K3 and your filter plays instead. DROP drops on the first arc after PLAY (about 40 seconds in), then on about half of the arcs, and the shape differs from night to night. The status line shows the phase. STOP and PLAY only pause the arc: PLAY goes on where it was. A load (multi, project, pattern) or a K1 stop starts it again at RISE. **Hand drop:** hold OCT- and turn K2 on the AUTO TIDE page; the drop lands at the next 8-bar step (a second turn cancels it). | RISE |
| **AMOUNT** | 0 to 100 % | How far a roll may go, the selected part's (with BOTH each part moves by the same steps). *Start: leave it.* The musical roll has its own sensible scale. A sound or multi load keeps your AMOUNT. Not part of a STYLE. It still shapes a roll in TRAVEL (OCT+ and knob 1 on the first page), so it is never dim. | 15 % |
| **REC** | ADD, REPLACE | Live recording (REC armed while PLAY runs), not part of any STYLE: a STYLE pick leaves it and changing it does not turn STYLE into CUSTOM. ADD: a note you play into a step that already holds notes is added to them (a chord of up to 4; a MONO, LEGATO or UNISON part keeps one note per step). REPLACE: the first note you play into a step in a pass clears that step's old notes and takes their place; more notes played into the same step in that pass (a chord played together) are added; steps you do not play into stay as they are (nothing is erased as the playhead passes). A held note still ties the following steps in both. On an ARP SEQ part a key sets the step's note, in both modes: its steps hold one note each, so a second key into the same step takes its place. A key that the CHORD page turns into a chord sets the step to the key's own note. REC from stop arms and waits: the first key you play starts PLAY with its note on step 1 (MENU > COUNT-IN on: the count-in first, as before; an external clock: the master's start). In LAYER, while a part records only it hears your keys. Saved with the other settings. | ADD |
| **PLAY MODE** | LAYER, STEREO, DUEL | The output mode. LAYER: both parts on the keys. STEREO: both parts, one stereo field. DUEL: part 1 left, part 2 right. The header says PLAY MODE and the value. It names ALGORITHM's middle; changing it moves ALGORITHM to the middle. A change lets go of held notes. | LAYER |
| **XFADE** | 0 to 100 % | The velocity crossfade between the parts. LAYER only. | 0 |
| **SPLIT** | OFF, MIDDLE, then a note | The key split point: below it part 1, from it part 2. MIDDLE splits the keys in the middle wherever OCT- / OCT+ put them (the 14th of the 27 keys starts part 2: F#4 at octave 0; MIDI notes split at the note that key plays now). Acts in ALGORITHM's middle, in LAYER, STEREO and DUEL (with one part selected it says 2 PARTS ONLY). Out of OFF the first turn right is MIDDLE, the next the note it stands for. | OFF |

Every new End B is rolled MUSIC: five dials (bright, movement, shape, space, character) inside the ranges where that kind of sound actually lives, so a brighter end is not a louder one. Sounds saved earlier recall exactly the End B they had.

**What STYLE sets without a row.** Each STYLE has its own wash (the table below); it acts in automatic EVOLVE / TRAVEL:

- **Wash** (OFF, LOW, MID, HIGH): the breath of a trip: filter dip, send swell and a wash where sounds cross.

**ROLL ARP and ROLL PITCH** have no row (both OFF by default: rolls leave the arp and the pitch alone, which keeps drones in tune). A unit that had one switched ON keeps it, and a learned MIDI CC can still switch them.

**No notes coming in.** With no notes coming in TIDE plays its own chord on C; send or hold one note to set its key. A part that waits for keys with HOLD ALL on, or with an arp and nothing held, plays TIDE's own chord while AUTO TIDE runs; a key or MIDI note takes over and the part is yours until the next PLAY. A part with no arp, no steps and HOLD off stays silent until you play it.

**Your hand on the MORPH fader.** Move the MORPH fader with PERFORM's knob 1, the mod wheel or CC 70 while a glide runs, and TIDE holds only the part you moved. (AUTO TIDE's knob 1 stops the glide instead.) The other part and ARC go on. 8 bars after you let go, at the next phrase, TIDE takes the part back from where you left it (AUTO TIDE counts the bars: `HAND  5 BARS`). A sound load, STOP, HOME or a K1 stop end it as before.

**Loading.** A multi, project or pattern load starts as written: both loaded parts go back to End A, ARC starts again at RISE, and a running trip begins again from A (MODE and the auto state stay).

**Changing settings while a tide plays.** There is no need to stop it; each change lands at its own moment:

| When | Settings |
|---|---|
| At once (next step or bar) | STYLE's wash, REC (the next note you record), PLAY MODE, XFADE, SPLIT. ARC switched on starts a RISE; switched off it ends the arc. |
| At the next turn (when the trip arrives) | MODE, WAIT, TIME (also when a STYLE sets it; the page shows the new TIME at once, the bar count goes on with the trip that runs). |

Defaults with no saved settings (a new unit, or after ERASE DATA):
- STYLE DUB, that is MODE EVOLVE, TIME 16, WAIT 2, ARC RISE (and DUB's wash OFF);
- REC ADD, ROLL ARP and ROLL PITCH OFF.

Settings saved by an earlier build still load: a STYLE comes back as that style with this build's values, a record without a STYLE as CUSTOM with its values kept.

**STYLE sets** (MODE, TIME, WAIT, ARC, wash):

| Style | Five values |
|---|---|
| DUB | EVOLVE, 16, 2, RISE, OFF |
| DEEP | EVOLVE, 32, 4, RISE, LOW |
| MINIMAL | EVOLVE, 8, OFF, OFF, OFF |
| AMBIENT | TRAVEL, 64, 8, OFF, HIGH |
| PEAK | TRAVEL, 8, OFF, DROP, OFF |
| DRONE | EVOLVE, 64, OFF, OFF, HIGH |

DUB keeps the multi's own sounds and walks them (EVOLVE); TRAVEL, which travels through other factory sounds, is the mode of AMBIENT and PEAK, or yours by hand on the MODE row.

The built-in drone multis M25 AMB DUNEHORN and M26 AMB GROWL (SAVE > MULTIS) behave as follows:
- each has one part on a slow sequence over the held chord, while the other part holds the chord
- DUNE HORN: the horn swells once a bar — root, root, fourth, root
- AMB GROWL: a deep growling drone two octaves under the key (detuned low saws beating slowly over their sub), with a dark haze above it turning every 8 to 16 seconds — root, minor third, fifth
They play as DRONE without a trip here:
- while one of them is the multi loaded, STYLE shows DRONE and its values are DRONE's
- loading any other multi brings back the STYLE and values you had
- the saved STYLE never changes (a row you change while a drone multi is loaded lasts until then)

DRONE is for a held chord of one of the factory drone sounds with HOLD on (RAIN STRINGS #65, NEON BRASS #66, HORN SWELL #70, VOID SHIMMER #76, SAND THROAT #89, SOLAR WIND #152, IRON WORKS #155, GRID HUM #172):
- EVOLVE keeps the sound and slowly moves it between its two ends over 64 bars; it never waits at an end.
- ARC is OFF: a held chord needs no arc.
- Wash HIGH gives the slow breath.

AMBIENT is TRAVEL: it hops from sound to sound.

Dub-techno recipe: STYLE DUB, ALGORITHM LAYER (by hand: **AUTO TIDE** EVOLVE, TIME 16, WAIT 2 to 4; **SETTINGS** ARC RISE; DUB's wash is OFF, so the sounds keep their own level and space). Press PLAY, hold OCT+ and turn K1 of AUTO TIDE right, walk away.

## 4. MODE (output)

DUEL (part 1 left, part 2 right, effects separate), STEREO, LAYER, as in DUELL. There is no MODE page: the last three rows of TIDE SETTINGS are PLAY MODE, XFADE and SPLIT (REC sits between AMOUNT and PLAY MODE).

- PLAY MODE is **LAYER**, **STEREO** or **DUEL**.
- XFADE (**0 to 100 %**) acts only in LAYER. In DUEL and STEREO its value is dim, knob 1's line says **LAYER ONLY**, and turning does nothing.
- SPLIT (**OFF**, **MIDDLE**, then a note) acts in ALGORITHM's middle in any PLAY MODE. With one part selected XFADE and SPLIT say **2 PARTS ONLY**.
- PLAY MODE is what ALGORITHM's middle plays (section 1).
- They are not part of STYLE (changing them does not turn it into **CUSTOM**). They are kept as before (settings and multis).
- **MENU > PANEL > HOME OPENS** = **LAST** (the default) opens the HOME page you were last on (the first page after power-on); **SOUND** always opens the first page.
- **MENU > PANEL > HOME OPENS = SETTINGS** opens TIDE SETTINGS with the PLAY MODE row picked.
- **MULTI LOAD KEEPS PLAY MODE** (or **SETS PLAY MODE**) says whether a multi load changes these three rows.
- The MODE row near the top of TIDE SETTINGS and the AUTO TIDE page's K2 (**EVOLVE**, **TRAVEL**) are the tide's mode, a different setting.
- Dub chords on two parts: **DUEL** if you mix outside, **STEREO** for a single stereo out.

## Notes from a box (MENU > MIDI > NOTES)

With a sequencer or a computer playing TIDE, set **NOTES** to **BOX** (hold HOME, the MIDI tab, the first row). The FM-1 is the sound alone then:

- It plays the notes you send, for as long as they are held. Its own arp, steps, scale, chords and HOLD rest, and their pages leave the round (8 fewer).
- PLAY and the box's clock still run AUTO TIDE, the synced LFOs and the delay.
- Nothing is deleted. On **UNIT**, the default, all of it is back as you left it.

## First start

A new unit (or after ERASE DATA) comes up as multi **M02 DUB CHORD** with STYLE DUB (AUTO TIDE on EVOLVE).
- Its two 16-step patterns play on PLAY with no key held (ARP SEQ).
- Press PLAY.
- With no notes coming in, TIDE plays its own chord on C; send or hold one note to set its key.
- With REC armed, the pattern keeps playing. The keys sound as you play them and go into the pattern. The REC row of TIDE SETTINGS chooses ADD or REPLACE for ordinary parts.

## When the unit is busy

With heavy sounds and a moving morph the audio can get close to its limit. TIDE then backs off by itself, in steps, before it cuts anything:

- First a glide or a crossing moves in slightly coarser steps.
- Then a new note may take over a note that is already fading: the old tail stops when the new note starts.
- Then the delay's RANDOM and OCTAVE UP play as the plain delay.
- Only if that is not enough do fading notes end early.
- A held note ends only after the audio really missed a block.
- When the load is lower again it steps back one step at a time: about 1 s each for the first steps, about 3 s from LIGHT FX up (longer if the unit needed LIGHT FX again right after it ended, so the delay does not keep switching).
- Only LIGHT FX can be seen, in ABOUT; the other steps show nowhere.
- Nothing is stored and there is nothing to set.

## SEQ tools (hold SEQ)

Hold SEQ for QUICK SEQ. Its header names the part the tools act on, QUICK SEQ  PART 1 or PART 2: the selected part (with ALGORITHM in the middle, the last part you picked on its own). The white keys from F3:

| Key | Tool | What it does |
|---|---|---|
| F3 | CLEAR | Clears steps 1 to LENGTH (and their locks). |
| G3 | REVERSE | Plays the steps backwards. |
| A3, B3 | SHIFT <, SHIFT > | Moves every step one place earlier or later. |
| C4 | SWELL | New notes in the key, the rhythm kept. |
| D4 | RIPPLE | Moves a few notes inside the key, the rhythm kept. |
| E4, F4 | TRANS +, TRANS - | Every note one semitone up or down. |
| G4 | KEEP | What you hear becomes the part's own (below). |

- Each press is one undo: let go of SEQ, hold **OCT-** and turn **PRESETS**. While SEQ is still held, OCT- puts the part back as it was when you opened the layer (`OCT- PUT BACK` under the tools).
- SWELL and RIPPLE change the part at once and say how many steps changed (SWELL  12 STEPS) for 4 bars.
- Whole-sequence clear has two doors that do the same: F3 here, and REC held + knob 4 (which asks first).

**PARAMETER LOCKS.** The first row (ALL) is every lock of the part: **OCT+** clears them, after a question. The second is QUANTIZE. On a lock **EDIT** deletes it. The page says so at the right of knob 1's line.

**Clear one step.** On the SEQ > STEP page move the cursor with knob 1 and tap **EDIT**: the step and its parameter locks are cleared, the header says STEP 5 CLEARED and then how to undo, and the cursor moves to the next step. Hold **OCT-** and turn **PRESETS** to bring the step back. An empty step says STEP EMPTY and keeps your last undo.

## KEEP

In the SEQ tools, hold SEQ and press G4 (KEEP): the sound you hear now becomes the part's own, with one UNDO. Use it to freeze a good moment, then start the next tide from there. The header says SOUND KEPT (NOTHING TO KEEP when the tide has not moved the sound) for 3 seconds.

SAVE stores the sound as you loaded it, not the one TRAVEL (or MORPH TO) moved the part to. When you hold SAVE on a part that plays such a moved sound, the dialog says so above its question:
- "SAVES THE LOADED SOUND"
- "KEEP FIRST = AS HEARD"

To save what you hear, answer NO (OCT-), do KEEP, then hold SAVE again. With BOTH, the note shows when either part is moved. A part that was not moved, or that you kept, shows no note.
