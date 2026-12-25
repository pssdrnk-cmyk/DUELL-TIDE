/* SPDX-License-Identifier: GPL-3.0-only */
/* MENU > MIDI > NOTES (TIDE b21, core.h notes_box): UNIT, the default, or BOX: the notes come from a sequencer outside and the unit is the sound alone.
 *   PLAYS    a part with an arp, HOLD ALL, a chord, strum and a scale: on BOX one MIDI note is that one note, off the scale too, and ends with its note-off; on UNIT the
 *            chord and the scale act as before
 *   SWITCH   a chord latched by HOLD and an arp that runs end when NOTES goes to BOX, nothing hangs; back on UNIT the arp, the chord and the scale play again and no stored
 *            value of either part, no pattern step and no MODULES switch has moved
 *            also: ARP TARGET with HOLD keeps only what the arp latched, GROUND latches nothing on BOX
 *   STEPS    PLAY runs on BOX (the clock), no stored step sounds; REC cannot be armed and a recording ends with the switch
 *   PANEL    ARP, SEQ, SCL and REC open nothing and say where the switch is; the pages are out of the page order and back on UNIT; a page that goes takes the screen to HOME
 *   RESO     the RESO reverb is tuned to the SCALE as it is set
 *   STORED   TIDE's own record keeps it over a power cycle; a record without the field (every build before b21) reads UNIT
 * Built and run by host_tests.sh (name: notesbox): the UI sources against ui_test.c's stub display and knobs. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static int bad;
static void expect(const char *what, int ok)
{
    printf("notesbox: %-120s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static uint8_t heard[128];                             /* the notes part 1 has started since hear() */
static void run(uint32_t ms)                           /* the main loop and the audio together (chordkeep_test.c): 16 ms frames with the audio blocks that fall in them */
{
    static uint32_t acc;
    uint32_t i, k;
    for (i = 0; i < ms / 16u; i++) {
        int32_t out[2 * CTL];
        for (acc += (uint32_t)FS * 16u; acc >= 1000u * CTL; acc -= 1000u * CTL) {
            mix_block(out, CTL);
            for (k = 0; k < NVOICE; k++)
                if (trk[0].v[k].active && trk[0].v[k].gate)
                    heard[trk[0].v[k].note & 127u] = 1;
        }
        frame();
    }
}
static void hear(void) { memset(heard, 0, sizeof heard); }
static uint32_t nheard(void) { uint32_t i, n = 0; for (i = 0; i < 128u; i++) n += heard[i]; return n; }
static uint32_t ngate(uint32_t p) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += trk[p].v[i].active && trk[p].v[i].gate; return n; }
static void midi(uint32_t st, uint32_t d1, uint32_t d2) { midi_enqueue(st >> 4 | st << 8 | d1 << 16 | d2 << 24, 1); run(48); }
static void notes_put(uint32_t v) { menu_put(MI_NOTES, v); run(64); }

static int16_t p0[2][NELEM(trk[0].p)];
static step_t s0[2][NSTEP];
static uint32_t mods0;
static void keep(void) { uint32_t i; for (i = 0; i < 2u; i++) { memcpy(p0[i], trk[i].p, sizeof p0[i]); memcpy(s0[i], trk[i].step, sizeof s0[i]); } mods0 = mods_get(); }
static int kept(void)
{
    uint32_t i;
    int ok = mods_get() == mods0;
    for (i = 0; i < 2u; i++) ok &= !memcmp(p0[i], trk[i].p, sizeof p0[i]) && !memcmp(s0[i], trk[i].step, sizeof s0[i]);
    return ok;
}
static void start(void)                                /* DUEL, part 1 a plain sound with everything on that makes notes of its own */
{
    ui_power_on();
    frame();
    duell_mode_force(DM_SPLIT);
    song.sel = 0;
    song.g[G_ROUTE] = 0;
    notes_put(0);
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_AMODE] = 0;
    trk[0].p[P_AHOLD] = 0;
    trk[0].p[P_CHRD] = CH_MIN7;
    trk[0].p[P_VOIC] = VC_CLOSE;
    trk[0].p[P_REL] = 0;
    XV(&trk[0], X_STRUM) = 0;
    scale_g = 1; root_g = 0; offscale_g = OS_SNAP;   /* a scale that is not CHROMATIC, root C */
    run(100);
}
static uint32_t ch0(void) { return 0x90u | (uint32_t)midi_ch_get(0); }

