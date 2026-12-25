/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Inter Tight, three sizes), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static int project_save(uint32_t slot);
static void panel_setup(void);
static void project_load(uint32_t slot);
static int project_used(uint32_t slot);
static int up_used(uint32_t k);              /* a SAVED record in slot k: upreset.c (no record: the slot is its factory sound, sl_*) */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);   /* the number of what slot k holds: "#7" its factory sound's, "U7" a saved sound's (b holds 5) */
static void own_label(char *b, uint32_t k);       /* "U7": slot k as a place of the player's own, saved or free (b holds 5) */
/* A PLACE of the PATCHES list (upreset.c pl_*): below UP_SLOTS the saved sound in that slot; PL_FAC + g factory sound g (sounds.c DS_SOUNDS); PL_NONE none */
#define PL_FAC 256u
#define PL_NONE 0xFFFFu
static void pl_label(char *b, uint32_t p);        /* its number (b holds 5), name (b holds 13), category, engine; loaded into the selected part */
static void pl_name(uint32_t p, char *b);
static uint32_t pl_cat(uint32_t p);
static uint32_t pl_eng(uint32_t p);
static void pl_load(uint32_t p);
static int pl_fac(uint32_t p, uint32_t *e, uint32_t *fk);   /* 1: a factory sound, engine *e, its index *fk */
static int own_star(uint32_t k, int on);          /* the star of the saved sound in slot k; 1: it changed */
static void settings_save(void);
static void part_fac_name(const track_t *t, char *b);   /* the name of a part's sound: the saved one's, its factory sound's, INIT for none (b holds 13) */
static uint8_t fac_from[NSHOWN];                  /* the factory sound a part's sound was made from with the ENGINE knob, + 1 (it counts while t->preset is DS_NONE and t->user 0). Never its slot in
                                                   * t->user: that is a saved sound's alone, or the next sound saved in that slot would become the part's (b24) */
static void ds_label(uint32_t e, uint32_t k, char *b);   /* factory sound (e, k) by name with its number, "#31 DEEP PAD" (b holds 20): upreset.c */
static void up_ui(uint32_t op, uint32_t k);
static int ps_changed(uint32_t k);               /* DUELL: the pattern slots P01..P32 (patslot.c) */
static uint32_t ps_len(uint32_t k);
static int ps_save_trk(const track_t *t, uint32_t k, const char *name);
static void ps_name(uint32_t k, char *b);
static int ps_load_trk(track_t *t, uint32_t k);
static void ps_label(char *b, uint32_t k);
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_info(uint32_t slot, char *b);
static int project_rename(uint32_t slot, const char *name);
static void project_cur_name(char *b);
static uint32_t project_prev_slot(void);          /* .. the multi loaded before EMPTY */
static uint32_t project_cur_slot(void);           /* .. the multi the music came from (0..MU_SHOWN - 1; 0xFF none) */
static int project_factory(uint32_t slot);         /* .. an empty slot: shows its factory multi */
static int erase_data_run(void);                   /* MENU > SYSTEM > ERASE DATA (erase_data.c) */
static void mu_label(char *b, uint32_t k);         /* .. "M01" .. "M26" */
typedef struct {
    uint8_t state;
    struct {
        uint8_t eng, preset, mode, has, bar[16];
    } p[NSHOWN];
} mu_pv_t;
static void multi_preview(uint32_t slot, mu_pv_t *o);   /* .. U3: the MULTIS page's preview of one record (multi.c) */
static uint32_t multi_gen(void);
static int multi_bad(uint32_t slot);               /* .. a record is there that does not load (DAMAGED) */
static const char *multi_vname(uint32_t slot, uint32_t part);   /* .. a part's sound name in the slot (kept by mu_note: no decode); its MODE: 0 OFF, 1 ARP, 2 SEQ, |4 the pattern holds a note */
static uint32_t multi_vmode(uint32_t slot, uint32_t part);
typedef struct {                                  /* SAVE > PATTERNS' preview of one slot: state 0 none, 1 decoded, 2 damaged; len the LEN; has: a note in it; bar: the first 16 steps */
    uint8_t state, len, has, bar[16];
} pat_pv_t;
static void ps_preview(uint32_t k, pat_pv_t *o);   /* .. (patslot.c) */
static uint32_t ps_gen(void);                      /* .. counts the slots' changes */
/* a step as the previews draw it: 1 empty, 2 tie, 3 note, 4 chord, |8 an accent on a note (0 is "past the pattern's end") */
static uint8_t pv_bar_of(const step_t *s)
{
    uint8_t b = s->time == ST_NOTE && s->n ? (s->n > 1u ? 4u : 3u) : s->time == ST_TIE ? 2u : 1u;
    return (uint8_t)(b | (b >= 3u && (s->flags & SF_ACCENT) ? 8u : 0u));
}
/* the standard note strip (LANGUAGE.md 5a; ui_graph.c note_strip): a note's height is its pitch, the step's top note ranked 0..15 between
 * the lowest and the highest of the 16 shown, in the state's high nibble */
static uint8_t pv_top(const step_t *s, uint32_t first)   /* the pitch a step sounds, + 1 (0: none): its top note; an ARP SEQ part's (first) only note[0], the one it plays (seq.c arp_seq_notes) */
{
    uint32_t j, m = 0;
    if (s->time != ST_NOTE || !s->n)
        return 0;
    if (first)
        return (uint8_t)(s->note[0] + 1u);
    for (j = 0; j < s->n && j < 4u; j++)
        if (s->note[j] + 1u > m)
            m = s->note[j] + 1u;
    return (uint8_t)m;
}
static void pv_rank(uint8_t *bar, const uint8_t *top, uint32_t n)   /* the ranks into bar's high nibble (one pitch only: the middle) */
{
    uint32_t i, lo = 255u, hi = 0;
    for (i = 0; i < n; i++)
        if (top[i]) {
            lo = top[i] < lo ? top[i] : lo;
            hi = top[i] > hi ? top[i] : hi;
        }
    for (i = 0; i < n; i++)
        if ((bar[i] & 7u) >= 3u && top[i])
            bar[i] = (uint8_t)((bar[i] & 15u) | (hi > lo ? (top[i] - lo) * 15u / (hi - lo) : 8u) << 4);
}
/* The PATCH SLOTS (upreset.c, the slot layer): UP_SLOTS of them, slot k = its saved record, else the factory sound at memory place k. A slot is an address (records, MIDI, the editor), not the number shown */
static uint32_t slot_of(const track_t *t);         /* the slot t's sound is in, UP_SLOTS = none */
static uint32_t slot_home(const track_t *t);       /* .. where SAVE offers to write it: over the saved sound it is, else the next free U place; UP_SLOTS: the store is full */
static uint32_t slot_both(uint32_t pi);                /* .. with BOTH, each part its own */
static uint32_t slot_place(const track_t *t);      /* .. its place in the PATCHES list (PL_NONE: it is in none) */
static uint32_t sl_engine(uint32_t k);             /* slot k's engine, name, category: its record's, else its factory sound's */
static void sl_name(uint32_t k, char *b);
static uint32_t sl_cat(uint32_t k);
static int sl_fac(uint32_t k, uint32_t *e, uint32_t *fk);   /* the factory sound slot k falls back to (1: it has one) */
static int sl_load(uint32_t k);                    /* slot k -> the selected part (1 = loaded) */
static uint32_t up_gen;                      /* bumped on every patch store change (redraws) */
static void patch_save_do(uint32_t both);    /* SAVE held, OCT+: the sound over its slot (upreset.c) */
static char save_nm[13] __attribute__((section(".pool")));   /* the SAVE dialog's RENAME (ui_name.c NK_SAVE_NAME): the name the saved record gets; "" = the sound's own (cleared when SAVE is held, and after the save) */
static void patch_restore_do(uint32_t k);
static void patch_restore_all_do(void);      /* MENU > SYSTEM > DELETE ALL MY SOUNDS */
#include "favorites.c"
#include "category.c"                   /* sound categories: PRESETS > LIST */
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in a byte no engine uses (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.factory[15][30])
/* BASS MONO (fx.c bass_mono) is a sound setting of the music, the page MASTER's: song.bm (core.h G_BM), kept in the autosave, the project and the multis
 * (project.c byte 65, multi.c byte 5), not in the settings record. ([15][29], once the STYLE byte, is ECHO TO ROOM:
 * room_sync below.) ui_input copies song.bm to fx.c bm_sel every frame */
                                               /* (1: unused; an older record may hold it: keep it clear, never reused) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
#define PREF_ACCEL 4u                          /* MENU > KNOB ACCEL ON (#52): fast turns of wide values x2..x8 */
                                               /* (8: unused, USB audio is always at the default MASTER level; the bit stays in
                                                * the stored settings as it is, ignored: the record's size and layout do not change; never reused) */
                                               /* (16: unused, SELECT is no tempo: keep it clear) */
                                               /* (32: unused: the bit is ignored, never reused) */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_OFF 128u                  /* MENU > RESTORE LAST OFF: no autosave written, none
                                                * restored at power-on (project.c); clear in every older setting = ON */
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6: unused:
 * whatever it holds is ignored, never reused. Bit 7: MENU > SCALE LEDS OFF (ui_input.c scale_leds); clear in every
 * older setting and a new unit = AUTO, so the scale shows by itself (an old ON or OFF alike) */
#define ui_rec_prefs (favorites.factory[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS_OFF (0x80u << 8)
/* Three more two-valued MENU settings, bits of another byte no engine uses, saved with the settings; 0 in older
 * settings = today's behaviour (append-only, as ui_prefs): bit 0 SCOPE MIX (unused, see below),
 * bit 1 CONTROL > STEP PREVIEW ON (ui_input.c cursor_move), bit 2 CONTROL > CHORD ENTRY ADD
 * (ui_input.c seq_entry). Bit 3: unused, ignored, never reused. Bit 4: CPU METER OFF.
 * Bit 5: the first-start GUIDE seen (ui_guide.c; no MENU row, no editor id). Bit 6: MODE RECALL ON (multi.c project_load;
 * MENU > PANEL > MULTI LOAD SETS MODE). Bit 7: the one-time defaults applied (PREF_DEFAULTS, settings_persist.c settings_defaults).
 * Bit 0 (SCOPE MIX) is unused (the scope always draws OUT, after MASTER): ignored, kept as stored, never reused */
#define ui_prefs2 (favorites.factory[15][24])
#define PREF_X 0xFF0000u                       /* (menu_items.c MENU_FLAGS: a bit of ui_prefs2, << 16) */
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_MODE_RECALL (0x40u << 16)         /* CONTROL > MODE RECALL ON (multi.c project_load): a multi load also sets the MODE saved in it; clear in every older setting = OFF (a load leaves the MODE as it is) */
#define PREF_CPU_OFF (0x10u << 16)             /* DISPLAY > CPU METER OFF (ui_draw.c cpu bar under the battery); clear in every older setting = ON */
#define PREF_DEFAULTS (0x80u << 16)            /* the one-time change to the current defaults is done (settings_persist.c settings_defaults: KNOB ACCEL ON,
                                                * CLICK REC, USB SERIAL OFF where an older default was stored); clear in every older setting and on a new unit */
#define PREF_GUIDE_SEEN (0x20u << 16)          /* the first-start GUIDE was left (ui_guide.c); clear on a new unit and in every older setting (never
                                                * written by older builds): the guide shows once after the splash. Not a MENU_FLAGS row: MENU > SYSTEM > GUIDE only replays it */
#define GUIDE_N 5u                             /* .. its pages: SETUP 1/5, GUIDE 2/5 to 4/5, SETUP 5/5 (ui_guide.c) */
/* MENU > PANEL > HOME OPENS, the page the HOME button opens from another page and leaving the menu (go_main):
 * 0 LAST (the default, every older setting: B16, owner 2026-11-22), the HOME page shown last (MORPH at power-on), 1 MODE, 2 MORPH
 * (a stored 2, the old MIXER, read as MORPH before too); [15][2], a byte no engine uses, saved with the settings;
 * an unknown code (3, the old OVERVIEW) reads as LAST, kept as stored until HOME OPENS is changed. HOME tapped on HOME's
 * own pages goes round them as ever (home_tap). The settings byte [15][26] is kept as stored, read by nothing */
#define ui_home_pg (favorites.factory[15][2])
/* DUELL: the global SCALE, ROOT and OFF-SCALE KEYS (core.h): [15][3] bit 7 the format flag (0: an older blob or a new unit = CHROMATIC, SNAP: its
 * other bits, an older SCALE LINK and global scale, are not read), bit 6 PLAY (0 SNAP), bits 0-3 the scale (0 = CHROMATIC);
 * [15][4] the global root 0..11 (0 = C) */
#define ui_scale_set (favorites.factory[15][3])
#define ui_root_set (favorites.factory[15][4])
enum { HP_LAST, HP_MODE, HP_MORPH, HP_COUNT };   /* (a stored 3 reads as LAST) */
/* the very first start. project.c persist_boot raises it when the flash holds no valid settings (a new unit, stock firmware's
 * data or garbage in the sector, a flash erase) and main.c drops it again when an autosave was restored; ui_input.c first_boot_poll then
 * makes the start state: MODE LAYER and factory multi M01 loaded (VIOLET is the theme of a settings record that is not valid:
 * panel.c settings_init). Valid settings (any DUELL, Felucca blob) never raise it, so the next start is an ordinary one */
static uint8_t first_boot_pending;
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;   /* (LEVEL: LOW MID HIGH, MID stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)rp_get(RP_COUNTIN);
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_LEVEL ? (v == 1u ? 0u : v == 0u ? 1u : 2u) : v % 3u;
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* (favorites.factory[15][29]: ECHO TO ROOM, room_sync below) */
/* the MORPH's settings (SPEC 3.4 AMOUNT, 3.4a TARGET), kept with the settings (not the patch, not a project) in
 * two bytes no engine uses: [15][12] bit 7 TARGET BOTH (0 SELECTED; reserved, kept as stored and never read:
 * ALGORITHM's BOTH is not saved), bits 0-6 part 1's AMOUNT, [15][13] bits 0-6 part 2's
 * AMOUNT (bit 7 free, 0); an AMOUNT as 1 + its percent, 0 = the default (MORPH_AMOUNT_DEF, 15 %: every older setting, and the default
 * state writes nothing). An unknown code (> 101) reads as the default. The ends, seeds and faders are not kept
 * (ui_input.c morph_settings) */
#define ui_morph_set (&favorites.factory[15][12])
/* the MORPH SET page's SMART / ARP / PITCH (morph.c MC_WILD, MC_ARP, MC_PIT: bit 0 WILD = SMART off, bit 1 ARP ON,
 * bit 2 PITCH ON) in [15][8], a byte no engine uses: 0 = SMART, ARP OFF, PITCH OFF (the default: every older setting) */
#define ui_morph_cfg (favorites.factory[15][8])
/* the output MODE (core.h DM_*, SPEC 5b.1) in a byte no engine uses, kept with the settings: 0 SPLIT (the
 * default: every older setting), 1 STEREO, 2 LAYER; an unknown code reads as SPLIT and is kept as saved until the mode is
 * changed (ui_input.c mode_settings) */
#define ui_mode_set (favorites.factory[15][9])
/* the MODE page's (TIDE: the XFADE and SPLIT rows') KNOB 3..4 (core.h mix_xf, mix_split), two more bytes no engine uses, kept with the settings and in
 * each MULTI: [15][6] XFADE (0..100 %), [15][7] SPLIT (0 = OFF, 1..128 the note + 1, 129 MIDDLE). [15][5] is a SPARE byte,
 * neither read nor written (the settings record keeps its size and layout). 0 in every older setting = XFADE 0, SPLIT OFF (nothing changes);
 * an out-of-range byte reads as 0 / OFF and is kept as saved until the value is changed (ui_input.c mode_settings) */
