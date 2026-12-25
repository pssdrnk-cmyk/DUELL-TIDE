/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI drawing: the screens made of ui_draw.c's header, cards and footer: which cards a page shows (page_cards, cells_plan, area_plan), the pages' own columns (cols_*), the splash and ABOUT's logo, the update countdown, the count-in, the dialogs, and the pass that draws it all (ui_draw) */
/* the ENGINE page's K1 card (K2..K4 are the engine's first three controls, drawn as every parameter card; no SOUND, FAV, INIT here) */
static void engine_card(uint32_t c)
{
    uint32_t e = TSEL->eng_req % NENGINES;
    if (grid_on == 5 || grid_on == 15) {   /* TEMPLATE 2 row 1 (FINAL_V1_02_engine): the card, the knob mark 1 and the engine's name (M, left aligned, one baseline, no highlight pill); the same row over NOISE's / GROUND's cells */
        char key[16];
        uint32_t h, i, hot = c == ui.hot_col && ui.hot_t;
        const char *nm = eng_shown(ENGINES[e]->name);
        uint16_t lc = hot ? T_ACCENT : T_MID;
        int32_t base = UT_T2_ROW_BASE - UT_T2_ROW_Y, dy = base - AF_M_CAP_H + 1;   /* (card rows) the dot's top = the name's cap top */
        h = str_hash(0x7Eu, nm) + hot * 31u + ux.gen * 3u;
        for (i = 0; i < 8u; i++)
            key[i] = (char)('A' + ((h >> (4u * i)) & 15u));
        key[8] = 0;
        if (!ui.force && str_eq(ui.col[0], key))
            return;
        str_cpy(ui.col[0], key, sizeof ui.col[0]);
        cv_begin(240, UT_T2_ROW_H, T_BG);
        cv_rrect(UT_T2_ROW_DOT_X, dy, AF_M_CAP_H, AF_M_CAP_H, AF_M_CAP_H / 2, lc, T_BG);
        cv_text_in(UT_T2_ROW_DOT_X, dy + HALF_UP(AF_M_CAP_H - AF_D_CAP_H) - AF_D_CAP_Y, AF_M_CAP_H, &AF_DOT, "1", T_BG, lc);
        cv_text_on(UT_T2_ROW_NAME_X, UT_TY(M, base), &AF_M, nm, lc, T_BG);
        cv_blit(0, UT_T2_ROW_Y);
        return;
    }
    draw_column(c, "ENGINE", eng_shown(ENGINES[e]->name), "", VAL(c), (int32_t)eng_rank(e) * 1000 / (NENG_SHOWN > 1 ? NENG_SHOWN - 1 : 1), engine_icon(ENGINES[e]->name));
}
/* CONTROLS MOVE LEFT. On a parameter page, the cards a selection hides (card_hidden_vp: UNISON's DETUNE, SPREAD, the delay's MOD RATE in
 * RANDOM / OCT UP, DUCK's cards with SOURCE OFF, an external clock's TEMPO and TAP, ...) leave no hole: the cards that show take K1, K2, .. in the page's order
 * and the columns after them stay empty; K1..K4 address the n-th card that shows (ui_knob.c edit_param, knob_reset), the stored ids and their order do not move.
 * A page with nothing hidden is drawn as ever (its blank slots where they are). Not on the pages with cards of their own (PARAMETER LOCKS, the action pages, the
 * matrix, FM6's operators, the step page), nor on LFO 1 and LFO 2, nor in the QUICK layers, whose group cells sit over fixed knobs (ui_layer.c layer_quick).
 * -> n, the page slots K1..Kn show in vis[] */
static int page_compacts(const page_t *pg)
{
    uint32_t g = pg->graph;
    if (ui.layer || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL && pg->scope != SC_ENGINE))
        return 0;
    if (g == GR_EVENTS || g == GR_ENGINE || g == GR_MORPH || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS || g == GR_MOD || g == GR_ROLL || g == GR_GLO || fop_page(g))
        return 0;
    if (g == GR_LFO && (pg->id[1] == P_LRATE || pg->id[1] == P_L2RATE))   /* LFO 1 / LFO 2: four fixed places: the turn that sets SYNC hides RATE, and SYNC stays under the hand (RATE's place is empty) */
        return 0;
    return !act_cols();
}
static int slot_hidden(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    if (pg->scope == SC_MODS)
        return 0;
    if (pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT)
        return clock_src() != 0;
    if (pg->id[s] == P_DKRATE && duck_off(TSEL))
        return 1;
    (void)page_desc(pg, s, &vp);
    return vp && card_hidden_vp(vp);
}
static int slot_blank(const page_t *pg, uint32_t s)
{
    int16_t *vp;
    const param_desc_t *d;
    if (pg->scope == SC_MODS)                           /* (GLO's MODULES: all four slots are cells, though no parameter id) */
        return 0;
    if (pg->graph == GR_TEMPO && s == TEMPO_TAP_SLOT)
        return 0;
    d = page_desc(pg, s, &vp);
    return !d || !d->label || d->label[0] == '-';
}
static uint32_t page_cards(const page_t *pg, uint8_t vis[4])
{
    uint32_t s, n = 0, hid = 0;
    for (s = 0; s < 4u; s++)
        vis[s] = (uint8_t)s;
    if (!page_compacts(pg))
        return 4u;
    for (s = 0; s < 4u; s++)
        hid |= (uint32_t)slot_hidden(pg, s) << s;
    if (!hid)
        return 4u;
    for (s = 0; s < 4u; s++)
        if (!((hid >> s) & 1u) && !slot_blank(pg, s))
            vis[n++] = (uint8_t)s;
    for (s = n; s < 4u; s++)
        vis[s] = 0xFFu;
    return n;
}
/* the page slot knob k (0..3) addresses: 0xFF = none (no card there) */
static uint32_t knob_slot(const page_t *pg, uint32_t k)
{
    uint8_t vis[4];
    uint32_t n = page_cards(pg, vis);
    return k < n ? vis[k] : 0xFFu;
}
/* the CELL pages (TEMPLATE 8, grid_on 14): the pages with no picture of their own, the graph GR_NONE: CHORUS + STEREO, DELAY 1/2, DELAY 2/2, REVERB, SHIMMER, DUCK 1/2,
 * DUCK 2/2, VOICE 1/2, VOICE 2/2, EDIT 1, EDIT 2. Not EDIT 1 / EDIT 2 of WHEEL and FM6: they keep their picture (ui_graph.c draw_graph, the drawbars and the operator chart).
 * ARP 3/3 is a CELL page now (one wide cell, TARGET; there is no live output scope). TEMPO too: K1 CLOCK a choice cell, TEMPO and SWING value cells, TAP its own card (no bar) */
static int cells_page(const page_t *pg)
{
    uint32_t e = TSEL->eng_req % NENGINES;
    if (pg->scope == SC_MODS)                           /* GLO's MODULES: four choice cells (draw_columns) */
        return 1;
    if ((pg->graph != GR_NONE && pg->graph != GR_TEMPO) || (pg->scope != SC_TRACK && pg->scope != SC_ENGINE && pg->scope != SC_GLOBAL))
        return 0;
    return !(pg->scope == SC_ENGINE && (ENGINES[e] == &ENG_WHEEL || e == ENGI_FM6));
}
/* a page of parameter cards whose cards all hide or are blank has nothing to show or adjust: it is not in the page order
 * (ui.c page_visible), also when it keeps a picture (INSERT 2/2 with INSERT OFF; COMPRESSOR in DUEL, where every card hides). A page with its module OFF shows the
 * notice instead (template 13): not this rule. Pages that draw their own controls (the lists, the MATRIX, the roll, the ENGINE list, the MIXER ..) are never empty by it */
static int page_empty(const page_t *pg)
{
    uint32_t s, g = pg->graph;
    if (off_module(pg) || (pg->scope != SC_TRACK && pg->scope != SC_GLOBAL && pg->scope != SC_ENGINE))
        return 0;
    if (g == GR_EVENTS || g == GR_ENGINE || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS || g == GR_MOD || g == GR_ROLL || g == GR_GLO || fop_page(g))
        return 0;
    for (s = 0; s < 4u; s++)
        if (!slot_blank(pg, s) && !slot_hidden(pg, s))
            return 0;
    return 1;
}
/* the cells of a CELL page now: the columns whose card shows (page_cards: the cards that show, moved left; a blank slot or a hidden card has none) get the cells 0, 1, .. in their order.
 * -> 1 when the cells moved (another count, another column): the page is drawn whole */
static int cells_plan(const page_t *pg)
{
    uint8_t vis[4], at[4];
    uint32_t c, n = page_cards(pg, vis), k = 0;
    int moved;
    for (c = 0; c < 4u; c++) {
        uint32_t s = c < n ? vis[c] : 0xFFu;
        at[c] = 0xFFu;
        if (s < 4u && !slot_blank(pg, s) && !slot_hidden(pg, s))
            at[c] = (uint8_t)k++;
    }
    moved = k != cell_n || at[0] != cell_at[0] || at[1] != cell_at[1] || at[2] != cell_at[2] || at[3] != cell_at[3];
    cell_n = (uint8_t)k;
    for (c = 0; c < 4u; c++)
        cell_at[c] = at[c];
    return moved;
}
/* TEMPLATE 9 (grid_on 16): the AREA pages, knob 1 a line, the big area for the page's picture, knobs 2 .. 4 in the card row: ARP 1/3, ARP 2/3, PARAMETER LOCKS,
 * SEQUENCER (its roll in the area), GLOBAL SCALE, CHORD, PATCHES, MULTIS, PATTERNS (PERFORM and the QUICK SEQ layer are chosen by ui_draw_page: PERFORM through perf_pg, the layer through `want`) */
static int area_page(const page_t *pg)
{
    uint32_t g = pg->graph;
    return g == GR_ARP || g == GR_EVENTS || g == GR_ROLL || pg->scope == SC_SCALE || g == GR_CHORD || g == GR_BROWSE || g == GR_PATS || g == GR_SLOTS;
}
/* the card row of an area page (or of the ENGINE page, grid 5) now: area_cols (3, or 2 for the pages with two cards: GLOBAL SCALE, CHORD, MULTIS, PATTERNS) and area_two (a card label of the page
 * needs two lines at its column's width: every card starts one label line higher). The pages that draw their own cards (PARAMETER LOCKS, SEQUENCER, the lists, PERFORM) have fixed one-line labels.
 * -> 1 when either changed: the page is drawn whole */
static int area_plan(const page_t *pg, uint32_t g)
{
    uint8_t vis[4];
    uint32_t cols = 3u, s, c, n, slots = 0;
    int two = 0, moved;
    if (g == 16u && (pg->scope == SC_SCALE || pg->graph == GR_PATS || pg->graph == GR_SLOTS))
        cols = 2u;
    else if (g == 16u && (pg->graph == GR_EVENTS || pg->graph == GR_ROLL || pg->graph == GR_BROWSE || pg->scope == SC_PERF || TIDE_PAGE(pg) || TIDE_WAVE_PAGE(pg)))   /* TIDE hook */
        cols = 3u;
    else {                                              /* a page of parameter cards (ARP 1/3, ARP 2/3, CHORD; the ENGINE page): its slots 2 .. 4 that hold a card at all; their labels */
        for (s = 1; s < 4u; s++)
            slots += !slot_blank(pg, s);
        cols = g == 5u || slots >= 3u ? 3u : 2u;
        if (g == 16u && pg->graph == GR_CHORD && (slot_hidden(pg, 2u) || slot_hidden(pg, 3u)))   /* (one pair with GLOBAL SCALE): CHORD shows two cards at most (STRUM and the VOICE never both, card_hidden_vp; page_cards moves them left): GLOBAL SCALE's two columns */
            cols = 2u;
        n = page_cards(pg, vis);
        for (c = 1; c < 4u && c < n; c++) {
            int16_t *vp;
            const param_desc_t *d;
            const char *lb;
            char one[24], l1[24];
            s = vis[c];
            if (s >= 4u || slot_blank(pg, s) || slot_hidden(pg, s))
                continue;
            d = page_desc(pg, s, &vp);
            if (!d)
                continue;
            lb = quick_label(pg, s) ? quick_label(pg, s) : desc_shown(d);
            {
                int32_t room = (cols == 2u ? UT_A_W2 : UT_A_W3) - UT_A_PAD - UT_A_LBL_DX - UT_A_LBL_PAD_R;
                two |= area_label_lines(lb, one, l1, room) != 0 || (text_w(&AF_S, lb) > room && text_w(&AF_S, lb) <= (cols == 2u ? UT_A_W2 : UT_A_W3) - UT_A_PAD);   /* (a long single word goes under its dot) */
            }
        }
    }
    if (g == 5u)                                        /* (the ENGINE page's cards are always the taller ones: AREA_TWO) */
        two = 0;
    moved = cols != area_cols || (uint8_t)two != area_two;
    area_cols = (uint8_t)cols;
    area_two = (uint8_t)two;
    return moved;
}
/* the ENGINE pages without a picture: NOISE and GROUND (grid_on 15; the ENGINE page's K1 slot has no card, so cells_plan gives K2 .. K4 the cells) */
static int eng_cells(const page_t *pg)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    return pg->graph == GR_ENGINE && (e == &ENG_NOISE || e == &ENG_GROUND || e == &ENG_ATMOS);
}
/* K1 turning from an ENGINE page with a picture (grid_on 5) onto NOISE / GROUND (15) or back: the page is drawn again WITHOUT the body's BG fill (no flicker on a knob
 * turn); only the rows the NEW layout leaves between its strips and cells are filled here, the pixels that end as BG anyway (none of them is drawn over afterwards) */
