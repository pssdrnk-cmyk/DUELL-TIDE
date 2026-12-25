/* SPDX-License-Identifier: GPL-3.0-only */
/* The TIDE pages tell the truth (audit 2026-11-04, lane C: C5, C6, C10 and B03 / C1 / C2), on the real sources with the stubs of tests/ui_test.c:
 *   STEP      the roll's playhead is the step the sequencer plays: an ARP SEQ part at another rate than its steps (every note-on of the arp is a step
 *             with its own note; the page drawn right after it has the playhead on that step's column), and the steps past the loop (SLEN)
 *             are drawn dim (they do not play now)
 *   CUSTOM    TIDE SETTINGS > STYLE: one OCT- off CUSTOM and one OCT+ back leaves the values the player had
 *   INERT     a row that does nothing now (REC while the notes come from the box) has its value dim, and knob 1's line names what is missing;
 *             a row that acts (ARC in EVOLVE and in TRAVEL) has it in the theme colour, and the line names the play position
 *   ARC       AUTO TIDE's status keeps the trip ("B 5/16") while the ARC shape ("RISE 3/6") is shown
 *   CLOCK     TEMPO's CLOCK card says what an external clock does: AUTO its source, USB and TRS MIDI when no clock arrives
 *   LINE      AUTO TIDE's knob-1 line says something in every state of the glide: no text is too wide for the room beside the A-B rail (k1_line leaves such a text out)
 * Built and run by host_tests.sh (name uitruth). */
#define UI_TEST_NO_MAIN 1
#define UI_TEXT_CAPTURE 1                                        /* (the texts drawn: rows_has reads knob 1's line) */
#include "ui_test.c"

static unsigned checks, failures;
#define CHECK(label, cond) do { checks++; if (!(cond)) { failures++; printf("uitruth: FAIL %s\n", label); } } while (0)

static void run_blocks(uint32_t n)
{
    int32_t out[2 * CTL];
    while (n--)
        mix_block(out, CTL);
}
static int px_is(int32_t x, int32_t y, uint16_t c)
{
    uint16_t v = host_screen[y * 240 + x];
    return v == c || v == swap16(c);
}
static uint32_t col_sum(int32_t x0, int32_t x1, int32_t y0, int32_t y1)   /* the colours over a block of the screen, summed */
{
    uint32_t s = 0, x, y;
    for (y = (uint32_t)y0; y < (uint32_t)y1; y++)
        for (x = (uint32_t)x0; x < (uint32_t)x1; x++)
            s += host_screen[y * 240 + x] * (1u + (x & 3u));
    return s;
}
static int dots(int32_t x0, int32_t x1, int32_t y0, int32_t y1, uint16_t c)
{
    int32_t x, y, n = 0;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += px_is(x, y, c);
    return n;
}