#define ui_mix_xf (favorites.factory[15][6])
#define ui_mix_split (favorites.factory[15][7])
/* MENU > MIDI: the parts' MIDI channels (seq.c midi_pch), kept with the settings in two more bytes no engine uses: [15][0] part 1,
 * [15][1] part 2; 0 (every older setting) = the default, channel 1 for part 1 and 2 for part 2, else the channel 1..16 (an unknown code
 * reads as the default and is kept as saved until changed: midi_ch_get). Not in the MULTIs (the device's, like the clock) */
#define ui_midi_p1 (favorites.factory[15][0])
#define ui_midi_p2 (favorites.factory[15][1])
/* The ducker's MIDI setup (MENU > MIDI, DUCK 1/2; fx.c sc_midi, core.h SC_CH_DEF), the device's like the channels above: [15][14] part 1's channel, [15][15] its note, [15][16] part 2's channel, [15][17] its note
 * (bytes no engine uses; a value out of range reads as the default). 0 = the default (every older setting); a channel is stored 1 + 0..15, a note 1 + 0..127 (0 = ANY).
 * Not in a patch, a multi or the project: a load never touches them (ui_input.c sc_get / sc_put / sc_sync) */
#define ui_sc_set (&favorites.factory[15][14])
static const char *const DM_NAME[DM_N] = {"DUEL", "STEREO", "LAYER"};

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME)   /* the knob just turned: accent */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..24, four cards 28..72 (57 px at x 3 + 59 c),
 * the panel 76..198 (a SURF area; the graphs live in it), footer 202..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28                    /* the cards */
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
/* GRID layout (PAGES_V1_filter.png, env-lfo, engine; grid_on, ui_draw.c): the picture on top (rows 28..105), the four cards as a 2 x 2 grid of big values under it (rows 108..213),
 * the footer's second row only below them. The pages without the grid keep the four small cards and the tall panel. */
static uint8_t grid_on;                       /* 1 template 1 (part pages), 2 unused, 3 MODE, 4 MATRIX, 5 template 2 (ENGINE), 6 unused, 7 template 4 (MIXER), 8 unused (the list pages are template 9 area pages), 9 template 5 (SENDS), 10 template 7 (STEP: the big roll and four compact cards), 11 unused, 12 MODULES, 13 a module switched OFF, 14 template 8 (the CELL pages), 15 the ENGINE page of NOISE / GROUND: template 2's K1 row and template 8's cells, 16 template 9 (the AREA page: the knob-1 line, the big area rows 48 .. 149, one card row; ui_tokens.h UT_A_*, ui_draw.c area_rect; PERFORM through perf_pg, the QUICK SEQ layer, ARP 1/3 and 2/3, PARAMETER LOCKS, SEQUENCER, GLOBAL SCALE, CHORD, PATCHES, MULTIS, PATTERNS) */
static uint8_t perf_pg;                       /* the PERFORM page is on screen (set by ui_draw_page): its map starts at row 74 and is 112 rows tall, the footer's two hint lines take the rows under it */
#define Y_GRAPH (grid_on == 16 ? UT_A_GR_Y : perf_pg ? 74 : grid_on == 5 || grid_on == 15 ? UT_T2_GR_Y : grid_on ? 27 : 76)   /* the panel (15: the engine list in the top cell's place; 16: the area page's big area, tested before perf_pg: PERFORM is an area page now) */
#define H_GRAPH (grid_on == 16 ? UT_A_GR_H : perf_pg ? 112 : grid_on == 7 ? UT_T4_MUTE_Y + UT_T4_MUTE_H - 27 : grid_on == 5 ? UT_T2_GR_H : grid_on == 15 ? UT_T8E_H : TIDE_GRID3 ? 120 : grid_on ? 76 : 122)
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about + credits, 3 info (HOME held) */
    uint8_t guide;               /* the GUIDE's page shown (1..GUIDE_N), over everything but UPDATE MODE; 0 = none (ui_guide.c) */
    uint8_t guide_menu;          /* .. opened from MENU > SYSTEM > GUIDE (the bit untouched, back to the menu at its end) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[5];         /* MENU: the row last picked in each tab, from its first (ALGORITHM comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames after GLO + F4 TAP set the tempo (ui_input.c; the tempo is in the footer, ui_draw.c draw_foot) */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t save_t0;           /* SAVE press time (btn_hold: held = UNDO) */
    uint32_t fx_t0;             /* FX press time (btn_hold: held 0.7 s = PERFORM on / off, ui_perform.c perf_input) */
    uint8_t perf;               /* PERFORM is on (its page shown over ui.page: cur_page) */
    uint32_t perf_seen;         /* .. the PERFORM keys seen held last pass (a new press: its message) */
    uint8_t perf_rolls[2];      /* .. ROLL A / B presses done (perf_roll_n's count) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t svs;                 /* SAVE held (CF_SAVE_OVER): the slot the sound is written to (K1 picks it in the dialog) */
    uint8_t ppick;               /* SAVE > PATTERNS: the pattern picked (pat_count list index) */
    uint16_t ev_row;             /* SEQ > PARAMETER LOCKS (ui_events.c ev_*): the row selected (0 PLAY / CLEAR, 1 QUANTIZE, the
                                  * last + ADD; 1.2: up to EV_ROWS, past 255) */
    uint8_t ev_step, ev_id;      /* .. + ADD: the step and the parameter (or EV_CHANCE, EV_RATCH, EV_NUDGE, EV_VEL) it
                                  * adds on */
    uint16_t ev_keep;            /* .. the CHANCE / RATCH / NUDGE row being edited (its EVC code, 0 none): listed at its default */
    uint8_t ev_vel;              /* .. 1.5: the VEL rows shown (+ ADD VEL's SHOW / HIDE; off when the page is entered) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint8_t lock;                /* #83: the layer locked open by a double tap (LAYER_*), 0 = none (ui_layer.c) */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[48];
    char msg2[48];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][64];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    struct {                     /* the twist gestures (ui_input.c gesture_det): 0 MORPH ROLL, 1 PATCHES K3, 2 GLO MUTE 1, 3 GLO MUTE 2 */
        int8_t acc[TIDE_MG_N];   /* detents turned in this gesture, signed (a reversal starts anew); TIDE hook: 4 + GLIDE's */
        uint8_t fired[TIDE_MG_N];  /* the gesture fired: its further detents do nothing until the knob rests */
        uint32_t t[TIDE_MG_N];   /* fm1_ms of its last detent */
    } mg;
    uint8_t tap_n;               /* TEMPO's TAP (ui_input.c tempo_tap): the taps counted (at most 4), their fm1_ms times (a rest of 2 s starts anew) */
    uint32_t tap_t[4];
    uint8_t mset_seen[3], mset_ok, mset_dirty;   /* 4b: the MORPH settings bytes as last synced (morph_settings) */
    uint32_t mset_t;             /* .. fm1_ms of the last change not saved yet */
    uint8_t mix_seen[2], mix_ok; /* .. and the two of KNOB 2..3 (XFADE, SPLIT: left-aligned) */
    uint8_t play_go; uint32_t play_t0, play_last;  /* PLAY STOP: its press time | 1 while down and not fired; the last press (double press: ui_input.c play_hold) */
    uint8_t mode_seen, mode_ok;  /* the MODE's settings byte as last synced (mode_settings; its save: mset_*) */
    struct {                     /* MIDI LEARN (midi_learn.c; here, not loose globals: the audio ISR's data keeps its
                                  * layout and its cost, tests/target_budget.py) */
        uint8_t on;              /* MIDI LEARN is on */
        uint8_t pick, trk, id;   /* a parameter picked (1): its track and P_* id */
        volatile uint8_t io[2];  /* midi_control.c ml_arm, ml_heard */
    } ml;
} ui;
static __attribute__((noinline)) void ui_redraw(void) { ui.force = 1; }   /* the next frame redraws the whole screen (one call: smaller than the store written out at ~100 places) */

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_PROJ, CF_OVR_USER, CF_LOAD_PAT,
       CF_INIT_SOUND, CF_CLEAR_MOTION, CF_RESTORE_ALL, CF_OVR_PSLOT,
       CF_SAVE_OVER, CF_ERASE_ALL, CF_HOLD_PSLOT, CF_HOLD_MULTI, CF_CLEAR_LEARN };   /* ui.confirm: the clears; SAVE over a used slot (CF_OVR_PROJ: a MULTI); a
                          * pattern over the user's steps; MENU > SYSTEM > DELETE ALL MY SOUNDS (CF_RESTORE_ALL), MENU > AUDIO > INITIALIZE SOUND, MENU > MIDI > CLEAR LEARNED; PATTERNS: SAVE over a used slot;
                          * one; CF_ERASE_ALL: MENU > SYSTEM > ERASE DATA (opened in the menu, drawn over it; erase_data.c); SAVE held: the sound over a patch slot (CF_SAVE_OVER, confirm_trk the part, 2 both; ui.svs the slot, K1 picks it);
                                                   * SAVE held on PATTERNS / MULTIS: the slot picked over itself under its own name (CF_HOLD_PSLOT / CF_HOLD_MULTI) */

/* MENU > DISPLAY > SCREEN OFF: after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default), 5, 15, 30, 60 minutes, kept in a byte no engine uses, saved
 * with the settings (SCR_CODE). A 0 saved by an older build (30 MIN there, stored value ^ 3) reads as NEVER (a panel dark for good
 * is a bug, see lcd.c lcd_power); the other codes are kept, 30 MIN is 4. Unknown codes read as NEVER.
 * Input is the panel's only: a button or key held or pressed, a knob turned (not MIDI or the editor; MASTER, an
 * analogue pot, does not keep it on but wakes it). The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no
 * value, until everything is let go and the knobs rest for SCR_EAT_MS. A dialog, the count-in and the UPDATE MODE
 * countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN, the backlight and the LEDs off: hal/fm1_standby.h) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.factory[15][27])
/* MENU > ANIM IDLE (menu_items.c, ui_input.c idle_leds): bit 0, the LEDs' idle animation, in a
 * byte no engine uses, kept with the settings; 0 in every older setting = off. The other bits: 0 (room for a delay) */
#define ui_idle (favorites.factory[15][10])
/* GLO > MODULES (core.h MODS_*): bits 1..4 of the same byte, ARP SEQ SENDS PART FX, a SET bit = that module OFF. Every older
 * record has them clear (settings_persist.c settings_defaults clears bits 1..7 of an older record once: nothing wrote them before), so a
 * new unit, ERASE DATA and any older setting read all four ON. A device setting: no patch, multi or project holds it. Bits 5..7 stay free.
 * mods_apply copies them to the audio side every frame (ui_input; an import or an editor restore takes effect there too); a change made
 * on the page is saved ~2 s later (morph_settings' timer, ui.mset_dirty) */
#define MODS_SHIFT 1u
/* MENU > PANEL > PERF LEAVE (FADE / KEEP): bit 5 of the same byte, set = KEEP. FADE (the default, a clear bit: a new unit, ERASE DATA and every
 * older record, settings_defaults clears bits 1..7 once): leaving PERFORM, and a sound / multi load, glide PERFORM's live SPACE and KILL back to neutral
 * (ui_perform.c perf_fade_*); KEEP: they stay as they are. A device setting, never in a patch or multi */
#define PERF_KEEP_BIT 0x20u
/* MENU > DISPLAY > NOTES LEFT (ON / OFF): bit 0 of the settings record's byte [15][23] (an unused byte, see settings_persist.c), set = OFF; a clear bit (a new unit,
 * ERASE DATA, every older record) = ON, the default. ui_draw.c draws the notes left of each part in the header's left corner while it is ON. A device setting, never in a patch or multi */
#define ui_notes_off (favorites.factory[15][23])
#define NOTES_OFF_BIT 0x01u
static uint32_t notes_show_on(void) { return (ui_notes_off & NOTES_OFF_BIT) == 0u; }
#if DUELL_VELO
#define KEYVEL_ON_BIT 0x40u         /* MENU > PANEL > KEY VELOCITY ON (sense.c sense_enable); bit 6 of the same byte, set = ON: a clear bit (a new unit, ERASE DATA, every older record) = OFF, the default */
/* MENU > PANEL > AFTERTOUCH ON / OFF, on its own line (sense.c sense_at_enable): bit 7 of the same byte, set = OFF; a clear bit (a new unit, ERASE DATA,
 * every older record) = ON, the default (KEY VELOCITY is OFF by default). Aftertouch is the matrix source AT; with the line OFF the keys send no channel pressure, KEY VELOCITY is unaffected */
#define AFTERT_OFF_BIT 0x80u
static uint32_t keyvel_on(void) { return (ui_idle & KEYVEL_ON_BIT) != 0u; }
static uint32_t aftert_on(void) { return (ui_idle & AFTERT_OFF_BIT) == 0u; }
/* The two lines are OFF plus 5 ON types, SOFTER SOFT NORMAL HARD HARDER (sense_cal.h SC_TYPE_EXP_Q8). The ON / OFF is in the two bits above, so an
 * older record reads: OFF = OFF, ON = NORMAL. The type is in the byte [15][22] (0 = NORMAL, the default): bits 0..2 the
 * KEY VELOCITY type + 1, bits 3..5 the AFTERTOUCH type + 1 (stored 0 = NORMAL, 1..5 = SOFTER .. HARDER; anything above 5 reads as NORMAL: settings_persist.c clears it). A device
 * setting, never in a patch or multi. The menu value is 0 = OFF, 1..5 = SOFTER .. HARDER */
