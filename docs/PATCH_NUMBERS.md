# DUELL factory sounds: PATCHES numbers (DUELL 1.1 with TIDE)

The 188 factory sounds in the order the device lists them in PATCHES (TYPE ALL): by category (BASS, LEAD, PAD, PLUCK, KEYS, PERC, FX, OTHER; ACID since b18, whose sounds keep their numbers), then engine, then name. **A number up to 128 is a patch slot**: slot #NN holds the factory sound of this list at position NN until you save a sound there (RESTORE brings it back); MIDI program change n loads slot n, #n + 1. Generated from `felucca-base/tools/duell_sounds.py` with the sort in `felucca-base/tools/gen_duell_sounds.py` (`gen_duell_sounds.py --check` prints the same list).

**1.0: the factory bank is OSCILL/R's bank** (`felucca-base/tools/factory_bank.duell-patches.json`, imported by `tools/import_bank.py`; each patch exactly as exported, only its TRIM balanced). YO YA was new then and CARNIVAL is not in the bank, so #108 to #125 moved by one against 0.2.31.

**Past the 128 (1.1 with TIDE):** #129 to #163 are 35 more factory sounds (the 8 of the dub pack, 24 for TIDE's JRNY: pads, chords, stabs, plucks, textures, and 3 FM6 dub voices: FM STRINGS, DUB DRAWBAR, BELL STAB), listed after the 128 so no number of the 128 moves. They are read-only places in PATCHES, not slots: a number past #128 holds no saved sound and SAVE offers USER 1 for it. They can be marked FAV (the star belongs to the sound, not to a slot) and MIDI program change reaches them in bank 2 (bank select CC0 = 0, CC32 = 2): program 0 is #129, program 34 is #163. Banks 3 and 4 (b22) always give the factory sound of a number, also where you saved another: bank 3, program n, is #n + 1; bank 4, program n, is #129 + n. The same holds for the displaced #125 to #128 for FAV; program change cannot call those four. Their order is the same one: category, engine, name. (With the USER slots, U1 to U4 stand at the places of #125 to #128, which stay listed after the slots.) From #164 on (1.0.0-b2: the eight drones, #164 to #171, MIDI bank 2 programs 35 to 42) a sound is added at the end, in the order it was added, so no number up to #163 moves either. #172 to #174 (b18) are three more 303s for the ACID library: DIRTY 303, TALK 303 and DEEP 303; TYPE ACID lists them with #5 SAW 303, #6 SQUARE 303 and #27 SCREAM 303. #175 to #178 (b22) are the four sounds of the engine GROUND: WAREHOUSE, HYPNO TUNNEL, PSY RUNNER (BASS) and BEDROCK (FX). #179 INSECT NIGHT, #180 LEAVES and #181 to #188 (b22) are sounds of the engine ATMOS: NIGHT STREET, FLYOVER, BLACK TIDE, WHALE CALL, SONAR ROOM, WHISTLERS, NOBODY and ENDLESS (all FX). #99 NIGHT WIND plays on it too. Three air sounds took the numbers of older pads: #49 VENT SHAFT (was WOW FLUTTER) and #51 HISS CHORD (was VESPERS), both NOISE, and #53 CITY RAIN (was CHIP CHAPEL), ATMOS. In b23 new sounds took 31 more numbers (CHANGELOG-TIDE.md lists them): the number stays, the sound is another.