/* ---- STEP: the playhead of an ARP SEQ part ---- */
static void test_roll_playhead(void)
{
    uint32_t i, blk, heard = 0, right = 0, ons = 0;
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    gl.on = gl.armed = 0;
    song.sel = 0; SEL_BOTH = 0;
    trk[0].p[P_SLEN] = 16;
    for (i = 0; i < NSTEP; i++)
        trk[0].step[i] = (step_t){{0}, 0, ST_REST, 0, 100, 0};
    for (i = 0; i < 16u; i++)
        trk[0].step[i] = (step_t){{(uint8_t)(40u + i)}, 1, ST_NOTE, 0, 100, 0};
    trk[0].p[P_AMODE] = AM_SEQ, trk[0].p[P_ARATE] = 3, trk[0].p[P_APROB] = 127, trk[0].p[P_SQNT] = 1, trk[0].p[P_MUTE] = 0;
    trk[0].nheld = 0;
    trk[0].seq_active = 1;
    trk[1].p[P_MUTE] = 1;
    song.g[G_BPM] = 240;
    song.g[G_CLOCK] = 0;
    midi_pch[0] = 0;
    midi_pch[1] = 1;
    usb.config = 1;
    go_page(GR_ROLL);
    ui.cursor = 0; ui.bank = 0;
    transport_req = 1u; frame(); frame();
    mo_w = mo_r = 0;
    for (blk = 0; blk < 4000u && heard < 40u; blk++) {
        uint32_t step = 0xFFFFu, c, found = 16u;
        int best;
        run_blocks(1);
        while (mo_r != mo_w) {
            uint32_t e = midi_out_q[mo_r % MQ];
            mo_r++;
            if (((e >> 8) & 0xF0u) == 0x90u && !((e >> 8) & 1u))
                step = (ons++) % 16u;                    /* (the arp starts at step 0 and plays every step: its k-th note-on is step k - 1 of the loop) */
        }
        if (step >= 16u)
            continue;
        ui.force = 1;
        ui_draw();
        for (c = 0, best = 0; c < 16u; c++) {                    /* (the column whose line at x + 6 is mostly the accent colour: notes draw over parts of it) */
            int n = dots(PR_X0 + (int32_t)c * PR_CW + 6, PR_X0 + (int32_t)c * PR_CW + 7, PR_WY0, PR_WY1, T_ACCENT);
            if (n > best)
                best = n, found = c;
        }
        c = best > (PR_WY1 - PR_WY0) / 3 ? found : 16u;
        heard++;
        right += c == step;
    }
    printf("uitruth: STEP playhead on the arp's step: %u of %u note-ons\n", right, heard);
    CHECK("STEP: an ARP SEQ part was heard", song.playing && heard >= 40u);
    CHECK("STEP: the playhead is the step the arp plays (every note-on)", heard >= 40u && right == heard);
    transport_req = 2u; frame(); frame();
}

/* ---- STEP: the steps past the loop (SLEN) are dim (b21: POLY's shortened loop went) ---- */
static void test_roll_poly_dim(void)
{
    uint32_t i, a, b, c, d;
    int32_t x13, x3;
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    song.sel = 0;
    trk[0].p[P_SLEN] = 16;
    trk[0].p[P_AMODE] = 0;
    for (i = 0; i < 16u; i++)
        trk[0].step[i] = (step_t){{60}, 1, ST_NOTE, 0, 100, 0};
    go_page(GR_ROLL);
    ui.cursor = 0; ui.bank = 0;
    x13 = PR_X0 + 13 * PR_CW;
    x3 = PR_X0 + 3 * PR_CW;
    ui.force = 1; frame();
    a = col_sum(x13 + 1, x13 + PR_CW, PR_WY0 + 4, PR_WY1 - 4);
    c = col_sum(x3 + 1, x3 + PR_CW, PR_WY0 + 4, PR_WY1 - 4);
    trk[0].p[P_SLEN] = 12;
    ui.force = 1; frame();
    b = col_sum(x13 + 1, x13 + PR_CW, PR_WY0 + 4, PR_WY1 - 4);
    d = col_sum(x3 + 1, x3 + PR_CW, PR_WY0 + 4, PR_WY1 - 4);
    trk[0].p[P_SLEN] = 16;
    CHECK("STEP: step 14 past a 12-step loop is dimmer than at full length", a != b);
    CHECK("STEP: step 4 inside the loop is unchanged", c == d);
}

/* ---- STYLE: CUSTOM comes back ---- */
static void test_style_custom(void)
{
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    gl.on = gl.armed = 0;
    tide_style_apply(STY_DUB);
    gl.mode = GM_WANDER; gl.time = 2; gl.wait = 1; sqm_arc = 2; morph_wlvl = 3;
    frame();
    CHECK("CUSTOM: a hand edit turns STYLE to CUSTOM", tide_style == STY_CUSTOM);
    jl_sel = JL_STYLE;
    tide_list_oct(1u);                                       /* OCT-: CUSTOM -> DRONE (the last style) */
    CHECK("CUSTOM: OCT- picks DRONE and applies it", tide_style == STY_DRONE && gl.mode == GM_WANDER && gl.time == 6u && sqm_arc == 0u);
    tide_list_oct(2u);                                       /* OCT+: back onto CUSTOM */
    CHECK("CUSTOM: OCT+ is CUSTOM again", tide_style == STY_CUSTOM);
    CHECK("CUSTOM:   with the player's five values back", gl.mode == GM_WANDER && gl.time == 2u && gl.wait == 1u && sqm_arc == 2u && (morph_wlvl & 3u) == 3u);
    tide_list_oct(1u); tide_list_oct(1u); tide_list_oct(2u); tide_list_oct(2u);   /* DRONE, PEAK, DRONE, CUSTOM */
    CHECK("CUSTOM: and again after two presets in between", tide_style == STY_CUSTOM && gl.mode == GM_WANDER && gl.time == 2u && sqm_arc == 2u && (morph_wlvl & 3u) == 3u);
    frame();
    CHECK("CUSTOM: it stays CUSTOM (the values are not a preset's)", tide_style == STY_CUSTOM);
}