static void eng_gaps(void)
{
    lcd_fill(0, UT_T2_ROW_Y + UT_T2_ROW_H, 240, UT_T2_GR_Y - UT_T2_ROW_Y - UT_T2_ROW_H, T_BG);   /* (under the K1 row: the same in both) */
    if (grid_on == 15) {
        uint32_t y1 = UT_T8E_Y0 + UT_T8E_H, y2 = UT_T8E_Y0 + UT_T8E_DY;
        lcd_fill(0, UT_T8E_Y0, UT_T8_X0, UT_T2_CELL_Y + UT_T2_CELL_H - UT_T8E_Y0, T_BG);
        lcd_fill(UT_T8_X0 + UT_T8_WIDE, UT_T8E_Y0, 240 - UT_T8_X0 - UT_T8_WIDE, UT_T2_CELL_Y + UT_T2_CELL_H - UT_T8E_Y0, T_BG);
        if (cell_n < 2u)
            lcd_fill(UT_T8_X0, y1, UT_T8_WIDE, UT_T2_CELL_Y + UT_T2_CELL_H - y1, T_BG);
        else
            lcd_fill(UT_T8_X0, y1, UT_T8_WIDE, y2 - y1, T_BG);
        if (cell_n == 3u)
            lcd_fill(UT_T8_X0 + UT_T8_W, y2, UT_T8_DX - UT_T8_W, UT_T8E_H, T_BG);
    } else {                                            /* the ENGINE page with its picture: the card row of TEMPLATE 9 (area_geo) under the picture, down to the cells' last row */
        uint32_t i, top = (uint32_t)(UT_A_CARD_Y - UT_A_LBL2_PITCH), bot = UT_A_CARD_Y + UT_A_CARD_H, end = UT_T2_CELL_Y + UT_T2_CELL_H;
        lcd_fill(0, UT_T2_GR_Y + UT_T2_GR_H, 240, top - UT_T2_GR_Y - UT_T2_GR_H, T_BG);
        lcd_fill(0, top, UT_A_X0, bot - top, T_BG);
        for (i = 0; i < 3u; i++) {                      /* right of each card */
            uint32_t x = UT_A_X0 + UT_A_DX3 * i + UT_A_W3;
            lcd_fill(x, top, i < 2u ? UT_A_DX3 - UT_A_W3 : 240u - x, bot - top, T_BG);
        }
        if (end > bot)                                  /* (under the card row: the cells of grid 15 reached row end - 1) */
            lcd_fill(0, bot, 240, end - bot, T_BG);
    }
}
/* (the name a card shows: params.c desc_shown) */
/* The page before HOME as the sound (TIDE_HOME 0), HOME's MORPH page: knob 2, 3 and 4 on the one row under the picture, rows MROW_Y .. + MROW_H - 1, in three fixed
 * columns left to right as the knobs (knob_sets.h KN_X, a set's own): "FLT 2.4k", "RSN 40%", "ECH 30%", the name at the column's left and the value beside it, so the
 * names never move. No knob dots: with them the three do not fit the width. The selected part's values as
 * its cards show them (the morph's blend: card_vv); the knob just turned's name in the accent; ECHO dim while the delay does nothing (h1_echo_why: knob 1's line
 * says why). While SAVE is held (and only then) the row says HOLD SAVE = SAVE PATCH instead. Drawn only when what it shows changes */
static const char *h1_echo_why(void)
{
    return (mods_off & MODS_SENDS) ? "ECHO: SENDS OFF" : !song.g[G_DMIX] ? "ECHO: DELAY MIX 0" : 0;   /* (the line's words whole: no buffer, RAM is tight) */
}
static uint32_t kn_cur(void);                           /* (tide_ui.c: the set the KNOBS row and the multi's name pick) */
static int tide_moves(uint32_t pi);                     /* (tide_ui.c, I4: AUTO TIDE moves part pi's sound now; its trip in words) */
static void tide_trip_short(char *l);
static uint8_t tide_rail_to(void);                      /* (tide_ui.c: the end the running glide goes to, for the rail: 1 A, 2 B) */
static int tide_sound_moved(uint32_t pi);               /* (tide_ui.c: part pi sounds other than its Original) */
/* knob 1's line on MORPH and AUTO TIDE says how to get back while a part the rail shows sounds other than its
 * Original and nothing more important has the line's end (the trip, the echo's reason, an answer): in the hint colour, as a held SAVE's hint */
