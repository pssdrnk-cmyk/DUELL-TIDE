/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* What a turn of a knob does: the parameter locks, HOME and MORPH, MODE, PERFORM's balance, TEST, TEMPO, MODULES, SCALE, any page's parameter (edit_param), and OCT- + a knob, the reset. Included by ui_input.c. */
/* ------------------------------------------------- parameter locks --- */
/* While the selected part records (song.rec: the header's REC mark), a panel knob that
 * sets a lockable parameter records a PARAMETER LOCK (motion.c motion_knob_lock, reached through motion_capture, the one place
 * every page's knob edit goes through): stopped, on the step at the cursor; playing, on the step playing now. Record off: the
 * knobs only change the sound. SEQ > PARAMETER LOCKS is the list where a lock is changed, deleted or switched LOCK / AUTO.
 * NUDGE is on PARAMETER LOCKS' NUDGE rows. No step is ever held for a lock */

/* a panel knob's turn is applied between these two (ui_input's knob loop, the layers' knobs): motion.c records a lock when
 * the part records; one undo per knob gesture (OCT- + a PRESETS turn takes the locks back) */
static uint8_t knob_rec_k;                              /* the knob turning (its undo tag) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static void knob_rec_undo(track_t *t)
{
    motion_undo_take(t, 0x100u | knob_rec_k);
}
static void knob_rec_begin(uint32_t k)
{
    uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP);
    knob_rec_k = (uint8_t)k;
    motion_knob_begin(ui.cursor < len ? ui.cursor : NSTEP, knob_rec_undo);
}
static void knob_rec_end(void)
{
    if (motion_knob_end())
        motion_undo_done(TSEL);
}

static void step_edit(uint32_t slot, int32_t steps)
{
    step_t *st = &TSEL->step[ui.cursor];
    uint32_t i;
    switch (slot) {
    case 0:                                               /* STEP: the cursor */
        cursor_move(ui.cursor + steps);
        break;
    case 1:                                               /* NOTE: transpose the step */
        if (!st->n) {
            st->note[0] = last_note;
            st->n = 1;
            st->time = ST_NOTE;
            break;
        }
        for (i = 0; i < st->n; i++)
            st->note[i] = (uint8_t)clamp(st->note[i] + steps, 1, 127);
        st->time = ST_NOTE;
        last_note = st->note[0];
        break;
    case 2:                                               /* TIME; a note's LEN (ui.c note_set_len) */
        if (step_on(st)) {
            uint32_t was = note_len(TSEL, ui.cursor), n;
            step_undo_take(TSEL, 0x2000u);                /* (a knob turned on: one undo, OCT- + a PRESETS turn) */
            n = note_set_len(TSEL, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            motion_undo_done(TSEL);
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n < (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) ? "NOTE AHEAD" : "END OF PATTERN");
            break;
        }
        st->time = (uint8_t)clamp((int32_t)st->time + (steps > 0 ? 1 : -1), ST_NOTE, ST_REST);
        break;
    default: {                                            /* FLAG: - / ACC / SLD / A+S */
        uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
        f = (uint32_t)clamp((int32_t)f + (steps > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(SF_ACCENT | SF_SLIDE)) | (f & 1u ? SF_ACCENT : 0u) | (f & 2u ? SF_SLIDE : 0u));
        break;
    }
    }
}

/* ------------------------------------------------------- MORPH (4b) --- */
/* HOME's MORPH pages (SPEC 3.4, 3.4a, 3.5; morph.c). MORPH: KNOB 1 the fader 0..127 (A .. B), 2 ROLL
 * (a turn left past the detent rolls end A, right end B), 3 nothing (the morph keeps no history),
 * 4 AMOUNT 0..100 %; SAVE held saves the patch (patch_save_ask; a
 * press of SAVE opens the SAVE pages as everywhere). DUELL 1.1's MORPH SET page (KNOB 1 SMART / WILD, 2 ARP, 3 PITCH) has no page row in TIDE (params.c PAGES): TIDE SETTINGS (tide_ui.c) stands in its place;
 * it has no ROLL TYPE row (SMART / WILD: every new End B is rolled MUSIC; the KNOBS row is there) and ARP / PITCH have no row. The stored switches (morph.cfg) and the
 * MIDI messages for them (MQ_SMART, MQ_ARP, MQ_PITCH, morph_act below) remain. The part selection is the morph's TARGET: part_select below. Each control acts on the parts of
 * morph_mask: the selected part, or with BOTH both parts. MIDI's CCs (midi_control.c midi_morph) do the same
 * through the queue morph_poll runs, with the same messages */
#define MORPH_DET 3                                     /* detents a twist needs: one or two are a nudge, nothing (the tests' turn; ROLL fires on one) */
#define MORPH_REST_MS 400u                              /* .. a knob at rest this long: the gesture is over */
/* the gesture of KNOB 2 ROLL (g 0) / PATCHES' KNOB 3 star and SAVE (g 1) / GLO's KNOB 1 MUTE 1 (g 2) / KNOB 2 MUTE 2 (g 3) turned s now: -1 / +1 when it fires (once), 0 not (yet). A nudge below the
 * detent left alone fades (the rest); a reversal starts anew; a gesture that fired swallows its further detents until
 * the knob rests, so one twist is one action however far it turns */
static int32_t gesture_det(uint32_t g, int32_t s, int32_t det)
{
    uint32_t now = fm1_ms;
    if (now - ui.mg.t[g] > MORPH_REST_MS) {             /* rested: a new gesture */
        ui.mg.acc[g] = 0;
        ui.mg.fired[g] = 0;
    } else if (ui.mg.acc[g] && (ui.mg.acc[g] < 0) != (s < 0)) {
        ui.mg.acc[g] = 0;                               /* reversed before the detent: it counts anew */
    }
    ui.mg.t[g] = now;
    if (ui.mg.fired[g])
        return 0;
    ui.mg.acc[g] = (int8_t)clamp(ui.mg.acc[g] + s, -det, det);
    if (ui.mg.acc[g] > -det && ui.mg.acc[g] < det)
        return 0;
    ui.mg.fired[g] = 1;
    ui.mg.acc[g] = 0;
    return s < 0 ? -1 : 1;
}
/* the way a gesture is going (the card shows it): -1 / +1 while it builds up, 0 at rest or once it fired */
static int32_t morph_pending(uint32_t g)
{
    if (fm1_ms - ui.mg.t[g] > MORPH_REST_MS || ui.mg.fired[g] || !ui.mg.acc[g])
        return 0;
    return ui.mg.acc[g] < 0 ? -1 : 1;
}
static void morph_say_end(const char *a, uint32_t e) { ui_say(a, e ? "B" : "A"); }
/* The part selection (three positions with the play mode in the middle, docs/design/PLAY_MODE_SELECT.md): ONE selection, PART 1 /
 * the middle / PART 2. song.sel is the part (0, 1), song.both the middle; with both on, song.sel stays the last single part (the one the edit pages edit). There is no other target state. In the middle the MORPH fader, ROLL, AMOUNT, MORPH SET's settings and the glide act on both parts
 * (morph.c morph_mask / morph_parts, morph_glide.c through the same mask), both parts are highlighted, and the keys play the mode the PLAY MODE row says (duell_mode_req, TIDE SETTINGS):
 * LAYER both parts; STEREO and DUEL the part song.sel names, or with SPLIT set the lower keys part 1 and the upper part 2 (seq.c kb_part). The middle is named after that mode (LAYER, STEREO
 * or DUEL: play_pos). On PART 1 or PART 2 the part plays alone on every key, whatever the row says: the audio's mode is the row's, but LAYER is played as STEREO (seq.c MODE_WANT), so the
 * row keeps LAYER. A change of the mode the audio plays lets every held note go (seq.c mode_apply). The ALGORITHM encoder moves the selection (algo_input): on the BOTH pages (tide.h
 * HOME_BOTH_PAGE: HOME's MORPH, TIDE SETTINGS and AUTO TIDE, and PERFORM) PART 1, the middle, PART 2 from left to right, a detent a step, stopping at the ends; on every other page PART 1 /
 * PART 2 only, the page showing and editing that part alone, and the middle stays set for the BOTH pages (the glide that runs on both runs on). Changing the PLAY MODE row (mode_knob) also
 * puts ALGORITHM in the middle; a MODE CC does not. A learned MORPH TARGET CC (midi_control.c, 0-42 PART 1, 43-85 PART 2, 86-127 the middle) sets the same selection. Stored: the multi's TARGET
 * bit, the project's morph block and the settings byte carry song.both, and a load restores it; a multi that loads with LAYER comes up in the middle (multi.c); the row's mode is saved as ever
 * (settings, multi), nothing of its own for the position */