/* ---- TIDE SETTINGS: rows that do nothing now ---- */
static int inert_look(uint32_t row, uint32_t line)       /* row's value with STYLE picked: 1 theme colour, 2 dim (0 neither); then row `line` picked for knob 1's line */
{
    uint32_t sel = row + 1u, top = sel >= 4u ? sel - 3u : 0u;   /* (B16: the list shows 4 rows; pick the row after `row`, so `row` is in view and not picked) */
    int32_t y = UT_L5_Y0 + (int32_t)(row - top) * UT_L5_PITCH, x1 = UT_L5_X + UT_L5_W - 4, x0 = x1 - 90;
    int r;
    jl_sel = (uint8_t)sel;
    ui.force = 1; ui_draw();
    r = dots(x0, x1, y, y + UT_L5_H, T_DIM) > 0 ? (dots(x0, x1, y, y + UT_L5_H, T_THEME) == 0 ? 2 : 0) : dots(x0, x1, y, y + UT_L5_H, T_THEME) > 0;
    jl_sel = (uint8_t)line;
    ui.force = 1; ui_draw();
    return r;
}
static void test_inert_rows(void)
{
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    gl.on = gl.armed = 0;
    go_title("TIDE SETTINGS");
    gl.mode = GM_WANDER; morph_musical = 1;
#define LINE_FREE() rows_has(0, 80, PLS_NAME[play_pos()])        /* (nothing is missing: the line names the play position in the hint's place) */
    CHECK("INERT: EVOLVE, MUSIC: ARC's value in the theme colour", inert_look(JL_ARC, JL_ARC) == 1);
    CHECK("INERT:   and knob 1's line names the play position", LINE_FREE());
    notes_box = 1;
    CHECK("INERT: the notes come from the box: REC's value is dim", inert_look(JL_REC, JL_REC) == 2);
    CHECK("INERT:   knob 1's line says NOTES: BOX", rows_has(0, 80, "NOTES: BOX") && !LINE_FREE());
    notes_box = 0;
    CHECK("INERT:   and off the box it acts", inert_look(JL_REC, JL_REC) == 1 && LINE_FREE());
    morph_musical = 0;
    CHECK("INERT: ROLL TYPE SMART: ARC still acts (no gate on ROLL TYPE)", inert_look(JL_ARC, JL_ARC) == 1 && LINE_FREE());
    morph_musical = 1; gl.mode = GM_JOURNEY;
    CHECK("INERT: TRAVEL: AMOUNT acts, knob 1's line names nothing", inert_look(JL_AMOUNT, JL_AMOUNT) == 1 && LINE_FREE());
    CHECK("INERT:   .. ARC acts", inert_look(JL_ARC, JL_GMODE) == 1);
    CHECK("INERT: a row that always acts (MODE) names nothing", LINE_FREE());
    gl.mode = GM_WANDER;
}