static void plays(void)
{
    uint32_t on, off_note = 0, i, mask;
    start();
    on = ch0();
    mask = scale_set_mask();
    for (i = 1; i < 12u; i++) if (!((mask >> i) & 1u)) { off_note = 60u + i; break; }   /* a note the scale does not have */
    expect("the test's scale leaves notes out", off_note != 0u);
    hear(); midi(on, 60, 100);
    expect("UNIT: a key plays the sound's chord (MIN7: four notes)", nheard() == 4u);
    midi(on & 0x8Fu, 60, 0); run(200);
    trk[0].p[P_CHRD] = CH_OFF;
    hear(); midi(on, off_note, 100);
    expect("UNIT: a note outside the scale moves onto it", nheard() == 1u && !heard[off_note]);
    midi(on & 0x8Fu, off_note, 0); run(200);

    trk[0].p[P_CHRD] = CH_MIN7;
    XV(&trk[0], X_STRUM) = 60;
    notes_put(1);
    hear(); midi(on, 60, 100); run(400);
    expect("BOX: the chord sound plays the one note sent, no chord, no strum", nheard() == 1u && heard[60] && ngate(0) == 1u);
    midi(on & 0x8Fu, 60, 0); run(100);
    expect("  .. and it ends with its note-off", ngate(0) == 0u);
    hear(); midi(on, off_note, 100);
    expect("BOX: a note outside the scale plays as sent", nheard() == 1u && heard[off_note]);
    midi(on & 0x8Fu, off_note, 0); run(100);
    trk[0].p[P_AHOLD] = 2;                              /* HOLD ALL: the sound latches its keys */
    trk[0].p[P_AMODE] = 1;                              /* and an arp */
    hear(); midi(on, 48, 100); midi(on, 55, 100); run(1000);
    expect("BOX: two notes held on a sound with an arp and HOLD ALL sound together, nothing steps, nothing else", nheard() == 2u && heard[48] && heard[55] && ngate(0) == 2u);
    midi(on & 0x8Fu, 48, 0);
    expect("  .. the first note-off ends the first note", ngate(0) == 1u);
    midi(on & 0x8Fu, 55, 0); run(100);
    expect("  .. the second the second: HOLD keeps nothing", ngate(0) == 0u);
}

static void switching(void)
{
    uint32_t on, n;
    start();
    on = ch0();
    trk[0].p[P_AHOLD] = 2;
    keep();
    midi(on, 60, 100); midi(on & 0x8Fu, 60, 0); run(300);
    n = ngate(0);
    expect("UNIT: HOLD ALL keeps the chord sounding after the key", n == 4u);
    notes_put(1); run(300);
    expect("to BOX: the latched chord ends", ngate(0) == 0u);
    expect("  .. no stored value of a part, no step and no MODULES switch moved", kept());
    notes_put(0);
    hear(); midi(on, 60, 100); midi(on & 0x8Fu, 60, 0); run(300);
    expect("back on UNIT: the chord and HOLD ALL play again, the stored values as they were", nheard() == 4u && ngate(0) == 4u && kept());

    start();
    on = ch0();
    trk[0].p[P_CHRD] = CH_OFF;
    trk[0].p[P_AMODE] = 1;
    keep();
    hear(); midi(on, 48, 100); midi(on, 55, 100); run(1500);
    expect("UNIT: an arp steps the held keys", nheard() >= 2u && ngate(0) <= 1u);
    notes_put(1); run(300);
    midi(on & 0x8Fu, 48, 0); midi(on & 0x8Fu, 55, 0); run(300);
    expect("to BOX while the arp runs and the keys let go after it: nothing hangs", ngate(0) == 0u && kept());
    hear(); midi(on, 50, 100); run(600);
    expect("  .. the next note plays as sent", nheard() == 1u && heard[50] && ngate(0) == 1u);
    notes_put(0); run(300);
    midi(on & 0x8Fu, 50, 0); run(600);
    expect("back on UNIT with that note held, then let go: nothing hangs", ngate(0) == 0u);
    hear(); midi(on, 48, 100); midi(on, 55, 100); run(1500);
    expect("  .. the arp steps again", nheard() >= 2u && ngate(0) <= 1u);
    midi(on & 0x8Fu, 48, 0); midi(on & 0x8Fu, 55, 0); run(300);
    expect("  .. and ends with its keys", ngate(0) == 0u && kept());

    /* ARP TARGET (the key sounds, the arp moves its units) with HOLD: only a note the arp latched is held; one struck while the arp was off (BOX, MODULES) ends with its key */
    start();
    on = ch0();
    trk[0].p[P_CHRD] = CH_OFF; trk[0].p[P_AMODE] = 1; trk[0].p[P_AHOLD] = 1; trk[0].p[P_ATGT] = 1;
    run(100);
    midi(on, 60, 100); midi(on & 0x8Fu, 60, 0); run(600);
    expect("ARP TARGET and HOLD on UNIT: the latched key's voice stays", atgt_bits(&trk[0]) && ngate(0) == 1u);
    trk[0].p[P_AHOLD] = 0; run(300);
    n = ngate(0);
    trk[0].p[P_AHOLD] = 1;
    notes_put(1); midi(on, 62, 100); run(200); notes_put(0); run(100); midi(on & 0x8Fu, 62, 0); run(1000);
    expect("  .. a note held from BOX to UNIT and let go there: nothing hangs", !n && ngate(0) == 0u);
    mods_put(MODS_ARP, 1); run(100); midi(on, 62, 100); run(200); mods_put(MODS_ARP, 0); run(100); midi(on & 0x8Fu, 62, 0); run(1000);
    expect("  .. nor with MODULES' ARP switched under it", ngate(0) == 0u);
    midi(on, 60, 100); midi(on, 64, 100); midi(on & 0x8Fu, 60, 0); run(300);
    notes_put(1); run(1000);
    n = ngate(0);
    midi(on & 0x8Fu, 64, 0); run(300);
    expect("  .. to BOX with one of two latched keys still down: the other's voice ends at once, this one's with its note-off", n == 1u && ngate(0) == 0u);
    notes_put(0); run(1000);
    expect("  .. and back on UNIT the arp holds neither", !trk[0].nheld && ngate(0) == 0u);
}

