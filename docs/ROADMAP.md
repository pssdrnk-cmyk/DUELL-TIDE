# TIDE roadmap

Updated 7 December 2026. What is already built is in the [CHANGELOG-TIDE](../CHANGELOG-TIDE.md). Older roadmaps are in [history/](history/); the audits of 8 November in [audits/2026-11-08/](audits/2026-11-08/); the firmware review of 9 November in [audits/2026-11-09/firmware-review/](audits/2026-11-09/firmware-review/REPORT.md); the musical review of TIDE and the multis in [audits/2026-11-09/musical-review/](audits/2026-11-09/musical-review/REPORT.md).

State words on this page: Released in bN, Ready (built and tested, waiting for a release), Built (waits for the FM-1 test), In progress, Planned (brief written, not built), Next, Later, Waiting on you.

## Now: 1.3.0, the fourth stable (B18)

The unit runs the beta **1.4.0-b1** since 1 December (jam11 `03d10825`, not published; see B19). Before it, it ran **TIDE 1.3.0** from 30 November (jam11 `17e91ad0`): 1.3.0-b1 with only the version changed, after the owner played it from 27 to 30 November ("all is good"). It is published as `tide-1.3.0` (the Latest release) and the `stable` branch points at it. The README and site pictures are re-shot on it (PR 180). **Focus (owner, 7 December): the integration with the owner's Blipbrain box** (the B19 rows on the sound glide). N4, N8 and K9 are dropped. The next feature that adds code needs flash room first (132 B left after B19).

**Before it, 1.2.0 (B16, B17):** the unit ran TIDE 1.2.0 from 22 to 27 November (jam11 `a6ca3858`): the owner's notes N1 to N3, N5 and N7, and the code cleanup N6. It is published as `tide-1.2.0`. The full Host tests run is the gate before any beta (`python work/tools/ci_full.py <sha>`); PR CI does not run all groups.

On 13 November jam11 was squashed into one commit (`512f97d`); the step-by-step history is kept in the tag `backup/jam11-history-2026-11-13`, and the commit ids quoted on this page (`54f0516`, `98c8a38` and others) are from that history.

| What | State |
|---|---|
| Keep the current patterns when a MULTI loads (owner idea, b13) | Idea: needs flash room (see above) |
| Reverb on the second core, to free CPU (K4) | Ready (B14 core2, branch `b14/core2`): ported onto jam11 with USB 48 kHz off. The reverb sounds the same (33 of 33 host renders bit for bit: the 26 multis, the STRESS TEST, every REVERB TYPE switched and BYPASSED mid-render), with no added latency. On the unit (17 November, TRAVEL 32): core 0's bus stage 25 to 34 % shorter (about 3.5 % of a half), M04 median 64.6 -> 61.0 %, M22 3 -> 0 missed; about 1.3 million reverb jobs, none silent or refused. M07 / M19 TRAVEL still skip (FM6 cost, lane skips2). The NOTES raise that spends the saving is Later 39 |

## B19: PATCHES types and the held note (1 December)

| What | State |
|---|---|
| PATCHES > TYPE: ALL, BASS, ACID, LEAD, PAD, PLUCK, KEYS, FX, FAV (no engines; PERC and OTHER only while a sound is in them) (owner) | On the unit since 1 December, waiting for the owner's test: 1.4.0-b1, PR 183 |
| A note held with empty patterns while playing (owner, 1 December): under AUTO TIDE a part with no arp, no steps and HOLD off stays silent; a HOLD ALL part keeps TIDE's chord (the owner's choice) | Done on the unit: 1.4.0-b1 (PR 184). The owner tried it on 2 December: AUTO TIDE playing, both patterns empty, HOLD and arp off: silent |
| The CLEAR dialog under HOLD ALL left the latched chord sounding | On the unit since 1 December, waiting for the owner's test: 1.4.0-b1, PR 184 |
| Other ways a note could stay on, found by reading the code, not reproduced: an engine change while TIDE's chord sounds (its queued notes); STEP PREVIEW (off by default) stopped on an external clock; a switch to ARP SEQ, or a TAKE undo that does it, during a tied note; LAYER part 2's latch count (`arp_phys`); a loop cut down to ties only; a part 2 note-off while a late core 1 job renders | Parked (owner, 7 December: the box integration first): reproduce each in a host test first, then fix what is real (guessed at 8 to 20 B each where there is a guess). The details are in the workspace notes |
| Sound glide from the owner's Blipbrain box (6 December): a CC (119 proposed, free in the default map) arms the next program change to glide into the new sound over N 16ths instead of a hard load that stops the notes; reuse TRAVEL's sound crossing (same engine), the engine-change fade otherwise | **Next (owner, 7 December: the focus).** Agreed in principle with the box's session; needs flash room first (a few hundred bytes against 132). Note: in LAYER (every factory multi) a program change loads a multi, not a sound |
| Flash room: 132 bytes left in the image after B19 | Note: the fixes above share it |

## B18: a reasonable 303 (27 November)

| What | State |
|---|---|
| WAVE ACID and ACSQ as a TB-303: the 303's diode ladder (full bass at high RES, 5 kHz top), its accent (sharp at low RES, a swell that stacks at high RES, +7 dB), ENV MOD that lowers the resting cutoff, the 303 square; an ACID category with six 303s (#5, #6, #27, new #172 DIRTY 303, #173 TALK 303, #174 DEEP 303); M09 to M11 retuned (owner, 27 November: the acid sounded thin and sharp) | Released in 1.3.0 (30 November). First on the unit as 1.3.0-b1 (jam11 `a7ec17cb`), flashed 27 November; the backup tool counts 178 slots since PR 178. Measured within 1.4 to 2.6 dB of Open303's harmonics, as loud as 1.2.0 |
| The owner hears the 303s on the unit (M09, M10, M11 and the six ACID sounds) | Done: the owner tested it and said "all is good" (30 November) |
| ACID's filter cost on the unit: the host model counts it at 135 a sample (the 24 dB filter 123); read the unit's counter on M10 TWO 303 (K9) | Dropped (owner, 7 December: "don't need measuring, you can drop the open items, focus is integration with the box"). Was open: the measuring build (DUELL_MEASURE) does not fit any more: 624 B over the slot, and with USB audio off still 48 B short of the 8192 B pool headroom (27 November, one try each, nothing flashed). Needs flash room found first (the row below) |
| Flash room: 224 bytes left in the image after b18 (581340 of 581564) | Replaced by the B19 row |

## B13: done (13 to 15 November)

Housekeeping and bug hunting, plus the owner's CHORDS idea, a sound review against his own sample libraries, and the acid. State: Released in 1.0.0-b13 (PRs 104 to 119); on the unit since 15 November, and in the stable 1.0.0 with the fixes of PRs 129 to 137 (multis on one step grid, no screen blink, MORPH TO keeps its ducking, VOICE 2/2's "54ms", the ACID filter pictures).