#define ui_sense_type (favorites.factory[15][22])
static uint32_t keyvel_type(void) { uint32_t t = ui_sense_type & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
static uint32_t aftert_type(void) { uint32_t t = (ui_sense_type >> 3) & 7u; return t && t <= SC_TYPE_N ? t - 1u : SC_TYPE_NORMAL; }
#endif
static uint32_t perf_keep(void) { return (ui_idle & PERF_KEEP_BIT) != 0u; }
static uint32_t mods_get(void) { return ((uint32_t)ui_idle >> MODS_SHIFT) & MODS_ALL; }
/* The ARP and SEQ cards have OFF, FOLLOWS PATCH (the default) and KEEPS RUNNING. OFF is the MODULES bit above; KEEPS RUNNING is a bit of its own in the byte
 * [15][23] (bit 1 ARP, bit 2 SEQ; bit 0 is NOTES LEFT): set = KEEPS RUNNING while the module is not OFF. The document proposed the bits 6 and 7 of [15][10], but they are KEY VELOCITY and AFTERTOUCH
 * (below, DUELL_VELO builds). A clear bit (a new unit, ERASE DATA, every older record) = FOLLOWS PATCH. A device setting: no patch, multi or project holds it */
#define ui_runkeep (favorites.factory[15][23])
#define RUNKEEP_SHIFT 1u
/* MENU > SYSTEM > USB AUDIO (OFF / ON; usb.c usb_audio_switch, menu_items.c usb_serial_apply): bits 3..7 of the same byte [15][23]: the top five bits are a tag (UAUD_TAG, 10100)
 * and the setting is the tag with bit 3 (UAUD_ON) set. Anything else, which includes a new unit, ERASE DATA and EVERY older record (no tag), reads OFF, the default (the
 * USB audio input is off unless it is turned on; MIDI, and with it the editor, always work). The tag keeps bytes an older record carried in these bits
 * from turning it on. A device setting: no patch, multi or project holds it. The other writers of the byte keep bits 3..7 (NOTES LEFT, KEEPS RUNNING) */
#define UAUD_TAG 0xA0u
#define UAUD_ON 0x08u
static uint32_t usb_audio_get(void) { return (ui_runkeep & 0xF8u) == (UAUD_TAG | UAUD_ON); }
static uint32_t mods_keep_get(void) { return ((uint32_t)ui_runkeep >> RUNKEEP_SHIFT) & 3u; }
static void mods_apply(void)
{
    static uint8_t seen;                               /* (NOTES as this saw it last: a change by the MENU, the editor or a restored backup) */
    if (seen != notes_box) {
        seen = notes_box;
        scale_gen++;                                   /* (the scale acts, or reads CHROMATIC: seq.c rebuilds what the arp holds) */
        if (seen)
            song.rec = rec_wait = 0;                   /* (nothing records: REC is not there to end it) */
        ui_redraw();
    }
    mods_off = (uint8_t)(mods_get() | (notes_box ? MODS_ARP | MODS_SEQ : 0u));   /* (NOTES BOX: the arp and the steps rest, whatever their switches say; the switches are kept) */
    mods_keep = (uint8_t)(mods_keep_get() & ~(mods_get() & 3u));   /* (OFF wins: a module that is OFF keeps nothing) */
}
/* the card k's value (0 ARP, 1 SEQ): 0 OFF, 1 FOLLOWS PATCH, 2 KEEPS RUNNING */
static uint32_t mods_run_get(uint32_t k)
{
    if ((mods_get() >> k) & 1u)
        return 0;
    return (mods_keep_get() >> k) & 1u ? 2u : 1u;
}
static void mods_put(uint32_t bit, uint32_t off)       /* bit: MODS_*; off 1 / 0 */
{
    uint32_t m = off ? mods_get() | bit : mods_get() & ~bit;
    if (m == mods_get())
        return;
    ui_idle = (uint8_t)((ui_idle & ~(MODS_ALL << MODS_SHIFT)) | m << MODS_SHIFT);
    mods_apply();
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
    ui_redraw();
}
static void mods_run_put(uint32_t k, uint32_t v)       /* k 0 ARP, 1 SEQ; v as mods_run_get */
{
    uint8_t kb = (uint8_t)(1u << (RUNKEEP_SHIFT + k)), nb = (uint8_t)(v == 2u ? ui_runkeep | kb : ui_runkeep & ~kb);
    if (nb != ui_runkeep) {
        ui_runkeep = nb;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    mods_put(1u << k, v == 0u);
    mods_apply();
    ui_redraw();
}
/* the page's cards, K1..K4 = bits 0..3 (MODS_ARP SEQ SENDS PFX): names, icons. A module OFF hides its cards (ui_draw.c card_hidden_vp); MODS_FULL
 * is the header's line for the PLAY button, which still runs the clock */
static const char *const MODS_NAME[4] = {"ARP", "SEQ", "SENDS", "PART FX"};
static const char *const MODS_FULL[4] = {"MODULES: ARP OFF", "MODULES: SEQ OFF", "MODULES: SENDS OFF", "MODULES: PART FX OFF"};
/* the module a parameter belongs to (MODS_*; 0: none): glob a song.g id, else a part's. SENDS: the three sends and the CHORUS, DELAY 1/2,
 * 2/2 and REVERB pages' globals; PART FX: DIST, INSERT, EQ, DUCK (its MIDI channel and note are the device's: MENU > MIDI); ARP: the arp's nine; SEQ: the
 * steps' DIV and SWING (they only time the playback; LEN and GATE also serve the editing and STEP PREVIEW) */
static uint32_t mods_of(uint32_t glob, uint32_t id)
{
    if (glob) {
        switch (id) {
        case G_CRATE: case G_CDEPTH: case G_DTIME: case G_DFDBK: case G_DCOLOR: case G_DMIX: case G_PINGSPREAD:
        case G_DMRATE: case G_DMDEP: case G_DMODE: case G_DCLFO: case G_RTYPE: case G_RSIZE: case G_RDAMP: case G_RLOCUT: case G_SHPITCH: case G_SHMOD: case G_ER: case G_KD:
            return MODS_SENDS;
        default:
            return 0;
        }
    }
    switch (id) {
    case P_CHOR: case P_DLY: case P_REV:
        return MODS_SENDS;
    case P_DIST: case P_ITYPE: case P_IA: case P_IB: case P_IC: case P_IMIX:
    case P_EQLF: case P_EQLG: case P_EQMF: case P_EQMQ: case P_EQMG: case P_EQHF: case P_EQHG:
    case P_DKSRC: case P_DKRATE: case P_DKTHR: case P_DKDEP: case P_DKATK: case P_DKRLS: case P_DKCRV:
        return MODS_PFX;
    case P_AMODE: case P_ARATE: case P_AOCT: case P_AGATE: case P_ASWING: case P_APROB: case P_AHOLD: case P_AORDER: case P_ATGT:
        return MODS_ARP;
    case P_SDIV: case P_SSWING:
        return MODS_SEQ;
    default:
        return 0;
    }
}
/* the module that hides a card now (MODS_*; 0: a live card): t the part (0: id is a song.g id). The arp's cards: every one with ARP OFF, or
 * with SEQ OFF on a part whose MODE is SEQUENCER (its arp plays the steps); HOLD only while it holds ARP (no chord to keep: no latch; OFF
 * and ALL act as ever) */
static uint32_t mods_fade(const track_t *t, uint32_t id)
{
    uint32_t b = mods_of(!t, id);
    if (b == MODS_ARP) {
        if (id == P_AHOLD && t->p[P_AHOLD] != 1)
            return 0;
        if (mods_off & MODS_ARP)
            return MODS_ARP;
        return (mods_off & MODS_SEQ) && t->p[P_AMODE] == AM_SEQ_ID ? MODS_SEQ : 0u;
    }
    return mods_off & b;
}
/* .. of a card's value pointer (a part's p[] or song.g[]): the module that hides it, or 0 */
static uint32_t mods_fade_vp(const int16_t *vp)
{
    uint32_t k;
    if (!vp)
        return 0;
    if (vp >= song.g && vp < song.g + G_COUNT)
        return mods_fade(0, (uint32_t)(vp - song.g));
    for (k = 0; k < NLIVE; k++)
        if (vp >= trk[k].p && vp < trk[k].p + P_COUNT)
            return mods_fade(&trk[k], (uint32_t)(vp - trk[k].p));
    return 0;
}
/* The module (MODS_*) whose switch in GLO > MODULES is OFF and whose function page pg is: such a page shows only a notice (ui_graph.c graph_off) and every knob of it jumps to MODULES
 * (ui_input.c off_knob); 0 for every other page and while the module is on. ARP: the ARP pages; SEQ: STEP, PARAMETER LOCKS, PATTERNS; SENDS: CHORUS + STEREO in DUEL (else its BASS MONO and WIDTH stay), DELAY 1/2, 2/2, REVERB, SHIMMER,
 * the part's SEND FX; PART FX: the part's FX, INSERT, EQ, DUCK pages (the quick layers ARP and SEQ: off_layer, ui_draw.c) */
static uint32_t off_module(const page_t *pg)
{
    uint32_t b = 0;
    if (pg->scope == SC_PERF)
        return 0;
    if (pg->fam == FAM_GLO && pg->scope == SC_GLOBAL)
        b = mods_of(1, pg->id[0]) == MODS_SENDS && !(pg->id[2] == G_BM && duell_mode != DM_SPLIT) ? MODS_SENDS : 0u;
    else if (pg->fam == FAM_FX && pg->scope == SC_TRACK)
        b = MODS_PFX;
    else if (pg->fam == FAM_ARP)
        b = MODS_ARP;
    else if (pg->fam == FAM_SEQ)
        b = MODS_SEQ;
    else if (pg->graph == GR_PATS)
        b = MODS_SEQ;
    return mods_off & b;
}
#define SCR_DEF 0u                                     /* NEVER */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (older builds stored 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: an older build's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
static uint32_t scr_master(void)                       /* MASTER was turned in the dark (hal/fm1_standby.h) */
{
#ifdef FM1_SBY_PERIOD
    uint32_t k = fm1_sby_knob;
    fm1_sby_knob = 0;
    return k;
#else
    return 0;
#endif
}
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved | scr_master())
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui_redraw();
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
static const page_t *cur_page(void) { return page_over ? page_over : ui.perf ? &PERF_PAGE : &PAGES[ui.page]; }
/* PERFORM (ui_perform.c) ends: every way off its page (another page, HOME, the menu's HOME) comes here; FILTER back to its
 * neutral place (SPACE and DEPTH stay) */
/* PERF LEAVE (MENU > PANEL; ui.c perf_keep): FADE (default) glides PERFORM's two live values, SPACE (perf_space) and KILL (perf_filt),
 * to 0 when PERFORM is left and when a sound or multi is loaded: one step (1 of 200) every 4 ms, so at most 0.4 s from the ends, in a smooth
 * line (SPACE's own glide in fx.c and KILL's ramps in perform.c follow it: no click). SPACE is also the MIXER's third card: it is faded only
 * if PERFORM moved it (perf_sp_live: turned while PERFORM was on; a multi load always), so a SPACE set on the MIXER alone stays when PERFORM
 * is merely opened and left. At 0 both stages are idle again: the output is bit for bit the patch's own. KEEP: nothing happens. DEPTH
 * (it sounds only with a key held) and MORPH (the sound's own fader) are no live values of this kind and are left as they are */
static uint8_t perf_fading, perf_sp_live;
static uint32_t perf_ft;
static void perf_fade_begin(uint32_t all)
{
    if (perf_keep())
        return;
    if (all)
        perf_sp_live = 1;
    if (perf_filt || (perf_sp_live && perf_space)) {
        if (!perf_fading)
            perf_ft = fm1_ms;
        perf_fading = 1;
    } else {
        perf_sp_live = 0;
    }
}
static int8_t perf_toward0(int8_t v, int32_t n) { return (int8_t)(v > 0 ? (v > n ? v - n : 0) : (v < -n ? v + n : 0)); }
static void perf_fade_step(void)
{
    int32_t n;
    if (!perf_fading)
        return;
    if (perf_keep()) {                                  /* (switched to KEEP meanwhile: stays where it is) */
        perf_fading = 0;
        return;
    }
    n = (int32_t)((fm1_ms - perf_ft) / 4u);
    if (!n)
        return;
    perf_ft += (uint32_t)n * 4u;
    if (n > 200)
        n = 200;
    perf_filt = perf_toward0(perf_filt, n);
    if (perf_sp_live)
        perf_space = perf_toward0(perf_space, n);
    if (!perf_filt && (!perf_sp_live || !perf_space)) {
        perf_fading = 0;
        perf_sp_live = 0;
    }
}

static void perf_off(void)
{
    if (!ui.perf)
        return;
    ui.perf = 0;
    perf_fade_begin(0);                                /* (FADE: SPACE, if PERFORM moved it, and KILL glide to neutral; KEEP: they stay) */
    ui_redraw();
}
static void perf_cards(void);                         /* (ui_perform.c: the PERFORM page's parts, drawn by ui_draw.c and ui_graph.c) */
static void graph_perf(void);
static void space_turn(uint32_t role, int32_t s);      /* (ui_perform.c: SPACE, PERFORM's K2 and the MIXER's K3) */
static void space_card(uint32_t col);
static uint32_t perf_sig(void);
static int perf_foot(char *l, char *r);
static uint32_t perf_key_leds(uint32_t *mid);
static void perf_input(uint32_t pressed, uint32_t now, uint32_t lay);   /* (ui_perform.c: ui_input's) */
static void perf_knob(uint32_t slot, int32_t s);
static void perf_presets(int32_t s);
static void presets_turn(int32_t s);


/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_RES, LAYER_GLO, LAYER_EDIT, LAYER_SEQ, LAYER_REC,
       LAYER_LFO, LAYER_ENV, LAYER_ARP,               /* the QUICK EDIT layers of LFO, ENV, ARP (the keys stay notes) */
       LAYER_N };
static uint32_t off_layer(uint32_t l) { return l == LAYER_ARP ? (mods_off & MODS_ARP) : l == LAYER_SEQ ? (mods_off & MODS_SEQ) : 0u; }
static void draw_layer(void);
static int glo_pg(void);                              /* (ui_layer.c: GLO's main page shown) */
static uint32_t midi_ch_get(uint32_t k);              /* (below: part k's MIDI channel, 0..15) */
static const char *layer_head(void);
static int layer_locked(void);
static void layer_foot_title(char *nm, char *ct);   /* the footer's page name and number for a layer (ui_layer.c) */
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

/* a page about the notes the unit plays by itself (ARP, STEP, PARAMETER LOCKS, SCALE, CHORD, PATTERNS): with MENU > MIDI > NOTES on BOX it is not in the page order */
static int page_notes(const page_t *pg) { return pg->fam == FAM_ARP || pg->fam == FAM_SEQ || pg->fam == FAM_SCL || pg->graph == GR_PATS; }
static int page_twin_sub(uint32_t i) { return PAGES[i].vis == VIS_TWIN; }   /* TWIN MOD, TWIN CHAIN: the pages that exist only while filter 2's TYPE is not OFF */
static int page_empty(const page_t *pg);              /* (ui_draw.c: a CELL page with no card to show) */
/* Whether PAGES[i] is in the page order: a page that would show no card at all is not (DUCK 2/2 with SOURCE OFF; DUCK 1/2 and 2/2 of the part the other part ducks), and
 * a page with a rule (page_t.vis) only while it holds. The page buttons, SELECT and the footer's count skip the others, as a hidden control */
static int page_visible(uint32_t i)
{
    const page_t *pg = &PAGES[i];
    if (page_empty(pg) || (notes_box && page_notes(pg)))
        return 0;
    switch (pg->vis) {
    case VIS_SHIM:
        return song.g[G_RTYPE] == 3;
    case VIS_UFILT:
        return ENGINES[TSEL->eng_req % NENGINES]->ufilt;
    case VIS_TWIN:
        return twin_on(TSEL);
    case VIS_E7: {                                    /* EDIT 2 holds the engine's eighth card: only where the engine has one (ANALOG, NOISE, WAVE, WHEEL: none) */
        const char *l = track_desc(TSEL, pg_id(pg, 0))->label;
        return l && l[0] && l[0] != '-';
    }
    case VIS_ATGT:
        return ENGINES[eng_idx(TSEL->eng_req)]->atgt != ATG_NONE;
    case VIS_FM6:
        return TSEL->eng_req % NENGINES == ENGI_FM6;
    case VIS_M5:
        return TSEL->p[P_M4SRC] != 0;
    default:
        return 1;
    }
}

/* The pages with a controller of their own, by scope: one row each (the plain parameter pages have none). A new such page adds its row here and nowhere else.
 *   hot   the knobs (bit k) whose turn lights their column
 *   grid  the layout template ui_draw.c draws it with (0: by the generic rules there)
 *   knob  what the four knobs do (edit_param); 0: the page's own rules in edit_param
 *   reset what OCT- held + a knob does (knob_reset): 0 = nothing; the handlers are in ui_input.c */