static void part_select(uint32_t pos)                   /* 0 PART 1, 1 PART 2, 2 the middle (both) */
{
#if TIDE_HOME
    const uint8_t f0 = ui.force;                        /* (HOME glides to its other layout, strip by strip: ui_graph.c hm. No redraw of the whole screen in front of it) */
#endif
    if (pos < 2u)
        track_select(pos);
    song.both = (uint8_t)(pos >= 2u);
    ui_redraw();
#if TIDE_HOME
    if (home_on() && !(ui_prefs & PREF_ANIM_OFF))
        ui.force = f0;
#endif
}
/* docs/design/PLAY_MODE_SELECT.md: on the BOTH pages ALGORITHM is PART 1, the middle, PART 2 (part_select's three positions); the middle
 * selects both parts and is named by the PLAY MODE row: LAYER, STEREO or DUEL. PART 1 / PART 2 play that part alone on every key (seq.c MODE_WANT: LAYER plays as STEREO there) */
static uint32_t play_pos(void)
{
    uint32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    if (!song.both)
        return song.sel ? PLS_P2 : PLS_P1;
    return m == DM_LAYER ? PLS_LAYER : m == DM_STEREO ? PLS_STEREO : PLS_DUEL;
}
static void part_say(void) { ui_message(PLS_NAME[play_pos()]); }
/* an action on the parts of mask its message; from the page or MIDI */
static void morph_act(uint32_t kind, uint32_t mask, uint32_t v, uint32_t pi)
{
    if (kind == MQ_TARGET) {                            /* (a learned MORPH TARGET CC: the part selection) */
        part_select(v);
        part_say();
        return;
    }
    morph_do(kind, mask, v);
    if (kind == MQ_ROLL)
        morph_say_end("ROLLED ", v);
    else if (kind == MQ_SMART)
        ui_message(v ? "SMART ON" : "WILD");
    else if (kind == MQ_ARP)
        ui_message(v ? "ARP ON" : "ARP OFF");
    else if (kind == MQ_PITCH)
        ui_message(v ? "PITCH ON" : "PITCH OFF");
}
static void algo_input(int32_t s)
{
    const page_t *pg = cur_page();
    if (pg->fam == FAM_GLO && page_global(pg)) {        /* GLO (the MIXER first): the selected part still changes (the part every other page and the keys use); the screen stays global, so a message names it */
        uint32_t was = song.sel;
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
        if (song.sel != was)
            ui_message(song.sel ? "PART 2" : "PART 1");
    } else if (page_global(pg) || TIDE_MODE_PG(pg)) {   /* a GLOBAL page edits no part: the selector does nothing there */
        return;
    } else if (HOME_BOTH_PAGE(pg)) {                    /* PART 1, BOTH, PART 2 */
        uint32_t cur = song.both ? 1u : song.sel ? 2u : 0u;
        int32_t nv = clamp((int32_t)cur + (s > 0 ? 1 : -1), 0, 2);
        if ((uint32_t)nv == cur)
            return;
        part_select(nv == 1 ? 2u : nv ? 1u : 0u);
        part_say();
    } else                                              /* the edit pages: PART 1 / PART 2 (BOTH stays for the BOTH pages) */
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
}
#if DUELL_TEST_MODE
static void morph_roll_twist(int32_t s)                 /* ROLL A|B with its twist gesture (plain DUELL's MORPH page K2; TIDE: the TEST page's K2) */
{
    int32_t d = gesture_det(0, s, 1);                   /* (one detent: a roll is instant) */
    if (d)
        morph_act(MQ_ROLL, morph_mask(song.sel), d > 0, song.sel);
}
#endif
/* The page before HOME as the sound (TIDE_HOME 0): HOME's MORPH page, the hands-on page. K1 MORPH, two fader steps a detent (the ends still exact);
 * K2..K4 (a genre's MACROS, knob_sets.h: one knob moves up to three parameters together, each from the part's own value by its own factor and
 * sign, AUTO from the multi's name prefix, TIDE SETTINGS > KNOBS): each parameter turned as on its page (edit_param: motion, locks, MIDI LEARN, EDITABLE B, a card the selection
 * hides does nothing). The macro's first parameter is the one MIDI LEARN picks (the entries go last to first). BOTH: each part moves from its own value by the same steps (the
 * same acceleration; the selected part last, so MIDI LEARN picks its); a global (the delay's TIME, FDBK, COLR) moves once, with the first part, straight (no page: its card is
 * hidden as on its own page). A factor is in quarters of a step: the remainder is kept (kn_acc), so a half-rate parameter moves every second detent. OCT+ held + K1: End B a new roll
 * (the knob loop) */
static void edit_param(uint32_t slot, int32_t steps);
static page_t H1_PG = {"MORPH", FAM_TRK, SC_TRACK, GR_MORPH, {0xFFu, 0xFFu, 0xFFu, 0xFFu}};   /* (the macro's parameter is put in the knob's place before each turn) */
#if TIDE_HOME
static void tide_launch(int32_t s);                      /* (tide_ui.c) */
/* HOME as the sound (ui_home.c): knob slot turns the control the page shows there, as on the parameter's own page (edit_param: motion, locks, MIDI LEARN, EDITABLE B); one that goes
 * along (the filter's decay with the loudness's) by the same steps. With both parts chosen the four are CUTOFF DRIVE DELAY REVERB and a turn moves both parts, each from its own value.
 * Nothing is said over the header: the knob's own value lights up on the page (home_knobs) */
static void home_knob(uint32_t slot, int32_t s)
{
    const uint32_t pi = song.sel, c = home_ctl(pi, slot), et = ui.enc_t[EN_K1 + slot];
    uint32_t k;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {         /* (the other part first, so MIDI LEARN picks the named one's) */
        const uint32_t p = k ? pi : pi ^ 1u;
        song.sel = (uint8_t)p;
        page_over = &H1_PG;
        if (HM_CTL[c].id2) {
            ui.enc_t[EN_K1 + slot] = et;
            H1_PG.id[slot] = HM_CTL[c].id2;
            edit_param(slot, s);
        }
        ui.enc_t[EN_K1 + slot] = et;
        H1_PG.id[slot] = HM_CTL[c].id;
        edit_param(slot, s);
        page_over = 0;
    }
    song.sel = (uint8_t)pi;
}
/* OCT- held + a knob of HOME: what part pi plays of parameter id goes back to what it was as the sound was loaded, at the place its MORPH is at. At A the sound's own value (what a hand set at End B
 * stays there), at B End B's (A stays, as with every reset at B), between the two both, so the blend is the loaded one. A value the two ends share, or a sound whose End B is its A, is one value
 * wherever the fader is */