#define K1_HOME_HINT "OCT- + K1: ORIGINAL"
static int k1_home_hint(void)
{
    return ((k1_rail & 1u) && tide_sound_moved(0)) || ((k1_rail & 2u) && tide_sound_moved(1));
}
/* the value v of the macro parameter ix (knob_sets.h KN_ID's place) as part t shows it (its card's form; a global as its page shows it), the cutoff's unit short ("2.4k", "880") */
static void h1_fmt(const param_desc_t *d, int32_t v, char *out)
{
    const char *unit;
    param_format(d, v, out, &unit);
    str_cpy(out + str_len(out), str_eq(unit, "Hz") ? "" : str_eq(unit, "kHz") ? "k" : unit, 4);
}
static void h1_val(uint32_t ix, const track_t *t, int32_t v, char *out)
{
    h1_fmt(ix < KN_NP ? track_desc(t, KN_ID[ix]) : glob_desc(KN_ID[ix]), v, out);
}
/* b21: a WAVE part's K4, WARP AMOUNT (morph.c h1_wrp), as its card shows it */
static void h1_wval(const track_t *t, char *out) { h1_fmt(track_desc(t, P_E2), card_vv(&t->p[P_E2]), out); }
/* .. its column's left end: the set's K4 place, or as far left as WRP and its widest value (127's) need to end by x 237 (a fixed place: the name never moves) */
static int32_t h1_wrp_x(uint32_t set, const track_t *t)
{
    char b[PV_LEN + 4];
    int32_t lim;
    h1_fmt(track_desc(t, P_E2), 127, b);
    lim = 237 - text_w(&AF_S, "WRP") - 5 - text_w(&AF_S, b);
    return KN_X[set][2] < lim ? KN_X[set][2] : lim;
}
#if TIDE_HOME
#include "ui_home.c"            /* HOME as the sound (b22) */
#else
static void morph_row(void)
{
    static char last[24];
    char key[24], v[PV_LEN + 4];
    const int hint = ui.save_t0 != 0u, dim = h1_echo_why() != 0;
    const int32_t ty = UT_TY(S, MROW_BASE);             /* (the row's label baseline: the face's box, descenders included, ends on the canvas's last row) */
    const uint32_t set = kn_cur();
    const int wrp = h1_wrp(TSEL);                       /* (b21: the selected part on WAVE: K4's column is WRP, WARP AMOUNT) */
    uint32_t i, ix;
    int32_t nv[3];
    for (i = 0; i < 3u; i++) {                          /* (each knob's first parameter: the selected part's, as its card shows it; a global's as it is) */
        ix = KN_E[set][i][0].ix;
        nv[i] = i == 2u && wrp ? card_vv(&TSEL->p[P_E2]) : ix < KN_NP ? card_vv(&TSEL->p[KN_ID[ix]]) : song.g[KN_ID[ix]];
    }
    key[0] = (char)('a' + hint);
    key[1] = (char)('a' + (ui.hot_t ? ui.hot_col % 4u : 4u));
    key[2] = (char)('a' + dim);
    key[3] = (char)('a' + ux.pal % 26u);
    key[4] = (char)('a' + set);
    key[5] = (char)('a' + wrp);
    key[6] = 0;
    for (i = 0; i < 3u; i++) {
        fmt_int(key + str_len(key), nv[i]);             /* (each -64..127: the key fits) */
        str_cpy(key + str_len(key), ",", 2);
    }
    if (!ui.force && str_eq(key, last))
        return;
    str_cpy(last, key, sizeof last);
    cv_begin(240, MROW_H, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    if (hint)
        cv_text_in(0, ty, 240, &AF_S, "HOLD SAVE = SAVE PATCH", T_DIM, T_BG);
    else
        for (i = 0; i < 3u; i++) {
            const int w = i == 2u && wrp;
            const char *nm = w ? "WRP" : KN_L[set][i];
            ix = KN_E[set][i][0].ix;
            const int hot = ui.hot_t && ui.hot_col == i + 1u, d = !w && dim && (ix == K_DLY || ix == K_FDB || ix == K_TIM);   /* (a macro led by the echo does nothing while the delay does nothing) */
            if (w)
                h1_fmt(track_desc(TSEL, P_E2), nv[i], v);
            else
                h1_val(ix, TSEL, nv[i], v);
            const int32_t x0 = w ? h1_wrp_x(set, TSEL) : KN_X[set][i];
            cv_text_on(x0, ty, &AF_S, nm, d ? T_DIM : hot ? T_ACCENT : T_TEXT, T_BG);
            cv_text_on(x0 + text_w(&AF_S, nm) + 5, ty, &AF_S, v, d ? T_DIM : VAL(i + 1u), T_BG);   /* (the value in the knob-1 line's colour, beside its name) */
        }
    cv_blit(0, MROW_Y);
}
#endif
/* PARAMETER LOCKS (ui_events.c): ROW STEP PARAM VALUE; at the right of ROW's line the button that acts on the row (+ ADD says it on its own row) */
static void ev_says(const char *s)
{
    k1_after_next = s;
    k1_after_col = T_MID;
    k1_after_r = 1;
}
static void cols_events(char *val)
{
    const char *unit;
    const track_t *t = TSEL;
    uint16_t rw[EV_ROWS];
    uint32_t n, c = ev_cur(rw, &n), r = ev_row(n), k = c >> 8, step, id;
    int16_t v;
    char nm[32];
    const param_desc_t *d;
    if (k == EVK_TOP) {                            /* PLAY: the counts, PLAY ON / OFF (OCT+: CLEAR) */
        if (motion_count(t))
            ev_says("[OCT+] CLEAR");
        draw_column(0, "ROW", "ALL", "", VAL(0u), -1, ICON_AUTO);
        fmt_int(val, (int32_t)(motion_count(t) - motion_lock_count(t)));
        draw_column(1, "EVENT", val, "", T_MID, -1, ICON_NONE);
        fmt_int(val, (int32_t)motion_lock_count(t));   /* parameter locks (SEQ > STEP: a step held, a knob) */
        draw_column(2, "LOCK", val, "", T_MID, -1, ICON_NONE);
        if (mods_off & MODS_SEQ)                   /* (GLO > MODULES SEQ OFF: no automation plays; the switch is kept, the card is not shown) */
            draw_column_hide(3);
        else {
            if (CARD_SEG_ON) {                     /* (TEMPLATE 9: a switch, the segment line: OFF the left half, ON the right) */
                cell_seg_n = 2;
                cell_seg_i = (uint8_t)(motion_enabled(t) != 0);
            }
            draw_column(3, "PLAY", motion_enabled(t) ? "ON" : "OFF", "", VAL(3u), -1, motion_icon());
            cell_seg_n = cell_seg_i = 0;
        }
        return;
    }
    if (k == EVK_QNT) {                            /* QUANTIZE (1.2): the steps with a NUDGE, QNTZ ON / OFF */
        draw_column(0, "ROW", "QUANTIZE", "", VAL(0u), -1, ICON_AUTO);
        fmt_int(val, (int32_t)ev_nudged(t));
        draw_column(1, "NUDGED", val, "", T_MID, -1, ICON_NONE);
        draw_column(2, "", "", "", T_THEME, -1, ICON_NONE);
        draw_column(3, "QNTZ", t->p[P_SQNT] ? "ON" : "OFF", "", VAL(3u), -1, ICON_QUANTIZE);
        return;
    }
    if (k == EVK_ADD) {
        ev_fix();
        str_cpy(val, "ADD", PV_LEN);
    } else {                                       /* "3/7": the rows between QUANTIZE and + ADD */
        fmt_int(val, (int32_t)r - 1);
        str_cpy(val + str_len(val), "/", 4);
        fmt_int(val + str_len(val), (int32_t)n - 3);
        if (k != EVK_VEL)                          /* (EDIT puts a VEL back to 96, its row stays) */
            ev_says("[EDIT] DELETE");
    }
    step = ev_step_of(c);
    id = k == EVK_REC ? MOTION_TID(&motion.event[c & 0xFFu]) : k == EVK_ADD ? ui.ev_id :
         k == EVK_CHANCE ? EV_CHANCE : k == EVK_RATCH ? EV_RATCH : k == EVK_VEL ? EV_VEL : EV_NUDGE;
    draw_column(0, "ROW", val, "", VAL(0u), -1, ICON_AUTO);
    fmt_int(val, (int32_t)step + 1);
    draw_column(1, "STEP", val, "", k != EVK_ADD || step < (uint32_t)t->p[P_SLEN] ? VAL(1u) : T_DIM, -1, ICON_AUTO);
    if (!ev_id_ok(t, id)) {
        draw_column(2, "PARAM", "--", "", T_DIM, -1, ICON_AUTO);
        draw_column(3, "VALUE", "--", "", T_DIM, -1, ICON_AUTO);
        return;
    }
    ev_dest_name(t, id, nm, 1);                    /* (1.1: the matrix's DEST card name, the same list and the same names as the MATRIX page; the card cuts what does not fit, nothing is shortened) */
    draw_column(2, "PARAM", nm, "", k == EVK_REC || k == EVK_ADD ? VAL(2u) : T_MID, -1, ICON_AUTO);
    if (id == EV_NUDGE) {                          /* a step's NUDGE (1.2): "+3 /16", DIM where it does not play */
        const step_t *cs = &t->step[step % NSTEP];
        int32_t sv = k == EVK_ADD ? ev_sadd(EVK_NUDGE) : step_nudge(cs);
        ev_nudge_fmt(val, sv);
        draw_column(3, "VALUE", val, "/16", k != EVK_ADD && ev_nudge_plays(t, cs) ? VAL(3u) : T_DIM, (sv + 8) * 66,
                    ICON_AUTO);
        return;
    }
    if (id == EV_VEL) {                            /* a step's VEL (1.5): 1..127, DIM where it does not play; */
        const step_t *cs = &t->step[step % NSTEP];  /* + ADD: the rows shown or not */
        int32_t sv = ev_sval(cs, EVK_VEL);
        if (k == EVK_ADD) {
            draw_column(3, "ROWS", ui.ev_vel ? "SHOWN" : "HIDDEN", "", T_DIM, -1, ICON_AUTO);
            return;
        }
        fmt_int(val, sv);
        draw_column(3, "VALUE", val, "", ev_vel_plays(cs) ? VAL(3u) : T_DIM, sv * 1000 / 127, ICON_LEVEL);
        return;
    }
    if (id == EV_CHANCE || id == EV_RATCH) {       /* a step's CHANCE (the die) / RATCH; + ADD: what it adds */
        const step_t *cs = &t->step[step % NSTEP];
        uint32_t sk = ev_skind(id), sv = (uint32_t)(k == EVK_ADD ? ev_sadd(sk) : ev_sval(cs, sk));
        int plays = sk == EVK_CHANCE || (cs->time == ST_NOTE && cs->n);   /* (RATCH does nothing on a
                                                                                        * REST, a TIE, empty: DIM) */
        if (sk == EVK_CHANCE) {
            fmt_int(val, (int32_t)sv);
        } else {
            val[0] = 'x';                          /* x1 .. x4 */
            val[1] = (char)('0' + sv);
            val[2] = 0;
        }
        draw_column(3, "VALUE", val, sk == EVK_CHANCE ? "%" : "", k != EVK_ADD && plays ? VAL(3u) : T_DIM,
                    sk == EVK_CHANCE ? (int32_t)sv * 10 : ((int32_t)sv - 1) * 333, sk == EVK_CHANCE ? ICON_PROB : ICON_X_REPEAT);
        return;
    }
    v = k == EVK_REC ? motion.event[c & 0xFFu].value : motion_base_value(t, id);
    d = lock_desc(t, id);
    param_shown(d, v, val, &unit);
    draw_column(3, k == EVK_ADD ? "VALUE" : (motion.event[c & 0xFFu].param & MOTION_LOCK) ? "LOCK" : "AUTO", val, unit,
                k != EVK_ADD ? VAL(3u) : T_DIM, RATIO(d, enum_rank(d, v)), param_icon(d, v));
}
/* PERFORM (ui_perform.c): MORPH SPACE FILTER DEPTH */
static void cols_perf(void)
{
    if (AREA_ON) {                                 /* TEMPLATE 9 (PERFORM_NEW_LAYOUT_V4): what SELECT does here, after MORPH's value on knob 1's line */
        k1_after_next = "SELECT = BALANCE";
        k1_after_col = ux_mix(T_BASE_P1, T_TEXT, UT_GREY_PCT);
        k1_after_r = 0;
    }
    perf_cards();
    k1_after_next = 0;
}
/* MORPH (fader, ROLL, -, AMOUNT), MORPH SET (SMART ARP PITCH; TARGET is ALGORITHM's BOTH) */
static void cols_morph(char *val)
{
    if (cur_page()->graph == GR_MORPHSET) {
        draw_column(0, "SMART", morph.cfg & MC_WILD ? "WILD" : "ON", "", VAL(0u), -1, ICON_NONE);
        draw_column(1, "ARP", morph.cfg & MC_ARP ? "ON" : "OFF", "", VAL(1u), -1, ICON_NONE);
        draw_column(2, "PITCH", morph.cfg & MC_PIT ? "ON" : "OFF", "", VAL(2u), -1, ICON_NONE);
        draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);   /* (an empty column: KNOB 4 does nothing here) */
        return;
    }
#if TIDE_HOME
    home_names();                                  /* (HOME as the sound: its name and its four knobs, no line and no row of the MORPH page) */
    (void)val;
    home_knobs();
#else
    uint32_t pi = song.sel, f = morph_fader_of(pi);
    if (f == 0u || f == 127u)                      /* the fader: its ends by their letters, between them 1..126 */
        str_cpy(val, f ? "B" : "A", PV_LEN);
    else
        fmt_int(val, (int32_t)f);
    const char *why = h1_echo_why();
    k1_rail = AREA_ON ? (song.both ? 3u : (uint8_t)(1u << pi)) : 0u;   /* the fader(s) as the A-B rail */
    k1_rail_to = AREA_ON && tide_moves(pi) ? tide_rail_to() : 0u;
    static char trip[40];                          /* (static: k1_after_next keeps the pointer past this block; a stack array would be gone by the time the line is drawn) */
    if (AREA_ON && tide_moves(pi) && !(ui.hot_t && ui.hot_col)) {   /* I4: AUTO TIDE moves this part: what it does, at the line's right end (a knob 2..4 just turned keeps its own words) */
        tide_trip_short(trip);
        k1_after_next = trip;
        k1_after_col = T_ACCENT;
        k1_after_r = 1;
    } else
    if (AREA_ON && why) {                            /* ECHO dim, why (at the line's right end; with BOTH the rail shows both parts' faders, no other value here) */
        k1_after_next = why;
        k1_after_col = T_MID;
        k1_after_r = 1;
    } else if (AREA_ON && k1_home_hint()) {          /* away from the Original: how to get back */
        k1_after_next = K1_HOME_HINT;
        k1_after_col = T_DIM;
        k1_after_r = 1;
    } else if (AREA_ON) {                            /* the play position (PART 1, LAYER, STEREO, DUEL, PART 2) */
        k1_after_next = PLS_NAME[play_pos()];
        k1_after_col = T_MID;
        k1_after_r = 1;
    }
    draw_column(0, "MORPH", val, "", VAL(0u), (int32_t)f * 1000 / 127, ICON_MIX);   /* (a plain card, its label, value and bar as every K1 card) */
    k1_after_next = 0;
    k1_rail = 0;
    morph_row();                                   /* (FILTER, RESONANCE, ECHO on one compact row, the waves take the rest) */
#endif
}
#if DUELL_TEST_MODE
/* MENU > SYSTEM > TEST: MORPH and ROLL as the MORPH page's, LOAD MULTI, RESET */
static void cols_test(char *val)
{
    uint32_t pi = song.sel, f = morph_fader_of(pi), mk = test_slot();
    int32_t g;
    if (f == 0u || f == 127u)
        str_cpy(val, f ? "B" : "A", PV_LEN);
    else
        fmt_int(val, (int32_t)f);
    draw_column(0, "MORPH", val, "", VAL(0u), (int32_t)f * 1000 / 127, ICON_MIX);
    g = morph_pending(0);
    draw_column(1, "ROLL", g < 0 ? "<A" : g > 0 ? "B>" : "A<>B", "", g ? T_ACCENT : VAL(1u), -1, ICON_NONE);
    if (mk < MU_SHOWN)
        mu_label(val, mk);
    else
        str_cpy(val, "--", PV_LEN);
    draw_column(2, "LOAD", val, "", mk < MU_SHOWN ? VAL(2u) : T_DIM, -1, ICON_AUTO);
    draw_column(3, "RESET", "--", "", VAL(3u), -1, ICON_AUTO);
}
#endif
/* GLO's MODULES (PROPOSAL_MODULES_PAGE.png): TEMPLATE 8, a 2 x 2 of choice cells ARP, SEQ, SENDS, PART FX with the segment line; ARP and SEQ OFF / ON / KEEPS RUNNING (mods_run_get), SENDS and PART FX OFF / ON */
static void cols_mods(void)
{
    uint32_t c;
    static const char *const L[4] = {"ARP", "SEQ", "SENDS", "PART FX"};
    for (c = 0; c < 4u; c++) {
        const int box = notes_box && c < 2u;             /* (NOTES BOX: both rest, OFF and dim; their switches are kept: ui_knob.c mods_knob says where they went) */
        uint32_t rv = box ? 0u : c < 2u ? mods_run_get(c) : ((mods_off >> c) & 1u) ? 0u : 1u;
        cell_seg_n = c < 2u ? 3u : 2u;
        cell_seg_i = (uint8_t)rv;
        draw_column(c, L[c], rv == 0u ? "OFF" : rv == 1u ? "ON" : "KEEPS RUNNING", "", box ? T_DIM : VAL(c), -1, ICON_AUTO);
        cell_seg_n = cell_seg_i = 0;
    }
}
/* GLOBAL (core.h): K1 SCALE, K2 ROOT, K3 OFF-SCALE SNAP / PLAY, K4 none */
static void cols_scale(char *val)
{
    const char *unit;
    const param_desc_t *ds = &SCALE_D, *dr = &ROOT_D;
    int16_t sv = (int16_t)clamp(scale_g, 0, ds->max), rv = (int16_t)clamp(root_g, 0, dr->max);
    param_format(ds, sv, val, &unit);
    if ((page_over || ui.layer) && text_w(&AF_S, val) > room_scale_card) {   /* QUICK SCALE: a name too wide for the card is whole in the list under it; the card says which one, "3/16" */
        fmt_int(val, sv + 1);
        str_cpy(val + str_len(val), "/", 8u);
        fmt_int(val + str_len(val), (int32_t)ds->max + 1);
    }
    draw_column(0, "SCALE", val, unit, VAL(0u), RATIO(ds, enum_rank(ds, sv)), param_icon(ds, sv));
    param_format(dr, rv, val, &unit);
    if (CARD_SEG_ON && dr->fmt == F_ENUM && dr->max > dr->min) {   /* (TEMPLATE 9: ROOT is a CHOICE of the twelve notes: the segment line) */
        cell_seg_n = (uint8_t)(dr->max - dr->min + 1);
        cell_seg_i = (uint8_t)clamp(enum_rank(dr, rv) - dr->min, 0, dr->max - dr->min);
    }
    draw_column(1, "ROOT", val, unit, VAL(1u), RATIO(dr, enum_rank(dr, rv)), param_icon(dr, rv));
    cell_seg_n = cell_seg_i = 0;
    if (!sv)                                       /* CHROMATIC: every note is in the scale, nothing to snap: no card */
        draw_column_hide(2);
    else {
        if (CARD_SEG_ON) {                         /* (TEMPLATE 9: OFF-SCALE is a CHOICE: the segment line) */
            cell_seg_n = OS_N;
            cell_seg_i = (uint8_t)(offscale_g % OS_N);
        }
        draw_column(2, "OFF-\nSCALE", N_OFFSCALE[offscale_g % OS_N], "", VAL(2u), -1, ICON_AUTO);   /* (OFF-SCALE in two lines, at its hyphen; TEMPLATE 9: one line where it fits, as the picture) */
        cell_seg_n = cell_seg_i = 0;
    }
    draw_column(3, "", "", "", T_THEME, -1, ICON_NONE);
}
/* PATCHES (change list A.9, PATCHES_MULTIS_NEW_LAYOUT_V3): K1 PATCH (the sound's number), K2 TYPE, K3 the star (left) and SAVE (right: the save window), K4 ENGINE */
static void cols_browse(void)
{
    uint32_t total, cur = pl_cursor(&total), k = cur < total ? preset_at(cur) : PL_NONE;
    list_kinds_t o;
    char sl[6];
    if (k != PL_NONE)
        pl_label(sl, k);
    draw_column(0, "PATCH", k != PL_NONE ? sl : "--", "", VAL(0u), cur < total && total > 1u ? (int32_t)(cur * 1000u / (total - 1u)) : -1, ICON_NONE);
    list_kinds(&o);                                /* (TEMPLATE 9: TYPE and ENGINE are CHOICES: the segment line) */
    cell_seg_n = o.n[0];
    cell_seg_i = o.at[0];
    draw_column(1, "TYPE", list_name(list_mode()), "", VAL(1u), -1, ICON_NONE);
    cell_seg_n = o.n[1];
    cell_seg_i = o.at[1];
    draw_column(3, "ENGINE", eng_label(list_engine()), "", VAL(3u), -1, ICON_NONE);
    cell_seg_n = cell_seg_i = 0;
    if (k == PL_NONE)                              /* (the filters leave the sound that plays out: its star all the same, as SAVE is its) */
        k = slot_place(TSEL);
    draw_column(2, "TURN", (const char[2]){(char)(k == PL_NONE ? K3_SAVE : list_fav(k) ? K3_FAV : K3_STAR), 0}, "", VAL(2u), -1, ICON_NONE);   /* (a turn right opens the save window; OCT+ here is the octave, so no OCT+ pill) */
}
/* SLOT, then LOAD SAVE (GO buttons) */
static void cols_pats(void)
{
    uint32_t n = pat_count(), k = pat_pick();
    char tag[4], nm[13];
    pat_label(k, tag, nm);
    {                                              /* U3: the pattern the selected part plays from a slot, on knob 1's line, when the list does not show its star (the picked one is the list's) */
        static char cur_txt[16];
        uint32_t pl = pat_last[song.sel % NTRK], wf = list_first(k, n);
        if (pl && (pl - 1u < wf || pl - 1u >= wf + LR_ROWS)) {
            char t2[4], n2[13];
            pat_label(pl - 1u, t2, n2);
            str_cpy(cur_txt, "LOADED ", sizeof cur_txt);
            str_cpy(cur_txt + 7, t2, sizeof cur_txt - 7);
            k1_after_next = cur_txt;
            k1_after_col = T_ACCENT;
            k1_after_r = 1;
        }
    }
    draw_column(0, "SLOT", tag, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(n > 1u ? n - 1u : 1u), ICON_X_PATTERN);
    draw_act_column(1, "LOAD", T_THEME, ICON_AUTO);
    draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);   /* (SAVE is knob 3) */
    draw_column_hide(3);
}
/* MULTI: SLOT M01..M27, then LOAD SAVE (GO buttons) */
static void cols_slots(char *val)
{
    uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SHOWN;
    int used = project_used(k);
    mu_label(val, k);
    {                                              /* U3: the multi loaded now, on knob 1's line, when the list does not show its star (the picked one is the list's) */
        static char cur_txt[16];
        uint32_t wf = list_first(k, MU_SHOWN), cs = project_cur_slot();
        if (cs >= MU_SHOWN || cs < wf || cs >= wf + LR_ROWS) {
            if (cs < MU_SHOWN) {
                str_cpy(cur_txt, "LOADED ", sizeof cur_txt);
                mu_label(cur_txt + 7, cs);
            } else
                str_cpy(cur_txt, "NOTHING LOADED", sizeof cur_txt);
            k1_after_next = cur_txt;
            k1_after_col = T_ACCENT;
            k1_after_r = 1;
        } else {                                   /* the multi's genre and its place in it ("DUB 2/3"; knob 4 jumps genre: mu_genre_jump) */
            uint32_t f, n, g = mu_group(k, &f, &n);
            str_cpy(cur_txt, g < 6u ? KN_TAG[g] : g == 6u ? "OTHER" : "EMPTY", sizeof cur_txt);
            str_cpy(cur_txt + str_len(cur_txt), " ", 2);
            fmt_int(cur_txt + str_len(cur_txt), (int32_t)(k - f + 1u));
            str_cpy(cur_txt + str_len(cur_txt), "/", 2);
            fmt_int(cur_txt + str_len(cur_txt), (int32_t)n);
            k1_after_next = cur_txt;
            k1_after_col = T_MID;
            k1_after_r = 1;
        }
    }
    draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)k * 1000 / (int32_t)(MU_SHOWN - 1u), ICON_AUTO);
    draw_act_column(1, "LOAD", used ? T_THEME : T_DIM, ICON_AUTO);
    draw_act_column(2, "SAVE", T_THEME, ICON_AUTO);   /* (SAVE is knob 3) */
    draw_column_hide(3);
}
/* FM6: OP, then three of its bytes (ui_fm6op.c) */
static void cols_fop(char *val)
{
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        const char *lb, *u;
        int32_t r;
        uint32_t ic;
        int on;
        if (!fop_ok()) {                             /* (the engine changed before ui_draw left the page) */
            draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
            continue;
        }
        on = fop_card(c, &lb, val, &u, &r, &ic);
        draw_column(c, label_shown(lb), val, u, on ? VAL(c) : T_DIM, r, ic);   /* (COARSE, STAGE, DETUNE) */
    }
}
/* SLOT, then that slot's SRC DST AMT */
static void cols_mod(char *val)
{
    const char *unit;
    const track_t *t = TSEL;
    uint32_t base = mod_page_base(cur_page()), id = MSLOT_ID(base + mod_ui_slot);   /* (MOD: 1..4, MOD 2: 5..8) */
    int32_t s = morph_view(song.sel, id), d = morph_view(song.sel, id + 1u), a = morph_view(song.sel, id + 2u);
    uint8_t mks = s != t->p[id], mkd = d != t->p[id + 1u], mka = a != t->p[id + 2u];   /* (MORPH: the route the fader has,
                                                                                        * the dominant end's; marks) */
    fmt_int(val, (int32_t)(base + mod_ui_slot) + 1);
    draw_column(0, "SLOT", val, "/8", VAL(0u), (int32_t)(base + mod_ui_slot) * 1000 / (NMSLOT - 1u),
                mod_src_icon(MS_OFF));   /* (the mod icon) */
    card_mk_next = mks;
    draw_column(1, "SOURCE", msrc_shown(s), "", s ? VAL(1u) : T_DIM, -1, mod_src_icon(s));
    card_mk_next = mkd;
    /* (a destination this part cannot move now: the DEST card is the selector that changes it, so it stays; the panel's DEST line says it in
     * words. The one card that is not hidden for an inapplicable state: hiding it would lock the slot) */
    draw_column(2, "DEST", mod_dst_name(t, d), "", d && !mod_dst_why(t, d) ? VAL(2u) : T_DIM, -1, mod_dst_icon(t, d));
    param_format(&TP[id + 2u], a, val, &unit);
    card_mk_next = mka;
    draw_column(3, "AMOUNT", val, unit, a ? VAL(3u) : T_DIM, RATIO(&TP[id + 2u], a), mod_src_icon(MS_OFF));
}
static void cols_step(char *val)
{
    static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
    const step_t *st = &seq_steps(TSEL)[ui.cursor];
    char u[8];
    uint32_t cnt = st->n, first = st->note[0];
    if (cnt) {
        note_name(val, first);
        u[0] = 0;
        if (cnt > 1) {
            str_cpy(u, "+", 8);
            fmt_int(u + 1, (int32_t)cnt - 1);
        }
    } else {
        str_cpy(val, "--", 12);
        u[0] = 0;
    }
    {
        static const char *const FLAG_N[4] = {"-", "ACCENT", "SLIDE", "ACCENT\nSLIDE"};
        char sn[8], sl[8];
        fmt_int(sn, (int32_t)ui.cursor + 1);
        str_cpy(sl, "/", 8);
        fmt_int(sl + 1, TSEL->p[P_SLEN]);
        draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
        draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        if (step_on(st)) {                            /* a note: its LEN (1.5, KNOB 3: the TIEs after it) */
            fmt_int(sn, (int32_t)note_len(TSEL, ui.cursor));
            draw_column(2, "LENGTH", sn, "", VAL(2u), -1, icon_for_label("LEN"));   /* (LENGTH; the icon of LEN) */
        } else {
            if (CARD_SEG_ON) {                        /* (TEMPLATE 9: TIME is a CHOICE of three: the segment line) */
                cell_seg_n = 3;
                cell_seg_i = (uint8_t)(st->time % 3u);
            }
            draw_column(2, "TIME", TIME_N[st->time % 3u], "", VAL(2u), -1, ICON_AUTO);
            cell_seg_n = cell_seg_i = 0;
        }
        if (CARD_SEG_ON) {                            /* (TEMPLATE 9: FLAG is a CHOICE of four, -, ACCENT, SLIDE, ACCENT SLIDE: the segment line, as the picture) */
            cell_seg_n = 4;
            cell_seg_i = (uint8_t)((st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u));
        }
        draw_column(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], "",
                    VAL(3u), -1, ICON_AUTO);
        cell_seg_n = cell_seg_i = 0;
    }
}
/* every other page: its cards K1..K4 (page_cards), the columns after them empty */
static void cols_cards(char *val, uint8_t *vis)
{
    uint32_t c;
    uint32_t nvis;
    const char *unit;
    int32_t twin_rt;
    nvis = page_cards(cur_page(), vis);                 /* the cards that show, moved left (K1..Kn); the columns after them stay empty */
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        int32_t vv;
        uint32_t s = c < nvis ? vis[c] : 0xFFu;         /* (the page's slot this column shows) */
        const param_desc_t *d;
        if (s == 0xFFu) {
            draw_column_hide(c);
            continue;
        }
        d = page_desc(cur_page(), s, &vp);
        if (cur_page()->graph == GR_ENGINE && s == 0u) {   /* ENGINE: K1 the engine, then its own controls */
            engine_card(c);
            continue;
        }
        if (cur_page()->graph == GR_TEMPO && s == TEMPO_TAP_SLOT) { /* TAP: the tempo of the taps for 2 s after the last, else TAP (EXT clock: no card) */
            uint32_t n = tempo_tapping();
            if (clock_src()) {
                draw_column_hide(c);
                continue;
            }
            if (n >= 2u)
                fmt_int(val, song.g[G_BPM]);
            else
                str_cpy(val, n ? "1" : "TAP", PV_LEN);
            draw_column(c, "TAP", val, n >= 2u ? "BPM" : "", n ? T_ACCENT : VAL(c), -1, ICON_TEMPO);
            continue;
        }
        if (cur_page()->id[s] == P_DKRATE && duck_off(TSEL)) {   /* DUCK 1/2 K2 with SRC OFF: no card (hidden, as the hide rule) */
            draw_column_hide(c);
            continue;
        }
        if (vp && card_hidden_vp(vp)) {                 /* a card the selection makes inapplicable: not drawn (the knob does nothing); before the blank check: DUCK's K2 with SRC OFF hides with the rest */
            draw_column_hide(c);
            continue;
        }
        if (!d || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        if ((act_cols() >> s) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        if (vp && byp_card(cur_page(), vp)) {           /* DUELL 1.1 BYPASS: the word in place of the value, dim */
            draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), "BYPASS", "", T_DIM, -1, param_icon(d, *vp));
            continue;
        }
        vv = card_vv(vp);                               /* (MORPH: the blended value; the mark) */
        if (vp == &XV(TSEL, X_SPEC))
            vv = (int32_t)wv_spec_of(vv);               /* (WAVE's SPECTRAL: past its list it plays OFF, and says so) */
        param_shown(d, (int16_t)vv, val, &unit);
        char state[12] = "  ";
        if (vp == &song.g[G_CLOCK] && clock_why() && !str_eq(clock_why(), val)) {   /* (an external clock leaves the CLOCK card its whole row, no TEMPO card: only there it has the room; at AUTO on the internal clock the TEMPO card says it) */
            int32_t gx, gy, gw, gh;
            grid_geo(c, &gx, &gy, &gw, &gh);
            if (gw > UT_CARD_W) {
                str_cpy(state + 2, clock_why(), sizeof state - 2u);
                unit = state;
            }
        }
        if (vp && vp == &XV(TSEL, X_STRUM) && vv <= 0) {  /* STRUM 0 is OFF (as TWIN DRIVE's 0) */
            str_cpy(val, "OFF", PV_LEN);
            unit = "";
        }
        card_mot_of(vp);                                /* (a global: never) */
        if (cur_page()->scope == SC_TRACK && cur_page()->graph != GR_MOD && (twin_rt = twin_card(TSEL, vp, d, vv, val, &unit)) != -2) {   /* cloud job H: the TWIN FILTER's own texts and gauges */
            draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), val, unit, VAL(c), twin_rt, param_icon(d, (int16_t)vv));
            continue;
        }
        /* (faded ONLY what a selection makes impossible. A value of 0 is not a reason: CUT's RES and the FLT depths of the
         * universal filter, the delay modulation's RATE at DEPTH 0 and the like are live cards, a zero can be turned up) */
        if (CARD_SEG_ON && d->fmt == F_ENUM && d->names && d->max > d->min) {   /* TEMPLATE 8 (and 9, the ENGINE page: the card template's seg flag): a CHOICE (a list, not a value): its N options and the shown one's place in the knob's order (enum_rank) */
            cell_seg_n = (uint8_t)(d->max - d->min + 1);
            cell_seg_i = (uint8_t)clamp(enum_rank(d, vv) - d->min, 0, d->max - d->min);
        }
        draw_column(c, quick_label(cur_page(), s) ? quick_label(cur_page(), s) : desc_shown(d), val, unit, VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, enum_rank(d, (int16_t)vv)),
                    param_icon(d, (int16_t)vv));   /* (the card's display name; the icon by the stored label) */
        cell_seg_n = cell_seg_i = 0;
    }
}
/* the four columns under the header: the page's own layout (cols_*), else its cards */
static void draw_columns(void)
{
    char val[PV_LEN];                                  /* the pieces' value text and visible cards: one buffer each, passed down */
    uint8_t vis[4];
    (void)motion_mask(song.sel, card_mot_mask);       /* (PLAY OFF: no scan) */
    if (off_module(cur_page()))                        /* its module is OFF in GLO > MODULES: no cards, only the notice (ui_graph.c graph_off) */
        return;
    if (cur_page()->graph == GR_EVENTS) {
        cols_events(val);
        return;
    }
    if (cur_page()->scope == SC_PERF) {
        cols_perf();
        return;
    }
    if (TIDE_PAGE(cur_page())) {                       /* TIDE hook (TIDE, TIDE LIST; tide_ui.c) */
        tide_columns();
        return;
    }
    if (cur_page()->scope == SC_MORPH) {
        cols_morph(val);
        return;
    }
#if DUELL_TEST_MODE
    if (cur_page()->scope == SC_TEST) {
        cols_test(val);
        return;
    }
#endif
    if (cur_page()->scope == SC_MODS) {
        cols_mods();
        return;
    }
    if (cur_page()->scope == SC_SCALE) {
        cols_scale(val);
        return;
    }
    if (cur_page()->graph == GR_BROWSE) {
        cols_browse();
        return;
    }
    if (cur_page()->graph == GR_PATS) {
        cols_pats();
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {
        cols_slots(val);
        return;
    }
    if (fop_page(cur_page()->graph)) {
        cols_fop(val);
        return;
    }
    if (cur_page()->graph == GR_MOD) {
        cols_mod(val);
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        cols_step(val);
        return;
    }
    cols_cards(val, vis);
}


/* The power-on splash (main.c fm1_main, web/emu felucca_web.c): the title block, left-aligned and vertically
 * centred, no panel or frame, in ONE colour (T_TEXT, the theme's text colour; POLICE its own). It is a graphic, the art
 * director's lockup (assets/splash_logo.svg, rasterised at build time to a coverage mask, splash_logo.h), not drawn from a font:
 *     DUELL / MultiMorphing / Bitimbral Synthesizer / by OSCILL/R
 * (the wordmark TIDE over the sea of sines toward the horizon, spl_sea, and one dim credit line). The text is drawn on top:
 * no box, no gap, no halo. Drawn while the
 * synth already runs (audio_init is before it; notes play through it), not by a delay: the first frame at lcd_init, then
 * splash_begin (main.c) and the main loop's ui_draw draw a step every SPL_STEP_MS until SPLASH_MS are over (then the normal
 * screen at once) or any button, key or knob (splash_input, ui_input.c) ends it; MIDI notes never do. MENU > ANIM OFF: the
 * first frame stays still. MENU > SYSTEM > ABOUT shows the same drawing (splash_frame) as its first view, continuously, with no end (ui_menu.c). In the saved palette (settings_init before it). Integer only; three strips of the screen
 * (the mask is clipped to each). While the GUIDE has not been seen (ui.c PREF_GUIDE_SEEN clear: a new unit, an older build's
 * settings) the splash stays GUIDE_SPLASH_MS longer and the GUIDE opens as it ends, by its time or by a key (ui_guide.c) */
#define SPLASH_MS 1200u                             /* how long (any key ends it) */
#define GUIDE_SPLASH_MS 500u                        /* .. longer before the first-start GUIDE */
#define SPL_STEP_MS 66u                             /* one animation step (~15 /s, as the MORPH page's) */
static uint8_t splash_on;
static uint8_t splash_guide;                        /* the GUIDE follows this splash (its bit was clear at splash_begin) */
static uint32_t splash_t0, splash_fr;
/* The lockup (the art director's SVG, rasterised by tools/gen_splash_logo.py into build/gen/splash_logo.h: 4-bit coverage,
 * byte = value << 4 | (run - 1); 0x0f plus a byte skips 16..271 transparent pixels), blended in T_TEXT over what the strip holds; the strip starts at screen row y0, h rows.
 * No RAM: the run list is walked from its start, only the pixels inside the strip are touched. */
/* the wordmark TIDE, geometric: rectangles and an anti-aliased ring (no font, no bitmap), for the splash and ABOUT */
static uint32_t tide_spl_st;                            /* the splash's animation step (splash_frame) */
static uint8_t tide_spl_credits;                        /* 1: the credits at the bottom (the splash; not ABOUT's first view, nor the first start's GUIDE hint) */
static uint16_t *tide_pp(int32_t x, int32_t y)
{
    y += CV_Y;
    return (uint32_t)x < cv_w && (uint32_t)y < cv_h ? &cv_px[(uint32_t)y * cv_w + (uint32_t)x] : 0;
}
static uint16_t tide_mix(uint16_t q, uint16_t c, int32_t pct)   /* the canvas pixel q toward c (MONO: blends over blends stay gray) */
{
    const uint16_t v = ux_mix(swap16(q), c, pct);
    return swap16(ux.bw ? ux_gray((uint32_t)v >> 11) : v);
}
static void tide_put(int32_t x, int32_t y, uint16_t c, uint32_t a16)   /* blend c over the pixel by a16 / 16 */
{
    uint16_t *q = tide_pp(x, y);
    if (q && a16)
        *q = a16 >= 16u ? swap16(c) : tide_mix(*q, c, (int32_t)(a16 * 100u / 16u));
}
/* the glow of a line whose middle is yc16 (1/16 px) at column x: r px each way, pct at the line, falling off with the square (b22, the front page's look); the rows from
 * end on are left alone (a nearer swell's) */
static void spl_glow(int32_t x, int32_t yc16, int32_t r, uint16_t c, int32_t pct, int32_t end)
{
    int32_t y;
    for (y = (yc16 >> 4) - r; y <= (yc16 >> 4) + r && y < end; y++) {
        const int32_t d = y * 16 + 8 - yc16, a = r * 16 - (d < 0 ? -d : d);
        uint16_t *q = tide_pp(x, y);
        if (q && a > 0)
            *q = tide_mix(*q, c, pct * a / (r * 16) * a / (r * 16));
    }
}
/* the ring ri8 .. ro8 (1/8 px) around (cx8, cy8) over the box x0 .. x1, y0 .. y1 (4 x 4 samples a pixel): the D's bowl */
static void tide_ring(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t cx8, int32_t cy8, int32_t ro8, int32_t ri8, uint16_t c)
{
    int32_t x, y, sx, sy;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++) {
            uint32_t n = 0;
            for (sy = 0; sy < 4; sy++)
                for (sx = 0; sx < 4; sx++) {
                    int32_t dx = x * 8 + sx * 2 + 1 - cx8, dy = y * 8 + sy * 2 + 1 - cy8, d = dx * dx + dy * dy;
                    n += d <= ro8 * ro8 && d >= ri8 * ri8;
                }
            tide_put(x, y, c, n);
        }
}
/* T I D E, cap height h, stroke s, letter gap g, from x, top row y; returns the right edge */
static int32_t tide_word(int32_t x, int32_t y, int32_t h, int32_t s, int32_t g, uint16_t c)
{
    int32_t tw = h * 5 / 6, dw = h * 4 / 5, ew = h * 5 / 8, r = h / 2;
    cv_rect(x, y, tw, s, c);                             /* T */
    cv_rect(x + (tw - s) / 2, y, s, h, c);
    x += tw + g;
    cv_rect(x, y, s, h, c);                              /* I */
    x += s + g;
    cv_rect(x, y, s, h, c);                              /* D: the stem, the bars, the bowl */
    cv_rect(x, y, dw - r, s, c);
    cv_rect(x, y + h - s, dw - r, s, c);
    tide_ring(x + dw - r, y, x + dw, y + h, (x + dw - r) * 8, y * 8 + h * 4, r * 8, (r - s) * 8, c);
    x += dw + g;
    cv_rect(x, y, s, h, c);                              /* E */
    cv_rect(x, y, ew, s, c);
    cv_rect(x, y + (h - s) / 2, ew - s / 2, s, c);
    cv_rect(x, y + h - s, ew, s, c);
    return x + ew;
}
static int32_t tide_word_w(int32_t h, int32_t s, int32_t g) { return h * 5 / 6 + s + h * 4 / 5 + h * 5 / 8 + 3 * g; }
static void splash_logo_draw(int32_t y0, int32_t h)
{
    /* the name TIDE, cut by the water line (the letters under it in part 1's colour, the
     * sea), the sea of wave lines below it (splash_frame), the credits small at the bottom: built on DUELL (OSCILL/R) and Felucca, GPL-3.0. No maker's
     * lockup: nothing reads as made or endorsed by OSCILL/R or M-VAVE. ABOUT's first view leaves the credits out (its key hints sit there; ABOUT carries
     * them in full further down) */
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    const uint32_t m = tide_spl_st * 0x00800000u;
    int32_t H = 50, S = 10, G = 9, w = tide_word_w(H, S, G), x0 = (240 - w) / 2, Y = 40, x, y;
    uint16_t sea = ux_mix(T_BG, pl->c[0], 62), ln = pl->c[0];
    (void)y0; (void)h;
    tide_word(x0, Y, H, S, G, T_TEXT);
    for (x = 0; x < 240; x++) {
        int32_t wy16 = (Y + 33) * 16 + (sine_i((uint32_t)x * 0x02222222u + m) * 28 >> 15), g0 = (T_BG >> 5) & 63, gt = ((T_TEXT >> 5) & 63) - g0;
        uint32_t fade = x < 6 || x >= 234 ? 0u : x < 30 ? (uint32_t)(x - 6) * 16u / 24u : x > 210 ? (uint32_t)(234 - x) * 16u / 24u : 16u;
        for (y = Y; y < Y + H; y++) {                    /* the letters: cut 1 px each side of the line, under it in the sea colour (by their coverage) */
            uint16_t *q = tide_pp(x, y);
            int32_t d = y * 16 + 8 - wy16, ad = d < 0 ? -d : d, a;
            if (!q || swap16(*q) == T_BG || !gt)
                continue;
            a = clamp((((int32_t)((swap16(*q) >> 5) & 63) - g0) * 100) / gt, 0, 100);
            if (fade && ad < 32)
                a = a * clamp(ad - 16, 0, 16) / 16;
            *q = swap16(ux_mix(T_BG, d > 0 ? sea : T_TEXT, a));
        }
        if (!pl->hc)
            spl_glow(x, wy16, 11, ln, (int32_t)(fade * fade * 9u / 32u), 240);
        for (y = (wy16 >> 4) - 1; y <= (wy16 >> 4) + 1 && fade; y++) {   /* the water line, 1.25 px, anti-aliased */
            int32_t lo = wy16 - 10, hi = wy16 + 10, a0 = y * 16, a1 = a0 + 16, cov = (a1 < hi ? a1 : hi) - (a0 > lo ? a0 : lo);
            if (cov > 0)
                tide_put(x, y, ln, (uint32_t)cov * fade / 16u);
        }
    }
    if (tide_spl_credits)                                /* splash "sea": one dim credit line (the full credits stay in ABOUT) */
        cv_text_in(0, 220, 240, &AF_S, "built on DUELL and Felucca  GPL-3.0", T_MID, T_BG);
}
/* MENU > ABOUT's key hints (KNOB 1 scrolls, SELECT goes left and right between its sections; OCT- back, lit) */
static const khint_t ABOUT_KEYS[2] = {{KC_K1, "SCROLL"}, {KC_SELECT, "HEADINGS"}};   /* (DUELL 1.1: SELECT jumps to the next heading: the logo, ABOUT, CREDITS, LICENSES) */
#define ABOUT_KY 206                                   /* ABOUT's legend: the first row's keycap top; the second row 17 px lower (the three hints need 237 px of the 224 a row has, so BACK has its own row, as PAGES_V2_menu.png) */
#define ABOUT_KDY 17
static void about_keys(int32_t y)                      /* SCROLL and HEADINGS on one row, OCT- BACK under it: every word whole */
{
    cv_key_row(8, 232, y, ABOUT_KEYS, 2u, 3u, T_BG);
    cv_key_hint(8, y + ABOUT_KDY, KC_OCTDN, "BACK", 1, T_BG);
}
/* splash "SEA" (tools/splash6.py): under the wordmark a sea of pure sines seen
 * toward the horizon, 13 lines, no fills. Far lines small, close together and dim; near lines long, tall, thicker and bright, crossing each other. Line k of 13
 * (u = k / 12): centre row 122 + 86 u^1.55, amplitude 1.2 + 9.5 u^1.3 px, wavelength 46 + 120 u px, width 1 + 1.5 u px, phase 1.9 k rad; the part 1 colour
 * (sea glass) at the horizon to the part 2 colour (coral) at the front by u^1.2, at strength 0.30 + 0.70 u^0.8; each swell hides what is behind it (drawn
 * front to back: a line only shows above the nearer ones). Both sides fade out over 24 px; rows up to 217. In the loop the near lines roll faster
 * than the far ones (sp). Four of them (lines 3, 6, 9 and 12) are the big swells, about twice as tall and two to three times as fast, and the ones between lie calm at half to
 * three quarters of the recipe's height (the owner, 2026-12-23: "make some of the waves go more than the others"). The constants are the recipe's, computed once: 1/16 px, 2^32 a turn (sine_i). */