typedef struct {
    uint8_t scope, hot, grid;
    void (*knob)(uint32_t slot, int32_t steps);
    int (*reset)(uint32_t k);
} scope_ops_t;
static void morph_knob(uint32_t slot, int32_t s);      /* (ui_input.c) */
static void mode_knob(uint32_t slot, int32_t s);
static void test_knob(uint32_t slot, int32_t s);
static void scale_knob(uint32_t slot, int32_t steps);
static void mods_knob(uint32_t slot, int32_t steps);
static void step_edit(uint32_t slot, int32_t steps);
static void glo_knob(uint32_t k, int32_t s);
static int reset_morph(uint32_t k);
static int reset_perf(uint32_t k);
static int reset_scale(uint32_t k);
static int reset_midi(uint32_t k);
static int reset_mods(uint32_t k);
static int reset_glo(uint32_t k);
#if DUELL_TEST_MODE
#define TEST_KNOB test_knob                            /* (MENU > SYSTEM > TEST; a release has no TEST page) */
#else
#define TEST_KNOB 0
#endif
static const scope_ops_t SCOPE_OPS[] = {
    {SC_MORPH, 0x0Fu, 1, morph_knob, reset_morph},     /* HOME's MORPH (MORPH SET: K4 has no card) */
    {SC_PERF, 0x0Fu, 0, perf_knob, reset_perf},
    {SC_TEST, 0x0Fu, 0, TEST_KNOB, 0},
    {SC_SCALE, 0x07u, 1, scale_knob, reset_scale},     /* K1 SCALE, K2 ROOT, K3 OFF-SCALE; K4 is an empty column */
    {SC_MODS, 0x0Fu, 12, mods_knob, reset_mods},
    {SC_GMIX, 0x0Fu, 0, glo_knob, reset_glo},          /* GLO's MIXER: LEVEL 1, LEVEL 2, PAN 1, PAN 2 */
    {SC_STEP, 0x0Fu, 0, step_edit, 0},
    {SC_TIDE, 0x0Fu, 0, tide_knob, tide_reset},        /* TIDE hook (TIDE, TIDE LIST; tide_ui.c) */
};
static const scope_ops_t *scope_ops(uint32_t scope)
{
    uint32_t i;
    for (i = 0; i < sizeof SCOPE_OPS / sizeof SCOPE_OPS[0]; i++)
        if (SCOPE_OPS[i].scope == scope)
            return &SCOPE_OPS[i];
    return 0;
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar, over the page title: a + b */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui.msg2[0] = 0;
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* A redraw of the SAME page and layout whose values changed (a patch load, the TYPE, the fader's colour): force = 2. Everything is drawn again but the BG
 * between the strips and cards is NOT filled first (ui_draw.c draw_frame): that fill went to the panel before the cards and the picture landed on it, and the whole
 * body blinked on every change. Any other reason (a page, a layer, a dialog, a theme with a new background) sets force = 1 and still fills; 1 wins over 2 */
/* MENU > COLOR's theme, applied at most every 100 ms: a theme repaints the whole screen, 57,600 px over the
 * 12 MHz SPI (~77 ms), so a turn through the themes queued one repaint a step. menu_items.c marks it due, ui_draw.c ui_draw applies it; the last one always lands */
static struct {
    uint32_t t;                              /* (fm1_ms when a theme was last applied) */
    uint8_t due;
} pal_q __attribute__((section(".pool")));   /* (zero-initialised, outside .data / .bss: the RAM rule's headroom is full) */
static void ui_refresh(void)
{
    if (!ui.force)
        ui.force = 2;
}
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */
/* a part on an unavailable engine (a stored SAMPLE / GRAIN / SLICE sound, silent; ui_input.c gone_notice): NO ENGINE (fits the
 * header's 130 px after the icon) */
#define MSG_NO_ENGINE MSG_NOFILE "NO ENGINE"
/* a message drawn as the page title (ui_draw.c head_title_msg: T Bold 15, the title's baseline), marked by its first byte: MIDI program change of
 * a sound into part 1 / part 2 ("#NN NAME" in the part's colour, with the part's arrow), or plain (the title's white, no arrow: a multi's LOADED) */
#define MSG_PC1 "\x02"
#define MSG_PC2 "\x03"
#define MSG_TITLE "\x04"

/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}


/* parameter locks: the parameter of the engine's control k (HOME's four, ENGINES[].knob) if it can be locked, 0xFF = none.
 * PARAMETER LOCKS' + ADD starts on this (ui_events.c ev_fix) */
static uint32_t lock_id(uint32_t k)
{
    uint32_t id = ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    return id < 256u && motion_param(id) && mod_lock_ok(TSEL, id) ? id : 0xFFu;   /* (only what the matrix offers for this part now) */
}

static uint8_t pl_pend_on;                       /* a cursor place waits for its load (K1 on PATCHES, PRESETS on any page, accelerated: pl_step below) */
static void ev_enter(void);
static void page_entered(void)
{
    const page_t *pg;
    perf_off();                                  /* (a page entered: PERFORM is over) */
    pg = cur_page();
    if (pg->graph == GR_EVENTS)      /* PARAMETER LOCKS: + ADD on the SEQ cursor's step */
        ev_enter();
    song.seq_mode = pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = 0;
    pl_pend_on = 0;
    ui_redraw();
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->probability = 0;
}

/* LEN: a NOTE step's length on the piano roll is the step and the TIE steps after it
 * (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer: the steps after it
 * become clean TIEs (a REST or an empty step; it stops at the next step holding notes, a REST's kept ones too,
 * which stays, and at LEN);
 * shorter: its last TIEs become RESTs (step_clear). The steps' locks stay. Returns the length it got */
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--)
        step_clear(&t->step[i + n - 1u]);
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        step_clear(&t->step[i + n]);
        t->step[i + n].time = ST_TIE;
    }
    return n;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* a page button tapped (SEQ: STEP <-> PARAMETER LOCKS, GLO: CLOCK, SAVE: PATCHES PATTERNS MULTIS TOOLS, SPEC 3.6;
 * HOME: home_tap). From another
 * family the family's page shown last; one that is not the family's (a page that moved), or not shown for this track, gives the family's first */
static uint32_t page_next(int32_t dir)              /* the family's next (dir > 0) / previous visible page, wrapping */
{
    uint32_t n, i = ui.page, fam = cur_page()->fam;
    for (n = 0; n < NPAGES; n++) {
        i = dir > 0 ? (i + 1u) % NPAGES : (i + NPAGES - 1u) % NPAGES;
        if (PAGES[i].fam == fam && page_visible(i)) break;
    }
    return i;
}
static void open_family(uint32_t fam)
{
    if (cur_page()->fam == fam) {          /* same button again: next page */
        ui.page = (uint8_t)page_next(1);
    } else {
        /* the family's page shown last (B16: SAVE too, its list where it was: the cursors are kept). SAVE from the sequencer (SEQ's
         * pages) opens PATTERNS, and the first SAVE after power-on the page that fits the output MODE: LAYER the MULTIS, SPLIT and
         * STEREO the PATCHES. SELECT moves between the four */
        uint32_t i = ui.fam_last[fam], want = cur_page()->fam == FAM_SEQ ? GR_PATS : duell_mode_req == DM_LAYER ? GR_SLOTS : GR_BROWSE;
        if (fam == FAM_SAVE && (want == GR_PATS || !i))
            for (i = 0; i < NPAGES && PAGES[i].graph != want; i++) ;
        ui.page = (uint8_t)(i && i < NPAGES && PAGES[i].fam == fam && page_visible(i) ? i : page_first(fam));
    }
    ui.fam_last[fam] = ui.page;
    page_entered();
}

/* The main page. HOME's round is MORPH, MORPH SET, MODE (FAM_TRK's pages, in PAGES order; the MIXER is GLO's); a tap of HOME from another page and leaving the menu open the page
 * MENU > PANEL > HOME OPENS says (ui_home_pg: LAST, the HOME page shown last, unless changed); power-on MORPH (none shown yet) */
static void go_main_to(uint32_t want)
{
    uint32_t i = ui.fam_last[FAM_TRK];
    ui.page = (uint8_t)(want == HP_LAST && i && i < NPAGES && PAGES[i].fam == FAM_TRK && page_visible(i) ? i : page_first(FAM_TRK));
    for (i = 0; want == HP_MODE && i < NPAGES; i++)
        if (PAGES[i].fam == FAM_TRK && page_visible(i) && TIDE_HOME_MODE(&PAGES[i])) {   /* TIDE hook */
            ui.page = (uint8_t)i;
            TIDE_PICK_MODE();
            break;
        }
    ui.fam_last[FAM_TRK] = ui.page;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    page_entered();
}
static void go_main(void) { go_main_to(ui_home_pg < HP_COUNT ? ui_home_pg : HP_LAST); }

/* The SELECT knob (SPEC 1.2): the previous / next sub-page of the screen shown, wrapping: the family's pages, the order
 * its button's taps go round (open_family). HOME's round: its pages, round (SELECT right from MODE goes to MORPH, left from MORPH to MODE) */
static void page_select(int32_t dir)
{
    uint32_t i;
    if (ui.perf)                                      /* PERFORM: one page, no other to turn to (a stray turn never ends it) */
        return;
    if (cur_page()->fam == FAM_TRK) {
        uint8_t pg[8];
        uint32_t m = 0, at = 0;
        for (i = 0; i < NPAGES && m < sizeof pg; i++)
            if (PAGES[i].fam == FAM_TRK && page_visible(i))
                pg[m++] = (uint8_t)i;
        if (!m)
            return;
        for (i = 0, at = 0u; i < m; i++)
            if (pg[i] == ui.page)
                at = i;
        at = (at + (dir > 0 ? 1u : m - 1u)) % m;
        ui.page = pg[at];
        ui.fam_last[FAM_TRK] = ui.page;
        page_entered();
        return;
    }
    i = page_next(dir);
    if (i != ui.page) {
        ui.page = (uint8_t)i;
        ui.fam_last[PAGES[i].fam] = ui.page;
        page_entered();
    }
}

/* HOME tapped: from another page the one HOME OPENS says (go_main: LAST, the HOME page shown last); on HOME's pages the next one,
 * FAM_TRK's in PAGES order, and from the last MORPH again. Held: the menu (ui_input) */
static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (cur_page()->fam != FAM_TRK) {
        go_main();
    } else if (i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);                         /* (on HOME's page again: the next one) */
    } else {
        go_main_to(HP_MORPH);                         /* (the last page, MIXER: round to MORPH) */
    }
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n)
            return 0;
    return 1;
}

/* One-step UNDO of a load. A sound load (a factory or user preset, an engine jump, TOOLS INIT, the
 * editor's PRESET / G_ENGSEL / UP_LOAD) changes the sound only; a pattern load (SAVE > PATTERNS) changes
 * the steps and the pattern parameters only. Each first copies the track as it was; OCT- held and the PRESETS knob turned
 * (ui_input.c load_undo_gate) swaps back what the loads changed (held again: the loads again), so steps recorded after a sound
 * load, or a sound edited after a pattern load, stay as they are. One copy for all tracks: the last
 * load wins. Loads in a row on one track with nothing changed in between (the PRESETS knob through the
 * list, one pattern after the other, an editor audition) keep the copy from before the first, so the
 * undo goes back past the whole browse. Not snapshotted: power-on, projects.
 * A lock or automation edit by hand (a step held and a knob turned, a step's locks cleared, SEQ > PARAMETER LOCKS)
 * takes the copy too (UNDO_MOT: the undo puts the track's motion back, the sound and the steps stay; motion_undo_take).
 * A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c motion_sound_loaded);
 * a pattern load drops it all (the steps it was on are gone) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4, UNDO_ENG = 8 /* (with UNDO_SOUND: an engine change, no sound load: no PERFORM fade, no pending place) */,
       UNDO_NOFAR = 16 /* (every load since the copy left DISTANCE alone, a pattern's or one with pc_far: so does the undo) */,
       UNDO_ARP = 32 /* (a load since the copy set the arp and the chord keys, ds_arp: so does the undo) */,
       UNDO_SEQ = 64 /* (a load since the copy gave a sound's SEQ pattern back or brought one, upreset.c: the undo exchanges the two sounds' patterns, never the part's own) */ };
/* A saved sound may bring a SEQ pattern of its own (upreset.c ds_seq_lend): steps 1..16 and LEN DIV SWING GATE QUANTIZE. While it is on the part, lent_was[] holds the part's own */
#define LENT_NS 16u
static const uint8_t LENT_ID[5] = {P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_SQNT};
typedef struct {
    step_t st[LENT_NS];
    int16_t q[5];
    uint8_t on;                  /* the part plays a sound's pattern, and these are its own, put aside */
    uint32_t sig;                /* lent_sig of the sound's pattern as it came: another one now = edited, the player's from there on */
} lent_t;
static lent_t lent_was[NSHOWN];
/* the eight engine values the last ENGINE change left behind (engine_change): going back to that engine brings them back; a sound load or a MULTI load drops them, they are the sound's
 * before it (its undo brings them back with it) */
typedef struct { uint8_t eng, ok; int16_t e[8]; } eng_prev_t;
static eng_prev_t eng_prev[NLIVE];
static struct {
    uint8_t trk;                 /* track + 1, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (undo.after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_swap) */
    uint8_t eng, preset, user, patn;
    uint8_t fm6_slot;            /* the track's FM6 patch and its SLOT (eng_fm6.c): an edited or a project's */
    uint8_t fm6[FP_SIZE + 1u];   /* patch is the track's own, not a factory one */
    int16_t p[EXT_P_LEN];        /* the ids and the extension slots (ext.h) */
    step_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t after;              /* track_sig right after the last load */
    uint32_t pat;                /* pat_sig[] of the copy */
    uint32_t from_h;             /* pat_from_h[], pat_from[] of the copy (the header's slot letter) */
    uint8_t from;
    uint8_t fac;                 /* fac_from[] of the copy */
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
    lent_t lent;                 /* lent_was[], eng_prev[] of the copy */
    eng_prev_t e8;
} undo __attribute__((section(".pool")));   /* (main loop only: off the audio code's .bss) */
static uint8_t undo_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * felucca_init / project_load raise it to take no copy at all */
static uint32_t pat_sig[NTRK];   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last[NTRK];   /* that pattern's list index + 1, 0 = none */
/* the header's slot mark (ui_draw.c head_slot): the MULTI each track's working pattern came from (the last MULTI load or
 * save: 1..16 = M01..M16, shown as its number; 0 none: power-on, a PATTERNS pattern, the editor's restore) and pat_from_sig() of
 * it then: an edit since shows the letter with a mark */