static void home_back(uint32_t pi, uint32_t id)
{
    morph_part_t *mp = &mph[pi];
    int16_t *vp = &trk[pi].p[id];
    const uint32_t i = home_ix(id), b = morph_b_kind(pi, id) == 1u, was = b && pin_get(morph_pins(mp), id);
    int8_t *bv = morph_bval(mp, id);
    if (i >= HM_NID)
        return;
    if (!b || mp->fader != 127u) {
        *vp = hm_orig[pi][0][i];
        motion_capture(&trk[pi], id, *vp);
    }
    if (!b || (!mp->fader && (!was || *bv != hm_orig[pi][1][i])))
        return;
    home_keep_b(pi, id);
    MORPH_LOCK();
    *bv = hm_orig[pi][1][i];
    if ((hm_pin[pi] >> i & 1u) || *vp != mp->base[id])   /* (still marked as set by hand where it came so, and where A has been turned since: End B would follow A) */
        morph_pins(mp)[id >> 3] |= (uint8_t)(1u << (id & 7u));
    else
        morph_pins(mp)[id >> 3] &= (uint8_t)~(1u << (id & 7u));
    morph_build(mp);
    MORPH_UNLOCK();
}
/* .. the knob in slot, with the parameter that goes along with it; both parts chosen: each back to its own, at its own fader's place */
static int home_reset(uint32_t slot)
{
    const uint32_t pi = song.sel, c = home_ctl(pi, slot);
    uint32_t k, j;
    if (card_hidden_vp(&trk[pi].p[HM_CTL[c].id]))
        return 2;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {
        const uint32_t p = k ? pi : pi ^ 1u;
        for (j = 0; j < 2u; j++)                         /* (the one that goes along first) */
            if (j || HM_CTL[c].id2)
                home_back(p, j ? HM_CTL[c].id : HM_CTL[c].id2);
        ml_knob(&trk[p], HM_CTL[c].id);
    }
    return 1;
}
/* the fader in words, over the header as the other knobs' values: "MORPH A", "MORPH 64", "MORPH B" */
static void home_say_morph(void)
{
    const uint32_t f = morph_fader_of(song.sel);
    char v[PV_LEN];
    if (f == 0u || f == 127u)
        str_cpy(v, f ? "B" : "A", sizeof v);
    else
        fmt_int(v, (int32_t)f);
    ui_say("MORPH ", v);
}
#endif
#if TIDE_HOME
static void morph_knob(uint32_t slot, int32_t s)         /* HOME's four; from AUTO TIDE's knob 1 (and the TEST page's) the fader itself, two steps a detent, the ends still exact */
{
    const uint32_t pi = song.sel;
    int32_t d;
    uint32_t k;
    if (cur_page()->graph == GR_MORPH) {
        home_knob(slot, s);
        return;
    }
    d = accel(EN_K1, s, 127) * 2;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {         /* (BOTH: the other part first) */
        const uint32_t p = k ? pi : pi ^ 1u;
        morph_act(MQ_FADER, 1u << p, (uint32_t)clamp((int32_t)morph_fader_of(p) + d, 0, 127), p);
    }
    home_say_morph();
}
#else
static int8_t kn_acc[3][3];                              /* the quarter steps not yet moved, per knob and entry */
static void morph_knob(uint32_t slot, int32_t s)
{
    uint32_t pi = song.sel, n = song.both ? NSHOWN : 1u, k, p, j, et = ui.enc_t[EN_K1 + slot];
    const kn_e *en = KN_E[kn_cur()][slot ? slot - 1u : 0u];
    int32_t d = slot ? 0 : accel(EN_K1, s, 127) * 2, st[3] = {0, 0, 0}, gdone = 0;
    for (j = 0; slot && j < 3u && en[j].mul; j++) {      /* (the steps of each entry, once: every part gets the same) */
        int32_t a = kn_acc[slot - 1u][j] + s * en[j].mul;
        st[j] = a / 4;
        kn_acc[slot - 1u][j] = (int8_t)(a - st[j] * 4);
    }
    for (k = 0; k < n; k++) {
        p = (pi + 1u + k + (n == 1u)) % NSHOWN;         /* (BOTH: the other part first) */
        if (!slot) {
            morph_act(MQ_FADER, 1u << p, (uint32_t)clamp((int32_t)morph_fader_of(p) + d, 0, 127), p);
            continue;
        }
        song.sel = (uint8_t)p;
        if (slot == 3u && h1_wrp(&trk[p])) {             /* (b21: a WAVE part's K4 is WARP AMOUNT, turned as on the WAVE page; BOTH: the other part keeps the macro) */
            ui.enc_t[EN_K1 + slot] = et;
            H1_PG.id[slot] = P_E2;
            page_over = &H1_PG;
            edit_param(slot, s);
            page_over = 0;
            continue;
        }
        for (j = 3; j--;) {
            uint32_t id = KN_ID[en[j].ix];
            if (!en[j].mul || !st[j])
                continue;
            ui.enc_t[EN_K1 + slot] = et;
            if (en[j].ix >= KN_NP) {
                if (!gdone && !card_hidden_vp(&song.g[id]))   /* (once, with the first part the macro moves) */
                    song.g[id] = (int16_t)param_turn(glob_desc(id), song.g[id], accel(EN_K1 + slot, st[j], glob_desc(id)->max - glob_desc(id)->min));
                continue;
            }
            if (id == P_DKDEP && st[j] > 0 && trk[p].p[P_DKSRC] == 3)   /* (PUMP: a ducker that is OFF starts as PUMP, else the knob would do nothing) */
                trk[p].p[P_DKSRC] = 0;
            H1_PG.id[slot] = (uint8_t)id;
            page_over = &H1_PG;
            edit_param(slot, st[j]);
            page_over = 0;
        }
        gdone = 1;
    }
    song.sel = (uint8_t)pi;
    if (slot == 3u && h1_wrp(TSEL)) {
        char v[PV_LEN + 4];
        h1_wval(TSEL, v);
        ui_say("WARP AMOUNT ", v);
    } else if (slot) {                                          /* the knob's whole name and the value its row shows, over the title ("BLOOM 2.1ms"; the row keeps the short names) */
        static const char *const KN_FULL[KS_N][3] = {{"FILTER ", "RESONANCE ", "ECHO "}, {"SEND ", "FEEDBACK ", "TIME "}, {"FILTER ", "PUMP ", "REVERB "},
                                                     {"TENSION ", "DECAY ", "WASH "}, {"SQUELCH ", "BITE ", "DIRT "}, {"FILTER ", "GRIT ", "GLITCH "},
                                                     {"BLOOM ", "DRIFT ", "SPACE "}};
        const uint32_t set = kn_cur(), ix = KN_E[set][slot - 1u][0].ix;
        char v[PV_LEN + 4];
        h1_val(ix, TSEL, ix < KN_NP ? card_vv(&TSEL->p[KN_ID[ix]]) : song.g[KN_ID[ix]], v);
        ui_say(KN_FULL[set][slot - 1u], v);
    }
}
#endif
/* AMOUNT and SMART / ARP / PITCH <-> the settings bytes (ui.c ui_morph_set, ui_morph_cfg; byte 0's bit 7 is the part selection's BOTH: written and read back, so
 * a unit left on BOTH starts on BOTH): bytes changed from outside
 * (power-on, a settings import, the editor's restore) are read into the morph (and each part gets a fresh End B at that
 * AMOUNT and with those settings); a change made here is written into them and saved ~2 s after the last one (settings_save;
 * while playing it waits: project.c settings_poll), so a knob turned writes the flash once */
static uint32_t mset_dec(uint32_t b) { b &= 127u; return b && b <= 101u ? b - 1u : MORPH_AMOUNT_DEF; }
static uint32_t mset_enc(uint32_t a) { return a == MORPH_AMOUNT_DEF ? 0u : a + 1u; }
static void morph_settings(void)
{
    uint8_t *b = ui_morph_set, w[3];
    uint32_t pi;
    if (!ui.mset_ok || b[0] != ui.mset_seen[0] || b[1] != ui.mset_seen[1] || ui_morph_cfg != ui.mset_seen[2]) {
        morph.cfg = (uint8_t)(ui_morph_cfg & MC_SET);
        song.both = (uint8_t)(b[0] >> 7);               /* (the stored part selection: BOTH comes up BOTH, a single part as the part) */
        for (pi = 0; pi < NSHOWN; pi++) {
            morph_part_t *mp = &mph[pi];
            uint32_t was = mp->n[0], a = mset_dec(b[pi]);
            mp->aset = mp->amount = (uint8_t)a;
            mp->apre = 1;
            morph_ready(pi);                            /* (first use: rebased and rolled at this AMOUNT) */
            if (was) {                                  /* (first use: the sound's own AMOUNT stands; the settings' is the player's own) */
                mp->amount = (uint8_t)a;
                morph_roll_cfg(pi, 1u, morph_new_seed(), a, morph_cfg_of(pi));
            }
        }
        ui.mset_seen[0] = b[0];
        ui.mset_seen[1] = b[1];
        ui.mset_seen[2] = ui_morph_cfg;
        ui.mset_ok = 1;
        return;
    }
    w[0] = (uint8_t)((song.both ? 0x80u : 0u) | mset_enc(mph[0].n[0] ? mph[0].aset : MORPH_AMOUNT_DEF));
    w[1] = (uint8_t)mset_enc(mph[1].n[0] ? mph[1].aset : MORPH_AMOUNT_DEF);
    w[2] = (uint8_t)(morph.cfg & MC_SET);
    if (w[0] != b[0] || w[1] != b[1] || w[2] != ui_morph_cfg) {
        b[0] = ui.mset_seen[0] = w[0];
        b[1] = ui.mset_seen[1] = w[1];
        ui_morph_cfg = ui.mset_seen[2] = w[2];
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ui.mset_dirty && fm1_ms - ui.mset_t >= 2000u) {
        ui.mset_dirty = 0;
        settings_save();
    }
}
/* SAVE held, from any page (SPEC 3.5): the dialog for the selected part's sound. A factory sound is saved as a new one of the player's, SAVE AS U26? (the next free
 * place, upreset.c slot_home), a saved sound over itself, OVERWRITE U2 NAME?; K1 picks another place (what it held is gone). With ALGORITHM's BOTH on the MORPH page
 * both parts' (OCT+ saves: upreset.c patch_save_do; OCT- cancels). No place free: STORE FULL. The undo of
 * the last load is OCT- held + a PRESETS turn (load_undo_gate, ui.c undo_swap) */