- **CHORDS answer** (PR 105): live assist's ANSWER gets a fifth choice, the other part holds each bar's chord of your take as a pad; ROLL or SWELL plays them as short genre stabs.
- **Footer REC dot** (PR 104, the owner's pick): while recording, the REC mark is the red dot only, so the patch name fits and stops scrolling.
- **Two live-assist fixes** from the bug hunt (PRs 107, 108): a 2- or 4-bar answer stays in step with the take; loading a multi with REC armed starts the pass again on the new music.
- **Output +8 dB at the jacks** (PR 115; owner: "very quiet"): after the limiter, so the balance of the multis is the same; factory multis median -18.8 LUFS (were -26.8), true peak at most -1.0 dBFS. Not checked on the unit: that the analog stage stays clean at the new level.
- **The ACID engine** (PR 116): RES goes to the edge of self-oscillation, a harder open SAT, the 303's accent decay; on ACID / ACSQ the ENGINE page has WAVE, MULTI CUTOFF and DECAY, so a squelch or scream can be set by hand.
- **Real 303 voices** (PR 117): SAW 303 (#5), SQUARE 303 (#6) and SCREAM 303 (#27) on the 303's documented ranges; M09, M10 and M11 rebuilt around them.
- **Sounds tuned against the owner's samples** (PRs 110 to 112): 57 sounds and 15 multis (width, a front on leads, darker basses, kick room, levels); the full run took four changes back.
- **Factory drums removed and 23 slots replaced by human-made patches** (PRs 113, 118): the 12 drum slots hold tonal sounds at the same numbers, and 11 weak sounds became Felucca engine presets and two imported FM voices. Credits: Felucca, Clipper (GPL-3.0), Aquanode DX7 banks (CC0), YM2612-Dexed-Presets (MIT).
- **Five genre multis** (PR 119): M05 HSE CHICAGO, M06 ELEC CRISP (IDM), M20 DUB ROOTS, M22 ELEC OUTRUN (synthwave), M26 AMB JUNGLE (atmospheric DnB).
- **Housekeeping and docs:** this page and the known issues refreshed (PRs 103, 106); worktrees and merged branches cleaned with backup refs.

Open from b13: nothing. The ACID filter drawings and the item 156 VOICE 2/2 cell ("54 ms") were fixed in 1.0.0.

## B12: done (13 November)

What the owner got in b12, all merged into jam11; it ran on the unit as rc17-test (PR 95 and PR 102 came after that build and change nothing on the unit). State: Done.

- **A TIDE home page.** HOME's round is MORPH, then AUTO TIDE, then TIDE SETTINGS; HOME still opens MORPH. AUTO TIDE shows the loop's bars beside each part's steps and, after a take, the answer on knob 1's line in the answering part's colour (PR 96, after the live lines of PR 90; the MORPH scene comes from another page, PR 100).
- **The splash "sea".** The power-on splash is the sea at a third of the earlier speed (the owner's pick of 13 November; PR 97).
- **EMPTY, multi M27.** A blank-slate template multi for live playing; the multis list is 27 long and K1 wraps (PR 98).
- **Every factory sound is editable.** The patch list has 175 slots and the store holds 150 records, so a factory sound can be changed and saved like your own; backups and the web editor follow (PR 99).
- **AUTO TIDE is the water page.** Each part's steps stand in the sea, as high as its tide, with a gentle swell behind them; knob 1's glide line, MODE, TIME and WAIT stay (PR 101, the owner's pick).
- **Names.** Packages, backups and saves are called `tide-...`, and the version reads 1.0.0-b12 (PR 94).
- **GitHub.** A short README, then the "How it works" guide with a block per function (PRs 92 and 95); every README, site and social picture is shot again from the current build with music playing (PR 95).
- **CI.** A pull request runs the build and the fit check; the full test suite runs once per package, on a manual run (PR 91).

## B11: done (12 to 14 November)

The owner's two tracks from the roadmap review of 12 November (room on the unit, test and tool debt), plus quality checks, housekeeping, a design pass, the web restyle and the DUELL 1.2 crackle fixes. State: Done, all merged into jam11 (all ran on the unit in rc17-test). What stays open is Later 36 to 38.

- **Room on the unit.** Flash was 1,528 B free at the start of b11. Found: the 26 factory multis stored smaller (LZSS against a shared dictionary, -4,416 B, PR 67); the FM6 exp2 table at 513 entries (-2,052 B, PR 68, with the `fm6exp2` group and the third-octave tool of PR 69); one value size on card rows (-1,584 B: the 31 px number tables dropped, PR 87). The room report said SP5 (Later 18), HANDSKIP (Later 9), MOVECOST (Later 10) and GUARDS are not switched off: they have been ON by default since the rc3.1 package (`tools/build.py` and `tools/size_fns.py` default to `"1"`), so there is no saving left to win there; the 13 November unit sweep confirmed them (no worse; Later 22). Measured costs: SP5 -1,756 B, HANDSKIP -36 B, MOVECOST +228 B, GUARDS +80 B.
- **Test and tool debt.** Done: Later 28 (a stale comment, PR 61), Later 30 (the store's cross-version fixture, PR 59), Later 33 (`budget` and `deadline` build the shipped MOVECOST=1 configuration, PR 57), the `benchsim` M17 finding, the live assist groups (`take`, `answer`, `guards`) now run in CI (PR 62), and the test tooling (PRs 63 to 65: every host group runs by default or says why not; `--changed` leaves out the slow tier; the WSL mirror's file mode). The one open point is the design for per-module host objects (the first open point under Tooling).
- **Levels.** Eight factory sounds that read 6 to 9 LU louder than their role when chorded are 1.5 to 2.5 LU lower, within the quiet-body rule (PLATE CHOIR's level comes down through its reverb send); M21 with a chord held is 4.7 LU quieter (PR 75).
- **SWELL and RIPPLE** (the sequence tools C4 and D4, formerly RANDOM and COOK): PR 74, with the quick layer redrawing when one lands (PR 77).
- **One standard note strip** (owner's pick B): the footer, AUTO TIDE, MULTIS and PATTERNS draw a part's steps the same way, a note's height its pitch, never shorter than AUTO TIDE's 6 px note (PRs 79 and 80); no vertical lines on an in-place redraw (PR 78).
- **Design pass:** the MORPH page (soft wave ends, ridges leaning to the target; PR 81), the mixer's mute chips and LOW / MID / HIGH meter (PR 88), AUTO TIDE's lanes, each part's live line and the ARC as a progress line (PR 90), QUICK ARP steps and the tide line under the quick layers (PR 85), one value size on card rows (PR 87), and the night-sea update screen (the screen the unit shows while it is updated, PR 89: drawing only). The power-on splash "sea" was built in b12 (PR 97, above).
- **Web restyle:** the emulator, landing page, installer, cheat sheet and backup page wear TIDE's own palette; no pink (PR 86).
- **DUELL 1.2 crackle fixes** (from the research in the workspace notes, items 1 to 3): the cost items that place the second core's deadline are worked out by the main loop, not the audio interrupt (PR 82); the second core pauses between looks (PR 83); an in-buffer guard fades the oldest released tails when a half is projected over 96 % (PR 84). Item 4 (`VS_MAX` 2 to 1) needs the owner's ear and is not done (Later 34); items 5 to 8 are not needed now.
- **Quality and housekeeping.** One review pass per pull request; the workspace and the GitHub branches cleaned (47 worktrees removed, 255 items moved aside, merged branches deleted with backup refs); this page refreshed.

## On the unit

The unit runs 1.4.0-b1 (see Now). Everything built since b7 (b7, b8, b9, b10 rc2 to rc6.8) is in the [CHANGELOG-TIDE](../CHANGELOG-TIDE.md); the old per-beta tables of this page, every row word for word, are kept in [history/ROADMAP_built_b7-b10.md](history/ROADMAP_built_b7-b10.md). What was only partly done, open, or left to the ear stays here:

| What | State |
|---|---|
| A shorter TIDE SETTINGS page: nine rows, TURNS / ARP / PITCH / VARY / WASH / POLY / SYNC rows gone, MODE a row, ROLL TYPE no longer switches the rhythm off ([MR8](audits/2026-11-09/musical-review/TASKS.md#mr8)) | Built. One mark not met: ARC under ROLL SMART is only 0.67 to 0.82 like MUSIC (not 0.95), because ROLL TYPE's own pattern roll differs; that is what ROLL TYPE is for |
| JOURNEY's crossing dip lasts a few bars, not most of every trip ([X1](audits/2026-11-09/tide-morph/TASKS.md#x1)) | Partly: the dip is short (2 bars closing, 1 closed, 2 opening); the brightness mark is not met (brightness x0.48 to x0.70 against x0.8), the blend between the two sounds itself is dull mid-trip. M16's switch bar is louder than the median (a note attack, listen on the unit) |
| JOURNEY keeps the multi's level ([MR5](audits/2026-11-09/musical-review/TASKS.md#mr5)) | Partly: level kept on M05, M06, M16 (22 bars over 3 LU) and M08 (3 dB under its own sounds); the colour is not done (see Later) |
| An arc you can hear: ARC on the 8-bar grid, the first arc after PLAY drops, a different arc each session, a breakdown that thins ([MR4](audits/2026-11-09/musical-review/TASKS.md#mr4)) | Partly: grid, drops and level done; the breakdown thins by voices (two of four) and level, not by onsets (M02 0.92 of the rise's hits, the mark was 0.65). Fewer onsets would mean dropping non-beat anchors, a decision for you (below) |
| Call and answer in place of TURNS: the two parts take turns bar by bar in WANDER and JOURNEY | Built; by voices 14 of 16 multis alternate, by hits 6 of 16 |
| VOIC keeps an out-of-scale chord tone with OFF-SCALE PLAY (the VOIC part of [FR13](audits/2026-11-09/firmware-review/TASKS.md#fr13)) | Built; the tap-tempo part of FR13 is not (see Later) |
| The ACID and ACSQ waves on the ANALOG engine play accents like a TB-303: a short sweep (about 200 ms), a level punch of about +9 dB, accents in a row stacking higher, and a soft RC slide (90 % in 53 ms, 99 % in 106 ms); checked against Open303 | Built, to set by ear on the unit |
| `benchsim`: M17 DUNE HORN does not render the same forward and backward (its HORN SWELL sub); a test-side finding, the sound is right | Done in b11: fixed in jam11 by `54f0516` (b9 CI round 3c: the bench reset gives a drone multi's TIDE rows back, so M17 repeats) |

The owner's answers to the musical review (9 November) are built in: the default for each of the nine questions, with the first start staying M02 DUB CHORD and FINAL REEL's brass pad keeping its octave.

## Tooling: faster work (owner, 11 November)

Built or being built in b9: **the sound lab** (`felucca-base/tools/soundlab/`: render, measure, sweep, rules, the sound atlas and `genres.json`; it replaces about 80 one-off scripts). Next, in order:

1. **Fast test runner:** run groups in parallel (as many as memory allows), and a `--changed` mode that runs only the groups a change can affect (a map of which source files each group compiles; today every group compiles the whole firmware from scratch). CI shards run on after a failure and list every failure in one summary. Target: the full local run under 20 minutes, a typical change checked in about 5.
2. **Re-pin helper:** given a cause commit, find the changed reference results, prove each by putting the cause back, and re-pin with the cause written in (today: slow manual work per failure).
3. **Merge helper:** merge a list of branches, regenerate the generated files (level table, factory records, reference renders) instead of hand-resolving them, then run only the affected groups.
4. **The emulator in testing:** drive the web emulator (the `emu` CI build) with scripted sessions (key presses, knob turns, page changes) to check screens and behaviour as the player meets them, with pictures for the "look first" rule, and audio captured for the sound lab.
5. **A spec template per job type** (sound, firmware, docs) with the standard checks built in.

Status of 1 to 3 (b10): built and measured (`jam/check.sh -j N | --changed`, `jam/repin.sh`, `jam/merge_branches.sh`; [jam/README.md](../jam/README.md)). Full run on WSL: 51 min serial, 26 min at `-j 2`, 8 min with a warm cache; CI shards 2.5 to 13 min. Two things stay open:
- **`--changed` cannot get under 5 minutes for a firmware edit** (16.5 min at `-j 3`: a change in `fx.c` selects 177 of 192 groups). Every group compiles the whole firmware as one unit (`tests/hostsim.c` includes every source), so any firmware file is an input of nearly every program. The fix is per-module host objects: compile each firmware file once to an object, link the groups against the objects, and let the group map name objects instead of one translation unit.
- **The merge helper's factory / drone record regeneration has not run on a real conflict.** The rc2 replay and a `golden.txt` conflict were exercised; `fork/b10-fw` (M01 / M02 records) and `fork/b10-new-multis` (M19 to M24) touch different record files and merge without a bin conflict, so the `factory_multis.py build` / `drone_pack.py` path still waits for the first conflicting pair.

## Later, in order

Numbers are kept as they were (code comments, the CHANGELOG and the audits cite them: "Later 22"), so the list has gaps. The finished rows (Later 1 to 3, 5, 6 "TRAVEL keeps the multi's colour", 11, 13 to 17, 19, 23, 25, and 27, 28, 30 and 33 in b11; 22, 34 and 35 are rejected, struck below; 36 to 38 are new) are in [history/ROADMAP_built_b7-b10.md](history/ROADMAP_built_b7-b10.md) under "Done in b10".

4. RAM headroom: the b7 build had only about 8 B above the build's 4,096 B rule at the start of the night (4,104 B free); a change that adds RAM will fail the build. Re-measure the merged image.
6. TIDE range overshoot and the tideroles allowances: decided per case in b10 round 2 (`fork/b10-tide2`). The overshoots (M01 +4, M04 +2, M07 +5, M08 +3) were a TIDE bug: on an ARP SEQ chord part, a VOIC octave on the step and PEAK's open voicing of the arp chord added up past the lane (seq_voicelead.c sqm_varp, fixed). M15's -2 was the test reading 8 bars of a 16-bar loop (fixed). Left, musical, reasons in `AL[]` of `tests/tide_roles_test.c`: the stab anchors of M01, M02, M21 (bar 4 of 4 is CALL AND ANSWER's variation bar) and M16's AIR onset (one bell moved half a note). Done when tide2 is merged.
7. ~~Two multis for the missing roles, a sparse figure with a texture and a keys house stab ([MR9](audits/2026-11-09/musical-review/TASKS.md#mr9))~~ b10 round 4 (`fork/b10-mr9`): M03 DUB MINIMAL (a blip figure into the echo over tape hiss, STYLE MINIMAL) and M07 HSE KEYS (parallel minor-seventh keys stabs over a held organ, STYLE DEEP), 26 multis, +764 B. Left: the roles rows T8 to T10 (the new reel and its `tideroles` levels).
8. ~~Core 1's stack peak with a TRAVEL crossing and WASH on.~~ Done (B14 core2, 17 November): 2,608 B of the 3,328 B stack (3 KB user + 256 B supervisor) after M07 TRAVEL 32 with WASH MID, K4 on; it reached that on M22 with K4 off, so it is part 2's voices, not the reverb. Recorded in docs/TWOCORE_STAGE1.md 9.7.
9. ~~Hand-moved morph saving: a hand or MIDI fader move blended every other block like a GLIDE (about 70 us a block saved). Finding 12, D44.~~ Built behind a switch in b10 round 4 (`fw4`): `FELUCCA_HANDSKIP=1 python tools/build.py` (`morph.c`) gives a hand- or MIDI-moved fader a blend every other block (host: 50 blends in 100 blocks of a stepping fader, 100 off; the fader jump still blends at once; host group `handskip` builds both). **ON by default since the rc3.1 package** (`FELUCCA_HANDSKIP=0` turns it off; measured in b11: 36 B smaller). Still to do: the 0.73 ms trail listened to on the unit. **Unit sweep, 13 November (b11): confirmed, no worse** (a test build of jam11 `00ca7f6` with USB audio off; the bisect build with all four switches off failed the same marks, see Later 22).
10. ~~Transition costs only while moving: the engine cross-fade, valley and wash charged only while a transition runs, so more notes play at rest.~~ Built behind a switch in b10 round 5 (`fw5`): `FELUCCA_MOVECOST=1 python tools/build.py` (`core.h`, `budget.c` `BD_AT_REST`): the cross-fade, valley and wash are charged only while the part's fader moves or a GLIDE runs (`bd_mv`, the FM6 bridge's rule). Host (`movecost`): M02 part 1 with WASH MID, tide 60 -> 0 and misc 103 -> 43 cost units at rest. **ON by default since the rc3.1 package** (`FELUCCA_MOVECOST=0` turns it off; measured in b11: +228 B). A jump over 12 fader steps is not a move in `bd_mv` (**fixed in round 6**: `bd_where` also charges a jump, a fader parked inside the arc or between its ends, and the wash's meter; [BUDGET_HONEST](BUDGET_HONEST.md)). Turning it on re-pins `budget` (item 142 reference, A01) and `deadline` (the TIDE scene) through `jam/repin.sh`. **Unit sweep, 13 November (b11): confirmed, no worse** (a test build of jam11 `00ca7f6` with USB audio off; the bisect build with all four switches off failed the same marks, see Later 22).
12. Free 276 B of RAM: the SEQ MORPH history UNDO no longer reads ([R1](audits/2026-11-09/tide-morph/TASKS.md#r1)). When a feature needs RAM.
18. Event-rate code built for size (1.78 KB; [SP5](audits/2026-11-09/space/TASKS.md)); needs the FM-1 CPU sweep. **Built behind a switch in b10 round 3:** `FELUCCA_SIZE_EVENT=1 python tools/build.py` builds the 203 "event rate" functions of `tools/ram_allow.py` for size (`tools/size_fns.py`) and the 43 helpers the size build stops inlining are allow-listed; image 579,444 B against 580,992 B (-1,548 B), hot-code check ok. **ON by default since the rc3.1 package** (`FELUCCA_SIZE_EVENT=0` turns it off; the unit already runs it: measured in b11, -1,756 B, so its room is already taken). The unit sweep (chord-heavy and arp-heavy scenes, the GLIDE sweep over every factory multi) ran on 13 November. **Unit sweep, 13 November (b11): confirmed, no worse** (a test build of jam11 `00ca7f6` with USB audio off; the bisect build with all four switches off failed the same marks, see Later 22).
20. Give notes back more finely (per multi, or a smaller step than 76): at the first step, NOTES limit 76 (18 notes over the 16 multis), the unit's sweep missed no block but cut one voice on M14 EERIE SIGNAL, busiest block 90 % (b5 83 %); M08 TINE DUB 89 %. Each try kept only if the sweep stays clean.
21. ~~Send only the screen rows that changed, so the wave page reaches ~16 pictures a second instead of ~11 (the SPI link costs ~44 ms a full wave redraw).~~ Already built: `ui_scope.c` `wl_rows` (`WL_ROWS_DIFF`), **ON by default since the rc3.1 package** (`DUELL_WAVE_ROWS=0` turns it off; +188 B, measured in b11). The ~44 ms and ~11 were from before b6, at 12 MHz; b6 raised the link to 20 MHz (a full wave picture 26 ms) and gave the page its own 60 ms picture clock (`ui_graph.c` `MV_MS`). Measured in B14 (native emulator `web/emu/emu_run.c`, 4 multis playing): 16.8 pictures a second; the changed rows take 11 to 19 ms of the link a picture, well inside the 60 ms. Left: the unit's own picture rate was never read (the console has no picture count); read it on the next unit sweep that has a spare build.
22. ~~Before `1.0.0`: 0 missed blocks over the 16-multi GLIDE sweep and the honest CPU budget.~~ Rejected (owner, 13 November), see Decided against.
24. ~~SAVE after TRAVEL: SAVE shows a short message when the sound you loaded and the one TRAVEL moved to differ (owner, 10 November: the default).~~ Already built in 1.0.0-b8: the SAVE dialog says "SAVES THE LOADED SOUND / KEEP FIRST = AS HEARD" above its question (`tide_ui.c` `tide_save_note`; host test `tide_keep_test.c` `t_savenote`; TIDE guide, KEEP). Checked in the B14 emulator after a real TRAVEL.
26. TRAVEL level: b10 tide2 + tide3 (`fork/b10-tide3`): the destination plays at the part's level as the multi plays it (`firmware/src/jrny_mu.h`), and a destination it cannot reach is not picked. 22 of 24 multis inside -24.1 .. -18.1 LUFS (M19 -30.1 -> -21.8, M17 -24.3 -> -19.6). Left: M24 -17.7 (BRAZEN, ATK 43, reads quiet in the J1 table's 56 ms stab gate and plays louder in M24's full 16ths; next step: J1 measured with the part's own gate), M05 -24.2 (0.1 under: a pad to keys swap, two patterns, no match).
29. Two low cuts from before the "low end welcome" rule were kept "for another reason" and never decided: the C3 pitch-walk floor and the pad lows in M04, M12 and M16 (B9-LOWEND rows 9 and 14). Check them with the sound lab and open them unless the reason holds.
31. USB AUDIO OFF: the web editor's mock unit (`web/editor/mockunit.js`) has no USB AUDIO item, and a Mac host seeing the MIDI-only device was never tried (Windows is proven by every flash since b9). Checked again in B14 (16 November): both still open; the firmware side is done (OFF is the default, MENU > SYSTEM > USB AUDIO).
32. The Attack Magazine research left about 25 relevant articles listed but unread, and the Deconstructed house / nu-disco ones (listed in the b9 research index, "unread but relevant"): read them before the next sound round.
34. ~~The clicks, before `1.0.0`.~~ Rejected (owner, 13 November), see Decided against.
35. ~~Save while playing (erase-suspend).~~ Rejected (owner, 13 November), see Decided against.
36. Half-rate effects: run a dark effect (a dub echo or reverb return, a drone bed) at 22 kHz, roughly halving its cost at the expense of the top octave (Ravel's RATE HALF). Not checked first: whether TIDE's effects already run at a lower rate. Small to medium in flash; saves CPU, which the clicks need (Later 22).
37. ~~USB audio 48 kHz off.~~ Done (B14 core2, owner 16 November): `tools/build.py` builds `FELUCCA_UAC_48K=0` by default, +4,404 B of flash; the USB audio input offers 44.1 kHz only. `FELUCCA_UAC_48K=1` gives 48 kHz back.
38. M-VAVE's V16 start-up code (unverified): one source (PERF-1 0.17.0) says it makes the whole FM-1 about 12 % slower. Has V16 ever been on the owner's unit? A check (and a way back to V15's start-up code) only if it has.
39. K4's NOTES raise (B14 core2): `budget.c` charges core 0 only the longer half of the bus stage while core 1 runs the reverb (3/4 of the shorter half saved, less 8 for the hand-over; the diff is with the B14 manager). Measured on the unit: part 2 gets one more note on M07 and M19, and it costs no extra misses (M07 98 with it, 138 without; M19 46 / 49). Merged after lane skips2's honest FM6 cost, by the B14 manager.
40. CPU margin (parked B15, not needed for 0 skips): FM6 + voice filter speed-up (b15/fm6), the chorus at a control rate (b15/fx-chorus: not bit for bit, needs a repin), CPU-aware TRAVEL pick (b15/travel), pre-stage spreading, TIMER5 at 5 kHz. Reports in the workspace work/b15/cpu/.
- **Firmware objects for the host tests: parked** (replaces the stage 1 line above). A first cut works: `jam/hostobj.py` on `fork/b11-hostobj` (WIP, no PR) builds a firmware object from the `hostsim.c` unit in about 8 s and two groups (`swing`, `tune`) link against it and pass, each building in 0.1 s instead of about 6 s. It does not pay enough: the 134 group-and-test compile lines that use a unit with nothing added after it span **47 object sets** (unit, defines before the include, compile flags), 102 of them on the 10k-line `ui_test.c` harness; the top 5 sets would take about 150 s off a 517 s `fx.c` check, all 47 about 300 s, for 3 to 4 hours of work plus a session and the per-set cache rules. Numbers and the unfinished list: HOSTOBJ_STAGE1_STATUS.md (kept in the workspace notes). For a quick check use `--slow-s 20` instead (see `jam/README.md`).
- **Firmware objects for the host tests** (stage 1 of the HOSTOBJ design note, kept in the workspace notes): compile the firmware once per flag set to an object (statics exported by a build-time transform and a generated declarations header, no firmware file edited), link every group against it. Model: a firmware edit's `--changed` about 4 min to about 2 min (with the slow tier left out); M effort (about 4 tools sessions). Per-module objects (stage 2) not worth it. Needs the measurement below first: the model overestimated stage 0 (see `jam/README.md`, slow tier).
- **Fixed (developer tooling):** `jam/wslmirror.sh` sets `core.fileMode false` in the mirror's repository on every run (also on a mirror made earlier): rsync from `/mnt/c` gave every file mode 755 against the index's 644, so `git diff BASE` listed every file and `--changed` selected every group in every lane's mirror.

## Released

| Version | Date | What you got |
|---|---|---|
| **1.0.0 (stable)** | 16 November | The first stable TIDE: 1.0.0-b13 plus the fixes found while playing it. Every factory multi steps on one grid so changes roll in without menu diving, no screen blink on quick menus, buttons, dialogs or the count-in, MORPH TO keeps its ducking after a save, small screen fixes ([release](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.0.0)) |
| 1.0.0-b13 | 15 November | 8 dB louder at the jacks, three 303 voices with a filter that squelches and screams, 23 sounds from human-made patches (the factory drums are gone), live assist's CHORDS answer, five new genre multis (classic house, IDM, dub roots, synthwave, atmospheric drum and bass), the REC dot; it carries b10 to b12, which were never released on their own ([release](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.0.0-b13)) |
| 1.0.0-b9 | 11 November | All 18 factory multis re-voiced, genre knobs on HOME page 1 (KNOBS row), AUTO TIDE with EVOLVE and TRAVEL, USB audio off by default, a smaller USB resampler; it carries b7 and b8 ([release](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.0.0-b9)) |
| 1.0.0-b6 | 9 November | b5's MORPH wave picture and PART 1 / PART 2 / BOTH, then the WAVE LAB stack with depth at an even pace, two drone scenes with sequences (M17, M18), AMOUNT kept on factory loads, JOURNEY close in level, notes in your register, FM6 End B levels, a 20 MHz screen link, 4.8 KB of flash back ([release](https://github.com/pssdrnk-cmyk/DUELL-TIDE/releases/tag/tide-1.0.0-b6)) |
| 1.0.0-b4 | 8 November | No notes cut when the CPU runs hot (ease ladder), less CPU while a part is silent, STYLE DRONE, screen cleanups |
| 1.0.0-b3 | 8 November | CPU and missed-block readout, patch list order, live recording into ARP SEQ, HOME without the MODE page |
| 1.0.0-b2 | 8 November | Second beta |
| 1.0.0-b1 | 5 November | First beta |

1.0.0-b5 was not released separately: its changes are in 1.0.0-b6. On the unit before the b6 tag (9 November, test-mode build, MORPH on screen): no missed audio blocks and no voices cut over the 16 multis, busiest block 85 % (b5: 83 %); the drones 87 % and 67 %.

Stable: `1.0.0` (tag `tide-1.0.0`, branch `stable`, jam11 `5a6d223c`), validated on the owner's unit on 16 November. It replaces `stable-2026-11-03` (that tag keeps the old build).

**Quick reference:** [TIDE settings at a glance](TIDE_QUICK_TABLE.md).

## How we work

- **Betas carry what is ready.** Several audio changes may ship in one beta (owner, 8 November: delivery first); each one is still measured on the unit before it ships.
- **Measure before and after.** An audio-path change is measured on the unit before and after, with the same script, against a pass mark written down first.
- **Builder and four reviewers.** Each change is built by one agent on its own branch, then read by separate reviewers: correctness, quality and cohesion, tests, docs. The coordinator decides the fixes; a verification review checks them.
- **Pull requests.** Every change goes to GitHub as a pull request against `jam11`; GitHub runs the full host suite on it. Locally only the device build (size, hot-code check) and `check_docs.py`. Builders work in parallel; merges go one at a time, with the owner's OK.
- **Never flash red.** A tagged beta is never flashed while the full suite is red. The tag comes before the build; the flashed commit is merged and pushed the same day.
- **Plain DUELL is no longer kept identical** (owner, 8 November: no upstream merging). Shared code may change when that is simpler or smaller; there is no plain build any more (retired in b10). The `partindep` pins are never regenerated.
- **Formats and user data are kept** (patches, patterns, multis, settings, KEEP / UNDO) unless the owner decides otherwise.
- **No new pages.** TIDE options are rows on TIDE SETTINGS with good defaults; restyles keep every fader bar, note and shown value.
- **Technical choices are the coordinator's**, with audio quality first, then risk and effort. The owner decides what is heard, seen and touched.
- **A new store keeps its sector tails erased.** Any new object in `0xE0000..0xFBFFF` leaves the last 256 bytes of each sector erased: the update loader treats a sector tail that passes its record check as a leftover update and erases the sector. This applies to U4 (24 multis) and to the reserved `0xEA000..0xFBFFF`.
- **Anything unfinished gets a row here at once.**
- **Pushes and releases need the owner's OK.**
- **Look first:** a visible change is shown to the owner on the unit (or emulator) and approved before tests and paperwork.
- **The low end is welcome** (owner, 11 November): bass and sub may be in any multi or sound. The one rule: the FM-1 does not take over the drums (no kick-like thump on every beat, no drum-kit role). Nothing else limits the low end: no thresholds under 120 Hz, no caps, no registers kept free. The "leave the low end free" marks of the 9 November musical review ([audits](audits/2026-11-09/musical-review/REPORT.md)) were a suggestion for a few edge cases, never a rule.

## Planned, not yet scheduled

**Live performance assist** (owner, 12 November: "recording and overwriting, or add complementary logic to the voice not being played ... store a melody and it'll add a complementary bass in the same key, or a question answer logic, dubbing it on the other voice"). In design: one coherent system for a DAWless live player, phased by value and cost (flash / pool room comes from the b10 screen overhaul):
- Capture what you play, loop it, overdub / replace, undo (builds on keys recording into ARP SEQ and REC ADD / REPLACE, and the live-record audit's open items).
- The part you aren't playing responds: a complementary bass in the same key from a stored melody, question / answer (extending b7's call and answer), dub-style doubling or answering on the other voice.
- Design study first (the coordinator's `PERF_ASSIST` brief); the owner picks the player-facing choices before it is built.
- **Phase 1 built in b10 round 8** (`fork/b10-perf1`, `firmware/src/tide_take.c`; owner 12 November: BASS LINE the default answer, DOUBLE a third above, no CAPTURE): a REC pass that wrote something is a **take**; the first take on an empty part sets the loop (1, 2 or 4 bars); TIDE SETTINGS `ANSWER` (OFF / BASS LINE / DOUBLE, fresh unit BASS LINE) and `ANSWER ON` (OTHER / OFF) write the answer into the other part when a take closes; OCT- held + a PRESETS turn goes back (left) / forward (right) over the last 2 takes or rolls (`UNDO TAKE n`); the existing ROLL on the answering part writes the answer again with the roll's seed, one undo step (`ROLL n  BASS LINE  A MINOR`); an armed part plays its own notes. Key: SCL, else the take's own guess (`?`). Host groups `take` and `answer`. **Costs:** flash +6.0 KB (the brief said 2.5; the pi32 code is 2 to 3 times the host's size), pool +5.7 KB, `.bss` +0. **Not tried:** the unit (REC on ARP SEQ and ADD / REPLACE are still unproven there); the two-multi renders (the emulator played one multi: peak -17 dBFS, rms -32.5 dBFS with the answer).
- **Phase 2 built in b10 round 9** (`fork/b10-perf2`): REPLY and ECHO as ANSWER choices (the loop doubles, a call is 2 bars at most, ROLL works on them: `ECHO` throws the last note 4 times, 100 / 80 / 60 / 40; `REPLY` moves the call in scale steps and ends on the tonic); the **key per multi**, `KEYS` in `tools/factory_multis.py` read by `gen_duell_multis.py` into `DF_KEY` (one byte a multi, 26 B; **not in the multi record**, which is unchanged: a user multi has no key until SCL says one; keys were read off each multi's patterns, thin beds and drones have none); the **REC state of the tide line** (red, filling with the loop; red dashes in the count-in; knob 1: `TAKE  BAR 3/4`). Flash +1.13 KB on phase 1 (the brief said 1 KB), `.bss` +0.
- **CAPTURE: owner said no** (12 November), not later either.
- ~~**RANDOM and COOK with TIDE's rules** (owner, 12 November: "add to the roadmap to enhance"). Today the sequence tools (SEQ held, white keys C4 / D4) are stock dice: the part's SCL only, blind to the other part, no seed, and only the last COOK can be undone. Give them the answer generators' rules: the multi's key byte when SCL is off, no semitone rubs against the other part, the genre's rhythm feel for RANDOM on an empty part, a seed per press so every press is one undo step (OCT- + PRESETS) and the same seed gives the same result. Needs a size pass first (rc6.8: about 1.5 KB of flash free).~~ **Built in b11 as SWELL (C4) and RIPPLE (D4)** (SEQ held; the answer part's and the take part's presses land at the next loop start; see the 13 November changelog line).

**Owner notes, 19 to 20 November** (from a read of jam11 `1af9208`; nothing tried on the unit yet; the full notes, TIDE_NOTES_2026-11-19, are kept in the workspace notes)
- **N1. Clear one step.** A one-step clear exists: SEQ > STEP page, cursor on the step (knob 1 or PRESETS), tap EDIT: the step and its locks go, "STEP CLEARED" (`ui_input.c` ~1965). Only `web/EDITOR_PROTOCOL.md` mentions it. To do: put it in TIDE_GUIDE and QUICKSTART; give it an undo step (it takes none today); decide whether whole-sequence CLEAR needs both entries (SEQ-held TOOLS > CLEAR and QUICK REC knob 4 open the same dialog). **Done in 1.2.0-b1** (EDIT clears one step, OCT- + PRESETS brings it back; in the guides).
- **N1b. SWELL / RIPPLE / KEEP feel like they do nothing.** SWELL keeps the rhythm and walks the pitches within ±9 semitones of the pattern, so it can sound close to the original; RIPPLE changes 15 to 25 % of the hits, and 2 in 8 of those only touch accent or chance. **Likely bug, confirm on the unit first:** with ANSWER or ANSWER ON = OFF (`tide_take.c` `tk_sw_run`), RIPPLE on the answer's part says "RIPPLE NEXT LOOP" and then does nothing, and SWELL on either part drops the answer. AUTO TIDE's variation (End B, VARY BARS, call and answer, ARC) can also hide an edit. KEEP already says SEQ KEPT / SOUND KEPT / NOTHING TO KEEP (`tide_ui.c` 123, 135); make it easier to see. To do: fix the ANSWER OFF cases, show what changed, name the acting part (TSEL) in the QUICK SEQ header, put KEEP and undo on the QUICK SEQ screen. Add host tests that run the SEQ tools across every ANSWER / ANSWER ON / REC-armed state. **Fixed in 1.2.0-b1** (SWELL / RIPPLE act at once with ANSWER OFF, say how many steps changed; KEEP shown 3 s).
- **N2. "D# BASS LINE?"** The `?` means the key was guessed from the take (no SCL, user multi with no key). To do: say so on screen (e.g. "KEY GUESSED: D#") or point to SCL / saving a key with the multi. **Done in 1.2.0-b1** ("BASS LINE  A MIN GUESSED").
- **N3. Running state on every page.** Play / armed / stopped shows mostly on AUTO TIDE and knob 1's line. To do: one transport / tide indicator in the header or footer of every page. **Done in 1.2.0-b1** (square / triangle / waves before the tempo on every page).
- **N4. "EGM ECHO DELAY MIX 0" on MORPH.** The source string is "ECHO: DELAY MIX 0" (`ui_draw.c` 2428); the "EGM" in front comes from somewhere else on that line. To do: find it on the emulator and reword, e.g. "ECHO SILENT: DELAY MIX 0". **Dropped (owner, 7 December: "don't need measuring, you can drop the open items, focus is integration with the box").** It was not reproduced on the emulator; the wording is kept.
- **N5. Back to the original.** OCT- + K1 (original sound and pattern), OCT- + K2 to K4 on MORPH, OCT- + PRESETS (2 takes), reloading the multi (End A). A new End B roll has no undo. To do: check these on the unit, make "back to the original" easier to find, give End B rolls an undo. **Done in 1.2.0-b1** (OCT- + K1 brings back the multi's own End B, OCT- + K2-K4 the multi's values, UNDO ROLL B; the "OCT- + K1: ORIGINAL" hint).
- **N6. Code-quality cleanup** (static review): move version history out of comments into the CHANGELOG; split `ui_draw.c` `draw_columns` (~530 lines) and `ui_input.c` `ui_input` (~400) first (joins the "Split the largest source files" row); replace `.c`-in-`.c` includes, hook macros that `return` (`TIDE_TL_DO`) and enum-injecting macros (`TIDE_TL_KEEP`) with explicit hook functions. Behaviour-neutral, the image byte for byte the same where possible. **Done for 1.2.0-b2** (PRs 165, 166, 168, 169: flash 860 -> 2,860 B free, behaviour unchanged).
- **N7. Pages remember where you were; TIDE SETTINGS explains itself** (owner, 22 November): HOME brings back the HOME page you were last on, SAVE the SAVE page (and list place) you used last; TIDE SETTINGS shows fewer rows with one or two lines under them about the picked row, as the SAVE pages make room for their hint. **Done for 1.2.0-b2** (PR 170: HOME OPENS has a new default, LAST; from SEQ, SAVE still opens PATTERNS).
- **N8. The hint "OCT- + K1: ORIGINAL" is unclear** (owner, 22 November): on MORPH, knob 1's line shows it next to the fader value and he does not understand it. To do: clearer wording, e.g. "OCT- + K1: BACK TO ORIGINAL", checked on the emulator for width (`ui_draw.c` `K1_HOME_HINT`); owner picks the words. Dropped (owner, 7 December: "don't need measuring, you can drop the open items, focus is integration with the box").

Name: TIDE (owner, 12 November: drop DUELL; the attribution line stays)

**Full design overhaul: TIDE as its own instrument** (owner, 12 November: a standalone topic, in this order; each part is proposed with close-ups and approved by the owner before it's built; the credits to DUELL (OSCILL/R) and Felucca (Hügelton Instruments) stay everywhere, and the DUELL logo and artwork, which are not under the GPL, go).
1. **Identity foundation:** the TIDE name and wordmark (from the unit's splash), the palette, type rules (Barlow), the tone of the copy, one standard credit line, and an asset folder the other parts use.
2. **GitHub:** the description, topics, a social preview image, a README rewrite (hero picture / GIF, what TIDE is in three lines, a 30-second start, install link, credits), a release-notes template and release names, issue / PR templates, and the default branch `jam11` → `tide`.
3. **Website (GitHub Pages):** the landing page, installer and emulator pages ("DUELL with TIDE" headers, the DUELL-style title and buttons, the emulator's frame).
4. **Packages and names** (b12: done except the update screen's text, which came with b11's new update screen): firmware file names (`duell-tide-beta-…` → `tide-…`), the version string ("DUELL 1.1" in the emulator header → the TIDE version), the update screen's text, backup file names, the web editor's title.
5. **On the unit:** the flash screen in the TIDE look (owner, 12 November: the screen the unit shows while it is updated, with the wordmark and the water line filling as the progress bar; first check which part of it our firmware draws and which the stock updater does), a TIDE performance home page built around time (tide, ARC phase, bars, live assist's take and answer). The power-on splash is redone here too, as part of the whole TIDE look (owner, 12 November: parked). Its three rounds of waves under the wordmark (A to J) are on the branch `b10-splash-parked` (each behind a build switch `SPLW`; the design report with their pictures, bytes and frame times is kept in the workspace notes, not shipped); the owner liked none of them, so it starts from a fresh brief. The unit keeps today's splash until then.

Done in b11 (parts of 3 and 5): the emulator, landing page, installer, cheat sheet and backup page wear the night sea, no pink (PR 86); the update screen is in the TIDE look (PR 89). Done in b12: the power-on splash sea (PR 97) and the TIDE home page, HOME's round with the water AUTO TIDE page (PRs 96, 101). Still open here: parts 1, 2 and 4 as listed. Rejected (owner, 13 November): TIDE's shape language, the docs pages and demo of part 3, and renaming the repository (see Decided against).

**Screens** (redundancy audit 8 November, all 433 screens rendered)
- TIDE rows SYNC and ROLL renamed so they don't share words with tempo sync and MORPH's ROLL. (The rest of this audit was released in b4.)

**One view for both parts** (owner, 8 November): AUTO TIDE and the MORPH / wave page always show both parts, with the selected part clearly marked (full colour, the other dimmed, plus a cue that works on MONO and GREY). The wave page and AUTO TIDE do it in b5 (see Now).

**RAM room** (b5, Ready): range Z has 9,140 B to the stack guard against the 8,192 B rule (b7 build); a test-mode build keeps the lowered 7,936 B rule. The next change that grows range Z or the pool measures against that.

**MORPH** ([review](audits/2026-11-08/morph/REPORT.md): keep the core and the page, no big rework)
- c3 (b6, Ready): factory loads stop resetting AMOUNT; K4 dim in JRNY (the review of 9 November found AMOUNT still shapes hand rolls and JOURNEY's fallback roll there: the dim comes out with FR11). Branch `fix/b6-morph-c3` `148d84b`, tests pass; rebase onto the reworked MORPH page before b6.
- c2: a hand fader resting in the middle (40-60 %) between ends that differ in a switch stays dulled, FM6 on pure sines: after about 1 s at rest, settle onto the nearer side (about 100 B, audio interrupt; listen on the unit first).

**CPU and audio engine**
- Move the 44 reviewed RAM candidates of `tools/ram_allow.py` (~13.7 KB, ranked in [REVIEW_2026-11-12.md](audits/2026-11-08/flash-hot/REVIEW_2026-11-12.md): the always-on per-sample stages first, by executed bytes) into the hot block / range Z as the room allows, ~~and take `morph_xrest` (92 B) and `vs_block` (168 B) out of the always-on set with a guard that skips them when their state is already at rest~~ (**built in b10 round 7**, `FELUCCA_GUARDS`, ON by default, `FELUCCA_GUARDS=0 python tools/build.py` turns it off if a glitch is reported: `morph_xrest` runs 2 times in 464 calls and `vs_block` 49 in 6,368 over the 24 factory multis and bursts; renders bit-identical with the guard on and off, group `guards`; flash +212 B on, +44 B off when built; measured in b11 on the unit's build: +80 B; RAM +0: .data+.bss 69,536 B as before). After the unit sweep: the gain of a flash line fill is still unmeasured (flash-hot REPORT section 1), so the sweep decides how many to move.
- Effect code from slow flash: [analysis](audits/2026-11-08/flash-hot/REPORT.md) done. Of the 116 functions, 50 run per sample. Plan: first a test-mode probe that times one function from flash and from RAM (no sound change); only if it shows at least 0.5 % of a half, move ~0.9 KB (`dly_wr`, `master_knee`, `acc_sum`, `cho_zrun`, `fx_swing`, `rev_front`, `hall_gains`) and later ~1 KB more, as its own beta measured on the unit. Expected gain 1 to 3 %, not enough alone for `1.0.0`.
- The budget model (`bd_part`, `bd_global`, `bd_slope`, `part_dl`, 2.1 KB) runs from flash at the start of every half: run it only when its inputs change. Larger gain than the above, but it changes behaviour; needs its own design and test.
- K8: the next fader position's blended parameters prepared outside the audio interrupt (main loop or idle core 1) and swapped in by pointer. Large; needs one-writer rules.
- K10: the dearer part (by measured cost) on core 1, not always part 2.
- K11: a TIDE-only 5.8 ms half for background use, costed first (keyboard play keeps 2.9 ms).
- K12: the "prove the CPU cost before flashing" process written into CONTRIBUTING and TESTING.
- ~~Two readers of the arp step ignore a POLY stretch~~ (`ui_draw.c` foot_playhead, `seq_dialogue.c` phrase_peer_attack): checked in b10 (b10/fw-b), no change needed. The footer's playhead already maps the arp step through `TIDE_ARP_IDX` (a stretch included; `f36` pins it equal to `tide_play_idx` over 16 arp steps inside a stretch, with a key held, none held and the arp not started); the dialogue reads the raw `arp_idx` but declines the whole prediction while either part is in a stretch (`tide_poly_on`, `f36` runs `phrase_peer_attack` with each part stretched). `P_SLEN` is 1..`NSTEP`, so `foot_playhead`'s length and `tide_poly_full`'s are the same. `f36` and `tidedialogue` PASS.
- Code nits with no measured effect (finding 35): `DUELL_PROBE_STAGES` defined outside `#if DUELL_TIDE`; `morph_xside` into RAM only if the unit shows its cost; `glide_stop` lags one poll.

**TIDE interface**
- LFO DEPTH destinations shown as "LFO1/2 LVL"; the mod wheel keeps driving MORPH.
- A legend while OCT- is held on the TIDE page (C9, Later).

**Content**
- Roles spec T4 (b6, Ready): branch `fix/b6-roles-t4` (review MERGE, +316 B, audio interrupt untouched); merge it for real into b6, never as a patch of the diff against b5/integ (the branch predates the flash screen). Cleanups then: TIDE_GUIDE.md:153 wording (the floor is min(lowest, C3)), the `t_lane` edge check is met for free in the bass scene, the unused `sqm_note` (seq_morph.c:89) and its comment at :60.
- Roles spec T7: dropped with CELLAR TAPE (replaced by M03 ACID FIELD in b7).
- Roles spec T8 to T10: the new reel of multis, together with the `tideroles` levels (43 of 338 checks red: M04 +3.8, M10 +5.3, M12 -3.1, M15 -7.2, M16 -9.2 dB from the median; finding 25, D46).

**Live recording** ([audit](audits/2026-11-08/liverec/LIVEREC_AUDIT.md))
- Documented limits of the keys-record-into-ARP-SEQ pattern (Released in b3): a 2-step pattern in REPLACE splits a chord across the step boundary, and the key's step is predicted from the POLY stretch before the next arp step runs (it can land one step off at a stretch change). [Brief R2](audits/2026-11-08/liverec/TASKS.md#r2)
- ~~Named `tide.h` hooks for the raw `#if DUELL_TIDE` blocks in `seq.c`; a `seq_len()` helper; one "past half step" helper.~~ Built in b10 round 3 (`fw3`): hooks H20 in `tide.h`, `TIDE_LIVEREC`, `seq_len`, `past_half` / `before_half`; `seq.c` keeps one `#if DUELL_TIDE` (the include of `tide_seq.c`). The TIDE image is byte-identical.
- ~~Dead `SC_MODE` code under TIDE~~: checked on 12 November (b10 round 2): nothing to buy back. The MODE page's draw, graph and knob code is under `#if !DUELL_TIDE`, and `TIDE_MODE_PG` / `TIDE_GRID3` are constant 0 in TIDE, so the compiler folds the rest; the rc2 image has no `graph_mode` and no `CG3` symbol (`mode_knob` stays: TIDE SETTINGS calls it).
- ~~A small per-row kind table for TIDE SETTINGS (replaces the row comparisons in `tide_ui.c`).~~ Built in b10 round 3 (`JL_KIND`, +4 B).

**Hot code check (K6)**
- ~~K6 follow-up (review finding H1): `tools/hot_reach.py` follows function pointers~~: built in b10 (tools-b). An edge for every address-taken function and for every function pointer in a data table a reached function points to (ENGINES -> engine_t -> note_on / desc); 15 engine hooks were allow-listed as event rate.
- ~~K6 follow-up: 135 allow-list reasons in `tools/ram_allow.py` say "mix or effect stage ... not yet reviewed" ...~~ Reviewed in b10 round 5: every reason now says per block / per sample when on / event and either "RAM candidate" (44, ~13694 B) or why it stays in the flash; list in [REVIEW_2026-11-12.md](audits/2026-11-08/flash-hot/REVIEW_2026-11-12.md). Nothing measured on the unit.

**Storage and backups**
- ~~U4, a flash slot behind every multi position (M17..M26).~~ Built in b10 (`b10/u4`): five new objects (ids 50..54) at 0xEA000..0xF3FFF, `MU_SLOTS` = `MU_SHOWN` = 26 (MR9's two multis), backup ids 42..46 (41 is the FM6 voice bank), caps 127, archive version 6. The web editor reads and writes the objects 42..46 too (Download / Rename / Import work on M17..M26 of a unit with caps bit 6).
- ~~Patch capacity in the docs: INFO says 128 slots, TIDE guarantees 126 worst-case records; replace "every slot always fits" with exact wording.~~ Built in b10 chores: the docs already say 126 (`KNOWN_ISSUES.md:47`, `EDITOR_LIBRARIAN.md:17`); "every slot always fits" is not in the docs; INFO now reports 126 with TIDE (`editor.c:585`, `upreset.c:252`); the 160 figure is fixed (`DUELL_1_1_REFERENCE.md:28`).
- ~~Pattern save: document the exact visible entry point (saving needs STOP) before any live test.~~ Built in b10 chores, with a correction: saving a pattern does not need STOP. SAVE held on PATTERNS goes to the slot confirm before the STOP check (`ui_input.c`, `patch_save_ask`); `ui_name.c:282` keeps a pattern in RAM while playing. Documented in `QUICKSTART.md:112`.
- **Every factory sound editable** (owner, 13 November: "why not be able to change all the sounds?"). State: Built in b12, untested on the unit. Every place of the PATCHES list is a slot now: 175 (#1 to #124, U1 to U4, #125 to #171), each its saved version or else its factory sound; Restore gives the factory sound back. The store holds 150 saved sounds: 126 of slots 1 to 128 as before, and 24 of #125 to #171 in four more chunks at 0xF4000..0xFBFFF (objects 55 to 58, sector tails kept erased), kept apart so an earlier build never drops or misses one (review PR 99). Program change: bank 2 programs 124 to 127 reach #125 to #128 (bank 2 program 0 is still #129). The editor reaches slots 129 to 175 through SLOT_HI (cmd 90) and the backup through id 47 (archive version 7); version 5 and 6 backups still restore. See [KNOWN_LIMITS.md](KNOWN_LIMITS.md) for going back to an earlier build.

**Tooling**

**Repository and CI**
- Live assist's `take`, `answer` and `guards` groups were not in `host_tests.sh`'s default list, so CI never ran them. Done in b11 (PR 62): CI runs them now, and all three PASS.
- The `emu` CI job: fixed in [#4](https://github.com/pssdrnk-cmyk/DUELL-TIDE/pull/4) (emsdk sourced under bash; merged 8 November), and the job gates.
- Rename `jam11` to `tide`.
- Split the largest source files, behaviour-neutral (housekeeping, 15 November): over 2,500 lines are `tests/ui_test.c` (10,190), `ui_draw.c` (3,868), `fx.c` (3,654), `tests/ui_render.c` (3,246), `ui_graph.c` (3,023), `tests/perform_test.c` (2,744), `morph.c` (2,719), `bench.c` (2,572) and `ui_input.c` (2,569). One file a PR, the firmware image byte for byte the same.
- Gate the release channels by CI too (a Stable / Beta release is offered only from a green commit), from the 4 November decisions.
- ~~Retire the plain build~~ Done (b10 tools lane): `DUELL_TIDE=0`, `jam/check_off.sh`, `jam/off.sha256`, the `tideoff` and `multiv8` groups (and the 1.0 -> 1.1 record converter) are gone, and the `#if DUELL_TIDE` sides are folded; the TIDE image is byte for byte the one before.
- Test quality notes left from finding 38: ~~split the FM6 budget check by crossing state~~ and ~~one generated multi-name table~~ built in b10 (tools-b); the `F_NONE` hang exemption if it flakes.
- Workspace clean-up: ~~retire merged worktrees (owner's OK)~~. Done 12 November (b11): 47 merged, clean worktrees removed, 255 stale logs, run outputs and old emulator copies (about 2 GB) moved aside, and 53 merged branches deleted from GitHub (each with a backup ref). Kept: the unmerged and dirty worktrees (`b10-design`, `b10-docs`, `b10-mgr`, `b10-perf`, `b10-rc64`, `b10-splash`, `b10-sweep`, `emu-latest`) and the open lanes'. Left open: 13 remote branches that are not fully merged (`b10-perf*`, `b10-order`, `b10-tide-line`, `b10-wave-idle*`, `b10-docs`, `b10-assist2`), to decide one by one. Again 16 November (B14 start): the merged b13 worktrees and the old b10 / b11 ones (`b10-rc64` WIP-committed first) removed, and 15 merged or superseded branches deleted from GitHub, each with a backup ref.
- ~~Redraw the pictures that still say DUELL~~ (b12: the cover, the editor header image and the unused DUELL logo files are gone or redrawn in TIDE's look). Still DUELL's artwork: `docs/duell-deck.png` (DUELL 1.1 reference page) and `docs/duell-card.jpg` (`fmhub.json`'s listing image). The USB product name `DUELL` (usb.c) is the host's port and audio-device name; renaming it is a separate decision (saved DAW routings and the bench tools use it).
- Remove `docs/duell-tide-cover.jpg` and the matching "cover picture" line in `NOTICE.md` (OSCILL/R's artwork, no longer used by the README or the site since b11-web). Set `docs/tide-social.png` as the repository's social preview in the GitHub settings (owner / manager click, 1280x640).

**Memory savings, when a feature needs room** (estimates until measured; none is free)

| Where | Size | Note |
|---|---|---|
| FM6 lookup table | 4,100 B flash | A 257-entry table frees ~3 KB but changes pitch / gain math: an approximation to validate by ear. |
| Factory multi records | ~9.6 KB flash | Packing not measured yet (sound pairs saved 1,888 B the same way). |
| Delay line | 131 KB pool | A smaller line changes the sound. |
| Screen canvas | 59.5 KB pool | Drawing in smaller strips; every direct pixel access must be checked. |
| Performance capture | 32 KB pool | Check when it must stay live. |
| Bus B effect code (a second full copy of the reverbs, delays, SHIM and SPRING) | ~9 KB flash | One copy taking a bus pointer. It touches the effect loops in the audio interrupt: needs the bit-exact pins and a DUEL CPU sweep on the FM-1. 10.6 KB of `_b` symbols by the b4 sizes; re-measure ([review F2](audits/2026-11-09/firmware-review/REPORT.md)). |
| `midi_play`'s chord-keeping code, written twice | ~150 B flash | One helper called twice; unmeasured (review A7). |
- ~~**ACID's filter drawing**~~ (b13-acid): done in 1.0.0, the filter pictures on WAVE ACID / ACSQ draw the resonance peak you hear.
- **Ex-drum slots** (owner, 14 November: the factory drums removed; the sources and their licences in NOTICE.md). Done (b13): all 12 hold tonal sounds at their places (no number moves): #95 NIGHT REESE, #96 PHASE ORGAN, #97 FAT MONO, #98 KALIMBA, #99 NIGHT WIND, #100 RETRO ZAP, #101 STEEL NOISE, #119 HOUSE PIANO (an imported FM piano, YM2612-Dexed-Presets, MIT), #122 PIXEL ARP, #123 AAH CHOIR, #125 PWM STRINGS, #126 MARIMBA (SOUND_RECIPES.md 6.5, 4.15). They are still listed in the PERC / OTHER groups of TYPE (the list group keeps the numbers). Open: two more imported FM6 sounds (an ORGAN stab, FM STRINGS: screened, audit-clean) wait for a place: a sound after #171 is a 176th patch slot, and `UP_SLOTS` 175 is fixed in the store and the editor (a change of its own), or an FM6 sound gives way.

## Waiting on you

| Question | Default if you don't mind |
|---|---|
| Try on the unit: keys recording into an ARP SEQ part, and REC ADD / REPLACE (Released in b3, not yet tried on the unit). | Nothing to decide; say if the nearest-step rule feels wrong. |
| D46: the levels of the multis, by ear on the unit. | The musical review's trims are in (PAD SPLIT and WHISPER TIDE 5 to 6 dB down, FINAL REEL and the drones adjusted). Listen to the set with a chord held and without keys; say which multi still sits too loud or too quiet. |

**By ear or eye on the unit** (no homework: noted when the owner meets them in use): the drones and their beds; the six electronic-genre multis; M16 FINAL REEL's switch bar on a TRAVEL; the hand-and-return of the MORPH fader; call and answer; the U2 multi sequences; the MULTIS / PATTERNS preview's readability; polymeter (12 / 16, 15 / 16) against a steady 4 / 4; the chord part's rhythm cells.

## Ideas, not decided

- ~~More factory multis~~ (built in b10 as M19 to M24: hypnotic techno, cinematic hypnotic techno, dub house, lo-fi house, ambient techno, minimal; researched from Attack Magazine technique articles in b9): about 0.5 KB each, room from USB AUDIO OFF and its int16 resampler taps (b9) and SP5.
- **From the musical review** ([report](audits/2026-11-09/musical-review/REPORT.md)): the three ideas (a chord-rhythm vocabulary, voicing that breathes with the arc, a real call and answer) are built in b7.
- **From Shrub** (b13's look at Shrub, the FM-1 firmware by Serum's maker; nothing of it ships): a chaos LFO, a chance per arp step, a ring round a knob that shows its modulation.
- **Keep current patterns on MULTI load** (U2 route A): an explicit load that keeps both playing patterns.
- **Musical evaluations kept from the earlier plan** (no work scheduled): M2a chord movement; M5 / M10a level and slow-glide behaviour only for a found defect; M7d polymeter first by hand; CHANGE / ENERGY rows only with useful behaviour. Details in [design/TIDE_MUSICAL_DESIGN.md](design/TIDE_MUSICAL_DESIGN.md).
- **MIDI extras** (B14 MIDI lane, 16 November: what TIDE 1.0.0 cannot do yet; flash rough estimates, not builds; the ones over ~100 B need USB 48 kHz OFF, Later 37):
 FM-1 as the clock master (clock, Start / Stop / Continue to USB MIDI out, ~150-250 B); MIDI thru, TRS in to USB out (~40-80 B, ~100-140 B with an ON / OFF on GLO > MIDI);
 the knobs send their CCs (the map's reserved "also send out" bit, ~400-600 B); program change out on a load (~80-120 B); Song Position Pointer, a DAW starting mid-song lands on the right step (~150-250 B);
 poly aftertouch as the AT source (~20-40 B); TIDE's ghost chord sent to MIDI out like the arp's notes (~40-80 B). Not possible: MPE (several KB and RAM), a MIDI OUT jack (the TRS jack is input only), a USB keyboard straight into the FM-1 (it is a USB device, not a host).

## Decided against, or kept as is

- The OCT- / GLO key chips (SAVE confirm, MIXER) stay grey. Teal was built and tried (PR 146) and closed unmerged (owner, 17 November: "keep this").
- WAVE table quality stays (flash). SHIM's PITCH DOWN and MOD stay; cut only if a TIDE feature cannot fit, and then the owner is asked.
- No real chord steps in ARP SEQ; no cross-engine JRNY; no automatic harmonic rewriting, loudness normalisation or harshness classification.
- TRAVEL may choose its next sound by level and brightness; the sounds themselves stay unchanged. This doesn't conflict with 'no loudness normalisation' (owner, 9 November).
- Exact live-morph continuation after a restart is not required.
- Going back to plain DUELL 1.1 is documented, not supported.
- No upstream pull requests: TIDE goes its own way (owner, 8 November).
- No DRONE row: HOLD already latches the notes (owner, 8 November).
- LADDER's bass loss, filter 1 without self-oscillation and LOFI's aliasing stay as character.
- Hanging notes on gear that follows the FM-1's MIDI out (two keys on one note, a MODE or channel change under a held key; [FR2](audits/2026-11-09/firmware-review/TASKS.md#fr2)) and the hard gap in a USB recording at a flash write: not fixed. The FM-1 is played DAWless, receives notes and clock only, and goes out through its jacks (owner, 9 November). The briefs stay in case that changes. **B14 (16 November):** FR2's three cases are confirmed by test on 1.0.0 and the fix is built and parked on `fork/b14/midi-fr2` (tests pass, device build clean): **+192 B** of the 196 B free (an All Notes Off variant: +112 B), so it goes in with USB 48 kHz OFF (Later 37) when the FM-1 keys drive other gear.
- USB resampler taps as int16 (-3.8 KB, USB audio about 1 LSB different): not done, audio quality first (9 November).
- D43: a crossing that starts under a held chord keeps the chord whole. (owner, 10 November)
- Reverb FREEZE: not now; it stays an idea. (owner, 10 November)
- An ARP SEQ pattern keeps moving off-scale notes down to the scale (keys and steps move to the nearest note); the guide says so. (owner, 10 November)
- With both parts selected, the first click of MORPH's fader or AMOUNT puts both parts on the same value; the guide says so. (owner, 10 November)
- ARC's breakdown keeps the chord parts' hits; it thins by voices and level. (owner, 10 November)
- The drone scenes are built in (2 multis in ROM, no file pack); the musical review's ideas are built. (owner, 10 November)
- A separate 303 engine ported from Open303 / X0X bass303.c (AC1): 14.8 KB of flash against 768 B free, 1.5 KB of RAM for two parts, 3.9x an ANALOG 24 dB note's CPU on the host. b8 builds the 303's accent and slide into the ANALOG engine instead (WAVE ACID / ACID SQR) (10 November).
- An acid line generator (SEQ held + A4 writes a new 303 line, AC2): not needed. Acid lines are typed in and adjusted in the sequencer, which already plays notes, accents and slides (owner, 11 November).
- Wave card L/R lines and a deep-bass band: decided against (owner, 12 November, after seeing drawn mock-ups: they clutter the wave page that the b10 overhaul just cleaned up).
- The clicks before `1.0.0`: Later 22 (0 missed blocks over the 16-multi GLIDE sweep as a 1.0.0 mark, the CPU budget re-measured) and Later 34 (the sweep variant, `VS_MAX` 2 to 1). Owner, 13 November: rejected.
- Save while playing (the flash write sliced with erase-suspend, Later 35). Owner, 13 November: rejected.
- Live assist phase 3, the answer following every overdub pass. Owner, 13 November: rejected.
- Full design overhaul, the open parts: TIDE's shape language (part 5), the docs pages and demo (part 3) and renaming the repository DUELL-TIDE to TIDE (part 2). Owner, 13 November: rejected. The `jam11` to `tide` branch rename stays.
- Web emulator: borrowing features from other FM-1 emulators (WAV recording, a saved flash store, Web MIDI picker, phone layout, backup load / save, a check with the real `.fwsc` in fm1-emu). Owner, 13 November: rejected.
- Ideas rejected (owner, 13 November): the effects ideas from the recipe research (noise source, reverb return EQ, phaser / flanger, fast LFO sync / PWM, tremolo, two-tap delay, ducking, and the rest) and the Niagara Drift ideas (reverb FREEZE, AGE).
- Factory drums: removed (owner, 14 November). Their 12 slots hold tonal sounds since b13 (SOUND_RECIPES.md 6.5).

## Versions and releases

TIDE has its own version in [`TIDE_VERSION`](../TIDE_VERSION); DUELL's `VERSION` (1.1) is not touched. ABOUT shows both.

| Version | Means |
|---|---|
| `1.0.0-b1`, `1.0.0-b2`, ... | A beta: a build flashed to a unit for testing. |
| `1.0.0` | The first build the owner has validated: the stable one. |
| `1.0.1` / `1.1.0` | A fix / a feature on top of a stable; its betas are `1.0.1-b1` / `1.1.0-b1`. |

Tag, GitHub release and CHANGELOG section share the name; the tag has `tide-` in front (`tide-1.0.0-b2`). The older dated tags stay as they are. The GitHub release's title is `TIDE for FM-1 <version>` (for example `TIDE for FM-1 1.0.0-b10`); the package file is `tide-beta-<version>.fwsc` / `tide-stable-<version>.fwsc`.

**To cut a beta:** set `TIDE_VERSION` and start its CHANGELOG section, commit; tag before building (`git tag -a tide-1.0.0-bN`), because `tools/build.py` shows the plain version only for a clean tree at the tag and adds `+` otherwise; build with a normal `python tools/build.py` in `felucca-base` (since b12 it writes `build/tide-beta-<version>.fwsc`, the release asset's name); flash and test; push the tag; make a GitHub **pre-release** with `tide-beta-<version>.fwsc` and its `.sha256`, "Build `abc1234`" and the known issues in the notes; push `jam11` (or run Host tests by hand) so Pages offers the new beta.

**To cut a stable:** the same with `1.0.0`, a normal release marked Latest with `tide-stable-1.0.0.fwsc`, and the `stable` branch moved to it. The site (`felucca-base/web/releases.py`) offers a beta only while it is newer than the stable one, and a release only if the commit of its tag has a green `Host tests` run (`releases.py --require-green`, from `pages.yml`; the newest release that has one is offered, a red or unchecked one is skipped and logged; the releases published before the gate are listed in `web/pre_gate_releases.txt` and stay offered).