/* ---- TIDE SETTINGS: knobs 2 .. 4 turn the picked row's value, a mark shows where the window is in the list (audit C12) ---- */
static void test_list_knobs(void)
{
    ui_power_on(); frame();
    go_title("TIDE SETTINGS");
    sqm_arc = 0;
    jl_sel = JL_ARC;                                         /* (b21: ARC, three values, as TARGET was) */
    tide_knob(1u, 1);
    CHECK("LIST: knob 2 right is the next value", sqm_arc == 1u);
    tide_knob(3u, 7);
    CHECK("LIST: knob 4 right, a step an event", sqm_arc == 2u);
    tide_knob(2u, 1);
    CHECK("LIST: it stops at the last value", sqm_arc == 2u);
    tide_knob(2u, -3);
    CHECK("LIST: knob 3 left is the one before", sqm_arc == 1u && jl_sel == JL_ARC);
    CHECK("LIST: the row names say what they do (D9)", !strcmp(JL_NAME[JL_AMOUNT], "AMOUNT") && !strcmp(JL_NAME[JL_GMODE], "MODE") && !strcmp(jl_vname(JL_GMODE, 0), "EVOLVE") && !strcmp(jl_vname(JL_GMODE, 1), "TRAVEL") &&
          !strcmp(jl_vname(JL_ARC, 1), "RISE"));
    sqm_arc = 1; sqm_auto = 0;
    CHECK("LIST: a hand drop with no automatic tide says what it needs", !strcmp(tarc_drop_hand(), "DROP NEEDS TIDE RUNNING"));
    sqm_arc = 0;
    jl_sel = JL_STYLE;
    ui.force = 1; ui_draw();
    CHECK("LIST: the scroll mark is at the top with the first row picked", px_is(236, UT_L5_Y0 + 2, T_MID) && px_is(236, UT_L5_Y0 + 4 * UT_L5_PITCH - 2, T_RAISE));
    jl_sel = JL_N - 1;
    ui.force = 1; ui_draw();
    CHECK("LIST:   and at the bottom with the last", px_is(236, UT_L5_Y0 + 4 * UT_L5_PITCH - 2, T_MID) && px_is(236, UT_L5_Y0 + 2, T_RAISE));
}

/* ---- AUTO TIDE: the ARC line keeps the trip ---- */
static void test_arc_trip(void)
{
    char l[40];
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    song.playing = 1;
    gl.on = 1; gl.mask = 3; gl.armed = 0; gl.hold = 0; gl.mode = GM_JOURNEY; gl.to = 1; gl.prog = 0; gl.time = 2;
    sqm_arc = 1; sqm_auto = 3; tarc.run = 1; tarc.phase = AP_RISE; tarc.len = 6; tarc.left = 4; tarc.hand = 0;
    tide_status(l);
    CHECK("ARC: the shape stays (RISE 3/6)", !strncmp(l, "RISE 3/6", 8));
    CHECK("ARC: and the trip's direction and bar follow (B 1/..)", strstr(l, "  B 1/") != 0);
    gl.to = 0;
    tide_status(l);
    CHECK("ARC: a trip to A says A", strstr(l, "  A 1/") != 0);
    tarc.hand = 1;
    tide_status(l);
    CHECK("ARC: DROP NEXT still shows (its room: the line is full with both)", strstr(l, "DROP NEXT") != 0);
    sqm_arc = 0; tarc.run = 0; tarc.hand = 0;
    tide_status(l);
    {   /* (b10 item 6: TRAVEL names the sound it goes to, the selected part's end A) */
        char nm[24], w[48];
        tide_end_name(song.sel, 0u, nm);
        str_cpy(w, "TRAVEL TO ", sizeof w);
        str_cpy(w + 10, nm, sizeof w - 10u);
        CHECK("ARC: no ARC: the trip line as before, TRAVEL naming where it goes", !strncmp(l, w, str_len(w)) && nm[0]);
    }
    song.playing = 0; gl.on = 0;
}