static int mu_template_pick(uint32_t k)                 /* SAVE with M27 EMPTY picked: the pick moves to the multi that was loaded before it (else M01) and the normal save goes on from there; 1 = handled */
{
    if (k < MU_SLOTS)
        return 0;
    song.g[G_SLOT] = (int16_t)(project_prev_slot() + 1u);
    ui_message("PICK A SLOT, SAVE");
    return 1;
}
static void patch_save_ask(void)
{
    if (cur_page()->graph == GR_PATS) {     /* PATTERNS: the pattern slot picked, the part's pattern over it (the slot's */
        uint32_t ps = pat_pick();                       /* under its name; every slot holds a pattern) */
        if (PS_NUSER && ps >= PS_SLOTS) {
            ui_message("PICK A USER SLOT");
            return;
        }
        confirm_open(CF_HOLD_PSLOT, ps);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {    /* MULTIS: the multi picked, the music over it under its name (an empty slot: NAME) */
        uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SHOWN;
        if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (mu_template_pick(k))
            ;
        else if (project_used(k))
            confirm_open(CF_HOLD_MULTI, k);
        else
            name_open(NK_PROJ_SAVE, k);
        return;
    }
    if (transport_busy()) {                             /* (up_put refuses too: no dialog to say so later) */
        ui_message("STOP TO SAVE");
        return;
    }
    if (cur_page()->graph == GR_BROWSE)
        pl_commit();                                    /* (an accelerated K1 step still waiting loads first) */
    {
        uint32_t trk2 = PART_BOTH() && cur_page()->graph == GR_MORPH ? 2u : song.sel;   /* (the MORPH page
                                                         * only, where the header shows both) */
        uint32_t a = trk2 >= 2u ? slot_both(0) : slot_home(&trk[trk2 % NTRK]), b = trk2 >= 2u ? slot_both(1) : UP_SLOTS - 1u;
        if (a >= UP_SLOTS || b >= UP_SLOTS) {           /* a new sound, and no U place is free */
            ui_message("STORE FULL");
            return;
        }
        if (a == b && trk2 >= 2u) {                     /* both parts play one saved sound: the same slot twice would lose one */
            ui_message("SAME SOUND: PICK A PART");
            return;
        }
        ui.svs = (uint8_t)a;                            /* (one part: K1 in the dialog picks another) */
        save_nm[0] = 0;
        confirm_open(CF_SAVE_OVER, trk2);
    }
}
/* every pass (before the screen's own input; the screen dark too): MIDI's queued actions in order, the settings */
static void morph_poll(void)
{
    uint32_t q[MQ_N], n = morph_pop(q), i;
    for (i = 0; i < n; i++) {
        uint32_t pi = (q[i] >> 8) & 0xFFu;
        if (!TIDE_MQ_ROUTE(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi))   /* TIDE hook */
        morph_act(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi);   /* (ALL: LAYER's wheel) */
    }
    morph_settings();
}

/* ------------------------------------------------------- MODE (step 5) --- */
/* HOME's MODE page (SPEC 5b.1; TIDE: the MODE, XFADE and SPLIT rows of TIDE SETTINGS reach this through tide_ui.c jl_put / tide_knob / tide_list_oct, slot 0, 1, 2): KNOB 1 the output MODE, a detent a mode (SPLIT, STEREO, LAYER from left to right; the
 * detents of one read at once: SPLIT -> LAYER in one change, one dip); KNOB 2 XFADE, KNOB 3 SPLIT, KNOB 4 nothing (the cards
 * line up to the left, no gap in the knobs) (core.h mix_*).
 * The audio ISR takes it at its next block (seq.c mode_apply: every note let go; fx.c the mix's ~50 ms dip). A learned MIDI CC
 * sets it too (MODE has no shipped number: MIDI_MAP_DEFAULTS.csv) */
#define SPLIT_MID 67    /* SPLIT's stored value (note + 1) of the middle key: F#4 = note 66 = key 13 of F3 .. G5 (seq.c kb_raw at octave 0) */
static void mode_knob(uint32_t slot, int32_t s)
{
    int32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    if (slot >= 1u && (!song.both || (slot == 1u && m != DM_LAYER)))   /* XFADE and SPLIT in ALGORITHM's middle only; XFADE LAYER's, SPLIT any mode's */
        return;
    if (slot == 1u) {                                   /* XFADE 0..100 % (LAYER) */
        int32_t v = clamp((int32_t)mix_xf + s, 0, 100);
        if (v != mix_xf) {
            mix_xf = (uint8_t)v;
        }
        return;
    }
    if (slot == 2u) {                                   /* SPLIT OFF, MIDDLE, then the note C-1 .. G9 (LAYER) */
        int32_t v;
        if (mix_split == 0u && s < 0)                   /* OFF is the left end: a turn left there stays OFF */
            return;
        if (mix_split == 0u && s > 0)                   /* OFF, the first detent right is MIDDLE (the middle of the keys as played: it moves with OCT- / OCT+), more go on as below */
            v = s == 1 ? (int32_t)SPLIT_MIDDLE : clamp((int32_t)kb_raw(SPLIT_KEY) + 1 + s - 2, 1, 128);
        else if (mix_split == SPLIT_MIDDLE)             /* .. left OFF; right: the note MIDDLE stands for now (at octave 0 the MIDDLE KEY of the unit's 27 keys,
                                                         * F3 .. G5, key 13 = F#4, note 66, stored 67), then on from there; no snapping, only the step out of MIDDLE is this long */
            v = s < 0 ? 0 : clamp((int32_t)kb_raw(SPLIT_KEY) + 1 + s - 1, 1, 128);
        else                                            /* a note: by the detents; below the lowest it is MIDDLE (then OFF) */
            v = (int32_t)mix_split + s < 1 ? (int32_t)SPLIT_MIDDLE : clamp((int32_t)mix_split + s, 1, 128);
        if (v != mix_split) {
            mix_split = (uint8_t)v;
        }
        return;
    }
    m = clamp(m - s, 0, DM_N - 1);                      /* (the list reads LAYER, STEREO, DUEL from the top; a turn to the right still goes DOWN it, so toward DUEL = the smaller mode number) */
    if (m == duell_mode_req)
        return;
    duell_mode_req = (uint8_t)m;
    song.both = 1;                                      /* (the row picks ALGORITHM's middle and moves it there, to be heard at once) */
    ui_say(TIDE_MODE_SAY, DM_NAME[m]);
}
/* PERFORM's SELECT = BALANCE (a position, not steps). SELECT moves a position p between -1 (part 2 only) and +1 (part 1 only);
 * 0 is the middle. It changes only the two MIXER levels, LEVEL 1 and LEVEL 2 (P_LEVEL), nothing else: no limiter, no audio stage. The position is stored as a whole
 * number of detents, perf_bal_pos, -32 .. +32 (32 detents from the middle to each end; p = perf_bal_pos / 32). The levels are never changed step by step: every
 * time they are computed again from the BASE levels (the levels as the user set them) and the position, in linear gain g (the level table LEVEL_Q12, 112 = 0 dB = 4096),
 * then quantised to the nearest table index:
 *     the part that goes down:  g' = g x (1 - |p|)
 *     the part that goes up:    g' = g + (g0dB - g) x |p|        (g0dB = LEVEL_Q12[112])
 * At p = 0 the levels are exactly the base levels (written back as they were, no rounding); at p = +1 part 2 is OFF and part 1 is at 0 dB; at p = -1 the mirror.
 * The base levels are captured when the position leaves 0. While the position is not 0, a change of a level by anyone else (knob, MIDI, editor, a loaded multi) is
 * found at the next SELECT step by comparing both levels with the ones this function wrote last: the levels as they are become the new base and the position
 * goes back to 0 (the step then starts from the middle). A turn to the right moves toward part 2 to the left toward part 1.
 * As the MIXER's knob (ui_layer.c glo_knob): motion_capture (P_LEVEL is no matrix destination: no recording), no MIDI LEARN pick (there is no balance target). Nothing new on the screen: no header message, no number */
#define PERF_BAL_DETENTS 32                             /* detents from the middle to each end */
#define PERF_BAL_HOME 112                               /* params.c P_LEVEL (F_DB): 112 = 0 dB, one step = 0.5 dB */
static int32_t perf_bal_pos;                            /* the position in detents, -32 (part 2 only) .. +32 (part 1 only); 0 = the middle */
static int16_t perf_bal_base[2];                        /* the levels as the user set them, valid while the position is not 0 */
static int16_t perf_bal_last[2];                        /* the levels this function wrote last, to find a change from outside */
static int32_t perf_bal_index(int32_t g)                /* the nearest level-table index (0 .. 127) to a linear gain, Q12 */
{
    int32_t i, best = 0, bd = 0x7FFFFFFF;
    for (i = 0; i < 128; i++) {
        int32_t d = (int32_t)LEVEL_Q12[i] - g;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, best = i;
    }
    return g <= 0 ? 0 : best;
}
/* the stateless formula: the level of one part from its base level, the position in detents (-32 .. +32) and whether this part is the one that goes up */
static int32_t perf_bal_level(int32_t base, int32_t detents, int32_t up)
{
    int32_t n = detents < 0 ? -detents : detents, g = (int32_t)LEVEL_Q12[base & 127], g0 = (int32_t)LEVEL_Q12[PERF_BAL_HOME];
    if (!n)
        return base;                                    /* (the middle: exactly the level the user set) */
    if (up)
        g += ((g0 - g) * n + (g0 >= g ? PERF_BAL_DETENTS / 2 : -PERF_BAL_DETENTS / 2)) / PERF_BAL_DETENTS;   /* g' = g + (g0dB - g) x |p| */
    else
        g = (g * (PERF_BAL_DETENTS - n) + PERF_BAL_DETENTS / 2) / PERF_BAL_DETENTS;                          /* g' = g x (1 - |p|) */
    return perf_bal_index(g);
}
static void perf_balance(int32_t s)
{
    int32_t k, pos;
    if (perf_bal_pos != 0 && (trk[0].p[P_LEVEL] != perf_bal_last[0] || trk[1].p[P_LEVEL] != perf_bal_last[1]))
        perf_bal_pos = 0;                               /* (a level was changed from outside: what stands now is the new base, the position is the middle) */
    if (perf_bal_pos == 0) {
        perf_bal_base[0] = trk[0].p[P_LEVEL];
        perf_bal_base[1] = trk[1].p[P_LEVEL];
    }
    pos = perf_bal_pos - s;                             /* (a step to the right = toward part 2 = the position falls) */
    pos = pos < -PERF_BAL_DETENTS ? -PERF_BAL_DETENTS : pos > PERF_BAL_DETENTS ? PERF_BAL_DETENTS : pos;
    perf_bal_pos = pos;
    for (k = 0; k < 2; k++) {
        track_t *t = &trk[k];
        int32_t v = perf_bal_level(perf_bal_base[k], pos, k == 0 ? pos > 0 : pos < 0);   /* (part 1 goes up for a positive position, part 2 for a negative one) */
        if (t->p[P_LEVEL] != v) {
            t->p[P_LEVEL] = (int16_t)v;
            motion_capture(t, P_LEVEL, t->p[P_LEVEL]);
        }
        perf_bal_last[k] = t->p[P_LEVEL];
    }
}
/* the MODE <-> its settings byte (ui.c ui_mode_set), as morph_settings: a byte changed from outside (power-on, a settings
 * import, the editor's restore) is asked for; a change made here or by a learned MODE CC is written into it and saved ~2 s after the
 * last one (morph_settings saves: mset_dirty) */
static void mode_settings(void)
{
    uint32_t b = ui_mode_set, w = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    uint8_t mb[2] = {ui_mix_xf, ui_mix_split}, mw[2] = {mix_xf, mix_split};   /* ([15][5], BALANCE's byte, is a spare: neither read nor written) */
    if (!ui.mix_ok || mb[0] != ui.mix_seen[0] || mb[1] != ui.mix_seen[1]) {   /* from outside */
        mix_xf = mb[0] <= 100u ? mb[0] : 0u;
        mix_split = mb[1] <= 128u || mb[1] == SPLIT_MIDDLE ? mb[1] : 0u;   /* (MIDDLE) */
        memcpy(ui.mix_seen, mb, 2);
        ui.mix_ok = 1;
    } else if (mw[0] != mb[0] || mw[1] != mb[1]) {       /* changed here, by a typed XFADE or SPLIT CC (no shipped numbers) or a MULTI */
        ui_mix_xf = mw[0];
        ui_mix_split = mw[1];
        memcpy(ui.mix_seen, mw, 2);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    if (!ui.mode_ok || b != ui.mode_seen) {
        duell_mode_req = (uint8_t)(b < DM_N ? b : DM_SPLIT);
        ui.mode_seen = (uint8_t)b;
        ui.mode_ok = 1;
        return;
    }
    if (w != (b < DM_N ? b : DM_SPLIT)) {
        ui_mode_set = ui.mode_seen = (uint8_t)w;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
}

#if DUELL_TEST_MODE
/* MENU > SYSTEM > TEST (ui_menu.c graph_test): KNOB 1 MORPH and KNOB 2 ROLL are the MORPH page's (the same code: the morph fader of the part(s) the
 * MORPH TARGET names; ROLL A|B with its twist gesture), KNOB 3 LOAD MULTI steps through the used multis (clamped at the
 * ends, empty slots skipped) and loads the one it stops on at once (no dialog; playing goes on), KNOB 4 RESET clears the peak hold, the
 * missed count and restarts the average window */
static void test_knob(uint32_t slot, int32_t s)
{
    if (slot < 2u) {
        if (slot)
            morph_roll_twist(s);
        else
            morph_knob(0u, s);
        return;
    }
    if (slot == 3u) {
        test_reset();
        ui_message("RESET");
        return;
    }
    {
        int32_t k = (int32_t)test_slot(), dir = s > 0 ? 1 : -1, n = s > 0 ? s : -s, to = k;
        char b[24];
        if (k >= (int32_t)MU_SHOWN) {
            ui_message("NO MULTI SAVED");
            return;
        }
        for (; n > 0; n--) {
            int32_t j = to + dir;
            while (j >= 0 && j < (int32_t)MU_SHOWN && !project_used((uint32_t)j))
                j += dir;
            if (j < 0 || j >= (int32_t)MU_SHOWN)
                break;
            to = j;
        }
        if (to == k)
            return;
        test_pick = (uint8_t)to;
        project_load((uint32_t)to);
        if (project_cur_slot() != (uint32_t)to)        /* (empty or damaged: its own message stands) */
            return;
        str_cpy(b, "LOADED ", sizeof b);
        mu_label(b + 7, (uint32_t)to);
        str_cpy(b + str_len(b), " ", 2);
        project_cur_name(b + str_len(b));
        ui_message(b);
        test_t = 0;                                    /* (the meter's window starts over with the new load) */
    }
}
#endif

/* TEMPO's KNOB 2 TAP: each detent, either way, is one tap. The tempo of the last 4 taps (their mean interval; two taps
 * are enough) is set at once; 2 s without a tap starts over. The internal clock only (an external clock sets the tempo) */
#define TAP_RESET_MS 2000u
static void tempo_tap(void)
{
    uint32_t n = ui.tap_n, i, span;
    if (clock_src()) {
        ui_message("TAP: CLOCK IS EXT");
        return;
    }
    if (n && fm1_ms - ui.tap_t[n - 1u] > TAP_RESET_MS)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            ui.tap_t[i] = ui.tap_t[i + 1u];
        n = 3;
    }
    ui.tap_t[n++] = fm1_ms;
    ui.tap_n = (uint8_t)n;
    span = ui.tap_t[n - 1u] - ui.tap_t[0];
    if (n >= 2u && span) {
        uint32_t ob;
        MORPH_LOCK();                                   /* (interrupts off: the audio interrupt moves the positions) */
        ob = beat_samples();       /* (a jump on the internal clock keeps each part's step phase, as an external */
        song.g[G_BPM] = (int16_t)clamp((int32_t)((60000u * (n - 1u) + span / 2u) / span), GP[G_BPM].min, GP[G_BPM].max);
        if (song.playing && !clock_src() && beat_samples() != ob)   /* clock's tempo change does: no flam of owed steps, the arp stays on the grid) */
            clock_rescale(ob, beat_samples());
        MORPH_UNLOCK();
        ui.bpm_t = 40;
    }
}
/* the taps of the last 2 s counted (the TAP card shows them), 0 = none now */
static uint32_t tempo_tapping(void) { return ui.tap_n && fm1_ms - ui.tap_t[ui.tap_n - 1u] <= TAP_RESET_MS ? ui.tap_n : 0u; }
/* TEMPO's KNOB 4 CLK: the clock source AUTO / INT / USB / TRS (in that order: params.c CLK_ORDER), a detent a step, clamped */
static void clock_knob(int32_t steps)
{
    int16_t *cp = &song.g[G_CLOCK];
    int16_t v = (int16_t)param_turn(&GP[G_CLOCK], *cp, steps > 0 ? 1 : -1);
    if (v != *cp) {
        *cp = v;
    }
}
/* MENU > MIDI > NOTES on BOX: the buttons whose pages and layers are the unit's own notes. They do nothing and say where the switch is */
#define BOX_SAYS "MENU > MIDI > NOTES IS BOX"
static uint32_t box_btns(void)
{
    return notes_box ? 1u << panel.btn[B_ARP] | 1u << panel.btn[B_SEQ] | 1u << panel.btn[B_SCL] | 1u << panel.btn[B_REC] : 0u;
}
/* GLO > MODULES (core.h MODS_*, ui.c mods_put): K1 ARP, K2 SEQ, K3 SENDS, K4 PART FX, each a switch: right ON, left OFF (a
 * detent switches, as MIDI IN). The header says what the change does; MIDI LEARN cannot learn them (device switches, no CC) */
static void mods_knob(uint32_t slot, int32_t steps)
{
    uint32_t k = slot & 3u, bit = 1u << k, off = steps < 0;
    if (!steps)
        return;
    if (k < 2u && notes_box) {                          /* (NOTES BOX: ARP and SEQ rest, their switches wait) */
        ui_message(BOX_SAYS);
        return;
    }
    if (k < 2u) {                                       /* ARP and SEQ have three values, left to right OFF, FOLLOWS PATCH, KEEPS RUNNING */
        uint32_t was = mods_run_get(k), now = (uint32_t)clamp((int32_t)was + steps, 0, 2);
        if (now != was) {
            mods_run_put(k, now);                       /* (no header message: it would replace the page's title; the state is the value of its line) */
        }
        if (ui.ml.on)
            ui_say(MODS_NAME[k], ": NO LEARN");
        return;
    }
    if (((mods_get() & bit) != 0u) != off) {
        mods_put(bit, off);
    }
    if (ui.ml.on)
        ui_say(MODS_NAME[k], ": NO LEARN");             /* (as SPACE: no CC can be learned for a device switch) */
}
/* the SCALE page's (and the SCL quick layer's) knobs, GLOBAL (core.h): K1 SCALE, K2 ROOT, K3 OFF-SCALE SNAP / PLAY, K4 none. Edits the RAM globals;
 * scale_sync (ui.c) keeps them in the settings. OFF-SCALE with the scale CHROMATIC has no card (nothing to snap) and its knob does nothing: the choice is kept for when a scale
 * is set */
static void scale_knob(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        int32_t v = clamp((int32_t)param_turn(&SCALE_D, scale_g, accel(EN_K1, steps, 0)), 0, SCALE_D.max);
        scale_g = (int16_t)v;
    } else if (slot == 1u) {
        root_g = (int16_t)clamp((int32_t)param_turn(&ROOT_D, root_g, accel(EN_K1 + 1u, steps, ROOT_D.max - ROOT_D.min)), 0, 11);
    } else if (slot == 2u && steps && scale_g) {      /* (CHROMATIC: the OFF-SCALE card is not shown, its knob does nothing) */
        offscale_g = (uint8_t)(steps > 0 ? OS_PLAY : OS_SNAP);
    }
}

/* the matrix's DEST knob (the hide rule for modulation): from `was`, the turn param_turn made to v
 * goes on in its direction past every destination the selected part does not offer now (mod.c mod_dst_offered: the EQ gains and list engine slots,
 * the slots and the SHAPE the current wave does not use, ..); with none left that way it stays where it was. A stored route to one stays and plays: the knob
 * only does not stop on it (turning away from it leaves it) */
static int32_t dst_turn(const param_desc_t *d, int32_t was, int32_t v)
{
    int32_t dir = enum_rank(d, v) > enum_rank(d, was) ? 1 : -1, n;
    if (v == was)
        return v;
    for (n = 0; n < MD_N && !mod_dst_offered(TSEL, v); n++) {
        int32_t w = param_turn(d, v, dir);
        if (w == v)
            return was;                                 /* (the end of the list: nothing offered beyond) */
        v = w;
    }
    return mod_dst_offered(TSEL, v) ? v : was;
}

static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
    const scope_ops_t *op = scope_ops(pg->scope);
    if (op && op->knob) {                                 /* a page with a controller of its own (ui.c SCOPE_OPS) */
        op->knob(slot, steps);
        return;
    }
    uint32_t knob = slot;                                 /* (the knob turned; slot: the page's card it addresses) */
    if (page_compacts(pg)) {                              /* the cards that show moved left: knob k is the k-th of them (ui_screen.c page_cards) */
        slot = knob_slot(pg, slot);
        if (slot > 3u)
            return;
    }
    if (steps && wv_e2_card(pg, slot) && mod_wv_slot(TSEL, slot - 1u, 1) == WV_E2_NONE) {   /* WAVE EDIT 2 K2 / K3 (params.c): the matrix slot it turns, taken now */
        ui_message("MATRIX FULL");                   /* (8 slots with amounts: the knob takes none) */
        return;
    }
    if (pg->graph == GR_TEMPO && slot == TEMPO_TAP_SLOT) {   /* TEMPO's KNOB 2 TAP: a detent either way is one tap (external clock: no card, no tap) */
        if (!clock_src())
            tempo_tap();
        return;
    }
    if (pg->graph == GR_TEMPO && slot == 0u) {            /* KNOB 1 CLK: the clock source (first; the source decides whether TEMPO is live) */
        if (steps)
            clock_knob(steps);
        return;
    }
    if (pg->graph == GR_EVENTS) {                         /* PARAMETER LOCKS (ui_events.c) */
        ev_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_ENGINE && slot == 0u) {           /* EDIT's first page (SPEC 1.2): KNOB 1 the next / previous engine, the part gets it (PATCHES' KNOB 4 */
        set_engine(eng_step(TSEL->eng_req, steps));       /* only filters its list by engine); KNOB 2..4 the engine's first three controls (below, as any parameter card) */
        preset_hinted();
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* PATCHES: KNOB 1 the patch (the slot), KNOB 2 TYPE, */
        if (slot != 0u)
            pl_commit();                                  /* (a waiting accelerated step loads before another knob acts) */
        if (slot == 0u) {                                 /* KNOB 3 the star (left) and SAVE (right), KNOB 4 ENGINE: a filter, the part's engine stays */
            pl_step(EN_K1, steps);                        /* (KNOB ACCEL ON: by the turn speed, the sound it ends on loads: ui.c pl_step) */
        } else if (slot != 2u) {                          /* TYPE: ALL BASS ACID .. FX FAV, ENGINE: ALL ANALOG FM6 .. (ui.c list_kinds), no wrap */
            list_turn(slot == 3u, steps);
        } else {                                          /* one act a turn, however far it goes (gesture 1), so a bounce back after the star opens no window */
            int32_t d = gesture_det(1u, steps, 1);
            if (d > 0)                                    /* SAVE: the same window as the SAVE button held (rename, another slot, overwrite) */
                patch_save_ask();
            else if (d)                                   /* the star of the sound that plays, on / off, also when the filters leave it out (so a star taken off under FAV comes back; */
                preset_mark(!preset_favorite());          /* a sound in no slot: no star on the card, NO SLOT) */
        }
        return;
    }
    if ((act_cols() >> slot) & 1u) {                      /* an action's knob picks it (right) or drops it (left); */
        ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;   /* OCT+ does it (act_do) */
        return;
    }
    if (pg->graph == GR_PATS) {                          /* KNOB 1 the pattern */
        if (slot == 0u)
            ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)pat_count() - 1);
        return;
    }
    if (fop_page(pg->graph)) {                           /* FM6's operators: KNOB 1 OP, 2..4 its bytes (ui_fm6op.c) */
        fop_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MOD && slot == 0u) {             /* MOD: KNOB 1 the slot, 2..4 its SRC DST AMT */
        mod_ui_slot = (uint8_t)clamp((int32_t)mod_ui_slot + (steps > 0 ? 1 : -1), 0, 3);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))   /* (a blank "-" card: no knob acts on it; e.g. a missing engine's) */
        return;
    if (card_hidden_vp(vp))                              /* a card the selection makes inapplicable (ui_draw.c): not shown, its knob does nothing */
        return;
    int32_t was = *vp;
    uint32_t bm = 0, bwid = 0;                           /* EDITABLE B (cloud job G): at the fader's B end a knob on a value the morph can move sets End B's (1); a value both ends share moves both (2) */
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        bwid = (uint32_t)(vp - TSEL->p);
        bm = morph_b_mode(song.sel, bwid);
    }
    if (bm == 1u) {                                      /* the turn starts from what is heard and shown, End B's value; A stays as it is, nothing is recorded or learned from it but the pick */
        int32_t cur = morph_view(song.sel, bwid);
        v = param_turn(d, cur, accel(EN_K1 + knob, steps, d->fmt == F_ENUM && d->max - d->min < 24 ? 0 : d->max - d->min));
        if (v != cur) {
            if (morph_b_set(song.sel, bwid, v))
                ui_message("B FULL: 32 VALUES");
            else if (rec_on(TSEL) && morph_b_say(3u, bwid))
                ui_message("B: NOT RECORDED");
        }
        ml_knob(TSEL, bwid);                             /* (MIDI LEARN: picked) */
        return;
    }
    v = param_turn(d, *vp, accel(EN_K1 + knob, steps, d->fmt == F_ENUM && d->max - d->min < 24 ? 0 : d->max - d->min));   /* (the encoder turned: its acceleration) */
    if (d->names == N_MDST && pg->scope != SC_GLOBAL)
        v = dst_turn(d, was, v);                         /* the matrix DEST passes what is not offered (mod.c mod_dst_offered) */
    if (vp == &TSEL->p[P_TWTYPE])
        motion_twin_set(TSEL, P_TWTYPE, v == TT_COMB && ENGI_NO_COMB(TSEL->eng_req) ? TT_LADDER : v);   /* cloud job H: filter 2's TYPE (COMB is not in the list on WAVE and PHYS: the knob ends at LADDER, and twin_type_set refuses it anyway; entering or leaving COMB gives RES and CUTOFF 2 the new kind's defaults) */
    else if (sc_ed_put(vp, v))
        return;                                          /* DUCK 1/2's CHANNEL and NOTE: a device setting, nothing to record or learn */
    else if (vp == &XV(TSEL, X_LINK))
        motion_twin_set(TSEL, XWID(X_LINK), v);          /* .. and LINK keeps the sound (CUTOFF 2 converted between OFFSET and CUTOFF) */
    else
        *vp = (int16_t)v;
    if (bm == 2u && v != was && morph_b_say(2u, bwid))
        ui_message("SAME ON A AND B");
    if (vp == &TSEL->p[P_DKSRC])
        duck_set_part(song.sel);                         /* DUCK SRC PART on one part only: the other part's ducker goes OFF (params.c) */
    if (vp == &song.g[G_DMODE]) {                        /* the MODE in full in the header; into RANDOM / OCT UP with CHANCE at 0: it starts at DMD_CHANCE_DEF, said too (params.c dly_mode_changed) */
        if (dly_mode_changed(was))   /* (the full word OCTAVE UP + ": CHANCE 40 %" is 154 px, over the header message room of 150: that one message keeps OCT UP) */
            ui_say(song.g[G_DMODE] == DMD_OCTUP ? "OCT UP" : dly_mode_full(), ": CHANCE 40%");
        else
            ui_message(dly_mode_full());
    } else if (vp == &song.g[G_DMDEP]) {
        dmd_auto = 0;                                    /* (a turn of the DEPTH / CHANCE card: the value is the player's) */
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + P_COUNT && mod_is_src((uint32_t)(vp - TSEL->p)) && !*vp) {   /* a matrix SRC set to OFF: the slots after it move up (mod.c mod_compact); the cursor stays: it shows the slot that moved in */
        mod_compact(TSEL);
        ui_redraw();
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {   /* (a global's: no automation or learn) */
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);   /* (record on: a lock, motion.c motion_knob_lock; the extension
                                                         * slots too, so SUB LEVEL, a matrix destination, is recorded as well) */
        ml_knob(TSEL, (uint32_t)(vp - TSEL->p));        /* (MIDI LEARN: picked) */
    }
}