static const struct { uint16_t y16, a16; uint32_t dx, ph; uint8_t w16, sp, mix, al; } SPL_SEA[13] = {
    {1952, 15, 93368854u, 0u, 16, 1, 0, 30}, {1981, 18, 76695845u, 1298774024u, 18, 1, 5, 40}, {2038, 68, 65075262u, 2597548047u, 20, 2, 12, 47},
    {2112, 26, 56512728u, 3896322071u, 22, 1, 19, 53}, {2203, 45, 49941480u, 900128798u, 24, 1, 27, 59}, {2306, 150, 44739243u, 2198902822u, 26, 4, 35, 65},
    {2422, 40, 40518559u, 3497676846u, 28, 1, 44, 70}, {2549, 76, 37025580u, 501483573u, 30, 2, 52, 75}, {2686, 218, 34087042u, 1800257597u, 32, 5, 61, 81},
    {2833, 62, 31580642u, 3099031620u, 34, 2, 71, 86}, {2989, 104, 29417584u, 102838348u, 36, 2, 80, 90}, {3154, 240, 27531842u, 1401612372u, 38, 6, 90, 95},
    {3286, 103, 25873297u, 2700386395u, 40, 2, 100, 100}};
#define SPL_SEA_Y1 218                                   /* the sea's last row + 1 (the credit line below it) */
static void spl_sea(uint32_t st, uint16_t c1, uint16_t c2)
{
    const uint32_t t = 478495693u + st * 24606583u;      /* (0.7 rad, then 2 pi in 144 steps of 66 ms: a slow swell, a third of the drawing's speed) */
    const int hc = UI_PALETTES[ux.pal % NPALETTES].hc;   /* (POLICE: two flat colours, no blend: the far half part 1's, the near half part 2's, a pixel drawn whole or not) */
    uint16_t col[13];
    int32_t x, k, far = 0;
    for (k = 0; k < 3; k++) {                            /* (true opposites, as PINK MINT's pink and green, blend to grey mud: every channel swings by half its range or more. Then the far half is part 1's, the near one part 2's) */
        const int32_t d = (k ? c1 >> (k == 1 ? 6 : 0) : c1 >> 11) % 32 - (k ? c2 >> (k == 1 ? 6 : 0) : c2 >> 11) % 32;
        far += d >= 16 || d <= -16;
    }
    for (k = 0; k < 13; k++)
        col[k] = hc ? (k < 7 ? c1 : c2) : far == 3 ? (k < 6 ? c1 : c2) : ux_mix(c1, c2, SPL_SEA[k].mix);
    for (x = 0; x < 240; x++) {
        const int32_t e = x < 239 - x ? x : 239 - x, f = e < 24 ? e : 24;   /* the sides fade over 24 px */
        int32_t cov = SPL_SEA_Y1 * 16;                    /* rows from here down are hidden by a nearer swell */
        if (!f)
            continue;
        for (k = 12; k >= 0; k--) {                      /* front to back */
            const int32_t yc = SPL_SEA[k].y16 + (sine_i((uint32_t)x * SPL_SEA[k].dx + SPL_SEA[k].ph - SPL_SEA[k].sp * t) * SPL_SEA[k].a16 >> 15);
            const int32_t lo = yc - SPL_SEA[k].w16 / 2, hi0 = lo + SPL_SEA[k].w16, hi = hi0 < cov ? hi0 : cov;
            int32_t y;
            if (!hc)                                      /* every line glows, the nearer the wider */
                spl_glow(x, yc, 4 + k * 7 / 12, col[k], (40 + k * 3) * f / 24 * f / 24, (cov + 15) >> 4);
            for (y = lo >> 4; lo < hi && y <= (hi - 1) >> 4; y++) {
                const int32_t a0 = y * 16, a1 = a0 + 16, c = (a1 < hi ? a1 : hi) - (a0 > lo ? a0 : lo);
                if (hc ? c >= 8 && f >= 12 : c > 0)
                    tide_put(x, y, col[k], hc ? 16u : (uint32_t)(c * (100 + SPL_SEA[k].al) * f) / 4800u);
            }
            if (!hc && k > 6 && yc < cov)                 /* .. and the near ones are white-hot in the middle, as a neon tube */
                tide_put(x, yc >> 4, T_TEXT, (uint32_t)((k - 6) * f) / 20u);
            cov = lo < cov ? lo : cov;
        }
    }
}
/* hint_y: 0 the splash; else the screen row of MENU > ABOUT's key hints (about_keys), drawn on top of the last strip */
static void splash_frame(uint32_t st, int32_t hint_y)
{
    static const int32_t EDGE[4] = {0, 106, 196, 240};   /* the strips: no text row lies across an edge (the wordmark, the sea, the credits) */
    const ui_pal_t *pl = &UI_PALETTES[ux.pal % NPALETTES];
    uint32_t band;
    tide_spl_st = st;
    tide_spl_credits = (uint8_t)(!hint_y && !splash_guide);   /* (ABOUT's key hints and the first start's GUIDE hint have those rows) */
    for (band = 0; band < 3u; band++) {
        int32_t y0 = EDGE[band], h = EDGE[band + 1] - y0;
        CV_BANDS(h) { /* (the strip may be taller than a canvas band: drawn once for each) */
            cv_begin(240, (uint32_t)h, T_BG);
            cv_oy = -y0;
            if (y0 + cv_by + (int32_t)cv_h > 108 && y0 + cv_by < SPL_SEA_Y1)   /* (the bands that hold the sea) */
                spl_sea(st, pl->c[0], pl->c[2]);
            cv_oy = -y0;
            splash_logo_draw(y0, h);                        /* (the lockup, on top of the unbroken lines) */
            if (hint_y && hint_y >= y0 && hint_y < y0 + h)
                about_keys(hint_y);
            if (!hint_y && splash_guide && y0 == EDGE[2]) {     /* DUELL 1.1: the first start only: a small hint under the DUELL text (LOGO_SCREENS_V1.png), OCT + goes on, HOME skips */
                static const khint_t FIRST[2] = {{KC_OCTUP, "NEXT"}, {KC_HOME, "SKIP"}};
                cv_text(8, 199, &AF_S, "GUIDE FOR YOUR FIRST START", T_MID);
                cv_key_row(8, 232, 217, FIRST, 2u, 3u, T_BG);
            }
            cv_oy = 0;
            cv_blit(0, (uint32_t)y0);
        }
    }
    lcd_sync();
}
static void draw_splash(void) { splash_frame(0, 0); }  /* the first frame, at lcd_init (main.c, felucca_web.c) */
static void splash_begin(void)                      /* the synth runs: the splash proper starts (main.c, felucca_web.c) */
{
    splash_on = 1;
    splash_guide = (uint8_t)!guide_seen();
    splash_t0 = fm1_ms;
    splash_fr = 0;
}
static void splash_end(void)                        /* the UI takes the screen: all of it drawn again */
{   /* no whole-screen fill here: it would blank the panel (~77 ms of
     * SPI at 12 MHz), the page would come a frame later and draw_frame fill the body AGAIN: splash -> blank screen -> page. Instead the page is drawn over
     * the splash in the same frame (ui_draw below): the header and footer strips land straight on it, the body is filled once by draw_frame (ui.force 1) */
    splash_on = 0;
    kb_boot_hold = 0;
    ui_redraw();
    if (splash_guide) {                             /* the first-start GUIDE */
        splash_guide = 0;
        guide_open(0);
    }
}
static void splash_draw(void)                       /* ui_draw while it is up: a step when due, the end when over */
{
    uint32_t st;
    if (kb_boot_hold && fm1_ms - splash_t0 >= 100u)  /* (#137: the keys are silent for the first 0.1 s only) */
        kb_boot_hold = 0;
    if (fm1_ms - splash_t0 >= (splash_guide ? 60000u : SPLASH_MS)) {   /* (the first start waits for OCT + or HOME, 60 s at most) */
        splash_end();
        return;
    }
    st = (ui_prefs & PREF_ANIM_OFF) ? 0u : (fm1_ms - splash_t0) / SPL_STEP_MS;
    if (st == splash_fr)
        return;
    splash_fr = st;
    splash_frame(st, 0);
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything, the menu and the dialogs too */
static void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    body_clear();
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "STARTS IN", T_TEXT, 1);   /* (the title, UPDATE MODE, is the header's) */
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    {   /* the two keycaps held, and what letting go does */
        int32_t w = kc_w(KC_OCTDN) + 3 + kh_ink(KC_OCTUP, "LET GO TO CANCEL"), x = HALF_UP(240 - w);
        CV_BANDS(KC_H + 6) {
            cv_begin(240, KC_H + 6, T_BG);                  /* (S 15's word is 19 rows high: the strip holds it whole, the keycaps stay on row 150) */
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(3), "update-mode keys centred");
            x = cv_keycap(x, 3, KC_OCTDN, T_KEY, T_KINK, T_BG) + 3;
            cv_key_hint(x, 3, KC_OCTUP, "LET GO TO CANCEL", 1, T_BG);
            cv_blit(0, 147);
        }
        lcd_sync();
    }
    ui.force = 0;
}

