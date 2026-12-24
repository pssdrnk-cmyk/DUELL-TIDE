# The patch library in the web editor

**TIDE**
Built on DUELL (OSCILL/R) and Felucca (Hügelton Instruments), GPL-3.0

The editor's **PATCHES** tab (GLOBAL column) is a library for the sounds on your unit. You can keep them in files, move them between units, copy them and give them other numbers, and bring in DX7 voices. It needs DUELL 0.2.19 or newer on the unit (the editor tells you if yours is older). Try it without a unit: open the editor with `?mock=1`.

## The numbers (TIDE b24)

The list is the unit's own:

- **#1 to #188**, the factory sounds, sorted by type ([PATCH_NUMBERS](PATCH_NUMBERS.md)). They are always there and are never written over. You can recall one, download it, copy it, and save it under a name of your own.
- **U1, U2 and so on**, the sounds you saved. A number without a sound is not listed. **Delete** takes one off the unit.
- **A new sound gets the next free number** from U26 on, as on the unit. 150 fit, U1 to U150. Past that the editor says so and writes nothing.
- **A number box** takes `5` or `#5` for a factory sound and `U3` for one of yours.
- **★ is the star of the unit** (FAV). A factory sound and the sound you made from it have one each.
- **A file keeps the place in memory of each sound**, not the number shown. So a file or a backup of before b24 goes back where it was.
- **Backup** (the Backup page) saves all your sounds. A file of b12 or newer (version 7) needs a b12 unit to put the sounds of the last 64 places back; on an older unit the editor restores the rest and says how many it left out.
- **The pattern slots P29 to P32 are USER slots.** They are on the unit's SAVE > PATTERNS page; this page is about sounds only.

**A TIDE unit from before b24** has one list of places: a sound you saved hides the factory sound of its place, saving over a place replaces what it holds, and **Restore** brings its factory sound back. The editor shows and handles such a unit as before (192 places; 178 on 1.3.0, 175 on b12 to 1.2.0, 128 before that). `?mock=b12` is such a unit, `?mock=128` the oldest kind.

## What you can do

- **Export** one patch, a selection, or the whole bank to a file.
- **Import** from a patch file or a DX7 `.syx` file, with a preview and your choice of numbers.
- **Drag a sound** onto one of yours to copy it there, or swap two of yours in the wide view.
- **Drop a file or a patch on a part** to load it there without saving.
- **Wavetables** (the WAVETABLES tab): drop a WAV or a wavetable file, and export a table as a small file to share.

## The list and the wide view

The list shows the number, the name, the engine and the type of every sound. Yours are in bold and stand after the factory sounds; **My sounds** in the type box shows only them, **★ Starred** the ones with a star. Click a sound to select it; Shift selects a range, Ctrl (or Cmd) adds one. The arrow keys move through the list, Space or Enter selects.

**Wide view** opens all the sounds on the full width of the page. It is for dragging a sound onto another. Esc closes it.

## Export

- **Download file** (one sound selected): one file with the sound whole.
- **Download selection**: the selected sounds in one file.
- **Download all...**: every sound you saved. A tick box adds the factory sounds too (as copies of their values).

A patch you saved goes into the file **whole**, with everything the unit stores: End B, the arp, the pattern, the FM6 patch. A factory sound has no saved record, so only its **values** are copied (the arp block and the pattern are not). The file says which is which.

The file is plain JSON ("duell-patches"). Each patch has its name, engine, type, the unit's record (base64, with a checksum) and a readable list of what differs from the engine's defaults, so you can compare two patches in any text diff tool. You can edit the readable list, but it is not read back: the record is the patch.

## Import

Drop a patch file (or a `.syx` file) anywhere on the PATCHES tab, or press **Import file...**. A preview lists the patches by name, engine and type. Then you choose where they go:

- **The next free numbers of your own**: nothing you saved is touched,
- **The same places as in the file** (to put back what you downloaded), or
- **One after the other, from the number ...** that you type. The tick box beside it passes over the numbers that hold a sound of yours.