/* ---------------------------------------------------- OCT- + a knob: RESET --- */
/* OCT- held and a knob turned, on a normal page: that knob's card goes to its DEFAULT (the parameter's `def` in the table; the bipolar and
 * macro cards to their natural zero / centre), once, with "RESET <CARD>" in the header. The turn itself is not applied, and the knob's further
 * detents are ignored until it has been still for KR_QUIET_MS (no creeping after the reset, also after OCT- is let go). Normal turning (OCT-
 * not held) is unchanged. OCT- used so is a modifier: its release moves no octave (oct_rel). The reset goes through the same writes as a turn
 * (motion capture, MIDI LEARN) so automation and learn see a move to the default.
 * Where OCT- keeps its other meaning there is no reset (the press never began as a plain OCT-, oct_pend bit 0): the dialogs, NAME, the menu,
 * the action pages (act_cols: PATTERNS, MULTIS, PARAMETER LOCKS), a SET layer (put back), MIDI LEARN
 * (clear) and any layer button held (the layer's knobs are the layer's). The QUICK EDIT layers (EDIT, LFO, ENV, ARP held) do reset their
 * cards (ui_layer.c layer_quick_reset); in QUICK FILTER a plain OCT- (no knob turned) still puts back */
static uint8_t oct_pend;                                /* bit 0 OCT-, bit 1 OCT+: pressed on a normal page, not let go yet */
static uint8_t oct_mod;                                 /* bit 0: OCT- was used as a modifier (a knob reset), bit 1 OCT+ (TIDE: the MORPH page's new End B): no octave on its release */