| PATCHES # | Name |
|---|---|
| 1 | BEHIVE |
| 2 | FOLD BASS |
| 3 | LADDER BASS |
| 4 | RUBBER BAND |
| 5 | SAW 303 |
| 6 | SQUARE 303 |
| 7 | FM BASS 2 |
| 8 | FRETLESS |
| 9 | SLAP DOCTOR |
| 10 | SOLID BASS |
| 11 | SUB 303 |
| 12 | DUB FLOOR |
| 13 | LIQUID 303 |
| 14 | SOFT SQUARE |
| 15 | MELODICA |
| 16 | FADED BASS |
| 17 | SYNC BASS |
| 18 | PEDAL BASS |
| 19 | PLUCK BASS |
| 20 | GEARBOX |
| 21 | GROWL BASS |
| 22 | HARM BASS |
| 23 | ODD BASS |
| 24 | REESE BASS |
| 25 | DRIVEN SAW |
| 26 | FUNFARE |
| 27 | SCREAM 303 |
| 28 | SQUARE LEAD |
| 29 | TORCH SONG |
| 30 | WALL OF SAW |
| 31 | HAN SOLO |
| 32 | BLUE RAIN |
| 33 | SAMPLE CHORD |
| 34 | VOX HUMANA |
| 35 | LONG GUITAR |
| 36 | SMOKE RING |
| 37 | PAN WHISTLE |
| 38 | HORNET |
| 39 | HOOVER |
| 40 | LICORICE |
| 41 | PURPLE FLUTE |
| 42 | SAW PAD |
| 43 | SYNC LEAD |
| 44 | EMBER GLOW |
| 45 | SILK CHORUS |
| 46 | VELVET BOW |
| 47 | GLASS HALL |
| 48 | LAMPLIGHT |
| 49 | VENT SHAFT |
| 50 | PULSE CHORD |
| 51 | HISS CHORD |
| 52 | FIRST LIGHT |
| 53 | CITY RAIN |
| 54 | SLOW PHASER |
| 55 | CHOIR LOFT |
| 56 | SINGING BOWL |
| 57 | SEA ORGAN |
| 58 | BRASS PAD |
| 59 | BREATH PAD |
| 60 | DIGITAL PAD |
| 61 | EVOLVING PAD |
| 62 | GLASS PAD |
| 63 | PWM PAD |
| 64 | VOWEL PAD |
| 65 | ARP PLUCK |
| 66 | PIZZICATO |
| 67 | BRASS STAB |
| 68 | MALLET WOOD |
| 69 | FAKE KOTO |
| 70 | GUITAR CHOP |
| 71 | SUNBLEACHED |
| 72 | MUTED HORN |
| 73 | NINTH CHORD |
| 74 | NIGHT BOX |
| 75 | GHOST HARP |
| 76 | NURSERY KEYS |
| 77 | NYLON GUT |
| 78 | DIGI PLUCK |
| 79 | SFORZANDO |
| 80 | BIG STAB |
| 81 | FROST BELLS |
| 82 | SALOON KEYS |
| 83 | TINE ROOM |
| 84 | TUBE BELLS |
| 85 | FELT PIANO |
| 86 | PIPE STAB |
| 87 | JAZZ CLUB |
| 88 | FAUX HARPSI |
| 89 | MOTOR VIBES |
| 90 | ROSEWOOD |
| 91 | DRAWBARS |
| 92 | PLATE BELL |
| 93 | SYNTH BRASS |
| 94 | WAVE CHIMES |
| 95 | NIGHT REESE |
| 96 | PHASE ORGAN |
| 97 | FAT MONO |
| 98 | KALIMBA |
| 99 | NIGHT WIND |
| 100 | RETRO ZAP |
| 101 | STEEL NOISE |
| 102 | STORM FRONT |
| 103 | ALIEN CHIMES |
| 104 | STRING STAB |
| 105 | PHASE STRING |
| 106 | GREY LINE |
| 107 | DUB SIREN |
| 108 | CHESS PLUCK |
| 109 | DUB CLAV |
| 110 | LESLIE STORM |
| 111 | TAPE DRONE |
| 112 | RAIN CHIMES |
| 113 | MOOR WIND |
| 114 | REV CYMBAL |
| 115 | WHITE OUT |
| 116 | FROZEN AIR |
| 117 | RESO SWEEP |
| 118 | GLASS SHARDS |
| 119 | HOUSE PIANO |
| 120 | SPIN CYCLE |
| 121 | DUSTY DRONE |
| 122 | MODULAR SEQ |
| 123 | REVERSE KEYS |
| 124 | FIFTH LEAD |
| 125 | PWM STRINGS |
| 126 | MARIMBA |
| 127 | GEIGER |
| 128 | MODEM |
| 129 | FOG BANK |
| 130 | NEON DRIFT |
| 131 | SLOW TIDE |
| 132 | WARM WASH |
| 133 | FM STRINGS |
| 134 | AIR SHIMMER |
| 135 | DEEP BLUE |
| 136 | STAR FIELD |
| 137 | TAPE CLOUD |
| 138 | ORGAN WASH |
| 139 | ROTOR HAZE |
| 140 | DUB BLIP |
| 141 | HOLLOW POP |
| 142 | SUB PLUCK |
| 143 | TAPE PLUCK |
| 144 | AIR POP |
| 145 | BOTTLE TAP |
| 146 | COMB PLUCK |
| 147 | CHORD ECHO |
| 148 | DARK MIN7 |
| 149 | LOW STAB |
| 150 | SOUL STAB |
| 151 | SUNDAY KEYS |
| 152 | BELL STAB |
| 153 | DUB DRAWBAR |
| 154 | WIDE STAB |
| 155 | REED PIANO |
| 156 | SOFT EP |
| 157 | DEEP ORGAN |
| 158 | HOUSE ORGAN |
| 159 | ORGAN SKANK |
| 160 | SOFT ORGAN |
| 161 | NIGHT DRONE |
| 162 | DUST BED |
| 163 | TAPE HISS |
| 164 | SAND THROAT |
| 165 | HORN SWELL |
| 166 | NEON BRASS |
| 167 | RAIN STRINGS |
| 168 | VOID SHIMMER |
| 169 | SOLAR WIND |
| 170 | GRID HUM |
| 171 | IRON WORKS |
| 172 | DIRTY 303 |
| 173 | TALK 303 |
| 174 | DEEP 303 |
| 175 | WAREHOUSE |
| 176 | HYPNO TUNNEL |
| 177 | PSY RUNNER |
| 178 | BEDROCK |
| 179 | INSECT NIGHT |
| 180 | LEAVES |
| 181 | NIGHT STREET |
| 182 | FLYOVER |
| 183 | BLACK TIDE |
| 184 | WHALE CALL |
| 185 | SONAR ROOM |
| 186 | WHISTLERS |
| 187 | NOBODY |
| 188 | ENDLESS |