/* the count-in (seq.c, MENU > COUNT-IN; 1.1, Discussion #131): over the page until the sequencer starts. Its bar's four
 * beats counted down, 4 3 2 1, in four cells (the beat now filled THEME, those gone dim), with 2 BARS which bar it is;
 * PLAY stops it. Drawn again on each beat (seq.c's state; the header stays live) */
#define CI_Y 88                                       /* the cells: 4 x 48 px, 8 px apart, 72 tall */
#define CI_H 72
static void draw_countin(void)
{
    static uint32_t shown;
    uint32_t total = cin_total, e = total - cin_left, j, sig = total * 64u + e + 1u;
    char sub[16];
    if (!ui.force && shown == sig)
        return;
    shown = sig;
    body_clear();
    ui.head_sig = ~0u;
    if (total > 4u) {
        str_cpy(sub, "BAR 1 OF 2", sizeof sub);
        sub[4] = (char)('1' + e / 4u % 9u);
        sub[9] = (char)('0' + total / 4u % 10u);
    } else
        str_cpy(sub, "1 BAR", sizeof sub);
    draw_text_box(0, 56, 240, &AF_S, sub, T_MID, 1);   /* (the title, COUNT-IN, is the header's) */
    CV_BANDS(CI_H) {
        cv_begin(216, CI_H, T_BG);
        for (j = 0; j < 4u; j++) {
            int32_t x = (int32_t)j * 56;
            char d[2] = {(char)('4' - j), 0};
            int now = j == e % 4u, gone = j < e % 4u;
            uint16_t fill = now ? T_THEME : T_BG;
            { CV_HL(x, 0, 48, CI_H); cv_rrect(x, 0, 48, CI_H, 8, fill, T_BG); }
            GFX_HOOK_ALIGN(x, 0, x + 48, CI_H, AL_HV, "count-in beat centred in its cell");
            cv_text_in(x, CAP_IN(L, CI_H), 48, &AF_L, d, now ? T_INK : gone ? T_DIM : T_TEXT, fill);
        }
        cv_blit(12, CI_Y);
    }
    draw_text_box(0, CI_Y + CI_H + 14, 240, &AF_S, "RECORDING STARTS AFTER 1", T_MID, 1);
    {   /* PLAY stops it */
        int32_t x = HALF_UP(240 - kh_ink(KC_PLAY, "STOP"));
        CV_BANDS(KC_H + 6) {
            cv_begin(240, KC_H + 6, T_BG);                  /* (as UPDATE MODE's strip, the keycap stays on row 207) */
            GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "count-in key centred");
            cv_key_hint(x, 3, KC_PLAY, "STOP", 1, T_BG);
            cv_blit(0, 204);
        }
        lcd_sync();
    }
    ui.force = 0;
}