/* GROUND plays by itself while the transport runs: a key latches it on UNIT; on BOX it ends as a MIDI note does, with the next beat */
static void ground(void)
{
    start();
    trk[0].p[P_CHRD] = CH_OFF; trk[0].p[P_AMODE] = 0; trk[0].p[P_AHOLD] = 0;
    trk[0].eng_req = ENGI_GROUND; run(500);
    press(B_PLAY); run(300);
    fm1_in.notes = host_notes = 1u << 7; run(300); fm1_in.notes = 0; run(3000);
    expect("GROUND on UNIT: a key latches it", ngate(0) == 1u);
    notes_put(1); run(2000);
    expect("  .. NOTES to BOX: the latched one ends", ngate(0) == 0u);
    fm1_in.notes = host_notes = 1u << 7; run(1500);
    expect("  .. a key on BOX plays while it is held", ngate(0) == 1u);
    fm1_in.notes = 0; run(2000);
    expect("  .. and ends with the beat after it", ngate(0) == 0u);
    notes_put(0); fm1_in.notes = host_notes = 1u << 7; run(300); fm1_in.notes = 0; run(3000);
    expect("  .. back on UNIT a key latches it again", ngate(0) == 1u);
    press(B_PLAY); run(300);
}

static void steps(void)
{
    uint32_t i;
    start();
    trk[0].p[P_CHRD] = CH_OFF;
    for (i = 0; i < 16u; i++) { trk[0].step[i].time = ST_NOTE; trk[0].step[i].note[0] = 60; trk[0].step[i].n = 1; trk[0].step[i].vel = 100; }
    keep();
    hear(); press(B_PLAY); run(1200);
    expect("UNIT: PLAY plays the steps", song.playing && nheard() >= 1u);
    song.rec = 1;
    notes_put(1); run(300);
    expect("to BOX while it plays and records: the steps fall silent, the clock runs on, the recording has ended", song.playing && ngate(0) == 0u && !song.rec && !rec_wait);
    hear(); run(1500);
    expect("  .. no stored step sounds", nheard() == 0u);
    press(B_REC); run(100);
    expect("  .. REC arms nothing", !song.rec && !rec_wait);
    press(B_PLAY); run(100);
    expect("  .. PLAY stops it", !song.playing);
    run(1000); press(B_PLAY); run(300);
    expect("  .. and starts it (what the clock drives runs on BOX too)", song.playing && nheard() == 0u);
    expect("  .. the pattern is as it was", kept());
    notes_put(0); run(1500);
    expect("back on UNIT the steps play again", nheard() >= 1u && kept());
    press(B_PLAY); run(300);
}