/* Commit a knob link into GLO and swallow the detents still in flight. */
static void glo_knob_jump(uint32_t page, uint32_t knob)
{
    ui.page = (uint8_t)page;
    ui.fam_last[FAM_GLO] = ui.page;
    knob &= 3u;
    kr_on[knob] = 1;
    kr_t[knob] = fm1_ms;
    page_entered();
}

/* a twist of any knob of a page whose module is OFF (ui.c off_module, the notice of ui_graph.c graph_off) jumps to GLO > MODULES; the rest of that twist is swallowed (kr_on) in glo_knob_jump */
static void off_knob(uint32_t knob, int32_t steps)
{
    uint32_t i;
    if (!steps)
        return;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_MODS)
            break;
    if (i >= NPAGES)
        return;
    glo_knob_jump(i, knob);
}

/* RESET under a live morph (the fader off A): the card shows the blend (morph.c morph_view), so the default is the value to be SHOWN, not the one to be stored.
 * reset_shows: what value id of part pi shows with v stored; worked out on a copy (the audio interrupt never plays a value that is only tried), an End just replaced as arrived */
static int32_t reset_shows(uint32_t pi, uint32_t id, int32_t v)
{
    int16_t p[EXT_P_LEN];
    mxf_t xf;
    memcpy(p, trk[pi].p, sizeof p);
    memset(&xf, 0, sizeof xf);
    p[id] = (int16_t)v;
    morph_apply_at(&mph[pi], p, morph_wb(mph[pi].fader), 0, &xf, 0);
    return p[id];
}
/* .. the stored value that shows def (of several the one nearest to def). Where End B, set by hand, pulls the card so far that no stored value shows def: the one that comes nearest to it.
 * The card never moves by more than the stored value does (with End B set by hand by less: only A's share follows), and in the same direction: the distance from def is found by halving.
 * A choice (a switch, a wave) shows End B's only while its stored value is the sound's own: no other choice is taken instead, it stays on def */
