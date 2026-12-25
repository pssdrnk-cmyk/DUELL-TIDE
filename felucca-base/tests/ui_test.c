/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the UI (firmware/src/ui*.c with the sound sources of hostsim.c;
 * the display and the HAL are stubs, the buttons and knobs are driven through them). The other UI tests include this file
 * with UI_TEST_NO_MAIN for its stubs and helpers. Its own main (host_tests.sh uitest):
 *   MIDI IN    MENU > MIDI > MIDI IN (ROUT): CH1-4 (channels 5..16 ignored) / SEL, note-offs follow their note-ons.
 *   MENU       the tabs, the rows and their widths, the settings kept in the record, USB SERIAL (developer builds: the menu, the
 *              settings, the descriptor at boot), the retired rows (USB LEVEL, STYLE).
 *   SCREEN     every page of every engine, HOME, the menu, the dialogs in every palette; the panel's button and knob maps;
 *              the header (the CPU bar, the capsules, the loop dots, the title's room, a program change's name), the footer
 *              (the armed mark, the tempo), the CELL pages, the ENGINE pictures, the MATRIX rows; no empty page, no blank frame,
 *              nothing cut at an edge.
 *   LEDS       idle glow, the idle animation, the scale's keys.
 *   SOUNDS     the retired engines, WAVE's favourites, the EDIT cycle, PATCHES' KNOB 1 with KNOB ACCEL, TRANSPOSE, the undo of a
 *              load, LOAD and SAVE as the browser pages open. */
#ifndef DUELL_VCAP
#define DUELL_VCAP 1                                     /* (the tests built on this file keep the 0.2.11 VOICE CAP in frame(), as they always did: their goldens were made with it; the unit has the NOTES budget instead, core.h) */
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 1                                    /* (unlike src/felucca.c, whose default is 0: the console built in, MENU > USB SERIAL) */
#endif
#include <stddef.h>
#include <stdint.h>
#include <string.h>          /* (strcmp in the text capture hook below, before hostsim.c: gcc 14 makes an implicit declaration an error) */
/* DUELL 1.1 (item 127): the grid cards (ui_draw.c draw_card_grid) keep a hash, not "LABEL|VALUE|UNIT", in ui.col, so a test reads a card from the texts drawn in its rectangle:
 * GFX_HOOK_TEXT records every text with its ink box while txt_on is set (card_text / card_is / card_hid below). Only the tests that ask (UI_TEXT_CAPTURE, or this file's own main) build the hook. */
#if defined(UI_TEXT_CAPTURE) || !defined(UI_TEST_NO_MAIN)
#define TXT_MAX 600
static struct { int16_t x0, y0, x1, y1; char s[40]; const void *f; int16_t rx0, rx1, cw; } txt_log[TXT_MAX];   /* (f: the face it was drawn in, item 152; rx0 / rx1 / cw: the ink on its canvas and the canvas width, item 158) */
static int32_t txt_cw;                                  /* (item 158: the width of the canvas the next text is drawn on) */
static const void *txt_face;                            /* .. set by GFX_HOOK_PEN just before GFX_HOOK_TEXT */
static uint32_t txt_grid_now(void);                     /* (the grid the page being drawn uses: grid_on, read when a canvas is blitted) */
static uint32_t txt_n, txt_pend, txt_grid;                        /* the texts so far; the first one of the canvas not yet blitted (its box is in canvas coordinates until then) */
static int txt_on;
static void txt_hook(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const char *s)
{
    if (txt_on && txt_n < TXT_MAX) {
        uint32_t i;
        txt_log[txt_n].x0 = (int16_t)x0; txt_log[txt_n].y0 = (int16_t)y0; txt_log[txt_n].x1 = (int16_t)x1; txt_log[txt_n].y1 = (int16_t)y1;
        txt_log[txt_n].f = txt_face;
        txt_log[txt_n].rx0 = (int16_t)x0; txt_log[txt_n].rx1 = (int16_t)x1; txt_log[txt_n].cw = (int16_t)txt_cw;
        for (i = 0; s[i] && i < 39u; i++)
            txt_log[txt_n].s[i] = s[i];
        txt_log[txt_n].s[i] = 0;
        txt_n++;
    }
}
static void txt_blit(int32_t x, int32_t y, int32_t ch)           /* the canvas goes to the screen at (x, y): its texts get their screen boxes */
{
    if (txt_on && txt_grid_now())
        txt_grid = txt_grid_now();
    {   /* b10 ui-c: a picture drawn in canvas bands records every text in each band: the ones wholly outside this band's rows are not in it, one across two bands is the same screen box twice (kept once) */
        uint32_t i, j, k = txt_pend;
        for (i = txt_pend; i < txt_n; i++) {
            int dup = 0;
            if (txt_log[i].y1 <= 0 || txt_log[i].y0 >= ch)
                continue;
            txt_log[k] = txt_log[i];
            txt_log[k].x0 = (int16_t)(txt_log[k].x0 + x); txt_log[k].x1 = (int16_t)(txt_log[k].x1 + x);
            txt_log[k].y0 = (int16_t)(txt_log[k].y0 + y); txt_log[k].y1 = (int16_t)(txt_log[k].y1 + y);
            for (j = 0; j < txt_pend && !dup; j++)
                dup = txt_log[j].x0 == txt_log[k].x0 && txt_log[j].x1 == txt_log[k].x1 && txt_log[j].y0 == txt_log[k].y0 && txt_log[j].y1 == txt_log[k].y1 && !strcmp(txt_log[j].s, txt_log[k].s);
            if (!dup)
                k++;
        }
        txt_n = k;
        txt_pend = k;
    }
}
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) (txt_cw = (int32_t)cv_w, txt_hook((x0), (y0), (x1), (y1), (s)))
#define GFX_HOOK_PEN(y, f) (txt_face = (f))
#define GFX_HOOK_BLIT(x, y, r0) txt_blit((int32_t)(x), (int32_t)(y), (int32_t)cv_h)
#define GFX_HOOK_BEGIN() (txt_pend = txt_n)
#define GFX_HOOK_PIXELS(n) ((void)0)
static uint32_t ui_over_n;                            /* (b10 ui-c: pictures taller than a canvas band begun outside CV_BANDS: they would be cut) */
#define GFX_HOOK_OVER(h, inb) ((h) > CV_BAND && !(inb) ? ui_over_n++ : 0u)
#endif
#define main hostsim_main
#include "hostsim.c"
#include "multi_names.h"      /* (MIDX / MPOS / MREC: a test names a multi by its record number, tools/factory_multis.py DISPLAY_ORDER) */
#undef main

/* ------------------------------------------------------------ HAL stubs --- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static uint8_t fm1_led_scl[FM1_NCOL], fm1_led_root[FM1_NCOL];   /* (0.2.9 rev. 2: the keyboard's sets at their levels, */
static uint8_t fm1_led_kout[FM1_NCOL], fm1_led_ktop[FM1_NCOL];   /* hal/fm1_input.h fm1_led_key_levels) */
#define FM1_LED_KL_FULL 240u
static uint32_t host_kl[5];                       /* .. the levels the UI asked for: out, scale, root, played peak, played trough */
static uint32_t host_pu_ms = 99u, host_pu_ph;
static void fm1_led_pulse(uint32_t ms, uint32_t ph) { host_pu_ms = ms; host_pu_ph = ph; }
static void fm1_led_key_levels(uint32_t o, uint32_t s, uint32_t r, uint32_t t, uint32_t l) { host_kl[0] = o; host_kl[1] = s; host_kl[2] = r; host_kl[3] = t; host_kl[4] = l; }
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int host_anim;                             /* hal/fm1_input.h: the power-on sweep running (it has the LEDs) */
static int host_idle, host_idle_glow;             /* .. the idle animation (1.2: MENU > ANIM IDLE) running, its glow */
static int fm1_led_anim_on(void) { return host_anim || host_idle; }
static void fm1_led_idle_start(uint32_t glow) { host_idle = 1; host_idle_glow = (int)glow; }
static int fm1_led_idle_on(void) { return host_idle; }
static void fm1_led_anim_stop(void) { host_anim = host_idle = 0; }
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks, host_pressed, host_notes;
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = host_enc[e % 7u];
    host_enc[e % 7u] = 0;
    return s;
}
static void (*host_wdt_hook)(void);                /* (a test's: time passing in a blocking loop, as panel_setup's) */
static void fm1_wdt_feed(void) { if (host_wdt_hook) host_wdt_hook(); }
static void (*host_irq_hook)(int on);              /* (tests/loadcost_test.c: times the interrupts-off windows of the main loop) */
static void fm1_irq_off(void) { if (host_irq_hook) host_irq_hook(0); }
static void fm1_irq_on(void) { if (host_irq_hook) host_irq_hook(1); }
static uint16_t host_screen[240 * 240];
/* #181 a blank frame: while host_fl_on, every write of a frame is watched (host_fl_begin .. host_fl_end); a pixel that
 * shows, between two writes, a value that is neither the one before the frame nor the one after (a fill of the
 * background before a canvas lands over it) flashed */
static uint8_t host_fl_on, host_fl_n[240 * 240];
static uint16_t host_fl_was[240 * 240], host_fl_mid[240 * 240];
static void host_put(uint32_t k, uint16_t v)
{
    if (host_fl_on) {
        if (!host_fl_n[k])
            host_fl_was[k] = host_screen[k];
        else if (host_screen[k] != host_fl_was[k] && host_fl_n[k] < 2u)
            host_fl_mid[k] = host_screen[k], host_fl_n[k] = 2;   /* (2: an in-between value kept) */
        if (!host_fl_n[k])
            host_fl_n[k] = 1;
    }
    host_screen[k] = v;
}
static void host_fl_begin(void) { memset(host_fl_n, 0, sizeof host_fl_n); host_fl_on = 1; }
static uint32_t host_fl_end(uint32_t y0, uint32_t y1)   /* the rows y0..y1-1: pixels that flashed */
{
    uint32_t k, n = 0;
    host_fl_on = 0;
    for (k = y0 * 240u; k < y1 * 240u; k++)
        n += host_fl_n[k] == 2u && host_fl_mid[k] != host_screen[k];
    return n;
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
#ifdef UI_FILL_HOOK
    UI_FILL_HOOK(x, y, w, h);                     /* (tests/ui_render.c: what a fill covers is gone) */
#endif
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            host_put((y + j) * 240u + x + i, (uint16_t)((c >> 8) | (c << 8)));
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }       /* MENU > SCREEN OFF (lcd.c lcd_power / lcd_wake_now) */
static void lcd_wake_now(void) {}
/* (the HOME oscilloscope's buffer, scope_buf: fx_mix.c, with hostsim.c) */
static uint32_t host_blit_rows;                    /* rows blitted (what a frame draws) */
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    host_blit_rows += h;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++) host_put((y + j) * 240u + x + i, p[j * w + i]);
}
static struct { uint32_t stage, erase_max_us; } felucca_dbg;   /* (audio.c's; erase_max_us: the TEST screen, 0.2.11) */
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 0
#endif
#if FELUCCA_FLASH                                        /* (a test of the stores on simulated NOR: tests/patslot_test.c;
                                                          * it gives the flash hooks below) */
static uint32_t irq_save(void);
static void irq_restore(uint32_t f);
static uint32_t fl_jedec_ram(void);
static void fl_plain_window_init(void);
#define FL_FAR(fn) (fn)
static uint8_t flash_ok;                                 /* (storage_hw.c's) */
#endif
#include "duell_version.h"
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION DUELL_VERSION_STR
#endif
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
static int at_home(void) { return cur_page()->fam == FAM_TRK; }   /* HOME's round (MORPH, MORPH SET, MODE, MIXER); the OVERVIEW screen (ui.home) is gone */
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/twin_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/tide_ui.c"
#include "../firmware/src/ui_tools.c"
#include "../firmware/src/ui_layer.c"
#if FELUCCA_FLASH
#include "../firmware/src/storage.c"
#endif
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "../firmware/src/tide_store.c"                   /* (felucca.c: TIDE's settings record, after upreset.c and project.c) */

/* names the firmware no longer has (the SCALE quick layer, PATCHES' RESTORE dialog): tests/select_test.c and tests/ui_render.c
 * still name them */
enum { LAYER_SCL = LAYER_N, CF_RESTORE = CF_HOLD_MULTI + 1 };
/* the ids Felucca's layout gave to DIGITAL's operators, DRUM's lanes and P_ED_FX (core.h PL_*), and the SLICER's: no EDIT page shows them */
static int ui_id_retired(uint32_t id)
{
    return id == PL_ED_FX || (id >= PL_FM1_ATK && id <= PL_FM4_LEVEL) || (id >= PL_LN0 && id <= PL_LN7) || (id >= P_FREEA && id <= P_FREED);
}
static int check(const char *what, int ok)
{
    printf("ui: %-74s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* main.c felucca_init */
/* default pattern k's flags as a column (engines.c pat_fl: the table keeps them as bit masks since 1.0.0-b7, SP3); one buffer, read before the next call */
static const uint8_t *pat_flags(uint32_t k)
{
    static uint8_t f[NPAT_STEPS];
    for (uint32_t i = 0; i < NPAT_STEPS; i++)
        f[i] = (uint8_t)pat_fl(k, i);
    return f;
}
/* default pattern k's notes as a column (engines.c pat_note: the table keeps only LEN steps since SP3) */
static const uint8_t *pat_notes(uint32_t k)
{
    static uint8_t n[NPAT_STEPS];
    for (uint32_t i = 0; i < NPAT_STEPS; i++)
        n[i] = (uint8_t)pat_note(k, i);
    return n;
}
/* a 16-step pattern (pat_notes, pat_flags) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        pat_make_step(&t->step[i], i < 16u ? note[i] : 0, i < 16u ? flags[i] : 0);
    t->p[P_SLEN] = 16;
}
static void ui_power_on(void)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    ms_last = rm_last = 0xFFFFFFFFu;                        /* (0.2.23 WIDTH: the RAM is gone, the first frame reads the settings bytes: a zeroed song.ms is no setting of WIDTH 0) */
    memset(&ui, 0, sizeof ui);
    page_over = 0;                                /* (no layer's knobs; roll_settle's test page gone) */
    cin_left = cin_total = 0;                     /* (no count-in) */
    memset(&nm, 0, sizeof nm);                    /* NAME closed, no project name */
    proj_name[0] = 0;
    proj_cur = PROJ_NO_SLOT;
    memset(&favorites, 0, sizeof favorites);
    list_eng = 0;                                 /* (PATCHES' two filters: TYPE is in favorites, ENGINE is TIDE's TS_ENG) */
    ml_off();                                     /* (MIDI LEARN off, nothing learned) */
    midi_map_ready = 0;                           /* (the MIDI MAP as at power-on: the shipped list, loaded at its first use) */
    memset(&undo, 0, sizeof undo);
    memset(mph, 0, sizeof mph);                   /* DUELL 4b: the MORPH as at power-on (.bss): nothing rolled, */
    memset(&morph, 0, sizeof morph);              /* SELECTED, no MIDI action queued, the CC triggers armed */
    mq_r = mq_w = mq_lost = 0;
    memset(midi_morph_fired, 0, sizeof midi_morph_fired);
    duell_mode_force(DM_SPLIT);                   /* DUELL step 5: the MODE of a power-on (the settings byte 0: SPLIT) */
    scale_g = 0; root_g = 0; offscale_g = OS_SNAP; scale_last = 0xFFFFFFFFu;   /* the global scale: the settings bytes are 0 (favorites cleared above): CHROMATIC, C, SNAP */
    fop_op = fop_stg = 0;                         /* (FM6's operator pages: OP 1, stage 1, as at power-on) */
    memset(pat_last, 0, sizeof pat_last);
    memset(pat_from, 0, sizeof pat_from);                /* (no MULTI's pattern) */
    multi_ram_reset();                                   /* DUELL: the multis (project.c multi.c) */
    up_ram_reset();                                      /* (DUELL: no patch stored; the PATCH store, upreset.c) */
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    undo_depth++;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        set_engine_of(t, TRK_DEF[i][0]);
        apply_preset_to(t, TRK_DEF[i][1]);
        t->engine = t->eng_req;
        track_defaults_steps(t);
        if (TRK_DEF[i][2])
            load_pat16(t, pat_notes(TRK_DEF[i][2] - 1u), pat_flags(TRK_DEF[i][2] - 1u));
        pat_sig[i] = steps_sig(t);
        pat_last[i] = TRK_DEF[i][2];
    }
    undo_depth--;
    song.sel = 0;
    go_main_to(HP_MORPH);
    ui.force = 1;
    panel = PANEL_DEFAULT;
    settings.palette = UI_GREY_INDEX;
    palette_set(UI_GREY_INDEX);
    transport_req = 0;
    panic_req = 0;
    mi_r = mi_w = midi_in_overflow = 0;
    memset(midi_sel_on, 0, sizeof midi_sel_on);
    memset(midi_ch, 0, sizeof midi_ch);
    memset(midi_owners, 0, sizeof midi_owners);
    memset(midi_bend_q8, 0, sizeof midi_bend_q8);
    memset(midi_bend_target, 0, sizeof midi_bend_target);
    memset(kb_chn, 0, sizeof kb_chn);                   /* chord.c: no key, MIDI chord or last chord */
    memset(mchord, 0, sizeof mchord);
    memset(chord_last, 0, sizeof chord_last);
    memset(kb_sw, 0, sizeof kb_sw);                     /* (item 144: no STRUM tone waits, nothing held back by the voices' start limit: .bss at power-on) */
    memset(kb_sw2, 0, sizeof kb_sw2);
    memset(vs_qn, 0, sizeof vs_qn);
    memset(vs_n, 0, sizeof vs_n);
    kb_layer = 0;                                       /* no layer key held */
    kb_perf = perf_held = perf_act = 0;                 /* DUELL 0.2.5 PERFORM: off, no key, the knobs neutral (.bss at power-on) */
    mods_off = 0;                                       /* DUELL 0.2.14 GLO > MODULES: the audio side's copy as at power-on (.bss; the settings say ON) */
    perf_keys = perf_fx_hit = perf_kill = 0;
    perf_fxb = 0;
    perf_roll_n[0] = perf_roll_n[1] = 0;
    perf_space = perf_filt = 0;
    perf_depth = 100;
    kb_mask = layer_bits();                             /* (ui_input sets it every frame) */
    memset(&lys, 0, sizeof lys);
    settings_hold = HOLD_DEF;
    fm1_in.buttons = fm1_in.notes = 0;
    memset(&motion, 0, sizeof motion);                  /* (main.c: no motion at power-on) */
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    memset(snd_said, 0, sizeof snd_said);               /* (.bss at power-on: nothing said yet) */
    memset(&scrn, 0, sizeof scrn);                        /* MENU > SCREEN OFF: on, idle from now (main.c) */
    scrn.idle = fm1_ms;
    kb_asleep = 0;
    panel_moved = 0;
}

/* one UI frame (input, then the drawing on the stub display) */
static void frame(void)
{
    host_ticks += 16000u;
    fm1_ms += 16u;
    ui_input();
    while (wave_service())                        /* main.c: the WAVE table builds (its wait loop: done within a frame here) */
        ;
    vcap_poll();                                  /* main.c: the VOICE CAP (DUELL 0.2.11, voice.c) */
    ui_draw();
}
static void press(uint32_t label)                 /* a tap: down, a frame, up, a frame */
{
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
static void frames(uint32_t ms) { uint32_t i; for (i = 0; i < ms / 16u; i++) frame(); }
/* 1.0.0-b9: TIDE SETTINGS has no ROLL TYPE row (KNOBS took its place; new rolls are MUSIC); the tests that need the old roll types (a saved SMART / WILD sound, the morph's WILD switch) set them
 * as the row did: 0 MUSIC, 1 SMART (the dials off), 2 WILD */
static void roll_type_put(uint32_t v)
{
    morph_musical = (uint8_t)(v == 0u);
    if ((v == 2u) != ((morph.cfg & MC_WILD) != 0u))
        morph_act(MQ_SMART, morph_mask(song.sel), v != 2u, song.sel);
    frame();
}
static uint32_t roll_type_get(void) { return morph.cfg & MC_WILD ? 2u : morph_musical ? 0u : 1u; }
#if defined(UI_TEXT_CAPTURE) || !defined(UI_TEST_NO_MAIN)
/* DUELL 1.1 (item 127): what card c shows now = the texts drawn inside its rectangle (ui_draw.c grid_geo) by a full redraw of the screen (ui.force). The old cache key "LABEL|VALUE|UNIT"
 * is gone for the grid pages: card_is(c, "LABEL|VALUE|UNIT|..") asks that the label, the value and the unit (the fields that are not empty; a card's own \n is a space on the screen) were drawn
 * in the card; card_hid(c): nothing is drawn in it (or the old \x7f mark of a hidden card). */
static char ct_s[10][40];
static uint32_t ct_n;
static uint32_t txt_grid_now(void) { return grid_on; }
static void screen_read(void)                           /* a full redraw of the screen, every text with its box in txt_log */
{
    oct_show_t0 = 0;                                    /* (the OCTAVE overlay of a late octave press covers the page for 1.5 s: read the page, not it) */
    ui.force = 1;
    txt_n = txt_pend = txt_grid = 0;
    txt_on = 1;
    frame();
    txt_on = 0;
}
static int rows_has(int32_t y0, int32_t y1, const char *f)
{
    uint32_t i;
    screen_read();
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= y0 && txt_log[i].y1 <= y1 && !strcmp(txt_log[i].s, f))
            return 1;
    return 0;
}
static void card_read(uint32_t c)
{
    int32_t gx = 0, gy = 0, gw = 0, gh = 0;
    uint32_t i;
    screen_read();
    ct_n = 0;
    if (!txt_grid)
        return;
    {   uint8_t keep = grid_on;
        grid_on = (uint8_t)txt_grid;
        grid_geo(c, &gx, &gy, &gw, &gh);
        grid_on = keep;
    }
    for (i = 0; i < txt_n && ct_n < 10u; i++)
        if (txt_log[i].x0 >= gx && txt_log[i].x1 <= gx + gw && txt_log[i].y0 >= gy && txt_log[i].y1 <= gy + gh)
            memcpy(ct_s[ct_n++], txt_log[i].s, 40);
}
static int card_has(const char *f)                     /* the field f is one of the texts, or two neighbours joined by a space (a two-line label: "PART 1" "CHANNEL"); case and spacing as drawn */
{
    uint32_t i;
    char j[82];
    for (i = 0; i < ct_n; i++) {
        if (!strcmp(ct_s[i], f))
            return 1;
        if (i + 1u < ct_n) {
            snprintf(j, sizeof j, "%s %s", ct_s[i], ct_s[i + 1u]);
            if (!strcmp(j, f))
                return 1;
        }
    }
    return 0;
}
static int card_match(uint32_t c, const char *spec)
{
    char f[40];
    uint32_t k = 0, i = 0;
    if (ui.col[c][0] == 0x7f)
        return 0;
    card_read(c);
    for (;; spec++) {
        if (*spec == '|' || !*spec) {
            f[i] = 0;
            if (f[0] && !card_has(f)) {
                if (getenv("CARD_DBG")) {   /* (a diagnostic for whoever reads a red card check: what was asked and what the card shows) */
                    uint32_t q;
                    printf("card %u: asked [%s]; drawn:", c, f);
                    for (q = 0; q < ct_n; q++)
                        printf(" [%s]", ct_s[q]);
                    printf("\n");
                }
                return 0;
            }
            i = 0;
            if (++k >= 3u || !*spec)
                break;
        } else if (i + 1u < sizeof f) {
            f[i++] = *spec == '\n' ? ' ' : *spec;
        }
    }
    return 1;
}
static int card_hidden(uint32_t c)
{
    if (ui.col[c][0] == 0x7f)
        return 1;
    card_read(c);
    return txt_grid && ct_n == 0u;
}
#else
static int rows_has(int32_t y0, int32_t y1, const char *f) { (void)y0; (void)y1; (void)f; return 0; }   /* (the includers that do not read the screen's texts never call the groups that do) */
#endif
static void btn_down(uint32_t label) { fm1_in.buttons |= 1u << panel.btn[label]; host_pressed |= 1u << panel.btn[label]; }
static void btn_up(uint32_t label) { fm1_in.buttons &= ~(1u << panel.btn[label]); }
static void hold(uint32_t label)                  /* held 0.8 s, then let go */
{
    uint32_t k;
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    for (k = 0; k < 52u; k++)
        frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
static void turn(uint32_t role, int32_t s)
{
    host_enc[panel.enc[role]] += s * panel.dir[role];
    frame();
    host_ticks += 200000u;                        /* (no knob acceleration between the turns) */
}
/* ALGORITHM on a BOTH page (ui_knob.c algo_input): PART 1, the middle (BOTH, named by the PLAY MODE row), PART 2. ALGO_TO_P2: the detents from
 * the first BOTH position (one right of PART 1) to PART 2, and from PART 2's left neighbour back to PART 1; the names those two BOTH positions show */
#define ALGO_TO_P2 1
#define ALGO_BOTH_SAY (PLS_NAME[play_pos()])
#define ALGO_BOTH_LEFT (PLS_NAME[play_pos()])
static void algo_turns(int32_t n)                 /* n detents of ALGORITHM, one event each */
{
    for (int32_t i = 0; i < (n < 0 ? -n : n); i++)
        turn(EN_ALGO, n < 0 ? -1 : 1);
}
static void bpm_nudge(int32_t n)                  /* the tempo moved n (SELECT never does; GLO > CLOCK KNOB 1, MIDI clock, TAP) */
{
    song.g[G_BPM] = (int16_t)(song.g[G_BPM] + n);
    frame();
    host_ticks += 200000u;
}
static void stop_transport(void) { transport_req = 0; song.playing = 0; }
static int msg_is(const char *s) { return ui.msg_t && str_eq(ui.msg, s); }
static void my_steps(track_t *t)                  /* "recorded" steps */
{
    uint32_t i;
    track_defaults_steps(t);
    for (i = 0; i < 32u; i += 3u) {
        t->step[i].note[0] = (uint8_t)(40 + i);
        t->step[i].n = 1;
        t->step[i].time = ST_NOTE;
        t->step[i].vel = 99;
    }
    t->p[P_SLEN] = 32;
}

static void go_page(uint32_t graph)               /* the page that draws graph */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            break;
    ui.page = (uint8_t)i;
    page_entered();
}
/* SEQ > AUTOMATION (1.2): its first row (PLAY, CLEAR); + ADD with id (a parameter, EV_CHANCE, EV_RATCH) on step */
static void go_auto_top(void)
{
    go_page(GR_EVENTS);
    ui.ev_row = 0;
    ui.ev_keep = 0;
}
static void go_auto_add(uint32_t id, uint32_t step)
{
    go_page(GR_EVENTS);
    ui.ev_row = 0xFFFFu;                          /* (ev_row: the last, + ADD) */
    ui.ev_keep = 0;
    ui.ev_id = (uint8_t)id;
    ui.ev_step = (uint8_t)step;
}
/* the row showing c (EVC), selected; 0: not listed */
static int auto_pick(uint32_t c)
{
    uint16_t rw[EV_ROWS];
    uint32_t n = ev_list(rw), r;
    for (r = 0; r < n && rw[r] != c; r++)
        ;
    if (r == n)
        return 0;
    ui.ev_row = (uint16_t)r;
    return 1;
}
/* the sound of a track: engine, preset and the parameters that are not the track's own (param_kept) */
static int same_sound(const track_t *a, const track_t *b)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i) && a->p[i] != b->p[i])
            return 0;
    return a->eng_req == b->eng_req && a->preset == b->preset;
}

static uint32_t gated_notes(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].gate != 0;
    return n;
}

static void go_title(const char *title);
static int test_midi(void)
{
    int bad = 0;
    track_t *a, *b;
    ui_power_on();
    song.sel = 1;
    midi_hint = 0;
    midi_event(0x90, 0, 60, 100); midi_event(0x90, 9, 61, 100);
    bad += check("ROUT CH1-4 (default): channel 1 -> part 1, channel 10 ignored",
                 song.g[G_ROUTE] == 0 && MIDI_NOTE_AT(0, 60) == 1u && !MIDI_NOTE_AT(9, 61) && !gated_notes(&trk[1]));
    bad += check("a note into another track tells the UI", midi_hint == 1u);
    frame(); bad += check("MIDI IN -> T1: no header message", !msg_is("MIDI IN -> T1"));
    song.g[G_ROUTE] = 1;
    midi_event(0x80, 0, 60, 0); midi_event(0x90, 0, 62, 100);
    bad += check("ROUT changes: note-off releases original owner, new note uses selection",
                 !gated_notes(&trk[0]) && MIDI_NOTE_AT(0, 62) == 2u && midi_track(3) == &trk[1]);
    song.sel = 0; midi_event(0x80, 0, 62, 0);
    bad += check("note-off after selection follows the note-on's track", !MIDI_NOTE_AT(0, 62));
    midi_event(0x80, 9, 61, 0);
    ui_power_on();
    song.g[G_ROUTE] = 1;
    midi_event(0x90, 0, 60, 100);
    song.sel = 1;
    midi_event(0x90, 0, 60, 100);
    bad += check("same MIDI channel/pitch on a new selected track releases its old owner",
                 !gated_notes(&trk[0]) && gated_notes(&trk[1]) && MIDI_NOTE_AT(0, 60) == 2u);
    midi_event(0x80, 0, 60, 0);
    midi_event(0x80, 0, 60, 0);
    bad += check("both note-offs after a MIDI ownership change leave neither track held",
                 !gated_notes(&trk[0]) && !gated_notes(&trk[1]) && !MIDI_NOTE_AT(0, 60));
    ui_power_on();
    song.sel = 1; song.g[G_ROUTE] = 1;
    midi_event(0x90, 0, 61, 100);
    song.g[G_ROUTE] = 0;
    midi_event(0x90, 0, 61, 100);
    midi_event(0x80, 0, 61, 0);
    bad += check("same channel/pitch across a ROUT change cannot leave its previous part held",
                 !gated_notes(&trk[1]) && !gated_notes(&trk[0]) && !MIDI_NOTE_AT(0, 61));
    {
        uint32_t hold;
        for (hold = 0; hold < 2u; hold++) {
            ui_power_on();
            song.g[G_ROUTE] = 1;
            trk[0].p[P_AMODE] = 1; trk[0].p[P_AHOLD] = (int16_t)hold;
            midi_event(0x90, 0, 60, 100);
            song.sel = 1;
            midi_event(0x90, 0, 60, 100);
            bad += check("MIDI ownership transfer releases old ARP keys and respects explicit HOLD",
                         !trk[0].arp_phys && trk[0].nheld == hold && MIDI_NOTE_AT(0, 60) == 2u);
        }
    }
    ui_power_on();
    trk[1].p[P_AMODE] = trk[1].p[P_AHOLD] = 1;
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 1, 64, 100);
    song.playing = 1;
    {
        uint32_t i, held = 0;
        for (i = 0; i < MQ; i++) midi_in_event(0x643C9909u);
        midi_in_event(0x003C8908u);                      /* note-off lost to a full ring */
        events_block(CTL);
        for (i = 0; i < NTRK * NVOICE; i++) held += trk[i / NVOICE].v[i % NVOICE].gate;
        bad += check("MIDI overflow releases held notes and latched ARP, keeps transport running",
                     !held && !trk[1].nheld && !trk[1].arp_phys && !MIDI_NOTE_AT(0, 60) &&
                     !MIDI_NOTE_AT(1, 64) && !midi_in_overflow && mi_r == mi_w && song.playing);
        midi_in_event(0x643D9009u);
        events_block(CTL);
        bad += check("MIDI accepts a fresh note after overflow recovery", MIDI_NOTE_AT(0, 61) == 1u && trk[0].v[0].gate);
    }
    {   /* b21: MIDI IN is a row of MENU > MIDI (it was GLO > MIDI K3): the project's G_ROUTE, stored 0 / 1 as ever, right = ANY CHANNEL, left = PART CHANNEL; the part's channels beside it, 1 .. 16 */
        int16_t r0 = song.g[G_ROUTE];
        int ok = 1;
        ui_power_on();
        hold(B_HOME);
        song.g[G_ROUTE] = 0;
        ui.menu_sel = MI_MIDIIN; frame();
        ok &= ui.menu == 1 && menu_tab() == MTAB_MIDI && str_eq(menu_vname(MI_MIDIIN, menu_get(MI_MIDIIN)), "PART CHANNEL");
        turn(EN_K1, 1); ok &= song.g[G_ROUTE] == 1 && str_eq(menu_vname(MI_MIDIIN, menu_get(MI_MIDIIN)), "ANY CHANNEL");
        turn(EN_K3, -1); ok &= song.g[G_ROUTE] == 0;
        ui.menu_sel = MI_CH1;
        turn(EN_K1, 5); ok &= midi_ch_get(0) == 5u && midi_ch_get(1) == 1u && song.g[G_ROUTE] == 0 && str_eq(menu_vname(MI_CH1, menu_get(MI_CH1)), "6");
        turn(EN_K1, -5); ok &= midi_ch_get(0) == 0u && str_eq(menu_vname(MI_CH1, menu_get(MI_CH1)), "1");
        ui.menu_sel = MI_CH2;
        turn(EN_K2, 40); ok &= midi_ch_get(1) == 15u && str_eq(menu_vname(MI_CH2, menu_get(MI_CH2)), "16");
        midi_ch_put(1, 1u);
        menu_close();
        song.g[G_ROUTE] = r0;
        bad += check("MENU > MIDI: MIDI IN PART CHANNEL / ANY CHANNEL (G_ROUTE 0 / 1), PART 1 and PART 2 CHANNEL 1 .. 16", ok);
    }
    return bad;
}

static void go_title(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    if (i >= NPAGES) {                                  /* (a scene on a renamed or removed page: stop loudly, ui.page = NPAGES would read past PAGES) */
        fprintf(stderr, "go_title: no page titled \"%s\"\n", title);
        abort();
    }
    ui.page = (uint8_t)i;
    page_entered();
}

/* key k of colour black (1) / white (0) at place p (seq.c key_place) */
static uint32_t key_at(int black, uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) == black && key_place(k) == p)
            return k;
    return 0;
}
static void tap_key(uint32_t k)                   /* a key down for a frame, then up */
{
    fm1_in.notes |= 1u << k;
    host_notes |= 1u << k;
    frame();
    fm1_in.notes &= ~(1u << k);
    frame();
}
static int test_screen(void)
{
    int bad = 0;
    ui_power_on();
    ui_say("STOP TO SAVE", "");
    ui.force = 1;
    ui_draw();
    bad += check("a message keeps the header's transport and BPM (drawn right of x 80)", ui.msg_t != 0);
    ui.uboot = 3;
    ui.menu = 1;
    ui.force = 1;
    ui_draw();
    bad += check("UPDATE MODE countdown drawn over the menu", ui.force == 0);
    ui.uboot = 0;
    ui.menu = 0;
    return bad;
}

/* 1.0.5: the MENU in tabs (ui_menu.c, menu_items.c MI_TAB): every tab's rows in a run; ALGORITHM and PRESETS do nothing, SELECT walks
 * the rows across the tabs, any of KNOB 1..4 and OCT+ / OCT- change a value, OCT+ opens BUTTON MAP and ABOUT, HOME closes (OCT- not);
 * reopened at the same tab and row; the tabs slide with ANIM ON (only their strip drawn again), snap with ANIM OFF.
 * DUELL 0.2.14: rows of one or two units (a two-line label), at most MPAGE_UNITS (7) a page,
 * every label and its widest value fit the row (208 px between the label's pen and the value's right edge), every editor name at most
 * 12 characters, the tabs DISPLAY PANEL MIDI AUDIO SYSTEM with the owner's rows; a tab with pages says "SYSTEM 1/2" in its pill */
static void wdt_ms(void) { fm1_ms++; }
static void wdt_key(void) { fm1_ms++; if (fm1_ms % 50u == 0u) fm1_in.notes = 1u; }   /* a key pressed after a moment */
static int32_t menu_value_w(uint32_t row, uint32_t v)  /* the width a row's value takes at the right (ui_menu.c menu_row) */
{
    const char *n = menu_vname(row, v);
    char b[8] = "0.4";
    if (MI_ASK(row))
        return 12 + 6 + text_w(&AF_M, row == MI_INITSND ? "PART 2" : row == MI_LEARNCLR ? "128 CC" : "128");   /* (the chevron and what it acts on, at its widest) */
    if (!menu_valued(row))
        return 12;                                       /* (the chevron) */
    if (row == MI_HOLD || row == MI_TUNE)
        return text_w(&AF_S, row == MI_TUNE ? "Hz" : "s") + 3 + text_w(&AF_M, row == MI_TUNE ? n : b);
    if (menu_n(row) == 2u && (str_eq(menu_vname(row, 0), "ON") || str_eq(menu_vname(row, 0), "OFF")))
        return 26;                                       /* (the switch) */
    if (row == MI_COLOR)
        return 74 + 6 + text_w(&AF_M, n);
    return text_w(&AF_M, n);
}
/* a row the editor has no setting of its own for (editor_menu.c ED_MENU): its name goes to no 12-character list */
static int menu_own_row(uint32_t row) { return (row >= MI_MIDIIN && row <= MI_DNOTE2) || row == MI_INITSND || row == MI_DELSND; }
#define MENU_FIT_GAP 8                                   /* (at least this much between a label and its value) */
static int menu_row_fits(uint32_t row, int print)
{
    const char *l = menu_label(row);
    char l1[24];
    uint32_t n = 0, v, k;
    int32_t wv = 0, w1, w2 = 0;
    while (l[n] && l[n] != '\n' && n + 1u < sizeof l1) { l1[n] = l[n]; n++; }
    l1[n] = 0;
    w1 = text_w(&AF_M, l1);
    if (l[n] == '\n')
        w2 = text_w(&AF_S, l + n + 1);
    k = menu_valued(row) ? (row == MI_TUNE ? 2u : menu_n(row)) : 1u;
    for (v = 0; v < k; v++) {                           /* (TUNE: its ends, "415.3" and "466.2" Hz) */
        int32_t w = menu_value_w(row, row == MI_TUNE ? (v ? TUNE_N - 1u : 0u) : v);
        if (w > wv) wv = w;
    }
    if (print)
        printf("    menu row %-12s label %3d / %3d, value %3d, room %3d\n", MI_NAME[row], w1, w2, wv, MR_VR - MR_LX);
    return w1 + MENU_FIT_GAP + wv <= MR_VR - MR_LX && w2 + MENU_FIT_GAP + wv <= MR_VR - MR_LX && (str_len(MI_NAME[row]) <= 12u || menu_own_row(row));   /* (the editor's names: 12 characters; a row it has not may be longer) */
}
#if FELUCCA_CDC
#define MI_SER_ROW MI_SERIAL,                            /* (the USB SERIAL row exists in developer builds only: memory trim 1) */
#else
#define MI_SER_ROW
#endif
static int test_menu_tabs(void)
{
    int bad = 0, ok = 1, fit = 1;
    uint32_t t, i, n, u, pg;
    static const uint8_t WANT[MTAB_COUNT][12] = {
        {MI_COLOR, MI_LEDS, MI_SCLLED, MI_ANIM, MI_SCROFF, 0xFF},   /* (NOTES LEFT: no row since b10 ui-b, owner 2026-11-12: the capsule has no voices count; its bit and editor id stay) */
        {MI_MODERECALL, MI_HOMEPG, MI_ACCEL, MI_HOLD, MI_CHADD, MI_PREVIEW, MI_PERFLEAVE, 0xFF},
        {MI_NOTES, MI_MIDIIN, MI_CH1, MI_CH2, MI_LEARN, MI_LEARNCLR, MI_DCH1, MI_DNOTE1, MI_DCH2, MI_DNOTE2, 0xFF},   /* (b21: GLO's MIDI, SIDECHAIN and MIDI LEARN pages; two pages here) */
        {MI_CLICK, MI_CLKLVL, MI_COUNTIN, MI_TUNE, MI_INITSND, 0xFF},
#if DUELL_TEST_MODE
        {MI_RESTORE, MI_PANEL, MI_USBAUDIO, MI_SER_ROW MI_TEST, MI_GUIDE, MI_ABOUT, MI_DELSND, MI_ERASE, 0xFF}};
#else
        {MI_RESTORE, MI_PANEL, MI_USBAUDIO, MI_SER_ROW MI_GUIDE, MI_ABOUT, MI_DELSND, MI_ERASE, 0xFF}};
#endif
    static const char *const NAMES[] = {"COLOR", "LEDS", "SCALE LEDS", "ANIMATION", "SCREEN OFF", "NOTES LEFT", "CPU METER",   /* (CPU METER: retired in 1.1, no tab, no page; the row is kept for its stored bit and editor id) */
                                        "MULTI LOAD", "HOME OPENS", "KNOB ACCEL", "BUTTON HOLD", "STEP KEYS", "STEP PREVIEW", "PERF LEAVE",
                                        "NOTES", "MIDI IN", "PART 1 CHANNEL", "PART 2 CHANNEL", "MIDI LEARN", "CLEAR LEARNED",
                                        "PART 1 DUCK CHANNEL", "PART 1 DUCK NOTE", "PART 2 DUCK CHANNEL", "PART 2 DUCK NOTE",
                                        "CLICK", "CLICK LEVEL", "COUNT-IN", "TUNE", "INITIALIZE SOUND",
                                        "RESTORE LAST", "BUTTON MAP", "USB AUDIO"
#if FELUCCA_CDC
                                        , "USB SERIAL"
#endif
    };
    for (t = 0; t < MTAB_COUNT; t++) {
        uint32_t f = mtab_first(t), used[4] = {0, 0, 0, 0};
        n = mtab_rows(t);
        ok &= n >= 1u && f < MI_COUNT;
        for (i = 0; i < MI_COUNT; i++)                  /* its rows in one run */
            ok &= (MI_TAB[i] == t) == (i >= f && i < f + n);
        for (i = 0; i < n; i++) {                       /* the owner's rows, in his order */
            ok &= WANT[t][i] == f + i;
            pg = menu_place(f + i, &u);
            ok &= pg < 4u && u + menu_units(f + i) <= MPAGE_UNITS && (menu_units(f + i) == 1u || menu_units(f + i) == 2u);
            if (pg < 4u) used[pg] += menu_units(f + i);
            if (i) {                                    /* (each row after the one before it: same page further down, or the next page's top) */
                uint32_t u0, p0 = menu_place(f + i - 1u, &u0);
                ok &= (pg == p0 && u == u0 + menu_units(f + i - 1u)) || (pg == p0 + 1u && u == 0u);
            }
            if (!menu_row_fits(f + i, 0)) {
                menu_row_fits(f + i, 1);
                fit = 0;
            }
        }
        ok &= WANT[t][n] == 0xFF;
        for (pg = 0; pg < mtab_pages(t); pg++)
            ok &= used[pg] >= 1u && used[pg] <= MPAGE_UNITS;
    }
    for (i = 0; i < NELEM(NAMES); i++)
        ok &= str_eq(MI_NAME[i], NAMES[i]);
    ok &= mu_y(MPAGE_UNITS) - 1 + MP_PAD <= MK_Y - 6;    /* (a full page: the panel ends 6 px above the key hints) */
#if FELUCCA_CDC
    ok &= menu_units(MI_SERIAL) == 2u && str_eq(menu_label(MI_SERIAL), "USB SERIAL\nDEVELOPER CONSOLE");
#endif
    ok &= str_eq(menu_label(MI_ACCEL), "KNOB ACCELERATION") && str_eq(MI_NAME[MI_ACCEL], "KNOB ACCEL") && str_eq(menu_label(MI_LEDS), "LIGHTS") && str_eq(menu_label(MI_PERFLEAVE), "LEAVING PERFORM");   /* (DUELL 1.1 label audit: the device says ACCELERATION, LIGHTS, LEAVING PERFORM; MI_NAME stays the editor's key) */
    ok &= mtab_pages(MTAB_DISPLAY) == 1u && mtab_pages(MTAB_PANEL) == 1u && mtab_pages(MTAB_MIDI) == 2u && menu_place(MI_DCH1, &u) == 1u && u == 0u && mtab_pages(MTAB_AUDIO) == 1u &&
          mtab_pages(MTAB_SYSTEM) == 1u + DUELL_TEST_MODE;   /* (SYSTEM: 7 units in the release, 8 with TEST: 2 pages) */
    for (i = 0; i < MI_COUNT; i++) ok &= (MI_TAB[i] < MTAB_COUNT) == (i != MI_CPU && i != MI_NOTESLEFT);   /* (every row is on a tab but the retired CPU METER and NOTES LEFT) */
    {   /* the tab bar: one equal gap between every two tabs (never overlapping) at every place of the slide, inside MT_X0..MT_X1, whichever row (and page) is selected */
        int32_t a[MTAB_COUNT], x[MTAB_COUNT], w[MTAB_COUNT], p;
        for (n = 0; n < MI_COUNT; n++)
            for (p = 0; p <= (int32_t)(MTAB_COUNT - 1u) * MT_ONE; p += 4) {
                ui.menu_sel = (uint8_t)n;
                mt.pos = (int16_t)p;
                mt_layout(a, x, w);
                ok &= x[0] >= MT_X0 && x[MTAB_COUNT - 1u] + w[MTAB_COUNT - 1u] <= MT_X1;
                for (t = 1; t < MTAB_COUNT; t++) ok &= x[t] - (x[t - 1u] + w[t - 1u]) == x[1] - (x[0] + w[0]) && x[t] - (x[t - 1u] + w[t - 1u]) >= 0;   /* (item 119: the four names at 15 px fill the bar: one gap between all, never a negative one) */
            }
    }
    ui_prefs = 0;
    bad += check("0.2.14 MENU: DISPLAY PANEL MIDI AUDIO SYSTEM with the owner's rows and names, in runs; pages of at most 7 units; "
                 "tab gaps constant", ok);
    bad += check("0.2.14 MENU: every label (both lines) and its widest value fit the row, every editor name at most 12 characters", fit);
    {   /* the pages: SELECT onto a row of another page draws that page; the pill says SYSTEM 1/2 / 2/2 (test builds: TEST makes 8 units) */
        char b[16];
        ui_power_on();
        hold(B_HOME);
        ui.menu_sel = MI_GUIDE; ui.force = 1; frames(300);   /* (the tabs slid over from DISPLAY: settled; b9: GUIDE is the last row of page 1 in test builds, USB AUDIO took a unit) */
        mtab_label(MTAB_SYSTEM, b);
        ok = str_eq(b, "SYSTEM") && (DUELL_TEST_MODE ? rows_has(224, 250, "1/2") : !rows_has(224, 250, "1/2"));   /* (item 119: the tab's name is plain, its page counter 1/2 is the footer's) */
#if DUELL_TEST_MODE
        {
            static uint16_t p1[240 * 240];
            memcpy(p1, host_screen, sizeof p1);
            turn(EN_SELECT, 1);                         /* GUIDE -> ABOUT: page 2 (RESTORE LAST 1, BUTTON MAP 1, USB AUDIO 1, USB SERIAL 2, TEST,
                                                         * GUIDE 1 each: 7 units; ABOUT, ERASE DATA on page 2) */
            frame();
            mtab_label(MTAB_SYSTEM, b);
            ok &= ui.menu_sel == MI_ABOUT && menu_page() == 1u && str_eq(b, "SYSTEM") && rows_has(224, 250, "2/2") && memcmp(p1, host_screen, sizeof p1);
            menu_place(MI_ABOUT, &u);
            ok &= u == 0u && menu_place(MI_GUIDE, &u) == 0u && u == 6u;
            turn(EN_SELECT, -1); frame();
            ok &= ui.menu_sel == MI_GUIDE && menu_page() == 0u && !memcmp(p1, host_screen, sizeof p1);   /* (page 1 again, as it was) */
        }
#endif
        menu_close();
        bad += check("0.2.14 MENU: SELECT walks onto the next page and back (the page drawn), the footer counter reads 1/2 / 2/2", ok);
    }

    ui_power_on();
    hold(B_HOME);
    ok = ui.menu == 1 && ui.menu_sel == MI_COLOR && menu_tab() == MTAB_DISPLAY;
    for (i = 0; i < 4u; i++) turn(EN_SELECT, 1);
    ok &= ui.menu_sel == MI_SCROFF;                     /* (DISPLAY's last row since b10 ui-b: NOTES LEFT has none) */
    turn(EN_SELECT, 1); ok &= ui.menu_sel == MI_MODERECALL && menu_tab() == MTAB_PANEL;   /* (SPEC 1.1a: on into the next tab) */
    turn(EN_SELECT, -1); ok &= ui.menu_sel == MI_SCROFF && menu_tab() == MTAB_DISPLAY;
    for (i = 0; i < 3u; i++) turn(EN_SELECT, -1);
    ok &= ui.menu_sel == MI_LEDS;
    bad += check("MENU: SELECT moves the row and goes on across the tab ends (select_test.c: all of them, both ways)", ok);
    ui.menu_sel = MI_LEDS;
    turn(EN_ALGO, 1); turn(EN_ALGO, -1); turn(EN_PRESET, 1); turn(EN_PRESET, -1);
    bad += check("MENU: ALGORITHM and PRESETS do nothing (no tab, no row)", ui.menu_sel == MI_LEDS && ui.menu == 1);
    ui.menu_sel = MI_HOLD;                             /* PANEL: from BUTTON HOLD up to KNOB ACCEL */
    turn(EN_SELECT, -1);
    ok = ui.menu_sel == MI_ACCEL && !(ui_prefs & PREF_ACCEL);
    for (i = 0; i < 4u; i++) {                         /* any of KNOB 1..4: right ON, left OFF */
        turn(EN_K1 + i, 1); ok &= (ui_prefs & PREF_ACCEL) != 0u;
        turn(EN_K1 + i, -1); ok &= !(ui_prefs & PREF_ACCEL);
    }
    ui.menu_sel = MI_CLKLVL;                           /* AUDIO: CLICK LEVEL (LOW MID HIGH) */
    {
        uint32_t v0 = menu_get(MI_CLKLVL);
        turn(EN_K4, 1); ok &= menu_get(MI_CLKLVL) == (v0 < 2u ? v0 + 1u : 2u);
        turn(EN_K2, -1); ok &= menu_get(MI_CLKLVL) == (v0 < 2u ? v0 : 1u);
        menu_put(MI_CLKLVL, (int)v0);
    }
    bad += check("MENU: any of KNOB 1..4 changes the selected row's value in any tab, the menu stays", ok && ui.menu == 1);

    /* OCT+ / OCT-: the next / previous value on every kind of row (as the knobs: stopping at the ends; COLOR wraps) */
    ok = 1;
    for (i = 0; i < MI_COUNT; i++) {
        uint32_t n = menu_n(i), v, j, want;
        if (!menu_valued(i) || i == MI_LEARN)          /* (BUTTON MAP, TEST, GUIDE, ABOUT, ERASE DATA and the asking rows; MIDI LEARN ON closes the menu: midi_control_test.c) */
            continue;
        uint8_t seen[512] = {0};                       /* (0.2.22: TUNE has 510 values) */
        ui.menu_sel = (uint8_t)i;
        for (j = 0; j <= n; j++)                       /* down to the first value (COLOR: round) */
            press(B_OCTDN);
        seen[menu_get(i) & 511u] = 1;
        for (j = 0; j <= n; j++) {                     /* up through every value */
            want = menu_step(i, 1);
            press(B_OCTUP);
            ok &= menu_get(i) == want && ui.menu == 1;
            seen[menu_get(i) & 511u] = 1;
        }
        for (j = 0; j < 512u; j++)
            ok &= seen[j] == (j < n);
        for (j = 0; j <= n; j++) {                     /* and down again */
            want = menu_step(i, -1);
            press(B_OCTDN);
            ok &= menu_get(i) == want && ui.menu == 1;
        }
        v = menu_get(i);                               /* the ends: COLOR wraps, the rest stop */
        if (i == MI_COLOR) {
            menu_put(i, n - 1u); press(B_OCTUP); ok &= menu_get(i) == 0u;
            press(B_OCTDN); ok &= menu_get(i) == n - 1u;
        } else {
            press(B_OCTDN); ok &= menu_get(i) == v;
            for (j = 0; j < n; j++) press(B_OCTUP);
            v = menu_get(i);
            press(B_OCTUP); ok &= menu_get(i) == v && v != menu_step(i, -1);
        }
        want = menu_step(i, -1);                       /* a knob steps as OCT does */
        turn(EN_K3, -1); ok &= menu_get(i) == want && ui.menu == 1;
    }
    ui_prefs = 0; settings_hold = HOLD_DEF; settings_leds = LEDS_DIM;
    menu_put(MI_COLOR, UI_GREY_INDEX);
    song.g[G_TUNE] = TUNE_DEF; song.g[G_ROUTE] = 0; notes_box = 0;
    for (i = 0; i < 4u; i++) sc_put(i, i & 1u ? 36u : SC_CH_DEF);
    midi_ch_put(0, 0u); midi_ch_put(1, 1u);
    bad += check("MENU: OCT+ / OCT- step every value row up / down (COLOR wraps, the rest stop), the menu stays", ok);
    {   /* the ON / OFF rows: up (a knob right, OCT+) is ON, the switch's knob to the right, whichever bit it is */
        static const uint8_t SW[] = {MI_ANIM, MI_ACCEL, MI_SER_ROW MI_RESTORE};
        ok = 1;
        for (i = 0; i < NELEM(SW); i++) {
            ui.menu_sel = SW[i];
            press(B_OCTDN); ok &= str_eq(menu_vname(SW[i], menu_get(SW[i])), "OFF");
            press(B_OCTUP); ok &= str_eq(menu_vname(SW[i], menu_get(SW[i])), "ON");
            turn(EN_K2, -1); ok &= str_eq(menu_vname(SW[i], menu_get(SW[i])), "OFF");
            turn(EN_K2, 1); ok &= str_eq(menu_vname(SW[i], menu_get(SW[i])), "ON");
        }
        ui_prefs = 0;
        bad += check("MENU: on an ON / OFF row OCT+ / a knob right is ON, OCT- / left OFF (ANIM, USB SERIAL, RESTORE LAST too)", ok);
    }
    ui.menu_sel = MI_CLICK;
    press(B_HOME);
    ok = !ui.menu;
    hold(B_HOME);
    ok &= ui.menu == 1 && ui.menu_sel == MI_CLICK && menu_tab() == MTAB_AUDIO;
    frames(500);
    ok &= ui.menu == 1;                                 /* (the hold's release: no tap, the menu stays) */
    hold(B_HOME);
    ok &= !ui.menu;
    frames(1000);
    ok &= !ui.menu;                                     /* (the hold that closed it: no reopen) */
    hold(B_HOME);
    bad += check("MENU: HOME pressed closes it, held too (no reopen); held opens it again at the same tab and row",
                 ok && ui.menu == 1 && ui.menu_sel == MI_CLICK);
    ui.menu_sel = MI_CLICK; for (i = MI_CLICK; i < MI_ABOUT; i++) turn(EN_SELECT, 1);   /* on to SYSTEM: ABOUT */
    ok = ui.menu_sel == MI_ABOUT;
    frame();
    ok &= oct_leds() == OCT_BREATH;                     /* (OCT+ opens, OCT- does nothing: dark) */
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;   /* (no close, no back) */
    turn(EN_K1, -1); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;   /* (a knob left: nothing; right opens it, SPEC 6.2) */
    press(B_OCTUP); ok &= ui.menu == 2;
    ok &= oct_leds() == 1u;                             /* (ABOUT: OCT- back, lit) */
    turn(EN_K1, 1); ok &= ui.menu == 2 && ui.menu_scroll == 18;   /* (0.2.9: KNOB 1 scrolls ABOUT, SELECT goes between its sections) */
    turn(EN_K1, -1); ok &= ui.menu == 2 && ui.menu_scroll == 0;
    turn(EN_SELECT, 2); ok &= ui.menu == 2 && ui.menu_scroll > 1;
    turn(EN_PRESET, 4); ok &= ui.menu == 2;
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;
#if DUELL_TEST_MODE
    turn(EN_SELECT, -2); ok &= ui.menu_sel == MI_TEST;   /* (1.2: INFO, DUELL 0.2.2: TEST) as ABOUT, no scroll (past GUIDE) */
    frame();
    ok &= oct_leds() == OCT_BREATH;
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_TEST;
    press(B_OCTUP); ok &= ui.menu == 3 && oct_leds() == 1u;
    turn(EN_PRESET, 3); turn(EN_K1, 1); turn(EN_ALGO, 1);
    ok &= ui.menu == 3 && ui.menu_sel == MI_TEST;      /* (ABOUT's scroll is kept from before: not checked here) */
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_TEST;
#endif
    ui.menu_sel = MI_PANEL; frame();                    /* (0.2.14: BUTTON MAP, between RESTORE LAST and USB SERIAL) */
    press(B_OCTDN); ok &= ui.menu == 1 && ui.menu_sel == MI_PANEL && oct_leds() == OCT_BREATH;
    {   /* BUTTON MAP: OCT+ starts the setup (nothing pressed here: it times out and keeps the table) */
        panel_t p0 = panel;
        host_wdt_hook = wdt_ms;
        press(B_OCTUP);
        host_wdt_hook = 0;
        ok &= !memcmp(&p0, &panel, sizeof panel) && msg_is("SETUP CANCELLED") && ui.menu == 1;
    }
    {   /* BUTTON MAP: a piano key cancels at once (no 30 s wait), the table kept */
        panel_t p0 = panel;
        uint32_t t = fm1_ms;
        host_wdt_hook = wdt_key;
        press(B_OCTUP);
        host_wdt_hook = 0;
        fm1_in.notes = 0;
        ok &= !memcmp(&p0, &panel, sizeof panel) && msg_is("SETUP CANCELLED") && ui.menu == 1 && fm1_ms - t < 1000u;
    }
    bad += check("MENU SYSTEM: OCT+ opens ABOUT, TEST (OCT- back to the tab) and BUTTON MAP; OCT- does nothing on them", ok);
    ui.menu_sel = MI_ABOUT; press(B_OCTUP);             /* ABOUT, HOME: closed, from the document */
    ok = ui.menu == 2;
    press(B_HOME);
    ok &= !ui.menu && cur_page()->fam == FAM_TRK;   /* (0.2.14: the page HOME OPENS says, one of HOME's) */
    hold(B_HOME); ok &= ui.menu == 1 && ui.menu_sel == MI_ABOUT;   /* (opened at the tabs, ABOUT's row) */
    ui.menu_sel = MI_CLICK; frame();                      /* (a value row) */
    {   /* a value row: OCT- and OCT+ both breathe, each while that way has a value to go to; none lit */
        uint32_t r = ui.menu_sel, want = (menu_step(r, -1) != menu_get(r) ? OCT_BREATH_DN : 0u) |
                                         (menu_step(r, 1) != menu_get(r) ? OCT_BREATH : 0u);
        ok &= menu_valued(r) && oct_leds() == want && want != 0u;
        menu_put(MI_HOLD, 0u); ui.menu_sel = MI_HOLD;   /* HOLD at its first value: OCT- dark, OCT+ breathing */
        ok &= oct_leds() == OCT_BREATH;
        menu_put(MI_HOLD, 1u);                          /* in between: both breathe */
        ok &= oct_leds() == (OCT_BREATH | OCT_BREATH_DN);
    }
    menu_close();
    bad += check("MENU: HOME closes ABOUT too; reopened at the tabs; a value row breathes OCT- / OCT+ where they can go", ok);

    /* the slide: ANIM ON, a few frames from DISPLAY to CONTROL drawing only the tab strip; ANIM OFF, at once */
    ui_power_on();
    hold(B_HOME);
    ui.menu_sel = MI_SCROFF;                                  /* (DISPLAY's last row: SELECT goes on to CONTROL; NOTES LEFT has no row since b10 ui-b) */
    frame();
    turn(EN_SELECT, 1);
    ok = mt.pos > 0 && mt.pos < MT_ONE;                 /* (a step on the way) */
    host_blit_rows = 0; frame();
    ok &= host_blit_rows == (uint32_t)(MP_Y - H_HEAD);  /* (only the strip) */
    for (i = 0; i < 8u && mt.pos != MT_ONE; i++) frame();
    ok &= mt.pos == MT_ONE && i <= 6u;
    host_blit_rows = 0; frame();
    ok &= host_blit_rows == 0u;                         /* (settled: nothing drawn) */
    ui_prefs |= PREF_ANIM_OFF;
    ui.menu_sel = (uint8_t)(mtab_first(MTAB_AUDIO) - 1u);
    turn(EN_SELECT, 1);
    ok &= mt.pos == (int32_t)MTAB_AUDIO * MT_ONE;
    ui_prefs &= ~PREF_ANIM_OFF;
    menu_close();
    bad += check("MENU tabs slide with ANIM ON (their strip only, settled within 6 frames), snap with ANIM OFF", ok);
    return bad;
}

/* GREY is grayscale on every screen: every page of every engine, HOME, the menu, ABOUT, the dialogs (RGB565 gray:
 * R = B, G = 2 R). MONO (black and white, blended per channel) is neutral on every screen: R = B, G within 2 of 2 R
 * (the 5-6-5 rounding of its edges) */
static int screen_gray(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        if ((c >> 11) != (c & 31u) || ((c >> 5) & 63u) != (c >> 11) * 2u)
            return 0;
    }
    return 1;
}
static int screen_neutral(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        int32_t d = (int32_t)((c >> 5) & 63u) - (int32_t)(c >> 11) * 2;
        if ((c >> 11) != (c & 31u) || d < -2 || d > 2)
            return 0;
    }
    return 1;
}
static int mono_screens(uint32_t pal, int (*chk)(void), uint32_t *n)
{
    int ok = 1;
    uint32_t e, i;
    for (e = 0; e < NENGINES; e++) {
        if (!eng_ok(e))
            continue;                               /* (DIGITAL without FELUCCA_FM4: never a track's) */
        for (i = 0; i < NPAGES; i++) {
            ui_power_on(); set_engine_of(TSEL, e); song.playing = 1; song.rec = 1;
            ui.page = (uint8_t)i; page_entered();
            if (!page_visible(i)) continue;
            settings.palette = pal; palette_set(pal);
            memset(host_screen, 0, sizeof host_screen);
            ui.force = 1; ui_draw();
            ok &= chk();
            (*n)++;
        }
        ui_power_on(); set_engine_of(TSEL, e); go_main_to(HP_MORPH);
        settings.palette = pal; palette_set(pal);
        ui.force = 1; ui_draw(); ok &= chk();
    }
    for (i = 0; i < 4u; i++) {
        ui_power_on(); song.rec = 3;
        settings.palette = pal; palette_set(pal);
        if (i < 2u) { ui.menu = (uint8_t)(i + 1u); ui.menu_scroll = 300; }
        else if (i == 2u) ui.confirm = CF_OVR_PROJ;
        else ui.uboot = 2;
        ui.force = 1; ui_draw(); ok &= chk();
    }
    return ok;
}
static int test_mono_screens(void)
{
    int bad = 0, ok;
    uint32_t e, n = 0, nb = 0;
    ok = mono_screens(UI_GREY_INDEX, screen_gray, &n);
    bad += check("GREY: every pixel of every page, HOME, menu, ABOUT, dialog and countdown is gray", ok && n > 200u);
    ok = mono_screens(UI_BW_INDEX, screen_neutral, &nb);
    bad += check("MONO (black and white): every pixel of every page, HOME, menu, ABOUT, dialog and countdown is neutral",
                 ok && nb == n);
    ui_power_on();
    for (e = 0; e < NPALETTES; e++) {               /* the other palettes are not gray: the check sees colour */
        ui_power_on(); palette_set(e); ui.force = 1; ui_draw();
        ok = screen_gray();
        if (e == UI_GREY_INDEX ? !ok : ok) bad += check("palette colour shows on HOME", 0);
    }
    palette_set(UI_GREY_INDEX);
    return bad;
}

/* the rolling digits of the four cards (ui_draw.c roll_*), on a test page over a real one: BPM, SWG, CLK, CDP */
static uint16_t roll_shot[240 * 240];
static const page_t ROLL_PG = {"CLOCK", FAM_TRK, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_CDEPTH}};
static void roll_settle(void)                     /* CLOCK + CDP (0.2.22: TUNE shows 440.0 Hz, too wide for a rolling card), nothing rolling, no knob hot */
{
    uint32_t k;
    go_title("TEMPO");                             /* (any real page: page_over below is what cur_page() returns) */
    page_over = &ROLL_PG;                         /* (cur_page(): its knobs, its cards; a layer's way, ui_layer.c) */
    ui.hot_t = 0; ui.bpm_t = 0;
    for (k = 0; k < 12u; k++) frame();
}
/* host_screen against roll_shot: the pixels that differ inside the box (in = 1) or outside it */
static uint32_t roll_diff(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int in)
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = 0; y < 240; y++)
        for (x = 0; x < 240; x++) {
            int inside = x >= x0 && x < x1 && y >= y0 && y < y1;
            if (inside == in && host_screen[y * 240 + x] != roll_shot[y * 240 + x]) n++;
        }
    return n;
}
static int roll_static_now(void)                  /* the screen is the static render (a forced redraw changes nothing) */
{
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1;
    ui_draw();
    return roll_diff(0, 0, 0, 0, 0) == 0;
}

static void screen_save(const char *dir, const char *name)
{
    char path[512];
    uint32_t i;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) return;
    ui.msg_t = 0; ui.hot_t = 0; ui.force = 1;
    ui_draw();
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);           /* canvas stores panel-order RGB565 */
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}

static uint32_t auto_cur(void) { uint16_t rw[EV_ROWS]; return ev_cur(rw, 0); }

static int test_panel(void)
{
    int bad = 0;
    panel = PANEL_DEFAULT;
    panel.btn[B_PLAY] = panel.btn[B_REC];
    panel_init();
    bad += check("duplicate button mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.enc[EN_K1] = panel.enc[EN_K2];
    panel_init();
    bad += check("duplicate knob mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.btn[B_PLAY] = 255;
    panel_init();
    bad += check("out-of-range panel data recovers without an invalid shift", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.dir[EN_K1] = -1;
    panel_init();
    bad += check("a valid reversed knob mapping is retained", panel.dir[EN_K1] == -1);
    return bad;
}

/* a key goes down / up in a block of its own: vs_block first, as events_block runs it before keyboard_block (item 144: the voices' start limit counts a block's
 * note-ons; a test that calls keyboard_block alone would otherwise pile every press into one block) */
static void key_down(uint32_t k) { fm1_in.notes |= 1u << k; host_notes |= 1u << k; vs_block(); keyboard_block(); }
static void key_up(uint32_t k) { fm1_in.notes &= ~(1u << k); vs_block(); keyboard_block(); }
static uint32_t gates(void)                        /* voices of every track with their key down */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NTRK; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].gate != 0;
    return n;
}
static uint32_t white(uint32_t w) { return key_at(0, w); }

/* the EDIT cycle (DUELL 3.6: ENGINE first, then the engine's pages; tests/engine_page_test.c has the rest) and its memory */
static int engine_cycle(const char *const *want, uint32_t n)   /* EDIT tapped from HOME, then n - 1 times more */
{
    uint32_t i;
    int ok = 1;
    frames(320);
    go_main_to(HP_MORPH); frame();
    for (i = 0; i < n; i++) {
        press(B_EDIT);
        frames(320);                                  /* (taps further apart than a double tap: #83 locks) */
        ok &= str_eq(cur_page()->title, want[i]);
    }
    return ok;
}
static int test_edit_cycle(void)
{
    static const char *const CYC_A[] = {"ENGINE", "EDIT 1", "SUB OSC", "MULTI FILTER", "TWIN FILTER", "VOICE 1/2", "VOICE 2/2", "ENGINE"};   /* (0.2.21, signal order; cloud job H: SUB OSC before filter 1, TWIN FILTER after it, TWIN MOD and CHAIN only while filter 2 runs; cloud job J: ANALOG has no EDIT 2 and no VCF page any more) */
    static const char *const CYC_D[] = {"ENGINE", "EDIT 1", "EDIT 2", "OP1 ENV", "OP2 ENV", "OP3 ENV", "OP4 ENV",
                                        "OP LEVEL", "VOICE 1/2", "VOICE 2/2", "ENGINE"};
    int bad = 0, ok;
    uint32_t i;
    ui_power_on();
    btn_down(B_EDIT); frame();
    ok = at_home();
    btn_up(B_EDIT); frame();
    bad += check("EDIT opens ENGINE, when let go (not on press)", ok && str_eq(cur_page()->title, "ENGINE"));
    for (i = 0, ok = 0; i < NPAGES; i++)
        ok += str_eq(PAGES[i].title, "ENGINE") && PAGES[i].fam == FAM_EDIT;
    bad += check("one ENGINE page, EDIT's (DUELL 3.6)", ok == 1);
    set_engine_of(TSEL, 0);
    TSEL->p[P_TWTYPE] = 0;                              /* (0.2.31: ANALOG's first factory sound runs filter 2, which adds TWIN MOD and TWIN CHAIN; the order is tested with filter 2 off) */
    bad += check("EDIT cycle (ANALOG): EDIT 1 SUB OSC MULTI FILTER TWIN FILTER VOICE 1/2 VOICE 2/2 ENGINE (no EDIT 2: its eighth card is unused)", engine_cycle(CYC_A, NELEM(CYC_A)));
    set_engine_of(TSEL, 1);
    bad += check("EDIT cycle (engine 1 asked for: DIGITAL retired in 0.2.14): ANALOG's", TSEL->eng_req == 0u && engine_cycle(CYC_A, NELEM(CYC_A)));
    for (i = 0, ok = 1; i < NPAGES; i++)
        ok &= !str_eq(PAGES[i].title, "LANES") && !str_eq(PAGES[i].title, "LANES 2") && !str_eq(PAGES[i].title, "OP1 ENV");
    bad += check("DUELL: no LANES / OP ENV pages of Felucca's (their ids are DUELL's)", ok);
    set_engine_of(TSEL, 9);   /* (PHYS: ANALOG has no EDIT 2 now, nor WHEEL) */
    go_title("EDIT 2"); ui.fam_last[FAM_EDIT] = ui.page;
    go_main_to(HP_MORPH); press(B_EDIT);
    bad += check("EDIT remembers its last page (as every family)", str_eq(cur_page()->title, "EDIT 2"));
    return bad;
}

/* DUELL 0.2.9: the RETIRED engines SAMPLE, GRAIN and SLICE (core.h ENGI_RETIRED; engines.c ENG_RETIRED). Stored data that names
 * one loads safely: a patch record of each (as 0.2.8 saved it) stays in the PATCH store, is listed in ALL but under no engine
 * filter, loads onto the part with its engine number and every value kept, plays silent, says NO ENGINE once (not on its notes),
 * shows blank EDIT cards no knob changes, MATRIX slots UNUSED; a ROLL, a MULTI save + load and a project (FUN) round trip keep
 * it; the ENGINE knob leaves it for a real engine, INIT gives ANALOG; ERASE removes the record. Nothing hangs */
static uint64_t part_energy(track_t *t, uint32_t note)   /* |output| over a held note and its release (MASTER at 1.0) */
{
    int32_t o[2u * CTL];
    uint64_t e = 0;
    uint32_t b, i, mq = song.master_q12;
    song.master_q12 = 4096;
    for (b = 0; b < 256u && (t->xf_on || t->eng_req != t->engine); b++)   /* (an engine switch done: its fade) */
        mix_block(o, CTL);
    trk_note_on(t, note, 100);
    for (b = 0; b < 96u; b++) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            e += (uint64_t)(o[i] < 0 ? -o[i] : o[i]);
    }
    trk_note_off(t, note);
    for (b = 0; b < 96u; b++) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            e += (uint64_t)(o[i] < 0 ? -o[i] : o[i]);
    }
    song.master_q12 = mq;
    return e;
}
static int test_retired_engines(void)
{
    static const uint8_t GONE[4] = {1, 4, 10, 13};
    static const char *const NM[4] = {"DIGITAL", "SAMPLE", "DRUM", "SLICE"};
    static const int16_t EV[8] = {3, -12, 41, 1, 112, 17, 100, 127};   /* (stored values of theirs: SET 3, TUNE -12, ..) */
    static project_t q, c;
    static project_store_t st;
    int bad = 0, ok;
    uint32_t g, i, k, n, tot, slot;
    char w[96];
    bad += check("retired: DIGITAL 1, SAMPLE 4, DRUM 10, SLICE 13 and the cut PHASE 2, LOFI 3, VOICE 5, TRIO 6 are in no list (NENG_SHOWN 8), named \"-\", silent placeholders, no factory sound",
                 NENG_SHOWN == 8u && !eng_ok(1) && !eng_ok(2) && str_eq(ENGINES[2]->name, "-") && !ENGINES[2]->npresets && !ds_count(2) && !eng_ok(3) && str_eq(ENGINES[3]->name, "-") && !ENGINES[3]->npresets && !ds_count(3) && !eng_ok(5) && str_eq(ENGINES[5]->name, "-") && !ENGINES[5]->npresets && !ds_count(5) && !eng_ok(6) && str_eq(ENGINES[6]->name, "-") && !ENGINES[6]->npresets && !ds_count(6) && !eng_ok(4) && !eng_ok(10) && !eng_ok(13) && ENGINES[1] == ENGINES[4] &&
                 ENGINES[4] == ENGINES[10] && ENGINES[10] == ENGINES[13] &&
                 str_eq(ENGINES[4]->name, "-") && !ENGINES[4]->npresets && !ds_count(1) && !ds_count(4) && !ds_count(10) && !ds_count(13) &&
                 eng_ok(ENGI_WAVE) && eng_ok(ENGI_GROUND) && eng_ok(ENGI_ATMOS) && eng_vis(NENG_SHOWN - 1u) == ENGI_ATMOS);
    for (g = 0; g < 4u; g++) {
        uint32_t e = GONE[g], other;
        track_t *t;
        up_rec_t r;
        int16_t keep[P_COUNT];
        slot = 100u + g;
        ui_power_on();
        frames(200);
        t = TSEL;
        other = (song.sel + 1u) % NSHOWN;
        trk[other].p[P_MUTE] = 1;
        memset(&r, 0, sizeof r);                         /* a stored patch of the retired engine, as 0.2.8 saved it */
        r.used = UP_USED; r.ver = UP_VER; r.engine = (uint8_t)e; r.np = P_COUNT;
        memcpy(r.name, "OLD SOUND", 9);
        for (i = 0; i < P_COUNT; i++)
            up_set_value(&r, i, i >= P_E0 && i < P_E0 + 8u ? EV[i - P_E0] : t->p[i]);
        up_set_cat(&r, CAT_LEAD);
        k = (uint32_t)up_put(slot, &r);
        ok = (k == 0u || k == 3u) && up_used(slot) && up_engine_raw(slot) == e;   /* (3: no flash in this build, kept in RAM) */
        snprintf(w, sizeof w, "retired %s: a stored patch record of it is accepted and stays in the store", NM[g]);
        bad += check(w, ok);
        ok = sl_engine(slot) == e && !eng_ok(sl_engine(slot));
        for (k = 0; k < NENG_SHOWN; k++)
            ok &= eng_vis(k) != e;
        for (n = 0, k = 0; n < UP_SLOTS; n++)
            k += n == slot;                              /* (the UP_SLOTS slots: it is one entry, its slot's) */
        ok &= k == 1u && list_keep(slot);
        bad += check("  listed once in ALL (the owner finds and erases it), under no engine filter", ok);
        up_load(slot);
        frame();
        ok = t->eng_req == e && !memcmp(&t->p[P_E0], EV, sizeof EV) && str_eq(ENGINES[t->eng_req % NENGINES]->name, "-") &&
             (msg_is(MSG_NO_ENGINE) || str_eq(ui.msg2, MSG_NO_ENGINE));
        bad += check("  loaded: its engine number and every value kept, the engine \"-\", NO ENGINE said", ok);
        frames(1500);
        ok = part_energy(t, 60) == 0u && part_energy(t, 72) == 0u && t->eng_req == e;
        frames(200);
        ok &= !ui.msg_t;
        bad += check("  it plays silent (two notes, the other part muted), NO ENGINE not said again on its notes", ok);
        memcpy(keep, t->p, sizeof keep);
        go_title("EDIT 2");                             /* (T0227: EDIT 2 is the eighth card's page: not in the round of an engine without one) */
        ok = !page_visible(ui.page);
        go_title("EDIT 1");                             /* (item 158, no empty pages: EDIT 1 has no card for it either: not in the round; the EDIT button opens ENGINE) */
        ok &= !page_visible(ui.page);
        go_main();
        open_family(FAM_EDIT);
        ok &= str_eq(PAGES[ui.page].title, "ENGINE");
        go_main();
        frame();
        ok &= !memcmp(keep, t->p, sizeof keep) && str_eq(ENGINES[e]->edit[0].label, "-");
        bad += check("  EDIT 1 / 2: no card, not in the page round (the EDIT button opens ENGINE), no value changed", ok);
        ok = 1;
        for (k = 0; k < 8u; k++)
            ok &= mod_dst_why(t, MD_E1 + (int32_t)k) && str_eq(mod_dst_why(t, MD_E1 + (int32_t)k), "UNUSED");
        bad += check("  MATRIX: every engine slot faded UNUSED", ok);
        go_main_to(HP_MORPH);
        frame();
        morph_roll(1);
        frames(200);
        ok = t->eng_req == e && !memcmp(&t->p[P_E0], EV, sizeof EV);
        bad += check("  a MORPH ROLL: the part stays on it, its engine values untouched (no engine rules)", ok);
        stop_transport();
        project_save(10);                                /* a MULTI (M11) with the part on it: saved, loaded back */
        set_engine_of(t, 0);
        frames(1500);
        project_load(10);
        frame();
        ok = t->eng_req == e && !memcmp(&t->p[P_E0], EV, sizeof EV) && !strncmp(ui.msg, "LOADED", 6) && str_eq(ui.msg2, MSG_NO_ENGINE);
        if (!ok)
            printf("ui:   (multi: engine %u, E0 %d E1 %d, msg \"%s\" / \"%s\")\n", t->eng_req, t->p[P_E0], t->p[P_E1], ui.msg, ui.msg2);
        bad += check("  a MULTI save and load: the part on it again, every value kept; LOADED, then NO ENGINE", ok);
        project_capture(&q);
        ok = proj_pack(&st, &q) && proj_import(&c, &st, sizeof st) && c.t[song.sel].engine == e &&
             !memcmp(&c.t[song.sel].p[P_E0], EV, sizeof EV);
        bad += check("  a project (FUN: autosave, backup) round trip keeps it", ok);
        go_title("ENGINE");
        frame();
        turn(EN_K1, 1);
        frames(100);
        ok = eng_ok(t->eng_req) && t->eng_req != e;
        bad += check("  ENGINE KNOB 1 leaves it for a real engine", ok);
        t->eng_req = (uint8_t)e;
        set_engine(t->eng_req);                          /* INIT on such a part, the editor's ENG */
        ok = t->eng_req == 0u;
        bad += check("  INIT (a pick of the retired number): ANALOG", ok);
        up_load(slot);                                   /* (K4 RESTORE acts on the slot the selected part plays, upreset.c patch_restore_do: INIT above took the part off it, so it plays the slot again first) */
        frame();
        t->p[P_E0 + 1] = 99;                             /* an unsaved edit */
        patch_restore_do(slot);
        bad += check("  K4 RESTORE reloads the saved record (the unsaved edit gone) and keeps it (RESTORE ALL / the editor's erase remove it)",
                     up_used(slot) && slot_of(t) == slot && t->p[P_E0 + 1] == EV[1] && t->eng_req == e && !strncmp(ui.msg, "RESTORED", 8));
        sl_restore(slot);                                /* (the record out of the way for the next engine) */
        trk[other].p[P_MUTE] = 0;
    }
    ui_power_on();
    return bad;
}

static void oct_back(void) { btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame(); }

/* a pixel of the STEP page's piano roll (ui_graph.c graph_roll) that is a bar's colour (tests/ratchet_test.c) */
static int pr_is_bar(uint32_t x, uint32_t y)
{
    uint16_t c = swap16(host_screen[y * 240u + x]);
    return c == T_THEME || c == T_ACCENT || c == T_TEXT;
}

static uint32_t gated(const track_t *t, uint32_t note)   /* voices of t sounding note with their gate on */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate && (note > 127u || t->v[i].note == note);
    return n;
}

#ifndef UI_TEST_NO_MAIN
/* L is a sparse face (tools/gen_aa_font.py L_CHARS): every string drawn in it has all its glyphs */
static int test_large_face(void)
{
    static const char *const FIXED[] = {"FELUCCA", "0123456789"};   /* main.c, ui_menu.c; ui_screen.c draw_uboot */
    uint32_t i, missing = 0;
    const char *s;
    for (i = 0; i < NB + NE + 2u; i++)                              /* ui_input.c setup_show: the control names */
        for (s = i < NB ? B_NAME[i] : i < NB + NE ? E_NAME[i - NB] : FIXED[i - NB - NE]; *s; s++)
            missing += glyph_at(&AF_L, (uint8_t)*s) < 0;
    {   /* DUELL 1.1 (item 118): the five-page SETUP / GUIDE draws its headings and option names in L as literals (ui_guide.c guide_content, guide_option); no text table any more */
        static const char *const GUIDE_L[] = {"LAYER", "STEREO", "DUEL", "PART MARKER", "PERFORM MODE", "QUICK EDIT", "STOP ALL", "RESET A KNOB", "SAVE A PATCH", "PARAMETER LOCK", "SOUNDS AND MORPH", "LATER", "NOW"};
        for (i = 0; i < sizeof GUIDE_L / sizeof GUIDE_L[0]; i++)
            for (s = GUIDE_L[i]; *s; s++)
                missing += glyph_at(&AF_L, (uint8_t)*s) < 0;
    }
    return check("the L face holds every glyph of the strings drawn in it", !missing);
}

/* The FM6 algorithm charts (ui_graph.c graph_fm6: FM6_CELL, its routes fm6_routes and feedback operator
 * fm6_fb_op read from fm6_core.c FM6_ALG) against the 32 algorithms of 6-operator FM written out here as
 * "source>destination" routes, the carriers and the operator with feedback (fm6_core.c's: on algorithms 4 and
 * 6 the loop is the sixth operator's own, as msfa plays it). Also against the core itself: the carriers
 * fm6_carriers (fm6_car_ops), the feedback flags. The layout: the carriers on the bottom row and only they, a modulator one
 * row above everything it modulates, one operator per cell, columns 0..5, at most 4 rows. (The charts as drawn:
 * tests/ui_render.c's lint, fm6_lint.) */
static int test_fm6_charts(void)
{
    static const struct { const char *r, *car; char fb; } ALGS[32] = {
        {"2>1 4>3 5>4 6>5", "13", '6'}, {"2>1 4>3 5>4 6>5", "13", '2'}, {"2>1 3>2 5>4 6>5", "14", '6'},
        {"2>1 3>2 5>4 6>5", "14", '6'}, {"2>1 4>3 6>5", "135", '6'}, {"2>1 4>3 6>5", "135", '6'},
        {"2>1 4>3 5>3 6>5", "13", '6'}, {"2>1 4>3 5>3 6>5", "13", '4'}, {"2>1 4>3 5>3 6>5", "13", '2'},
        {"2>1 3>2 5>4 6>4", "14", '3'}, {"2>1 3>2 5>4 6>4", "14", '6'}, {"2>1 4>3 5>3 6>3", "13", '2'},
        {"2>1 4>3 5>3 6>3", "13", '6'}, {"2>1 4>3 5>4 6>4", "13", '6'}, {"2>1 4>3 5>4 6>4", "13", '2'},
        {"2>1 3>1 5>1 4>3 6>5", "1", '6'}, {"2>1 3>1 5>1 4>3 6>5", "1", '2'}, {"2>1 3>1 4>1 5>4 6>5", "1", '3'},
        {"2>1 3>2 6>4 6>5", "145", '6'}, {"3>1 3>2 5>4 6>4", "124", '3'}, {"3>1 3>2 6>4 6>5", "1245", '3'},
        {"2>1 6>3 6>4 6>5", "1345", '6'}, {"3>2 6>4 6>5", "1245", '6'}, {"6>3 6>4 6>5", "12345", '6'},
        {"6>4 6>5", "12345", '6'}, {"3>2 5>4 6>4", "124", '6'}, {"3>2 5>4 6>4", "124", '3'},
        {"2>1 4>3 5>4", "136", '5'}, {"4>3 6>5", "1235", '6'}, {"4>3 5>4", "1236", '5'},
        {"6>5", "12345", '6'}, {"", "123456", '6'}};
    uint32_t a, k, j, routes = 1, layout = 1, core = 1;
    for (a = 0; a < 32u; a++) {
        uint8_t m[6], want[6] = {0, 0, 0, 0, 0, 0};
        uint32_t car = 0, ok = 1, fbs = 0;
        const char *s;
        for (s = ALGS[a].r; *s; s++)
            if (*s == '>') want[s[1] - '1'] |= (uint8_t)(1u << (s[-1] - '1'));
        for (s = ALGS[a].car; *s; s++) car |= 1u << (*s - '1');
        fm6_routes(a, m);
        if (memcmp(m, want, 6) || fm6_fb_op(a) != (uint32_t)(ALGS[a].fb - '1')) {
            printf("ui: FM6 algorithm %u: the chart's routes or feedback differ from the written ones\n", a + 1u);
            routes = 0;
        }
        for (k = 0; k < 6u; k++)                                    /* the core: who writes the output, who has FB */
            fbs += (FM6_ALG[a][k] & 0xC0u) == 0xC0u;
        if (fm6_car_ops(a) != car || fbs != 1u) {
            printf("ui: FM6 algorithm %u: fm6_core.c's carriers / feedback differ\n", a + 1u);
            core = 0;
        }
        for (k = 0; k < 6u; k++) {
            uint32_t row = FM6_CELL[a][k] >> 4, outs = 0;
            if ((row == 0u) != ((car >> k) & 1u) || (FM6_CELL[a][k] & 0x0Fu) > 5u || row > 3u) ok = 0;
            for (j = 0; j < 6u; j++) {
                if (j != k && FM6_CELL[a][j] == FM6_CELL[a][k]) ok = 0;
                if (m[j] >> k & 1u) { outs++; if (FM6_CELL[a][k] >> 4 != (FM6_CELL[a][j] >> 4) + 1u) ok = 0; }
            }
            if (!outs && !((car >> k) & 1u)) ok = 0;               /* every operator heard */
        }
        if (!ok) { printf("ui: FM6 algorithm %u: the chart's layout is off\n", a + 1u); layout = 0; }
    }
    return check("FM6 charts: the 32 algorithms' routes, carriers and feedback operator equal fm6_core.c's", routes && core) +
           check("FM6 charts: carriers on the bottom row, modulators a row up, one per cell, at most 4 rows", layout);
}

/* DUELL WAVE (engine 14): its favourites live in row 1 (DIGITAL's, retired) bytes 16..31, never in row 14 (the MIDI LEARN map) or
 * DIGITAL's byte 0 (which the settings import clears); a setting saved and read back keeps them */
static int test_wave_favorites(void)
{
    persist_t p;
    uint8_t ml[32], dg0;
    int ok;
    ui_power_on();
    memcpy(ml, favorites.factory[14], sizeof ml);
    dg0 = favorites.factory[1][0];
    ok = !favorite_has(ENGI_WAVE, 0) && favorite_set(ENGI_WAVE, 0, 1) && favorite_set(ENGI_WAVE, 9, 1) && favorite_has(ENGI_WAVE, 0) &&
         favorite_has(ENGI_WAVE, 9) && !favorite_has(ENGI_WAVE, 1) && !favorite_set(ENGI_WAVE, 128, 1);
    ok &= !memcmp(ml, favorites.factory[14], sizeof ml) && favorites.factory[1][0] == dg0 &&
          favorites.factory[1][16] == 1u && favorites.factory[1][17] == 2u;
    settings_export(&p);
    memset(&favorites, 0, sizeof favorites);
    ok &= settings_import(&p, sizeof p) == 1 && favorite_has(ENGI_WAVE, 0) && favorite_has(ENGI_WAVE, 9);
    ok &= favorite_set(ENGI_WAVE, 0, 0) && favorite_set(ENGI_WAVE, 9, 0) && !favorites.factory[1][16] &&
          !favorites.factory[1][17];
    return check("WAVE's favourites (engine 14): row 1 bytes 16..31, the MIDI LEARN map and DIGITAL's byte untouched, kept through a settings save", ok);
}

static int test_engines_shown(void)
{
    int bad = 0, ok = 1;
    uint32_t i, k, e, total, seen = 0, all = ((1u << NENGINES) - 1u) & ~((1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 10) | (1u << 13));   /* (retired: DIGITAL SAMPLE GRAIN DRUM SLICE; cut: PHASE LOFI VOICE TRIO) */
    int16_t p[P_COUNT];
    uint8_t v[FP_SIZE + 1u];
    ui_power_on();
    bad += check("power-on: track 2 is FM6 PAD (TRK_DEF, was DIGITAL PAD)", trk[1].eng_req == ENGI_FM6 &&
                 str_eq(ENGINES[ENGI_FM6]->presets[trk[1].preset].name, "PAD"));
    for (i = 0; i < UP_SLOTS; i++)                      /* (the UP_SLOTS slots: on a fresh unit each plays its factory sound, but the USER slots) */
        seen |= 1u << sl_engine(i);
    total = UP_SLOTS;
    bad += check("PRESETS: the list holds every engine's presets but the retired DIGITAL SAMPLE DRUM SLICE and the cut PHASE, LOFI, VOICE, TRIO",
                 seen == all && NENG_SHOWN == NENGINES - 8u);
    for (i = 0, seen = 0, e = 0; i < NENG_SHOWN; i++) {   /* (DUELL: PATCHES' KNOB 2 is TYPE; the engine step is the table's) */
        e = eng_step(e, 1);
        seen |= 1u << e;
    }
    bad += check("engine step: the engines in order, DIGITAL, DRUM and the retired ones skipped, back to the first",
                 seen == all && e == 0u && eng_step(0, 1) == ENGI_FM6 && eng_step(ENGI_FM6, 1) == 7u &&
                 eng_step(ENGI_FM6, -1) == 0u && eng_step(0, -1) == eng_vis(NENG_SHOWN - 1u));
    {   /* the display order (engines.c ENGINE_ORDER): every engine one can pick once; the PRESETS list follows it */
        static const char *const ORDER[] = {"ANALOG", "FM6", "WHEEL", "PHYS", "NOISE", "WAVE", "GROUND", "ATMOS"};
        uint32_t r = 0, n = 0;
        ok = NENG_SHOWN == NELEM(ORDER);
        for (i = 0; ok && i < NENG_SHOWN; i++)
            ok &= str_eq(ENGINES[eng_vis(i)]->name, ORDER[i]) && eng_rank(eng_vis(i)) == i && eng_ok(eng_vis(i));
        for (i = 0; i < UP_SLOTS; i++) {               /* (DUELL: the PRESETS list is sorted by category across engines, not by engine) */
            e = sl_engine(i);
            if (e < NENGINES && !(r & (1u << e))) {
                r |= 1u << e;
                n++;
            }
        }
        bad += check("engines shown ANALOG FM6 WHEEL PHYS NOISE WAVE GROUND ATMOS (ENGINE_ORDER; DIGITAL, DRUM hidden; SAMPLE SLICE retired); the PRESETS list holds each",
                     ok && r == all && n == NENG_SHOWN);
    }
    /* a user preset stored with a retired engine (DIGITAL, 1): kept as it is (no conversion since 0.2.14), it loads onto the silent placeholder */
    {
        up_rec_t r;
        memset(&r, 0, sizeof r);
        r.used = UP_USED;
        r.ver = UP_VER;
        r.engine = 1;
        r.np = P_COUNT;
        memcpy(r.name, "OLD PAD", 7);
        for (i = 0; i < P_COUNT; i++)
            up_set_value(&r, i, param_desc_of(0, i)->def);
        up_put(7, &r);
    }
    up_load(7);
    bad += check("a DIGITAL saved patch (retired): kept in the bank, loads onto the placeholder engine 1 (silent, NO ENGINE), not converted",
                 TSEL->eng_req == 1u && up_rec(7)->engine == 1u && TSEL->user == 8u && ENGINES[1]->npresets == 0u);
    set_engine_of(TSEL, 1);
    {
        char nm1[16];
        sound_name(TSEL, nm1);
        bad += check("engine 1 asked for (the editor's ENG, INIT on such a part): ANALOG; it is still the saved sound by name, and no factory sound (b24: DS_NONE, was the engine's first)",
                     TSEL->eng_req == 0u && TSEL->preset == DS_NONE && TSEL->user == 8u && str_eq(nm1, "OLD PAD"));
    }
    {   /* favourites of DIGITAL presets (settings PER4): cleared on import, not moved */
        persist_t pe;
        memset(&pe, 0, sizeof pe);
        pe.magic = PERSIST_MAGIC;
        pe.panel = PANEL_DEFAULT;
        pe.favorites.factory[1][0] = 1u << 5 | 1u << 7;
        settings_import(&pe, (int)sizeof pe);
        bad += check("favourites of DIGITAL presets: engine 1's byte cleared, none moved to FM6", !favorites.factory[1][0] &&
                     !favorite_has(ENGI_FM6, 4) && !favorite_has(ENGI_FM6, 7));
        memset(&favorites, 0, sizeof favorites);
    }
    return bad;
}


static uint32_t lit_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++) {
        uint8_t q = led_pos[14u + k];
        m |= (uint32_t)(q != 0xFF && ((l[q >> 3] >> (q & 7u)) & 1u)) << k;
    }
    return m;
}

/* #35: every idle button and key glows dim, the active ones are lit; a map of the keys' own stays lit / dark */
static int test_idle_glow(void)
{
    int bad = 0, ok;
    ui_power_on();
    ui_leds();
    memset(led_pos, 0xFF, sizeof led_pos);
    led_pos[panel.btn[B_HOME]] = 0u << 3 | 1u;
    led_pos[panel.btn[B_ENV]] = 0u << 3 | 2u;
    led_pos[panel.btn[B_PLAY]] = 0u << 3 | 3u;
    led_pos[14u + 0u] = 1u << 3 | 1u;              /* keys 1 and 2 */
    led_pos[14u + 1u] = 1u << 3 | 2u;
    go_main_to(HP_MORPH);
    settings_leds = LEDS_DIM;                      /* MEDIUM: the idle ones at the mid level (1 frame in 4), no glow */
    ui_leds();
    bad += check("MEDIUM: HOME lit, ENV at the mid level (PLAY's red LED dark when stopped, its green lit), the keys too, no glow, none lit",
                 fm1_led[0] == 2u && fm1_led_mid[0] == 6u && fm1_led_dim[0] == 0u && fm1_led[1] == 0u && fm1_led_mid[1] == 6u &&
                 fm1_led_dim[1] == 0u);
    settings_leds = LEDS_DIM_LO;                   /* LOW: the minimum glow */
    ui_leds();
    bad += check("HOME: its button lit, ENV glows (PLAY stopped: green), the keys glow, none lit",
                 fm1_led[0] == 2u && fm1_led_dim[0] == 6u && fm1_led[1] == 0u && fm1_led_dim[1] == 6u && fm1_led[8] == 2u);
    fm1_in.notes = 1u;
    song.playing = 1;
    ui_leds();
    ok = fm1_led[0] == 10u && (fm1_led_dim[0] & 8u) == 0u && fm1_led[8] == 0u && fm1_led[1] == 0u && fm1_led_ktop[1] == 2u &&
         fm1_led_dim[1] == 4u && host_kl[3] == 120u && host_kl[4] == 84u;
    fm1_in.notes = 0;
    song.playing = 0;
    bad += check("a key held at LOW's played pulse (0.2.11: 50 % .. 35 %), no glow under it; PLAY running: its red LED lit, its green dark", ok);
    ui.layer = 1;
    ui_leds();
    ok = fm1_led_dim[1] == 0u && fm1_led_dim[0] == 6u;
    ui.layer = 0;
    ui_leds();
    ok &= fm1_led_dim[1] == 6u;
    bad += check("a layer's map: the keys lit or dark (no glow), the buttons still glow", ok);
    /* MENU > LEDS MAX: the active ones dark, the idle ones lit (stock), no glow; a breath as in DIM (#119); a map
     * of the keys' own as in DIM */
    settings_leds = LEDS_INV;
    ui_leds();
    ok = fm1_led[0] == 4u && fm1_led_dim[0] == 0u && fm1_led[1] == 6u && fm1_led_dim[1] == 0u && fm1_led[8] == 2u;   /* HOME dark; PLAY (red) dark, green lit */
    fm1_in.notes = 1u;
    song.playing = 1;
    ui_leds();
    ok &= fm1_led[0] == 12u && fm1_led_dim[0] == 0u && fm1_led[1] == 4u && fm1_led_dim[1] == 0u && fm1_led[8] == 0u;   /* key 1 dark; PLAY's red lit (not inverted), green dark */
    fm1_in.notes = 0;
    song.playing = 0;
    bad += check("LEDS MAX: the page's button and a key held go dark, the rest lit, PLAY red when running / green when stopped, no glow", ok);
    ui.layer = 1;
    led_pos[panel.btn[layer_btn()]] = 0u << 3 | 4u;   /* the layer's button */
    {
        uint32_t seen = 0, t;
        for (t = 0; t < 4u; t++) {                  /* the layer's button breathes: never lit (inverted), never the glow */
            fm1_ms = t * 250u;
            ui_leds();
            seen |= ((fm1_led[0] >> 4) & 1u ? 1u : 2u) | ((fm1_led_dim[0] >> 4) & 1u ? 4u : 0u) |
                    ((fm1_led_breath[0] >> 4) & 1u ? 8u : 0u);
        }
        ok = seen == 10u && fm1_led_dim[1] == 0u && fm1_led[1] == (uint8_t)((layer_leds(0) & 3u) << 1);
    }
    ui.layer = 0;
    fm1_ms = 0;
    bad += check("LEDS MAX: the layer's button breathes (not inverted); a layer's map stays lit / dark as in DIM", ok);
    settings_leds = LEDS_DIM;
    led_pos_init();
    return bad;
}

/* (1.2's MOMENTARY, LFO held + a knob, is gone in DUELL 0.2.9: LFO held is the QUICK LFO layer; test_quick_edit) */
/* 1.2 (Discussion #135): MENU > ANIM IDLE, the LEDs' idle animation (ui_input.c idle_leds; the picture and the scan:
 * tests/input_test.c). After a minute without panel input it starts (ui_leds then writes none), with the glow as LEDS
 * says; a key or a button held, a knob turned end it and act as ever (the turn changes its value, the key plays);
 * never while playing, armed, in a layer, the menu, a dialog or NAME, with a MIDI note lit, with ANIM ON or OFF; kept
 * with the settings ([15][10] bit 0) */
static int test_idle_leds(void)
{
    int bad = 0, ok;
    int16_t v;
    persist_t p;
    ui_power_on();
    host_idle = host_anim = 0;
    menu_put(MI_ANIM, 2);
    settings_leds = LEDS_DIM;
    frames(160);
    fm1_ms += IDLE_LEDS_MS - 1000u; frame(); ui_leds();
    ok = !host_idle;
    fm1_ms += 1000u; frame(); ui_leds();
    bad += check("ANIM IDLE: the idle animation after a minute without input (not before), with the glow (LEDS DIM)",
                 ok && host_idle && host_idle_glow);
    memset(fm1_led, 0x5A, sizeof fm1_led);
    ui_leds();
    bad += check("  it has the LEDs: ui_leds writes none", fm1_led[0] == 0x5A && fm1_led[3] == 0x5A);
    v = TSEL->p[ENGINES[TSEL->eng_req]->knob[0]];
    go_title("EDIT 1");
    v = TSEL->p[cur_page()->id[0]];
    turn(EN_K1, 3); ui_leds();
    bad += check("  a knob turned ends it at once and is not swallowed (the value turns)", !host_idle &&
                 TSEL->p[cur_page()->id[0]] != v && fm1_led[0] != 0x5A);
    frame(); fm1_ms += IDLE_LEDS_MS; frame(); ui_leds();   /* (the turn counted as input: a minute from it) */
    ok = host_idle;
    fm1_in.notes = 1u << 4; host_notes |= 1u << 4; frame(); ui_leds();
    ok &= !host_idle;
    fm1_in.notes = 0; frame(); ui_leds();
    ok &= !host_idle;
    fm1_ms += IDLE_LEDS_MS - 100u; frame(); ui_leds();
    bad += check("  a key held ends it (the scan does at once) and counts as input: a minute again", ok && !host_idle);
    fm1_ms += 200u; frame(); ui_leds();
    ok = host_idle;
    song.playing = 1; frame(); ui_leds();
    ok &= !host_idle;
    song.playing = 0; song.rec = 1; frame(); ui_leds();
    ok &= !host_idle;
    song.rec = 0; ui.menu = 1; frame(); ui_leds();
    ok &= !host_idle;
    ui.menu = 0; ui.confirm = CF_CLEAR_SEQ; frame(); ui_leds();
    ok &= !host_idle;
    ui.confirm = 0; ui.lock = LAYER_GLO; ui.layer = LAYER_GLO; ui_leds();
    ok &= !host_idle;
    ui.lock = 0; ui.layer = 0; fm1_ms += IDLE_LEDS_MS; ui_leds();   /* (a dialog counts as input, as for SCREEN OFF) */
    ok &= host_idle;
    bad += check("  never while playing, armed, in the menu, a dialog or a layer; back when they end", ok);
    menu_put(MI_ANIM, 0); ui_leds();
    ok = !host_idle;
    menu_put(MI_ANIM, 1); ui_leds();
    ok &= !host_idle;
    menu_put(MI_ANIM, 2); settings_leds = LEDS_OFF; ui_leds();
    bad += check("  ANIM ON / OFF: none; LEDS OFF: no glow", ok && host_idle && !host_idle_glow);
    settings_export(&p);
    ok = p.favorites.factory[15][10] == 1u && !(p.favorites.factory[15][30] & PREF_ANIM_OFF);
    p.favorites.factory[15][10] = 0;
    ok &= settings_import(&p, sizeof p) == 1 && menu_get(MI_ANIM) == 0u;
    bad += check("  kept with the settings ([15][10] bit 0; 0, every older setting: ANIM ON)", ok);
    host_idle = 0;
    ui_idle = 0;
    settings_leds = LEDS_DIM;
    return bad;
}

static int test_scale_leds(void)
{
    static const int8_t MAP[6][FM1_NCOL] = {     /* (hal/fm1_input.h FM1_KEYMAP; the host stub is zero) */
        {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
        { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
        {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
        {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
        { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
        {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    };
    static const uint8_t MODES[LEDS_COUNT] = {LEDS_OFF, LEDS_DIM_LO, LEDS_DIM, LEDS_INV};
    const uint32_t ALL = 0x7FFFFFFu, C_KEYS = 1u << 7 | 1u << 19;
    int bad = 0, ok;
    uint32_t id, p, r, k, mi, root = 0, sc, white = 0;
    track_t *t;
    ui_power_on();
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (MAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)(p << 3 | r);
    }
    for (k = 0; k < 27u; k++)
        white |= (uint32_t)!key_black(k) << k;
    song.sel = 0;
    t = TSEL;
    scale_g = 1;                                        /* C major */
    root_g = 0;
    settings_leds = LEDS_DIM;
    ui_rec_prefs = 0x40u;                               /* an old setting with SCALE LEDS ON (the retired bit 6): AUTO */
    ui_leds();
    ok = !menu_get(MI_SCLLED) && str_eq(MI_NAME[MI_SCLLED], "SCALE LEDS") && MI_TAB[MI_SCLLED] == MTAB_DISPLAY &&   /* (0.2.14: DISPLAY) */
         str_eq(menu_vname(MI_SCLLED, 0), "AUTO") && str_eq(menu_vname(MI_SCLLED, 1), "OFF") && menu_n(MI_SCLLED) == 2u;
    ok &= scale_leds(&root) == white && root == C_KEYS;
    ui_rec_prefs = 0;                                   /* an old setting with SCALE LEDS OFF / a new unit: AUTO too */
    sc = scale_leds(&root);
    bad += check("0.2.5 SCALE LEDS AUTO by default (old settings, bit clear or the retired bit 6 set, load as AUTO); C major: the white keys, the root C4 C5",
                 ok && !menu_get(MI_SCLLED) && sc == white && root == C_KEYS);
    for (mi = 0; mi < LEDS_COUNT; mi++) {              /* 0.2.11: the keyboard's levels per mode, neighbours >= 1.4x apart in duty */
        const uint8_t *kv = KEY_LV[MODES[mi]];
        uint32_t out = kv[KL_OUT] ? kv[KL_OUT] : 4u;    /* (0: the glow, ~1/60 = 4 /240) */
        char what[200];
        /* out < in-scale < played trough < root = played peak (MAX: its played keys are dark..dim, below the scale, the root above it) */
        ok = out * 14u <= kv[KL_SCL] * 10u && kv[KL_SCL] * 14u <= kv[KL_ROOT] * 10u;
        if (MODES[mi] == LEDS_INV)
            ok &= kv[KL_LOW] == 0u && kv[KL_TOP] > 0u && kv[KL_TOP] < kv[KL_SCL] && kv[KL_ROOT] == 240u;
        else
            ok &= kv[KL_SCL] * 14u <= kv[KL_LOW] * 10u && kv[KL_LOW] * 14u <= kv[KL_ROOT] * 10u && kv[KL_TOP] == kv[KL_ROOT] &&
                  kv[KL_LOW] * 14u <= kv[KL_TOP] * 10u;
        snprintf(what, sizeof what, "0.2.11 KEY_LV %s: out %u, scale %u, trough %u, root = peak %u /240: adjacent states >= 1.4x apart (MAX: played %u..%u)",
                 LEDS_NAME[MODES[mi]], (unsigned)kv[KL_OUT], (unsigned)kv[KL_SCL], (unsigned)kv[KL_LOW], (unsigned)kv[KL_ROOT],
                 (unsigned)kv[KL_LOW], (unsigned)kv[KL_TOP]);
        bad += check(what, ok);
    }
    ok = KEY_LV[LEDS_DIM][KL_SCL] == 50u && KEY_LV[LEDS_DIM][KL_ROOT] == 240u && KEY_LV[LEDS_DIM][KL_LOW] == 168u &&
         KEY_LV[LEDS_DIM_LO][KL_ROOT] < 240u && KEY_LV[LEDS_DIM_LO][KL_SCL] < KEY_LV[LEDS_DIM][KL_SCL] &&
         KEY_LV[LEDS_INV][KL_SCL] > KEY_LV[LEDS_DIM][KL_SCL] && KEY_LV[LEDS_INV][KL_ROOT] == 240u && !KEY_LV[LEDS_INV][KL_LOW];
    bad += check("0.2.11 KEY_LV (DUELL 1.1): MEDIUM's scale keys at 21 %, its root full; LOW dimmer overall; MAX brighter (the root lit, the played keys dim..dark)", ok);
    for (mi = 0; mi < LEDS_COUNT; mi++) {
        uint32_t m = MODES[mi], held = 1u << 1 | 1u << 9;   /* F#3 (out of the scale) and D4 (in it) held */
        uint32_t scale = white & ~C_KEYS, k_all;
        uint32_t ht = held;                             /* 0.2.11: the keys held pulse (the played set), never lit steadily */
        uint32_t r0 = C_KEYS & (0u - C_KEYS), outs = ALL & ~white, ko = KEY_LV[m][KL_OUT] ? outs : 0u, kd = ko ? 0u : outs;
        char what[160];
        settings_leds = (uint8_t)m;
        fm1_in.notes = 0;
        ui_leds();
        ok = !lit_keys(fm1_led) && lit_keys(fm1_led_root) == C_KEYS && lit_keys(fm1_led_scl) == scale &&
             !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_breath) && !lit_keys(fm1_led_kout) &&
             !lit_keys(fm1_led_ktop) &&
             !memcmp(host_kl, (uint32_t[5]){KEY_LV[m][0], KEY_LV[m][1], KEY_LV[m][2], KEY_LV[m][3], KEY_LV[m][4]}, sizeof host_kl);
        fm1_in.notes = held;
        ui_leds();
        k_all = lit_keys(fm1_led) | lit_keys(fm1_led_dim) | lit_keys(fm1_led_mid) | lit_keys(fm1_led_scl) |
                lit_keys(fm1_led_root) | lit_keys(fm1_led_kout) | lit_keys(fm1_led_ktop);
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == ht && lit_keys(fm1_led_scl) == (scale & ~held) &&
              lit_keys(fm1_led_root) == C_KEYS && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid) &&
              k_all == ((white & ~held) | ht);
        fm1_in.notes = held | r0;                       /* and the lower root key held: the held level, out of the root's */
        ui_leds();
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == (held | r0) &&
              lit_keys(fm1_led_root) == (C_KEYS & (C_KEYS - 1u));
        snprintf(what, sizeof what, "0.2.9 LEDS %s: out of the scale dark, the scale and the root at the mode's levels, the root STEADY (its own set, no pulse), the keys held pulse (a root key too)",
                 LEDS_NAME[m]);
        bad += check(what, ok);
        offscale_g = OS_PLAY;                           /* OFF-SCALE PLAY: the keys out of the scale glow (MAX: a level), the rest as above */
        fm1_in.notes = 0;
        ui_leds();
        ok = !lit_keys(fm1_led) && lit_keys(fm1_led_root) == C_KEYS && lit_keys(fm1_led_scl) == scale && lit_keys(fm1_led_dim) == kd &&
             lit_keys(fm1_led_kout) == ko && !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_breath);
        fm1_in.notes = held;
        ui_leds();
        ok &= !lit_keys(fm1_led) && lit_keys(fm1_led_ktop) == ht && lit_keys(fm1_led_root) == C_KEYS &&
              lit_keys(fm1_led_scl) == (scale & ~held) && lit_keys(fm1_led_dim) == (kd & ~held) && lit_keys(fm1_led_kout) == (ko & ~held) &&
              !lit_keys(fm1_led_mid);
        snprintf(what, sizeof what, "0.2.9 LEDS %s, OFF-SCALE PLAY: the keys out of the scale %s (SNAP: dark), a held one at the held level",
                 LEDS_NAME[m], ko ? "at their level" : "glow");
        bad += check(what, ok);
        offscale_g = OS_SNAP;
    }
    fm1_in.notes = 0;
    settings_leds = LEDS_DIM;
    scale_g = 0;                                        /* CHROMATIC: no scale display; every mode as without it */
    for (mi = 0; mi < LEDS_COUNT; mi++) {
        uint32_t held = 1u << 1 | 1u << 9;
        settings_leds = MODES[mi];
        fm1_in.notes = 0;
        ui_leds();
        ok = !scale_leds(&root) && !root && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root) &&
             !lit_keys(fm1_led_kout) && !lit_keys(fm1_led_ktop) &&
             (MODES[mi] == LEDS_INV ? lit_keys(fm1_led) == ALL && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_mid)
              : !lit_keys(fm1_led) && lit_keys(fm1_led_dim) == (MODES[mi] == LEDS_DIM_LO ? ALL : 0u) &&   /* LOW: the glow, */
                lit_keys(fm1_led_mid) == (MODES[mi] == LEDS_DIM ? ALL : 0u));                           /* MEDIUM: 1 frame in 4 */
        bad += check("0.2.5 SCALE LEDS AUTO with CHROMATIC: nothing to show, the keys as without it (each LEDS mode)", ok);
        fm1_in.notes = held;
        ui_leds();
        ok = (MODES[mi] == LEDS_INV ? lit_keys(fm1_led) == (ALL & ~held) : !lit_keys(fm1_led)) && lit_keys(fm1_led_ktop) == held &&
             lit_keys(fm1_led_dim) == (MODES[mi] == LEDS_DIM_LO ? ALL & ~held : 0u) &&   /* (the glow and the mid level stop under the pulse) */
             lit_keys(fm1_led_mid) == (MODES[mi] == LEDS_DIM ? ALL & ~held : 0u);
        bad += check("0.2.11 CHROMATIC, keys held: they pulse (peak..trough) in every mode, MAX among the lit ones, no glow under them", ok);
    }
    {   /* 0.2.11 the played keys' pulse follows the notes: one pulse a beat while the transport runs or an arp sounds, phase-locked, else free */
        uint32_t bpm0 = song.g[G_BPM];
        settings_leds = LEDS_DIM;
        song.g[G_BPM] = 120;
        song.playing = 0;
        fm1_in.notes = 1u;
        host_pu_ms = 99u;
        ui_leds();
        ok = host_pu_ms == 0u;                          /* a held key, nothing running: free, ~0.9 Hz */
        song.playing = 1;
        ui_leds();
        ok &= host_pu_ms == 500u && host_pu_ph < 65536u;   /* running at 120 BPM: a pulse every beat (500 ms) */
        song.g[G_BPM] = 240;
        ui_leds();
        ok &= host_pu_ms == 250u;
        song.g[G_BPM] = 40;                             /* (TEMPO's minimum; below it beat_samples takes 120, Felucca #282) */
        ui_leds();
        ok &= host_pu_ms == 1500u;
        song.playing = 0;
        song.g[G_BPM] = 120;
        trk[0].p[P_AMODE] = 1;                          /* an arp sounding (a note held), the transport stopped: the beat too */
        trk[0].nheld = 1;
        ui_leds();
        ok &= host_pu_ms == 500u;
        trk[0].p[P_AMODE] = 0;
        trk[0].nheld = 0;
        song.g[G_BPM] = (uint8_t)bpm0;
        fm1_in.notes = 0;
        ui_leds();
        ok &= host_pu_ms == 0u;
        bad += check("0.2.11 played-key pulse: free (~0.9 Hz) with nothing running, one pulse per beat while the transport runs (500 ms at 120, 250 at 240)", ok);
    }
    fm1_in.notes = 0;
    scale_g = 1;
    settings_leds = LEDS_DIM;
    menu_put(MI_SCLLED, 1);                             /* OFF: its own bit (7), the retired 6 left alone */
    ok = menu_get(MI_SCLLED) == 1u && (ui_rec_prefs & 0x80u) && !(ui_rec_prefs & 0x40u) && !ui_prefs && !scale_leds(&root);
    ui_leds();
    ok &= lit_keys(fm1_led_mid) == ALL && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root);
    bad += check("0.2.5 SCALE LEDS OFF: the scale is not shown, every key glows as before", ok);
    menu_put(MI_SCLLED, 0);
    ok = !(ui_rec_prefs & 0x80u) && scale_leds(&root) == white;
    bad += check("0.2.5 SCALE LEDS AUTO again: the bit clears", ok);
    fm1_in.notes = 0;
    settings_leds = LEDS_DIM;
    root_g = 2;                                         /* D major: F# and C# in, F and C out, D the root */
    sc = scale_leds(&root);
    ok = (sc >> 1 & 1u) && (sc >> 8 & 1u) && !(sc & 1u) && !(sc >> 7 & 1u) && root == (1u << 9 | 1u << 21) &&
         __builtin_popcount(sc) == 16;
    root_g = 0;
    t->p[P_TRANS] = 2;                                  /* C major, TRN +2: F3 plays G3 (in), A#3 plays C4 (the root) */
    sc = scale_leds(&root);
    ok &= (sc & 1u) && !(sc >> 1 & 1u) && root == (1u << 5 | 1u << 17);
    t->p[P_TRANS] = 0;
    bad += check("#127 the keys as they play: ROOT D, TRN +2", ok);
    offscale_g = OS_SNAP;                               /* the keys of the scale (SNAP: the others play a scale note; PLAY: they play as they are) */
    sc = scale_leds(&root);
    ok = sc == white && root == C_KEYS;
    scale_g = 5;                                        /* PEN: five notes an octave, the roots the same C keys */
    sc = scale_leds(&root);
    ok &= sc != white && __builtin_popcount(sc) < __builtin_popcount(white) && root == C_KEYS;
    ui_leds();
    ok &= lit_keys(fm1_led_scl) == (sc & ~root) && lit_keys(fm1_led_root) == root && !lit_keys(fm1_led);
    scale_g = 0;                                        /* CHROMATIC: no scale display */
    sc = scale_leds(&root);
    ok &= !sc && !root;
    bad += check("#127 SCALE LEDS follow the global scale: C major the white keys, PEN its five, CHROMATIC none (nothing to tell apart)", ok);
    scale_g = 1;
    ui.layer = LAYER_SCL;                               /* a layer: its own map, no scale display under it */
    ui_leds();
    ok = !lit_keys(fm1_led_mid) && !lit_keys(fm1_led_dim) && !lit_keys(fm1_led_scl) && !lit_keys(fm1_led_root);
    ui.layer = 0;
    bad += check("#127 a layer keeps its LEDs: no scale display over it", ok);
    ui_rec_prefs = 0;
    settings_leds = LEDS_DIM;
    led_pos_init();
    ui_power_on();
    return bad;
}

/* b7 (FR7 D9): a dialog cancelled by HOME says NOT SAVED only when something was to be saved */
static int test_cancel_words(void)
{
    int bad = 0;
    ui_power_on(); frames(300);
    confirm_open(CF_INIT_SOUND, 0u); frame();
    press(B_HOME); frames(50);
    bad += check("HOME in INITIALIZE SOUND?: CANCELLED (nothing was being saved)", !ui.confirm && msg_is("CANCELLED"));
    confirm_open(CF_SAVE_OVER, 0u); frame();
    press(B_HOME); frames(50);
    bad += check("HOME in the SAVE dialog: NOT SAVED", !ui.confirm && msg_is("NOT SAVED"));
    {                                               /* OCT- (NO) answers as HOME does, in every dialog, the MENU's too */
        static const struct { uint8_t kind, menu, saves; } D[] = {
            {CF_CLEAR_SEQ, 0, 0}, {CF_CLEAR_TRK, 0, 0}, {CF_OVR_PROJ, 0, 1}, {CF_OVR_USER, 0, 1}, {CF_LOAD_PAT, 0, 0}, {CF_INIT_SOUND, 0, 0}, {CF_CLEAR_MOTION, 0, 0},
            {CF_OVR_PSLOT, 0, 1}, {CF_SAVE_OVER, 0, 1}, {CF_HOLD_PSLOT, 0, 1}, {CF_HOLD_MULTI, 0, 1},
            {CF_INIT_SOUND, 1, 0}, {CF_CLEAR_LEARN, 1, 0}, {CF_RESTORE_ALL, 1, 0}};
        uint32_t i;
        int ok = 1, ok2;
        for (i = 0; i < sizeof D / sizeof D[0]; i++) {
            ui.menu = D[i].menu;
            ui.msg_t = 0;
            confirm_open(D[i].kind, 0u);
            frames(300);
            press(B_OCTDN);
            if (ui.confirm || ui.menu != D[i].menu || !msg_is(D[i].saves ? "NOT SAVED" : "CANCELLED")) {
                printf("    dialog %u%s, NO: '%s'\n", (unsigned)D[i].kind, D[i].menu ? " (MENU)" : "", ui.msg_t ? ui.msg : "");
                ok = 0;
            }
        }
        bad += check("OCT- (NO) in every dialog: NOT SAVED where something was to be saved, else CANCELLED; the MENU stays open", ok);
        menu_close();
        frames(300);
        ok = 1;
        for (i = 0; i < 2u; i++) {
            ui.msg_t = 0;
            name_open(i ? NK_PATTERN : NK_PROJ_SAVE, 3u);
            frames(300);
            press(B_OCTDN);
            ok &= !name_on() && msg_is("NOT SAVED");
        }
        ui.msg_t = 0;
        confirm_open(CF_SAVE_OVER, 0u);             /* RENAME in the SAVE dialog: back to it, the rename CANCELLED */
        frames(300);
        turn(EN_K2, 1);
        frames(600);
        ok2 = name_on();
        press(B_OCTDN);
        ok2 &= !name_on() && ui.confirm == CF_SAVE_OVER && msg_is("CANCELLED");
        frames(800);
        ok2 &= ui.confirm == CF_SAVE_OVER && !ui.msg_t && rows_has(0, 24, "CONFIRM");
        bad += check("OCT- (NO) on the NAME screen: NOT SAVED; from RENAME back to the SAVE dialog, CANCELLED, then CONFIRM again", ok && ok2);
        press(B_OCTDN);
        frames(300);
    }
    return bad;
}
/* DUELL 0.2.16: KNOB ACCEL ON, PATCHES' K1 steps by the turn speed and loads only the sound the turn ends on (ui.c pl_step / pl_poll);
 * OFF: one place a detent, each loaded, as before */
static uint32_t snd_sig(void) { return (uint32_t)TSEL->eng_req * 100003u + (uint32_t)TSEL->preset * 131u + (uint32_t)TSEL->user; }
static int test_patch_accel(void)
{
    int bad = 0, ok;
    uint32_t k, total, c0, c1, n, loads, sig, sig0;
    ui_power_on();
    ui_prefs |= PREF_ACCEL;
    memset(ui.enc_t, 0, sizeof ui.enc_t);
    go_page(GR_BROWSE);
    frames(500);
    c0 = pl_cursor(&total);
    ok = total > 100u && c0 < total;
    fm1_ms += 1000;
    sig0 = sig = snd_sig();
    for (k = 0, loads = 0; k < 12u; k++) {            /* a detent a frame (16 ms): 1 + 1 + 3 x 10 places */
        turn(EN_K1, 1);
        if (snd_sig() != sig) { loads++; sig = snd_sig(); }
    }
    c1 = pl_cursor(&total);
    ok &= c1 > c0 + 12u + 12u && pl_pend_on && loads <= 2u;
    ok &= snd_sig() != sig0 && snd_sig() == sig;      /* (the two slow detents loaded; the fast ones did not) */
    bad += check("PATCHES K1 with KNOB ACCEL ON: 12 fast detents move the cursor 32 places, only the first two (slow) detents load", ok);
    frames(40);                                      /* before the settle time: still waiting */
    ok = pl_pend_on && pl_cursor(&total) == c1;
    frames(300);
    (void)preset_pos(&n);
    ok &= !pl_pend_on && preset_pos(&n) == c1 && snd_sig() != sig;
    bad += check("  .. and after 150 ms the sound under the cursor loads (once), the cursor stays", ok);
    fm1_ms += 1000;                                  /* a turn left: the same speed back */
    for (k = 0; k < 40u; k++) turn(EN_K1, -1);
    ok = pl_pend_on && pl_cursor(&total) == 0u;
    frames(300);
    ok &= !pl_pend_on && preset_pos(&n) == 0u;
    bad += check("  .. a fast turn to the start stops at the first place (no wrap), the sound there loads", ok);
    fm1_ms += 1000;
    turn(EN_K1, -1);                                 /* a slow detent at the start: round to the last place, loaded at once */
    ok = !pl_pend_on && pl_cursor(&total) == total - 1u;
    bad += check("  .. a single slow detent wraps round the end and loads at once", ok);
    /* TYPE changes while a step waits: the waiting place is dropped */
    fm1_ms += 1000;
    for (k = 0; k < 10u; k++) turn(EN_K1, -1);
    ok = pl_pend_on;
    turn(EN_K2, 1);
    ok &= !pl_pend_on;
    bad += check("  .. TYPE (K2) drops the waiting place", ok);
    list_set(0u);
    {   /* b7 (FR7 D7): a fast turn's waiting place, then ALGORITHM to the other part: part 2's sound is left alone */
        uint32_t o0 = trk[1].eng_req * 100003u + trk[1].preset * 131u + trk[1].user;
        song.sel = 0;
        go_page(GR_MORPH);
        frames(300);
        fm1_ms += 1000;
        for (k = 0; k < 10u; k++) turn(EN_PRESET, 1);
        ok = pl_pend_on;
        track_select(1u);                            /* (ALGORITHM's detent to part 2) */
        frames(200);
        ok &= song.sel == 1u && !pl_pend_on && trk[1].eng_req * 100003u + trk[1].preset * 131u + trk[1].user == o0;
        bad += check("  .. ALGORITHM to the other part while a place waits: the other part's sound unchanged", ok);
        track_select(0u);
        go_page(GR_BROWSE);
        frames(300);
    }
    /* KNOB ACCEL OFF: one place a detent, each loaded */
    ui_prefs &= ~PREF_ACCEL;
    frames(300);
    c0 = pl_cursor(&total);
    sig = snd_sig();
    for (k = 0, loads = 0; k < 12u; k++) {
        turn(EN_K1, 1);
        if (snd_sig() != sig) { loads++; sig = snd_sig(); }
    }
    c1 = pl_cursor(&total);
    ok = c1 == (c0 + 12u) % total && !pl_pend_on && loads >= 11u;
    bad += check("PATCHES K1 with KNOB ACCEL OFF: 12 detents are 12 places, each loaded, nothing waits", ok);
    return bad;
}

/* DUELL 1.1 (owner 2026-10-27, HANDOFF_V2 item 141): ONE pitch setting, TRANSPOSE (TRN, P_TRANS, -24..+24 semitones), STORED WITH THE PATCH: VOICE 1/2 K4; the CHORD page is
 * K1 CHRD, K2 VOIC, K3 STRUM (item 144), K4 free; the KEY OFFSET is gone (ext.h X27 is STRUM now). A factory sound sets 0, a saved patch its own, undo swaps it, the keys follow it */
static int test_transpose_patch(void)
{
    int bad = 0, ok, ok2 = 0;
    uint32_t i, k, n = 0, sl = 41u, fx2 = 0;
    int16_t trn_fac, held;
    track_t *t;
    ui_power_on();
    t = TSEL;
    for (i = 0, ok = 0; i < NPAGES; i++) {
        for (k = 0; k < 4u && PAGES[i].scope == SC_TRACK; k++)       /* (the part pages: a GLOBAL page's ids are G_ ids, COMPRESSOR's 28 is G_CT) */
            n += PAGES[i].id[k] == P_TRANS;
        if (str_eq(PAGES[i].title, "VOICE 1/2"))
            ok = PAGES[i].fam == FAM_EDIT && PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_VOICE && PAGES[i].id[1] == P_PRIO && PAGES[i].id[2] == P_DETUNE &&
                 PAGES[i].id[3] == P_TRANS;
        if (str_eq(PAGES[i].title, "CHORD"))
            ok2 = PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_CHRD && PAGES[i].id[1] == P_VOIC && PAGES[i].id[2] == XW_BASE + X_STRUM && PAGES[i].id[3] == P_VOICE;
    }
    for (i = 0; i < NPAGES; i++) {               /* (b22: DISTANCE took the FX page's K1, SATURATION went to EQ 2/2 K4) */
        if (str_eq(PAGES[i].title, "FX"))
            fx2 += PAGES[i].id[0] == XW_BASE + X_FAR && PAGES[i].id[1] == P_CHOR && PAGES[i].id[2] == P_DLY && PAGES[i].id[3] == P_REV && str_eq(label_shown(XTP[X_FAR].label), "DISTANCE");
        if (str_eq(PAGES[i].title, "EQ 2/2"))
            fx2 += PAGES[i].id[3] == P_DIST && str_eq(label_shown(TP[P_DIST].label), "SATURATION");
    }
    bad += check("FX: K1 DISTANCE, K2..K4 the sends CHORUS DELAY REVERB; EQ 2/2: K4 SATURATION (b22)", fx2 == 2u);
    bad += check("TRANSPOSE: VOICE 1/2's K4 (MODE PRIORITY DETUNE TRANSPOSE), on no other part page; -24..+24 semitones, default 0", ok && n == 1u &&
                 TP[P_TRANS].min == -24 && TP[P_TRANS].max == 24 && TP[P_TRANS].def == 0 && TP[P_TRANS].fmt == F_SEMI);
    bad += check("  the CHORD page: K1 CHRD, K2 VOIC, K3 STRUM (item 144), K4 the part's VOICE (chords need POLY: the page says so; TRANSPOSE left it, the KEY OFFSET is gone)", ok2);
    bad += check("  the KEY OFFSET is gone: slot 27 is STRUM now (0..100 ms, learnable; item 144), no label KOFF", X_STRUM == 27 && str_eq(XTP[X_STRUM].label, "STRUM") &&
                 XTP[X_STRUM].min == 0 && XTP[X_STRUM].max == 100 && map_code_ok(XW_BASE + X_STRUM) && str_eq(label_shown("TRN"), "TRANSPOSE") && str_eq(label_shown("KOFF"), "KOFF"));
    t->p[P_VOICE] = V_UNISON;                                                   /* (all four cards: PRIORITY and DETUNE act) */
    go_title("VOICE 1/2"); frame();
    t->p[P_TRANS] = 0;
    turn(EN_K4, -40); frame();
    ok = t->p[P_TRANS] == -24 && card_match(3, "TRANSPOSE") && card_match(2, "DETUNE");
    bad += check("  VOICE 1/2 in UNISON: K4 turns TRANSPOSE down to -24 (held there), the card says TRANSPOSE", ok);
    t->p[P_VOICE] = V_POLY; frame();                                            /* (POLY: PRIORITY and DETUNE hide, the cards after them move left: ui_screen.c) */
    turn(EN_K2, 3); frame();
    ok = card_match(1, "TRANSPOSE") && card_hidden(2) && card_hidden(3) && t->p[P_TRANS] > -24 && t->p[P_TRANS] <= -21;
    t->p[P_TRANS] = -24;
    bad += check("  .. in POLY the hidden PRIORITY and DETUNE leave TRANSPOSE on K2 (the card and the knob)", ok);
    t->p[P_CHRD] = CH_MAJ; t->p[P_AMODE] = 0; XV(t, X_STRUM) = 0;
    go_title("CHORD"); frame();
    ok = !card_hidden(0) && !card_hidden(1) && !card_hidden(2) && card_hidden(3) && card_match(2, "STRUM|OFF");
    turn(EN_K3, 5); frame();
    ok2 = XV(t, X_STRUM) > 0 && XV(t, X_STRUM) <= 100 && card_match(2, "STRUM|ms");
    bad += check("  the CHORD page (item 144): K3 STRUM, OFF at 0, K3 turns it up (ms); no card at K4 (the VOICE card shows only where chords need POLY)", ok && ok2);
    t->p[P_CHRD] = CH_OFF; frame();
    ok = card_hidden(2);
    t->p[P_CHRD] = CH_MAJ; t->p[P_AMODE] = 1; frame();
    ok &= card_hidden(2);
    t->p[P_AMODE] = 0; t->p[P_VOICE] = V_MONO; frame();
    ok &= !card_match(2, "STRUM") && card_match(2, "MODE|MONO");   /* (STRUM hides; the VOICE card, MODE, takes its place: the chord needs POLY) */
    t->p[P_VOICE] = V_POLY; frame();
    ok &= !card_hidden(2);
    XV(t, X_STRUM) = 0;
    bad += check("  .. STRUM hides with CHRD OFF, with the ARP on, in MONO (it cannot act there); back with CHRD on, POLY, ARP off", ok);
    /* the keys: F3 (key 0) plays 53 + 12 x OCT + TRANSPOSE */
    song.octave = 0;
    scale_g = 0;
    t->p[P_CHRD] = CH_OFF;
    ok = kb_map(t, 0) == 53u - 24u;
    t->p[P_TRANS] = 7;
    ok &= kb_map(t, 0) == 60u;
    bad += check("  the keys follow it: F3 plays F1 at -24, C4 at +7 (no other octave is added)", ok);
    /* stored with the patch: SAVE stores it, a factory sound sets its own (0), the saved patch brings its own back, undo swaps it */
    song.sel = 0;
    t = TSEL;
    sl_load(sl);
    t->p[P_TRANS] = -24;
    ok = up_patch_save_part(0, sl) == 0 && up_value(up_rec(sl), P_TRANS) == -24;
    sl_load(97u);
    trn_fac = t->p[P_TRANS];
    held = t->p[P_TRANS] = 5;                                                   /* (a change after the load: a load replaces it) */
    sl_load(sl);
    ok &= trn_fac == 0 && t->p[P_TRANS] == -24;
    bad += check("  stored with the patch: saved at -24, a factory sound loaded between sets 0, the saved patch brings -24 back", ok && held == 5);
    undo_swap();
    ok = t->p[P_TRANS] == 5;
    undo_swap();
    ok &= t->p[P_TRANS] == -24;
    bad += check("  undo of that load gives the part's TRANSPOSE before it (5) back, redo the patch's (-24)", ok);
    (void)sl_restore(sl);
    t->p[P_TRANS] = 0;
    return bad;
}

/* DUELL 0.2.25: MENU > USB LEVEL is removed (USB audio is always at the fixed level). Its stored bit (ui_prefs 8) stays reserved: an old record that has it
 * still loads, the bit is kept as it is (the record's size and layout do not change) and nothing reads it; no MENU row, no editor id (10) */
static int test_usb_level(void)
{
    int bad = 0, ok = 1;
    uint32_t i;
    ui_power_on();
    frame();
    for (i = 0; i < MI_COUNT; i++)
        ok &= strcmp(MI_NAME[i], "USB LEVEL") != 0;
    {
        persist_t p;
        ui_prefs2 |= PREF_DEFAULTS >> 16;
        ui_prefs = 8u | PREF_ACCEL;                    /* (a record from before: USB LEVEL FIXED set) */
        settings_export(&p);
        ui_prefs = 0;
        ok &= settings_import(&p, (int)sizeof p) == 1 && ui_prefs == (8u | PREF_ACCEL);   /* (kept, ignored) */
        frame();
        ok &= ui_prefs == (8u | PREF_ACCEL);
    }
    bad += check("MENU > USB LEVEL is removed: no row of that name; an old record's bit 8 still loads and is kept, unread", ok);
    ui_prefs = 0;
    ui_prefs2 = 0;
    frame();
    return bad;
}

#if FELUCCA_CDC                                          /* (developer builds: the product has no console, no USB SERIAL row, no descriptor choice; tests/release_test.c) */
/* #67 MENU > USB SERIAL: ON by default (and in every older setting): the console presented, the descriptors as
 * before. OFF: audio + MIDI only, device class 0, bcdUSB 1.10 (CFG_DESC_PLAIN: a FELUCCA_CDC=0 build's bytes), applied
 * when the menu closes (one re-enumeration); saved; at boot the saved choice before USB starts (never on then off) */
static int dev_class(void)                              /* the device class GET_DESCRIPTOR sends now (-1: none) */
{
    const uint8_t *d;
    uint16_t n;
    return get_desc(0x0100, &d, &n) && n == 18u ? d[4] : -1;
}
static int dev_is(const uint8_t *want)                  /* the device descriptor sent now = want */
{
    const uint8_t *d;
    uint16_t n;
    return get_desc(0x0100, &d, &n) && n == 18u && !memcmp(d, want, 18);
}
static int plain_desc(void)                             /* device + configuration = the console-less bytes */
{
    const uint8_t *d, *c;
    uint16_t n, m;
    return get_desc(0x0100, &d, &n) && get_desc(0x0200, &c, &m) && n == 18u && !memcmp(d, DEV_DESC_PLAIN, 18) &&
           m == sizeof CFG_DESC_PLAIN && !memcmp(c, CFG_DESC_PLAIN, m);
}
static int test_usb_serial(void)
{
    int bad = 0, ok;
    ui_power_on();
    usb.up = 0;                                          /* (no SIE here: usb_cdc_switch only flips the descriptors) */
    frame();
    ok = usb_cdc_on && dev_class() == 0xEF && !(ui_prefs & PREF_SERIAL_OFF) && str_eq(MI_NAME[MI_SERIAL], "USB SERIAL") &&
         str_eq(menu_flag(MI_SERIAL)->name[0], "ON") && str_eq(menu_flag(MI_SERIAL)->name[1], "OFF");
    ok &= dev_is(DEV_DESC);
    bad += check("#67 MENU > USB SERIAL: the bit clear is ON, the console presented (misc / IAD, as before; 0.2.14: OFF is the default, persistence_test)", ok);
    hold(B_HOME);
    ui.menu_sel = MI_SERIAL;
    ui.force = 1; ui_draw();
    turn(EN_K1, -1);
    ok = (ui_prefs & PREF_SERIAL_OFF) && usb_cdc_on;    /* left: OFF; applied when the menu closes */
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_SERIAL_OFF);   /* right: ON (the switch's knob right) */
    press(B_OCTDN); ok &= (ui_prefs & PREF_SERIAL_OFF) && ui.menu && usb_cdc_on;   /* OCT-: OFF */
    press(B_HOME);
    ok &= ui.menu == 0 && usb_cdc_on;                 /* (HOME acts as it is let go: closed this frame) */
    frame();
    ok &= !ui.menu && !usb_cdc_on && !usb.config && plain_desc() && dev_class() == 0;
    bad += check("  KNOB 1 left / OCT- OFF, right ON; the menu closed (HOME): audio + MIDI only, class 0", ok);
    {
        persist_t p;
        ui_prefs2 |= PREF_DEFAULTS >> 16;              /* (a 0.2.14 record: the one-time defaults done, read back as saved) */
        settings_export(&p);
        ui_prefs = 0;
        ok = settings_import(&p, (int)sizeof p) == 1 && ui_prefs == PREF_SERIAL_OFF;
        ok &= settings_import(&p, (int)sizeof p) == 1 && ui_prefs == PREF_SERIAL_OFF;     /* (again: the same) */
        /* boot (main.c): the settings, usb_serial_apply, then usb_start: the console-less descriptors from the start */
        usb_cdc_on = 1;
        usb.up = 0;
        usb_serial_apply();
        ok &= !usb_cdc_on && !usb.up && plain_desc();
        settings_export(&p);                            /* a 0.2.14 record with ON (the user's choice): ON, the console */
        p.favorites.factory[15][30] &= (uint8_t)~PREF_SERIAL_OFF;
        ok &= settings_import(&p, (int)sizeof p) == 1 && !(ui_prefs & PREF_SERIAL_OFF);
        usb_serial_apply();
        ok &= usb_cdc_on && dev_is(DEV_DESC);
        memset(&p.favorites, 0, sizeof p.favorites);   /* settings from before it (PER3): ON there, OFF once now (0.2.14's default) */
        p.magic = PERSIST_MAGIC;                     /* (a record with no favourites bytes: the flag clear, as 0.2.13 left it)*/
        ok &= settings_import(&p, (int)sizeof p) == 1 && (ui_prefs & PREF_SERIAL_OFF);
        usb_serial_apply();
        ok &= !usb_cdc_on && plain_desc();
    }
    bad += check("  saved with the settings (a 0.2.14 ON stays ON; older ones: OFF once); at boot the device enumerates with the saved choice", ok);
    {   /* OFF: the soft key and the update frames still come in (USB-MIDI SysEx, EP1) */
        static const uint8_t KEY[8] = {0x04, 0xF0, 0x22, 0x24, 0x07, 0x35, 0x7D, 0xF7};
        ui_prefs = PREF_SERIAL_OFF;
        frame();
        usb.uboot_req = 0;
        ok = !usb_cdc_on && ep1_take(KEY, sizeof KEY) && usb.uboot_req;
        usb.uboot_req = 0;
        bad += check("  OFF: the soft key (SysEx on the MIDI endpoint) still asks for UPDATE MODE", ok);
    }
    ui_prefs = 0;
    ui_prefs2 = 0;
    frame();
    return bad;
}

#endif

/* MENU (1.0.5: in tabs): every row reachable with SELECT, each tab its own page; #46 MENU > ANIM: ON by
 * default (and in every older setting), OFF snaps the rolling digits, the piano roll and the menu's tabs */
static int test_menu_prefs(void)
{
    int bad = 0, ok = 1;
    uint32_t k, j;
    uint64_t seen = 0;
    static uint16_t shot[MTAB_COUNT][240 * 240];
    ui_power_on();
    ui_prefs = 0;
    hold(B_HOME);
    ui.menu_sel = 0;
    for (k = 0; k < MTAB_COUNT; k++) {              /* SELECT right through every row, across the tabs */
        ok &= menu_tab() == k && ui.menu_sel == mtab_first(k);
        for (j = 0; j < mtab_rows(k); j++) {
            seen |= 1ull << ui.menu_sel;
            ok &= menu_tab() == k;
            if (j + 1u < mtab_rows(k)) turn(EN_SELECT, 1);
        }
        ui.force = 1; ui_draw();                    /* (the tab's last row shown) */
        memcpy(shot[k], host_screen, sizeof shot[k]);
        for (j = 0; j < k; j++) ok &= memcmp(shot[j], shot[k], sizeof shot[k]) != 0;
        turn(EN_SELECT, 1);                         /* the next tab's first row; the last: stays */
    }
    {   /* DUELL 1.1: the retired CPU METER row has no tab (MI_TAB 255) and no row on any page: SELECT must pass it by, every other row is reached */
        uint64_t want = 0;
        uint32_t r;
        for (r = 0; r < MI_COUNT; r++)
            if (MI_TAB[r] < MTAB_COUNT)
                want |= 1ull << r;
        ok &= seen == want && ui.menu_sel == MI_COUNT - 1u;
    }
    bad += check("MENU: SELECT reaches every row across the tabs (the retired CPU METER row passed by), each tab a page of its own", ok);
    ui.menu_sel = 0;
    /* ANIM */
    ui.menu_sel = MI_ANIM;
    ok = str_eq(MI_NAME[MI_ANIM], "ANIMATION") && !(ui_prefs & PREF_ANIM_OFF);
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_ANIM_OFF) && (ui_idle & 1u) && menu_get(MI_ANIM) == 2u;   /* right: IDLE (1.2) */
    turn(EN_K1, 1); ok &= (ui_idle & 1u) && str_eq(menu_vname(MI_ANIM, menu_get(MI_ANIM)), "IDLE");  /* (the end) */
    turn(EN_K1, -1); ok &= !(ui_prefs & PREF_ANIM_OFF) && !ui_idle && menu_get(MI_ANIM) == 0u;      /* left: ON */
    turn(EN_K1, -1); ok &= (ui_prefs & PREF_ANIM_OFF) != 0 && !ui_idle;                             /* left: OFF */
    turn(EN_K1, -1); ok &= (ui_prefs & PREF_ANIM_OFF) != 0;                                         /* (the end) */
    turn(EN_K1, 1); ok &= !(ui_prefs & PREF_ANIM_OFF) && !ui_idle;                                  /* right: ON */
    press(B_OCTDN); ok &= (ui_prefs & PREF_ANIM_OFF) && ui.menu;  /* OCT-: OFF */
    ok &= !(ui_prefs & ~(uint32_t)PREF_ANIM_OFF);                 /* (no other setting moved) */
    press(B_HOME);
    bad += check("#46 MENU > ANIM: ON by default, KNOB 1 / OCT steps OFF ON IDLE (1.2), the values 0 ON 1 OFF 2 IDLE",
                 ok && !ui.menu && str_eq(ANIM_N[0], "ON") && str_eq(ANIM_N[1], "OFF"));
    ui_prefs = 0;
    ui_idle = 0;
    ui_power_on(); roll_settle();
    turn(EN_K4, 1);
    ok = song.g[G_CDEPTH] == 61 && ui.roll[3].from[0];           /* ON: CDP 60 -> 61 rolls */
    ui_power_on(); ui_prefs = PREF_ANIM_OFF; roll_settle();      /* (ui_power_on clears the favorites record) */
    turn(EN_K4, 1);
    ok &= song.g[G_CDEPTH] == 61 && !ui.roll[3].from[0] && roll_static_now();   /* OFF: the value at once, static */
    bpm_nudge(1);
    ok &= !ui.roll[ROLL_BPM].from[0];
    bad += check("#46 ANIM OFF: the card values and the header BPM snap (no rolling digits), the frame is static", ok);
    {   /* the piano roll's view: ON glides toward the notes over frames, OFF jumps there at once */
        track_t *t = TSEL;
        uint32_t lo_on;
        ui_power_on();
        for (k = 0; k < NSTEP; k++) step_clear(&t->step[k]);
        t->step[0].n = 1; t->step[0].note[0] = 30; t->step[0].time = ST_NOTE;
        ui.force = 0;
        proll.init = 0; pr_follow(t); ui.frame++;
        t->step[0].note[0] = 90; pr_follow(t); lo_on = proll.lo;
        ui_prefs = PREF_ANIM_OFF;
        proll.init = 0; t->step[0].note[0] = 30; pr_follow(t); ui.frame++;
        t->step[0].note[0] = 90; pr_follow(t);
        ok = proll.moving == 0 && proll.lo > lo_on && lo_on != 0u;
        if (!ok) printf("  piano roll view: ON %u, OFF %u (moving %u)\n", lo_on, proll.lo, proll.moving);
        bad += check("#46 ANIM OFF: the piano roll's view jumps to the notes (ON: it glides)", ok);
    }
    {   /* saved with the settings; settings from before it: ON */
        persist_t p;
        ui_prefs = PREF_ANIM_OFF;
        settings_export(&p);
        ui_prefs = 0;
        ok = settings_import(&p, (int)sizeof p) == 1 && (ui_prefs & PREF_ANIM_OFF);
        memset(&p.favorites, 0, sizeof p.favorites);
        p.magic = PERSIST_MAGIC;                     /* (a record with no favourites bytes: the flag clear, as 0.2.13 left it)*/
        ok &= settings_import(&p, (int)sizeof p) == 1 && !(ui_prefs & PREF_ANIM_OFF);   /* (0.2.14: + the new defaults) */
        bad += check("#46 ANIM saved with the settings; settings from before it: ON", ok);
    }
    ui_prefs = 0;
    return bad;
}

/* DUELL 0.2.2: FLAT is the only look. MENU has no STYLE (and no LARGE, no HELP: their ids are retired); a stored STYLE byte of
 * an older setting (LINE 1, the retired PIXEL 2, anything) and a stored LARGE / HELP bit are ignored: the SURF cards stay, the
 * normal layout stays, and the settings record round-trips untouched (idempotent) */
static int test_flat_only(void)
{
    int bad = 0, ok = 1;
    uint32_t i;
    persist_t p, q;
    ui_power_on();
    frame();
    for (i = 0; i < MI_COUNT; i++)
        ok &= strcmp(MI_NAME[i], "STYLE") && strcmp(MI_NAME[i], "LARGE") && strcmp(MI_NAME[i], "HELP");
    ok &= ui_prefs == 0u;
    bad += check("MENU: no STYLE, LARGE or HELP row; the cards are SURF (FLAT)", ok);
    settings_export(&p);
    p.favorites.factory[15][29] = 1;                    /* LINE of an older setting */
    p.favorites.factory[15][30] = (uint8_t)(p.favorites.factory[15][30] | 32u);       /* LARGE ON */
    p.favorites.factory[15][24] = (uint8_t)(p.favorites.factory[15][24] | 8u);        /* HELP ON */
    ok = settings_import(&p, (int)sizeof p) == 1;
    q = p;
    ok &= settings_import(&q, (int)sizeof q) == 1 && !memcmp(&p, &q, sizeof p);
    ui.force = 1; frame();
    p.favorites.factory[15][29] = 2;                    /* the retired PIXEL, and an unknown value */
    ok &= settings_import(&p, (int)sizeof p) == 1;
    p.favorites.factory[15][29] = 7;
    ok &= settings_import(&p, (int)sizeof p) == 1;
    ui.force = 1; frame();
    bad += check("an older setting with STYLE LINE (or PIXEL, or junk), LARGE ON, HELP ON: imported, ignored, FLAT drawn", ok);
    ui_power_on(); frame();
    return bad;
}

/* DUELL 0.2.9: the CPU bar under the header's battery (ui_draw.c cpu_bar_poll; the bar itself is no longer drawn). The load of the
 * last second from the audio counters (cpu_sum / cpu_n / cpu_miss), 8 steps, amber from 70 %, red from 85 %, the whole bar red for the
 * second after a missed half; the header redraws only when the step or colour changes; the setting's bit (ui_prefs2 bit 4, clear = ON) */
static void cpu_window(uint32_t pct, uint32_t miss)    /* a second of 100 halves at pct % of their time, then the bar's poll */
{
    fm1_ms += 1000u;
    cpu_n += 100u;
    cpu_sum += pct * CPU_BUDGET_US;
    cpu_miss += miss;
    cpu_bar_poll();
}
static int test_cpu_bar(void)
{
    int bad = 0, ok = 1;
    static const struct { uint16_t pct; uint8_t step, lvl; } TH[] = {
        {0, 0, 0}, {1, 1, 0}, {12, 1, 0}, {13, 2, 0}, {50, 4, 0}, {69, 6, 0}, {70, 6, 1}, {84, 7, 1}, {85, 7, 2}, {100, 8, 2}, {170, 8, 2}};
    uint32_t i;
    persist_t pr;
    ui_power_on();
    ui_prefs2 = 7u;                                     /* an older setting (the three bits of 1.2): the bar is ON */
    ok = !menu_get(MI_CPU) && str_eq(MI_NAME[MI_CPU], "CPU METER") && MI_TAB[MI_CPU] == 0xFFu && menu_n(MI_CPU) == 2u &&
         str_eq(menu_vname(MI_CPU, 0), "ON") && str_eq(menu_vname(MI_CPU, 1), "OFF") && mtab_pages(MTAB_DISPLAY) == 1u;
    bad += check("0.2.9 MENU > DISPLAY > CPU METER: ON / OFF, ON in an older setting (bit clear), the DISPLAY tab still fits", ok);
    menu_put(MI_CPU, 1);
    ok = menu_get(MI_CPU) == 1u && ui_prefs2 == (7u | 0x10u) && !ui_prefs && !ui_rec_prefs && menu_step(MI_CPU, 1) == 0u;
    ui_prefs2 |= 0x80u;                                 /* (0.2.14: a record with the new defaults done, so the bytes read back as saved) */
    settings_export(&pr);
    menu_put(MI_CPU, 0);
    ok &= !menu_get(MI_CPU) && ui_prefs2 == (7u | 0x80u) && menu_step(MI_CPU, -1) == 1u;
    ok &= settings_import(&pr, sizeof pr) == 1 && menu_get(MI_CPU) == 1u && ui_prefs2 == (7u | 0x10u | 0x80u);   /* the saved OFF comes back */
    menu_put(MI_CPU, 0);
    settings_export(&pr);
    menu_put(MI_CPU, 1);
    ok &= settings_import(&pr, sizeof pr) == 1 && !menu_get(MI_CPU);
    pr.favorites.factory[15][24] = 7;                   /* an older record: its byte holds the three old bits only */
    ok &= settings_import(&pr, sizeof pr) == 1 && !menu_get(MI_CPU) && ui_prefs2 == (7u | 0x80u);   /* (+ 0.2.14's flag: its defaults done once) */
    bad += check("0.2.9 CPU METER OFF is saved with the settings (its own bit, the others stay) and read back; an older record loads ON", ok);
    ui_prefs2 = 0;
    ok = 1;
    for (i = 0; i < NELEM(TH); i++) {                   /* the steps and colour levels by load */
        memset(&cpub, 0, sizeof cpub);
        cpu_window(0, 0);                               /* (the first poll only sets the window) */
        cpu_window(TH[i].pct, 0);
        ok &= cpub.step == TH[i].step && cpub.lvl == TH[i].lvl;
        if (!ok) { printf("    CPU bar %u %%: step %u level %u (want %u %u)\n", TH[i].pct, cpub.step, cpub.lvl, TH[i].step, TH[i].lvl); break; }
    }
    bad += check("0.2.9 CPU bar: 8 steps (any load shows one), theme colour below 70 %, amber from 70 %, red from 85 %, full from 100 %", ok);
    memset(&cpub, 0, sizeof cpub);
    cpu_window(0, 0);
    cpu_window(20, 0);
    ok = cpub.step == 2u && cpub.lvl == 0u;
    cpu_window(20, 1);                                  /* a half missed its time: the whole bar red */
    ok &= cpub.step == 8u && cpub.lvl == 2u;
    fm1_ms += 500u;
    cpu_bar_poll();                                     /* (inside the window: unchanged, no second read) */
    ok &= cpub.step == 8u && cpub.lvl == 2u;
    cpu_window(20, 0);                                  /* the next second without a miss: back to the load */
    ok &= cpub.step == 2u && cpub.lvl == 0u;
    fm1_ms += 9000u;                                    /* no header drawn for a long time (a menu): a fresh window, the old miss is not shown */
    cpu_n += 100u; cpu_sum += 20u * CPU_BUDGET_US; cpu_miss += 3u;
    cpu_bar_poll();
    ok &= cpub.step == 2u && cpub.lvl == 0u;
    bad += check("0.2.9 CPU bar: a missed block flashes the whole bar red for the next second; a long gap starts a fresh window", ok);
    /* (DUELL 1.1: the bar is no longer drawn anywhere, ui_draw.c's draw_cpu_bar / cpu_bar_state went when the battery moved to the footer: the two checks of its pixels, "x 215..236, y 19..23 .. in the
     * header .. OFF draws nothing" and "under the battery .. no ink between x 208 and 214", are gone with the feature (item 127); the window, steps and colour levels above stay, cpu_bar_poll is still there) */
    ui_prefs2 = 0;
    ui_power_on();
    return bad;
}

/* DUELL 0.2.10 (owner): the header has no multi number, no asterisk and no REC mark, on any page. The armed-for-recording mark is a red dot
 * and "REC" in the footer's second row (ui_draw.c foot_rec_mark), on every page while any part is armed: filled dot = the selected part,
 * outlined = another one only */
static uint32_t head_ink_cols(int32_t x0, int32_t x1)  /* header columns x0..x1 with anything not BG */
{
    uint32_t n = 0;
    for (int32_t x = x0; x <= x1; x++)
        for (int32_t y = 2; y < 22; y++)
            if (swap16(host_screen[(uint32_t)y * 240u + (uint32_t)x]) != T_BG) { n++; break; }
    return n;
}
static uint32_t foot_rec_px(void)                       /* footer pixels in the REC colour */
{
    uint32_t n = 0, x, y;
    for (y = 0; y < H_FOOT; y++)
        for (x = 0; x < 240u; x++)
            n += swap16(host_screen[(Y_FOOT + y) * 240u + x]) == T_REC;
    return n;
}
/* cloud job G, task 4: the A / B letter takes 15 px of the page title's room (ui_draw.c head_ab). For every page that shows it (and, on EDIT's first page, every engine's name), the level draw_head
 * sets the title in (0 M with the octave, 1 S with it, 2 M without it, 3 does not fit) with and without the letter, at octave 0 and at the widest octaves: the pages the letter moves to a smaller
 * level are listed (information), a title that fits at no level fails */
static uint32_t head_fit_level(const char *tb, uint32_t pi, int oct, int ab)
{
    char ob[8];
    int32_t ow, iw = 0, ib[4] = {0, 0, 0, 0}, lb, rb, tw;
    uint32_t lv;
    str_cpy(ob, song.octave > 0 ? "+" : "", sizeof ob);
    fmt_int(ob + str_len(ob), song.octave);
    ow = text_w(&AF_S, "OCT") + 4 + text_w(&AF_M, ob);
    if (pi != ICON_NONE) {
        icon_ink(16, pi, ib);
        iw = ib[2] - ib[0] + 4;
    }
    for (lv = 0; lv < 3u; lv++) {
        int oc_on = oct && lv < 2u;
        const aafont_t *fo = lv == 1u ? &AF_S : &AF_M;
        lb = HEAD_LEFT_R + (ab ? HEAD_AB_W : 0) + 4;
        rb = oc_on ? HEAD_GRP_R - ow - 6 : HEAD_ROOM_R;
        tw = iw + text_w(fo, tb);
        if (tw <= rb - lb)
            return lv;
    }
    return 3u;
}
static int test_head_ab_fit(void)
{
    int bad = 0, ok = 1;
    uint32_t i, e, o, n = 0, drops = 0;
    static const int OCT[3] = {0, -3, 3};
    ui_power_on();
    morph_roll(1);
    frames(8);
    for (i = 0; i < NPAGES; i++) {
        char tb[24];
        uint32_t pi, names = 1;
        ui.page = (uint8_t)i;
        if (!head_ab_on())
            continue;
        n++;
        if (PAGES[i].graph == GR_ENGINE)
            names = NENGINES;
        for (e = 0; e < names; e++) {
            head_page_title(tb, &pi);
            if (PAGES[i].graph == GR_ENGINE)
                str_cpy(tb, ENGINES[e]->name, 24);
            for (o = 0; o < 3u; o++) {
                uint32_t with, without;
                song.octave = (int8_t)OCT[o];
                with = head_fit_level(tb, pi, OCT[o] != 0, 1);
                without = head_fit_level(tb, pi, OCT[o] != 0, 0);
                if (with == 3u)
                    ok = 0;
                if (with != without) {
                    drops++;
                    printf("ui: head letter: \"%s\" (octave %+d) goes from level %u to %u\n", tb, OCT[o], without, with);
                }
            }
        }
    }
    song.octave = 0;
    printf("ui: head letter: %u pages show it; %u title/octave cases move to a smaller font or drop the octave (level 0 M+octave, 1 S+octave, 2 M, 3 none)\n", n, drops);
    bad += check("0.2.26 header letter: every page title that shows it fits the room left of the octave and the battery at some level, at octave 0 and +-3", ok && n > 20u);
    return bad;
}

/* the header of a part page as it was just drawn (txt_log on): between part 1's capsule and the title stand part 1's loop dots (5 px, 7 px apart, from 4 px right of the capsule)
 * and nothing else, the same mirrored on part 2's side; the title is there. On HOME's pages the test build has its CPU pills in the dots' place (ui_draw.c k2_pill; their
 * texts: tests/cpusnap_test.c): the pills and nothing else */
static int head_side(int32_t x0, int32_t x1, int32_t d, uint32_t n, int32_t pill)   /* columns x0 .. x1 - 1: ink where n dots from column d (or the pill, that wide) stand, no other */
{
    int ok = 1;
    for (int32_t x = x0; x < x1; x++)
        ok &= head_ink_cols(x, x) == (uint32_t)(x >= d && (pill ? x < d + pill : (x - d) / 7 < (int32_t)n && (x - d) % 7 < 5));
    return ok;
}
static int head_only_dots(void)
{
    const int32_t c1 = CAP_X + CAP_W, c2 = 240 - CAP_X - CAP_W;
    int32_t l = c2, r = c1, w1 = 0, w2 = 0;
#if DUELL_TEST_MODE
    if (cpu_head_on(0, 0)) {
        char a[8], b[8];
        uint16_t c;
        cpu_head(a, b, &c);
        w1 = clamp((int32_t)str_len(a) * 7 + 5, UT_CAP_H, 240);
        w2 = b[0] == '0' ? 0 : clamp((int32_t)str_len(b) * 7 + 5, UT_CAP_H, 240);
    }
#endif
    for (uint32_t i = 0; i < txt_n; i++)
        if (txt_log[i].y0 < H_HEAD && txt_log[i].x0 >= c1 + (w1 ? UT_TITLE_GAP + w1 : 0) && txt_log[i].x1 <= c2 - (w2 ? UT_TITLE_GAP + w2 : 0)) {
            l = txt_log[i].x0 < l ? txt_log[i].x0 : l;
            r = txt_log[i].x1 > r ? txt_log[i].x1 : r;
        }
    return l < r && head_side(c1, l, w1 ? c1 + UT_TITLE_GAP : c1 + 4, head_dot_n(0), w1) &&
           head_side(r + 1, c2, w1 ? c2 - UT_TITLE_GAP - w2 : c2 - 2 - (int32_t)head_dot_n(1) * 7, w1 ? 0u : head_dot_n(1), w2);
}
static int test_head_rec_foot(void)
{
    static uint16_t was[H_HEAD * 240];
    int bad = 0, ok = 1, same = 1, fok = 1;
    uint32_t pg, n_self = 0, n_other = 0;
    ui_power_on();
    settings.palette = 0; palette_set(0);
    frames(50);
    project_save(1); ui.msg_t = 0; frames(50);
    trk[0].step[0].note[0] = 70; trk[0].step[0].n = 1;
    trk[0].p[P_SLEN] = 32; trk[1].p[P_SLEN] = 48;       /* (2 and 3 loop dots) */
    for (pg = 0; pg < 4u; pg++) {
        uint32_t st;
        if (pg == 1u) open_family(FAM_SEQ);
        if (pg == 2u) open_family(FAM_EDIT);
        if (pg == 3u) go_main_to(HP_MORPH);
        for (st = 0; st < 3u; st++) {                   /* no part armed, the selected one, another */
            song.rec = st == 0u ? 0u : 1u << ((song.sel + st - 1u) % NTRK);
            memset(host_screen, 0, sizeof host_screen);
            txt_n = txt_pend = 0;
            txt_on = 1;
            ui.force = 1; draw_head(); draw_foot(); ui.force = 0;
            txt_on = 0;
            ok &= head_dot_n(0) == 2u && head_dot_n(1) == 3u && head_only_dots();
            if (!st)
                memcpy(was, host_screen, sizeof was);
            same &= !memcmp(was, host_screen, sizeof was);
            n_self = st == 1u ? foot_rec_px() : n_self;
            n_other = st == 2u ? foot_rec_px() : n_other;
        }
        song.rec = 0;
        memset(host_screen, 0, sizeof host_screen);
        ui.force = 1; draw_foot(); ui.force = 0;
        fok &= n_self > 20u && n_other >= 1u && n_other < n_self && foot_rec_px() == 0u;
    }
    bad += check("header: between the capsules and the title only the parts' loop dots (no number, no asterisk, no letter), on every page", ok);
    bad += check("header: the same picture with a part armed or not (no REC mark), on every page", same);
    bad += check("footer: a red dot and REC on every page while a part is armed (filled: the selected part, outlined: another), none otherwise", fok);
    ui_power_on();
    return bad;
}

#if TIDE_HOME
/* HOME as the sound (ui_home.c): the four values on the page are what each part plays now, at its own MORPH fader, whichever part is chosen;
 * OCT- + a knob after the knobs changed writes no other control's value; the four knobs stand in the same columns for every sound; OCT+ + knob 1 on AUTO TIDE starts the glide */
static int home_shows(uint32_t part, uint32_t k, int32_t vbase)   /* knob k's value of part, as it plays, is a text of the page in its column with its last row vbase */
{
    const uint32_t c = home_ctl(part, k);
    char v[PV_LEN + 4];
    const char *unit;
    uint32_t i;
    param_format(track_desc(&trk[part], HM_CTL[c].id), morph_view(part, HM_CTL[c].id), v, &unit);
    str_cpy(v + str_len(v), unit, 4);                /* (the unit the parameter's own page shows) */
    for (i = 0; i < txt_n; i++)
        if (!strcmp(txt_log[i].s, v) && txt_log[i].x0 >= HM_X0 + HM_PITCH * (int32_t)k - 1 && txt_log[i].x0 <= HM_X0 + HM_PITCH * (int32_t)k + 3 && txt_log[i].y1 >= vbase - 1 && txt_log[i].y1 <= vbase + 3)
            return 1;
    return 0;
}
static int home_says(uint32_t k, int32_t nbase, const char *n)   /* knob k's name on the page: its letters, drawn one by one with their last row nbase, in its column */
{
    char w[16];
    uint32_t i, l = 0;
    screen_read();
    for (i = 0; i < txt_n && l < sizeof w - 1u; i++)
        if (!txt_log[i].s[1] && txt_log[i].x0 >= HM_X0 + HM_PITCH * (int32_t)k - 1 && txt_log[i].x0 < HM_X0 + HM_PITCH * ((int32_t)k + 1) - 1 && txt_log[i].y1 >= nbase && txt_log[i].y1 <= nbase + 3)
            w[l++] = txt_log[i].s[0];
    w[l] = 0;
    return !strcmp(w, n);
}
static uint32_t home_slot(const char *n)
{
    uint32_t i;
    char b[20];
    for (i = 0; i < UP_VSLOTS; i++) {
        sl_name(i, b);
        if (!strcmp(b, n))
            return i;
    }
    return 0;
}
/* OCT- held + a knob of HOME: what the part plays at its MORPH's place is again what it was as the sound was loaded: at A, between, at B, one part and both; at B the A side stays, at A the B side */
static void home_oct(uint32_t k)
{
    btn_down(B_OCTDN); frame(); turn(EN_K1 + k, 1); frame(); btn_up(B_OCTDN); frames(600);
}
static void home_at(uint32_t f) { morph_act(MQ_FADER, 3u, f, 0u); frames(64); }
static int32_t home_plays(uint32_t part, uint32_t c, uint32_t f)   /* what the part plays of control c with its fader at f */
{
    const uint8_t was = mph[part].fader;
    int32_t v;
    mph[part].fader = (uint8_t)f;
    v = morph_view(part, HM_CTL[c].id);
    mph[part].fader = was;
    return v;
}
static int test_home_oct(void)
{
    static const uint8_t FAD[3] = {0, 64, 127};
    static const char *const SND[4] = {"SQUARE LEAD", "SLOW TIDE", "SQUARE 303", "WAREHOUSE"};
    int bad = 0, back = 1, turned = 1, both = 1, side = 1, roll = 1, saved = 1, ids = 1, mark = 1;
    uint32_t i, k, f, g, c, n0;
    int32_t l[2][3], b0 = 0;
    ui_power_on();
    for (c = 0; c < HC_N; c++)
        ids &= home_ix(HM_CTL[c].id) < HM_NID && (!HM_CTL[c].id2 || home_ix(HM_CTL[c].id2) < HM_NID);
    bad += check("HOME as the sound: every parameter its knobs move has its loaded value kept (morph.c HM_ID)", ids);
    {   /* one thing, one word: these four are named as on the page the parameter belongs to; and every name, drawn half a pixel closer where it is wide, ends clear of the next column */
        static const struct { uint8_t c, eng; } SAME[4] = {{HC_RES, 0}, {HC_ECHO, 0}, {HC_COL, ENGI_NOISE}, {HC_DAMP, ENGI_PHYS}};
        int same = 1, fit = 1;
        for (i = 0; i < 4u; i++) {
            select_engine(SAME[i].eng);
            same &= !strcmp(HM_CTL[SAME[i].c].name, desc_shown(track_desc(TSEL, HM_CTL[SAME[i].c].id)));
        }
        for (c = 0; c < HC_N; c++)
            if (HM_CTL[c].name) {
                const int32_t nw = text_w(&AF_S, HM_CTL[c].name);
                fit &= nw - (nw > HM_COLW ? (int32_t)strlen(HM_CTL[c].name) / 2 : 0) <= HM_PITCH - 7;
            }
        bad += check("HOME names RES, DELAY, COLOR (NOISE) and DAMPING (PHYS) as their own pages do, and every name fits its column", same && fit);
        ui_power_on();
        sl_load(home_slot("LADDER BASS"));
        go_main_to(HP_MORPH);
        frames(600);
        same = home_ctl(0, 3) == HC_DRV && home_says(3, HM_K_NBASE, "SAT") && home_says(0, HM_K_NBASE, "CUTOFF");
        part_select(2u);
        frames(600);
        same &= home_ctl(0, 1) == HC_DRV && home_says(1, UT_HM2_K_NBASE, "SAT");
        part_select(0);
        {   /* the values with their units, and every value of every knob ends clear of the next column */
            int16_t p[EXT_P_LEN];
            char v[PV_LEN + 4];
            int32_t x, w = 0;
            int hz;
            memcpy(p, TSEL->p, sizeof p);
            p[P_FREEA] = 0; home_val(0, HC_CUT, p, v);
            hz = strlen(v) > 2u && !strcmp(v + strlen(v) - 2u, "Hz") && strcmp(v + strlen(v) - 3u, "kHz");
            p[P_FREEA] = 126; home_val(0, HC_CUT, p, v);
            hz &= !strcmp(v, "16.0kHz");
            for (i = 0; i < DS_N; i++) {                 /* (every factory sound's four; ATMOS' differ by scene) */
                pl_load(PL_FAC + i);
                for (k = 0; k < 4u; k++) {
                    c = home_ctl(0, k);
                    const param_desc_t *d = track_desc(TSEL, HM_CTL[c].id);
                    memcpy(p, TSEL->p, sizeof p);
                    for (x = d->min; x <= d->max; x++) {
                        p[HM_CTL[c].id] = (int16_t)x;
                        home_val(0, c, p, v);
                        w = text_w(&AF_S, v) > w ? text_w(&AF_S, v) : w;
                    }
                }
            }
            bad += check("HOME's CUTOFF shows its unit (Hz, 16.0kHz), and every value ends clear of the next column", hz && w <= HM_PITCH - 7);
            ui_power_on();
            sl_load(home_slot("LADDER BASS"));
        }
        go_title("EQ 2/2");
        same &= !strcmp(desc_shown(track_desc(TSEL, P_DIST)), "SATURATION") && rows_has(0, 240, "SATURATION");
        go_title("EDIT 1");
        bad += check("HOME calls the part's SATURATION (EQ 2/2) SAT, one part chosen and both; DRIVE is the ANALOG engine's own (EDIT 1)", same && rows_has(0, 240, "DRIVE"));
        ui_power_on();
    }
    go_main_to(HP_MORPH);
    frames(600);
    for (i = 0; i < 4u; i++)
        for (k = 0; k < 4u; k++)
            for (f = 0; f < 3u; f++) {                   /* one part */
                part_select(0); sl_load(home_slot(SND[i])); frames(100);
                c = home_ctl(0, k);
                n0 = pin_count(morph_pins(&mph[0]));
                for (g = 0; g < 3u; g++)
                    l[0][g] = home_plays(0, c, FAD[g]);
                home_at(FAD[f]);
                turn(EN_K1 + k, home_plays(0, c, FAD[f]) > 60 ? -5 : 5); frames(600);
                turned &= home_plays(0, c, FAD[f]) != l[0][f];
                home_oct(k);
                for (g = 0; g < 3u; g++)
                    back &= home_plays(0, c, FAD[g]) == l[0][g];
                mark &= pin_count(morph_pins(&mph[0])) == n0;
            }
    bad += check("HOME, OCT- + a knob: turned at MORPH A, 64 or B, it plays what it was loaded with again, at that place and at the others (four sounds, four knobs)", back && turned);
    bad += check("  .. and End B has no value more marked as set by hand than the sound came with", mark);
    for (f = 0; f < 3u; f++)                             /* both parts */
        for (k = 0; k < 4u; k++) {
            part_select(0); sl_load(home_slot("SQUARE LEAD")); frames(100);
            part_select(1); sl_load(home_slot("SLOW TIDE")); frames(100);
            part_select(2u); frames(64);
            c = home_ctl(0, k);
            for (i = 0; i < 2u; i++)
                for (g = 0; g < 3u; g++)
                    l[i][g] = home_plays(i, c, FAD[g]);
            home_at(FAD[f]);
            turn(EN_K1 + k, home_plays(0, c, FAD[f]) > 60 ? -5 : 5); frames(600);
            both &= home_plays(0, c, FAD[f]) != l[0][f] || home_plays(1, c, FAD[f]) != l[1][f];
            home_oct(k);
            for (i = 0; i < 2u; i++)
                for (g = 0; g < 3u; g++)
                    both &= home_plays(i, c, FAD[g]) == l[i][g];
        }
    bad += check("  .. with BOTH parts chosen each part goes back to its own, at A, 64 and B", both);
    part_select(0); sl_load(home_slot("SQUARE LEAD")); frames(100);   /* the knob turned at A and at B: each place gives back its own */
    c = home_ctl(0, 0);
    for (g = 0; g < 3u; g++)
        l[0][g] = home_plays(0, c, FAD[g]);
    home_at(0); turn(EN_K1, 5); frames(600); l[1][0] = home_plays(0, c, 0);
    home_at(127); turn(EN_K1, 7); frames(600); l[1][2] = home_plays(0, c, 127);
    side &= l[1][0] != l[0][0] && l[1][2] != l[0][2];
    home_oct(0); side &= home_plays(0, c, 127) == l[0][2] && home_plays(0, c, 0) == l[1][0];
    home_at(0); home_oct(0); side &= home_plays(0, c, 127) == l[0][2] && home_plays(0, c, 64) == l[0][1] && home_plays(0, c, 0) == l[0][0];
    side &= !pin_get(morph_pins(&mph[0]), HM_CTL[c].id);
    home_at(127); turn(EN_K1, 7); frames(600); l[1][2] = home_plays(0, c, 127); side &= l[1][2] != l[0][2];
    home_at(0); turn(EN_K1, 5); frames(600);
    home_oct(0); side &= home_plays(0, c, 0) == l[0][0] && home_plays(0, c, 127) == l[1][2];
    home_at(0); turn(EN_K1, 5); frames(600);
    home_at(64); home_oct(0);
    for (g = 0; g < 3u; g++)
        side &= home_plays(0, c, FAD[g]) == l[0][g];
    bad += check("  .. turned at A and at B: OCT- at B leaves A as it is, at A leaves B, between them the whole loaded blend is back", side);
    b0 = l[0][2];
    for (i = 0; i < 9u && b0 == l[0][2]; i++) {          /* a new End B: its own value is the one to go back to (no audio runs here: the roll's ramp is ended by hand) */
        home_at(127); morph_act(MQ_ROLL, 1u, 1u, 0u); mph[0].sm_r = 32768;
        frames(100);
        b0 = home_plays(0, c, 127);
    }
    roll &= b0 != l[0][2];
    turn(EN_K1, b0 > 60 ? -5 : 5); frames(600); roll &= home_plays(0, c, 127) != b0;
    home_oct(0); roll &= home_plays(0, c, 127) == b0;
    bad += check("  .. after a roll of End B: back to what the roll made", roll);
    part_select(0); sl_load(home_slot("SQUARE LEAD")); frames(100);   /* an End B that comes with a value set by hand */
    {
        const xb_edit_t ed = {P_FREEA, 33};
        morph_load_part(0u, 0, 20u, &ed, 1u);
        home_at(127); saved &= home_plays(0, c, 127) == 33;
        turn(EN_K1, 5); frames(600); saved &= home_plays(0, c, 127) != 33;
        home_oct(0); saved &= home_plays(0, c, 127) == 33 && pin_get(morph_pins(&mph[0]), P_FREEA);
    }
    bad += check("  .. an End B saved with a value set by hand goes back to that value, still marked", saved);
    home_at(0);
    ui_power_on();
    return bad;
}
static int test_home_sound(void)
{
    static const uint8_t FAD[3] = {0, 64, 127};
    int bad = 0, ok = 1, moved = 0, back = 1, grid = 1;
    uint32_t f, s, k, i;
    int32_t v0[P_COUNT];
    ui_power_on();
    go_main_to(HP_MORPH);
    part_select(0); sl_load(home_slot("SQUARE LEAD")); frames(100);
    part_select(1); sl_load(home_slot("SLOW TIDE")); frames(100);
    for (f = 0; f < 3u; f++)
        for (s = 0; s < 4u; s++) {                       /* (part 1, BOTH with part 1 chosen last, part 2, BOTH with part 2 chosen last) */
            morph_act(MQ_FADER, 3u, FAD[f], 0u);
            part_select(s / 2u);
            if (s & 1u)
                part_select(2u);
            ui.msg_t = 0;
            frames(HM_MS + 200u);                        /* (the page has glided to its layout) */
            screen_read();
            for (k = 0; k < 4u; k++) {
                if (s & 1u)
                    ok &= home_shows(0, k, UT_HM2_K_V1BASE) && home_shows(1, k, UT_HM2_K_V2BASE);
                else
                    ok &= home_shows(s / 2u, k, HM_K_VBASE);
            }
            moved |= FAD[f] && morph_view(0, P_FREEA) != trk[0].p[P_FREEA];
        }
    bad += check("HOME as the sound: every value on the page is what that part plays, at MORPH A, 64 and B, one part or both chosen, whichever was chosen last", ok && moved);
    morph_act(MQ_FADER, 3u, 0u, 0u);
    for (i = 0; i < 2u; i++) {                           /* (a pad's wave turned to a 303's, a 303's to a saw: other knobs; nothing else is touched) */
        part_select(0); sl_load(home_slot(i ? "SQUARE 303" : "SLOW TIDE")); frames(100);
        trk[0].p[P_E0] = (int16_t)(i ? 0 : ACID_WAVE);
        for (k = 0; k < P_COUNT; k++)
            v0[k] = trk[0].p[k];
        for (k = 0; k < 4u; k++)
            back &= home_reset(k) == 1;
        for (k = 0; k < P_COUNT; k++)
            back &= trk[0].p[k] == v0[k];
    }
    bad += check("HOME as the sound: OCT- + each knob after WAVE went to a 303's and away from it leaves every value as it was loaded", back);
    frames(HM_MS + 200u);                                /* (the page has glided to its layout) */
    for (i = 0; i < UP_VSLOTS; i += 7u) {                /* (some of every engine) */
        char b[20];
        if (sl_empty_user(i))
            continue;
        sl_name(i, b);
        sl_load(i); frames(48); ui.msg_t = 0; screen_read();
        for (k = 0; k < 4u; k++)
            grid &= home_shows(0, k, HM_K_VBASE);
    }
    bad += check("HOME as the sound: the four knobs stand in the same four columns for every sound", grid);
    {
        int go;
        glide_stop();
        go_main_to(HP_MORPH);
        for (i = 0; cur_page()->graph != GR_TIDE && i < 6u; i++) { press(B_HOME); frames(400); }
        frames(500);
        go = cur_page()->graph == GR_TIDE && !glide_running();
        turn(EN_K1, 3); frame(); go &= !glide_running() && morph_fader_of(0) > 0;   /* (MORPH by hand) */
        frames(600);
        btn_down(B_OCTUP); frame(); turn(EN_K1, 1); frame(); go &= glide_running() && gl.to == 1u; btn_up(B_OCTUP); frames(64); go &= song.octave == 0;
        frames(600);
        btn_down(B_OCTUP); frame(); turn(EN_K1, -1); frame(); go &= glide_running() && gl.to == 0u; btn_up(B_OCTUP); frames(64);
        glide_stop();
        bad += check("AUTO TIDE with HOME as the sound: knob 1 is MORPH by hand, OCT+ held + knob 1 starts the glide (right to B, left to A) and moves no octave", go);
    }
    ui_power_on();
    return bad;
}
#endif

/* audit lane T (D26): the tempo in every footer (T12), the capsule's MUTE and HOLD marks (T14), units for a phase and a vowel (T15) */
static void cap_cell(uint32_t part, uint16_t *out);
static int test_ui_t(void)
{
    int bad = 0, tempo_ok = 1, mark_ok, unit_ok;
    static uint16_t c0[H_HEAD * 40], c1[H_HEAD * 40], c2[H_HEAD * 40];
    char v[PV_LEN];
    const char *u;
    uint32_t pg;
    ui_power_on();
    settings.palette = 0; palette_set(0);
    go_main_to(HP_MORPH);
    song.g[G_BPM] = 137;
    song.rec = 0;
#if TIDE_HOME
    tempo_ok &= rows_has(215, 240, "137");            /* (HOME as the sound: a one-row footer, the tempo before the page's number) */
    go_title("AUTO TIDE"); frames(64);
#endif
    tempo_ok &= rows_has(190, 226, "137");             /* (the two-row footer: row 1, above the counter and the battery, b10 ui-b owner 2026-11-12) */
    for (pg = 0; pg < 2u; pg++) {                        /* (another page, another family: the same footer) */
        open_family(pg ? FAM_EDIT : FAM_SEQ);
        tempo_ok &= rows_has(215, 240, "137");
    }
    song.g[G_BPM] = 98;
    tempo_ok &= rows_has(215, 240, "98");             /* (EDIT's one-row footer: row 2) */
    go_main_to(HP_MORPH);
    memset(host_screen, 0, sizeof host_screen);
    ui.force = 1; draw_head(); ui.force = 0;
    cap_cell(0, c0);
    trk[0].p[P_MUTE] = 1;
    memset(host_screen, 0, sizeof host_screen);
    ui.force = 1; draw_head(); ui.force = 0;
    cap_cell(0, c1);
    trk[0].p[P_MUTE] = 0; trk[0].p[P_AMODE] = 1; trk[0].p[P_AHOLD] = 1;
    memset(host_screen, 0, sizeof host_screen);
    ui.force = 1; draw_head(); ui.force = 0;
    cap_cell(0, c2);
    mark_ok = memcmp(c0, c1, sizeof c0) && memcmp(c0, c2, sizeof c0) && memcmp(c1, c2, sizeof c0);
    trk[0].p[P_AHOLD] = 0;
    param_format(&TP[P_LPHASE], 64, v, &u);
    unit_ok = !strcmp(v, "180") && !strcmp(u, "deg");
    bad += check("footer: the tempo (BPM, the clock's measured one included) on every page: HOME's one row, row 1 of AUTO TIDE's two, row 2 elsewhere", tempo_ok);
    bad += check("capsule: a muted part has a hollow number cell, a held arp a line under its letter (three different pictures)", mark_ok);
    bad += check("units: the LFO's PHS in degrees (64 = 180 deg)", unit_ok);
    ui_power_on();
    return bad;
}

/* W14 (owner): a browser page whose OCT+ does a K2-picked action opens with LOAD picked, so one OCT+ loads the highlighted item */
static int test_load_default(void)
{
    int bad = 0;
    track_t *t = &trk[0];
    (void)t;
    ui_power_on();
    /* W14: every browser page whose OCT+ does a picked action opens with LOAD picked (no K2 first), from whatever came before */
    {
        uint32_t pg_i, pat_ok = 1, mu_ok = 1;
        for (pg_i = 0; pg_i < NPAGES; pg_i++) {          /* (every page: PATTERNS and MULTIS are the browsers; TOOLS, PARAMETER LOCKS have no LOAD) */
            if (PAGES[pg_i].graph != GR_PATS && PAGES[pg_i].graph != GR_SLOTS)
                continue;
            ui.act = 3;                                  /* (a SAVE left picked by the visit before) */
            ui.page = (uint8_t)pg_i;
            page_entered();
            if (!(act_col() == 2u && ui.act == 0u && ((act_cols() >> 1) & 1u)))
            {
                if (PAGES[pg_i].graph == GR_PATS) pat_ok = 0; else mu_ok = 0;
            }
        }
        bad += check("PATTERNS, MULTIS: on entry the action is LOAD (K2's, column 2), whatever was picked before", pat_ok && mu_ok);
    }
    ui_power_on();
    go_title("MULTIS");
    song.g[G_SLOT] = 3;
    project_save_as(2, "LOADME");
    proj_name[0] = 0;
    bad += check("MULTIS: opened, LOAD is shown picked (OCT+ keycap on K2) before any knob", act_col() == 2u && ui.act == 0u);
    press(B_OCTUP);
    bad += check("MULTIS: one OCT+ loads the highlighted multi, no K2 first", project_cur_slot() == 2u && str_eq(proj_name, "LOADME") && !ui.confirm);
    bad += check("..and LOAD stays picked (browse and load again)", act_col() == 2u);
    turn(EN_K3, 1);
    bad += check("MULTIS: K3 still picks SAVE", act_col() == 3u);
    press(B_OCTDN);
    bad += check("..OCT- from MULTIS goes HOME as from PATTERNS", at_home());
    go_title("MULTIS");
    bad += check("..back on MULTIS: LOAD again, not SAVE", act_col() == 2u && ui.act == 0u);
    go_title("PATTERNS");
    song.sel = 0;
    turn(EN_K3, 1);
    go_title("MULTIS");
    go_title("PATTERNS");
    bad += check("PATTERNS: back on the page: LOAD", act_col() == 2u && ui.act == 0u);
    return bad;
}

/* DUELL 0.2.2: a short press of SAVE opens the page that fits: PATTERNS from the sequencer (SEQ's pages), else by the output MODE
 * (LAYER: MULTIS; SPLIT, STEREO: PATCHES); TOOLS never; hold SAVE on PATTERNS / MULTIS saves over the slot picked */
static int test_save_opens(void)
{
    int bad = 0, ok;
    static const struct { const char *from; uint8_t mode; uint32_t want; } T[] = {
        {"LFO 1", DM_LAYER, GR_SLOTS},   {"ENV 2", DM_SPLIT, GR_BROWSE},     {"STEP", DM_LAYER, GR_PATS},
        {"STEP", DM_SPLIT, GR_PATS},     {"PARAMETER LOCKS", DM_STEREO, GR_PATS}, {"MIXER", DM_STEREO, GR_BROWSE},
        {"MORPH", DM_LAYER, GR_SLOTS},   {"REVERB", DM_STEREO, GR_BROWSE},   {"AMP ENV", DM_SPLIT, GR_BROWSE},
    };
    uint32_t i;
    for (i = 0; i < NELEM(T); i++) {
        ui_power_on();
        duell_mode_req = ui_mode_set = T[i].mode;
        go_title(T[i].from);
        press(B_SAVE);
        ok = !at_home() && cur_page()->fam == FAM_SAVE && cur_page()->graph == T[i].want;
        if (!ok)
            printf("  save_opens %s mode %u -> %s\n", T[i].from, (unsigned)T[i].mode, cur_page()->title);
        bad += check("SAVE opens the page that fits (SEQ: PATTERNS; LAYER: MULTIS; SPLIT, STEREO: PATCHES)", ok);
    }
    ui_power_on();                                      /* OVERVIEW (HOME) counts as any other page */
    duell_mode_req = ui_mode_set = DM_LAYER;
    go_main_to(HP_MORPH);
    press(B_SAVE);
    bad += check("  from HOME in LAYER: MULTIS", cur_page()->graph == GR_SLOTS);
    duell_mode_req = ui_mode_set = DM_SPLIT;
    press(B_SAVE);
    bad += check("  SAVE again inside the family: the next page, round to PATCHES after MULTIS (the last)", cur_page()->graph == GR_BROWSE);
    turn(EN_SELECT, -1);
    bad += check("  SELECT moves between the four", cur_page()->fam == FAM_SAVE && cur_page()->graph != GR_BROWSE);

    /* hold SAVE on PATTERNS: OVERWRITE P05 <name>? */
    ui_power_on();
    duell_mode_req = ui_mode_set = DM_SPLIT;
    go_title("PATTERNS");
    ui.ppick = 4;
    hold(B_SAVE);
    bad += check("hold SAVE on PATTERNS: the dialog for the slot picked (not the patch's)", ui.confirm == CF_HOLD_PSLOT && ui.confirm_trk == 4u);
    press(B_OCTDN);
    bad += check("  OCT-: nothing saved", !ui.confirm && !ps_changed(4));
    hold(B_SAVE);
    press(B_OCTUP);
    bad += check("  OCT+: saved at once, no NAME screen", !ui.confirm && !name_on() && ps_changed(4) && msg_is("SAVED P05"));
    /* hold SAVE on MULTIS */
    go_title("MULTIS");
    song.g[G_SLOT] = 12;
    hold(B_SAVE);                                       /* (0.2.23: no slot is empty, M12 holds the factory DEAD BUFFER: a used slot like any other) */
    bad += check("hold SAVE on MULTIS, a factory slot (M12 DEAD BUFFER): OVERWRITE?", ui.confirm == CF_HOLD_MULTI && ui.confirm_trk == 11u &&
                 project_factory(11));
    press(B_OCTDN);
    project_save_as(11, "KEEPME");
    go_title("MULTIS");
    hold(B_SAVE);
    bad += check("hold SAVE on MULTIS, a used slot: OVERWRITE?", ui.confirm == CF_HOLD_MULTI && ui.confirm_trk == 11u);
    press(B_OCTDN);
    bad += check("  OCT-: nothing changes", !ui.confirm && !name_on());
    hold(B_SAVE);
    press(B_OCTUP);
    {
        char nm[13];
        project_name(11, nm);
        bad += check("  OCT+: saved at once under the same name, no NAME screen", !ui.confirm && !name_on() && msg_is("SAVED M12") && str_eq(nm, "KEEPME"));
    }
    {   /* one question, one wording: SAVE held or knob 3 and OCT+, a pattern or a multi, as a sound's dialog: the slot, then the name, on the first line */
        static const struct { uint8_t cf, k; const char *a; } Q[4] = {{CF_HOLD_PSLOT, 4, "OVERWRITE P05 DOT DELAY?"}, {CF_OVR_PSLOT, 4, "OVERWRITE P05 DOT DELAY?"},
                                                                      {CF_HOLD_MULTI, 11, "OVERWRITE M12 KEEPME?"}, {CF_OVR_PROJ, 11, "OVERWRITE M12 KEEPME?"}};
        uint32_t i;
        int ok = 1;
        for (i = 0; i < 4u; i++) {
            char a[32], b[32];
            confirm_open(Q[i].cf, Q[i].k);
            confirm_text(a, b);
            if (strcmp(a, Q[i].a) || b[0]) {
                printf("  (the dialog reads '%s' / '%s')\n", a, b);
                ok = 0;
            }
            ui.confirm = 0;
        }
        bad += check("the four dialogs over a used pattern or multi ask the same: OVERWRITE, the slot, the name", ok);
        {   /* a typed name too wide for the card beside the question: the second line has it whole */
            char a[32], b[32];
            project_save_as(11, "NEW WOODWORK");
            confirm_open(CF_HOLD_MULTI, 11);
            confirm_text(a, b);
            ui.confirm = 0;
            bad += check("  .. a name too wide for that line stands under it, nothing is cut", str_eq(a, "OVERWRITE M12?") && str_eq(b, "NEW WOODWORK"));
            project_save_as(11, "KEEPME");
        }
        name_open(NK_PROJ_SAVE, 11);
        frame();
        ok = rows_has(Y_FOOT, 240, "SAVE") && rows_has(Y_FOOT, 240, "NO") && rows_has(Y_FOOT, 240, "RANDOM");
        name_close();
        name_open(NK_PROJ_RENAME, 11);
        frame();
        ok &= rows_has(Y_FOOT, 240, "RENAME") && rows_has(Y_FOOT, 240, "NO") && rows_has(Y_FOOT, 240, "RANDOM");
        name_close();
        bad += check("the NAME screen names its three keys: SAVE or RENAME, NO, RANDOM (knob 4)", ok);
    }
    return bad;
}


/* ---------------------------------------------------------------- item 152 (2026-10-28, owner's test9 report) --- */
/* A. FLICKER: a change on a page (the MORPH fader's colour, a patch load, the PATCHES TYPE) draws the page again WITHOUT the BG fill that went to the panel before the cards (ui_refresh,
 * draw_frame): no pixel of the screen shows a value between the one before the frame and the one after (host_fl_*), and the screen equals a hard forced redraw (nothing stale left by not filling).
 * C. PATCHES: the header shows PATCHES at every patch (never "ENGINE <name>" in the title's place, M on a higher baseline), the title's pixels are the same at all 128 patches.
 * D. MATRIX: the destination's smaller steps are the Bold face (L, T), never M or S, and fit their room.
 * E. MATRIX: the rows show the amounts as the fader sounds them (End B at the fader's B end), like the AMT card */
#define TIDE_CLASSIC_ROLL(on) (morph_musical = !(on))
static uint32_t screen_hash(uint32_t y0, uint32_t y1, uint32_t x0, uint32_t x1)
{
    uint32_t h = 2166136261u, x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            h = (h ^ host_screen[y * 240u + x]) * 16777619u;
    return h;
}
static int forced_equals_now(const char *what)           /* the screen now against a hard forced redraw of the same state */
{
    static uint16_t keep[240 * 240];
    uint32_t i, diff = 0;
    frames(800);                                         /* (the rolling digits settle) */
    memcpy(keep, host_screen, sizeof keep);
    ui.force = 1;
    frame();
    for (i = 0; i < 240u * 240u; i++)
        diff += keep[i] != host_screen[i];
    if (diff)
        printf("    item 152 A %s: %u pixels differ from a hard redraw\n", what, diff);
    return diff == 0;
}
static int test_item152_flicker(void)
{
    int bad = 0, ok = 1, ok_eq = 1, ok_soft = 1;
    uint32_t i, n, flashed = 0, steps = 0, ch = 0, hs[130], eng_prev, msg_eng = 0, same = 1;
    /* MORPH page: the fader's colour moves A -> B */
    ui_power_on();
    go_main_to(HP_MORPH);
    frames(160);
    for (i = 0; i < 12u; i++) {
        host_fl_begin();
        turn(EN_K1, 4);
        n = host_fl_end(0, 240);
        flashed += n;
        steps++;
        ok_soft &= ui.force == 0;
    }
    ok &= flashed == 0u;
    if (flashed)
        printf("    item 152 A MORPH: %u pixels flashed in %u fader steps\n", flashed, steps);
    ui_prefs |= PREF_ANIM_OFF;                           /* (b10 wave flow: the wave moves on every picture step, rests included (the belt, the ripples), so a redraw 16 ms later is another moment
                                                          * of a moving picture; ANIM OFF holds the picture steps, and the forced redraw must then equal it: nothing in the picture is stale) */
    ok_eq &= forced_equals_now("MORPH");
    ui_prefs &= ~PREF_ANIM_OFF;
    bad += check("item 152 A: the MORPH fader moving (colour A -> B) draws the page again with no blank frame (no pixel shows a value between before and after)", ok && ok_soft);
    bad += check("item 152 A:   .. and the screen equals a hard forced redraw (the BG between the cards needs no fill)", ok_eq);
    /* PATCHES: K1 through 128 patches (engine changes on the way), TYPE, FAV */
    ui_power_on();
    go_title("PATCHES");
    frames(160);
    flashed = 0;
    eng_prev = TSEL->eng_req;
    for (i = 0; i < 128u; i++) {
        host_fl_begin();
        turn(EN_K1, 1);
        n = host_fl_end(0, 240);
        flashed += n;
        hs[i] = screen_hash(0, 24, 47, 193);             /* the title's room (UT_TITLE_L .. UT_TITLE_R) */
        if (TSEL->eng_req != eng_prev)
            ch++;
        eng_prev = TSEL->eng_req;
        msg_eng |= ui.msg_t && !strncmp(ui.msg, "ENGINE", 6);
        if (i > 0 && hs[i] != hs[0])
            same = 0;
    }
    bad += check("item 152 A: PATCHES, K1 through the list: no blank frame at any patch", flashed == 0u);
    if (flashed)
        printf("    item 152 A PATCHES: %u pixels flashed\n", flashed);
    host_fl_begin();
    turn(EN_K2, 1);                                      /* TYPE */
    n = host_fl_end(0, 240);
    host_fl_begin();
    turn(EN_K2, -1);
    n += host_fl_end(0, 240);
    host_fl_begin();
    turn(EN_K4, 1);                                      /* FAV (1.1: K4; K3 opens the save window) */
    n += host_fl_end(0, 240);
    bad += check("item 152 A:   .. the TYPE and the FAV card: no blank frame", n == 0u);
    bad += check("item 152 A:   .. and the screen equals a hard forced redraw", forced_equals_now("PATCHES"));
    bad += check("item 152 C: PATCHES: the engine changed on the way (the test would see the message)", ch >= 5u);
    bad += check("item 152 C:   .. no 'ENGINE <name>' message at any patch (it took the title's place)", !msg_eng);
    bad += check("item 152 C:   .. the title's pixels are the same at all 128 patches (PATCHES, one face, one baseline)", same);
    {   /* where the message would stand: M on caps rows 4 .. 14 against the title's T on 6 .. 16 (reported, not changed: other messages use it) */
        uint32_t k;
        int32_t ty0 = -1, ty1 = -1, my0 = -1, my1 = -1;
        screen_read();
        for (k = 0; k < txt_n; k++)
            if (!strcmp(txt_log[k].s, "PATCHES") && txt_log[k].y0 < 24) { ty0 = txt_log[k].y0; ty1 = txt_log[k].y1; }
        ui_say("ENGINE ", "WHEEL");
        screen_read();
        for (k = 0; k < txt_n; k++)
            if (!strcmp(txt_log[k].s, "ENGINE WHEEL") && txt_log[k].y0 < 24) { my0 = txt_log[k].y0; my1 = txt_log[k].y1; }
        printf("    item 152 C (info): header title PATCHES ink rows %d .. %d; a message 'ENGINE WHEEL' ink rows %d .. %d\n", ty0, ty1, my0, my1);
        ui.msg_t = 0;
        bad += check("item 152 C:   .. the title PATCHES is drawn in the header's title face (T) on its baseline", ty0 >= 0);
    }
    return bad;
}
/* item 153, b10 ui-b (owner 2026-11-12): the capsule is two cells, [number | letter]: the voices count (POLY) and M / L / U (MONO / LEGATO / UNISON) are gone. The header's capsule
 * equals head_capsule drawn directly (the test sees the pixels, not the code path), and the voice mode no longer changes it */
static void cap_cell(uint32_t part, uint16_t *out)       /* the header's capsule of `part`, rows 0..H_HEAD */
{
    int32_t x0 = part ? 240 - CAP_X - CAP_W : CAP_X, x, y;
    for (y = 0; y < H_HEAD; y++)
        for (x = 0; x < CAP_W; x++)
            out[y * CAP_W + x] = host_screen[(Y_HEAD + y) * 240 + x0 + x];
}
static int test_item153_capsule(void)
{
    int bad = 0, ok_ref = 1, ok_same = 1;
    static uint16_t got[H_HEAD * 40], ref[H_HEAD * 40], first[H_HEAD * 40];
    uint32_t m, part, i;
    ui_power_on();
    settings.palette = 0; palette_set(0);
    go_main_to(HP_MORPH);
    frames(20);
    for (part = 0; part < 2u; part++)
        for (m = 0; m < 4u; m++) {
            uint32_t lit, bb;
            trk[0].p[P_VOICE] = trk[1].p[P_VOICE] = (int16_t)V_POLY;
            trk[part].p[P_VOICE] = (int16_t)m;
            memset(host_screen, 0, sizeof host_screen);
            ui.force = 1; draw_head(); ui.force = 0;
            cap_cell(part, got);
            lit = (badge_lit() >> part) & 1u;
            bb = morph_fader_of(part) >= 127u;
            memset(host_screen, 0, sizeof host_screen);
            cv_begin(240, H_HEAD, T_BG);
            head_capsule(part ? 240 - CAP_X - CAP_W : CAP_X, part, lit, bb, 0);
            cv_blit(0, Y_HEAD);
            cap_cell(part, ref);
            if (!m)
                memcpy(first, got, sizeof first);
            for (i = 0; i < (uint32_t)(H_HEAD * CAP_W); i++) {
                ok_ref &= got[i] == ref[i];
                ok_same &= got[i] == first[i];
            }
        }
    trk[0].p[P_VOICE] = trk[1].p[P_VOICE] = (int16_t)V_POLY;
    bad += check("item 153 (b10 ui-b): the header's capsule = head_capsule [number | letter] drawn directly (both parts, POLY / MONO / LEGATO / UNISON, pixel for pixel)", ok_ref);
    bad += check("item 153 (b10 ui-b):   .. the voice mode does not change the capsule (no voices count, no M / L / U)", ok_same);
    return bad;
}
/* item 157 (owner): (A) no "ENGINE <name>" header message on any page; (B) a MIDI program change of a sound says "#NN NAME" in the TITLE's place, face (T) and
 * baseline, in the part's colour, with an arrow (part 1 at its left pointing left, part 2 at its right pointing right), a message's time; a LAYER multi's "LOADED M05" in the
 * title's face too (white, no arrow); the MULTI page's own LOAD keeps the message face (M) */
static int i157_find(const char *s, uint32_t *at)       /* the header text s in txt_log (after screen_read) */
{
    uint32_t k;
    for (k = 0; k < txt_n; k++)
        if (!strcmp(txt_log[k].s, s) && txt_log[k].y0 < H_HEAD) {
            *at = k;
            return 1;
        }
    return 0;
}
#define I157_PX(c) ((uint16_t)(((c) >> 8) | ((c) << 8)))   /* (host_screen holds the panel's byte order: lcd_fill) */
/* the header's ink of colour c in x0 .. x1: the leftmost and rightmost column, and the number of pixels in column x */
static void i157_ink(uint16_t c, int32_t x0, int32_t x1, int32_t *l, int32_t *r)
{
    int32_t x, y;
    *l = 9999, *r = -1;
    for (y = 0; y < H_HEAD; y++)
        for (x = x0; x <= x1; x++)
            if (host_screen[(Y_HEAD + y) * 240 + x] == I157_PX(c)) {
                if (x < *l) *l = x;
                if (x > *r) *r = x;
            }
}
static int32_t i157_col(uint16_t c, int32_t x)
{
    int32_t y, n = 0;
    for (y = 0; y < H_HEAD; y++)
        n += host_screen[(Y_HEAD + y) * 240 + x] == I157_PX(c);
    return n;
}
static uint32_t i157_white(void)                       /* T_TEXT pixels in the title room */
{
    int32_t x, y;
    uint32_t n = 0;
    for (y = 0; y < H_HEAD; y++)
        for (x = UT_TITLE_L; x <= UT_TITLE_R; x++)
            n += host_screen[(Y_HEAD + y) * 240 + x] == I157_PX(T_TEXT);
    return n;
}
#define i157_ink_white_none() (i157_white() == 0u)
#define i157_ink_white_some() (i157_white() > 0u)
static int i158_shown(char *d, size_t n);
/* what program i of bank 0 / 1 says after its recall: the sound's number and name; of an empty USER place (U26 .. U29, b24) that it is empty (the sound stays) */
static void i157_want(uint32_t part, uint32_t i, char *w)
{
    if (sl_empty_user(i))
        snprintf(w, 24, "U%u EMPTY", 26u + i - UP_USER0);
    else
        sound_label(&trk[part], w);
}
static int test_item157_pc(void)
{
    int bad = 0, ok, ok_a = 1, ok_eng = 1, ok_face = 1, ok_col = 1, ok_arrow = 1, ok_fit = 1, ok_sel = 1, ok_dur;
    uint32_t i, at, ta, ch = 0, eng_prev, cut = 0, part;
    int32_t ty0 = -1, l, r;
    char want[24];
    /* (A) the PRESETS knob on MORPH (not PATCHES), 60 steps, the engine changing on the way; and the ENGINE page's KNOB 1 */
    ui_power_on();
    settings.palette = 0; palette_set(0);
    go_main_to(HP_MORPH);
    frames(160);
    eng_prev = TSEL->eng_req;
    for (i = 0; i < 60u; i++) {
        ui.msg_t = 0;
        presets_turn(1);
        frame();
        ch += TSEL->eng_req != eng_prev;
        eng_prev = TSEL->eng_req;
        ok_a &= !(ui.msg_t && !strncmp(ui.msg, "ENGINE", 6));
    }
    bad += check("item 157 A: the PRESETS knob on MORPH: the engine changed on the way (5 or more times)", ch >= 5u);
    bad += check("item 157 A:   .. and no 'ENGINE <name>' message at any step", ok_a);
    go_title("ENGINE");
    frames(64);
    ok = 1;
    for (i = 0; i < 6u; i++) {
        ui.msg_t = 0;
        eng_prev = TSEL->eng_req;
        turn(EN_K1, 1);
        ok &= TSEL->eng_req != eng_prev && !ui.msg_t;
    }
    bad += check("item 157 A: the ENGINE page's KNOB 1 changes the engine 6 times with no header message", ok);
    /* (B) MIDI program change of a sound, on MORPH, part 1 selected */
    ui_power_on();
    settings.palette = 0; palette_set(0);
    go_title("AUTO TIDE");                                 /* (a page with its name as the title: HOME's own header is the sound's type and number, smaller and quiet) */
    frames(160);
    screen_read();
    if (i157_find("AUTO TIDE", &ta))
        ty0 = txt_log[ta].y0;
    go_main_to(HP_MORPH);
    frames(160);
    for (part = 0; part < 2u; part++)
        for (i = 0; i < UP_BANK; i++) {                    /* (bank 0 / 1: programs 0..127, the bank's 128; UP_SLOTS is 192) */
            uint32_t s0 = song.sel, k0 = slot_of(&trk[part]);
            int32_t aw = (AF_T_CAP_H + 1) / 2, ag = text_w(&AF_T, " ");
            ui.msg_t = 0;
            pc_recall(part, i, i & 1u);                    /* (bank 0 and 1 alike) */
            ok_sel &= song.sel == s0 && slot_of(&trk[part]) == (sl_empty_user(i) ? k0 : i);
            i157_want(part, i, want);
            ok_eng &= ui.msg_t == 40u + (strlen(want) > 10u ? 4u * (strlen(want) - 10u) : 0u) && ui.msg[0] == (part ? MSG_PC2[0] : MSG_PC1[0]) && !strcmp(ui.msg + 1, want) && strncmp(ui.msg + 1, "ENGINE", 6);
            if (text_w(&AF_T, want) + aw + ag > UT_TITLE_R - UT_TITLE_L) {   /* too wide for the room: shortened in T (counted) */
                cut++;
                continue;
            }
            screen_read();
            if (!i157_find(want, &at)) {
                char sh[48] = "";                          /* (item 158: a name that leaves the arrow under 16 px is shortened with one '.': test_item158_pc checks it) */
                if (!(i158_shown(sh, sizeof sh) && sh[0] && (uint8_t)sh[strlen(sh) - 1u] == 0x85u))
                    ok_face = 0;
                continue;
            }
            ok_face &= txt_log[at].f == (const void *)&AF_T && txt_log[at].y0 == ty0;          /* T, the title's capitals' first row (same face: same baseline) */
            ok_fit &= txt_log[at].x0 >= UT_TITLE_L && txt_log[at].x1 <= UT_TITLE_R;
            i157_ink(T_PTHEME(part), UT_CAP_X + UT_CAP_W, 240 - UT_CAP_X - UT_CAP_W - 1, &l, &r);   /* (item 158: the arrow may use the room between the capsules) */
            ok_col &= l <= r && i157_ink_white_none();
            if (part ? (240 - UT_CAP_X - UT_CAP_W - 1) - (txt_log[at].x1 - 1) < 10 : txt_log[at].x0 - (UT_CAP_X + UT_CAP_W) < 10)
                continue;                                  /* (item 158: an arrow that would not fit whole is not drawn: test_item158_pc lists those) */
            if (!part)                                     /* part 1: the arrow left of the text, its tip (1 px) leftmost, its base (cap height) 5 columns on */
                ok_arrow &= l < txt_log[at].x0 && r <= txt_log[at].x1 + 1 && i157_col(T_PTHEME(part), l) == 1 && i157_col(T_PTHEME(part), l + aw - 1) == AF_T_CAP_H && l >= UT_CAP_X + UT_CAP_W;
            else                                           /* part 2: right of the text, its tip rightmost (item 158: the arrow's room is between the capsules, the text's the title's) */
                ok_arrow &= r > txt_log[at].x1 && l >= txt_log[at].x0 - 1 && i157_col(T_PTHEME(part), r) == 1 && i157_col(T_PTHEME(part), r - aw + 1) == AF_T_CAP_H && r <= 240 - UT_CAP_X - UT_CAP_W - 1;
        }
    printf("    item 157 B (info): %u of 256 program changes have a label too wide for T in the title room (shortened)\n", cut);
    bad += check("item 157 B: a program change (128 slots x 2 parts, bank 0 / 1) says '#NN NAME' of the loaded patch ('U26 EMPTY' for an empty USER place, b24), marked part 1 / part 2, for its length's frames; never an engine name", ok_eng);
    bad += check("item 157 B:   .. the selected part stays, the part gets slot n (an empty USER place: it keeps its sound, b24)", ok_sel);
    bad += check("item 157 B:   .. drawn in the title's face T, its capitals on the title's rows (as AUTO TIDE)", ok_face && ty0 > 0);
    bad += check("item 157 B:   .. inside the title room; no white ink there (the part's colour)", ok_fit && ok_col);
    bad += check("item 157 B:   .. the arrow: part 1 at the left pointing left, part 2 at the right pointing right (tip 1 px, base as tall as the capitals)", ok_arrow);
    ui.msg_t = 0;
    pc_recall(1, 9, 0);
    frames(ui.msg_t * 16u);
    screen_read();
#if TIDE_HOME
    home_title(want);
#else
    str_cpy(want, "MORPH", sizeof want);
#endif
    ok_dur = !ui.msg_t && want[0] && i157_find(want, &ta);
    bad += check("item 157 B:   .. after its frames the title is back (HOME's: the sound's type and number)", ok_dur);
    /* a long name: shortened in T, never in a smaller face (the room minus the arrow; item 158: the cut text then placed as the title) */
    {
        ok = 0;
        ui_say(MSG_PC1, "#128 WWWWWWWWWWWW");
        screen_read();
        for (i = 0; i < txt_n; i++)
            if (txt_log[i].y0 < H_HEAD && txt_log[i].s[0] == '#') {
                ok = txt_log[i].f == (const void *)&AF_T && txt_log[i].x0 >= UT_TITLE_L && txt_log[i].x1 <= UT_TITLE_R && strcmp(txt_log[i].s, "#128 WWWWWWWWWWWW") && (strchr(txt_log[i].s, '.') || strchr(txt_log[i].s, '\x85'));   /* (the cut mark: T draws it as one '.') */
                printf("    item 157 B (info): a too-long label reads '%s' (x %d .. %d)\n", txt_log[i].s, txt_log[i].x0, txt_log[i].x1);
            }
        ui.msg_t = 0;
        bad += check("item 157 B:   .. a label too wide is shortened in T inside the room (never a smaller face), the cut shown by one '.'", ok);
    }
    /* LAYER: a multi's program change: LOADED M05 in T on the title's row, white; the MULTI page's LOAD: the message face as before */
    duell_mode_req = DM_LAYER;
    frames(64);
    ui.msg_t = 0;
    pc_recall(PCQ_MULTI, 4, 0);
    ok = ui.msg[0] == MSG_TITLE[0] && !strcmp(ui.msg + 1, "LOADED M05") && ui.msg_t == 40u;
    screen_read();
    ok &= i157_find("LOADED M05", &at) && txt_log[at].f == (const void *)&AF_T && txt_log[at].y0 == ty0 && i157_ink_white_some();
    bad += check("item 157 B: LAYER, a multi's program change: 'LOADED M05' in the title's face and row, white, 40 frames", ok);
    ui.msg_t = 0;
    project_load(4);
    screen_read();
    ok = i157_find("LOADED M05", &at) && txt_log[at].f != (const void *)&AF_T;
    bad += check("item 157 B:   .. the MULTI page's own LOAD keeps the message face (only the program change changed)", ok);
    ui.msg_t = 0;
    duell_mode_req = DM_STEREO;
    return bad;
}
/* ---------------------------------------------------------------- item 158 S1 (owner): a program change's '#NN NAME' is the TITLE exactly, only its colour is the part's; the arrow at its end, never cropped --- */
static uint16_t i158_pc[240 * H_HEAD], i158_plain[240 * H_HEAD], i158_ref[240 * H_HEAD];
static void i158_grab(uint16_t *d)
{
    memcpy(d, host_screen + Y_HEAD * 240, sizeof(uint16_t) * 240u * H_HEAD);
}
/* how far pixel px (host_screen order) lies from T_BG toward ink, 0 .. 1000, on the channel where ink and the background differ most */
static int32_t i158_alpha(uint16_t px, uint16_t ink)
{
    uint16_t p = swap16(px), b = T_BG;
    int32_t c[3][3] = {{p >> 11, (p >> 5) & 63, p & 31}, {b >> 11, (b >> 5) & 63, b & 31}, {ink >> 11, (ink >> 5) & 63, ink & 31}};
    int32_t k, best = 0, d = 0;
    for (k = 0; k < 3; k++)
        if (abs(c[2][k] - c[1][k]) * (k == 1 ? 1 : 2) > d) {
            d = abs(c[2][k] - c[1][k]) * (k == 1 ? 1 : 2);
            best = k;
        }
    return d ? (c[0][best] - c[1][best]) * 1000 / (c[2][best] - c[1][best]) : 0;
}
/* one program change, already on the screen in i158_pc: the text pixel for pixel the title head_title_draw makes of the same string (its place, face, size; the ink's share at every
 * pixel within 0.15), every other pixel in the arrow's room the arrow (6 columns 1, 3 .. 11 rows, tip outward, at the text's end, exact part colour), the arrow whole between the
 * capsules; outside that room the header as without the message (the capsules untouched). Returns 0 and prints what differs */
static int32_t i158_mt, i158_mc;
static uint32_t i158_short_n;
/* the text the header shows now (after screen_read): the T text on the header's rows -> d */
static int i158_shown(char *d, size_t n)
{
    uint32_t k;
    for (k = 0; k < txt_n; k++)
        if (txt_log[k].y0 < H_HEAD && txt_log[k].f == (const void *)&AF_T && txt_log[k].x0 > UT_CAP_X + UT_CAP_W - 2) {
            str_cpy(d, txt_log[k].s, n);
            return 1;
        }
    return 0;
}
/* the free columns between string s drawn as a page title (head_title_draw, pixels) and the capsule outline on the part's side (a global screen: the canvas edge) */
static int32_t i158_free(const char *s, uint32_t part, int glob)
{
    int32_t lo = glob ? 0 : UT_CAP_X + UT_CAP_W, hi = glob ? 239 : 240 - UT_CAP_X - UT_CAP_W - 1, x, y, l = 9999, r = -1;
    cv_begin(240, H_HEAD, T_BG);
    head_title_draw(s, glob);
    cv_blit(0, Y_HEAD);
    for (y = 0; y < H_HEAD; y++)
        for (x = lo; x <= hi; x++)
            if (host_screen[(Y_HEAD + y) * 240 + x] != I157_PX(T_BG)) {
                if (x < l) l = x;
                if (x > r) r = x;
            }
    return r < 0 ? 999 : part ? hi - r : l - lo;
}
/* item 158 (owner): the label shown is the full name when the arrow has its 16 free px (10 + 3 + 3), else the name shortened a character at a time with one '.' (T: the ellipsis code),
 * the longest such that leaves 16 px (one character more would not) */
static int i158_short_ok(const char *want, const char *shown, uint32_t part, int glob)
{
    size_t L = strlen(shown), j;
    char more[48];
    if (!strcmp(want, shown))
        return i158_free(want, part, glob) >= 16;
    if (!L || (uint8_t)shown[L - 1u] != 0x85u || strncmp(want, shown, L - 1u) || i158_free(shown, part, glob) < 16)
        return 0;
    i158_short_n++;
    for (j = L - 1u; want[j] == ' '; j++)               /* (one character more: the cut drops trailing spaces) */
        ;
    if (!want[j])
        return 1;
    memcpy(more, want, j + 1u);
    more[j + 1u] = (char)0x85;
    more[j + 2u] = 0;
    return i158_free(more, part, glob) < 16 && i158_free(want, part, glob) < 16;
}
static int i158_one(uint32_t part, const char *want, int glob, int32_t *arl, int32_t *arr)
{
    int32_t lo = glob ? 0 : UT_CAP_X + UT_CAP_W, hi = glob ? 239 : 240 - UT_CAP_X - UT_CAP_W - 1, x, y, tl = 9999, tr = -1, el = 9999, er = -1, h[240];
    uint16_t ink = T_PTHEME(part), bg = I157_PX(T_BG);
    int bad_t = 0, bad_e = 0, bad_c = 0, ok_a = 1;
    cv_begin(240, H_HEAD, T_BG);                       /* the reference: the same string drawn as a page title (white) */
    head_title_draw(want, glob);
    cv_blit(0, Y_HEAD);
    i158_grab(i158_ref);
    memset(h, 0, sizeof h);
    for (y = 0; y < H_HEAD; y++)
        for (x = 0; x < 240; x++) {
            uint16_t p = i158_pc[y * 240 + x], r = i158_ref[y * 240 + x];
            if (x < lo || x > hi) {                     /* outside the arrow's room: as the header without the message (or, global, nothing) */
                if (glob ? p != bg : p != i158_plain[y * 240 + x])
                    bad_c++;
                continue;
            }
            if (r != bg) {                              /* a pixel of the title's text */
                if (p == bg || abs(i158_alpha(p, ink) - i158_alpha(r, T_TEXT)) > 150 || (r == I157_PX(T_TEXT) && p != I157_PX(ink)))   /* (a full pixel of the title: exactly the part's colour) */
                    bad_t++;
                if (x < tl) tl = x;
                if (x > tr) tr = x;
            } else if (p != bg) {                       /* not the text: must be the arrow */
                if (p != I157_PX(ink))
                    bad_e++;
                h[x]++;
                if (x < el) el = x;
                if (x > er) er = x;
            }
        }
    *arl = el;
    *arr = er;
    if (er < 0 || er - el + 1 != 10)                    /* ALWAYS drawn: the arrow of capsule_shift_and_part_load.png (left): 10 columns, a head of 1 3 5 7 9 11 rows from the tip, a shaft of 4 x 3 rows */
        ok_a = 0;
    else
        for (x = el; x <= er; x++) {                    /* part 1: tip leftmost; part 2: tip rightmost (the exact mirror) */
            int32_t j = part ? er - x : x - el;
            ok_a &= h[x] == (j < 6 ? 2 * j + 1 : 3);
            for (y = 0; y < H_HEAD; y++)                /* (and on the capitals' rows, centred on their middle row: rows 6 .. 16, the shaft 10 .. 12) */
                if ((i158_pc[y * 240 + x] == I157_PX(ink)) != (y >= 11 - (h[x] - 1) / 2 && y <= 11 + (h[x] - 1) / 2))
                    ok_a = 0;
        }
    if (ok_a) {   /* item 158 (owner): HALFWAY in the free columns between the ink and the capsule's outline (the canvas's edge on a global screen), an odd pixel to the text's side; >= 3 px both sides */
        int32_t f = part ? hi - tr : tl - lo, want_l = part ? tr + 1 + (f - 10 + 1) / 2 : lo + (f - 10) / 2;
        ok_a &= el == want_l;
        i158_mt = part ? el - tr - 1 : tl - er - 1;      /* (the margins: to the text, to the capsule) */
        i158_mc = part ? hi - er : el - lo;
        ok_a &= i158_mt >= i158_mc && i158_mt - i158_mc <= 1 && i158_mc >= 3;
    }
    if (bad_t || bad_e || bad_c || !ok_a || tr < 0)
        printf("    item 158 S1: part %u '%s'%s: text pixels off %d, stray %d, outside the room %d, arrow %s (x %d .. %d, text %d .. %d)\n", part + 1u, want, glob ? " (global)" : "",
               bad_t, bad_e, bad_c, ok_a ? "ok" : "WRONG", el, er, tl, tr);
    return !bad_t && !bad_e && !bad_c && ok_a && tr >= 0;
}
/* one program change on the screen: header with and without it grabbed, the shown text checked (shortened or not) and drawn exactly as the title of what it shows */
static int i158_pc_check(uint32_t part, const char *want, int glob, int32_t *al, int32_t *ar, int *short_ok)
{
    char shown[48] = "";
    screen_read();
    i158_grab(i158_pc);
    (void)i158_shown(shown, sizeof shown);
    ui.msg_t = 0;
    screen_read();
    i158_grab(i158_plain);
    *short_ok = shown[0] && i158_short_ok(want, shown, part, glob);
    if (!*short_ok)
        printf("    item 158 S1: part %u '%s' shown as '%s': not the longest cut that leaves 16 px\n", part + 1u, want, shown);
    return i158_one(part, shown, glob, al, ar);
}
static int test_item158_pc(void)
{
    int bad = 0, ok = 1, okg = 1, oks = 1, glob, so;
    uint32_t part, i, n = 0;
    int32_t wmax = 0, al, ar, amin = 999, amax = -1;
    char wl[40] = "";
    i158_short_n = 0;
    for (glob = 0; glob < 2; glob++) {
        ui_power_on();
        settings.palette = 0; palette_set(0);
        if (glob) go_title("MIXER"); else go_main_to(HP_MORPH);   /* (a global screen, no capsules: GLO's MIXER; TIDE has no MODE page) */
        frames(160);
        for (part = 0; part < 2u; part++)
            for (i = 0; i < UP_BANK; i++) {                /* (bank 0: programs 0..127) */
                char want[40];
                ui.msg_t = 0;
                pc_recall(part, i, 0);
                i157_want(part, i, want);
                if (!i158_pc_check(part, want, glob, &al, &ar, &so)) {
                    if (glob) okg = 0; else ok = 0;
                }
                oks &= so;
                if (!glob) {
                    n++;
                    if (text_w16(&AF_T, want) > wmax) { wmax = text_w16(&AF_T, want); str_cpy(wl, want, sizeof wl); }
                    if (part == 0u && al < amin) amin = al;
                    if (part == 1u && ar > amax) amax = ar;
                }
            }
    }
    printf("    item 158 S1 (info): %u labels, %u of them shortened; the widest '%s' %d.%02d px in T; arrows from x %d (part 1) to x %d (part 2); the capsules' outlines end at %d and start at %d\n", n,
           i158_short_n, wl, wmax / 16, (wmax % 16) * 100 / 16, amin, amax, UT_CAP_X + UT_CAP_W - 1, 240 - UT_CAP_X - UT_CAP_W);
    bad += check("item 158 S1: a program change (128 slots x 2 parts, MORPH): the text pixel for pixel the page title of what it shows (place, face, size, baseline), only the colour the part's", ok && n == 256u);
    bad += check("item 158 S1:   .. the arrow ALWAYS drawn at the text's end (part 1 left pointing left, part 2 right pointing right, the picture's stroked arrow, mirrored), halfway in the free room, >= 3 px from the ink and the capsule, the capsules untouched", ok);
    bad += check("item 158 S1:   .. the same on a global screen (MODE: no capsules), the arrow inside the canvas", okg);
    bad += check("item 158 S1:   .. the name shown whole when the arrow has 16 free px, else shortened with one '.' to the longest that leaves them", oks);
    {   /* user names: long ones (M, W, every length that fits the title room and more) shortened, the arrow always there, both parts */
        static const char *const W[] = {"#128 MMMMMMMMMMMMMMMM", "#128 WWWWWWWWWWWWWWWW", "#99 PWM STRINGS XLW", "#7 A B C D E F G H I J"};
        char t[24];
        int okn = 1;
        uint32_t L, q, cut = 0;
        ui_power_on();
        settings.palette = 0; palette_set(0);
        go_main_to(HP_MORPH);
        frames(160);
        for (q = 0; q < 4u; q++)
            for (L = 6; L <= strlen(W[q]); L++) {
                str_cpy(t, W[q], L + 1u);
                for (part = 0; part < 2u; part++) {
                    char sh[48] = "";
                    ui_say(part ? MSG_PC2 : MSG_PC1, t);
                    screen_read();
                    (void)i158_shown(sh, sizeof sh);
                    cut += strcmp(sh, t) != 0;
                    okn &= i158_pc_check(part, t, 0, &al, &ar, &so) && so;
                }
            }
        printf("    item 158 S1 (info): user names: %u of the tried labels shortened\n", cut);
        bad += check("item 158 S1:   .. long user names ('#128 MMMM..', '#128 WWWW..', every length): shortened with one '.', the arrow always whole with its 3 px, the text the title's", okn && cut > 0u);
    }
    ui.msg_t = 0;
    return bad;
}
static int test_item152_matrix(void)
{
    int bad = 0, ok_face = 1, ok_fit = 1, seen_t = 0, seen_l = 0, ok_view = 1;
    uint32_t d, k, a;
    static const int8_t AM[2] = {-64, 63};
    ui_power_on();
    go_title("MATRIX 1-4");
    for (a = 0; a < 2u; a++)
        for (d = 1; d < MD_N; d++) {
            TSEL->p[P_M1SRC] = MS_LFO;
            TSEL->p[P_M1DST] = (int16_t)d;
            TSEL->p[P_M1AMT] = AM[a];
            mod_ui_slot = 0;
            screen_read();
            for (k = 0; k < txt_n; k++) {
                int32_t row = 56;                        /* MX_Y0, row 0 */
                if (txt_log[k].y0 >= row + 17 && txt_log[k].y1 < row + 38 && txt_log[k].x0 >= 30) {   /* the lower line of the row: the destination and the amount */
                    const void *f = txt_log[k].f;
                    if (f == (const void *)&AF_T) seen_t = 1;
                    if (f == (const void *)&AF_L) seen_l = 1;
                    if (f != (const void *)&AF_T && f != (const void *)&AF_L && !(f == (const void *)&AF_M && !strcmp(txt_log[k].s, "%"))) {   /* (the amount's % is M by design: change list A.2 / D) */
                        ok_face = 0;
                        printf("    item 152 D: dst %u '%s' drawn in another face\n", d, txt_log[k].s);
                    }
                    if (txt_log[k].x1 > 236 || txt_log[k].x0 < 33) {
                        ok_fit = 0;
                        printf("    item 152 D: dst %u '%s' box %d .. %d\n", d, txt_log[k].s, txt_log[k].x0, txt_log[k].x1);
                    }
                }
            }
        }
    bad += check("item 152 D: MATRIX rows: the destination's name and the amount are in the Bold faces at every step (L, else T), never the thin M or S", ok_face && seen_t && seen_l);
    bad += check("item 152 D:   .. every destination x both widest amounts fits the row", ok_fit);
    /* E: the rows follow the fader: End B at 127 */
    {
        uint32_t seed, moved = 0;
        char want[16], ex[16];
        const char *u;
        ui_power_on();
        TSEL->p[P_M1SRC] = MS_LFO; TSEL->p[P_M1DST] = MD_CUT; TSEL->p[P_M1AMT] = 20;
        TSEL->p[P_M2SRC] = MS_ENV; TSEL->p[P_M2DST] = MD_SHP; TSEL->p[P_M2AMT] = -30;
        go_title("MATRIX 1-4");
        morph_act(MQ_AMOUNT, morph_mask(song.sel), 60u, song.sel);
        morph_act(MQ_FADER, morph_mask(song.sel), 127u, song.sel);
        TIDE_CLASSIC_ROLL(1);
        for (seed = 0; seed < 24u && morph_view(song.sel, MSLOT_ID(0) + 2u) == TSEL->p[P_M1AMT]; seed++) {   /* (a roll may keep slot 1's amount: roll again) */
            morph_act(MQ_ROLL, morph_mask(song.sel), 1u, song.sel);
            frames(64);
        }
        TIDE_CLASSIC_ROLL(0);
        frames(160);
        moved = morph_view(song.sel, MSLOT_ID(0) + 2u) != TSEL->p[P_M1AMT];
        param_format(&TP[P_M1AMT], morph_view(song.sel, MSLOT_ID(0) + 2u), want, &u);
        param_format(&TP[P_M1AMT], TSEL->p[P_M1AMT], ex, &u);
        screen_read();
        for (k = 0, seed = 0; k < txt_n; k++)
            if (txt_log[k].y0 >= 56 + 17 && txt_log[k].y1 < 56 + 38 && !strcmp(txt_log[k].s, want))
                seed = 1;
        ok_view = moved && seed;
        if (!ok_view)
            printf("    item 152 E: End B moved the amount: %u, row shows '%s' (the Original '%s')\n", moved, seed ? want : "?", ex);
        bad += check("item 152 E: MATRIX rows show the amount as the fader sounds it (at B: the rolled End B's), as the AMT card does", ok_view);
    }
    return bad;
}

/* ---------------------------------------------------------------- item 156 (owner-approved design: the CELL pages, TEMPLATE 8) --- */
/* The pages whose picture was only the calm curve (CHORUS, DELAY 1/2, DELAY 2/2, REVERB, SHIMMER, DUCK 1/2, DUCK 2/2, VOICE 1/2, VOICE 2/2, EDIT 1, EDIT 2; not ARP 3/3: it keeps its old layout and live scope) have no picture: the cards that show are big cells,
 * placed by their number (4: 2 x 2 of 116 x 92 at x 3 / 121, y 27 / 124; 3: one 234 wide on top, two under it; 2: two wide rows; 1: one wide on top). The expected rectangles are written here from the design,
 * not taken from the firmware. A CHOICE has a segment bar: 1/N of the track at the option's place in the knob's order (a switch: a half); a value keeps its bar from the left */
static void c156_rect(uint32_t n, uint32_t k, int32_t r[4])
{
    r[3] = 92;
    if (n >= 4u) { r[0] = 3 + 118 * (int32_t)(k & 1u); r[1] = 27 + 97 * (int32_t)(k >> 1); r[2] = 116; }
    else if (n == 3u && k) { r[0] = 3 + 118 * (int32_t)(k - 1u); r[1] = 124; r[2] = 116; }
    else { r[0] = 3; r[1] = 27 + (n == 2u ? 97 * (int32_t)k : 0); r[2] = 234; }
}
typedef struct { const char *title; int8_t eng, voice, dksrc, dmode, rtype, duel; uint8_t n; } c156_case_t;
static void c156_state(const c156_case_t *s)
{
    ui_power_on();
    settings.palette = 0; palette_set(0);
    ui_mode_set = s->duel ? DM_SPLIT : DM_STEREO; duell_mode_req = s->duel ? DM_SPLIT : DM_STEREO;
    duell_mode = duell_mode_req;                        /* (item 158: the mode as the audio path leaves it; CHORUS + STEREO has its STEREO cards outside DUEL only) */
    if (s->eng >= 0) { TSEL->eng_req = TSEL->engine = (uint8_t)s->eng; }
    if (s->voice >= 0) TSEL->p[P_VOICE] = s->voice;
    if (s->dksrc >= 0) TSEL->p[P_DKSRC] = s->dksrc;
    if (s->dmode >= 0) song.g[G_DMODE] = s->dmode;
    if (s->rtype >= 0) song.g[G_RTYPE] = s->rtype;
    go_title(s->title);
    frames(64);
    screen_read();
}
/* the bar row of the cell at r (its middle row): the run of the colour at x0 + mid, -> its first x and its end (exclusive), screen columns */
static void c156_run(const int32_t r[4], int32_t mid, int32_t *a, int32_t *b)
{
    int32_t y = r[1] + 75 + 1, x = mid;
    uint16_t f = host_screen[y * 240 + x];
    for (*a = x; *a - 1 >= r[0] && host_screen[y * 240 + *a - 1] == f; (*a)--) ;
    for (*b = x; *b < r[0] + r[2] && host_screen[y * 240 + *b] == f; (*b)++) ;
}
/* a CHOICE's segment: the cell of column c shows option i of n: the run is 1/n of the track (x + 6 .. x + w - 6) at its place, +-1 px; the track beside it is another colour */
static int c156_seg(uint32_t c, uint32_t i, uint32_t n, const char *what)
{
    int32_t r[4], bw, sx, ex, a, b, y;
    c156_rect(cell_n, cell_at[c], r);
    bw = r[2] - 12;
    sx = r[0] + 6 + (int32_t)i * bw / (int32_t)n;
    ex = r[0] + 6 + ((int32_t)i + 1) * bw / (int32_t)n;
    c156_run(r, (sx + ex) / 2, &a, &b);
    y = r[1] + 76;
    if (abs(a - sx) > 1 || abs(b - ex) > 1 || host_screen[y * 240 + (i ? r[0] + 7 : r[0] + r[2] - 8)] == host_screen[y * 240 + (sx + ex) / 2]) {
        printf("    item 156 %s: option %u of %u: segment %d .. %d, expected %d .. %d\n", what, i, n, a, b, sx, ex);
        return 0;
    }
    return 1;
}
static int test_item156_cells(void)
{
    static const c156_case_t CS[] = {
        {"REVERB", -1, -1, -1, -1, 2, 0, 4}, {CHORUS_PAGE_TITLE, -1, -1, -1, -1, -1, 0, 4}, {CHORUS_PAGE_TITLE, -1, -1, -1, -1, -1, 1, 2}, {"SHIMMER", -1, -1, -1, -1, 3, 0, 2}, {"DELAY 1/2", -1, -1, -1, 0, -1, 0, 4},
        {"DELAY 2/2", -1, -1, -1, 0, -1, 0, 3}, {"DELAY 2/2", -1, -1, -1, 1, -1, 0, 4}, {"DELAY 2/2", -1, -1, -1, 2, -1, 0, 3}, {"DELAY 2/2", -1, -1, -1, 3, -1, 0, 3},
        {"DELAY 2/2", -1, -1, -1, 0, -1, 1, 3}, {"DELAY 2/2", -1, -1, -1, 2, -1, 1, 2},
        {"DUCK 1/2", -1, -1, 3, -1, -1, 0, 1}, {"DUCK 1/2", -1, -1, 0, -1, -1, 0, 3}, {"DUCK 1/2", -1, -1, 1, -1, -1, 0, 3}, {"DUCK 1/2", -1, -1, 2, -1, -1, 0, 4},
        {"DUCK 2/2", -1, -1, 0, -1, -1, 0, 3},          /* (item 158: DUCK 2/2 with SOURCE OFF has no card: it is out of the page order, test_item158_pages) */
        {"VOICE 1/2", -1, V_POLY, -1, -1, -1, 0, 2}, {"VOICE 1/2", -1, V_MONO, -1, -1, -1, 0, 3}, {"VOICE 1/2", -1, V_LEGATO, -1, -1, -1, 0, 3}, {"VOICE 1/2", -1, V_UNISON, -1, -1, -1, 0, 4},
        {"VOICE 2/2", -1, V_POLY, -1, -1, -1, 0, 4}, {"VOICE 2/2", -1, V_MONO, -1, -1, -1, 0, 3}, {"VOICE 2/2", -1, V_UNISON, -1, -1, -1, 0, 4}, {"VOICE 2/2", -1, V_POLY, -1, -1, -1, 1, 3},
        {"EDIT 1", 0, -1, -1, -1, -1, 0, 4},
        {"EDIT 1", 9, -1, -1, -1, -1, 0, 4}, {"EDIT 1", 11, -1, -1, -1, -1, 0, 2}, {"EDIT 1", 14, -1, -1, -1, -1, 0, 4}, {"EDIT 1", 15, -1, -1, -1, -1, 0, 2}, {"EDIT 1", 8, -1, -1, -1, -1, 0, 4},
        {"EDIT 2", 9, -1, -1, -1, -1, 0, 1},
    };   /* (b13-acid: ANALOG's default sound is SAW 303, WAVE ACID: its EDIT 1 is NOIS, DRV, MIX and ACC (params.c pg_id: MIX moves there from the ENGINE page), 4 cells; WAVE has a fourth card since b21: WARP MODE) */
    static const struct { const char *title; int8_t eng; uint8_t grid; } KEEP[] = {   /* pages with a real picture: as they were */
        {"EDIT 1", 7, 1}, {"EDIT 1", 12, 1}, {"EDIT 2", 12, 1}, {"ENGINE", 0, 5}, {"SUB OSC", -1, 1}, {"AMP ENV", -1, 1}, {"LFO 1", -1, 1}, {"ARP 1/3", -1, 16}, {"ARP 3/3", 0, 14}, {"ARP 3/3", 12, 14},
    };
    int bad = 0, ok_n = 1, ok_geo = 1, ok_txt = 1, ok_px = 1, ok_keep = 1, ok_seg = 1, ok_val = 1, ok_redraw = 1, ok_sw = 1;
    uint32_t k, c, i;
    for (k = 0; k < sizeof CS / sizeof CS[0]; k++) {
        const c156_case_t *s = &CS[k];
        int32_t rr[4][4], y, x, nsh = 0;
        uint16_t bg;
        char nm[48];
        c156_state(s);
        snprintf(nm, sizeof nm, "%s eng %d voice %d src %d mode %d %s", s->title, s->eng, s->voice, s->dksrc, s->dmode, s->duel ? "DUEL" : "STEREO");
        if (grid_on != 14u || cell_n != s->n) {
            printf("    item 156 %s: grid %u, %u cells (expected 14, %u)\n", nm, grid_on, cell_n, s->n);
            ok_n = 0;
            continue;
        }
        for (c = 0; c < 4u; c++) {                       /* the cells in the columns' order, each where the design puts it */
            int32_t g[4];
            if (cell_at[c] == 0xFFu)
                continue;
            if (cell_at[c] != (uint32_t)nsh)
                ok_geo = 0;
            c156_rect(s->n, cell_at[c], rr[nsh]);
            grid_geo(c, &g[0], &g[1], &g[2], &g[3]);
            if (memcmp(g, rr[nsh], sizeof g)) {
                printf("    item 156 %s K%u: cell %d,%d %dx%d, expected %d,%d %dx%d\n", nm, c + 1, g[0], g[1], g[2], g[3], rr[nsh][0], rr[nsh][1], rr[nsh][2], rr[nsh][3]);
                ok_geo = 0;
            }
            {   /* its label on the label row (pen x + 21, the capitals' last row y + 19) and its value on the value row (x + 6, y + 58); the hook gives line boxes, a little wider */
                uint32_t q, lbl = 0, val = 0;
                for (q = 0; q < txt_n; q++) {
                    if (txt_log[q].x0 >= rr[nsh][0] + 20 && txt_log[q].x0 <= rr[nsh][0] + 26 && txt_log[q].y1 >= rr[nsh][1] + 18 && txt_log[q].y1 <= rr[nsh][1] + 22)   /* (the hook's box: the line box) */
                        lbl = 1;
                    if (txt_log[q].x0 >= rr[nsh][0] + 4 && txt_log[q].x0 <= rr[nsh][0] + 11 && txt_log[q].y1 >= rr[nsh][1] + 56 && txt_log[q].y1 <= rr[nsh][1] + 62)
                        val = 1;
                }
                if (!lbl || !val) {
                    printf("    item 156 %s K%u: label %u value %u on their rows\n", nm, c + 1, lbl, val);
                    ok_txt = 0;
                }
            }
            nsh++;
        }
        for (i = 0; i < txt_n; i++) {                    /* every text of the body inside one cell, whole (not cut by its edge), no two texts overlap */
            uint32_t q, in = 0;
            if (txt_log[i].y0 < 27 || txt_log[i].y1 > 215)
                continue;
            for (q = 0; q < (uint32_t)nsh; q++)
                if (txt_log[i].x0 >= rr[q][0] && txt_log[i].x1 < rr[q][0] + rr[q][2] && txt_log[i].y0 >= rr[q][1] && txt_log[i].y1 < rr[q][1] + rr[q][3])
                    in++;
            for (q = 0; q < txt_n; q++)
                if (q != i && txt_log[q].y0 >= 27 && txt_log[q].y1 <= 215 && txt_log[q].x0 <= txt_log[i].x1 && txt_log[i].x0 <= txt_log[q].x1 && txt_log[q].y0 <= txt_log[i].y1 && txt_log[i].y0 <= txt_log[q].y1)
                    in = 9;
            if (in == 0u) {                              /* a LABEL wider than its room is cut by the cell's edge, never shortened (the long-label rule, as on the card it had before): listed, not a failure */
                for (q = 0; q < (uint32_t)nsh; q++)
                    if (txt_log[i].x0 == rr[q][0] + 21 && txt_log[i].y1 >= rr[q][1] + 18 && txt_log[i].y1 <= rr[q][1] + 22 && txt_log[i].x1 >= rr[q][0] + rr[q][2]) {
                        printf("    item 156 (info) %s: the label '%s' is %d px, cut by the cell's edge (x %d) as on the card before\n", nm, txt_log[i].s, txt_log[i].x1 - txt_log[i].x0 + 1, rr[q][0] + rr[q][2] - 1);
                        in = 1;
                    }
            }
            if (in != 1u) {
                printf("    item 156 %s: text '%s' %d,%d .. %d,%d %s\n", nm, txt_log[i].s, txt_log[i].x0, txt_log[i].y0, txt_log[i].x1, txt_log[i].y1, in == 9u ? "overlaps another" : "not inside one cell");
                ok_txt = 0;
            }
        }
        bg = host_screen[120 * 240 + 1];                 /* (x 1: left of every cell) */
        for (y = 27; y <= 215; y++)                      /* nothing outside the cells: no picture, no curve, no stale card */
            for (x = 0; x < 240; x++) {
                int32_t q, in = 0;
                for (q = 0; q < nsh; q++)
                    in |= x >= rr[q][0] && x < rr[q][0] + rr[q][2] && y >= rr[q][1] && y < rr[q][1] + rr[q][3];
                if (!in && host_screen[y * 240 + x] != bg) {
                    if (ok_px)
                        printf("    item 156 %s: pixel %d,%d outside the cells is drawn\n", nm, x, y);
                    ok_px = 0;
                    y = 999;
                    break;
                }
            }
    }
    bad += check("item 156: the CELL pages (CHORUS, DELAY 1/2, 2/2, REVERB, SHIMMER, DUCK 1/2, 2/2, VOICE 1/2, 2/2, EDIT 1, EDIT 2): template 8, as many cells as cards show in every state (modes, SOURCE, engines, DUEL)", ok_n);
    bad += check("item 156:   .. each cell where the design puts it (4: 2 x 2 of 116 x 92; 3: a wide one over two; 2: two wide rows; 1: one wide on top), in the columns' order", ok_geo);
    bad += check("item 156:   .. the label and the value on their rows; every text inside one cell, whole, none overlapping", ok_txt);
    bad += check("item 156:   .. nothing drawn outside the cells (no calm curve, no picture, nothing left of a card that hid)", ok_px);
    for (k = 0; k < sizeof KEEP / sizeof KEEP[0]; k++) {
        c156_case_t s = {KEEP[k].title, KEEP[k].eng, -1, -1, -1, -1, 0, 0};
        c156_state(&s);
        if (grid_on != KEEP[k].grid) {
            printf("    item 156 %s (engine %d): grid %u, expected %u as before\n", KEEP[k].title, KEEP[k].eng, grid_on, KEEP[k].grid);
            ok_keep = 0;
        }
    }
    bad += check("item 156:   .. the pages with a picture keep their template (EDIT 1 / 2 of WHEEL and FM6, ENGINE, SUB OSC, AMP ENV, LFO 1, ARP 1/3, ARP 3/3 (old layout))", ok_keep);
    /* the CHOICE segments */
    {
        static const c156_case_t RV = {"REVERB", -1, -1, -1, -1, 0, 0, 4}, DL = {"DELAY 1/2", -1, -1, -1, 0, -1, 0, 4}, VO = {"VOICE 1/2", -1, V_POLY, -1, -1, -1, 0, 2},
                                 V2 = {"VOICE 2/2", -1, V_POLY, -1, -1, -1, 0, 4}, SH = {"SHIMMER", -1, -1, -1, -1, 3, 0, 2}, D2 = {"DUCK 2/2", -1, -1, 0, -1, -1, 0, 3};
        static const int8_t DIV_V[5] = {9, 0, 1, 12, 7}, DIV_R[5] = {0, 7, 10, 16, 2};   /* N_DIV stored -> its place by length: 4BAR first, 1/4 8th, 1/8 11th, 32T last, 1/1 3rd */
        static const int8_t SRC_V[4] = {3, 0, 1, 2};                                       /* DUCK SOURCE as the knob shows it: OFF, TEMPO PUMP, OTHER PART, MIDI NOTE */
        c156_state(&RV);
        for (i = 0; i < 6u; i++) {                       /* REVERB TYPE: 6 options in a 116 cell */
            song.g[G_RTYPE] = (int16_t)i;
            screen_read();
            ok_seg &= c156_seg(0, i, 6, "REVERB TYPE");
        }
        song.g[G_RTYPE] = 2;
        song.g[G_RSIZE] = 0;                             /* a value (SIZE) keeps its bar from the left */
        screen_read();
        {
            int32_t r[4], a, b;
            c156_rect(cell_n, cell_at[1], r);
            c156_run(r, r[0] + 7, &a, &b);
            ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
            song.g[G_RSIZE] = 127;
            screen_read();
            c156_run(r, r[0] + 7, &a, &b);
            ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        }
        c156_state(&DL);
        for (i = 0; i < 5u; i++) {                       /* DELAY TIME: 17 note values in the knob's order (by length) */
            song.g[G_DTIME] = DIV_V[i];
            screen_read();
            ok_seg &= c156_seg(1, (uint32_t)DIV_R[i], 17, "DELAY TIME");
        }
        for (i = 0; i < 4u; i++) {                       /* DUCK SOURCE: 4 options, in the wide cell (1 card with OFF, 3 with the others) */
            c156_case_t d = {"DUCK 1/2", -1, -1, SRC_V[i], -1, -1, 0, 0};
            c156_state(&d);
            ok_seg &= c156_seg(0, i, 4, "DUCK SOURCE");
            if (i == 1u)                                 /* .. and PUMP's RATE (DKRATE, N_DIV): 1/4 = the 8th of 17 */
                ok_seg &= c156_seg(1, 7, 17, "DUCK RATE");
        }
        for (i = 0; i < 4u; i++) {                       /* VOICE MODE: 4 options; the cell is wide (POLY: 2 cards) or narrow (UNISON: 4 cards) */
            c156_case_t d = VO;
            d.voice = (int8_t)i;
            c156_state(&d);
            ok_seg &= c156_seg(0, i, 4, "VOICE MODE");
            if (i == V_MONO)                             /* PRIORITY: LAST LOW HIGH */
                for (c = 0; c < 3u; c++) {
                    TSEL->p[P_PRIO] = (int16_t)c;
                    screen_read();
                    ok_seg &= c156_seg(1, c, 3, "PRIORITY");
                }
        }
        c156_state(&V2);                                 /* switches: the left half or the right half */
        for (i = 0; i < 2u; i++) {
            TSEL->p[P_GLMODE] = (int16_t)i;
            screen_read();
            ok_sw &= c156_seg(0, i, 2, "GLIDE MODE");
        }
        c156_state(&SH);
        for (i = 0; i < 2u; i++) {
            song.g[G_SHPITCH] = (int16_t)i;
            screen_read();
            ok_sw &= c156_seg(0, i, 2, "SHIMMER PITCH");
        }
        c156_state(&D2);
        for (i = 0; i < 2u; i++) {
            TSEL->p[P_DKCRV] = (int16_t)i;
            screen_read();
            ok_sw &= c156_seg(0, i, 2, "DUCK CURVE");
        }
    }
    bad += check("item 156: a CHOICE's segment bar: 1/N of the track at the option's place in the knob's order (REVERB TYPE 6, DELAY TIME and DUCK RATE 17 by length, DUCK SOURCE 4 as shown, VOICE MODE 4, PRIORITY 3; wide and narrow cells)", ok_seg);
    bad += check("item 156:   .. a switch (GLIDE MODE, SHIMMER PITCH, DUCK CURVE): the left or the right half", ok_sw);
    bad += check("item 156:   .. a value (REVERB SIZE) keeps its bar from the left", ok_val);
    /* a card that shows or hides moves the cells: the screen equals a hard redraw (nothing stale), turning the knob as the owner does */
    {
        c156_case_t d = {"DUCK 1/2", -1, -1, 0, -1, -1, 0, 3}, v = {"VOICE 1/2", -1, V_POLY, -1, -1, -1, 0, 2};
        c156_state(&d);
        turn(EN_K1, -1);                                 /* PUMP -> OFF: 3 cells -> 1 */
        ok_redraw &= TSEL->p[P_DKSRC] == 3 && cell_n == 1u && forced_equals_now("DUCK 1/2 PUMP -> OFF");
        turn(EN_K1, 1);                                  /* OFF -> PUMP: 1 -> 3 */
        ok_redraw &= TSEL->p[P_DKSRC] == 0 && cell_n == 3u && forced_equals_now("DUCK 1/2 OFF -> PUMP");
        c156_state(&v);
        turn(EN_K1, 3);                                  /* POLY -> UNISON: 2 -> 4 */
        ok_redraw &= TSEL->p[P_VOICE] == V_UNISON && cell_n == 4u && forced_equals_now("VOICE 1/2 POLY -> UNISON");
        turn(EN_K1, -2);                                 /* -> MONO: 3 */
        ok_redraw &= TSEL->p[P_VOICE] == V_MONO && cell_n == 3u && forced_equals_now("VOICE 1/2 UNISON -> MONO");
    }
    bad += check("item 156:   .. a card showing or hiding (DUCK SOURCE, VOICE MODE turned) moves the cells: the screen equals a hard redraw, nothing stale", ok_redraw);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT;
    return bad;
}

/* ---------------------------------------------------------------- item 162 (owner, test10: "it doesn't show anything"): TEMPO is a CELL page --- */
/* The TEMPO page's picture was the calm curve (graph_calm), the same at every tempo, swing, clock and tap: it is gone, the cards that show are cells as item 156's pages. INT / AUTO on the
 * internal clock: 4 cells (CLOCK, TEMPO, TAP, SWING); USB / TRS: 2 (CLOCK, SWING: the tempo and the tap are the external clock's). CLOCK is a CHOICE (its segment in the knob's order
 * AUTO, INTERNAL, USB, TRS MIDI), TEMPO and SWING values (bar from the left), TAP keeps its own card (no bar; TAP, 1, then the tapped tempo in BPM). The rectangles: c156_rect (the design) */
static int c162_layout(uint32_t n, const char *nm)       /* cell count, every cell where the design puts it, label / value rows, texts inside, nothing drawn outside */
{
    int32_t rr[4][4], y, x, nsh = 0;
    uint32_t c, i;
    uint16_t bg = host_screen[120 * 240 + 1];
    int ok = 1;
    if (grid_on != 14u || cell_n != n) {
        printf("    item 162 %s: grid %u, %u cells (expected 14, %u)\n", nm, grid_on, cell_n, n);
        return 0;
    }
    for (c = 0; c < 4u; c++) {
        int32_t g[4];
        uint32_t q, lbl = 0, val = 0;
        if (cell_at[c] == 0xFFu)
            continue;
        ok &= cell_at[c] == (uint32_t)nsh;
        c156_rect(n, cell_at[c], rr[nsh]);
        grid_geo(c, &g[0], &g[1], &g[2], &g[3]);
        if (memcmp(g, rr[nsh], sizeof g)) {
            printf("    item 162 %s K%u: cell %d,%d %dx%d, expected %d,%d %dx%d\n", nm, c + 1, g[0], g[1], g[2], g[3], rr[nsh][0], rr[nsh][1], rr[nsh][2], rr[nsh][3]);
            ok = 0;
        }
        for (q = 0; q < txt_n; q++) {
            if (txt_log[q].x0 >= rr[nsh][0] + 20 && txt_log[q].x0 <= rr[nsh][0] + 26 && txt_log[q].y1 >= rr[nsh][1] + 18 && txt_log[q].y1 <= rr[nsh][1] + 22)
                lbl = 1;
            if (txt_log[q].x0 >= rr[nsh][0] + 4 && txt_log[q].x0 <= rr[nsh][0] + 11 && txt_log[q].y1 >= rr[nsh][1] + 56 && txt_log[q].y1 <= rr[nsh][1] + 62)
                val = 1;
        }
        if (!lbl || !val) {
            printf("    item 162 %s K%u: label %u value %u on their rows\n", nm, c + 1, lbl, val);
            ok = 0;
        }
        nsh++;
    }
    for (i = 0; i < txt_n; i++) {
        int32_t q, in = 0;
        if (txt_log[i].y0 < 27 || txt_log[i].y1 > 215)
            continue;
        for (q = 0; q < nsh; q++)
            in += txt_log[i].x0 >= rr[q][0] && txt_log[i].x1 < rr[q][0] + rr[q][2] && txt_log[i].y0 >= rr[q][1] && txt_log[i].y1 < rr[q][1] + rr[q][3];
        if (in != 1) {
            printf("    item 162 %s: text '%s' not inside one cell\n", nm, txt_log[i].s);
            ok = 0;
        }
    }
    for (y = 27; y <= 215; y++)
        for (x = 0; x < 240; x++) {
            int32_t q, in = 0;
            for (q = 0; q < nsh; q++)
                in |= x >= rr[q][0] && x < rr[q][0] + rr[q][2] && y >= rr[q][1] && y < rr[q][1] + rr[q][3];
            if (!in && host_screen[y * 240 + x] != bg) {
                printf("    item 162 %s: pixel %d,%d outside the cells is drawn (a picture?)\n", nm, x, y);
                return 0;
            }
        }
    return ok;
}
static int c162_text(const char *s)                      /* a body text s drawn (after screen_read) */
{
    uint32_t q;
    for (q = 0; q < txt_n; q++)
        if (txt_log[q].y0 >= 27 && txt_log[q].y1 <= 215 && str_eq(txt_log[q].s, s))
            return 1;
    return 0;
}
static int test_item162_tempo(void)
{
    static const int8_t CLK_V[4] = {CLK_AUTO, 0, 1, 2};  /* the knob's order: AUTO, INTERNAL, USB, TRS MIDI (params.c CLK_ORDER) */
    static const c156_case_t TP = {"TEMPO", -1, -1, -1, -1, -1, 0, 0};
    int bad = 0, ok_lay = 1, ok_seg = 1, ok_val = 1, ok_tap = 1, ok_redraw = 1, ok_still = 1;
    uint32_t i, duel;
    char nm[48];
    for (duel = 0; duel < 2u; duel++)
        for (i = 0; i < 4u; i++) {
            c156_case_t s = TP;
            s.duel = (int8_t)duel;
            c156_state(&s);
            song.g[G_CLOCK] = CLK_V[i];
            frames(64);
            screen_read();
            snprintf(nm, sizeof nm, "TEMPO CLK %d%s", CLK_V[i], duel ? " DUEL" : "");
            ok_lay &= c162_layout(i < 2u ? 4u : 2u, nm);
            ok_lay &= str_eq(cur_page()->title, "TEMPO") && c162_text("CLOCK") && c162_text("SWING") && (i < 2u) == c162_text("TAP") && (i < 2u) == c162_text("BPM");
            ok_seg &= c156_seg(0, i, 4, nm);             /* CLOCK: the segment at its place in the knob's order */
        }
    bad += check("item 162: TEMPO is a CELL page (template 8): 4 cells (CLOCK, TEMPO, TAP, SWING) on the internal clock (AUTO, INTERNAL), 2 (CLOCK, SWING) on USB / TRS MIDI; STEREO and DUEL; each cell where the design puts it, texts inside, nothing else drawn (no calm curve)", ok_lay);
    bad += check("item 162:   .. CLOCK is a CHOICE: its segment 1/4 of the track at AUTO, INTERNAL, USB, TRS MIDI in the knob's order", ok_seg);
    {   /* TEMPO and SWING: value bars from the left (min: a stub, max: the whole track); TAP: no bar at all */
        int32_t r[4], a, b, x;
        uint16_t bg;
        c156_state(&TP);
        song.g[G_CLOCK] = 0;
        song.g[G_BPM] = GP[G_BPM].min; song.g[G_SWING] = GP[G_SWING].min;   /* (1.1: SWING 50..75) */
        frames(64);
        screen_read();
        c156_rect(cell_n, cell_at[1], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
        c156_rect(cell_n, cell_at[3], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b - a >= 3 && b - a <= 5;
        song.g[G_BPM] = GP[G_BPM].max; song.g[G_SWING] = GP[G_SWING].max;
        screen_read();
        c156_rect(cell_n, cell_at[1], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        c156_rect(cell_n, cell_at[3], r);
        c156_run(r, r[0] + 7, &a, &b);
        ok_val &= a == r[0] + 6 && b >= r[0] + r[2] - 7;
        bg = host_screen[120 * 240 + 1];
        c156_rect(cell_n, cell_at[2], r);                /* TAP: its bar rows are background */
        for (x = r[0]; x < r[0] + r[2]; x++)
            ok_tap &= host_screen[(r[1] + 75) * 240 + x] == bg && host_screen[(r[1] + 76) * 240 + x] == bg && host_screen[(r[1] + 77) * 240 + x] == bg;
        ok_tap &= c162_text("TAP") && c162_layout(4u, "TEMPO TAP before a tap");
        song.g[G_BPM] = 120;
        frames(64);
        turn(EN_K3, 1);                                  /* one tap: "1" */
        screen_read();
        ok_tap &= c162_text("1") && c162_layout(4u, "TEMPO one tap");
        frames(400);
        turn(EN_K3, 1);                                  /* the second: the tempo of the taps, BPM */
        screen_read();
        {
            char want[8];
            snprintf(want, sizeof want, "%d", song.g[G_BPM]);
            ok_tap &= song.g[G_BPM] != 120 && c162_text(want) && c162_layout(4u, "TEMPO two taps");
        }
        for (x = r[0]; x < r[0] + r[2]; x++)
            ok_tap &= host_screen[(r[1] + 75) * 240 + x] == bg && host_screen[(r[1] + 76) * 240 + x] == bg && host_screen[(r[1] + 77) * 240 + x] == bg;
    }
    bad += check("item 162:   .. TEMPO and SWING are values: their bar from the left (a stub at the minimum, the whole track at the maximum)", ok_val);
    bad += check("item 162:   .. TAP keeps its own card (no bar): TAP, then 1 after a tap, then the tapped tempo", ok_tap);
    {   /* K1 turned INTERNAL -> USB -> back: the cells move 4 -> 2 -> 4, the page drawn whole (the screen equals a hard redraw) */
        c156_state(&TP);
        song.g[G_CLOCK] = 0;
        frames(64);
        turn(EN_K1, 1);
        ok_redraw &= song.g[G_CLOCK] == 1 && cell_n == 2u && forced_equals_now("TEMPO INTERNAL -> USB");
        turn(EN_K1, -1);
        ok_redraw &= song.g[G_CLOCK] == 0 && cell_n == 4u && forced_equals_now("TEMPO USB -> INTERNAL");
    }
    bad += check("item 162:   .. CLOCK turned INTERNAL -> USB -> INTERNAL: the cells move (4 -> 2 -> 4) and the screen equals a hard redraw, nothing stale", ok_redraw);
    {   /* nothing moves by itself: the body is the same 2 s later (the curve was redrawn every second frame) */
        uint32_t h0;
        c156_state(&TP);
        h0 = screen_hash(27, 216, 0, 240);
        frames(2000);
        ok_still &= h0 == screen_hash(27, 216, 0, 240);
    }
    bad += check("item 162:   .. the body stands still (no picture drawn over time)", ok_still);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT;
    return bad;
}

/* item 162 (owner, test10: "a very brief flicker when the device started"): the splash's end filled the whole panel with the background and drew the page a frame
 * LATER (draw_frame then filled the body again): a whole frame of blank screen between the splash and the page. Now the frame the splash ends in draws the page:
 * right after it the screen equals a hard redraw of the page (nothing blank, nothing of the splash left), by time, by a knob, and the first start's OCT+ to the GUIDE */
static int test_item162_boot(void)
{
    static uint16_t keep[240 * 240];
    int bad = 0, ok = 1;
    uint32_t how, i, d;
    for (how = 0; how < 3u; how++) {
        ui_power_on();
        settings.palette = 0; palette_set(0);
        if (how < 2u)
            ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
        else
            ui_prefs2 &= (uint8_t)~(PREF_GUIDE_SEEN >> 16);
        for (i = 0; i < 240u * 240u; i++)
            host_screen[i] = 0;                         /* (lcd_init: the panel black) */
        draw_splash();
        splash_begin();
        ui.force = 1;
        frames(600);
        if (how == 1u)
            turn(EN_K1, 1);                             /* a knob ends it */
        else if (how == 2u)
            press(B_OCTUP);                             /* the first start: OCT+ to the GUIDE */
        for (i = 0; i < 100u && splash_on && fm1_ms + 16u - splash_t0 < SPLASH_MS; i++)
            frame();                                    /* (by time: up to the frame that ends it; the splash's own steps are no flash) */
        host_fl_begin();
        for (i = 0; i < 100u && splash_on; i++)
            frame();
        {   /* the header and the footer land straight on the splash: no pixel of theirs passes through the background (the whole-screen fill did that) */
            uint32_t fh = host_fl_end(0, H_HEAD), ff = host_fl_end(Y_FOOT + 15, 240);   /* (the rows draw_frame does not fill: the body's fill ends at Y_FOOT + 15) */
            if (fh || ff)
                printf("    item 162 splash end (%s): header %u, footer %u pixels flashed\n", how == 0u ? "by time" : how == 1u ? "a knob" : "OCT+, GUIDE", fh, ff);
            ok &= fh == 0u && ff == 0u;
        }
        memcpy(keep, host_screen, sizeof keep);         /* the screen the frame that ended the splash left */
        for (i = 0; i < 240u * 240u; i++)
            host_screen[i] = 0x5A5A;                    /* a marked screen: the hard redraw must cover it all */
        ui_prefs |= PREF_ANIM_OFF;                       /* (b10 wave flow: the page after the splash is the wave page, which moves on every picture step; ANIM OFF holds the step, so the
                                                          * redraw shows the same moment: as item 152's MORPH check) */
        ui.force = 1;
        frame();
        ui_prefs &= ~PREF_ANIM_OFF;
        for (i = d = 0; i < 240u * 240u; i++)
            d += keep[i] != host_screen[i];
        if (d)
            printf("    item 162 splash end (%s): %u pixels differ from the page drawn whole (blank or splash left)\n", how == 0u ? "by time" : how == 1u ? "a knob" : "OCT+, GUIDE", d);
        ok &= d == 0u && !splash_on && (how < 2u || ui.guide);
    }
    ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
    ui.guide = 0;
    bad += check("item 162: the splash's end draws the page (or the first start's GUIDE) in the same frame: no blank frame between, the header and footer straight over the splash, nothing of it left (by time, by a knob, OCT+)", ok);
    return bad;
}

/* ---------------------------------------------------------------- item 158 S2 (owner): a CELL's text keeps the large face's weight (Bold: N, L, then T); no ink cut at a cell's edge --- */
static uint32_t c158_n, c158_t, c158_bad_in, c158_bad_face;
static char c158_tl[16][40];                            /* the values that fell to T (distinct) */
static uint32_t c158_tn;
static void c158_check(const char *nm)
{
    int32_t r[4][4], y, x;
    uint32_t c, q, i, nsh = 0;
    uint16_t bg = host_screen[120 * 240 + 1];
    c158_n++;
    for (c = 0; c < 4u; c++)
        if (cell_at[c] != 0xFFu)
            c156_rect(cell_n, cell_at[c], r[nsh++]);
    for (q = 0; q < nsh; q++) {                         /* the cell's outermost ring: background (1 px margin, nothing reaching the edge) */
        int ok = 1;
        for (x = r[q][0]; x < r[q][0] + r[q][2]; x++)
            ok &= host_screen[r[q][1] * 240 + x] == bg && host_screen[(r[q][1] + r[q][3] - 1) * 240 + x] == bg;
        for (y = r[q][1]; y < r[q][1] + r[q][3]; y++)
            ok &= host_screen[y * 240 + r[q][0]] == bg && host_screen[y * 240 + r[q][0] + r[q][2] - 1] == bg;
        if (!ok) {
            if (c158_bad_in < 12u)
                printf("    item 158 S2 %s: ink on the edge ring of cell %d,%d %dx%d\n", nm, r[q][0], r[q][1], r[q][2], r[q][3]);
            c158_bad_in++;
        }
    }
    for (i = 0; i < txt_n; i++) {
        uint32_t in = 0;
        if (txt_log[i].y0 < 27 || txt_log[i].y1 > 216)
            continue;
        for (q = 0; q < nsh; q++) {
            if (txt_log[i].x0 >= r[q][0] + 1 && txt_log[i].x1 <= r[q][0] + r[q][2] - 1 && txt_log[i].y0 >= r[q][1] + 1 && txt_log[i].y1 <= r[q][1] + r[q][3] - 1)
                in = 1;
            if (txt_log[i].x0 >= r[q][0] + 4 && txt_log[i].x0 <= r[q][0] + 11 && txt_log[i].y1 >= r[q][1] + 50 && txt_log[i].y1 <= r[q][1] + 62) {   /* the value row */
                const void *f = txt_log[i].f;
                if (f != (const void *)&AF_N && f != (const void *)&AF_L && f != (const void *)&AF_T) {
                    if (c158_bad_face < 12u)
                        printf("    item 158 S2 %s: the value '%s' in a face that is not Bold (N / L / T)\n", nm, txt_log[i].s);
                    c158_bad_face++;
                }
                if (f == (const void *)&AF_T) {
                    uint32_t k;
                    c158_t++;
                    for (k = 0; k < c158_tn && strcmp(c158_tl[k], txt_log[i].s); k++)
                        ;
                    if (k == c158_tn && c158_tn < 16u)
                        str_cpy(c158_tl[c158_tn++], txt_log[i].s, sizeof c158_tl[0]);
                }
            }
        }
        if (!in) {
            if (c158_bad_in < 12u)
                printf("    item 158 S2 %s: '%s' %d,%d .. %d,%d not inside a cell with 1 px to spare\n", nm, txt_log[i].s, txt_log[i].x0, txt_log[i].y0, txt_log[i].x1, txt_log[i].y1);
            c158_bad_in++;
        }
    }
}
/* every value of the card in slot s (its range; a list: every option), the screen checked at each */
static void c158_sweep(const page_t *pg, uint32_t s, const char *nm)
{
    int16_t *vp, was;
    const param_desc_t *d = page_desc(pg, s, &vp);
    int32_t v;
    char n2[96];
    if (!d || !vp)
        return;
    was = *vp;
    for (v = d->min; v <= d->max; v++) {
        *vp = (int16_t)v;
        screen_read();
        if (grid_on != 14u)
            break;
        snprintf(n2, sizeof n2, "%s, %s = %d", nm, d->label ? d->label : "?", v);
        c158_check(n2);
    }
    *vp = was;
}
static int test_item158_cells(void)
{
    static const char *const PG[] = {CHORUS_PAGE_TITLE, "DELAY 1/2", "DELAY 2/2", "REVERB", "SHIMMER", "DUCK 1/2", "DUCK 2/2", "VOICE 1/2", "VOICE 2/2", "EDIT 1", "EDIT 2", "TEMPO"};   /* (item 162: + TEMPO) */
    int bad = 0;
    uint32_t k, e, duel, pages = 0;
    c158_n = c158_t = c158_bad_in = c158_bad_face = c158_tn = 0;
    for (duel = 0; duel < 2u; duel++)
        for (k = 0; k < sizeof PG / sizeof PG[0]; k++)
            for (e = 0; e < (k == 9u || k == 10u ? (uint32_t)NENGINES : 1u); e++) {
                c156_case_t st = {PG[k], k == 9u || k == 10u ? (int8_t)e : -1, -1, -1, -1, k == 4u ? 3 : -1, (int8_t)duel, 0};
                const page_t *pg;
                uint8_t vis[4];
                uint32_t n, a, b, ns;
                char nm[64];
                c156_state(&st);
                pg = cur_page();
                if (grid_on != 14u || !str_eq(pg->title, PG[k]))
                    continue;
                pages++;
                snprintf(nm, sizeof nm, "%s%s eng %u", PG[k], duel ? " DUEL" : "", e);
                c158_check(nm);
                n = page_cards(pg, vis);
                for (a = 0; a < n; a++) {                /* a list of a few options (MODE, SOURCE, TYPE ..): each option a state, every other card swept in it */
                    int16_t *vp, was;
                    const param_desc_t *d = page_desc(pg, vis[a], &vp);
                    int32_t v;
                    if (!d || !vp || d->fmt != F_ENUM || d->max - d->min > 16)
                        continue;
                    was = *vp;
                    for (v = d->min; v <= d->max; v++) {
                        uint8_t v2[4];
                        *vp = (int16_t)v;
                        screen_read();
                        ns = page_cards(pg, v2);
                        for (b = 0; b < ns; b++)
                            if (v2[b] != vis[a])
                                c158_sweep(pg, v2[b], nm);
                    }
                    *vp = was;
                }
                for (a = 0; a < n; a++)                  /* and every card alone in the page's first state */
                    c158_sweep(pg, vis[a], nm);
            }
    printf("    item 158 S2 (info): %u page states, %u screens checked; %u values fell from L to T:", pages, c158_n, c158_t);
    for (k = 0; k < c158_tn; k++)
        printf(" '%s'", c158_tl[k]);
    printf("\n");
    bad += check("item 158 S2: CELL pages, every value of every card in every option of the page's lists (both parts' modes, every engine): every text inside its cell with 1 px to spare, no ink on a cell's edge (item 158)", !c158_bad_in && c158_n > 1000u);
    bad += check("item 158 S2:   .. every value in a Bold face (L, tightened up to 2 px a letter, else T: the large face's weight, smaller), never M or S (b11 text sizes: none needs T now)", !c158_bad_face && c158_n > 0u);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT;
    return bad;
}

/* ---------------------------------------------------------------- item 164 (owner): a value too wide for its card keeps the Bold weight (T, 15 px), never Medium; WHEEL's ENGINE page is the bars alone --- */
static uint32_t c164_at;                                 /* (the capture's index of the last text c164_find found) */
static int c164_find(const char *str, const void **f)    /* a value text in the capture: its face */
{
    uint32_t i;
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= 27 && txt_log[i].y1 <= 216 && !strcmp(txt_log[i].s, str)) { *f = txt_log[i].f; c164_at = i; return 1; }
    return 0;
}
static int test_item164(void)
{
    static const char *const WANT[] = {"TRIANGLE", "3 BARS", "MELLOW", "STRING", "SQUARE"};   /* (item 165: NOISE's ANALOG is in a cell now, Bold 23 fits them (test_item165 F); ANALOG's TRIANGLE is new) */
    uint32_t e, k, i, n_m = 0, n_t = 0, n_l = 0, n_wide = 0, seen[sizeof WANT / sizeof WANT[0]] = {0};
    int bad = 0, ok_wheel = 1, ok_all = 1;
    char first_bad[48] = "", first_wide[48] = "";
    for (e = 0; e < (uint32_t)NENGINES + 1u; e++) {       /* every engine's ENGINE page, then every other card page once */
        uint32_t np = e < (uint32_t)NENGINES ? 1u : (uint32_t)NPAGES, id;
        for (id = 0; id < np; id++) {
            c156_case_t st = {e < (uint32_t)NENGINES ? "ENGINE" : PAGES[id].title, e < (uint32_t)NENGINES ? (int8_t)e : -1, -1, -1, -1, -1, 0, 0};
            const page_t *pg;
            uint8_t vis[4];
            uint32_t n, a;
            c156_state(&st);
            pg = cur_page();
            if (!grid_on || !str_eq(pg->title, st.title))
                continue;
            n = page_cards(pg, vis);
            for (a = 0; a < n; a++) {
                int16_t *vp, was;
                const param_desc_t *d = page_desc(pg, vis[a], &vp);
                int32_t v;
                if (!d || !vp || d->fmt != F_ENUM || d->max - d->min > 40)
                    continue;
                was = *vp;
                for (v = d->min; v <= d->max; v++) {
                    char vb[PV_LEN];
                    const char *u;
                    const void *f;
                    *vp = (int16_t)v;
                    screen_read();
                    if (!str_eq(cur_page()->title, st.title))
                        break;
                    param_format(d, v, vb, &u);
                    if (!c164_find(vb, &f))
                        continue;
                    if (f == (const void *)&AF_M) {
                        n_m++;
                        ok_all = 0;
                        if (!first_bad[0]) snprintf(first_bad, sizeof first_bad, "%s / %s = '%s'", st.title, d->label ? d->label : "?", vb);
                    }
                    n_t += f == (const void *)&AF_T;
                    if (f == (const void *)&AF_L && txt_log[c164_at].cw > 0) {   /* (b11, QC PR 87: a value kept in L, tightened or not, ends inside its card) */
                        n_l++;
                        if (txt_log[c164_at].rx0 < 0 || txt_log[c164_at].rx1 > txt_log[c164_at].cw) {
                            n_wide++;
                            if (!first_wide[0]) snprintf(first_wide, sizeof first_wide, "%s / %s = '%s'", st.title, d->label ? d->label : "?", vb);
                        }
                    }
                    if (f == (const void *)&AF_T || f == (const void *)&AF_L)   /* (b11 text sizes: a long value tightens its letters in L before it would take T) */
                        for (i = 0; i < sizeof WANT / sizeof WANT[0]; i++)
                            if (!strcmp(vb, WANT[i])) seen[i]++;
                }
                *vp = was;
            }
        }
    }
    printf("    item 164 (info): %u values in Medium 15 (must be 0; first: %s), %u in Bold 15; named values seen in Bold (23 tightened, or 15):", n_m, first_bad[0] ? first_bad : "-", n_t);
    for (i = 0; i < sizeof WANT / sizeof WANT[0]; i++)
        printf(" %s%s", WANT[i], seen[i] ? "" : "(NOT SEEN)");
    printf("\n");
    printf("    item 164 (info): %u values in Bold 23 with a canvas, %u of them past its edge (first: %s)\n", n_l, n_wide, first_wide[0] ? first_wide : "-");
    bad += check("item 164:   .. a value kept in Bold 23 (tightened or not) ends inside its card", n_l > 0u && n_wide == 0u);
    bad += check("item 164: no value on any card page (every ENGINE page of every engine, every other card page; every option of every list) is drawn in Medium 15: too wide for Bold 23 it tightens its letters (b11), else takes Bold 15 (T), same weight (rule C2)", ok_all);
    {
        int all = 1;
        for (i = 0; i < sizeof WANT / sizeof WANT[0]; i++) all &= seen[i] != 0u;
        bad += check("item 164:   .. and the named values (TRIANGLE, 3 BARS, MELLOW, STRING, SQUARE) (item 165: NOISE's are cells now) are seen in Bold (b11: 23 tightened)", all);
    }
    {   /* two pages that show only in a state (ui_render's scenes 'chord' and 'lfo2'): the same rule */
        const void *f1 = 0, *f2 = 0;
        int ok2;
        c156_state(&(c156_case_t){"ENGINE", -1, -1, -1, -1, -1, 0, 0});
        TSEL->p[P_CHRD] = CH_DIA7;
        go_title("CHORD");
        frames(64);
        screen_read();
        ok2 = c164_find("DIATONIC 7TH", &f1) && (f1 == (const void *)&AF_T || f1 == (const void *)&AF_S);   /* (1.1: the CHORD page names its TYPE on a row beside the label, in S) */
        TSEL->p[P_LSYNC] = 6; TSEL->p[P_LTRIG] = 1; TSEL->p[P_LPOL] = 1;
        go_title("LFO 1 TRIG");
        frames(64);
        screen_read();
        ok2 &= c164_find("FREE RUNNING", &f2) && f2 == (const void *)&AF_T;
        printf("    item 164 (info): CHORD 'DIATONIC 7TH' face %s, LFO 1 TRIG 'FREE RUNNING' face %s\n", f1 == (const void *)&AF_T ? "T" : f1 == (const void *)&AF_M ? "M" : "other", f2 == (const void *)&AF_T ? "T" : f2 == (const void *)&AF_M ? "M" : "other");
        bad += check("item 164:   .. CHORD's TYPE 'DIATONIC 7TH' and LFO 1 TRIG's TRIGGER 'FREE RUNNING' (pages that show only in a state) are Bold 15, not Medium", ok2);
    }
    {   /* WHEEL's ENGINE page: the nine bars alone (as EDIT 1 and the 1.0 unit), their footages 25 px apart over the whole width, the gaps between the bars empty (the summed wave is gone) */
        static const char *const FT[9] = {"16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"};
        uint32_t w, bx = 0, found = 0;
        int32_t cx[9], ty0 = 0, ty1 = 0, gapink = 0, x, y;
        uint16_t bg;
        c156_case_t st = {"ENGINE", -1, -1, -1, -1, -1, 0, 0};
        for (w = 0; w < (uint32_t)NENGINES; w++)
            if (ENGINES[w] == &ENG_WHEEL) bx = w;
        st.eng = (int8_t)bx;
        c156_state(&st);
        for (k = 0; k < 9u; k++)
            for (i = 0; i < txt_n; i++)
                if (txt_log[i].y0 >= 100 && txt_log[i].y1 <= 140 && !strcmp(txt_log[i].s, FT[k]) && (k == 0 || txt_log[i].x0 > cx[k - 1] - 4) && txt_log[i].y1 - txt_log[i].y0 < 14) {
                    cx[k] = (txt_log[i].x0 + txt_log[i].x1) / 2; ty0 = txt_log[i].y0; ty1 = txt_log[i].y1; found++;
                    break;
                }
        ok_wheel = found == 9u;
        for (k = 1; ok_wheel && k < 9u; k++)
            ok_wheel &= cx[k] - cx[k - 1] >= 24 && cx[k] - cx[k - 1] <= 26;     /* 25 px apart (the wave's 17 px bars are gone) */
        if (ok_wheel) {
            bg = host_screen[(ty0 - 2) * 240 + (cx[0] + cx[1]) / 2];
            for (k = 1; k < 9u; k++) {
                x = (cx[k - 1] + cx[k]) / 2;
                for (y = ty0 - 56; y < ty0 - 3; y++)
                    if (host_screen[y * 240 + x] != bg) gapink++;
            }
            ok_wheel &= gapink == 0;
            for (x = cx[8] + 14; x < 238; x++)                              /* right of the last bar: nothing */
                for (y = ty0 - 56; y < ty0 - 3; y++)
                    ok_wheel &= host_screen[y * 240 + x] == bg;
        }
        (void)ty1;
        printf("    item 164 (info): WHEEL ENGINE page: %u footages found, spacing %d, ink in the gaps %d\n", found, found == 9u ? cx[8] - cx[0] : 0, gapink);
        bad += check("item 164: WHEEL's ENGINE page draws the nine bars alone, 25 px apart over the whole width; the gaps and the room right of the bars are empty (no summed wave)", ok_wheel);
    }
    return bad;
}

/* ---------------------------------------------------------------- item 158 (coordinator): the matrix rows show the amounts as the fader sounds them after ROLL A at fader A (item 152 E: at B) --- */
/* (this checked the OLD row list, graph_mod, drawn directly: no screen reached it, and it is gone (ui-compact). The MATRIX page's rows are graph_mod_new, template 4: the screen is read whole) */
static int i158_modrow0(char *amt, size_t n)            /* the screen read; the amount of row 1 (graph_mod_new: rows MX_Y0 .. + MX_H, right aligned at x 232, its unit apart) -> amt */
{
    uint32_t k;
    screen_read();
    for (k = 0; k < txt_n; k++)
        if (txt_log[k].x0 >= 150 && txt_log[k].x1 <= 232 && txt_log[k].y0 >= MX_Y0 + 8 && txt_log[k].y1 <= MX_Y0 + MX_H && strcmp(txt_log[k].s, "%")) {
            str_cpy(amt, txt_log[k].s, n);
            return 1;
        }
    return 0;
}
static int test_item158_modlist(void)
{
    char before[16], after[16], want[16], orig[16];
    const char *u;
    int ok;
    uint32_t s0, sg;
    ui_power_on();
    TSEL->p[P_M1SRC] = MS_LFO; TSEL->p[P_M1DST] = MD_CUT; TSEL->p[P_M1AMT] = 20;
    go_title("MATRIX 1-4");
    ok = i158_modrow0(before, sizeof before);
    sg = graph_signature();
    morph_act(MQ_AMOUNT, morph_mask(song.sel), 60u, song.sel);
    morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
    TIDE_CLASSIC_ROLL(1);
    for (s0 = 0; s0 < 24u && morph_view(song.sel, MSLOT_ID(0) + 2u) == TSEL->p[P_M1AMT]; s0++) {   /* ROLL A, the fader at A (a roll may keep slot 1's amount: roll again) */
        morph_act(MQ_ROLL, morph_mask(song.sel), 0u, song.sel);
        frames(64);
    }
    TIDE_CLASSIC_ROLL(0);
    frames(160);
    ok &= i158_modrow0(after, sizeof after);
    param_format(&TP[P_M1AMT], morph_view(song.sel, MSLOT_ID(0) + 2u), want, &u);
    param_format(&TP[P_M1AMT], TSEL->p[P_M1AMT], orig, &u);
    ok &= strcmp(want, orig) && !strcmp(after, want) && strcmp(after, before) && graph_signature() != sg;   /* (and the redraw signature follows it: graph_signature, GR_MOD) */
    printf("    item 158 (info): the matrix row 1: '%s' before, '%s' after ROLL A at fader A (sounding '%s', stored '%s')\n", before, after, want, orig);
    return check("item 158: the MATRIX rows (graph_mod_new) show the amount as the fader sounds it after ROLL A at fader A, not the stored Original; its redraw signature changes", ok);
}

/* ---------------------------------------------------------------- item 158 S3 (owner): no empty pages: a page with no card to show is not in the page order --- */
static int i158_title_is(const char *want)              /* the header's title text (after screen_read) */
{
    uint32_t k;
    for (k = 0; k < txt_n; k++)
        if (txt_log[k].y0 < H_HEAD && !strcmp(txt_log[k].s, want))
            return 1;
    return 0;
}
static uint32_t i158_page(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    return i;
}
static int i158_count_ok(void)                         /* the footer's count (page_parts) = the visible pages of the family, the page's place among them */
{
    char nm[28], ct[8], want[8];
    uint32_t i, n = 0, k = 0;
    (void)page_parts(nm, ct);
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == cur_page()->fam && page_visible(i)) {
            n++;
            if (i == ui.page) k = n;
        }
    want[0] = 0;
    if (n > 1u) { fmt_int(want, (int32_t)k); str_cpy(want + str_len(want), "/", 4); fmt_int(want + str_len(want), (int32_t)n); }
    return k && !strcmp(ct, want);
}
static int test_item158_pages(void)
{
    int bad = 0, ok_off = 1, ok_on = 1, ok_ducked = 1, ok_fall = 1, ok_jump = 1, ok_all = 1, ok_edit = 1;
    uint32_t d1 = i158_page("DUCK 1/2"), d2 = i158_page("DUCK 2/2"), sf = i158_page("FX"), i, f, a, b, sel, step;   /* (1.1: DUCK is the family's last page: the next is FX) */
    /* SOURCE OFF: DUCK 2/2 is out of the order; DUCK 1/2 is the family's only DUCK page, titled without a number; the steps skip 2/2 both ways */
    ui_power_on();
    TSEL->p[P_DKSRC] = 3;
    go_title("DUCK 1/2");
    frames(64);
    screen_read();
    ok_off &= page_visible(d1) && !page_visible(d2) && cell_n == 1u && i158_title_is("DUCK") && !i158_title_is("DUCK 1/2") && i158_count_ok();
    page_select(1);
    ok_off &= ui.page == sf;
    page_select(-1);
    ok_off &= ui.page == d1;
    open_family(FAM_FX);                               /* (the FX button again: the next page) */
    ok_off &= ui.page == sf;
    bad += check("item 158 S3: DUCK, SOURCE OFF: DUCK 2/2 is not in the page order (SELECT, the FX button skip it), DUCK 1/2 its one cell, titled 'DUCK', the footer's count without it", ok_off);
    /* a source on: two pages */
    TSEL->p[P_DKSRC] = 0;
    go_title("DUCK 1/2");
    frames(64);
    screen_read();
    ok_on &= page_visible(d2) && i158_title_is("DUCK 1/2") && i158_count_ok();
    page_select(1);
    screen_read();
    ok_on &= ui.page == d2 && i158_title_is("DUCK 2/2") && i158_count_ok();
    bad += check("item 158 S3:   .. SOURCE TEMPO PUMP: DUCK 1/2 and DUCK 2/2, titled so, the count with both", ok_on);
    /* the part the other part ducks (part 1 SOURCE OTHER PART, part 2 selected): neither DUCK page; the FX family's round never lands on one */
    ui_power_on();
    trk[0].p[P_DKSRC] = 1;
    song.sel = 1;
    go_title("FX");
    frames(64);
    ok_ducked &= !page_visible(d1) && !page_visible(d2);
    for (step = 0; step < 24u; step++) {
        page_select(step < 12u ? 1 : -1);
        ok_ducked &= ui.page != d1 && ui.page != d2 && page_visible(ui.page) && PAGES[ui.page].fam == FAM_FX;
        screen_read();
        ok_ducked &= i158_count_ok();
    }
    song.sel = 0;                                      /* (part 1, the one that ducks, keeps its pages) */
    ok_ducked &= page_visible(d1) && page_visible(d2);
    bad += check("item 158 S3:   .. the ducked part (the other part's SOURCE OTHER PART): no DUCK page in its order; SELECT round the FX family never lands on one; the ducking part keeps both", ok_ducked);
    /* the state changes under the page (MIDI, the editor, a multi, the other part): the page shown is a visible one at the next frame */
    ui_power_on();
    trk[0].p[P_DKSRC] = 0;
    go_title("DUCK 2/2");
    frames(64);
    trk[0].p[P_DKSRC] = 3;                             /* (as a CC or the editor writes it) */
    frames(32);
    ok_fall &= page_visible(ui.page) && ui.page != d2;
    ui_power_on();
    song.sel = 1;
    go_title("DUCK 1/2");
    frames(64);
    trk[0].p[P_DKSRC] = 1;                             /* part 1 starts ducking part 2 while part 2's DUCK 1/2 is open */
    frames(32);
    ok_fall &= page_visible(ui.page) && ui.page != d1 && ui.page != d2;
    ui_power_on();
    trk[0].p[P_DKSRC] = 1;
    go_title("DUCK 1/2");                              /* part 1's (visible); then part 2 is selected: its DUCK pages are not there */
    frames(64);
    song.sel = 1;
    frames(32);
    ok_fall &= page_visible(ui.page) && ui.page != d1 && ui.page != d2;
    bad += check("item 158 S3:   .. a SOURCE changed under the open page (CC / editor / multi), or the selected part changed: the next frame shows a page in the order, never the hidden one", ok_fall);
    /* the jumps: every family button from every other family, PERFORM's way back, the guide's NOW (GLO > MIDI), SEND FX's knobs, DUCK MIDI's SETUP link, a module's notice: a visible page */
    for (a = 0; a < 3u; a++)
        for (sel = 0; sel < 2u; sel++) {
            static const int16_t S0[3] = {3, 1, 0};
            ui_power_on();
            trk[0].p[P_DKSRC] = S0[a];
            song.sel = (uint8_t)sel;
            for (f = FAM_HOME + 1u; f < FAM_COUNT; f++) {
                for (b = 0; b < FAM_COUNT; b++)
                    ui.fam_last[b] = (uint8_t)(b == FAM_FX ? (sel ? d1 : d2) : ui.fam_last[b]);   /* (FX remembers a DUCK page that may be hidden now) */
                go_main();
                open_family(f);
                ok_jump &= page_visible(ui.page);
            }
            ui.perf = 1;
            frames(32);
            ui.perf = 0;
            frames(32);
            ok_jump &= page_visible(ui.page);
            guide_to_midi();
            ok_jump &= page_visible(ui.page);
        }
    bad += check("item 158 S3:   .. every family button (FX remembering a hidden DUCK page), PERFORM's way back, the guide's NOW: a page in the order", ok_jump);
    /* every state: a visible CELL page has at least one card; an empty one is not visible */
    for (a = 0; a < 4u; a++)
        for (b = 0; b < 4u; b++)
            for (sel = 0; sel < 2u; sel++)
                for (f = 0; f < (uint32_t)NENGINES; f++) {
                    ui_power_on();
                    trk[0].p[P_DKSRC] = (int16_t)a;
                    trk[1].p[P_DKSRC] = (int16_t)b;
                    song.sel = (uint8_t)sel;
                    TSEL->eng_req = TSEL->engine = (uint8_t)f;
                    for (i = 0; i < NPAGES; i++) {
                        uint32_t s, n = 0;
                        if (!cells_page(&PAGES[i]) || off_module(&PAGES[i]))
                            continue;
                        for (s = 0; s < 4u; s++)
                            n += !slot_blank(&PAGES[i], s) && !slot_hidden(&PAGES[i], s);
                        if (!n && page_visible(i)) {
                            printf("    item 158 S3: '%s' visible with no card (src %u/%u, part %u, engine %u)\n", PAGES[i].title, a, b, sel + 1u, f);
                            ok_all = 0;
                        }
                    }
                }
    bad += check("item 158 S3:   .. every SOURCE pair x part x engine: no CELL page in the order without a card", ok_all);
    /* a retired engine's slot (a stored SAMPLE sound: NO ENGINE): EDIT 1 has no card: not in the order, the EDIT button opens ENGINE */
    ui_power_on();
    TSEL->eng_req = TSEL->engine = 1;
    ok_edit &= !page_visible(i158_page("EDIT 1"));
    go_main();
    open_family(FAM_EDIT);
    ok_edit &= str_eq(PAGES[ui.page].title, "ENGINE");
    bad += check("item 158 S3:   .. a retired engine's slot: EDIT 1 (no card) out of the order, the EDIT button opens ENGINE", ok_edit);
    /* owner (second decision): INSERT 2/2 with INSERT OFF has no card: out of the order (its picture does not keep it); PART FX OFF shows the module notice there (kept) */
    {
        uint32_t i1 = i158_page("INSERT 1/2"), i2 = i158_page("INSERT 2/2"), it, ok_ins = 1;
        for (it = 0; it < 11u; it++) {
            ui_power_on();
            TSEL->p[P_ITYPE] = (int16_t)it;
            ok_ins &= page_visible(i1) && page_visible(i2) == (it != 0u);
            go_title("INSERT 1/2");
            frames(32);
            screen_read();
            ok_ins &= i158_title_is(it ? "INSERT 1/2" : "INSERT") && i158_count_ok();
            page_select(1);
            ok_ins &= it ? ui.page == i2 : ui.page != i2 && page_visible(ui.page);
        }
        ui_power_on();
        TSEL->p[P_ITYPE] = 0;
        mods_off = MODS_PFX;
        ok_ins &= page_visible(i2);
        mods_off = 0;
        bad += check("item 158 S3:   .. INSERT OFF: INSERT 2/2 out of the order (SELECT skips it), INSERT 1/2 titled 'INSERT'; any insert on: both; PART FX OFF: the notice page stays", ok_ins);
    }
    /* owner: a master page with nothing to adjust: COMPRESSOR (RATIO .. RELEASE) hides every card in DUEL (the stage does not run there): no page in DUEL; STEREO / LAYER keep it (BASS MONO and WIDTH, cards of CHORUS + STEREO, hide there too: its page stays) */
    {
        uint32_t sm = 0, co = 0, m, ok_m = 1;
        static const uint8_t MD[3] = {DM_STEREO, DM_SPLIT, DM_LAYER};
        for (i = 0; i < NPAGES; i++) {
            if (str_eq(PAGES[i].title, CHORUS_PAGE_TITLE)) sm = i;
            if (PAGES[i].graph == GR_COMP) co = i;
        }
        for (m = 0; m < 3u; m++) {
            ui_power_on();
            ui_mode_set = MD[m]; duell_mode_req = MD[m]; duell_mode = MD[m];   /* (the audio path applies a mode change: set as it leaves it) */
            frames(64);
            if (!page_visible(sm) || page_visible(co) != (MD[m] != DM_SPLIT)) {
                printf("    item 158 S3: mode %u (now %u): CHORUS + STEREO %d, COMPRESSOR %d\n", MD[m], duell_mode, page_visible(sm), page_visible(co));
                ok_m = 0;
            }
            go_title("REVERB");
            for (step = 0; step < 30u; step++) {
                page_select(1);
                if (!page_visible(ui.page) || (MD[m] == DM_SPLIT && ui.page == co)) {
                    printf("    item 158 S3: mode %u: GLO round on '%s'\n", MD[m], PAGES[ui.page].title);
                    ok_m = 0;
                }
            }
        }
        ui_power_on();                                 /* on COMPRESSOR, the mode turned to DUEL: the next frame is on another page */
        ui_mode_set = DM_STEREO; duell_mode_req = DM_STEREO; duell_mode = DM_STEREO;
        go_title("COMPRESSOR");
        frames(64);
        ok_m &= ui.page == co;
        ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT; duell_mode = DM_SPLIT;
        frames(160);
        ok_m &= ui.page != co && page_visible(ui.page);
        bad += check("item 158 S3:   .. DUEL: COMPRESSOR (every card hidden: nothing to adjust) out of GLO's order, CHORUS + STEREO stays; STEREO / LAYER keep both; on COMPRESSOR, DUEL moves off it", ok_m);
    }
    {   /* TIDE (the MODE page's cards, now rows of TIDE SETTINGS): K1 is the page's one card (SETTING + the row picked, left), K2 .. K4 turn the picked row's value and draw no card;
         * XFADE and SPLIT say LAYER ONLY outside LAYER, PLAY MODE never does. The K1 card is found by its label SETTING and the name after it on the same line (not the list row's name, lower down) */
        uint32_t k, row, lay, has_set, has_row, has_need, k24, set_k;
        static const char *const NAME[3] = {"PLAY MODE", "XFADE", "SPLIT"};
        ui_power_on();
        settings.palette = 0; palette_set(0);
        for (row = 0; row < 3u; row++)
            for (lay = 0; lay < 2u; lay++) {
                char m[120];
                ui_mode_set = duell_mode_req = duell_mode = lay ? DM_LAYER : DM_SPLIT;
                go_title("TIDE SETTINGS");
                jl_sel = (uint8_t)(JL_MODE + row);
                song.both = (uint8_t)lay;                 /* (LAYER in ALGORITHM's middle; DUEL with one part selected, where SPLIT says 2 PARTS ONLY) */
                frames(64);
                screen_read();
                has_set = has_row = has_need = k24 = 0;
                set_k = txt_n;
                for (k = 0; k < txt_n; k++)
                    if (!strcmp(txt_log[k].s, "SETTING") && txt_log[k].x0 < 78) {
                        has_set = 1;
                        set_k = k;
                    }
                for (k = 0; k < txt_n; k++) {
                    has_row |= has_set && !strcmp(txt_log[k].s, NAME[row]) && txt_log[k].x0 > txt_log[set_k].x1 && abs(txt_log[k].y0 - txt_log[set_k].y0) <= 3;   /* (the card's line: the label, then the name on the same line; the list's row is lower) */
                    has_need |= !strcmp(txt_log[k].s, row == 2u ? "2 PARTS ONLY" : "LAYER ONLY");
                    k24 |= (!strcmp(txt_log[k].s, "SETTING") || !strcmp(txt_log[k].s, "VALUE")) && txt_log[k].x0 >= 82;
                }
                snprintf(m, sizeof m, "TIDE SETTINGS, %s row picked, %s: K1 card SETTING + %s, K2 .. K4 draw no card, '%s' %s", NAME[row], lay ? "LAYER" : "DUEL", NAME[row], row == 2u ? "2 PARTS ONLY" : "LAYER ONLY",
                         row && !lay ? "shown" : "not shown");
                bad += check(m, has_set && has_row && !k24 && has_need == (row && !lay));
            }
    }
    {   /* the drawn colour of the list's values (the b613526 bug: the MODE value drew dim): K1 on the last row, so PLAY MODE and XFADE are unpicked rows; their value text's pixels */
        uint32_t k, lay, row;
        for (lay = 0; lay < 2u; lay++)
            for (row = 0; row < 2u; row++) {
                char m[120], want[12];
                uint32_t ndim = 0, ntheme = 0, found = 0;
                ui_power_on();
                settings.palette = 0; palette_set(0);
                ui_mode_set = duell_mode_req = duell_mode = lay ? DM_LAYER : DM_SPLIT;
                mix_xf = 50;
                go_title("TIDE SETTINGS");
                frames(64);                               /* (the stored part selection read first) */
                song.both = (uint8_t)lay;                 /* (XFADE acts in the middle) */
                jl_sel = JL_SPLIT;
                frames(64);
                snprintf(want, sizeof want, "%s", row ? "%" : lay ? "LAYER" : "DUEL");   /* (XFADE: the text ending in %) */
                screen_read();
                {
                    int32_t ylast = -1;                     /* (1.0.0-b7: AMOUNT's value ends in % too, rows above: XFADE's is the lowest) */
                    for (k = 0; k < txt_n; k++)
                        if (txt_log[k].x0 > 120 && txt_log[k].s[strlen(txt_log[k].s) - 1u] == '%' && txt_log[k].y0 > ylast)
                            ylast = txt_log[k].y0;
                for (k = 0; k < txt_n; k++)
                    if (txt_log[k].x0 > 120 && (row ? txt_log[k].s[strlen(txt_log[k].s) - 1u] == '%' && txt_log[k].y0 == ylast : !strcmp(txt_log[k].s, want))) {
                        int32_t x, y;
                        found = 1;
                        for (y = txt_log[k].y0; y <= txt_log[k].y1; y++)
                            for (x = txt_log[k].x0; x <= txt_log[k].x1; x++) {
                                ndim += host_screen[y * 240 + x] == I157_PX(T_DIM);
                                ntheme += host_screen[y * 240 + x] == I157_PX(T_THEME);
                            }
                    }
                }
                snprintf(m, sizeof m, "TIDE SETTINGS drawn: the %s value (%s) is %s", row ? "XFADE" : "PLAY MODE", lay ? "LAYER" : "DUEL", row && !lay ? "dim" : "in the theme colour");
                bad += check(m, found && (row && !lay ? ndim > 0u && ntheme == 0u : ntheme > 0u && ndim == 0u));
            }
    }
    ui_power_on();
    return bad;
}

/* ---------------------------------------------------------------- item 158 (owner): no label or value on a card touches or crosses the card's edge, on any page, in any state --- */
static int test_item158_edges(void)
{
    static const uint8_t MD[3] = {DM_STEREO, DM_SPLIT, DM_LAYER};
    static char seen[24][96];
    uint32_t i, e, m, v, k, nbad = 0, ns = 0, screens = 0, nopen = 0, open_seen = 0;
    int bad158;
    for (m = 0; m < 3u; m++)
        for (e = 0; e < (uint32_t)NENGINES; e++)
            for (v = 0; v < 8u; v++) {
                ui_power_on();
                settings.palette = 0; palette_set(0);
                ui_mode_set = duell_mode_req = duell_mode = MD[m];
                TSEL->eng_req = TSEL->engine = (uint8_t)e;
                TSEL->p[P_VOICE] = (int16_t)(v & 3u); TSEL->p[P_TWTYPE] = (int16_t)(v & 1u); TSEL->p[P_ITYPE] = (int16_t)(v % 11u);
                TSEL->p[P_DKSRC] = (int16_t)(v & 3u); song.g[G_RTYPE] = (int16_t)(v % 6u); song.g[G_DMODE] = (int16_t)(v & 3u);
                TSEL->p[P_LSYNC] = TSEL->p[P_L2SYNC] = (int16_t)(v >> 2 & 1u); song.cp[1] = (int16_t)(v >> 1 & 1u ? 3 : 0);
                for (i = 0; i < NPAGES; i++) {
                    if (!page_visible(i))
                        continue;
                    ui.page = (uint8_t)i;
                    page_entered();
                    screen_read();
                    screens++;
                    for (k = 0; k < txt_n; k++) {
                        uint32_t q;
                        char b[96];
                        if (txt_log[k].y0 <= 24 || txt_log[k].y1 >= 218 || txt_log[k].cw <= 0 || txt_log[k].cw >= 240)
                            continue;           /* (the cards' canvases: narrower than the screen, under the header, over the footer) */
                        if (txt_log[k].rx0 >= 1 && txt_log[k].rx1 <= txt_log[k].cw - 1)
                            continue;
                        {   /* KNOWN OPEN (coordinator): labels that need more than 1 px a letter of tightening are drawn as before item 158 (cut); the owner decides how to fit them */
                            static const char *const OPEN[] = {"WAVE SHAPING", "OSC 2 INTERVAL", "BRIGHTNESS", "STRUCTURE", "FILTER ENV DEPTH", "INITIALIZE"};
                            uint32_t o, isopen = 0;
                            for (o = 0; o < sizeof OPEN / sizeof OPEN[0]; o++)
                                isopen |= !strcmp(txt_log[k].s, OPEN[o]) && txt_log[k].f == (const void *)&AF_S;
                            if (isopen) {
                                int32_t ib[4];
                                text_run(0, 0, &AF_S, txt_log[k].s, 0, ib);   /* (untightened: its ink as wide as the plain text's) */
                                if (txt_log[k].rx1 - txt_log[k].rx0 != ib[2] - ib[0]) {
                                    printf("    item 158 edges: OPEN label '%s' drawn tightened (ink %d px, plain %d px)\n", txt_log[k].s, txt_log[k].rx1 - txt_log[k].rx0, ib[2] - ib[0]);
                                    nbad++;
                                }
                                nopen |= 1u << 0;
                                for (o = 0; o < sizeof OPEN / sizeof OPEN[0] && strcmp(txt_log[k].s, OPEN[o]); o++)
                                    ;
                                if (!(open_seen >> o & 1u))
                                    printf("    item 158 edges (info, OPEN): %s: '%s' (label %d px) cut by its %d px card, drawn as before item 158\n", PAGES[i].title, txt_log[k].s, text_w(&AF_S, txt_log[k].s), txt_log[k].cw);
                                open_seen |= 1u << o;
                                continue;
                            }
                        }
                        nbad++;
                        snprintf(b, sizeof b, "%s: '%s' ink %d .. %d on a %d px card", PAGES[i].title, txt_log[k].s, txt_log[k].rx0, txt_log[k].rx1 - 1, txt_log[k].cw);
                        for (q = 0; q < ns && strcmp(seen[q], b); q++)
                            ;
                        if (q == ns && ns < 24u) {
                            str_cpy(seen[ns++], b, sizeof seen[0]);
                            printf("    item 158 edges: %s (mode %u, engine %u, state %u)\n", b, MD[m], e, v);
                        }
                    }
                }
            }
    printf("    item 158 edges (info): %u screens\n", screens);
    ui_power_on();
    (void)nopen;
    bad158 = check("item 158: every page x mode x engine x state: no label or value on a card touches or crosses the card's edge (1 px kept; the labels over the 1 px a letter cap listed OPEN)", !nbad && screens > 1000u);
    return bad158 + check("item 158:   .. no label is left over the cap: the eight of item 158 fit as two-line labels (DUELL 1.1; FILTER ENV DEPTH since t0-ui2: a template 1 card breaks a too wide label into two lines)", open_seen == 0u);
}

/* ---------------------------------------------------------------- item 165 (owner decisions A .. F on the engine pages: the ENGINE pictures true, NOISE cells, full wave names) --- */
#include <math.h>
static uint32_t c165_eng(const engine_t *e)              /* an engine's index */
{
    uint32_t k;
    for (k = 0; k < (uint32_t)NENGINES; k++)
        if (ENGINES[k] == e)
            return k;
    return 0;
}
/* n samples of engine e on part 1's track, the voice v, at the pictures' note (middle C), the amplitude ramp at full, TIMBRE (m->shape) at rest, no ARP TARGET: buf = what the voice adds */
static void c165_render(const engine_t *e, voice_t *v, int32_t *buf, uint32_t n)
{
    vmod_t m;
    uint32_t i;
    memset(&m, 0, sizeof m);
    m.pitch16 = PIC_NOTE16;
    m.inc = pitch_inc(PIC_NOTE16);
    m.amp0 = m.amp1 = 32767;
    m.shape = 64 << 8;
    m.ucn = UF_TOP;
    memset(buf, 0, n * sizeof *buf);
    for (i = 0; i < n; i += CTL)
        e->render(TSEL, v, buf + i, n - i < CTL ? n - i : CTL, &m);
}
#define C165_PM(o) ((double)(o) * 1000.0 * 32768.0 / (2.0 * VOICE_FS * 32767.0))   /* a voice's output back to the engine's sample, per mille of +-32768 (voice_amp << 1 at full amplitude) */
/* A. ANALOG: the picture's value (pic_analog_at, what graph_pic_analog draws) against the engine's own render (eng_analog.c) sample by sample, at the samples' own phases; the samples within 2 of a step skipped (the
 * engine band-limits its steps, the picture does not). PWM against OSC 1 alone (MIX 0), the picture drawn as tall as SQR (x 2); SYNC from OSC 1's second cycle (the steady restarts) */
static int c165_analog(double *worst, uint32_t *ncmp, double duty[2], double sync[2])
{
    static const struct { int8_t w, det, mix; } CA[] = {
        {4, 10, 0}, {4, 0, 0}, {4, 127, 0},
        {5, 0, 0}, {5, 0, 127}, {5, 10, 64}, {5, 10, 127}, {5, 40, 127}, {5, 64, 64}, {5, 127, 127}, {5, 127, 0},
        {6, 0, 0}, {6, 0, 64}, {6, 0, 127}, {6, 10, 64}, {6, 64, 100}, {6, 127, 127},
    };
    static int32_t buf[1400];
    uint32_t k, i, inc = pitch_inc(PIC_NOTE16), per = (uint32_t)(4294967296.0 / inc) + 1u;
    int ok = 1;
    *worst = 0;
    *ncmp = 0;
    for (k = 0; k < sizeof CA / sizeof CA[0]; k++) {
        voice_t v;
        uint32_t i0, hi_e = 0, hi_p = 0, nn = 0, x;
        ui_power_on();
        memset(&MXF(TSEL), 0, sizeof MXF(TSEL));
        TSEL->p[P_E0] = CA[k].w; TSEL->p[P_E1] = CA[k].det; TSEL->p[P_E2] = CA[k].mix; TSEL->p[P_E3] = 0; TSEL->p[P_E6] = 0;
        memset(&v, 0, sizeof v);
        v.vel = 100;
        ENG_ANALOG.note_on(TSEL, &v);
        c165_render(&ENG_ANALOG, &v, buf, 4u * per);
        i0 = CA[k].w == 5 ? per : 0u;                    /* (SYNC: from the first restart on) */
        for (i = i0; i < i0 + 2u * per && i + 3u < 4u * per; i++) {
            uint64_t ph = (uint64_t)i * inc;
            int32_t d, step = 0;
            double pe = C165_PM(buf[i]) * (CA[k].w == 4 ? 2.0 : 1.0), pp = pic_analog_at(TSEL, ph), df;
            for (d = -2; d <= 3; d++)
                step |= abs(pic_analog_at(TSEL, ph + (uint64_t)((int64_t)d * inc)) - pic_analog_at(TSEL, ph + (uint64_t)((int64_t)(d - 1) * inc))) > 150;
            if (CA[k].w == 4 && i < 2u * per) { hi_e += buf[i] > 0; nn++; }
            if (step)
                continue;
            df = fabs(pe - pp);
            (*ncmp)++;
            if (df > *worst) *worst = df;
            if (df > 6.0) {
                if (ok) printf("    item 165 A: WAVE %d SYNC/DETUNE %d MIX %d sample %u: engine %.1f, picture %.1f (per mille)\n", CA[k].w, CA[k].det, CA[k].mix, i, pe, pp);
                ok = 0;
            }
        }
        if (CA[k].w == 4 && CA[k].det == 10) {           /* PWM's width: the engine's share of high samples over two cycles, the picture's over its 220 px */
            for (x = 0; x < 220u; x++) hi_p += pic_analog_at(TSEL, (uint64_t)x * (0xFFFFFFFFu / 110u)) > 0;
            duty[0] = 100.0 * hi_e / (nn ? nn : 1u);
            duty[1] = 100.0 * hi_p / 220.0;
        }
        if (CA[k].w == 5 && CA[k].det == 10 && CA[k].mix == 127) {   /* SYNC 10: OSC 2's cycle against OSC 1's, from the engine's output (OSC 2 alone): its first wrap after the restart */
            double t0 = 4294967296.0 / inc;              /* (OSC 1's restart, in samples) */
            uint32_t w;
            for (w = per + 2u; w < 2u * per; w++)
                if (buf[w] < buf[w - 1] - 20000) break;
            sync[0] = t0 / ((double)w - 0.5 - t0);
            sync[1] = (double)pitch_inc((uint32_t)(PIC_NOTE16 + 30)) / inc;
        }
    }
    return ok;
}
static void c165_rect(uint32_t n, uint32_t k, int32_t r[4])   /* the cell k of n under the K1 row (rows 54 .. 132, 137 .. 215; x as template 8): written from the layout, not taken from the firmware */
{
    r[3] = 79;
    if (n == 3u && k) { r[0] = 3 + 118 * (int32_t)(k - 1u); r[1] = 137; r[2] = 116; }
    else { r[0] = 3; r[1] = 54 + (n == 2u ? 83 * (int32_t)k : 0); r[2] = 234; }
}
static int c165_seg(uint32_t c, uint32_t i, uint32_t n, const char *what)   /* as c156_seg, in the cells under the K1 row */
{
    int32_t r[4], bw, sx, ex, a, b, y;
    c165_rect(cell_n, cell_at[c], r);
    bw = r[2] - 12;
    sx = r[0] + 6 + (int32_t)i * bw / (int32_t)n;
    ex = r[0] + 6 + ((int32_t)i + 1) * bw / (int32_t)n;
    c156_run(r, (sx + ex) / 2, &a, &b);
    y = r[1] + 76;
    if (abs(a - sx) > 1 || abs(b - ex) > 1 || host_screen[y * 240 + (i ? r[0] + 7 : r[0] + r[2] - 8)] == host_screen[y * 240 + (sx + ex) / 2]) {
        printf("    item 165 %s: option %u of %u: segment %d .. %d, expected %d .. %d\n", what, i, n, a, b, sx, ex);
        return 0;
    }
    return 1;
}
/* fix/load-undo (audit T01, T05, T06; owner decision D26): OCT- held + a PRESETS turn undoes the last sound load (again: redo), only where
 * PRESETS loads, AUTO TIDE and TIDE SETTINGS among them; the PRESETS knob steps like PATCHES' K1 on every page; long lists accelerate */
static int test_words(void)
{
    static const char *const REC_L[3] = {"CLICK", "COUNT-IN", "CLICK LEVEL"};
    int bad = 0, ok;
    uint32_t i;
    ui_power_on();
    go_page(GR_ROLL);
    btn_down(B_SEQ);
    frames(900);
    ok = ui.layer == LAYER_SEQ && rows_has(0, 240, "G4 KEEP") && rows_has(0, 240, "PUT BACK") && !rows_has(0, 240, "UNDO");
    btn_up(B_SEQ);
    frames(300);
    bad += check("QUICK SEQ (SEQ held) names what OCT- does there: PUT BACK", ok);
    btn_down(B_REC);
    frames(900);
    for (ok = ui.layer == LAYER_REC, i = 0; i < 3u; i++)
        ok &= rows_has(0, 240, REC_L[i]);
    btn_up(B_REC);
    frames(300);
    bad += check("QUICK REC's three settings have MENU > AUDIO's names: CLICK, COUNT-IN, CLICK LEVEL", ok && str_eq(menu_label(MI_COUNTIN), REC_L[1]) && str_eq(menu_label(MI_CLKLVL), REC_L[2]));
    confirm_open(CF_CLEAR_SEQ, 0);
    frames(16);
    press(B_OCTUP);
    bad += check("REC held + knob 4, OCT+: SEQUENCE CLEARED, as SEQ held + F3 says", !ui.confirm && msg_is("SEQUENCE CLEARED"));
    bad += check("ERASE DATA spells FAVORITES as the lists do", str_eq(ERASE_LINES[0], "SETTINGS, FAVORITES,"));
    TSEL->p[P_ITYPE] = 5;                                /* (BIT CRUSHER) */
    TSEL->p[P_IB] = 96;
    go_title("INSERT 1/2");
    frames(300);
    ok = str_eq(track_desc(TSEL, P_IB)->label, "RATE") && rows_has(0, 240, "11") && rows_has(0, 240, "kHz") && !rows_has(0, 240, "11k");
    bad += check("BIT CRUSHER's RATE reads 11 kHz on its card, as every other frequency", ok);
    TSEL->p[P_ITYPE] = 0;
    return bad;
}
/* the pages say what is off and which button acts */
static int test_page_words(void)
{
    int bad = 0, ok;
    uint32_t i;
    uint16_t rw[EV_ROWS];
    ui_power_on();                                  /* a header message stays for a time that fits its length */
    ui_message("LOCK ADDED");
    ok = ui.msg_t == 40u;
    ui_message("NOTHING TO UNDO");
    ok &= ui.msg_t == 60u;
    ui_say("UNDO/REDO PART ", "1");
    ok &= ui.msg_t == 64u;
    ui_say(MSG_PC1, "#2 LADDER BASS");              /* (the mark is no character) */
    ok &= ui.msg_t == 56u;
    ui_message("PARAMETER LOCKS CLEARED");
    ok &= ui.msg_t == 92u;
    for (i = 0; ui.msg_t && i < 200u; i++)
        frame();
    ok &= i == 92u;
    ui_message("PARAMETER LOCKS CLEARED");
    ui_message("DELETED");                          /* (another one replaces it, with its own time) */
    ok &= ui.msg_t == 40u && msg_is("DELETED");
    play_stop_all();
    bad += check("a message stays 40 frames, 4 more for each character over 10; the next one takes its place; a time set by hand (STOP ALL) wins", ok && ui.msg_t == 50u);
    transport_req = 0;
    ui_power_on();
    TSEL->p[P_AMODE] = AM_OFF;
    go_title("ARP 2/3");
    ok = rows_has(0, 130, "ARP OFF");
    TSEL->p[P_AMODE] = AM_SEQ;
    frames(64);
    ok &= !rows_has(0, 130, "ARP OFF");
    TSEL->p[P_AMODE] = 1;
    frames(64);
    ok &= !rows_has(0, 130, "ARP OFF");
    TSEL->p[P_AMODE] = AM_OFF;
    go_title("ARP 1/3");
    bad += check("ARP 2/3 with MODE OFF says ARP OFF; with MODE SEQ, with an arp and on ARP 1/3 (its MODE card) it does not", ok && !rows_has(0, 130, "ARP OFF"));
    ui.menu = 1;
    for (ok = 1, i = 0; i < 2u; i++) {
        ui.menu_sel = i ? MI_ERASE : MI_PANEL;
        frames(64);
        ok &= rows_has(216, 240, "OCT+") && rows_has(216, 240, "OPEN");
    }
    ui.menu_sel = MI_ABOUT;
    frames(64);
    ok &= !rows_has(216, 240, "OCT+") && rows_has(216, 240, "OPEN");
    ui.menu_sel = MI_RESTORE;
    frames(64);
    bad += check("MENU: BUTTON MAP and ERASE DATA say [OCT+] OPEN in the footer (a knob does not open them); ABOUT says knob 1, a row with a value VALUE",
                 ok && !rows_has(216, 240, "OCT+") && !rows_has(216, 240, "OPEN") && rows_has(216, 240, "VALUE"));
    menu_close();
    motion_clear(TSEL);                             /* PARAMETER LOCKS: knob 1's line (rows 28 .. 48) */
    go_title("PARAMETER LOCKS");
    ui.ev_row = 0;
    ui.ev_keep = 0;
    frames(64);
    ok = rows_has(28, 50, "ALL") && !rows_has(28, 50, "CLEAR");   /* (nothing recorded: nothing to clear) */
    (void)motion_set_lock(TSEL, 3u, P_REV, 50);
    frames(64);
    ok &= rows_has(28, 50, "ALL") && rows_has(28, 50, "OCT+") && rows_has(28, 50, "CLEAR");
    turn(EN_K1, 1);
    frames(600);
    ok &= rows_has(28, 50, "QUANTIZE") && !rows_has(28, 50, "ALL") && !rows_has(28, 50, "CLEAR") && !rows_has(28, 50, "DELETE");
    turn(EN_K1, 1);
    frames(600);
    ok &= rows_has(28, 50, "1/1") && rows_has(28, 50, "EDIT") && rows_has(28, 50, "DELETE");
    turn(EN_K1, 1);
    frames(600);
    ok &= rows_has(28, 50, "ADD") && !rows_has(28, 50, "DELETE") && !rows_has(28, 50, "CLEAR");
    turn(EN_K1, -1);
    frames(600);
    press(B_EDIT);
    bad += check("PARAMETER LOCKS: the first row says [OCT+] CLEAR, a lock [EDIT] DELETE (and EDIT deletes it), the second row is called QUANTIZE", ok && !motion_count(TSEL));
    TSEL->step[0].time = ST_NOTE;
    TSEL->step[0].n = 1;
    TSEL->step[0].note[0] = 60;
    ev_sput(&TSEL->step[0], EVK_CHANCE, 50);
    ev_follow(EVC(EVK_CHANCE, 0));
    frames(64);
    ok = ev_cur(rw, 0) == EVC(EVK_CHANCE, 0) && rows_has(28, 50, "DELETE");
    ui.ev_vel = 1;
    ev_follow(EVC(EVK_VEL, 0));
    frames(64);
    ok &= ev_cur(rw, 0) == EVC(EVK_VEL, 0) && !rows_has(28, 50, "DELETE");
    bad += check("..a step's CHANCE says [EDIT] DELETE too, a VEL does not (EDIT puts it back to 96, the row stays)", ok);
    return bad;
}
static int test_load_undo(void)
{
    int bad = 0;
    track_t *t;
    track_t before;
    uint32_t n, pos0, pos1, a, b;
    int16_t oct0;
    int ok;
    ui_power_on();
    t = &trk[0];
    my_steps(t);
    t->p[P_E0 + 1] = 77;                          /* a sound edit the load will lose */
    before = *t;
    turn(EN_PRESET, 1);                           /* HOME: the next sound */
    bad += check("load undo: PRESETS on HOME loads and takes the copy", !same_sound(t, &before) && undo.trk == 1u);
    oct0 = song.octave;
    btn_down(B_OCTDN);
    frame();
    turn(EN_PRESET, 1);
    bad += check("load undo: OCT- held + a PRESETS turn puts the sound back (UNDO/REDO PART 1)", same_sound(t, &before) && msg_is("UNDO/REDO PART 1"));
    turn(EN_PRESET, 1);
    bad += check("..the rest of that turn loads nothing (swallowed)", same_sound(t, &before));
    btn_up(B_OCTDN);
    frame();
    bad += check("..OCT- was a modifier: no octave moved on its release", song.octave == oct0);
    frames(400);
    btn_down(B_OCTDN);
    frame();
    turn(EN_PRESET, -1);
    btn_up(B_OCTDN);
    frame();
    bad += check("..the next gesture is the redo (the load again)", !same_sound(t, &before) && msg_is("UNDO/REDO PART 1"));
    frames(400);
    /* no OCT-: PRESETS loads as ever; the undo copy is not touched by a plain turn of OCT- */
    turn(EN_PRESET, 1);
    bad += check("load undo: a PRESETS turn without OCT- loads", !same_sound(t, &before));
    /* where PRESETS loads nothing there is nothing to undo: OCT- + PRESETS on PATTERNS does not swap */
    go_page(GR_PATS);
    ui.msg_t = 0;
    before = *t;
    btn_down(B_OCTDN);
    frame();
    turn(EN_PRESET, 1);
    btn_up(B_OCTDN);
    frame();
    bad += check("..on PATTERNS (PRESETS loads nothing): no undo", same_sound(t, &before) && !msg_is("UNDO/REDO PART 1"));
    /* PARAMETER LOCKS: PRESETS loads there, OCT- is an action's button: a lock deleted with EDIT comes back, the sound stays, OCT- let go does nothing more */
    go_auto_add(P_FREEA, 2);
    frame();
    press(B_OCTUP);
    a = motion_count(t);
    press(B_EDIT);
    b = motion_count(t);
    frames(400);
    before = *t;
    oct0 = song.octave;
    ui.msg_t = 0;
    btn_down(B_OCTDN);
    frame();
    turn(EN_PRESET, 1);
    btn_up(B_OCTDN);
    frame();
    bad += check("..on PARAMETER LOCKS: the lock deleted with EDIT is back, the same sound and page, no octave", a == 1u && !b && motion_count(t) == 1u && same_sound(t, &before) &&
                 cur_page()->graph == GR_EVENTS && song.octave == oct0 && msg_is("UNDO/REDO PART 1"));
    motion_clear(t);
    frames(400);
    for (n = 0; n < 2u; n++) {                    /* AUTO TIDE and TIDE SETTINGS: the same gesture, the same words */
        go_page(n ? GR_TIDELIST : GR_TIDE);
        jl_sel = JL_ARC;                          /* (the row ARC, off its first value: a step back would show) */
        jl_put(JL_ARC, 0);
        if (n)
            press(B_OCTUP);
        b = jl_get(JL_ARC);
        before = *t;
        turn(EN_PRESET, 1);
        ok = !same_sound(t, &before) && b == n;
        frames(400);
        ui.msg_t = 0;
        oct0 = song.octave;
        btn_down(B_OCTDN);
        frame();
        turn(EN_PRESET, -1);
        btn_up(B_OCTDN);
        frame();
        bad += check(n ? "..and on TIDE SETTINGS: undone, no octave, the row's value stays" : "..on AUTO TIDE too: OCT- + PRESETS undoes, no octave",
                     ok && cur_page()->graph == (n ? GR_TIDELIST : GR_TIDE) && same_sound(t, &before) && msg_is("UNDO/REDO PART 1") && song.octave == oct0 && jl_get(JL_ARC) == b);
        frames(400);
    }
    press(B_OCTDN);
    bad += check("..a tap of OCT- on TIDE SETTINGS still changes the value", jl_get(JL_ARC) == 0u && song.octave == oct0);
    /* T06: the PRESETS knob steps like PATCHES' K1 on every page: a fast turn loads only where it settles */
    ui_power_on();
    ui_prefs |= PREF_ACCEL;
    go_page(GR_ENGINE);
    t = &trk[0];
    (void)preset_pos(&n);
    pos0 = preset_pos(&n);
    for (a = 0; a < 6u; a++) {
        host_enc[panel.enc[EN_PRESET]] += panel.dir[EN_PRESET];
        frame();
    }
    pos1 = preset_pos(&n);
    bad += check("PRESETS on EDIT, KNOB ACCEL ON: a fast turn waits (the sounds it passes do not load)", pos1 != (pos0 + 6u) % n && pl_pend_on);
    frames(300);
    pos1 = preset_pos(&n);
    bad += check("..and loads where it settles, further than one a detent", !pl_pend_on && (pos1 + n - pos0) % n > 6u);
    /* T05: the matrix DST list (57 entries) accelerates; a short list (SRC, 18) does not */
    go_page(GR_MOD);
    t = &trk[0];
    t->p[P_M1SRC] = MS_LFO;
    t->p[P_M1DST] = 0;
    for (a = 0; a < 8u; a++) {
        host_enc[panel.enc[EN_K1 + 2u]] += panel.dir[EN_K1 + 2u];
        frame();
    }
    bad += check("matrix DST (57 entries), KNOB ACCEL ON: 8 fast detents move past 8 places", t->p[P_M1DST] > 8);
    b = (uint32_t)t->p[P_M1SRC];
    for (a = 0; a < 4u; a++) {
        host_enc[panel.enc[EN_K1 + 1u]] += panel.dir[EN_K1 + 1u];
        frame();
    }
    bad += check("..SRC (18 entries): one place a detent", (uint32_t)t->p[P_M1SRC] == b + 4u);
    ui_prefs &= ~(uint32_t)PREF_ACCEL;
    /* a factory sound taken to another engine with ENGINE keeps its number and name (fac_from): the undo of an operator edit (a) and of KEEP (b)
     * leaves them, whatever the other part loaded last */
    for (a = 0; a < 4u; a++) {
        char was[24], now[24], *say = a < 2u ? "OPERATOR" : "KEEP";
        ui_power_on();
        for (b = a & 1u; b < 2u; b--) {           /* (with part 2: the same there first, another sound) */
            song.sel = (uint8_t)b;
            init_engine_of(TSEL, 0);
            preset_load(TSEL, b ? 3u : 1u, NENGINES);
            set_engine_of(TSEL, ENGI_FM6);
            TSEL->engine = TSEL->eng_req;
        }
        if (a & 1u) {                             /* (.. which loads the next one last) */
            song.sel = 1;
            preset_load(TSEL, 0, NENGINES);
            song.sel = 0;
        }
        t = &trk[0];
        frames(64);
        sound_label(t, was);
        if (a < 2u)
            fop_write(0, fm6_patch[0][0] ^ 1u);
        else {
            morph_do(MQ_FADER, 1u, 64u);
            frame();
            (void)tide_tl_keep(t, 0, 16);
            bad += check("KEEP: the sound at the fader kept", msg_is("SOUND KEPT"));
        }
        frames(400);
        btn_down(B_OCTDN);
        frame();
        turn(EN_PRESET, -1);
        btn_up(B_OCTDN);
        frame();
        sound_label(t, now);
        if (!str_eq(was, now))
            printf("    undo of %s%s: the footer said %s, now %s\n", say, a & 1u ? ", part 2 loaded a sound" : "", was, now);
        bad += check(a < 2u ? "undo of an FM6 operator edit: the factory sound's number and name stay" : "undo of KEEP: the factory sound's number and name stay",
                     was[0] == '#' && str_eq(was, now) && msg_is("UNDO/REDO PART 1"));
    }
    return bad;
}

static int test_item165(void)
{
    int bad = 0;
    uint32_t eA = c165_eng(&ENG_ANALOG), eN = c165_eng(&ENG_NOISE), k, i;
    /* ---- A. ANALOG */
    {
        double worst, duty[2] = {0, 0}, sync[2] = {0, 0};
        uint32_t ncmp;
        int ok = c165_analog(&worst, &ncmp, duty, sync);
        printf("    item 165 A (info): ANALOG PWM / SYNC / SUB, 17 settings: %u samples compared, the picture within %.2f per mille of the engine's output (steps skipped); PWM width: engine %.1f %%, picture %.1f %%;"
               " SYNC 10: OSC 2 / OSC 1 measured %.4f, picture %.4f\n", ncmp, worst, duty[0], duty[1], sync[0], sync[1]);
        bad += check("item 165 A: ANALOG's picture of PWM, SYNC and SUB is the engine's own output (every sample within 6 per mille away from the steps; PWM 50 % wide at rest; SYNC's restart ratio)", ok && ncmp > 3000u && fabs(duty[0] - 50.0) < 1.0 && fabs(duty[1] - 50.0) < 1.0 && fabs(sync[0] - sync[1]) < 0.01);
    }
    {   /* P09: the PW card widens PWM's pulse (E4 0 = the 50 % every stored sound has, 127 = 90 %), engine and picture alike: the share of the longer level over two cycles */
        static const struct { int16_t pw; double lo, hi; } PW[] = {{0, 49.0, 51.0}, {64, 69.0, 71.5}, {127, 89.0, 91.0}};
        static int32_t pbuf[1400];
        uint32_t inc = pitch_inc(PIC_NOTE16), per = (uint32_t)(4294967296.0 / inc) + 1u, n, x, hi_e, hi_p;
        int ok = 1, j;
        for (j = 0; j < 3; j++) {
            voice_t v;
            ui_power_on();
            memset(&MXF(TSEL), 0, sizeof MXF(TSEL));
            TSEL->p[P_E0] = 4; TSEL->p[P_E1] = 0; TSEL->p[P_E2] = 0; TSEL->p[P_E3] = 0; TSEL->p[P_E6] = 0; TSEL->p[P_E4] = PW[j].pw;
            memset(&v, 0, sizeof v);
            v.vel = 100;
            ENG_ANALOG.note_on(TSEL, &v);
            c165_render(&ENG_ANALOG, &v, pbuf, 4u * per);
            for (n = 0, hi_e = 0; n < 2u * per; n++) hi_e += pbuf[n] > 0;
            for (x = 0, hi_p = 0; x < 220u; x++) hi_p += pic_analog_at(TSEL, (uint64_t)x * (0xFFFFFFFFu / 110u)) > 0;
            {
                double e = 100.0 * hi_e / (2.0 * per), p = 100.0 * hi_p / 220.0;
                if (e < 50.0) e = 100.0 - e;
                if (p < 50.0) p = 100.0 - p;
                printf("    item 165 A (info): PW %d: PWM duty engine %.1f %%, picture %.1f %%\n", PW[j].pw, e, p);
                ok &= e >= PW[j].lo && e <= PW[j].hi && p >= PW[j].lo - 1.0 && p <= PW[j].hi + 1.0;
            }
        }
        bad += check("P09: ANALOG's PW card widens PWM (0 = 50 %, 64 = about 70 %, 127 = about 90 %), and the picture follows", ok);
    }
    {   /* .. and on the page: the picture drawn from it (PWM a pulse, not a saw: the old picture's half-way column is the saw's middle, the pulse's is its edge) */
        c156_case_t st = {"ENGINE", (int8_t)eA, -1, -1, -1, -1, 0, 0};
        int ok = 1;
        int32_t w, x, y;
        for (w = 4; w <= 6; w++) {
            uint32_t ink = 0, want = 0;
            c156_state(&st);
            TSEL->p[P_E0] = (int16_t)w;
            screen_read();
            for (x = 0; x < 220; x++) {                  /* the curve's pixel in each column of the picture card (rows 54 .. 129): the colour at the row the picture computes */
                int32_t yy = 54 + 38 - pic_analog_at(TSEL, (uint64_t)x * (0xFFFFFFFFu / 110u)) * 30 / 1000;
                want++;
                for (y = yy - 2; y <= yy + 2; y++)
                    if (y >= 54 && y < 130 && host_screen[y * 240 + 10 + x] != host_screen[100 * 240 + 1]) { ink++; break; }
            }
            if (ink < want * 95u / 100u) {
                printf("    item 165 A: WAVE %d: the curve found in %u of %u columns\n", w, ink, want);
                ok = 0;
            }
        }
        bad += check("item 165 A:   .. the ENGINE page draws that curve (PWM, SYNC, SUB: the line at the computed row in 95 % of the columns)", ok);
    }
    /* ---- E. NOISE: no picture; the K1 row as on every ENGINE page, the cards that show as cells in rows 54 .. 215 */
    {
        static const struct { int8_t mode; uint8_t n; } CS[] = {{0, 3}, {1, 3}, {2, 3}, {3, 3}};
        int ok_n = 1, ok_geo = 1, ok_txt = 1, ok_px = 1, ok_row = 1, ok_seg = 1, ok_list = 1, ok_sw = 1, ok_keep = 1;
        int32_t rx = -1, ry = -1, ax = -1, ay = -1;
        c156_case_t an = {"ENGINE", (int8_t)eA, -1, -1, -1, -1, 0, 0};
        static uint16_t row1[24 * 27];
        c156_state(&an);                                  /* the K1 row of ANALOG's page (template 2) */
        for (i = 0; i < txt_n; i++)
            if (!strcmp(txt_log[i].s, "ANALOG") && txt_log[i].y1 <= 50) { ax = txt_log[i].x0; ay = txt_log[i].y1; }
        for (i = 0; i < 24u * 27u; i++)
            row1[i] = host_screen[(27 + i / 27u) * 240 + i % 27u];
        for (k = 0; k < sizeof CS / sizeof CS[0]; k++) {
            c156_case_t st = {"ENGINE", (int8_t)eN, -1, -1, -1, -1, 0, 0};
            int32_t rr[4][4], y, x, nsh = 0, c;
            char nm[40];
            uint16_t bg;
            c156_state(&st);
            TSEL->p[P_E0] = CS[k].mode;
            frames(64);
            screen_read();
            snprintf(nm, sizeof nm, "NOISE MODE %d", CS[k].mode);
            if (grid_on != 15u || cell_n != CS[k].n) {
                printf("    item 165 E %s: grid %u, %u cells (expected 15, %u)\n", nm, grid_on, cell_n, CS[k].n);
                ok_n = 0;
                continue;
            }
            for (c = 1; c < 4; c++) {                    /* the cells K2 .. K4 in order, written from the design: x as template 8, rows 54 .. 132 and 137 .. 215 */
                int32_t g[4], n = CS[k].n, q = cell_at[c];
                uint32_t t2, lbl = 0, val = 0;
                if (q == 0xFF)
                    continue;
                ok_geo &= q == nsh;
                rr[nsh][3] = 79;
                if (n == 3 && q) { rr[nsh][0] = 3 + 118 * (q - 1); rr[nsh][1] = 137; rr[nsh][2] = 116; }
                else { rr[nsh][0] = 3; rr[nsh][1] = 54 + (n == 2 ? 83 * q : 0); rr[nsh][2] = 234; }
                grid_geo((uint32_t)c, &g[0], &g[1], &g[2], &g[3]);
                if (memcmp(g, rr[nsh], sizeof g)) {
                    printf("    item 165 E %s K%d: cell %d,%d %dx%d, expected %d,%d %dx%d\n", nm, c + 1, g[0], g[1], g[2], g[3], rr[nsh][0], rr[nsh][1], rr[nsh][2], rr[nsh][3]);
                    ok_geo = 0;
                }
                for (t2 = 0; t2 < txt_n; t2++) {
                    if (txt_log[t2].x0 >= rr[nsh][0] + 20 && txt_log[t2].x0 <= rr[nsh][0] + 26 && txt_log[t2].y1 >= rr[nsh][1] + 18 && txt_log[t2].y1 <= rr[nsh][1] + 22) lbl = 1;
                    if (txt_log[t2].x0 >= rr[nsh][0] + 4 && txt_log[t2].x0 <= rr[nsh][0] + 11 && txt_log[t2].y1 >= rr[nsh][1] + 56 && txt_log[t2].y1 <= rr[nsh][1] + 62) val = 1;
                }
                if (!lbl || !val) { printf("    item 165 E %s K%d: label %u value %u on their rows\n", nm, c + 1, lbl, val); ok_txt = 0; }
                nsh++;
            }
            {   /* the K1 row: the dot and the engine's name where ANALOG's page has them (the same row, template 2) */
                int found = 0;
                for (i = 0; i < txt_n; i++)                 /* (the box is the ink's) */
                    if (!strcmp(txt_log[i].s, "NOISE") && abs(txt_log[i].x0 - ax) <= 2 && txt_log[i].y1 == ay && txt_log[i].f == (const void *)&AF_M) found = 1;
                for (y = 27; y <= 50 && found; y++)        /* the dot 1 and everything left of the name: ANALOG's pixels */
                    for (x = 0; x < 27; x++)
                        if (host_screen[y * 240 + x] != row1[(y - 27) * 27 + x]) { found = 0; break; }
                ok_row &= found;
                if (!found) printf("    item 165 E %s: the K1 row's engine name not at ANALOG's place (%d, %d) in M\n", nm, ax, ay);
                (void)rx; (void)ry;
            }
            for (i = 0; i < txt_n; i++) {                /* every text of the cells' rows inside one cell */
                int32_t q, in = 0;
                if (txt_log[i].y0 < 54 || txt_log[i].y1 > 215)
                    continue;
                for (q = 0; q < nsh; q++)
                    in += txt_log[i].x0 >= rr[q][0] && txt_log[i].x1 < rr[q][0] + rr[q][2] && txt_log[i].y0 >= rr[q][1] && txt_log[i].y1 < rr[q][1] + rr[q][3];
                if (in != 1) { printf("    item 165 E %s: text '%s' not inside one cell\n", nm, txt_log[i].s); ok_txt = 0; }
            }
            bg = host_screen[120 * 240 + 1];
            for (y = 51; y <= 215; y++)                   /* nothing outside the cells under the K1 row: no picture, nothing stale */
                for (x = 0; x < 240; x++) {
                    int32_t q, in = 0;
                    for (q = 0; q < nsh; q++)
                        in |= x >= rr[q][0] && x < rr[q][0] + rr[q][2] && y >= rr[q][1] && y < rr[q][1] + rr[q][3];
                    if (!in && host_screen[y * 240 + x] != bg) {
                        if (ok_px) printf("    item 165 E %s: pixel %d,%d outside the cells is drawn\n", nm, x, y);
                        ok_px = 0;
                        y = 999;
                        break;
                    }
                }
            ok_seg &= c165_seg(1, (uint32_t)CS[k].mode, 4, "NOISE MODE");   /* the CHOICE segments */
        }
        bad += check("item 165 E: the ENGINE page of NOISE: no picture, grid 15, as many cells as cards show (3 in every MODE)", ok_n);
        bad += check("item 165 E:   .. each cell where the layout puts it (3: one wide on top and two under; 2: two wide rows; x as template 8, rows 54 .. 132 and 137 .. 215), label and value on their rows", ok_geo && ok_txt);
        bad += check("item 165 E:   .. the K1 row as on the other ENGINE pages (the engine's name in M at ANALOG's place), nothing drawn outside the cells (no picture)", ok_row && ok_px);
        bad += check("item 165 E:   .. the CHOICE segment bars (NOISE MODE 4) as item 156's cells", ok_seg);
        {   /* K1's list (the template 2 path: drawn while K1 is "hot"; NOTE: no knob path sets K1 hot on the ENGINE page today, so the flag is set here): the engine list in the top cell's place
             * (template 2's rows, as on ANALOG's page), the cells under it kept; when it ends, the screen equals a hard redraw */
            c156_case_t st = {"ENGINE", (int8_t)eN, -1, -1, -1, -1, 0, 0};
            int32_t ly[2] = {-1, -1};
            uint32_t n, fl = 0;
            c156_state(&an);
            ui.hot_col = 0; ui.hot_t = 40;
            frame();
            screen_read();
            for (i = 0; i < txt_n; i++) if (txt_log[i].y0 >= 54 && txt_log[i].y1 < 130 && txt_log[i].x0 < 60) { ly[0] = txt_log[i].y0; break; }
            c156_state(&st);
            ui.hot_col = 0; ui.hot_t = 40;
            frame();
            screen_read();
            n = 0;
            for (i = 0; i < txt_n; i++) {
                if (txt_log[i].y0 >= 54 && txt_log[i].y1 < 130 && txt_log[i].x0 < 60 && ly[1] < 0) ly[1] = txt_log[i].y0;
                if (txt_log[i].y0 >= 137) n++;
            }
            ok_list &= grid_on == 15u && ly[0] >= 0 && ly[0] == ly[1] && n >= 2u;
            if (!ok_list) printf("    item 165 E: list row at %d (ANALOG's %d), %u texts in the lower cells, grid %u\n", ly[1], ly[0], n, grid_on);
            ok_list &= forced_equals_now("NOISE after the K1 list");   /* (the list ended: the top cell drawn again, nothing of the list left) */
            {   /* the top cell's card changes while the list shows (MODE, by a CC or the editor): the list stays over it (the cell is not drawn under the list) */
                uint32_t h0, h1;
                ui.hot_col = 0; ui.hot_t = 40;
                frame();
                h0 = screen_hash(54, 133, 0, 240);
                TSEL->p[P_E0] = (int16_t)(TSEL->p[P_E0] == 2 ? 0 : 2);
                frame();
                h1 = screen_hash(54, 133, 0, 240);
                if (h0 != h1) { printf("    item 165 E: a K2 change while the list shows painted over the list\n"); ok_list = 0; }
                ok_list &= forced_equals_now("NOISE after the K1 list and a K2 change");
            }
            /* K1 through every engine and back (grid 5 <-> 15 on the way): no blank frame (no pixel flashes), and the screen equals a hard redraw */
            c156_state(&an);
            for (i = 0; i < 2u * (uint32_t)NENG_SHOWN; i++) {
                host_fl_begin();
                turn(EN_K1, i < (uint32_t)NENG_SHOWN ? 1 : -1);
                frames(16);
                fl += host_fl_end(0, 240);
                if (!forced_equals_now("ENGINE K1 step")) { ok_sw = 0; break; }
            }
            if (fl) printf("    item 165 E: %u pixels flashed turning K1 through the engines\n", fl);
            ok_sw &= fl == 0u;
        }
        bad += check("item 165 E:   .. while K1 turns: the engine list in the top cell's place at ANALOG's rows, the lower cells kept; afterwards the screen equals a hard redraw", ok_list);
        bad += check("item 165 E:   .. K1 through every engine and back (picture <-> cells): no pixel flashes, every step equals a hard redraw", ok_sw);
        {   /* the other ENGINE pages keep template 2 */
            for (k = 0; k < (uint32_t)NENGINES; k++) {
                c156_case_t st = {"ENGINE", (int8_t)k, -1, -1, -1, -1, 0, 0};
                if (k == eN || k == ENGI_GROUND || k == ENGI_ATMOS || !ENGINES[k]->name || ENGINES[k]->name[0] == '-')
                    continue;
                c156_state(&st);
                if (str_eq(cur_page()->title, "ENGINE") && grid_on != 5u) { printf("    item 165 E: ENGINE page of %s: grid %u (expected 5)\n", ENGINES[k]->name, grid_on); ok_keep = 0; }
            }
        }
        bad += check("item 165 E:   .. every other engine's ENGINE page keeps template 2 (its picture; GROUND and ATMOS have none: cells, below)", ok_keep);
        {   /* GROUND (b22): no picture either: the K1 row and its three cards as cells */
            c156_case_t st = {"ENGINE", ENGI_GROUND, -1, -1, -1, -1, 0, 0};
            c156_state(&st);
            bad += check("item 165 E:   .. GROUND's ENGINE page: grid 15, three cells", str_eq(cur_page()->title, "ENGINE") && grid_on == 15u && cell_n == 3u);
            st.eng = (int8_t)ENGI_ATMOS;                 /* (.. and ATMOS: SCENE and the scene's first two knobs) */
            c156_state(&st);
            bad += check("item 165 E:   .. ATMOS's ENGINE page: grid 15, three cells", str_eq(cur_page()->title, "ENGINE") && grid_on == 15u && cell_n == 3u);
        }
    }
    /* ---- F. names: ANALOG's WAVE list in full words (TRIANGLE, SINE, SQUARE); the LFO's in full words too (b4); SUB OSC's list not touched; too wide for Bold 23: Bold 15 */
    {
        static const char *const AN[7] = {"SAW", "SQUARE", "TRIANGLE", "SINE", "PWM", "SYNC", "SUB"};
        static const char *const LF[7] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "S&H", "CHAOS", "CHAOS STEP"};   /* (b4, UI audit 7: the LFO in full words too) */
        int ok = 1, ok_face = 1;
        char vb[PV_LEN];
        const char *u;
        for (k = 0; k < 7u; k++) { param_format(&ENG_ANALOG.edit[0], (int16_t)k, vb, &u); ok &= !strcmp(vb, AN[k]); }
        for (k = 0; k < 7u; k++) { param_format(&TP[P_LWAVE], (int16_t)k, vb, &u); ok &= !strcmp(vb, LF[k]); }
        param_format(&XTP[X_SUBWAVE], 1, vb, &u);
        ok &= !strcmp(vb, "TRI");
        {   /* on the pages: ANALOG's WAVE card (76 px) SQUARE in Bold 23 with its letters tightened (b11 text sizes; Bold 15 before), TRIANGLE in Bold 15 (too wide even 2 px a letter tighter) */
            c156_case_t st = {"ENGINE", (int8_t)eA, -1, -1, -1, -1, 0, 0};
            const void *f;
            c156_state(&st);
            TSEL->p[P_E0] = 1; screen_read(); ok_face &= c164_find("SQUARE", &f) && f == (const void *)&AF_L;
            printf("    item 165 F (info): ANALOG SQUARE in %s", f == (const void *)&AF_L ? "L" : f == (const void *)&AF_T ? "T" : "other");
            TSEL->p[P_E0] = 2; screen_read(); ok_face &= c164_find("TRIANGLE", &f) && f == (const void *)&AF_T;   /* (over 2 px a letter tighter: Bold 15) */
            printf(", TRIANGLE in %s\n", f ==(const void *)&AF_L ? "L" : f == (const void *)&AF_T ? "T" : "other");
        }
        bad += check("item 165 F: ANALOG's SAW SQUARE TRIANGLE SINE PWM SYNC SUB in full words; the LFO's in full words too (SINE TRIANGLE SAW SQUARE S&H, b4); SUB OSC's TRI not touched", ok);
        bad += check("item 165 F:   .. on the pages: ANALOG's SQUARE in Bold 23 tightened (b11 text sizes) and TRIANGLE in Bold 15", ok_face);
    }
    ui_power_on();
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    bad += test_large_face();
    bad += test_midi();
    bad += test_screen();
    bad += test_mono_screens();
    bad += test_panel();
    bad += test_menu_prefs();
    bad += test_menu_tabs();                        /* (0.2.14: rows, names, pages, fit) */
    bad += test_flat_only();
    bad += test_save_opens();
    bad += test_load_default();                     /* (W14: LOAD preselected on PATTERNS, MULTIS) */
    bad += test_usb_level();
#if FELUCCA_CDC
    bad += test_usb_serial();
#endif
    bad += test_edit_cycle();
    bad += test_retired_engines();                  /* (DUELL 0.2.9: SAMPLE, GRAIN, SLICE; 0.2.14: DIGITAL, DRUM) */
    bad += test_idle_glow();
    bad += test_idle_leds();
    bad += test_fm6_charts();
    bad += test_engines_shown();
    bad += test_wave_favorites();
    bad += test_scale_leds();                       /* (0.2.5: the automatic scale display) */
    bad += test_cpu_bar();                          /* (DUELL 0.2.9: the CPU bar under the battery) */
    bad += test_head_ab_fit();                      /* (cloud job G: the A / B letter's room) */
    bad += test_head_rec_foot();                    /* (the header's room beside the capsules; the footer's armed mark) */
#if TIDE_HOME
    bad += test_home_sound();
    bad += test_home_oct();
#endif
    bad += test_ui_t();                             /* (audit lane T: footer tempo, capsule marks, units) */
    bad += test_cancel_words();
    bad += test_patch_accel();                      /* (DUELL 0.2.16: PATCHES' K1 with KNOB ACCEL ON) */
    bad += test_transpose_patch();                  /* (DUELL 1.1, item 141: TRANSPOSE is the patch's, VOICE 1/2 K4; no KEY OFFSET) */
    bad += test_item152_flicker();                  /* (item 152: no blank frame on a change, PATCHES' title) */
    bad += test_item153_capsule();                  /* (item 153: M / L / U in the capsule's third cell) */
    bad += test_item152_matrix();                   /* (item 152: the MATRIX rows' Bold steps, the amounts as the fader sounds them) */
    bad += test_item156_cells();                    /* (item 156: the CELL pages, their layouts and the CHOICE segment bars) */
    bad += test_item162_tempo();                    /* (item 162: TEMPO a CELL page, the calm curve gone) */
    bad += test_item162_boot();                     /* (item 162: no blank frame between the splash and the page) */
    bad += test_item157_pc();                       /* (item 157: no ENGINE message; a program change's '#NN NAME' as the title, the part's colour and arrow) */
    bad += test_item158_pc();                       /* (item 158 S1: that text the title exactly, the arrow at its end, never cropped) */
    bad += test_item158_cells();                    /* (item 158 S2: the CELL pages' Bold fallback, nothing cut at a cell's edge) */
    bad += test_item164();                          /* (item 164: no Medium values on the cards, WHEEL's ENGINE page the bars alone) */
    bad += test_item158_modlist();                  /* (item 158: the old matrix list's amounts as the fader sounds them) */
    bad += test_item158_pages();                    /* (item 158 S3: no empty pages) */
    bad += test_item158_edges();                    /* (item 158: nothing on a card cut by its edge) */
    bad += test_item165();                          /* (item 165: the ENGINE pictures true (ANALOG), NOISE cells, full wave names) */
    bad += test_words();                            /* (one thing, one word: QUICK SEQ, QUICK REC, CLEAR, ERASE DATA) */
    bad += test_page_words();
    bad += test_load_undo();                        /* (audit T01, T05, T06: OCT- + a PRESETS turn undoes a load; PRESETS steps as PATCHES' K1; long lists accelerate) */

    printf(bad ? "ui: %d FAILED\n" : "ui: all passed\n", bad);
    return bad ? 1 : 0;
}
#endif