static uint8_t pat_from[NTRK];
static uint32_t pat_from_h[NTRK];
static uint8_t pc_far;                               /* 1 while pc_recall loads a factory sound: the part's DISTANCE stays (no factory sound has one). It stays through the load, it is not
                                                      * put back after it: load_end rolls End B from the part's values, End B would be left at 0 */
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound (its extension slots and an FM6 track's patch too), the steps */
{
    uint8_t id[3] = {t->eng_req, t->preset, t->user};
    uint32_t h = steps_sig(t), k = trk_index(t);
    for (uint32_t j = 0; j < EXT_P_LEN; j++) {     /* (its own values, whatever a lock sounds now) */
        int16_t v = motion_base_value(t, j);
        h = fnv(h, &v, sizeof v);
    }
    h = fnv(h, id, 3);
    h = fnv(h, fm6_patch[k], sizeof fm6_patch[k]); /* (a patch the editor sent between two loads) */
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = trk_index(t);
    for (uint32_t j = 0; j < motion.count; j++)
        if (MOTION_TRK(&motion.event[j]) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
/* the track's pattern as a PROJECT slot holds it: the steps, LEN DIV SWING GATE, QUANTIZE, the automation */
static uint32_t pat_from_sig(const track_t *t)
{
    int16_t q = t->p[P_SQNT];
    uint32_t h = fnv(fnv(steps_sig(t), &t->p[P_SLEN], 4u * sizeof t->p[0]), &q, sizeof q);
    return h ^ motion_sig(t);
}
static void pat_from_set(uint32_t slot)             /* every track's pattern is slot's now (1..16), 0 none */
{
    for (uint32_t k = 0; k < NTRK; k++) {
        pat_from[k] = (uint8_t)slot;
        pat_from_h[k] = pat_from_sig(&trk[k]);
    }
}

/* load_begin, the copy taken: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY
 * OFF while the sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & UNDO_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

static uint32_t lent_sig(const track_t *t)
{
    uint32_t h = fnv(2166136261u, t->step, LENT_NS * (uint32_t)sizeof(step_t)), i;
    for (i = 0; i < 5u; i++)
        h = fnv(h, &t->p[LENT_ID[i]], sizeof t->p[0]);
    return h;
}
static int lent_now(const track_t *t)            /* the part plays a sound's own pattern, as it came */
{
    const lent_t *l = &lent_was[trk_index(t) % NSHOWN];
    return l->on && lent_sig(t) == l->sig;
}
/* steps 1..16 and the five values of t and of (st, q) change places */
static void lent_swap(track_t *t, step_t *st, int16_t *p, uint32_t ids)   /* ids 1: p is a part's whole list (undo.p), 0: five values (lent_t.q) */
{
    uint32_t i;
    for (i = 0; i < LENT_NS; i++) {
        step_t s = t->step[i];
        t->step[i] = st[i];
        st[i] = s;
    }
    for (i = 0; i < 5u; i++) {
        int16_t *q = &p[ids ? LENT_ID[i] : i], v = t->p[LENT_ID[i]];
        t->p[LENT_ID[i]] = *q;
        *q = v;
    }
}

/* the undo copy of the part as it is: one action (a load, a lock or step edit, a SEQ tool, KEEP) */
static void undo_copy(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t), k, f;
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.keep = 0;                                /* (the next load or action takes its own, unless load_end / motion_undo_done says it goes on) */
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    undo.fac = fac_from[i % NSHOWN];
    f = motion_guard();
    memcpy(undo.p, t->p, sizeof undo.p);
    for (k = 0; i < NLIVE && k < EXT_P_LEN; k++)  /* (the sound's own values: playing, a lock's step may start at any moment. motion_base_value's rule, written out: the audio path reaches this function) */
        if ((motion_active[i][k / 32u] >> (k % 32u)) & 1u)
            undo.p[k] = motion_base[i][k];
    motion_unguard(f);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
    motion_snapshot_track(t, &undo.motion_backup);
    undo.lent = lent_was[i % NSHOWN];
    undo.lent.on = (uint8_t)lent_now(t);
    undo.e8 = eng_prev[i % NLIVE];
}

static void load_begin(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t), snd = (what & UNDO_SOUND) && !(what & UNDO_ENG);
    bd_dl_ok = 0;                                 /* the deadline's items are worked out in the audio interrupt again until budget_poll's next publish (budget.h) */
    if (snd) {
        pl_pend_on = 0;                           /* (and no cursor place waits for a load) */
        perf_fade_begin(0);                       /* (PERF LEAVE FADE: a sound load takes PERFORM's SPACE and KILL back to neutral; not an engine change) */
    }
    what &= (uint32_t)~UNDO_ENG;
    if (pc_far || !(what & UNDO_SOUND))
        what |= UNDO_NOFAR;
    if (!undo_depth++) {
        TIDE_ROLL_STALE();                        /* a load is the newest edit */
        motion_restore(t);
        if (undo.keep && undo.trk == i + 1u && !(undo.what & UNDO_MOT) && track_sig(t) == undo.after)
            undo.what = (uint8_t)(((undo.what | what) & ~UNDO_NOFAR) | (undo.what & what));   /* browsing on: the copy from before the first load stays */
        else
            undo_copy(t, what);
        load_motion_hold(t, what);
    }
    if (snd)
        eng_prev[i % NLIVE].ok = 0;               /* (after the copy, which keeps them for the undo) */
}

static void load_end(track_t *t)
{
    if (--undo_depth)
        return;
    fm1_irq_off();                                /* (the matrix moves slots: the audio ISR sees it before or after) */
    if (load_mo & 1u) {                           /* a sound load: the routes of the older DEST cards move into the matrix (same sound), then the empty slots show the preselected pairs at amount 0 (mod.c) */
        (void)mod_legacy_move(t);
        mod_preselect(t);
    }
    mod_compact(t);                               /* (a sound with gaps in its matrix is packed as it loads, before the morph's ends are taken: sound-identical) */
    fm1_irq_on();
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        morph_rebase(t);                          /* the MORPH's ends belong to the sound before (morph.c) */
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
    }
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int arp_key_id(uint32_t i);                /* (the arp's eight, CHRD, VOIC: param_kept, but a load sets them, ds_arp, ds_keys) */
/* the editor's SET right after a load on the selected track (an audition: G_ENGSEL, then the patch's
 * values): part of that load, the copy from before it stays; the arp and the chord keys too, once they are not the copy's any more */
static void load_extend(track_t *t)
{
    uint32_t i;
    if (undo.keep && undo.trk == trk_index(t) + 1u && !(undo.what & UNDO_MOT) && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
        for (i = 0; i < P_COUNT; i++)
            if (arp_key_id(i) && t->p[i] != undo.p[i])
                undo.what |= UNDO_ARP;
    }
}

/* A lock / automation edit by hand on track t is about to happen: the undo copy of the track as it is (as
 * ui_tools.c tl_undo_take, UNDO_MOT: the swap puts back its motion only). A knob turned on (the same tag, not 0:
 * the same knob of the same gesture), on the same track, nothing else changed and less than 1.5 s apart, shares the
 * copy from before its first detent; tag 0 (an add, a delete, a clear, a kind) always takes its own.
 * motion_undo_done after each */
static uint32_t undo_mot_tag;
/* what an edit's copy compares (undo.after): the motion; with the steps (UNDO_PAT: step_undo_take) the steps too */
static uint32_t edit_sig(const track_t *t) { return undo.what & UNDO_PAT ? motion_sig(t) ^ steps_sig(t) : motion_sig(t); }
static void edit_undo_take(track_t *t, uint32_t tag, uint32_t what)
{
    if (tag && tag == undo_mot_tag && undo.keep && undo.trk == trk_index(t) + 1u && undo.what == what &&
        edit_sig(t) == undo.after && fm1_ms - undo.t_ms < 1500u)
        return;
    undo_mot_tag = tag;
    TIDE_ROLL_STALE();                            /* the newest edit is not the roll */
    undo_copy(t, what);
}
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static void motion_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT); }
/* 1.2: a step's CHANCE / RATCH edited on SEQ > PARAMETER LOCKS (ui_events.c): the swap puts back the steps (and LEN DIV
 * SWING GATE, as copied) and the motion, the sound stays. motion_undo_done after each, as for a lock */
