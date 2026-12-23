# The numbers of the sounds (DUELL with TIDE)

The 188 factory sounds are **#1 to #188**, sorted by type (BASS, ACID, LEAD, PAD, PLUCK, KEYS, FX), then by engine, and inside an engine from soft to hard. PATCHES lists them in this order and always shows all of them. The sounds you save come after them as **U1, U2** and so on; a place without a saved sound is not listed.

- **A number is not a MIDI program.** The numbers were set new in b24, the MIDI programs stayed as they were, so a sequencer calls the same sounds as before. The bank and the program of each sound are in the tables below.
- **Bank and program count from 0.** The bank is CC32 (CC0 at 0), then the program change follows. If your sequencer counts programs from 1, add 1.
- **Banks 3 and 4 always give the factory sound.** The first table has them.
- **Banks 0, 1 and 2 give what is saved.** Each place in memory can hold one sound of yours; until it does, these banks play its factory sound, if it has one. The second table has the program of each place, U1 to U150. Bank 1 is the same as bank 0.
- **A new sound goes to U26 and on**, then to U1 and on. It is what SAVE offers; knob 1 picks another place. 150 sounds can be saved.
- **The number of before b24** is the program in the first table plus 1 in bank 3, plus 129 in bank 4. NIGHT STREET to ENDLESS (#181 to #188) kept theirs. Notes, projects or files that name an older number mean that one.
- A file from the web editor keeps the place in memory of each sound, not the number shown.

In LAYER a program change loads a multi, not a sound ([QUICKSTART](QUICKSTART.md)).

<!-- the tables below are written by felucca-base/tools/patch_numbers.py -->

## The 188 factory sounds

| Number | Name | Engine | Type | MIDI bank | Program |
|---|---|---|---|---|---|
| #1 | SOFT SQUARE | ANALOG | BASS | 3 | 13 |
| #2 | LADDER BASS | ANALOG | BASS | 3 | 2 |
| #3 | RUBBER BAND | ANALOG | BASS | 3 | 3 |
| #4 | FADED BASS | ANALOG | BASS | 3 | 15 |
| #5 | BEHIVE | ANALOG | BASS | 3 | 0 |
| #6 | FAT MONO | ANALOG | BASS | 3 | 96 |
| #7 | SYNC BASS | ANALOG | BASS | 3 | 16 |
| #8 | FOLD BASS | ANALOG | BASS | 3 | 1 |
| #9 | FM BASS 2 | FM6 | BASS | 3 | 6 |
| #10 | FRETLESS | FM6 | BASS | 3 | 7 |
| #11 | SOLID BASS | FM6 | BASS | 3 | 9 |
| #12 | SLAP DOCTOR | FM6 | BASS | 3 | 8 |
| #13 | PEDAL BASS | WHEEL | BASS | 3 | 17 |
| #14 | PLUCK BASS | PHYS | BASS | 3 | 18 |
| #15 | GEARBOX | NOISE | BASS | 3 | 19 |
| #16 | HARM BASS | WAVE | BASS | 3 | 21 |
| #17 | ODD BASS | WAVE | BASS | 3 | 22 |
| #18 | NIGHT REESE | WAVE | BASS | 3 | 94 |
| #19 | REESE BASS | WAVE | BASS | 3 | 23 |
| #20 | GROWL BASS | WAVE | BASS | 3 | 20 |
| #21 | DUB FLOOR | GROUND | BASS | 3 | 11 |
| #22 | WAREHOUSE | GROUND | BASS | 4 | 46 |
| #23 | HYPNO TUNNEL | GROUND | BASS | 4 | 47 |
| #24 | PSY RUNNER | GROUND | BASS | 4 | 48 |
| #25 | SQUARE 303 | ANALOG | ACID | 3 | 5 |
| #26 | SAW 303 | ANALOG | ACID | 3 | 4 |
| #27 | DEEP 303 | ANALOG | ACID | 4 | 45 |
| #28 | LIQUID 303 | ANALOG | ACID | 3 | 12 |
| #29 | SUB 303 | ANALOG | ACID | 3 | 10 |
| #30 | TALK 303 | ANALOG | ACID | 4 | 44 |
| #31 | DIRTY 303 | ANALOG | ACID | 4 | 43 |
| #32 | SCREAM 303 | ANALOG | ACID | 3 | 26 |
| #33 | TORCH SONG | ANALOG | LEAD | 3 | 28 |
| #34 | SUNBLEACHED | ANALOG | LEAD | 3 | 70 |
| #35 | MELODICA | ANALOG | LEAD | 3 | 14 |
| #36 | SQUARE LEAD | ANALOG | LEAD | 3 | 27 |
| #37 | VOX HUMANA | ANALOG | LEAD | 3 | 33 |
| #38 | MUTED HORN | ANALOG | LEAD | 3 | 71 |
| #39 | BLUE RAIN | ANALOG | LEAD | 3 | 31 |
| #40 | FUNFARE | ANALOG | LEAD | 3 | 25 |
| #41 | SPIN CYCLE | ANALOG | LEAD | 3 | 119 |
| #42 | FIFTH LEAD | ANALOG | LEAD | 3 | 123 |
| #43 | DRIVEN SAW | ANALOG | LEAD | 3 | 24 |
| #44 | WALL OF SAW | ANALOG | LEAD | 3 | 29 |
| #45 | HAN SOLO | FM6 | LEAD | 3 | 30 |
| #46 | SMOKE RING | WHEEL | LEAD | 3 | 35 |
| #47 | PAN WHISTLE | PHYS | LEAD | 3 | 36 |
| #48 | HORNET | NOISE | LEAD | 3 | 37 |
| #49 | PURPLE FLUTE | WAVE | LEAD | 3 | 40 |
| #50 | GREY LINE | WAVE | LEAD | 3 | 105 |
| #51 | LICORICE | WAVE | LEAD | 3 | 39 |
| #52 | LONG GUITAR | WAVE | LEAD | 3 | 34 |
| #53 | SYNC LEAD | WAVE | LEAD | 3 | 42 |
| #54 | HOOVER | WAVE | LEAD | 3 | 38 |
| #55 | DUSTY DRONE | ANALOG | PAD | 3 | 120 |
| #56 | FOG BANK | ANALOG | PAD | 4 | 0 |
| #57 | SLOW TIDE | ANALOG | PAD | 4 | 2 |
| #58 | EMBER GLOW | ANALOG | PAD | 3 | 43 |
| #59 | NEON DRIFT | ANALOG | PAD | 4 | 1 |
| #60 | WARM WASH | ANALOG | PAD | 4 | 3 |
| #61 | VELVET BOW | ANALOG | PAD | 3 | 45 |
| #62 | SILK CHORUS | ANALOG | PAD | 3 | 44 |
| #63 | PWM STRINGS | ANALOG | PAD | 3 | 124 |
| #64 | SLOW PHASER | ANALOG | PAD | 3 | 53 |
| #65 | RAIN STRINGS | ANALOG | PAD | 4 | 38 |
| #66 | NEON BRASS | ANALOG | PAD | 4 | 37 |
| #67 | FIRST LIGHT | FM6 | PAD | 3 | 51 |
| #68 | GLASS HALL | FM6 | PAD | 3 | 46 |
| #69 | FM STRINGS | FM6 | PAD | 4 | 4 |
| #70 | HORN SWELL | FM6 | PAD | 4 | 36 |
| #71 | ROTOR HAZE | WHEEL | PAD | 4 | 10 |
| #72 | ORGAN WASH | WHEEL | PAD | 4 | 9 |
| #73 | CHOIR LOFT | WHEEL | PAD | 3 | 54 |
| #74 | SINGING BOWL | PHYS | PAD | 3 | 55 |
| #75 | SEA ORGAN | NOISE | PAD | 3 | 56 |
| #76 | VOID SHIMMER | WAVE | PAD | 4 | 39 |
| #77 | DEEP BLUE | WAVE | PAD | 4 | 6 |
| #78 | TAPE CLOUD | WAVE | PAD | 4 | 8 |
| #79 | LAMPLIGHT | WAVE | PAD | 3 | 47 |
| #80 | EVOLVING PAD | WAVE | PAD | 3 | 60 |
| #81 | DIGITAL PAD | WAVE | PAD | 3 | 59 |
| #82 | GLASS PAD | WAVE | PAD | 3 | 61 |
| #83 | STAR FIELD | WAVE | PAD | 4 | 7 |
| #84 | AIR SHIMMER | WAVE | PAD | 4 | 5 |
| #85 | PWM PAD | WAVE | PAD | 3 | 62 |
| #86 | SAW PAD | WAVE | PAD | 3 | 41 |
| #87 | PHASE STRING | WAVE | PAD | 3 | 104 |
| #88 | BREATH PAD | WAVE | PAD | 3 | 58 |
| #89 | SAND THROAT | WAVE | PAD | 4 | 35 |
| #90 | VOWEL PAD | WAVE | PAD | 3 | 63 |
| #91 | BRASS PAD | WAVE | PAD | 3 | 57 |
| #92 | SUB PLUCK | ANALOG | PLUCK | 4 | 13 |
| #93 | PIZZICATO | ANALOG | PLUCK | 3 | 65 |
| #94 | DUB BLIP | ANALOG | PLUCK | 4 | 11 |
| #95 | HOLLOW POP | ANALOG | PLUCK | 4 | 12 |
| #96 | CHESS PLUCK | ANALOG | PLUCK | 3 | 107 |
| #97 | TAPE PLUCK | ANALOG | PLUCK | 4 | 14 |
| #98 | MODULAR SEQ | ANALOG | PLUCK | 3 | 121 |
| #99 | ARP PLUCK | ANALOG | PLUCK | 3 | 64 |
| #100 | MALLET WOOD | FM6 | PLUCK | 3 | 67 |
| #101 | NIGHT BOX | WHEEL | PLUCK | 3 | 73 |
| #102 | KALIMBA | PHYS | PLUCK | 3 | 97 |
| #103 | GHOST HARP | PHYS | PLUCK | 3 | 74 |
| #104 | MARIMBA | PHYS | PLUCK | 3 | 125 |
| #105 | NURSERY KEYS | PHYS | PLUCK | 3 | 75 |
| #106 | NYLON GUT | PHYS | PLUCK | 3 | 76 |
| #107 | RETRO ZAP | NOISE | PLUCK | 3 | 99 |
| #108 | COMB PLUCK | WAVE | PLUCK | 4 | 17 |
| #109 | DIGI PLUCK | WAVE | PLUCK | 3 | 77 |
| #110 | FAKE KOTO | WAVE | PLUCK | 3 | 68 |
| #111 | AIR POP | WAVE | PLUCK | 4 | 15 |
| #112 | BOTTLE TAP | WAVE | PLUCK | 4 | 16 |
| #113 | DUB CLAV | ANALOG | KEYS | 3 | 108 |
| #114 | SUNDAY KEYS | ANALOG | KEYS | 4 | 22 |
| #115 | SFORZANDO | ANALOG | KEYS | 3 | 78 |
| #116 | DARK MIN7 | ANALOG | KEYS | 4 | 19 |
| #117 | PULSE CHORD | ANALOG | KEYS | 3 | 49 |
| #118 | LOW STAB | ANALOG | KEYS | 4 | 20 |
| #119 | CHORD ECHO | ANALOG | KEYS | 4 | 18 |
| #120 | PIPE STAB | ANALOG | KEYS | 3 | 85 |
| #121 | SOUL STAB | ANALOG | KEYS | 4 | 21 |
| #122 | WIDE STAB | ANALOG | KEYS | 4 | 25 |
| #123 | FELT PIANO | FM6 | KEYS | 3 | 84 |
| #124 | TINE ROOM | FM6 | KEYS | 3 | 82 |
| #125 | REED PIANO | FM6 | KEYS | 4 | 26 |
| #126 | SALOON KEYS | FM6 | KEYS | 3 | 81 |
| #127 | HOUSE PIANO | FM6 | KEYS | 3 | 118 |
| #128 | DUB DRAWBAR | FM6 | KEYS | 4 | 24 |
| #129 | TUBE BELLS | FM6 | KEYS | 3 | 83 |
| #130 | FROST BELLS | FM6 | KEYS | 3 | 80 |
| #131 | NINTH CHORD | FM6 | KEYS | 3 | 72 |
| #132 | BELL STAB | FM6 | KEYS | 4 | 23 |
| #133 | BIG STAB | FM6 | KEYS | 3 | 79 |
| #134 | BRASS STAB | FM6 | KEYS | 3 | 66 |
| #135 | SOFT ORGAN | WHEEL | KEYS | 4 | 31 |
| #136 | JAZZ CLUB | WHEEL | KEYS | 3 | 86 |
| #137 | DEEP ORGAN | WHEEL | KEYS | 4 | 28 |
| #138 | HOUSE ORGAN | WHEEL | KEYS | 4 | 29 |
| #139 | ORGAN SKANK | WHEEL | KEYS | 4 | 30 |
| #140 | FAUX HARPSI | PHYS | KEYS | 3 | 87 |
| #141 | ROSEWOOD | PHYS | KEYS | 3 | 89 |
| #142 | MOTOR VIBES | PHYS | KEYS | 3 | 88 |
| #143 | GUITAR CHOP | PHYS | KEYS | 3 | 69 |
| #144 | SOFT EP | WAVE | KEYS | 4 | 27 |
| #145 | DRAWBARS | WAVE | KEYS | 3 | 90 |
| #146 | PHASE ORGAN | WAVE | KEYS | 3 | 95 |
| #147 | WAVE CHIMES | WAVE | KEYS | 3 | 93 |
| #148 | PLATE BELL | WAVE | KEYS | 3 | 91 |
| #149 | SYNTH BRASS | WAVE | KEYS | 3 | 92 |
| #150 | STRING STAB | WAVE | KEYS | 3 | 103 |
| #151 | SAMPLE CHORD | WAVE | KEYS | 3 | 32 |
| #152 | SOLAR WIND | ANALOG | FX | 4 | 40 |
| #153 | STORM FRONT | ANALOG | FX | 3 | 101 |
| #154 | NIGHT DRONE | ANALOG | FX | 4 | 32 |
| #155 | IRON WORKS | ANALOG | FX | 4 | 42 |
| #156 | GLASS SHARDS | ANALOG | FX | 3 | 117 |
| #157 | ALIEN CHIMES | FM6 | FX | 3 | 102 |
| #158 | TAPE DRONE | WHEEL | FX | 3 | 110 |
| #159 | LESLIE STORM | WHEEL | FX | 3 | 109 |
| #160 | RAIN CHIMES | PHYS | FX | 3 | 111 |
| #161 | VENT SHAFT | NOISE | FX | 3 | 48 |
| #162 | MOOR WIND | NOISE | FX | 3 | 112 |
| #163 | WHITE OUT | NOISE | FX | 3 | 114 |
| #164 | DUST BED | NOISE | FX | 4 | 33 |
| #165 | TAPE HISS | NOISE | FX | 4 | 34 |
| #166 | HISS CHORD | NOISE | FX | 3 | 50 |
| #167 | GEIGER | NOISE | FX | 3 | 126 |
| #168 | MODEM | NOISE | FX | 3 | 127 |
| #169 | STEEL NOISE | NOISE | FX | 3 | 100 |
| #170 | REV CYMBAL | NOISE | FX | 3 | 113 |
| #171 | FROZEN AIR | WAVE | FX | 3 | 115 |
| #172 | GRID HUM | WAVE | FX | 4 | 41 |
| #173 | REVERSE KEYS | WAVE | FX | 3 | 122 |
| #174 | RESO SWEEP | WAVE | FX | 3 | 116 |
| #175 | DUB SIREN | WAVE | FX | 3 | 106 |
| #176 | BEDROCK | GROUND | FX | 4 | 49 |
| #177 | CITY RAIN | ATMOS | FX | 3 | 52 |
| #178 | NIGHT WIND | ATMOS | FX | 3 | 98 |
| #179 | LEAVES | ATMOS | FX | 4 | 51 |
| #180 | INSECT NIGHT | ATMOS | FX | 4 | 50 |
| #181 | NIGHT STREET | ATMOS | FX | 4 | 52 |
| #182 | FLYOVER | ATMOS | FX | 4 | 53 |
| #183 | BLACK TIDE | ATMOS | FX | 4 | 54 |
| #184 | WHALE CALL | ATMOS | FX | 4 | 55 |
| #185 | SONAR ROOM | ATMOS | FX | 4 | 56 |
| #186 | WHISTLERS | ATMOS | FX | 4 | 57 |
| #187 | NOBODY | ATMOS | FX | 4 | 58 |
| #188 | ENDLESS | ATMOS | FX | 4 | 59 |

## Your own sounds, U1 to U150

Bank and program of the sound saved there, written `bank:program`. Each line has ten places, the first one's number stands in front.

| From | +0 | +1 | +2 | +3 | +4 | +5 | +6 | +7 | +8 | +9 |
|---|---|---|---|---|---|---|---|---|---|---|
| U1 | 0:101 | 0:13 | 0:22 | 0:42 | 0:100 | 0:23 | 0:25 | 2:42 | 0:114 | 2:34 |
| U11 | 0:119 | 0:123 | 0:98 | 0:105 | 0:86 | 0:75 | 0:90 | 0:81 | 0:112 | 0:95 |
| U21 | 0:32 | 0:108 | 0:99 | 0:68 | 0:85 | 0:124 | 0:125 | 0:126 | 0:127 | 2:126 |
| U31 | 2:127 | 2:2 | 2:10 | 2:18 | 2:19 | 2:20 | 2:21 | 2:22 | 2:35 | 2:36 |
| U41 | 2:38 | 2:44 | 0:0 | 0:1 | 0:6 | 0:8 | 0:18 | 0:19 | 0:21 | 0:30 |
| U51 | 0:36 | 0:37 | 0:39 | 0:43 | 0:45 | 0:46 | 0:47 | 0:54 | 0:55 | 0:56 |
| U61 | 0:61 | 0:63 | 0:64 | 0:67 | 0:73 | 0:74 | 0:76 | 0:92 | 0:102 | 0:109 |
| U71 | 0:111 | 0:113 | 0:115 | 0:116 | 0:117 | 2:25 | 2:48 | 2:49 | 2:52 | 2:53 |
| U81 | 2:54 | 2:55 | 2:56 | 2:57 | 0:10 | 0:11 | 0:12 | 0:14 | 0:49 | 0:69 |
| U91 | 0:70 | 0:71 | 0:72 | 0:106 | 0:122 | 0:2 | 0:3 | 0:4 | 0:5 | 0:7 |
| U101 | 0:9 | 0:15 | 0:16 | 0:17 | 0:20 | 0:24 | 0:26 | 0:27 | 0:28 | 0:29 |
| U111 | 0:31 | 0:33 | 0:34 | 0:35 | 0:38 | 0:40 | 0:41 | 0:44 | 0:48 | 0:50 |
| U121 | 0:51 | 0:52 | 0:53 | 0:57 | 0:58 | 0:59 | 0:60 | 0:62 | 0:65 | 0:66 |
| U131 | 0:77 | 0:78 | 0:79 | 0:80 | 0:82 | 0:83 | 0:84 | 0:87 | 0:88 | 0:89 |
| U141 | 0:91 | 0:93 | 0:94 | 0:96 | 0:97 | 0:103 | 0:104 | 0:107 | 0:110 | 0:118 |

<!-- end of the written tables -->