/* ---- TEMPO: the CLOCK card's state ---- */
static int clock_card(uint32_t k, uint32_t lock, uint32_t seen, const char *val, const char *state)   /* the card's value and the state after it (0: none) */
{
    uint32_t i, v = 0, s = 0, other = 0;
    song.g[G_CLOCK] = (int16_t)k;
    frames(200);
    midi_clock.lock = (uint8_t)lock; midi_clock.seen = (uint8_t)seen; midi_clock.last_ms = fm1_ms;
    ui.force = 1;
    txt_n = txt_pend = txt_grid = 0; txt_on = 1; ui_draw(); txt_on = 0;
    for (i = 0; i < txt_n; i++) {
        const char *t = txt_log[i].s;
        while (*t == ' ')
            t++;
        v += !strcmp(t, val);
        s += state && !strcmp(t, state) && txt_log[i].x1 <= 238;
        other += (!strcmp(t, "USB") || !strcmp(t, "TRS MIDI") || !strcmp(t, "NO CLOCK") || !strcmp(t, "INTERNAL")) && strcmp(t, val) && (!state || strcmp(t, state));
    }
    if (v != 1u || (state && s != 1u) || other)
        printf("  (CLOCK %s: the value %u times, the state '%s' %u times, another state %u)\n", val, (unsigned)v, state ? state : "", (unsigned)s, (unsigned)other);
    return v == 1u && (!state || s == 1u) && !other;
}
static void test_clock_card(void)
{
    ui_power_on(); frame();
    transport_req = 2u; frame(); frame();
    go_title("TEMPO"); frames(300);
    CHECK("CLOCK: AUTO on the internal clock, INTERNAL: no state (the TEMPO card is there)", clock_card(CLK_AUTO, 0, 0, "AUTO", 0) && clock_card(0, 0, 0, "INTERNAL", 0));
    CHECK("CLOCK: AUTO names the port it follows: USB, TRS MIDI", clock_card(CLK_AUTO, 1, 1, "AUTO", "USB") && clock_card(CLK_AUTO, 2, 1, "AUTO", "TRS MIDI"));
    CHECK("CLOCK: USB and TRS MIDI with no clock arriving: NO CLOCK", clock_card(1, 0, 0, "USB", "NO CLOCK") && clock_card(2, 0, 0, "TRS MIDI", "NO CLOCK"));
    CHECK("CLOCK: .. and with one: the port only", clock_card(1, 0, 1, "USB", 0) && clock_card(2, 0, 1, "TRS MIDI", 0));
    {   /* (on the page as it stands: the card follows the clock, no whole redraw) */
        static uint16_t was[240 * 80];
        song.g[G_CLOCK] = 1; midi_clock.seen = 1; midi_clock.last_ms = fm1_ms; frames(100);
        midi_clock.last_ms = fm1_ms - 2000u; frame(); frame();
        memcpy(was, &host_screen[240 * 60], sizeof was);
        ui.force = 1; frame();
        CHECK("CLOCK: the clock stops arriving: the card says it at once", clock_state() == 2u && !memcmp(was, &host_screen[240 * 60], sizeof was) && clock_card(1, 0, 0, "USB", "NO CLOCK"));
    }
    song.g[G_CLOCK] = CLK_AUTO; midi_clock.lock = 0; midi_clock.seen = 0; frames(200);
}