static void step_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT | UNDO_PAT); }
static void motion_undo_done(track_t *t)
{
    undo.after = edit_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int param_kept(uint32_t i);
/* The global SCALE / ROOT / OFF-SCALE KEYS (core.h) <-> their settings bytes (ui_scale_set, ui_root_set). Every frame (ui_input.c), and at once
 * after a menu change: a RAM value changed since the last sync (the SCL pages, the quick layer) is written to the bytes and saved ~2 s later
 * (morph_settings' timer); a byte changed from outside (power-on, a settings import) is read. An unknown value reads as the default */
static uint32_t scale_pack(void)
{
    return 0x80u | ((uint32_t)scale_g & 15u) | (offscale_g == OS_PLAY ? 0x40u : 0u) | (uint32_t)(root_g % 12) << 8;
}
static uint32_t scale_last = 0xFFFFFFFFu;
static void scale_sync(void)
{
    uint32_t ram = scale_pack(), by = (ui_scale_set & 0x80u) ? (ui_scale_set & 0xCFu) | (uint32_t)ui_root_set << 8 : 0x80u;   /* (unflagged: the defaults) */
    if (ram != scale_last && scale_last != 0xFFFFFFFFu) {           /* changed here */
        scale_gen++;
        ui_scale_set = (uint8_t)(ram & 0xFFu);
        ui_root_set = (uint8_t)(ram >> 8);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || scale_last == 0xFFFFFFFFu) {            /* changed outside, or the first look */
        scale_g = (int16_t)(by & 15u);
        offscale_g = (uint8_t)((by & 0x40u) ? OS_PLAY : OS_SNAP);
        root_g = (int16_t)((by >> 8) % 12u);
        scale_gen++;
    }
    scale_last = scale_pack();
}
/* The MIDI setup of the ducker (MENU > MIDI, DUCK 1/2; fx.c sc_midi) <-> its settings bytes (ui.c ui_sc_set): i = 0 part 1's channel (0..15), 1 its note (0 ANY .. 127), 2 part 2's channel, 3 its note */
static uint32_t sc_get(uint32_t i)
{
    uint32_t b = ui_sc_set[i & 3u];
    if (i & 1u)
        return b >= 1u && b <= 128u ? b - 1u : SC_NOTE_DEF;
    return b >= 1u && b <= 16u ? b - 1u : SC_CH_DEF;
}
static void sc_put(uint32_t i, uint32_t v)
{
    if (v > ((i & 1u) ? 127u : 15u) || ui_sc_set[i & 3u] == (uint8_t)(v + 1u))
        return;
    ui_sc_set[i & 3u] = (uint8_t)(v + 1u);
    sc_midi[i & 3u] = (uint8_t)v;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
/* MENU > MIDI: the parts' MIDI channels (seq.c midi_pch) <-> their settings bytes (ui.c ui_midi_p1 / ui_midi_p2: 0 = the default, part 1
 * channel 1, part 2 channel 2; else the channel 1..16). A byte changed from outside (power-on, a settings import) is read here; a change
 * made on the page is written and saved ~2 s after the last one (morph_settings' timer) */
static uint32_t midi_ch_get(uint32_t k)
{
    uint32_t b = k ? ui_midi_p2 : ui_midi_p1;
    return b >= 1u && b <= 16u ? b - 1u : k;
}
static void midi_ch_sync(void)
{
    uint32_t k;
    for (k = 0; k < 2u; k++)
        if (midi_pch[k] != midi_ch_get(k))
            midi_pch[k] = (uint8_t)midi_ch_get(k);
    for (k = 0; k < 4u; k++)
        if (sc_midi[k] != sc_get(k))
            sc_midi[k] = (uint8_t)sc_get(k);
}
static void midi_ch_put(uint32_t k, uint32_t ch)
{
    uint8_t *b = k ? &ui_midi_p2 : &ui_midi_p1;
    if (ch > 15u || *b == (uint8_t)(ch + 1u))
        return;
    *b = (uint8_t)(ch + 1u);
    midi_pch[k] = (uint8_t)ch;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
/* DUCK 1/2's CHANNEL and NOTE cards (params.c sc_ed: vp points there): the value v as the card shows it -> the setting; 1: it was one of them */
static int sc_ed_put(const int16_t *vp, int32_t v)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        if (vp == &sc_ed[i]) {
            sc_put(i, (uint32_t)((i & 1u) ? v : v - 1));
            return 1;
        }
    return 0;
}
/* COMP (the master compressor; fx.c comp_stage): song.cp[] (THRESH, RATIO, ATTACK, RELEASE; core.h G_CT .. G_CL) <-> the settings record's word cmp_set (settings_persist.c:
 * the `rsv` field), a DEVICE setting: no multi, no project, no patch holds it, and a load never touches it. The word is 0xC8 << 24 | thr | ratio << 6 | atk << 10 (7 bits) | rel << 17 (7 bits) (the older tag 0xC7 reads as the defaults);
 * anything without the tag (0, as every older record has, and a unit that never set it) is the defaults (RATIO 1:1); a field out of its range reads as its default. The RAM values
 * are written to the word only when they change here (a changed word is saved ~2 s later, morph_settings' timer), so an untouched unit never writes the record for it; a word changed
 * from outside (power-on, a backup restore) is read. Every frame (ui_input.c); the audio side gets cmp_cfg */
static uint32_t cmp_pack(void)
{
    return 0xC8000000u | (uint32_t)song.cp[0] | (uint32_t)song.cp[1] << 6 | (uint32_t)song.cp[2] << 10 | (uint32_t)song.cp[3] << 17;
}
static uint32_t cmp_norm(uint32_t w)
{
    uint32_t t = w & 63u, r = w >> 6 & 15u, a = w >> 10 & 127u, l = w >> 17 & 127u;
    if ((w >> 24) != 0xC8u)
        t = CMP_THR_DEF, r = 0, a = CMP_ATK_DEF, l = CMP_REL_DEF;
    t = t < CMP_THR_N ? t : (uint32_t)CMP_THR_DEF;
    r = r < 9u ? r : 0u;
    a = a < CMP_ATK_N ? a : (uint32_t)CMP_ATK_DEF;
    l = l < CMP_REL_N ? l : (uint32_t)CMP_REL_DEF;
    return 0xC8000000u | t | r << 6 | a << 10 | l << 17;
}
static uint32_t cmp_last = 0xFFFFFFFFu;
static void cmp_sync(void)
{
    uint32_t ram, by = cmp_norm(cmp_set);
    song.cp[0] = (int16_t)clamp(song.cp[0], 0, (int32_t)CMP_THR_N - 1);      /* (an editor or a stray write: in range) */
    song.cp[1] = (int16_t)clamp(song.cp[1], 0, 8);
    song.cp[2] = (int16_t)clamp(song.cp[2], 0, (int32_t)CMP_ATK_N - 1);
    song.cp[3] = (int16_t)clamp(song.cp[3], 0, (int32_t)CMP_REL_N - 1);
    ram = cmp_pack();
    if (cmp_last != 0xFFFFFFFFu && ram != cmp_last) {              /* changed here */
        cmp_set = ram;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (by != ram || cmp_last == 0xFFFFFFFFu) {             /* changed outside, or the first look */
        song.cp[0] = (int16_t)(by & 63u);
        song.cp[1] = (int16_t)(by >> 6 & 15u);
        song.cp[2] = (int16_t)(by >> 10 & 127u);
        song.cp[3] = (int16_t)(by >> 17 & 127u);
    }
    cmp_last = cmp_pack();
    cmp_cfg = (uint32_t)song.cp[0] | (uint32_t)song.cp[1] << 8 | (uint32_t)song.cp[2] << 16 | (uint32_t)song.cp[3] << 24;
}
/* WIDTH (fx.c width_stage): song.ms[] (WIDTH 0..200 %; core.h G_WD) <-> the settings record's bytes
 * favorites.factory[15][18..21] (ui_ms_set): [18] the tag MS_TAG, [19] WIDTH, [20] KICK DUCK (0x80 | 0..100; without bit 7 the default: it was the removed DRIVE's), [21] BASS MONO + 1 (0 = the default, ON at 200 Hz). DEVICE settings like COMP: no
 * multi, project or patch holds them and a load never touches them. Without the tag (every older record: 0, or whatever an older build left) the bytes are the defaults (WIDTH 100 %:
 * the stage off); a value out of range reads as its default. As cmp_sync: written only when changed here (saved ~2 s later), read when changed from outside (power-on,
 * a backup restore), every frame (ui_input.c); the audio side gets wd_sel */
#define ui_ms_set (&favorites.factory[15][18])
#define MS_TAG 0xB7u
static uint32_t ms_last = 0xFFFFFFFFu;
static uint32_t ms_pack(void) { return (uint32_t)song.ms[0] | (uint32_t)song.rm[1] << 8 | (uint32_t)song.bm << 16; }
static void ms_sync(void)
{
    uint8_t *b = ui_ms_set;
    uint32_t w = b[0] == MS_TAG && b[1] <= 200u ? b[1] : (uint32_t)WD_DEF, ram;
    uint32_t m = b[0] == MS_TAG && b[3] >= 1u && b[3] <= BM_N + 1u ? b[3] - 1u : (uint32_t)BM_DEF;   /* BASS MONO, a device setting: [21] = setting + 1, 0 (and no tag) = the default, ON at 200 Hz */
    uint32_t k = b[0] == MS_TAG && b[2] >= 0x80u && b[2] <= 0x80u + 100u ? b[2] & 127u : (uint32_t)KD_DEF;   /* KICK DUCK (fx_room.c), a device setting */
    song.rm[1] = (int16_t)clamp(song.rm[1], 0, 100);
    song.ms[0] = (int16_t)clamp(song.ms[0], 0, 200);                  /* (an editor or a stray write: in range) */
    song.bm = (int16_t)clamp(song.bm, 0, (int32_t)BM_N);
    ram = ms_pack();
    if (ms_last != 0xFFFFFFFFu && ram != ms_last) {                   /* changed here */
        b[0] = (uint8_t)MS_TAG, b[1] = (uint8_t)song.ms[0], b[2] = (uint8_t)(0x80 | song.rm[1]), b[3] = (uint8_t)(song.bm + 1);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ram != (w | k << 8 | m << 16) || ms_last == 0xFFFFFFFFu) {   /* changed outside, or the first look */
        song.ms[0] = (int16_t)w;
        song.bm = (int16_t)m;
        song.rm[1] = (int16_t)k;
    }
    ms_last = ms_pack();
    wd_sel = (uint8_t)song.ms[0];
    kd_sel = (uint8_t)song.rm[1];
}
/* ECHO TO ROOM (fx_room.c): song.rm[] <-> the settings record's byte favorites.factory[15][29], 0x80 | the value. A DEVICE setting as WIDTH: no multi, project or patch holds it.
 * Without bit 7 the byte is the default (it was the STYLE byte, 0 or 1; read by nothing since). As ms_sync: written when changed here (saved ~2 s later), read when
 * changed from outside, every frame (ui_input.c); the audio side gets er_sel */
static uint32_t rm_last = 0xFFFFFFFFu;
static void room_sync(void)
{
    uint8_t *b = &favorites.factory[15][29];
    uint32_t w = *b & 0x80u ? *b & 127u : (uint32_t)ER_DEF, ram;
    song.rm[0] = (int16_t)clamp(song.rm[0], 0, 127);
    ram = (uint32_t)song.rm[0];
    if (rm_last != 0xFFFFFFFFu && ram != rm_last) {                   /* changed here */
        *b = (uint8_t)(0x80u | ram);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ram != w || rm_last == 0xFFFFFFFFu) {                  /* changed outside, or the first look */
        song.rm[0] = (int16_t)w;
    }
    rm_last = (uint32_t)song.rm[0];
    er_sel = (uint8_t)song.rm[0];
}
/* param_kept for the sound loaded into track t: a load never touches the global scale (core.h), and no patch holds one */
static int param_kept_on(const track_t *t, uint32_t i) { (void)t; return param_kept(i); }
static void ds_seq_back(track_t *t);              /* (upreset.c: a patch's lent sequencer pattern back) */

/* What the loads changed (undo.what) and the copy change places, so again = the loads again.
 * SAVE held is SAVE OVER (ui_input.c patch_save_ask); the undo is OCT- held + a PRESETS turn (ui_input.c load_undo_gate). The sound: engine, preset, its parameters (not param_kept, but the arp and the chord keys where a load set them, UNDO_ARP) and its
 * extension slots (DISTANCE not where the loads left it alone, UNDO_NOFAR); the pattern: the steps and LEN DIV SWING GATE QUANTIZE (not for a lock or a step edit); a saved sound's own SEQ
 * pattern goes and comes with its sound, UNDO_SEQ. The mix (LEVEL PAN MUTE) stays: no load changes it */
static const uint8_t *up_ldv(uint32_t k, uint8_t *bv);   /* (upreset.c) */
static void up_ldv_rec(const track_t *t, uint8_t *bv);
static __attribute__((noinline)) void undo_swap(void)
{
    track_t *t;
    uint32_t i;
    char b[4] = {'T', 0, 0, 0};
    if (!undo.trk) {
        ui_message("NOTHING TO UNDO");
        return;
    }
    t = &trk[(undo.trk - 1u) % NTRK];
    motion_restore(t);
    motion_store_t current_motion;
    uint8_t mo = undo.motion_backup.on;
    motion_snapshot_track(t, &current_motion);
    undo.motion_backup.on = 0;                    /* the locks go in with the interrupts on (the check of 128 takes long: motion_valid) and switched off:
                                                   * the audio ISR must not play one on the values that go */
    if (motion_replace_track(t, &undo.motion_backup) != 0) {
        undo.motion_backup.on = mo;
        ui_message("PARAMETER LOCKS FULL");
        return;
    }
    undo.motion_backup = current_motion;
    fm1_irq_off();                                /* the audio ISR must not see half a sound */
    if (undo.what & UNDO_SOUND) {                 /* (as a load does it: load_begin, preset_load) */
        uint8_t e = t->eng_req, pr = t->preset, u = t->user, *from = &fac_from[trk_index(t) % NSHOWN], ff = *from;
        bd_dl_ok = 0;
        panic_keep |= (uint8_t)(1u << trk_index(t));
        panic_req |= (uint8_t)(1u << trk_index(t));
        t->eng_req = undo.eng;
        t->preset = undo.preset;
        t->user = undo.user && up_used(undo.user - 1u) ? undo.user : 0;   /* (deleted since: the sound without its number, not the next one saved there) */
        undo.eng = e;
        undo.preset = pr;
        undo.user = u;
        *from = undo.fac;
        undo.fac = ff;
        for (i = 0; i < EXT_P_LEN; i++)                 /* (the extension slots too) */
            if ((!param_kept_on(t, i) || ((undo.what & UNDO_ARP) && arp_key_id(i))) && !(i == XWID(X_FAR) && (undo.what & UNDO_NOFAR))) {
                int16_t v = t->p[i];
                t->p[i] = undo.p[i];
                undo.p[i] = v;
            }
        {
            eng_prev_t v = eng_prev[trk_index(t) % NLIVE];
            eng_prev[trk_index(t) % NLIVE] = undo.e8;
            undo.e8 = v;
        }
        duck_set_part(trk_index(t));                    /* (DUCK SRC PART on one part only, params.c) */
        lchaos_reset(t);
    }
    if ((undo.what & (UNDO_SEQ | UNDO_PAT)) == UNDO_SEQ) {
        /* the sound that goes takes its own pattern with it, the one that comes brings its own; the part's own stays as the player has it now (the lent one, edited, is the player's) */
        lent_t *l = &lent_was[trk_index(t) % NSHOWN];
        uint8_t on = (uint8_t)lent_now(t);
        if (on && !undo.lent.on) {                      /* the part's own comes back; the sound's goes into the copy */
            lent_swap(t, l->st, l->q, 0);
            memcpy(undo.step, l->st, sizeof l->st);
            for (i = 0; i < 5u; i++)
                undo.p[LENT_ID[i]] = l->q[i];
        } else if (undo.lent.on) {                      /* the sound's comes back; the part's own aside, unless it is already */
            if (!on) {
                memcpy(l->st, t->step, sizeof l->st);
                for (i = 0; i < 5u; i++)
                    l->q[i] = t->p[LENT_ID[i]];
            }
            lent_swap(t, undo.step, undo.p, 1);
            l->sig = lent_sig(t);
        }
        l->on = undo.lent.on;
        undo.lent.on = on;
    }
    if (undo.what & UNDO_PAT) {
        lent_t *l = &lent_was[trk_index(t) % NSHOWN], lv = *l;
        lv.on = (uint8_t)lent_now(t);
        *l = undo.lent;
        undo.lent = lv;
        uint32_t ps = pat_sig[trk_index(t)];
        uint8_t pn = pat_last[trk_index(t)];
        pat_sig[trk_index(t)] = undo.pat;
        undo.pat = ps;
        pat_last[trk_index(t)] = undo.patn;
        undo.patn = pn;
        pn = pat_from[trk_index(t)];
        ps = pat_from_h[trk_index(t)];
        pat_from[trk_index(t)] = undo.from;
        pat_from_h[trk_index(t)] = undo.from_h;
        undo.from = pn;
        undo.from_h = ps;
        for (i = P_SLEN; i <= P_SGATE; i++) {
            int16_t v = t->p[i];
            t->p[i] = undo.p[i];
            undo.p[i] = v;
        }
        if (!(undo.what & UNDO_MOT)) {                  /* (a pattern load sets QUANTIZE too; a lock or step edit leaves it: ui_events.c) */
            int16_t v = t->p[P_SQNT];
            t->p[P_SQNT] = undo.p[P_SQNT];
            undo.p[P_SQNT] = v;
        }
        for (i = 0; i < NSTEP; i++) {
            step_t s = t->step[i];
            t->step[i] = undo.step[i];
            undo.step[i] = s;
        }
    }
    motion_rebase(t);                             /* (playing: a lock's step ends on the values that came back) */
    fm1_irq_on();
    if (undo.what & UNDO_SOUND) {                 /* FM6: the track's patch as it was (edited, a project's, a
                                                   * converted DIGITAL sound), not a factory one */
        uint32_t tr = trk_index(t);
        uint8_t v[FP_SIZE + 1u], sl = fm6_slot[tr];
        memcpy(v, fm6_patch[tr], FP_SIZE);
        fm6_set_patch(tr, undo.fm6);
        fm6_slot[tr] = undo.fm6_slot;             /* (fm6_poll: the patch stays) */
        fm6_env_look(tr, FM6_LOOK_KEEP);          /* (the undo brings the knobs back with the patch) */
        fm6_own_ok &= (uint8_t)~(1u << tr);
        memcpy(undo.fm6, v, FP_SIZE);
        undo.fm6_slot = sl;
    }
    undo.keep = 0;                                /* the next load copies the track as it is now */
    if (undo.what & UNDO_SOUND) {
        uint8_t bv[MBV_MAX];
        up_ldv_rec(t, bv);                        /* (a USER record back with its own End B) */
        morph_rebase(t);                          /* another sound, the MORPH starts from it (morph.c) */
    }
    if (mo)
        motion_set_enabled(t, 1);                 /* (the locks that came back play: after the MORPH has taken the values, or it would take a lock's) */
    if (t == TSEL)
        sync_reload = 1;
    b[1] = (char)('1' + trk_index(t));
    ui_say("UNDO/REDO ", b);
    ui_redraw();
}

/* one step of the pattern tables' format (a note 0 = rest; flags 1 accent, 2 slide, 4 tie): PATTERNS[] (the slots' defaults, patslot.c), user presets */
static void pat_make_step(step_t *s, uint8_t n, uint8_t fl)
{
    s->note[0] = n;
    s->note[1] = s->note[2] = s->note[3] = 0;
    s->n = n ? 1 : 0;
    s->time = (fl & 4u) ? ST_TIE : n ? ST_NOTE : ST_REST;
    s->flags = n ? (fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0;
    s->vel = n ? 96 : 0;
    s->probability = 0;
}
/* a 16-step pattern (user presets' format) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < 16u ? note[i] : 0, i < 16u ? flags[i] : 0);
    t->p[P_SLEN] = 16;
}

/* default pattern k (PATTERNS[k]) into track t: the steps, LEN and DIV (a part's power-on pattern: TRK_DEF; all are 0 = none today) */
static void pat_load_def(track_t *t, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < NPAT_STEPS ? pat_note(k, i) : 0, i < NPAT_STEPS ? pat_fl(k, i) : 0);
    t->p[P_SLEN] = PATTERNS[k].len;
    t->p[P_SDIV] = PATTERNS[k].div;
}

static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* SAVE > PATTERNS: ONE list of DUELL's 32 pattern slots ("P01".."P32") for the whole device, all overwritable, none empty
 * (patslot.c). The 32 default patterns (PATTERNS[]: engines.c, SPEC 3.7) are installed in the slots as ordinary content
 * ("P03 OFFBEAT"); no second list exists (the arp's SEQ mode plays the part's own steps, which came from a slot or were played).
 * SAVE writes the selected part's pattern into the slot, ERASE gives the slot's default back. The patterns inside user
 * sounds are not listed (a sound still carries one). A slot holds all 64 steps with its LEN, DIV, SWING, GATE and QUANTIZE. The notes are
 * loaded as they are: the defaults are C4 (60) + an offset, so they also serve the SEQUENCER arp as it is;
 * SCL TRANS / OCT transpose what plays */
/* U1: the list is the 32 slots, the last PS_NUSER of them USER slots (tag "U1".., "USER EMPTY" until saved: a slot not CHANGED), then the default patterns those slots
 * displaced as read-only places (their old tags "P29".."P32", loadable, never saved over) */
static uint32_t pat_count(void) { return PS_VSLOTS; }

static void pat_label(uint32_t n, char *tag, char *name)   /* tag: 4 bytes ("P03", "U1"), name: 13 ("OFFBEAT"; "SAVED" if it has none) */
{
    n %= PS_VSLOTS;
    if (n >= PS_USER0 && n < PS_SLOTS) {
        tag[0] = 'U';
        tag[1] = (char)('1' + n - PS_USER0);
        tag[2] = 0;
        if (!ps_changed(n)) {
            str_cpy(name, "USER EMPTY", 13);
            return;
        }
    } else {
        ps_label(tag, n >= PS_SLOTS ? n - PS_NUSER : n);
    }
    if (n >= PS_SLOTS)
        str_cpy(name, PATTERNS[n - PS_NUSER].name, 13);
    else
        ps_name(n, name);
    if (!name[0])
        str_cpy(name, "SAVED", 13);
}

static void pat_load(track_t *t, uint32_t n)
{
    load_begin(t, UNDO_PAT);
    ps_load_trk(t, n);
    pat_sig[trk_index(t)] = steps_sig(t);
    pat_last[trk_index(t)] = (uint8_t)(n + 1u);
    pat_from[trk_index(t)] = 0;                     /* (a phrase: no PROJECT slot) */
    load_end(t);
    TIDE_LOADED(1u << trk_index(t));                /* TIDE hook (H18): the part starts as written, the arc at RISE */
    ui_redraw();
}

/* a pattern load would throw away steps of the user's (recorded, edited, from a project): ask first */
static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig[trk_index(t)];
}

static uint32_t pat_pick(void)                   /* ui.ppick inside the list (user presets may be gone) */
{
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
}

/* SAVE > PATTERNS LOAD: slot n into track t, "LOADED P03 OFFBEAT" */
static void pat_load_ui(track_t *t, uint32_t n)
{
    char tag[4], nm[13], b[20];
    pat_label(n, tag, nm);
    pat_load(t, n);
    str_cpy(b, tag, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
    ui_say("LOADED ", b);
}

/* SAVE > PATTERNS SAVE: the selected part's pattern into the slot picked under the name the NAME screen gave it
 * (ui_name.c NK_PATTERN; "SAVED P03"; "PATTERN LIST FULL" when it does not fit the slot's object); ERASE: the slot's default back
 * ("ALREADY DEFAULT" when it holds it). Both
 * at once, while playing too: the flash write follows when nothing plays (patslot.c ps_poll) */
static void pslot_save_ui(uint32_t k, const char *name)
{
    char l[4];
#if PS_NUSER
    if (k >= PS_SLOTS) {                                /* U1: a default pattern a USER slot displaced is read-only */
        ui_message("PICK A USER SLOT");
        return;
    }
    pat_label(k, l, (char[13]){0});                     /* (U1 for a USER slot) */
#else
    ps_label(l, k);
#endif
    switch (ps_save_trk(TSEL, k, name)) {
    case 0:
        break;
    case 2:
        ui_message("PATTERN LIST FULL");
        return;
    default:
        ui_message("SAVE ERROR");
        return;
    }
    pat_last[song.sel] = (uint8_t)(pat_pick() + 1u);   /* (the part now plays what the slot holds) */
    pat_sig[song.sel] = steps_sig(TSEL);
    ui_say("SAVED ", l);
    ui_redraw();
}
/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) does not take from the sound's list of values. The mix (LEVEL, PAN, MUTE: the MIXER; LEVEL is the player's mixer level, the sound's loudness is P_TRIM, which a load sets) and
 * the pattern parameters (LEN, DIV, SWING, GATE, QUANTIZE) stay as they are; the arpeggiator (ARP, ARP 2) and the chord keys (CHRD, VOIC; not id 27, KEY TRK, nor id 28, TRANSPOSE, which are
 * in the list) are set apart: ds_arp, ds_keys */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE && i != P_KTRK && i != P_RES2 && i != P_DRV2 && i != P_TRANS) ||   /* (TRANSPOSE, id 28, is the PATCH's: a load sets it, a save stores it, undo swaps it) */   /* (id 27 is the multimode filter's KEY TRK: part of the sound; ids 25 and 26 are the TWIN FILTER's RES 2 and DRIVE: part of the sound too) */
           i == P_CHRD || i == P_VOIC || i == P_SQNT;
}

/* Patches, the arp and the chord keys: every patch sets the part's arp and chord keys (its own, or the defaults, both OFF): a factory sound's pairs, a stored patch's AK block
 * (upreset.c up_load). What the player changed on them and did not save is gone with the sound, as every other value of it (owner, 25 December 2026); the undo of the load brings
 * them back (UNDO_ARP). The global GLO > MODULES ARP switch still kills every arp. */
_Static_assert(P_AORDER == P_AMODE + 7, "the arp's eight ids in a row");
static const uint8_t DS_KEYID[2] = {P_CHRD, P_VOIC};   /* (no scale: it is the instrument's, core.h) */
static int arp_key_id(uint32_t i) { return (i >= P_AMODE && i <= P_AORDER) || i == P_CHRD || i == P_VOIC; }
/* ov: a stored patch's own arp (upreset.c: its AK block, the eight values, or the defaults); 0: the factory sound s's (its pairs, else the defaults) */
/* With MODULES ARP on KEEPS RUNNING, a patch without an arp of its own (MODE OFF, or a factory sound without DSF_ARP; INIT too) leaves the part's arp
 * exactly as it is, and the chord keys and the sequencer pattern stay as well (ds_keys, ds_seq_back and ds_seq_lend skip while ds_kept is set).
 * A patch with an arp of its own takes over. FOLLOWS PATCH (the default): every patch sets the arp. ds_arp is the first of the four calls of a load and sets ds_kept for the others */