/* the OCT- / OCT+ dialog: what it does (ui.confirm, ui.confirm_trk) on two lines, on a surface */
#define DLG_X 16
#define DLG_Y 62
#define DLG_W 208
#define DLG_H 116
static void confirm_text(char *a, char *b)          /* a, b hold 32 */
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR PART 1?", 32);
        a[11] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_PSLOT:                                  /* PATTERNS and MULTIS, SAVE over what the slot holds, by knob 3 or with SAVE held: "OVERWRITE P01 DUB CHORD?", as a sound's dialog (below) */
    case CF_HOLD_PSLOT:
    case CF_OVR_PROJ:
    case CF_HOLD_MULTI: {
        char tag[4];
        if (ui.confirm == CF_OVR_PSLOT || ui.confirm == CF_HOLD_PSLOT) {
            pat_label(k % PS_SLOTS, tag, b);
        } else {
            mu_label(tag, k % MU_SHOWN);
            project_name(k % MU_SHOWN, b);              /* ("" none) */
        }
        str_cpy(a, "OVERWRITE ", 24);
        str_cpy(a + str_len(a), tag, 4);
        str_cpy(a + str_len(a), b[0] ? " " : "", 2);
        str_cpy(a + str_len(a), b, 13);
        str_cpy(a + str_len(a), "?", 2);
        if (b[0] && text_w(&AF_M, a) > DLG_W)
            str_cpy(a + 10 + str_len(tag), "?", 2);     /* (a name too wide for the card has the second line to itself) */
        else
            b[0] = 0;
        break;
    }
    case CF_INIT_SOUND:                                 /* (MENU > AUDIO: the selected part's sound) */
        str_cpy(a, "INITIALIZE SOUND?", 24);
        str_cpy(b, "PART 1", 32);
        b[5] = (char)('1' + k % NTRK);
        break;
    case CF_CLEAR_LEARN:                                /* MENU > MIDI: every CC MIDI LEARN gave a knob */
        str_cpy(a, "CLEAR LEARNED?", 32);
        fmt_int(b, (int32_t)ml_count());
        str_cpy(b + str_len(b), " CC", 4);
        break;
    case CF_SAVE_OVER: {                                /* SAVE held: the sound as a new one, or over a saved one (ui_knob.c patch_save_ask; K1 picks the U place) */
        char n[2][13], l[6], src[13];
        if (k >= 2u) {                                  /* both parts, each its own place */
            uint32_t i;
            str_cpy(a, "SAVE BOTH SOUNDS?", 32);
            b[0] = 0;
            for (i = 0; i < 2u; i++) {
                own_label(l, slot_both(i));
                str_cpy(b + str_len(b), i ? " + " : "", 4);
                str_cpy(b + str_len(b), l, 6);
            }
            break;
        }
        sl_name(ui.svs % UP_SLOTS, n[0]);
        own_label(l, ui.svs % UP_SLOTS);
        if (save_nm[0])
            str_cpy(src, save_nm, sizeof src);           /* RENAME (K2) */
        else
            sound_name(&trk[k], src);
        if (!up_used(ui.svs % UP_SLOTS)) {
            str_cpy(a, "SAVE AS ", 32);
            str_cpy(a + str_len(a), l, 6);
            str_cpy(a + str_len(a), "?", 2);
            str_cpy(b, src, 14);
            break;
        }
        str_cpy(a, "OVERWRITE ", 32);
        str_cpy(a + str_len(a), l, 6);
        str_cpy(a + str_len(a), " ", 2);
        str_cpy(a + str_len(a), n[0], 14);
        str_cpy(a + str_len(a), "?", 2);
        str_cpy(b, "WITH ", 32);
        str_cpy(b + str_len(b), src, 14);
        break;
    }
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR PARAMETER LOCKS?", 32);     /* (the part on the second line: "CLEAR PART 2 PARAMETER LOCKS?" is wider than the dialog) */
        str_cpy(b, "PART 1", 32); b[5] = (char)('1' + k % NTRK);
        break;
    case CF_RESTORE_ALL:                            /* MENU > SYSTEM: every saved sound deleted, the factory sounds stay */
        str_cpy(a, "DELETE ALL MY SOUNDS?", 32);
        str_cpy(b, "SAVED SOUNDS ARE LOST", 32);
        break;
    case CF_LOAD_PAT: {
        char tag[4];
        str_cpy(a, "REPLACE PART 1 SEQUENCE?", 32);
        a[13] = (char)('1' + k % NTRK);
        pat_label(pat_pick(), tag, b);               /* with the slot picked ("MELODY", "SAVED") */
        {
            char nm[13];
            str_cpy(nm, b, sizeof nm);
            str_cpy(b, tag, 24);
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), nm, 24 - str_len(b));
        }
        break;
    }
    default:
        str_cpy(a, "CLEAR PART 1 SEQUENCE?", 32);     /* the header is hidden (the part is "PART n" everywhere) */
        a[11] = (char)('1' + k % NTRK);
        break;
    }
}
/* MENU > SYSTEM > ERASE DATA's dialog: exactly what goes and what stays, then NO / YES as every dialog. At the floor (S 15) the same words take five lines of at most 200 px on a card 224 px wide
 * (x 8 .. 231); the card is 188 rows high, the canvas holds 124: two strips (a single strip would cut at row 143 and lose the NO / YES buttons) */