Copies of factory sounds in a file are not ticked; tick one to save it as a sound of yours. You can also type a number for any single sound. Two sounds to one number, or a sound with no number, stop the import and say why.

The preview shows what each number holds now and how many of your sounds will be replaced. Nothing is written until you press the button. When four or more sounds are written and one of yours would be lost, the editor first **downloads a safety copy** of those patches (you can untick it). Then it writes one patch at a time with a progress bar and **reads each one back** to check it. If the unit refuses (for example while it is playing) it stops and tells you how far it got. The unit stops playback to write, about a second a patch.

## DX7 voices

Drop a DX7 `.syx` file on the tab: a single voice (155 bytes, "VCED") or a bank of 32 (4104 bytes, "VMEM"). The preview lists the voices by name; pick the ones you want and the numbers.

Each voice becomes an **FM6 patch that carries the voice** (the FM6 engine plays the generic 6-operator voice, so the sound is the voice). Our own sections start neutral and gentle: the MULTI FILTER is a 12 dB low-pass at 6.8 kHz with a trace of resonance, the reverb send is 7 %, the other sends are 0, the EQ is flat, polyphonic with the usual level (a bass voice is mono). The patch name is the voice's name, cleaned: capital letters, 12 characters at most. A patch is never named "DX7"; "DX7 sysex import" is only the label of where it came from. The type is a **guess** from the name (BASS, PAD, KEYS ...); change it later if it is wrong.

A damaged voice inside a bank is shown greyed out and left out; the others are read as usual.

The DX7 import was developed against public CC0 (public domain) DX7 banks. Those banks are **not shipped** with DUELL (they are not in the repository or in any package); the automatic tests use small synthetic banks generated in the test code. You can try the import with your own DX7 banks.

## Copy, move and swap

- **Copy to...** makes a sound of your own from the selected one, at the next free number or the one you type. With several selected they go to the next free numbers.
- **Move to...** gives one of your sounds another number.
- **Drag** a sound onto one of yours in the list to **copy** it there (Shift: swap). In the wide view a drag **swaps** two of yours (Alt: copy). Every drag asks first and lists what it replaces.
- A factory sound is never a target: it cannot be replaced, moved or swapped.

## Load into a part without saving

Drop a patch file, a DX7 file, or a sound from the list **on a part's column** (PART 1 or PART 2). The patch is loaded into that part and **not saved**. A file with several patches asks which one. This sets the sound the way the unit loads one: the engine, the parameters (the part's PAN, MUTE and arp settings stay), and an FM6 sound's own patch. The pattern steps and End B of a saved patch are not loaded this way; use **Recall** for those.

## Wavetables

On the WAVETABLES tab, drop a WAV file (a single-cycle wave or a wavetable like the ones Serum and Vital export) or a wavetable file on one of the three slots (anywhere else on the tab: the first empty slot). **Export file** saves a table from the unit as a small file ("duell-wavetable", about 1.7 KB) you can share; drop it on a slot of another unit to put it there. A WAV is reduced to 19 frames and 64 harmonics and the phases are not kept (the page says so); a wavetable file holds exactly what a unit stores, so nothing is lost on the way.

## Multis

The MULTIS tab lists M01 to M26. On a unit with the b10 firmware all of them are stored slots (M17 to M26, the acid, electro, ambient and drone scenes, were built-in only before): Recall, Save to unit, Download file, Rename and Import file work on every row; a slot you never saved shows its built-in multi, and saving over it replaces that (ERASE on the unit brings it back). A unit with an older firmware keeps M17 and up built in: the rows say "read-only" and only Recall works. Backups carry M17 to M26 (objects 42 to 46, archive version 6); a version 5 backup restores without touching them.

## Good to know

- Files from a unit with a newer record form may be refused by an older unit; the unit's own checks decide, and the editor shows the reason.
- A unit older than 0.2.20 cannot take a patch whole; the editor hides the file buttons and says so.
- The library is young: keep a backup (the Backup page) before you write many sounds.