static uint8_t ds_kept;
static int ds_has_arp(const ds_sound_t *s, const int16_t *ov) { return ov ? ov[0] != 0 : s && (s->flags & DSF_ARP) != 0u; }
static void ds_arp(track_t *t, const ds_sound_t *s, const int16_t *ov)
{
    uint32_t i;
    ds_kept = (uint8_t)(((mods_keep & MODK_ARP) != 0u) && !ds_has_arp(s, ov));
    if (ds_kept)
        return;
    if (undo_depth == 1u)                               /* (this load has a copy: its undo swaps the arp and the chord keys too) */
        undo.what |= UNDO_ARP;
    for (i = 0; i < 8u; i++)
        t->p[P_AMODE + i] = ov ? ov[i] : TP[P_AMODE + i].def;
    if (!ov && s)
        ds_put(s, t->p, 1);
}

/* the same for the chord keys (P_CHRD, P_VOIC; DSF_KEYS): a pad may set chord keys */
static void ds_keys(track_t *t, const ds_sound_t *s, const int16_t *ov)   /* ov: a patch's own CHRD VOIC (as ds_arp) */
{
    uint32_t i;
    if (ds_kept)                                        /* (ARP KEEPS RUNNING and this patch has no arp: the chord keys stay) */
        return;
    for (i = 0; i < 2u; i++)
        t->p[DS_KEYID[i]] = ov ? ov[i] : TP[DS_KEYID[i]].def;
    if (!ov && s)
        ds_put(s, t->p, 2);
}

/* the engine's factory sound pi (sounds.c; pi modulo its count), or INIT for an engine that has none: the sound only
 * (not the steps, not param_kept: the mixer LEVEL stays; but the factory sound's TRIM, its loudness, and its arp: ds_arp) */
static void preset_load(track_t *t, uint32_t pi, uint32_t ei);
static void apply_preset_to(track_t *t, uint32_t pi) { preset_load(t, pi, NENGINES); }
/* ei < NENGINES: the part changes to that engine first (init_engine_of). The values are written with the audio IRQ off, as
 * up_load does: the ISR sees the sound before or the new one, never the defaults half way (a PC from the box while it plays) */
static void preset_load(track_t *t, uint32_t pi, uint32_t ei)
{
    uint32_t en, n, i;
    const engine_t *e;
    const ds_sound_t *s;
    int16_t dist = XV(t, X_FAR);
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    panic_keep |= (uint8_t)(1u << trk_index(t));      /* (a sound load: ARP KEEPS RUNNING may keep the arp's note list, seq.c; the ISR
                                                       * takes both together, so both are set with it off) */
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    if (ei < NENGINES)
        t->eng_req = (uint8_t)ei;
    en = t->eng_req % NENGINES;
    n = ds_count(en);
    e = ENGINES[en];
    t->user = 0;
    fac_from[trk_index(t) % NSHOWN] = 0;
    if (t == TSEL)
        sync_reload = 1;
    t->preset = (uint8_t)(n ? pi % n : 0u);
    s = ds_get(en, t->preset);
    for (i = 0; i < P_E0; i++)                        /* INIT: the sound's parameters to their defaults (a preset */
        if (!param_kept_on(t, i))                     /* sounds the same after any edit) */
            t->p[i] = TP[i].def;
    ext_defaults(t);                                  /* .. the extension slots too (ext.h: TWIN, SUB, CYCLE values; a factory sound's pairs on top) */
    if (pc_far)
        XV(t, X_FAR) = dist;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    if (s)
        ds_put(s, t->p, 0);
    ds_arp(t, s, 0);
    ds_keys(t, s, 0);
    lchaos_reset(t);                                  /* (the CHAOS LFOs start from the part's own point: a sound sounds the same at every load) */
    if (!ds_kept && !(mods_keep & MODK_SEQ))
        ds_seq_back(t);                               /* (a lent sequencer pattern back: upreset.c; not while the arp or SEQ KEEPS RUNNING) */
    fm6_track_loaded(t);                              /* FM6: the sound's patch (its SLOT; with the values, as set_engine_of) */
    fm1_irq_on();
    load_end(t);
}

/* INIT: the engine's defaults and its first preset (power-on, INIT SOUND). With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void init_engine_of(track_t *t, uint32_t ei)
{
    /* an unavailable engine (core.h ENGI_RETIRED: INIT on such a part, the editor's ENG): ANALOG, its first preset */
    if (!eng_ok(ei % NENGINES))
        ei = 0u;
    preset_load(t, 0, ei % NENGINES);               /* (the engine and its first preset in one IRQ-off write) */
}
/* An ENGINE CHANGE (the ENGINE page's K1, the editor's engine list) keeps the sound's common settings: everything below P_E0 (the envelopes, the multimode
 * filter and KEY TRK, the LFOs, the matrix, the sends, INSERT, SAT (DIST), EQ, DUCK, LEVEL / PAN / TRIM, the arp, CHORD) and the slot the sound came from stay as they are; only the
 * engine and its own eight (P_E0..P_E7) change. The eight: the new engine's defaults, except a slot whose label and format match one of the old engine's (a number: CUT, RES, DTN,
 * DRV ..., clamped to the new range; a list: the same list only): that value carries over. Switching back to the engine this part came from puts its eight back as they were while no other sound was loaded
 * (eng_prev: 18 bytes a part). The voices are released (an engine's voice state is its own); FM6 loads the patch its SLOT names. No PERFORM fade (UNDO_ENG: not a sound load) */
static int eng_slot_match(const param_desc_t *a, const param_desc_t *b)
{
    if (!a->label || !b->label || a->label[0] == '-' || !str_eq(a->label, b->label) || a->fmt != b->fmt || a->names != b->names)
        return 0;
    return !a->names || (a->min == b->min && a->max == b->max);   /* (a number: clamped to the new range; a list: the same list only) */
}
static void engine_change(track_t *t, uint32_t ei, uint32_t load)   /* load 1: a sound load begins with it (select_engine) */
{
    uint32_t k = trk_index(t) % NLIVE, i, j, old;
    const engine_t *e, *oe;
    int16_t was[8];
    if (!eng_ok(ei % NENGINES))
        ei = 0u;
    ei %= NENGINES;
    old = t->eng_req % NENGINES;
    if (ei == old)
        return;
    e = ENGINES[ei];
    oe = ENGINES[old];
    load_begin(t, UNDO_SOUND | UNDO_ENG);
    if (!t->user) {                                     /* the patch stays the one it came from (a saved one is by t->user): the name and the number shown (footer, PATCHES) stay */
        i = slot_place(t);
        fac_from[k % NSHOWN] = (uint8_t)(i != PL_NONE ? i - PL_FAC + 1u : 0u);
    }
    fm1_irq_off();
    memcpy(was, &t->p[P_E0], sizeof was);
    t->eng_req = (uint8_t)ei;
    for (i = 0; i < 8u; i++) {
        int16_t v = e->edit[i].def;
        if (eng_prev[k].ok && eng_prev[k].eng == ei) {       /* back to the engine of before: its own eight as they were */
            v = eng_prev[k].e[i];
        } else {
            for (j = 0; j < 8u; j++)
                if (eng_slot_match(&e->edit[i], &oe->edit[j])) {   /* the same control on both engines: carried over */
                    v = (int16_t)clamp(was[j], e->edit[i].min, e->edit[i].max);
                    break;
                }
        }
        t->p[P_E0 + i] = v;
    }
    eng_prev[k].eng = (uint8_t)old;
    eng_prev[k].ok = 1;
    memcpy(eng_prev[k].e, was, sizeof was);
    if (load)
        panic_keep |= (uint8_t)(1u << trk_index(t));   /* (ARP KEEPS RUNNING keeps the arp's note list through the whole load; with panic_req, as preset_load) */
    panic_req |= (uint8_t)(1u << trk_index(t));        /* (the voices: an engine's state is its own) */
    t->preset = DS_NONE;
    if (t == TSEL)
        sync_reload = 1;
    fm6_track_loaded(t);                                /* FM6: the patch its SLOT names (nothing on the others) */
    fm1_irq_on();
    load_end(t);
}

static void set_engine_of(track_t *t, uint32_t ei) { engine_change(t, ei, 0); }

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    ext_defaults(t);
    track_defaults_steps(t);
}

/* INIT (the SOUND INIT dialog, the INIT page): the engine's defaults and its first preset, then KEY TRK at the new-sound default (a factory BASS sound sets 0 itself) */
static void init_sound(void)
{
    init_engine_of(TSEL, TSEL->eng_req);
    TSEL->p[P_KTRK] = TP[P_KTRK].def;
    motion_own_set(TSEL, P_E2FLT, 40);           /* (playing: a lock's step ends on it) */
    TSEL->p[P_E2FLT] = 40;                       /* a NEW / INIT sound has the FILTER ENV to MULTI CUTOFF depth +40 (inaudible at the open cutoff, it works as soon as the cutoff is turned down); a loaded sound keeps its own, so no stored sound changes */
}

/* the engine of a sound about to be loaded (PATCHES, a program change, a bank slot: the sound's values follow, preset_load), the selected part's. No header message,
 * on no page: the ENGINE page's card and the footer show the engine */
static void select_engine(uint32_t e)
{
    engine_change(TSEL, e, 1);
    ui_refresh();
}

/* PATCHES (SPEC 3.6): ONE list: the factory sounds by their number, #1..#188 (sounds.c DS_SHOW), then the player's saved sounds by theirs, U1.. (OWN_SLOT). Its entries are
 * PLACES (PL_FAC below): a saved sound is its slot, a factory sound is itself, by engine and index, so one is in the list also when a saved sound has its slot.
 * The numbers are for the eye only: a record, the editor's slot id and a MIDI program (bank 0 / 1: slot n + 1; bank 2: slot 129 + n) go by the slot. The PRESETS knob and the
 * PATCHES page step this list. A part whose sound is in neither (an INIT sound, the editor's) is at no place of it: total is returned (the browser shows "--", a step goes
 * to the first / last entry) */

/* PATCHES > TYPE (KNOB 2): ALL, FAV (favorites.filter) or one category (category.c): the list mode 0 ALL, 1 FAV,
 * 1 + CAT_* a category. KNOB 2 goes through them in LIST_ORDER (list_kinds). The category is kept with the settings in a
 * byte no engine uses (ui_lcat: 0 = none, and an engine filter of an older build reads as none; favorites.filter stays 0 / 1 for
 * the editor and backups); the PRESETS knob and page browse that list. The filters look at what the slots hold now */
#define ui_lcat (favorites.factory[15][11])
#define LIST_N (1u + CAT_N)                              /* ALL, FAV and the categories */
static const uint8_t LIST_ORDER[LIST_N] = {              /* KNOB 2's order, FAV last; PERC and OTHER only while a sound is in them (the factory bank has none there) */
    0, 1 + CAT_BASS, 1 + CAT_ACID, 1 + CAT_LEAD, 1 + CAT_PAD, 1 + CAT_PLUCK, 1 + CAT_KEYS, 1 + CAT_FX, 1 + CAT_PERC, 1 + CAT_OTHER, 1};
/* PATCHES > ENGINE (KNOB 4): ALL (0) or one engine (1 + its index), beside TYPE: the list holds the sounds both let through. Kept with TIDE's settings
 * (tide_ui.c TS_ENG); an engine this build does not have reads as ALL (list_engine). The knob's order is ENGINE_ORDER's (ANALOG FM6 WHEEL PHYS NOISE WAVE GROUND) */
static uint8_t list_eng;
static uint32_t list_engine(void) { return list_eng && eng_ok(list_eng - 1u) ? list_eng : 0u; }
static const char *eng_label(uint32_t m) { return m ? eng_shown(ENGINES[m - 1u]->name) : "ALL"; }
static uint32_t list_mode(void) { return favorites.filter ? 1u : ui_lcat && ui_lcat < LIST_N - 1u ? 1u + ui_lcat : 0u; }
static uint32_t list_part(void) { return list_mode() | list_engine(); }   /* a filter is on: the list is a window of its own, not ALL's round */
static void list_set(uint32_t m)
{
    pl_pend_on = 0;
    favorites.filter = m == 1u;
    ui_lcat = (uint8_t)(m >= 2u && m < LIST_N ? m - 1u : 0u);
}
static const char *list_name(uint32_t m)
{
    return m == 0u ? "ALL" : m == 1u ? "FAV" : CAT_NAME[m - 1u];
}
#define LE_N (DS_N + UP_SLOTS)
static uint32_t le_at(uint32_t i)                        /* entry i (< LE_N) of the whole list -> its place; PL_NONE: nothing saved there */
{
    if (i < DS_N)
        return PL_FAC + DS_SHOW[i];
    i = OWN_SLOT[i - DS_N];
    return up_used(i) ? i : PL_NONE;
}
/* FAV: a factory sound's flag is its own, by engine and index (favorites.c fav_byte); a saved sound's is its slot's: the bits of the bank's 128 slots, the slots past them in the
 * row of a retired engine (FAV_OWN_HI). Both stay through a save and a restore: no new field */
static int own_star(uint32_t k, int on) { return k < UP_BANK ? favorite_set(NENGINES, k, on) : favorite_set(FAV_OWN_HI, k - UP_BANK, on); }
static int list_fav(uint32_t p)
{
    uint32_t e, fk;
    return pl_fac(p, &e, &fk) ? favorite_has(e, fk) : p < UP_BANK ? favorite_has(NENGINES, p) : favorite_has(FAV_OWN_HI, p - UP_BANK);
}
/* the flag of a slot that holds no saved sound (settings from before the U numbers): it was its factory sound's, and is now. 1: something changed */
static int fav_norm(void)
{
    uint32_t k, e, fk, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        if (!up_used(k) && own_star(k, 0)) {
            n = 1;
            if (k < UP_BANK && sl_fac(k, &e, &fk))
                (void)favorite_set(e, fk, 1);
        }
    return (int)n;
}
static int list_type_keep(uint32_t p, uint32_t m) { return m == 1u ? list_fav(p) : !m || pl_cat(p) == m - 1u; }   /* (p holds a sound) */
static int list_keep(uint32_t p)
{
    uint32_t e = list_engine();
    return p != PL_NONE && (!e || pl_eng(p) == e - 1u) && list_type_keep(p, list_mode());
}
/* what the two filter knobs show now, in order: v[0] KNOB 2's types that have a sound on the ENGINE picked, ALL first and FAV last always; v[1] KNOB 4's ALL and the engines that have a
 * sound of the TYPE picked; n[] how many, at[] the place of the one picked (always shown, also when its last sound has gone). One walk over the places for both */