static const char *const ERASE_LINES[5] = {"SETTINGS, FAVORITES,", "AUTOSAVE, PATCHES, MULTIS,", "PATTERNS, TABLES, FM6 BANK.",
                                           "FACTORY SOUNDS COME BACK.", "THIS CANNOT BE UNDONE."};   /* (the FM6 voice bank and the three user wave tables are erased too: named) */
#define ERASE_X 8
#define ERASE_W 224
#define ERASE_H 188
#define ERASE_BY 150
#define ERASE_STRIP 100
static void draw_confirm_erase(void)
{
    const char *const *L = ERASE_LINES;
    const int32_t H = ERASE_H, BY = ERASE_BY, W = ERASE_W;
    uint32_t i, strip;
    body_clear();
    ui.head_sig = ~0u;
    for (strip = 0; strip < 2u; strip++) {
        const int32_t y0 = strip ? ERASE_STRIP : 0;
        CV_BANDS(strip ? (uint32_t)(H - ERASE_STRIP) : (uint32_t)ERASE_STRIP) {
            cv_begin((uint32_t)W, strip ? (uint32_t)(H - ERASE_STRIP) : (uint32_t)ERASE_STRIP, T_BG);
            cv_oy = -y0;
            GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog icon centred");
            /* (DUELL 1.1: no warning triangle: the words say it) */
            GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog question centred");
            cv_text_in(0, 20, W, &AF_M, "ERASE ALL MY DATA?", T_TEXT, T_BG);
            for (i = 0; i < 5u; i++) {
                GFX_HOOK_ALIGN(0, 0, W, 0, AL_H, "dialog detail centred");
                cv_text_in(0, 46 + (int32_t)i * 17, W, &AF_S, L[i], i == 4u ? T_ACCENT : T_MID, T_BG);
            }
            GFX_HOOK_ALIGN(16, BY, 106, BY + 26, AL_HV | AL_N(2), "dialog button NO");
            cv_key_hint(16 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), BY + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);
            { CV_HL(118, BY, 90, 26); cv_rrect(118, BY, 90, 26, 6, T_THEME, T_BG);    /* OCT+: YES */ }
            {
                int32_t x = 118 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
                GFX_HOOK_ALIGN(118, BY, 208, BY + 26, AL_HV | AL_N(2), "dialog button YES");
                x = cv_keycap(x, BY + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
                cv_text_on(x + KH_GAP, BY + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);   /* (the capitals centred on the pill) */
            }
            cv_oy = 0;
            cv_blit(ERASE_X, (uint32_t)(H_HEAD + 6 + y0));
        }
    }
}
static void draw_confirm(void)
{
    char a[32], b[32];
    const aafont_t *tf = &AF_M;
    int hint = ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u;   /* the slot picker's hint line (K1) */
    int32_t dh = hint ? 22 : 0, by = 80 + dh;
    b[0] = 0;
    if (ui.confirm == CF_ERASE_ALL) {
        draw_confirm_erase();
        return;
    }
    confirm_text(a, b);
    body_clear();
    ui.head_sig = ~0u;
    CV_BANDS(DLG_H + dh) {
        cv_begin(DLG_W, DLG_H + dh, T_BG);                /* a SURF card: warning, the question, the detail, two buttons */
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog icon centred");
        /* (DUELL 1.1: no icon above the question) */
        if (text_w(tf, a) > DLG_W - 16)
            tf = &AF_S;
        GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog question centred");
        cv_text_in(0, 34, DLG_W, tf, a, T_TEXT, T_BG);
        if (ui.confirm == CF_SAVE_OVER)
            TIDE_SAVE_NOTE(DLG_W);                          /* (SAVE after JOURNEY: what it stores, in the card's empty top) */
        if (b[0]) {
            char f[32];
            text_fit(f, sizeof f, b, &AF_M, DLG_W - 16);    /* a name: free text (M: what is selected, as the question) */
            GFX_HOOK_ALIGN(0, 0, DLG_W, 0, AL_H, "dialog detail centred");
            cv_text_flags(ink_in(&AF_M, f, DLG_W), 55, &AF_M, f, T_MID, T_BG, 8u | (f[str_len(f) - 1u] == ELLIPSIS));
        }
        if (hint) {                                       /* SAVE held: K1 picks the slot the sound goes to */
            GFX_HOOK_ALIGN(0, 78, DLG_W, 78 + KC_H, AL_H | AL_N(4), "dialog hint centred");
            int32_t w1 = kh_ink(KC_K1, "OTHER SLOT"), w2 = kh_ink(KC_K2, "RENAME"), x0 = HALF_UP(DLG_W - (w1 + 14 + w2)) - 1;   /* (the ink's centre on the dialog's: the keycaps' side margins) K1 OTHER SLOT, K2 RENAME */
            cv_key_hint(x0, 78, KC_K1, "OTHER SLOT", 1, T_BG);
            cv_key_hint(x0 + w1 + 14, 78, KC_K2, "RENAME", 1, T_BG);
        }
        GFX_HOOK_ALIGN(10, by, 100, by + 26, AL_HV | AL_N(2), "dialog button NO");
        cv_key_hint(10 + HALF_UP(90 - kh_ink(KC_OCTDN, "NO")), by + HALF_UP(26 - KC_H), KC_OCTDN, "NO", 1, T_BG);   /* (ink centred) */
        { CV_HL(108, by, 90, 26); cv_rrect(108, by, 90, 26, 6, T_THEME, T_BG);    /* OCT+: YES (on the THEME fill: an INK keycap, THEME label) */ }
        {
            int32_t x = 108 + HALF_UP(90 - kh_ink(KC_OCTUP, "YES"));
            GFX_HOOK_ALIGN(108, by, 198, by + 26, AL_HV | AL_N(2), "dialog button YES");
            x = cv_keycap(x, by + HALF_UP(26 - KC_H), KC_OCTUP, T_INK, T_THEME, T_THEME);
            cv_text_on(x + KH_GAP, by + HALF_UP(26 - KC_H) - 3, &AF_S, "YES", T_INK, T_THEME);   /* (the capitals centred on the pill) */
        }
        cv_blit(DLG_X, DLG_Y);
    }
}