/* ---- AUTO TIDE: knob 1's line, every state ---- */
static char line_t[48];                                          /* the text at the right of the rail */
static int32_t line_b;                                           /* the rail's B */
static void line_draw(void)                                      /* (drawn at once: a frame would run the glide on) */
{
    uint32_t i;
    line_t[0] = 0; line_b = -1; ui.force = 1;
    txt_n = txt_pend = txt_grid = 0; txt_on = 1; ui_draw(); txt_on = 0;
    for (i = 0; i < txt_n; i++)
        if (txt_log[i].y0 >= UT_A_K1_Y && txt_log[i].y1 <= UT_A_K1_Y + UT_A_K1_H) {
            if (!strcmp(txt_log[i].s, "B"))
                line_b = txt_log[i].x0;
            else if (txt_log[i].s[0] && txt_log[i].s[1])
                snprintf(line_t, sizeof line_t, "%s", txt_log[i].s);
        }
}
static int line_is(const char *w, int32_t b)
{
    int ok;
    line_draw();
    ok = !strcmp(line_t, w) && line_b == b;
    if (!ok)
        printf("  (knob 1's line reads '%s', wanted '%s'; B at %d, wanted %d)\n", line_t, w, (int)line_b, (int)b);
    return ok;
}
static void test_line(void)
{
    uint32_t m, a, p, w, h, blank = 0, n = 0;
    int32_t b0;
    ui_power_on(); frame();
    go_title("AUTO TIDE"); frames(300);
    gl.on = 0; sqm_arc = 0;
    line_draw(); b0 = line_b;
    gl.on = 1; gl.mask = 3; gl.to = 1; gl.mode = GM_WANDER; gl.tt = gl.time = 4; gl.prog = (11u << GLIDE_Q) / 16u; gl.hold = 0;
    gl.armed = 1; song.playing = 1;
    CHECK("LINE: armed while the music plays: STARTS NEXT BAR, the rail as long as at rest", line_is("STARTS NEXT BAR", b0));
    song.playing = 0;
    CHECK("LINE: armed while it is stopped: PRESS PLAY", line_is("PRESS PLAY", b0));
    gl.armed = 0;
    CHECK("LINE: STOP has paused it: PAUSED", line_is("PAUSED", b0));
    song.playing = 1; gl.hw[0] = (uint8_t)(1u << song.sel); gl.hq[song.sel] = 0;
    line_draw();
    CHECK("LINE: a hand holds the part: HAND and the bars left", !strncmp(line_t, "HAND  ", 6) && strstr(line_t, " BARS") && line_b == b0);
    gl.hw[0] = 0;
    CHECK("LINE: the trip", line_is("TO B  12/16", b0));
    sqm_arc = 1; sqm_auto = 3; tarc.run = 1; tarc.len = 6; tarc.left = 2; tarc.phase = AP_RISE; tarc.hand = 1;
    CHECK("LINE: a drop by hand waits: the ARC's phase and DROP NEXT", line_is("RISE  DROP NEXT", b0));
    tarc.hand = 0; tarc.phase = AP_RECOVER;
    CHECK("LINE: no room for the ARC's phase and the trip: the trip", line_is("TO B  12/16", b0));
    for (m = 0; m < 2u; m++)
        for (a = 0; a < 2u; a++)
            for (p = 0; p < (a ? 5u : 1u); p++)
                for (w = 0; w < 2u; w++)
                    for (h = 0; h < 2u + 12u; h++) {             /* (0 none, 1 a drop by hand, 2 .. a hand on the fader for that many bars) */
                        gl.mode = m ? GM_JOURNEY : GM_WANDER;
                        sqm_arc = (uint8_t)a; sqm_auto = a ? 3u : 0u; tarc.run = (uint8_t)a; tarc.phase = (uint8_t)p; tarc.hand = h == 1u;
                        gl.hold = (uint8_t)w; gl.hw[0] = h > 1u ? (uint8_t)(1u << song.sel) : 0u; gl.hq[song.sel] = (uint8_t)(h > 1u ? h - 2u : 0u);
                        line_draw();
                        n++;
                        if (!line_t[0]) {
                            blank++;
                            if (blank < 6u)
                                printf("  (no text: %s, ARC %s, wait %u, hand %u)\n", m ? "TRAVEL" : "EVOLVE", a ? tarc_name() : "OFF", (unsigned)w, (unsigned)h);
                        }
                    }
    CHECK("LINE: EVOLVE and TRAVEL, every phase of the ARC, waiting, a drop by hand, a hand on the fader: the line always says something", n == 336u && !blank);
    {   /* TRAVEL names where it goes: every sound of every engine, whole (the number and the name) */
        uint32_t e, j, cut = 0;
        n = 0;
        gl.mode = GM_JOURNEY; gl.hw[0] = 0; gl.hold = 0; sqm_arc = 0; tarc.run = 0; tarc.hand = 0; song.playing = 0;
        for (e = 0; e < NENGINES; e++) {
            if (!eng_ok(e))
                continue;
            song.sel = 0; gl.on = 0; select_engine(e); frame(); morph_ready(0);
            for (j = 0; j < ds_count(e); j++) {
                char nm[24];
                if (!morph_to_sound(0, 1u, j))
                    continue;
                tide_end_name(0, 1u, nm);
                gl.on = 1; gl.mask = 1; gl.to = 1; gl.armed = 0; song.playing = 1;
                line_draw();
                gl.on = 0; song.playing = 0;
                n++;
                if (nm[0] != '#' || !strstr(line_t, nm)) {
                    cut++;
                    if (cut < 6u)
                        printf("  (TRAVEL to %s reads '%s')\n", nm, line_t);
                }
            }
        }
        CHECK("LINE: TRAVEL names the factory sound it goes to, whole", n > 100u && !cut);
    }
    gl.on = 0; gl.hw[0] = 0; gl.hold = 0; sqm_arc = 0; tarc.run = 0; tarc.hand = 0; song.playing = 0;
}