typedef struct { uint8_t v[2][NENGINES], n[2], at[2]; } list_kinds_t;
_Static_assert(LIST_N <= NENGINES && NENG_SHOWN < NENGINES, "list_kinds_t.v holds every type, and ALL with every engine");
static void list_kind(list_kinds_t *o, uint32_t j, uint32_t t, uint32_t sel, uint32_t has)   /* one more, if it has a sound or is the one picked */
{
    if (t == sel)
        o->at[j] = o->n[j];
    else if (!((has >> t) & 1u))
        return;
    o->v[j][o->n[j]++] = (uint8_t)t;
}
static void list_kinds(list_kinds_t *o)
{
    uint32_t i, k, m = list_mode(), en = list_engine(), cats = 0, engs = 1;   /* (engs: bit 1 + engine; bit 0 ALL) */
    for (k = 0; k < LE_N; k++) {
        uint32_t e, p = le_at(k);
        if (p == PL_NONE)
            continue;
        e = 1u + pl_eng(p);
        if (!en || e == en)
            cats |= 2u << pl_cat(p);                     /* (bit: the list mode) */
        if (list_type_keep(p, m))
            engs |= 1u << e;
    }
    memset(o->n, 0, 4);
    for (i = 0; i < LIST_N; i++)
        list_kind(o, 0, LIST_ORDER[i], m, cats | 3u);
    list_kind(o, 1, 0, en, engs);
    for (i = 0; i < NENG_SHOWN; i++)
        list_kind(o, 1, 1u + eng_vis(i), en, engs);
}
/* KNOB 2 (j 0) or KNOB 4 (j 1) turned, no wrap */
static void list_turn(uint32_t j, int32_t steps)
{
    list_kinds_t o;
    uint32_t m;
    list_kinds(&o);
    m = o.v[j][clamp(o.at[j] + steps, 0, o.n[j] - 1)];
    if (m == o.v[j][o.at[j]])
        return;
    pl_pend_on = 0;
    if (j)
        list_eng = (uint8_t)m;                           /* (into TIDE's record by tide_ui.c tide_settings, which saves it) */
    else {
        list_set(m);
        settings_save();
    }
    ui_refresh();
}
/* the category of the sound track t plays: its slot's, else its factory sound's (the editor's default) */
static uint32_t track_cat(const track_t *t)
{
    uint32_t p = slot_place(t);
    return p != PL_NONE ? pl_cat(p) : preset_cat(t->eng_req % NENGINES, t->preset);
}

/* where the selected part's sound is in the list shown (*total its length); total when it is in none or not let through */
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t s = slot_place(TSEL), i, p, n = 0, pos = PL_NONE;
    for (i = 0; i < LE_N; i++) {
        p = le_at(i);
        if (!list_keep(p))
            continue;
        if (p == s)
            pos = n;
        n++;
    }
    *total = n;
    return pos == PL_NONE ? n : pos;
}
static uint32_t preset_at(uint32_t n)                    /* entry n of the list shown -> its place; PL_NONE past the end */
{
    uint32_t i, p;
    for (i = 0; i < LE_N; i++) {
        p = le_at(i);
        if (list_keep(p) && !n--)
            return p;
    }
    return PL_NONE;
}
static void preset_go(uint32_t n);
/* PATCHES (SPEC 3.6): the cursor is on the sound the selected part plays; K1 steps on and loads it. */
/* KNOB ACCEL ON: K1 on PATCHES steps the cursor by the turn speed (accel, ui_input.c: x2..x8 over this list of 128 places) and loads
 * ONLY THE SOUND IT ENDS ON: an accelerated step moves the cursor (pl_pend) and loads nothing; the load follows PL_SETTLE_MS after the last step
 * (pl_poll, every frame), so a fast turn never loads the sounds it passes. A single step (a slow turn, KNOB ACCEL OFF) loads at once. */
#define PL_SETTLE_MS 150u
static uint16_t pl_pend;                                 /* its place index */
static uint32_t pl_pend_t;                               /* the fm1_ms it loads at */
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* (ui_input.c) */
static uint32_t pl_cursor(uint32_t *total)               /* place index, 0xFFFFFFFF = the sound is not in this TYPE */
{
    uint32_t n, pos = preset_pos(&n);
    *total = n;
    if (pl_pend_on && pl_pend < n)
        return pl_pend;
    return pos < n ? pos : 0xFFFFFFFFu;
}
static void pl_go(uint32_t i)                            /* place i (< total): its slot loads */
{
    pl_pend_on = 0;
    preset_go(i);
}
static void pl_commit(void)                              /* the waiting place loads now */
{
    uint32_t total;
    if (!pl_pend_on)
        return;
    (void)pl_cursor(&total);
    if (pl_pend < total)
        pl_go(pl_pend);
    pl_pend_on = 0;
}
static void pl_poll(void)                                /* every frame */
{
    if (!pl_pend_on)
        return;
    if (ui.menu)                                         /* the menu opened: the place is dropped, nothing loads (a page left: page_entered) */
        pl_pend_on = 0;
    else if ((int32_t)(fm1_ms - pl_pend_t) >= 0)
        pl_commit();
}
/* a step has nowhere to go: the list shown is empty, or it holds one sound and the part plays it (cur 0: not loaded again, so its edits and the notes stay) */
static int list_stuck(uint32_t cur, uint32_t total)
{
    if (total > 1u || (total && cur))
        return 0;
    ui_message(total ? "1 SOUND IN LIST" : list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST");
    return 1;
}
/* K1 / PRESETS: role = the knob's accel role, or 0xFF for no acceleration. steps = the signed detents of this read. KNOB ACCEL OFF (or role 0xFF): one place
 * per read in the direction of the turn, loaded at once, round the ends. */
static void pl_step(uint32_t role, int32_t steps)
{
    uint32_t total, cur = pl_cursor(&total);
    int32_t s = steps > 0 ? 1 : -1, t;
    if (list_stuck(cur, total))
        return;
    if (role != 0xFFu && (ui_prefs & PREF_ACCEL))
        s = accel(role, steps, (int32_t)total);
    if (s == 1 || s == -1 || cur >= total) {
        pl_go(cur >= total ? (s > 0 ? 0u : total - 1u) : (cur + (s > 0 ? 1u : total - 1u)) % total);
        return;
    }
    t = (int32_t)cur + s;                                /* a faster step: no wrap, no load until the turn settles */
    t = t < 0 ? 0 : t >= (int32_t)total ? (int32_t)total - 1 : t;
    pl_pend_on = 1;
    pl_pend = (uint16_t)t;
    pl_pend_t = fm1_ms + PL_SETTLE_MS;
    ui_refresh();
}
/* FAV of the selected part's sound, saved or factory, in the list shown or not (a sound that is neither has no flag: NO SLOT) */
static int preset_favorite(void)
{
    uint32_t s = slot_place(TSEL);
    return s != PL_NONE && list_fav(s);
}
static void preset_mark(int on)
{
    uint32_t s = slot_place(TSEL), e, fk;
    if (s == PL_NONE) {
        ui_message("NO SLOT");
        return;
    }
    if (pl_fac(s, &e, &fk) ? favorite_set(e, fk, on) : own_star(s, on)) {
        ui_refresh();
        settings_save();
    }
}

/* the pattern the selected track's sound suggests: its slot in the SAVE > PATTERNS list (a factory preset's PAT(n) =
 * slot n), or -1 (a user sound's own pattern is not in the list) */
static int32_t preset_pat_hint(void)
{
    return -1;                                          /* (DUELL's factory sounds suggest no pattern: sounds.c) */
}

static void preset_hinted(void)                     /* after a sound load: SAVE > PATTERNS starts at the suggested pattern */
{
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    ui_refresh();
}

static void preset_go(uint32_t n)                    /* load place n of the list shown into the selected track (the sound only) */
{
    uint32_t k = preset_at(n);
    if (k != PL_NONE)
        pl_load(k);
    preset_hinted();
}

/* DUELL (SPEC 4.2a): a PROGRAM CHANGE midi_control.c midi_pc queued, run here in the main loop. A multi: the MULTI page's
 * LOAD (project_load: both parts, each MORPH at A with its End B, every note off, playing goes on), an empty slot nothing.
 * A sound for part pi, by its memory PLACE (tools/sound_numbering.pin; docs/PATCH_NUMBERS.md), never by the number shown: bank 0 and bank 1 alike, program n = patch slot n;
 * bank 2: program n = place 129 + n (the factory sounds past the bank's 128; none past the last); programs 124..127 = places 125..128, which the
 * USER slots displaced (their bank 0 programs); each loads its slot: the saved version, else the factory sound; an empty USER slot nothing (the header: "U26 EMPTY");
 * banks 3 and 4: the FACTORY sound whatever is saved in its slot (a sequencer that must hear the same sound tomorrow): bank 3 program n = place n + 1
 * (all 128: 124..127 are places 125..128 here, never a USER slot), bank 4 program n = place 129 + n (nothing past the last);
 * whatever TYPE the PATCHES page shows (a program number must not move with a browsing filter); loaded as the PRESETS knob loads it
 * (load_begin / load_end: the part's notes off, an engine change fades, the MORPH at A from the new sound), the part's other settings kept,
 * the selection too (the load's functions work on the selected part: it is pointed at pi for the load only).
 * The header says what was loaded, in the title's place, face and baseline (ui_draw.c head_title_msg), for the 40 frames of every
 * message, on every page: a sound "#NN NAME" in the part's colour with an arrow (part 1: at its left, pointing left; part 2: at its right, pointing
 * right); a multi "LOADED M05" (multi.c project_load, pc_multi) in the title's white. Never an engine name */
static uint8_t pc_multi;                             /* 1 while pc_recall runs a multi load (multi.c: its LOADED message in the title's face) */
static void sound_label(const track_t *t, char *b);  /* (ui_draw.c: "#12 FOLD BASS") */
static int glide_box(uint32_t pi, uint32_t k);       /* (morph_glide.c) */
static void pc_recall(uint32_t pi, uint32_t prog, uint32_t bank)
{
    uint32_t was = song.sel, glide = bank >> 15, fac, e, fk;
    char b[24];
    bank &= 0x7FFFu;
    if (pi == PCQ_MULTI) {
        if (prog < MU_SHOWN && project_used(prog)) {
            pc_multi = 1;
            project_load(prog);
            pc_multi = 0;
        }
        return;
    }
    if (bank == 2u)                                  /* bank 2, program n = the place past the 128 (129 + n; sl_load: 0 for none); 124..127 = places 125..128 */
        prog = prog >= UP_USER0 && prog < UP_BANK ? prog + UP_NUSER : prog + UP_BANK + UP_NUSER;
    else if (bank > 2u)
        prog += bank > 3u ? UP_BANK + UP_NUSER : prog >= UP_USER0 ? UP_NUSER : 0u;
    if (pi >= NSHOWN || bank > 4u || prog >= (bank >= 2u ? UP_VSLOTS : UP_BANK))
        return;
    fac = (bank > 2u || !up_used(prog)) && sl_fac(prog, &e, &fk);   /* (0: a saved sound, or an empty USER slot) */
    if (fac) {                                       /* ("#8 FOLD BASS"; banks 3 and 4 say it too where a saved sound has the slot) */
        ds_label(e, fk, b);
        /* armed by CC119 (owner 2026-12-07, the Blipbrain box): a factory sound of the engine the part plays glides in (morph_glide.c glide_box); anything else loads as ever */
        if (glide && eng_safe(e) == trk[pi].eng_req && glide_box(pi, fk)) {
            ui_say(pi ? MSG_PC2 : MSG_PC1, b);
            return;
        }
    }
    song.sel = (uint8_t)pi;
    {                                                /* a PC of a factory sound keeps the part's ducker, over the one a few of them have (owner 2026-12-07, the box: "pump should
                                                      * be applied considerably"), and its DISTANCE (b22, pc_far: as the armed glide does); a saved sound loads its own */
        int16_t dk[P_COUNT];
        uint32_t i, ok = 1;
        for (i = 0; i < P_COUNT; i++)
            dk[i] = motion_base_value(&trk[pi], i);  /* (its own, not what a lock on DUCK DEPTH sounds now) */
        pc_far = (uint8_t)fac;
        if (fac) {                                   /* (as sl_load loads one) */
            if (e != TSEL->eng_req)
                select_engine(e);
            apply_preset(fk);
        } else {
            ok = (uint32_t)sl_load(prog);            /* (a saved one) */
        }
        if (ok) {
            fm1_irq_off();                           /* (the ducker back in one piece) */
            for (i = 0; fac && i < P_COUNT; i++)
                if (duck_param(i)) {
                    trk[pi].p[i] = dk[i];
                    motion_own_set(&trk[pi], i, dk[i]);   /* (playing: a lock's step ends on it) */
                }
            fm1_irq_on();
            load_extend(&trk[pi]);                   /* (part of that load: the next one in a row keeps the undo copy from before it) */
            if (!fac)
                sound_label(TSEL, b);
        } else {                                     /* (an empty USER place: "U26 EMPTY", the sound stays) */
            own_label(b, prog);
            str_cpy(b + str_len(b), " EMPTY", 8);
        }
        ui_say(pi ? MSG_PC2 : MSG_PC1, b);
        pc_far = 0;
    }
    song.sel = (uint8_t)was;
    sync_reload = 1;
    ui_refresh();
}
static void pc_poll(void)                            /* every main-loop pass: the recalls waiting, in order */
{
    while (pcq_r != pcq_w) {
        uint32_t q = pcq_buf[pcq_r % PCQ_N];
        pcq_r = (uint8_t)(pcq_r + 1u);
        pc_recall(q & 0xFFu, (q >> 8) & 0x7Fu, q >> 16);  /* (bit 15 of the bank: armed by CC119) */
    }
}

static void preset_step(int32_t direction)
{
    uint32_t total, cur = preset_pos(&total);
    if (list_stuck(cur, total))
        return;
    preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
              (cur + (direction > 0 ? 1u : total - 1u)) % total);
}

/* Seven display rows. FAV, a category and an engine use a bounded window, not a repeating carousel.
 * Return total for an empty row; a current sound not in the list shows the start. */
static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    uint32_t first, last;
    if (!total || row >= 7u) return total;
    if (!list_part())
        return (cur + total * 4u + row - 3u) % total;
    first = cur < total && cur > 3u ? cur - 3u : 0u;
    last = total > 7u ? total - 7u : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
static void track_select(uint32_t i)
{
    if (i >= NSHOWN || i == song.sel)             /* (tracks 3, 4: hidden) */
        return;
    pl_commit();                                 /* (a fast turn's waiting sound loads into the part it was turned on, not the next one) */
    song.sel = (uint8_t)i;
    ui.entry_open = 0;
    ui.hot_t = 0;
    ui.ev_keep = 0;                              /* (PARAMETER LOCKS: a row kept at its default was the other track's) */
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui_redraw();
}

#include "ui_events.c"                            /* SEQ > PARAMETER LOCKS: locks, events, CHANCE, RATCH as a list (an action page) */
#include "midi_learn.c"                           /* MIDI LEARN (MENU > MIDI): a knob, a CC */

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (PATTERNS, MULTIS, SEQ > PARAMETER LOCKS): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */
static int go_id(uint32_t id) { return id == G_LOAD || id == G_SAVE; }

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (pg->graph == GR_EVENTS) return 16u;     /* PARAMETER LOCKS: no knob is an action; OCT+ by the row (ev_oct) */
    if (pg->graph == GR_PATS)
        return 6u;                               /* LOAD SAVE (K2, K3: a pattern slot P1..P16) */
    if (pg->graph == GR_SLOTS)
        return 6u;                               /* LOAD SAVE (K2, K3: a multi M01..M16) */
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (PATTERNS, MULTIS: LOAD until another is picked; page_entered drops the pick on every entry) */
static uint32_t act_col(void)
{
    if (cur_page()->graph == GR_EVENTS) return 5u;
    return (cur_page()->graph == GR_PATS || cur_page()->graph == GR_SLOTS) && !ui.act ? 2u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_PATS || cur_page()->graph == GR_SLOTS)
        return c == 2u ? "SAVE" : "ON";   /* K2 LOAD, K3 SAVE */
    return id == G_LOAD ? "ON" : "SAVE";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a saved slot, stopped for
 * a flash write, steps to clear */
static int act_ready(void)
{
    uint32_t c = act_col(), s = song.sel, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_PATS) {                 /* LOAD: another pattern; SAVE: any slot */
        if (c == 2u) return 1;
        return pat_last[s] != pat_pick() + 1u || steps_sig(TSEL) != pat_sig[s];
    }
    if (cur_page()->graph == GR_SLOTS)                  /* MULTI: LOAD a used one (playing too), SAVE stopped */
        return c == 2u ? !song.playing : project_used((uint32_t)song.g[G_SLOT] - 1u);
    id = cur_page()->id[c & 3u];
    if (id == G_LOAD)
        return project_used((uint32_t)song.g[G_SLOT] - 1u);
    if (id == G_SAVE)
        return !song.playing;
    return 1;
}