static void ui_draw_page(uint32_t counting);
static void draw_foot(void);
static void draw_oct_page(void)
{
    static int32_t shown = 99;
    int32_t o = song.octave, i;
    if (ui.force || o != shown) {
        char b[4];
        shown = o;
        b[0] = o > 0 ? '+' : o < 0 ? '-' : '0';
        b[1] = o ? (char)('0' + (o < 0 ? -o : o)) : 0;
        b[2] = 0;
        CV_BANDS(124) {
            cv_begin(240, 124, T_BG);
            cv_text_in(0, 16, 240, &AF_B, b, T_TEXT, T_BG);
            cv_blit(0, H_HEAD);
        }
        cv_begin(240, (uint32_t)(Y_FOOT - H_HEAD - 124), T_BG);
        for (i = -3; i <= 3; i++) {                     /* the seven octaves, the one now larger and white */
            int32_t cx = 120 + i * 18, cy = 28;
            if (i == o)
                cv_rrect(cx - 5, cy - 5, 10, 10, 5, T_TEXT, T_BG);
            else
                cv_rrect(cx - 4, cy - 4, 8, 8, 4, T_DIM, T_BG);
        }
        cv_blit(0, H_HEAD + 124);
    }
    draw_head();
    draw_foot();
    ui.force = 0;
}
static void ui_draw(void)
{
    static uint8_t counting;
    if (pal_q.due && fm1_ms - pal_q.t >= 100u) {       /* (MENU > COLOR's theme: at most every 100 ms, the first step at once, the last always: ui.c pal_q) */
        pal_q.due = 0;
        pal_q.t = fm1_ms;
        palette_set(settings.palette % NPALETTES);
        ui_redraw();
    }
    /* the theme follows the selected part (SPEC 5a), its MORPH fader (colour A -> B), LAYER mode and a GLOBAL page: the third colour (cheap: only on a change). A quick layer over
     * a global page and PERFORM are per part: the part's colours */
    {   /* a fader moved (MORPH, a modulated fader) shifts the part colour A -> B only: the page is drawn again WITHOUT the BG fill (ui_refresh); the part, the layer or a GLOBAL page changing the background fills as before */
        uint8_t keep = (uint8_t)(ux.part == (song.sel & 1u) && ux.layer == (uint8_t)(duell_mode_req == DM_LAYER) && ux.glob == (uint8_t)(screen_global() != 0));
        uint16_t bg0 = ux.bg;
        uint32_t f0 = TIDE_THEME_F(morph_fader_of(0)), f1 = TIDE_THEME_F(morph_fader_of(1));
        if (!mv_due()) {                                /* (the faders' colour follows on the frame that
                                                         * brings a new picture (mv_clock, below), so a turn of knob 1 redraws the page with the waves' own redraw, not on top of
                                                         * it every frame: the page whole is 55,680 px over the 12 MHz SPI, about 74 ms. The waves take this colour too, ui_scope.c) */
            f0 = ux.fader[0];
            f1 = ux.fader[1];
        }
        if (theme_follow(song.sel, f0, f1, duell_mode_req == DM_LAYER, screen_global())) {
            if (keep && bg0 == ux.bg)
                ui_refresh();
            else
                ui_redraw();
        }
    }
    ui.frame++;
    mv_clock();                                         /* (the MORPH page's picture clock: ui_graph.c) */
    {   /* the OCTAVE page began or ended: the page under it is drawn whole again */
        static uint8_t oct_was;
        uint8_t on = (uint8_t)oct_show_on();
        if (on != oct_was) {
            oct_was = on;
            ui_redraw();
        }
    }
    if (counting != (uint8_t)seq_counting()) {          /* a count-in began or ended: the page drawn again after it */
        counting = (uint8_t)seq_counting();
        ui_redraw();
    }
    if (!scr_frame())                                   /* MENU > SCREEN OFF: dark (or waking), nothing drawn */
        return;
    if (splash_on) {                                    /* the power-on splash (above): the page waits under it */
        splash_draw();
        if (splash_on)                                  /* (the frame the splash ends draws the page at once, no blank frame between) */
            return;
    }
    ui_draw_page(counting);
    gut_flush();                                        /* the gutters a grid's full redraw left to the end of its pass (gfx.c) */
    scr_shown();
}
static void ui_draw_page(uint32_t counting)
{
    {   /* the PERFORM page (not over a layer, menu or dialog) has its own map rows and a two-line footer hint (Y_GRAPH, H_GRAPH, draw_foot) */
        uint8_t pp = (uint8_t)(ui.perf && cur_page()->scope == SC_PERF && !(ui.layer || ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || oct_show_on() || glo_pg()));
        if (pp != perf_pg) {
            perf_pg = pp;
            ui_redraw();
        }
    }
    {   /* the MIXER (GLO's page, and QUICK GLO over any page) is a grid screen (7): PAGES_V2_glo-a.png; every other layer and screen uses the plain layout */
        uint8_t quiet = !(ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || oct_show_on());
        uint8_t want = perf_pg ? 16u                    /* TEMPLATE 9: the PERFORM page (kept here too, so that the line below does not drop it every frame) */
                     : (ui.layer == LAYER_GLO || (!ui.layer && glo_pg())) && quiet ? 7u
                     : off_layer(ui.layer) && quiet ? 13u   /* QUICK ARP / QUICK SEQ with the module OFF: the notice */
                     : ui.layer == LAYER_SEQ && quiet ? 16u   /* TEMPLATE 9 (QUICK_SEQ_NEW_LAYOUT): knob 1's line, the tools' boxes in the area, three cards */
                     : ui.layer == LAYER_REC && quiet ? 14u   /* TEMPLATE 8 (QUICK_REC_NEW_LAYOUT, block E): four cells CLICK, COUNT, LEVEL, CLEAR, 2 x 2 */
                     : (ui.layer == LAYER_EDIT || ui.layer == LAYER_LFO || ui.layer == LAYER_ENV || ui.layer == LAYER_ARP) && quiet ? 1u : 0u;   /* the four QUICK EDIT layers are template 1 (a group card over four cards) */
        if (want == 16u && (area_cols != 3u || area_two)) {   /* (QUICK SEQ: three one-line cards, DIVISION, SWING, GATE) */
            area_cols = 3u;
            area_two = 0;
            ui_redraw();
        }
        if (want == 14u && ui.layer == LAYER_REC && cell_n != 4u) {   /* (QUICK REC: the four cells always show, knob c in cell c) */
            uint32_t c;
            cell_n = 4u;
            for (c = 0; c < 4u; c++)
                cell_at[c] = (uint8_t)c;
            ui_redraw();
        }
        if (grid_on && grid_on != want && (ui.layer || ui.menu || ui.guide || ui.uboot || ui.confirm || name_on() || counting || ui.perf || oct_show_on() || glo_pg())) {
            grid_on = 0;                                /* (the other screens use the plain layout) */
            ui_redraw();
        }
        if (want && grid_on != want) {
            grid_on = want;
            ui_redraw();
        }
    }
    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (ui.guide) {                                     /* the GUIDE, over the page or the MENU it was opened from (ui_guide.c) */
        guide_draw();
        return;
    }
    if (oct_show_on()) {                                /* DUELL 1.1: the OCTAVE page, over the page and a layer */
        draw_oct_page();
        return;
    }
    if (ui.menu && !ui.confirm) {                       /* (the dialog of one of its rows is drawn over the menu's place, below) */
        draw_menu();
        if (ui.menu != 3 && ui.msg_t && !--ui.msg_t && ui.msg2[0]) {   /* (a message shows in its header; TEST, 3, counts its own) */
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        ui.force = 0;
        return;
    }
    if (counting && !ui.confirm && !name_on()) {        /* the count-in: over the page (and a layer) */
        draw_countin();
        draw_head();
        return;
    }
    if (ui.confirm) {                                   /* the OCT- / OCT+ dialog */
        if (ui.force) {
            draw_confirm();
            ui.force = 0;
        }
        draw_head();                                    /* recording remains visible over confirmations */
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {   /* (a message has its time here too, then CONFIRM) */
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        return;
    }
    if (name_on()) {                                    /* NAME: a user preset's or a project's (ui_name.c) */
        name_draw();
        return;
    }
    if (ui.layer || glo_pg()) {                         /* a layer's map over the page (ui_layer.c); GLO's page is one all the time */
        if (ui.force)
            draw_frame();
        draw_head();
        draw_layer();
        draw_foot();                                    /* (the page's footer, its button and kind in the page's place) */
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    if (!page_visible(ui.page)) {          /* a page the track has not (page_visible): EDIT 1; SHIMMER (the TYPE left SHIM, by the editor, a multi, MIDI): the page before it, REVERB */
        if (notes_box && page_notes(&PAGES[ui.page]))   /* (NOTES went to BOX from outside, the editor or a restored backup: HOME) */
            go_main();
        else
        ui.page = (uint8_t)(PAGES[ui.page].fam == FAM_EDIT && !page_twin_sub(ui.page) ? page_first(FAM_EDIT) : page_next(-1));   /* (cloud job H: TWIN MOD / TWIN CHAIN, TYPE gone to OFF: the page before, TWIN FILTER) */
        if (!ui.perf)                                   /* (PERFORM over it stays: its tap of FX comes back to EDIT 1) */
            page_entered();
    }
    cursor_fix();
    {   /* DUELL 1.1: the pages redrawn as a grid (the picture on top, big values under it) */
        const page_t *gp = cur_page();
        uint8_t g = 0;
        if (!ui.perf && !page_over) {
            uint32_t gk = gp->graph;
            /* DUELL 1.1: every page of four plain cards, with or without a picture, is a grid page; the pages with a layout of their own stay as they are */
            if ((gp->scope == SC_TRACK || gp->scope == SC_ENGINE || gp->scope == SC_STEP) && gk != GR_MOD && gk != GR_ENGINE && gk != GR_USER &&
                gk != GR_TRK && gk != GR_SLCR)
                g = 1;
            if (scope_ops(gp->scope) && scope_ops(gp->scope)->grid)   /* the pages with a controller of their own (ui.c SCOPE_OPS): SCALE 1, MODULES 12 (four lines), SEND FX 9 (text), MORPH 1, MODE 3 */
                g = scope_ops(gp->scope)->grid;
            /* the working pages keep their own arrangement: PATCHES, PATTERNS, MULTIS (the SAVE family), STEP (the piano roll), PARAMETER LOCKS and ARP are not grid pages */
            if (gp->fam == FAM_SAVE || gp->fam == FAM_ARP || gk == GR_ROLL || gk == GR_EVENTS || gk == GR_BROWSE || gk == GR_PATS || gk == GR_SLOTS)
                g = 0;
            if (gp->scope == SC_GLOBAL && gp->fam == FAM_GLO && gk != GR_GLO)
                g = 1;
        }
        if (!ui.perf && !page_over && gp->scope == SC_TRACK && gp->graph == GR_MOD)
            g = 4;
        if (!ui.perf && !page_over && gp->graph == GR_ENGINE)
            g = eng_cells(gp) ? 15 : 5;                 /* (NOISE and GROUND have no picture: cells under the K1 row) */
        if (!ui.perf && !page_over && (area_page(gp) || TIDE_PAGE(gp) || TIDE_WAVE_PAGE(gp)))   /* TIDE hook; TEMPLATE 9 (block C): the AREA pages (over the ARP / list / STEP exceptions above: ARP 1/3, ARP 2/3, PARAMETER LOCKS, SEQUENCER, GLOBAL SCALE, CHORD, PATCHES, MULTIS, PATTERNS) */
            g = 16;
        if (perf_pg)                                    /* TEMPLATE 9: the PERFORM page (PERFORM_NEW_LAYOUT_V4: knob 1's line with SELECT = BALANCE, the 4 x 4 boxes in the area, three cards) */
            g = 16;
        if (!ui.perf && !page_over && cells_page(gp))   /* TEMPLATE 8: the CELL pages, no picture, the cards that show as big cells */
            g = 14;
        if (!ui.perf && !page_over && off_module(gp))   /* (last, over every template): the notice of a switched-off module */
            g = 13;
        {
            static uint8_t list_was;
            int sw = (g == 15 && grid_on == 5) || (g == 5 && grid_on == 15);   /* (K1 turning onto NOISE / GROUND or off them) */
            int moved = (g == 14 || g == 15) && cells_plan(gp);
            if ((g == 16 || g == 5) && area_plan(gp, g))   /* (TEMPLATE 9: the card row's columns or its two-line row changed) */
                moved = 1;
            int lst = g == 15 && ui.hot_t && ui.hot_col == 0u;
            if (g != grid_on) {
                grid_on = g;
                if (sw) {                               /* (the same page in its other layout: the new layout's gaps, then everything drawn over without the body's fill) */
                    eng_gaps();
                    ui_refresh();
                } else
                    ui_redraw();
            } else if (moved)                           /* (a card shows or hides, the cells move: the page drawn whole) */
                ui_redraw();
            if (g == 15 && !lst && list_was)            /* (the engine list over the top cell ended: the cells drawn again, no fill) */
                ui_refresh();
            list_was = (uint8_t)lst;
        }
    }
    if (ui.force)
        draw_frame();
    felucca_dbg.stage = 3;
    draw_head();
    felucca_dbg.stage = 4;
    draw_columns();
    felucca_dbg.stage = 5;
    draw_graph();
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {     /* the second message (ui_notices) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    felucca_dbg.stage = 6;
    draw_foot();
    ui.force = 0;
}