/* ---- the footer: a JRNY / MORPH TO destination keeps the "#NN" of the Original's label (audit C11) ---- */
static void test_footer_number(void)
{
    char a[20], b[20], want[20];
    uint32_t e, j, r;
    ui_power_on(); frame();
    e = trk[0].eng_req % NENGINES;
    j = (trk[0].preset + 1u) % ds_count(e);
    morph_ready(0);
    CHECK("footer: the destination can be set", morph_to_sound(0, 1u, j));
    tide_part_name(0, a);
    CHECK("footer: at A the part's own label has its number", a[0] == '#');
    morph_do(MQ_FADER, 1u, 127u);
    frame();
    tide_part_name(0, b);
    r = ds_list_rank(e, j);
    want[0] = 0;
    if (r < UP_USER0 && !up_used(r)) {
        up_slot_label(want, r);
        str_cpy(want + str_len(want), " ", 2);
    }
    str_cpy(want + str_len(want), ds_name(e, j), 16);
    CHECK("footer: at B the destination shows its number and name", !strcmp(b, want) && strcmp(a, b));
}

/* the footer numbers a destination past the 124 slots too, as PATCHES numbers it: audit PR 1 T1. The expected text is
 * built from the list's own table (DS_SHOW, b24), not from tide_part_name's own branch */
static void test_footer_number_past_slots(void)
{
    char b[20], want[20], num[8];
    uint32_t n, no, e = 0, j = 0, ranks = 0, last = UP_BANK + UP_NXTRA - 1u;
    ui_power_on(); frame();
    for (n = UP_USER0; n <= last; n++) {                 /* ranks 124 .. : the first and the last are tried */
        uint32_t ee, jj = 0;
        ee = ds_list_at(n, &jj);
        if (ds_list_rank(ee, jj) != n)
            continue;
        e = ee; j = jj; ranks++;
        trk[0].engine = trk[0].eng_req = (uint8_t)e; trk[0].user = 0;
        trk[0].preset = (uint8_t)((j + 1u) % ds_count(e));   /* (the part plays another sound: the label must come from the destination) */
        morph_ready(0);
        CHECK("footer past the slots: the destination can be set", morph_to_sound(0, 1u, j));
        morph_do(MQ_FADER, 1u, 127u);
        frame();
        tide_part_name(0, b);
        for (no = 0; no < DS_N && DS_SHOW[no] != DS_ENG_AT[e] + j; no++) ;
        fmt_int(num, (int32_t)(no + 1u));
        want[0] = '#'; want[1] = 0;
        str_cpy(want + 1, num, 8);
        str_cpy(want + str_len(want), " ", 2);
        str_cpy(want + str_len(want), ds_name(e, j), 16);
        CHECK("footer past the slots: the destination shows #NNN and its name", !strcmp(b, want));
        if (n > UP_USER0 && n < last)
            n = last - 1u;                               /* (the first and the last place) */
    }
    CHECK("footer past the slots: the list has places there to try", ranks >= 2u);
}

int main(void)
{
    test_roll_playhead();
    test_roll_poly_dim();
    test_style_custom();
    test_inert_rows();
    test_list_knobs();
    test_arc_trip();
    test_line();
    test_clock_card();
    test_footer_number();
    test_footer_number_past_slots();
    printf("uitruth: %u checks, %u failed\n", checks, failures);
    return failures ? 1 : 0;
}