static int32_t reset_stored(uint32_t pi, uint32_t id, int32_t def, const param_desc_t *d)
{
    int32_t s = reset_shows(pi, id, def), dir = s > def ? -1 : 1, lo = 0, hi = dir < 0 ? def - d->min : d->max - def, goal, mid;
    if (s == def)
        return def;
    goal = (reset_shows(pi, id, def + dir * hi) - def) * dir;   /* (how far past def the end of the range shows; below 0: out of reach) */
    if (goal > 0)
        goal = 0;
    if ((s - def) * dir >= goal)
        return def;                                     /* (nothing brings it nearer) */
    while (hi - lo > 1) {
        mid = (lo + hi) / 2;
        if ((reset_shows(pi, id, def + dir * mid) - def) * dir >= goal)
            hi = mid;
        else
            lo = mid;
    }
    return (reset_shows(pi, id, def + dir * hi) - def) * dir > 0 ? def : def + dir * hi;
}

/* 0: no reset on this card (the turn goes on as ever); 1: reset (said); 2: the card is not shown (a selection makes it inapplicable): nothing */
static int reset_desc(const param_desc_t *d, int16_t *vp, track_t *t, const char *name)
{
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))
        return 0;
    if (card_hidden_vp(vp))                             /* a card that is not shown (ui_draw.c card_hidden_vp): its knob does nothing */
        return 2;
    int32_t was = *vp, want = d->def;
    if (t && fm6_env_knob(t, vp) >= 0)
        want = fm6_env_value(t, (uint32_t)fm6_env_knob(t, vp));   /* (FM6's AMP ENV knob goes back on the number its patch gives) */
    if (sc_ed_put(vp, want))                            /* (DUCK 1/2's CHANNEL and NOTE) */
        return 1;
    if (t && vp == &t->p[P_TWTYPE])
        motion_twin_set(t, P_TWTYPE, d->def);           /* (cloud job H: TYPE and LINK reset through their setters) */
    else if (t && vp == &XV(t, X_LINK))
        motion_twin_set(t, XWID(X_LINK), d->def);
    else
        *vp = (int16_t)want;
    if (t && vp >= t->p && vp < t->p + EXT_P_LEN && morph_view_on((uint32_t)(t - trk))) {   /* the fader off A: the reset means the value shown and heard (the extension slots too) */
        int32_t v = reset_stored((uint32_t)(t - trk), (uint32_t)(vp - t->p), want, d);
        if (v != want)
            *vp = (int16_t)(want = v);
    }
    if (vp == &song.g[G_DMODE])
        dly_mode_changed(was);                          /* MODE reset to DIGITAL: an unchanged CHANCE of the unit's own goes back to 0 */
    else if (vp == &song.g[G_DMDEP])
        dmd_auto = 0;
    if (t && vp >= t->p && vp < t->p + EXT_P_LEN) {
        motion_capture(t, (uint32_t)(vp - t->p), (int16_t)want);   /* (the extension slots too, as edit_param; the value put back, not read again: a lock's step may have started during the search) */
        ml_knob(t, (uint32_t)(vp - t->p));
    }
    (void)name;
    return 1;
}
static int reset_say(const char *name)
{
    (void)name;
    return 1;
}
static void tide_home(uint32_t mask);                  /* (tide_ui.c) */
/* HOME as the sound: each knob back to the loaded sound's value (home_reset). The MORPH page of before: K1 back to the Original sound, as OCT- + K1 on AUTO TIDE (tide_home: the glide stops); K2..K4 the macro's parameters back to the loaded
 * sound's values (morph.c h1_orig), on the part(s) the selection names (a global once: h1_gorig); a card the selection hides (DELAY with SENDS OFF): nothing (2) */