static void panel_keys(void)
{
    static const uint8_t B[4] = {B_ARP, B_SEQ, B_SCL, B_REC};
    uint32_t i, was, n = 0, hid = 0, ok = 1;
    start();
    for (i = 0; i < NPAGES; i++) n += page_notes(&PAGES[i]) && page_visible(i);
    notes_put(1);
    for (i = 0; i < NPAGES; i++) hid += page_notes(&PAGES[i]) && page_visible(i);
    expect("the pages of the arp, the steps, the scale, the chord and the patterns are out of the page order on BOX", n >= 6u && !hid);
    go_title("REVERB"); run(100);
    was = ui.page;
    for (i = 0; i < 4u; i++) { ui.msg[0] = 0; press(B[i]); ok &= ui.page == was && !ui.layer && !strcmp(ui.msg, "MENU > MIDI > NOTES IS BOX"); run(100); }
    expect("ARP, SEQ, SCL and REC open nothing on BOX and say where the switch is", ok);
    press(B_FX); run(100);
    expect("  .. another page button opens its page", PAGES[ui.page].fam == FAM_FX);
    notes_put(0);
    for (i = 0, hid = 0; i < NPAGES; i++) hid += page_notes(&PAGES[i]) && page_visible(i);
    expect("back on UNIT every page is there again", hid == n);
    press(B_ARP); run(100);
    expect("  .. ARP opens its page", PAGES[ui.page].fam == FAM_ARP);
    notes_put(1); run(100);
    expect("on that page when NOTES goes to BOX (the editor): the screen goes to a page that is there", !page_notes(&PAGES[ui.page]) && page_visible(ui.page));
}

static void reso(void)
{
    uint32_t a, b;
    start();
    a = scale_set_mask();
    notes_put(1);
    b = scale_set_mask();
    expect("the scale the RESO reverb is tuned to stays as set, the keys' reads CHROMATIC", a == b && a != 0xFFFu && scale_mask(&trk[0]) == 0xFFFu);
    notes_put(0);
    expect("  .. on UNIT both are the set scale", scale_mask(&trk[0]) == a);
}

static void stored(void)
{
    uint8_t rec[TS_N];
    start();
    notes_put(1);
    run(4000);                                          /* (saved ~2 s after the last change, while stopped) */
    expect("saved: TIDE's own record holds it", tide_store_load(rec, TS_N) && rec[TS_NOTES] == 1u);
    ui_power_on(); notes_box = 0; tide_seen_ok = 0; run(200);
    expect("  .. and a power cycle brings it back", notes_box == 1u);
    memset(rec, 0, sizeof rec);
    tide_store_load(rec, TS_NOTES);
    memset(tide_tail, 0, TIDE_TAIL_N);
    tide_store_mark(rec, TS_NOTES);                    /* a record as every build before b21 wrote it: one field shorter */
    run(200);
    notes_box = 1; tide_seen_ok = 0; run(64);
    expect("a record of an earlier build (no such field) reads UNIT", notes_box == 0u);
}

static void menu_row_to(uint32_t row)                  /* HOME held, SELECT to the row */
{
    uint32_t i;
    hold(B_HOME); run(64);
    for (i = 0; i < 80u && ui.menu_sel != row; i++) { turn(EN_SELECT, ui.menu_sel < row ? 1 : -1); frame(); }
}
/* MENU > MIDI > MIDI LEARN goes back to the page the menu was opened from: STEP is as it was, and OCT+ there is LEARN's "done", on MULTIS too */
static void learn_back(void)
{
    start();
    go_title("STEP"); page_entered(); run(100);
    menu_row_to(MI_LEARN); press(B_OCTUP); run(64);
    expect("MIDI LEARN over STEP: back on STEP, learning, the keys still enter steps", !ui.menu && ui.ml.on && roll_on() && song.seq_mode);
    press(B_OCTUP); run(64);
    expect("  .. OCT+ ends LEARN", !ui.ml.on && roll_on() && song.seq_mode);
    go_title("MULTIS"); page_entered(); run(100);
    turn(EN_K1, 1); run(64);
    menu_row_to(MI_LEARN); press(B_OCTUP); run(64);
    expect("MIDI LEARN over MULTIS: back on MULTIS, learning", !ui.menu && ui.ml.on && cur_page()->graph == GR_SLOTS);
    press(B_OCTUP); run(200);
    expect("  .. OCT+ ends LEARN and loads no multi", !ui.ml.on && !strcmp(ui.msg, "LEARN DONE"));
}

int main(void)
{
    plays();
    switching();
    ground();
    learn_back();
    steps();
    panel_keys();
    reso();
    stored();
    printf(bad ? "NOTES BOX TEST FAILED (%d)\n" : "notes box test passed\n", bad);
    return bad ? 1 : 0;
}