#if TIDE_HOME
static int reset_morph(uint32_t k) { return home_reset(k); }
#else
static int reset_morph(uint32_t k)
{
    uint32_t mask = morph_mask(song.sel), p, j, wm = 0;
    const kn_e *en = KN_E[kn_cur()][(k - 1u) % 3u];
    if (k == 0u) {
        tide_home(mask);
        ui_message("BACK TO ORIGINAL");
        return 1;
    }
    for (p = 0; k == 3u && p < NSHOWN; p++)              /* (b21: a WAVE part's K4 is WARP AMOUNT: back to the sound's, morph.c h1_worig) */
        if (((mask >> p) & 1u) && h1_wrp(&trk[p])) {
            wm |= 1u << p;
            trk[p].p[P_E2] = h1_worig[p];
            motion_capture(&trk[p], P_E2, trk[p].p[P_E2]);
            ml_knob(&trk[p], P_E2);
        }
    mask &= ~wm;
    if (!mask)
        return 1;
    if (en[0].ix < KN_NP ? card_hidden_vp(&trk[(wm >> song.sel) & 1u ? song.sel ^ 1u : song.sel].p[KN_ID[en[0].ix]]) : card_hidden_vp(&song.g[KN_ID[en[0].ix]]))
        return wm ? 1 : 2;
    for (j = 0; j < 3u; j++) {                           /* (all of the macro's parameters back to the sound's; the lead's learn last) */
        uint32_t ix = en[2u - j].ix, id = KN_ID[ix];
        if (!en[2u - j].mul)
            continue;
        kn_acc[(k - 1u) % 3u][2u - j] = 0;
        if (ix >= KN_NP) {
            song.g[id] = h1_gorig[ix - KN_NP];
            continue;
        }
        for (p = 0; p < NSHOWN; p++)
            if ((mask >> p) & 1u) {
                trk[p].p[id] = h1_orig[p][ix];
                if (id == P_DKDEP)
                    trk[p].p[P_DKSRC] = (int16_t)h1_orig[p][K_DKS];
                motion_capture(&trk[p], id, trk[p].p[id]);
                ml_knob(&trk[p], id);
            }
    }
    return 1;
}
#endif
static int reset_perf(uint32_t k)
{
    if (k == 0u) {
        morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
        return reset_say("MORPH");
    }
    if (k == 1u) {
        perf_space = 0;
        return reset_say("SPACE");
    }
    if (k == 2u) {
        perf_filt = 0;
        return reset_say("KILL");
    }
    perf_depth = 100;
    return reset_say("DEPTH");
}
static int reset_scale(uint32_t k)
{
    if (k == 0u) {
        scale_g = SCALE_D.def;
        return reset_say("SCALE");
    }
    if (k == 1u) {
        root_g = ROOT_D.def;
        return reset_say("ROOT");
    }
    return 0;
}
static int reset_mods(uint32_t k)                       /* GLO > MODULES: the switch to its default, ON */
{
    if ((k & 3u) < 2u)
        mods_run_put(k & 3u, 1u);                       /* (ARP, SEQ: FOLLOWS PATCH) */
    else
        mods_put(1u << (k & 3u), 0u);
    return 1;                                           /* (reset to ON, no "RESET .." message over the title) */
}
static int reset_glo(uint32_t k)                        /* GLO's MIXER: K1 LEVEL 1, K2 LEVEL 2, K3 PAN 1, K4 PAN 2 (PAN in DUEL: no card, no reset) */
{
    static const char *const GN[4] = {"LEVEL 1", "LEVEL 2", "PAN 1", "PAN 2"};
    uint32_t id = (k >> 1) & 1u ? P_PAN : P_LEVEL;
    track_t *t = &trk[k & 1u];
    if (id == P_PAN && duell_mode_req == DM_SPLIT)
        return 2;                                       /* (no card: the knob does nothing, OCT- was a modifier) */
    return reset_desc(&TP[id], &t->p[id], t, GN[k & 3u]);
}
static int knob_reset(uint32_t k)
{
    const page_t *pg = cur_page();
    const scope_ops_t *op = scope_ops(pg->scope);
    const param_desc_t *d;
    int16_t *vp;
    if (act_cols())
        return 0;
    if (op)                                             /* a page with a controller of its own (ui.c SCOPE_OPS) */
        return op->reset ? op->reset(k) : 0;
    if (page_compacts(pg)) {                            /* T0227: knob k is the k-th card that shows (ui_screen.c page_cards); none: nothing to reset */
        k = knob_slot(pg, k);
        if (k > 3u)
            return 2;
    }
    if (pg->graph == GR_EVENTS || (pg->graph == GR_ENGINE && k == 0u) || pg->graph == GR_BROWSE || pg->graph == GR_PATS ||
        (pg->graph == GR_MOD && k == 0u) || fop_page(pg->graph) ||
        (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT))
        return 0;
    d = page_desc(pg, k, &vp);
    if (d && vp && pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN && d->max != d->min && !(d->label && d->label[0] == '-') && !card_hidden_vp(vp) &&
        morph_b_mode(song.sel, (uint32_t)(vp - TSEL->p)) == 1u) {   /* EDITABLE B: at the B end the reset is End B's value to the default, A stays */
        morph_b_set(song.sel, (uint32_t)(vp - TSEL->p), d->def);
        return 1;
    }
    return reset_desc(d, vp, pg->scope == SC_GLOBAL ? 0 : TSEL, 0);
}
