/* SPDX-License-Identifier: GPL-3.0-only */
/* b24: THE NUMBERS on the screen. The 188 factory sounds are #1 .. #188 without a gap, each type one run; the player's saved sounds are U1 .. (tools/sound_numbers.json,
 * gen_duell_sounds.py: DS_SHOW, OWN_SLOT). Only the number shown is new: a record, a MIDI program, a project and a multi go by the slot as ever.
 * A player with 25 sounds in the 25 places of U1 .. U25 (made-up ones; their factory sounds are listed too), against simulated flash (patch_test.c's):
 *   1  no jump in ALL and in each TYPE's factory run, with 0, 25 and 150 saved; the number on the footer and on HOME is the list's, for every sound
 *   2  every program change of banks 0 .. 4: the sound of its place in tools/sound_numbering.pin, or the saved one; an empty USER place says "U26 EMPTY" and changes nothing
 *   3  every factory multi loaded over each of the 25, on both parts: a factory number, and SAVE offers U26
 *   4  each of the 25 deleted: SAVE still offers U26, never a place a sequencer may ask for; only the last places of a full store are those
 *   5  a sound deleted while it plays: a USER place's stays as it sounds, any other gives its place's factory sound; its star goes too, also after a restart
 *   6  ENGINE turned on a factory sound under a saved one: its number and name stay; a saved sound keeps its number and name after a restart
 *      a factory sound under another engine never takes the number, the name or the place of a sound saved in its slot (the fifth new sound of a player with 25 is saved in one that has
 *      a factory sound): one part and both saved, for every such pair of slot and sound; and it is not known by a deleted or an older sound
 *   7  SAVE with both parts; STORE FULL at 150; a saved sound past U150 (an earlier build could) does not stop the places before it
 *   8  the stars of an earlier build: a star on a slot with a factory sound goes to that sound, one on a saved sound stays
 * (The star of a slot past 128 through the editor: editor_test.c. The generator's stops: tests/numbers_gen_test.py.)
 *   build/host/numbers_test            (DUELL/host_tests.sh "numbers", run in felucca-base) */
#define PATCH_TEST_MAIN patch_main_unused
#include "patch_test.c"

#define N25 25u
#define U26 (OWN_SLOT[N25])
static int nbad;
static void nk(const char *what, int ok)
{
    printf("numbers: %-100s %s\n", what, ok ? "ok" : "FAIL");
    nbad += !ok;
}
static uint8_t nor25[sizeof nor];                       /* the flash with the 25 saved */
static void mine(uint32_t i, char *b) { snprintf(b, 13, "MINE %02u", i + 1u); }   /* (Un's name) */

static void power_on(void)                              /* the RAM gone (what the harness does not clear itself), the flash read again as main.c does */
{
    memset(fac_from, 0, sizeof fac_from);
    memset(&persist_saved, 0, sizeof persist_saved);
    persist_pending = 0;
    dead = 0;
    cut_bytes = -1;
    ui_power_on();
    persist_boot();                                       /* (before the first frame: that one saves the settings) */
    frame();
    song.playing = 0;
    song.sel = 0;
    SEL_BOTH = 0;
}
static void restart_empty(void) { memset(nor, 0xFF, sizeof nor); power_on(); }
static void start25(void) { memcpy(nor, nor25, sizeof nor); power_on(); }
static void make25(void)
{
    uint32_t i;
    char nm1[13];
    restart_empty();
    for (i = 0; i < N25; i++) {
        song.sel = 0;
        pl_load(PL_FAC + (i * 37u + 11u) % DS_N);       /* (made up: a factory sound with a RELEASE of its own) */
        trk[0].p[P_REL] = (int16_t)(20 + i);
        mine(i, nm1);
        up_store_trk(&trk[0], OWN_SLOT[i], nm1, preset_cat(trk[0].eng_req, trk[0].preset));
    }
    memcpy(nor25, nor, sizeof nor);
}
/* the music as the auto save keeps it, the power off and on, the music back */
static void restart(void)
{
    static project_store_t st;
    static project_t back;
    project_capture(&proj_scratch);
    proj_pack(&st, &proj_scratch);
    power_on();
    memset(&back, 0, sizeof back);
    proj_unpack(&back, st.raw, PROJ_STORE_SIZE);
    project_restore_runtime(&back);
    song.playing = 0;
}
static void settle_settings(void)
{
    uint32_t i;
    for (i = 0; i < 8u && persist_pending; i++) { fm1_ms += 2000u; settings_poll(); }
}
static int label_of(uint32_t part, const char *want)
{
    char b[24];
    sound_label(&trk[part], b);
    if (strcmp(b, want)) printf("numbers:   part %u reads '%s', wanted '%s'\n", part + 1u, b, want);
    return !strcmp(b, want);
}
static void ask(void)                                   /* SAVE held, as patch_save_ask does it */
{
    ui.confirm = 0;
    ui.msg_t = 0;
    memset(ui.msg, 0, sizeof ui.msg);
    patch_save_ask();
}
static int ask_says(const char *a, const char *b)
{
    char x[40] = "", y[40] = "";
    ask();
    if (!ui.confirm) { printf("numbers:   no dialog: '%s'\n", ui.msg); return 0; }
    confirm_text(x, y);
    if (strcmp(x, a) || (b && strcmp(y, b))) { printf("numbers:   the dialog reads '%s' / '%s'\n", x, y); return 0; }
    return 1;
}

/* ---- 1 ---- */
static void walk(uint32_t saved)
{
    uint32_t m, i, n, all_f = 0, bad_f = 0, bad_u = 0, bad_run = 0, bad_lab = 0, next = 1, o;
    char l[8], b[24], w[24], what[120];
    list_eng = 0;
    for (o = 0; o < LIST_N; o++) {                      /* KNOB 2's order, so a type's run starts where the one before it ended */
        uint32_t last = 0, u = 0, f = 0;
        m = LIST_ORDER[o];
        if (m == 1u) continue;                          /* (FAV: any numbers) */
        list_set(m);
        (void)preset_pos(&n);
        for (i = 0; i < n; i++) {
            uint32_t p = preset_at(i), v;
            pl_label(l, p);
            v = (uint32_t)atoi(l + 1);
            if (l[0] == '#') {
                bad_f += u != 0u || p < PL_FAC;          /* (a factory sound after a saved one) */
                if (!f) bad_run += m && v != next;
                else bad_f += v != last + 1u;
                if (!m) bad_f += v != i + 1u;
                last = v; f++;
            } else {
                bad_u += l[0] != 'U' || p >= UP_SLOTS || !up_used(p) || OWN_SLOT[v - 1u] != p || (u && v <= u) || (!m && v != i - DS_N + 1u);
                u = v;
            }
        }
        if (m) { if (f) { printf("numbers:   %-6s #%u .. #%u\n", list_name(m), next, last); next = last + 1u; } all_f += f; }
        else bad_f += f != DS_N || n != DS_N + saved;
    }
    list_set(0);
    snprintf(what, sizeof what, "1  %u saved: ALL is #1 .. #188, then U1 .. U%u, no jump; every saved sound under its own type too", saved, saved);
    nk(what, DS_N == 188u && !bad_f && !bad_u);
    nk("   each TYPE's factory sounds are one run of numbers, and together they are the 188", !bad_run && all_f == DS_N && next == DS_N + 1u);
    song.sel = 0;
    for (i = 0; i < DS_N + saved; i++) {
        uint32_t p = preset_at(i);
        char no[6], nm1[14];
        pl_load(p);
        pl_label(l, p);
        pl_name(p, nm1);
        snprintf(w, sizeof w, "%s %s", l, nm1);
        sound_label(&trk[0], b);
        (void)home_sound(0, nm1, no);
        bad_lab += strcmp(b, w) || strcmp(no, l) || preset_pos(&n) != i;
    }
    nk("   every one loaded from the list: the footer and HOME show the list's number, the cursor stays on it", !bad_lab);
}
static void t_lists(void)
{
    uint32_t k;
    restart_empty();
    walk(0u);
    start25();
    walk(N25);
    song.sel = 0;
    pl_load(PL_FAC);
    while ((k = own_free(UP_SLOTS)) < UP_SLOTS && !up_store_trk(&trk[0], k, "MORE", CAT_PAD)) ;
    walk(OWN_SAVE);
}

/* ---- 2 ---- */
static struct { uint8_t e, k; char n[16]; } pin[256];
static uint32_t pin_n;
static int read_pin(void)
{
    static const char *const EN[] = {"ANALOG", "FM6", "WHEEL", "PHYS", "NOISE", "WAVE", "GROUND", "ATMOS"};
    static const uint8_t EI[] = {0, ENGI_FM6, 7, ENGI_PHYS, 11, ENGI_WAVE, ENGI_GROUND, ENGI_ATMOS};
    char ln[200], en[20], nm1[40];
    unsigned at, ix, j;
    FILE *f = fopen("tools/sound_numbering.pin", "r");
    if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) {
        if (sscanf(ln, "%u %19s %u %39[^\r\n]", &at, en, &ix, nm1) != 4) continue;
        for (j = 0; j < NELEM(EN) && strcmp(EN[j], en); j++) ;
        if (j == NELEM(EN) || at != pin_n + 1u || at > 256u) { fclose(f); return 0; }
        pin[pin_n].e = EI[j];
        pin[pin_n].k = (uint8_t)ix;
        snprintf(pin[pin_n++].n, sizeof pin[0].n, "%.15s", nm1);
    }
    fclose(f);
    return pin_n == DS_N;
}
/* part `part` holds factory sound (e, k) as the list loads it (by engine and index, no slot), but for the ducker a program change leaves to the part */
static int fac_values(uint32_t part, uint32_t e, uint32_t k)
{
    static int16_t v[P_COUNT], x[NX];
    uint32_t i, ok = 1, sel = song.sel;
    memcpy(v, trk[part].p, sizeof v);
    for (i = 0; i < NX; i++) x[i] = XV(&trk[part], i);
    song.sel = (uint8_t)part;
    pl_load(pl_of_fac(e, k));
    song.sel = (uint8_t)sel;
    for (i = 0; i < P_COUNT; i++)
        ok &= duck_param(i) || trk[part].p[i] == v[i];
    for (i = 0; i < NX; i++)
        ok &= i == X_FAR || XV(&trk[part], i) == x[i];
    return (int)ok;
}
static void t_programs(uint32_t saved)
{
    static track_t t0[NTRK];
    static __typeof__(mph) m0;
    uint32_t b, i, tried = 0, good = 0, own = 0, empty = 0, eok = 0, none = 0, nok = 0;
    char what[140], w[32], nm1[13];
    song.sel = 1;
    for (b = 0; b < 5u; b++)
        for (i = 0; i < 128u; i++) {
            const uint32_t part = i & 1u;
            /* the place in the pin (from 1) and the slot that a saved sound of it has; bank 2 and 4: past the 128, bank 2's last four the ones the USER slots stand on */
            uint32_t pl = b == 2u && i >= 124u ? i + 1u : b == 2u || b == 4u ? 129u + i : i + 1u;
            uint32_t sl = b < 2u ? i : pl <= 124u ? pl - 1u : pl + 3u, k;
            memcpy(t0, trk, sizeof t0);
            memcpy(m0, mph, sizeof m0);
            ui.msg_t = 0;
            pc_recall(part, i, b);
            if (b < 2u && i >= 124u) {                   /* an empty USER place */
                empty++;
                snprintf(w, sizeof w, "U%u EMPTY", 26u + i - 124u);
                eok += ui.msg_t && !strcmp(ui.msg + 1, w) && !memcmp(t0, trk, sizeof t0) && !memcmp(m0, mph, sizeof m0) && song.sel == 1u;
                continue;
            }
            if (pl > DS_N) {
                none++;
                nok += !ui.msg_t && !memcmp(t0, trk, sizeof t0);
                continue;
            }
            tried++;
            for (k = 0; k < saved && OWN_SLOT[k] != sl; k++) ;
            if (b < 3u && k < saved) {                   /* one of the player's */
                own++;
                mine(k, nm1);
                snprintf(w, sizeof w, "U%u %s", k + 1u, nm1);
                good += trk[part].user == sl + 1u && trk[part].p[P_REL] == (int16_t)(20 + k) && trk[part].eng_req == DS_SOUNDS[(k * 37u + 11u) % DS_N].eng && !strcmp(ui.msg + 1, w);
            } else {
                const uint32_t e = pin[pl - 1u].e;
                snprintf(w, sizeof w, "#%u %s", fac_no(e, pin[pl - 1u].k), pin[pl - 1u].n);
                good += !trk[part].user && trk[part].eng_req == e && trk[part].preset == pin[pl - 1u].k && !strcmp(ui.msg + 1, w) && fac_values(part, e, pin[pl - 1u].k);
            }
        }
    song.sel = 0;
    printf("numbers:   %u program changes: %u right, %u of them saved sounds; %u empty USER places, %u past the last\n", tried, good, own, empty, none);
    snprintf(what, sizeof what, "2  %u saved: each program change loads the sound of its place in the pin, or the saved one, and names it by the new number", saved);
    nk(what, good == tried && own >= saved && tried == 500u && none == nok);
    nk("   an empty USER place says U26 EMPTY .. U29 EMPTY and changes nothing", empty == 8u && eok == empty);
}

/* ---- 3, 4 ---- */
static void t_multis(void)
{
    uint32_t i, m, k, bad = 0, off = 0, tot = 0;
    char b[24];
    for (i = 0; i < N25; i++)
        for (m = 0; m < DF_N; m++)
            for (k = 0; k < 2u; k++) {
                if (!m) start25();
                song.sel = (uint8_t)k;
                sl_load(OWN_SLOT[i]);
                song.sel = 0;
                project_load(MIDX(m));
                sound_label(&trk[k], b);
                tot++;
                bad += b[0] != '#' || trk[k].user || slot_place(&trk[k]) < PL_FAC || slot_place(&trk[k]) == PL_NONE;
                off += slot_home(&trk[k]) != U26;
            }
    printf("numbers:   %u loads\n", tot);
    nk("3  a factory multi over one of the 25, each of them, each multi, both parts: a factory number, never the saved one's", !bad && tot == N25 * DF_N * 2u);
    nk("   and SAVE offers U26", !off);
}
static void t_delete(void)
{
    uint32_t i, k, n, bad = 0, early = 0;
    for (i = 0; i < N25; i++) {
        start25();
        song.sel = 0;
        pl_load(PL_FAC);
        bad += sl_restore(OWN_SLOT[i]) != 0 || up_used(OWN_SLOT[i]) || slot_home(&trk[0]) != U26 || !ask_says("SAVE AS U26?", 0);
        ui.confirm = 0;
    }
    nk("4  one of the 25 deleted, each of them: SAVE still offers U26", !bad);
    start25();
    for (i = 0; i < N25; i++)
        sl_restore(OWN_SLOT[i]);
    pl_load(PL_FAC);
    for (n = 0; (k = own_free(UP_SLOTS)) < UP_SLOTS && !up_store_trk(&trk[0], k, "MORE", CAT_PAD); n++)
        early += own_no(k) != (n + N25) % OWN_SAVE;
    nk("   all 25 deleted: the places go U26 .. U150, then U1 .. U25 last", n == OWN_SAVE && !early);
}

/* ---- 5 ---- */
static void t_delete_playing(void)
{
    static int16_t v[P_COUNT];
    uint32_t i, e = 0, fk = 0, bad = 0, star = 0, again = 0, kept = 0;
    char b[24];
    for (i = 0; i < N25; i++) {
        const uint32_t s = OWN_SLOT[i];
        start25();
        sl_load(s);
        preset_mark(1);
        star += !preset_favorite() || !list_fav(s) || list_fav(fac_pl(s));
        settle_settings();
        restart();                                        /* (kept over a restart while the sound is there) */
        kept += list_fav(s) && !list_fav(fac_pl(s)) && trk[0].user == s + 1u;
        bad += sl_restore(s) != 0 || !sl_fac(s, &e, &fk) || trk[0].user || trk[0].eng_req != e || trk[0].preset != fk || !fac_values(0, e, fk);
        sound_label(&trk[0], b);
        bad += b[0] != '#';
        star += list_fav(s) || preset_favorite();
        settle_settings();
        restart();
        again += list_fav(s) || list_fav(fac_pl(s)) || persist_pending;
        song.sel = 0;
        up_store_trk(&trk[0], s, "NEXT", CAT_PAD);         /* (a new sound in the place has no star of the old one) */
        again += list_fav(s);
    }
    nk("5  a sound deleted while it plays, each of the 25: the part plays that place's factory sound, with its number", !bad);
    nk("   its star is its own, stays over a restart, and goes with the sound", !star && kept == N25);
    nk("   .. also after a restart, and a new sound in that place has none", !again);
    start25();
    pl_load(PL_FAC + 20u);
    trk[0].p[P_REL] = 77;
    ask();
    press(B_OCTUP);                                       /* (saved as U26: a USER place) */
    sl_load(U26);
    memcpy(v, trk[0].p, sizeof v);
    e = trk[0].eng_req;
    bad = !up_used(U26) || trk[0].user != U26 + 1u || !sl_user(U26);
    sl_restore(U26);
    sound_label(&trk[0], b);
    nk("   U26, a place with no factory sound: the part keeps the sound as it is, and the number is gone", !bad && !up_used(U26) && !trk[0].user && trk[0].eng_req == e && !memcmp(v, trk[0].p, sizeof v) && b[0] != 'U' && b[0] != '#' &&
       slot_home(&trk[0]) == U26);
}

/* ---- 6 ---- */
static void t_engine(void)
{
    uint32_t i, bad = 0, off = 0, un = 0, back = 0;
    char w[24], w2[24], nm1[13];
    for (i = 0; i < N25; i++) {
        start25();
        pl_load(fac_pl(OWN_SLOT[i]));                     /* the factory sound under it */
        sound_label(&trk[0], w);
        bad += w[0] != '#';
        trk[0].p[P_REL] ^= 1;                             /* (an edit: UNDO goes back to here) */
        set_engine_of(&trk[0], trk[0].eng_req == ENGI_WAVE ? 0u : ENGI_WAVE);
        bad += !label_of(0, w);
        off += slot_home(&trk[0]) != U26;
        set_engine_of(&trk[0], ENGI_PHYS);
        bad += !label_of(0, w);
        undo_swap();
        un += !label_of(0, w);
        undo_swap();                                      /* (the ENGINE turns again) */
        trk[0].p[P_REL] ^= 1;
        sl_load(OWN_SLOT[i]);                             /* (the saved one: it forgets where the part's sound came from) */
        undo_swap();                                      /* back to the sound under another engine */
        un += !label_of(0, w) || trk[0].eng_req != ENGI_PHYS;
        pl_load(PL_FAC + 3u);                             /* (another sound: the note is gone) */
        sound_label(&trk[0], w2);
        bad += !strcmp(w, w2);
    }
    nk("6  ENGINE turned on a factory sound that has a saved one in its slot, twice: its number and name stay", !bad);
    nk("   SAVE offers U26, not the saved one; UNDO keeps the name too", !off && !un);
    start25();
    pl_load(fac_pl(OWN_SLOT[1]));
    set_engine_of(&trk[0], ENGI_PHYS);
    project_load(MIDX(9));
    sound_label(&trk[0], w);
    nk("   a multi loaded after that shows its own sound", w[0] == '#' && slot_place(&trk[0]) == pl_of_fac(trk[0].eng_req, trk[0].preset));
    for (i = 0; i < N25; i++) {
        start25();
        sl_load(OWN_SLOT[i]);
        song.sel = 1;
        sl_load(OWN_SLOT[(i + 7u) % N25]);
        song.sel = 0;
        restart();
        mine(i, nm1);
        snprintf(w, sizeof w, "U%u %s", i + 1u, nm1);
        back += !label_of(0, w) || trk[0].p[P_REL] != (int16_t)(20 + i);
        mine((i + 7u) % N25, nm1);
        snprintf(w, sizeof w, "U%u %s", (i + 7u) % N25 + 1u, nm1);
        back += !label_of(1, w);
    }
    nk("   a saved sound keeps its number and name after a restart, each of the 25, on both parts", !back);
    start25();
    sl_load(OWN_SLOT[1]);
    {   /* (the sound deleted elsewhere before the music comes back: no name of nothing) */
        static project_store_t st;
        static project_t p;
        project_capture(&proj_scratch);
        proj_pack(&st, &proj_scratch);
        sl_restore(OWN_SLOT[1]);
        memset(&p, 0, sizeof p);
        proj_unpack(&p, st.raw, PROJ_STORE_SIZE);
        project_restore_runtime(&p);
    }
    nk("   but not when it is no longer there", !trk[0].user && ({ char b[24]; sound_label(&trk[0], b); b[0] != 'U'; }));
}

/* b24 review: ENGINE turned on the factory sound of the slot the next new sound goes to */
static uint32_t home_differs(const track_t *t, uint32_t pi)   /* the front page's kind and number are not PATCHES' */
{
    char tb[24], w[24], l[8];
    const uint32_t p = slot_place(t), cat = pl_cat(p);
    song.sel = (uint8_t)pi;
    home_title(tb);
    pl_label(l, p);
    snprintf(w, sizeof w, "%s%s%s", cat && cat != CAT_OTHER ? CAT_NAME[cat] : "", cat && cat != CAT_OTHER ? " " : "", l);
    song.sel = 0;
    if (strcmp(tb, w)) printf("numbers:   HOME reads '%s', wanted '%s'\n", tb, w);
    return strcmp(tb, w) != 0;
}
static void t_engine_slots(void)
{
    static uint8_t nor29[sizeof nor];
    uint32_t i, k, n = 0, both = 0, one = 0, sec = 0, head = 0, e = 0, fk = 0;
    char w[24], w1[24], w2[24], nm1[16];
    /* HOME's kind of the sound: hidden by a saved one or not, on every engine */
    for (k = 0; k < 2u; k++)
        for (i = 0; i < N25; i++) {
            if (k) start25(); else if (!i) restart_empty();
            pl_load(fac_pl(OWN_SLOT[i]));
            for (e = 0; e < NENGINES; e++) {
                if (!eng_ok(e)) continue;
                set_engine_of(&trk[0], e);
                head += home_differs(&trk[0], 0);
            }
        }
    nk("   HOME says its kind and number on every engine (BASS #1), with and without a saved sound in its slot", !head);

    start25();
    pl_load(PL_FAC + 5u);
    for (i = 0; i < 4u; i++) up_store_trk(&trk[0], own_free(UP_SLOTS), "MORE", CAT_PAD);
    memcpy(nor29, nor, sizeof nor);
    go_main_to(HP_MORPH);
    while ((k = own_free(UP_SLOTS)) < UP_SLOTS && sl_fac(k, &e, &fk)) {   /* each next slot with a factory sound in it, up to U150 */
        const uint32_t fp = pl_of_fac(e, fk), at = own_no(k), other = PL_FAC + (fp - PL_FAC + 60u) % DS_N;
        const uint32_t e2 = e == ENGI_PHYS ? 0u : ENGI_PHYS, cnt = up_count();
        uint32_t k2;
        n++;
        memcpy(nor29, nor, sizeof nor);
        for (i = 0; i < 3u; i++) {                        /* 0: part 2 is the engine-turned one, both saved; 1: part 1 is; 2: part 2, part 1 saved alone */
            const uint32_t q = i == 1u ? 0u : 1u;         /* (the part under another engine) */
            memcpy(nor, nor29, sizeof nor);
            power_on();
            go_main_to(HP_MORPH);
            song.sel = (uint8_t)q; pl_load(fp); set_engine_of(&trk[q], e2); trk[q].p[P_REL] = 22;
            song.sel = (uint8_t)!q; pl_load(other); trk[!q].p[P_REL] = 11;
            song.sel = 0;
            sound_label(&trk[1], w2);
            k2 = own_free(k);
            if (i < 2u) {
                if (k2 >= UP_SLOTS) continue;             /* (the last place: STORE FULL for two) */
                SEL_BOTH = 1;
                snprintf(w, sizeof w, "U%u + U%u", at + 1u, own_no(k2) + 1u);
                if (!ask_says("SAVE BOTH SOUNDS?", w)) both++;
                press(B_OCTUP);
                SEL_BOTH = 0;
                both += !str_eq(ui.msg, "SAVED 1+2") || up_count() != cnt + 2u || trk[0].user != k + 1u || trk[1].user != k2 + 1u;
                pl_name(i ? fp : other, nm1); snprintf(w1, sizeof w1, "U%u %s", at + 1u, nm1);
                pl_name(i ? other : fp, nm1); snprintf(w, sizeof w, "U%u %s", own_no(k2) + 1u, nm1);
                both += !label_of(0, w1) || !label_of(1, w);
                sl_load(k); both += trk[0].p[P_REL] != (i ? 22 : 11) || trk[0].eng_req != (i ? e2 : pl_eng(other));
                sl_load(k2); both += trk[0].p[P_REL] != (i ? 11 : 22) || trk[0].eng_req != (i ? pl_eng(other) : e2);
            } else {
                ask();
                press(B_OCTUP);
                one += !up_used(k) || up_count() != cnt + 1u || trk[0].user != k + 1u || trk[1].user || !label_of(1, w2) || slot_home(&trk[1]) != own_free(UP_SLOTS);
                sl_restore(k);                            /* (deleted again: part 2 is no part that played it) */
                one += trk[1].eng_req != e2 || trk[1].p[P_REL] != 22 || !label_of(1, w2);
            }
        }
        memcpy(nor, nor29, sizeof nor);
        power_on();
        song.sel = 0; pl_load(PL_FAC + 5u);
        up_store_trk(&trk[0], k, "MORE", CAT_PAD);
        if (up_count() >= OWN_SAVE) break;
    }
    printf("numbers:   %u slots with a factory sound, from U30 on\n", n);
    nk("   ENGINE turned on the factory sound of the next free slot, every such slot: SAVE BOTH writes two sounds, each its own", n > 100u && !both);
    nk("   .. and the other part saved there alone: this one keeps its number, its name and its sound, SAVE offers it the next place", !one);

    /* the editor's ways to write a slot, a restore too, end in up_put: no part becomes that slot's */
    start25();
    for (k = 0; k < UP_SLOTS && (up_used(k) || !sl_fac(k, &e, &fk)); k++) ;
    song.sel = 1; pl_load(pl_of_fac(e, fk)); set_engine_of(&trk[1], e == ENGI_PHYS ? 0u : ENGI_PHYS);
    sound_label(&trk[1], w);
    song.sel = 0;
    {
        up_rec_t r = *up_rec_raw(OWN_SLOT[0]);
        nk("   a record put in its slot from outside: the same", !up_put(k, &r) && up_used(k) && label_of(1, w) && !trk[1].user);
    }

    /* fac_from is the last sound's, never an older one's */
    start25();
    pl_load(fac_pl(OWN_SLOT[1])); set_engine_of(&trk[0], ENGI_PHYS);
    pl_load(PL_FAC + 101u); sound_label(&trk[0], w); set_engine_of(&trk[0], trk[0].eng_req == ENGI_WAVE ? 0u : ENGI_WAVE);
    ask(); press(B_OCTUP);
    sec += trk[0].user != U26 + 1u;
    sl_restore(U26);
    sec += trk[0].user || !label_of(0, w);
    start25();
    pl_load(fac_pl(OWN_SLOT[1])); set_engine_of(&trk[0], ENGI_PHYS);
    pl_load(PL_FAC + 101u);
    ask(); press(B_OCTUP);                                /* (saved first, then ENGINE: once deleted it has no number) */
    set_engine_of(&trk[0], trk[0].eng_req == ENGI_WAVE ? 0u : ENGI_WAVE);
    sl_restore(U26);
    sec += !label_of(0, "INIT");
    nk("   a saved sound deleted: the part is not named after a sound it played before", !sec);

    /* UNDO to a saved sound that was deleted meanwhile: the next sound saved in that slot is not the part's */
    start25();
    sl_load(OWN_SLOT[3]);
    trk[0].p[P_REL] = 24;                                 /* (an edit: UNDO goes back to here) */
    pl_load(PL_FAC + 5u);
    sl_restore(OWN_SLOT[3]);
    undo_swap();
    sec = trk[0].user || trk[0].p[P_REL] != 24;
    song.sel = 1; up_store_trk(&trk[1], OWN_SLOT[3], "NEXT", CAT_PAD); song.sel = 0;
    sound_label(&trk[0], w);
    nk("   UNDO to a sound deleted since: it sounds as it did, without a number, also when another one is saved there", !sec && w[0] != 'U');
}

/* ---- 7 ---- */
static void fill(void)
{
    uint32_t k;
    while ((k = own_free(UP_SLOTS)) < UP_SLOTS && !up_store_trk(&trk[0], k, "MORE", CAT_PAD)) ;
}
static void t_save(void)
{
    uint32_t i, n;
    int ok;
    char w[40], nm1[16];
    start25();
    go_main_to(HP_MORPH);
    song.sel = 0; pl_load(PL_FAC + 5u);
    song.sel = 1; pl_load(PL_FAC + 60u);
    song.sel = 0;
    SEL_BOTH = 1;
    ok = ask_says("SAVE BOTH SOUNDS?", "U26 + U27");
    press(B_OCTUP);
    ok &= up_count() == N25 + 2u && trk[0].user == U26 + 1u && trk[1].user == OWN_SLOT[26] + 1u && str_eq(ui.msg, "SAVED 1+2");
    nk("7  SAVE with both, two factory sounds: U26 + U27, each part its own", ok);
    song.sel = 0; sl_load(OWN_SLOT[1]);
    song.sel = 1; pl_load(PL_FAC + 61u);
    song.sel = 0;
    ok = ask_says("SAVE BOTH SOUNDS?", "U2 + U28");
    ui.confirm = 0;
    song.sel = 1; sl_load(OWN_SLOT[1]);
    song.sel = 0;
    ask();
    ok &= !ui.confirm && str_eq(ui.msg, "SAME SOUND: PICK A PART");
    nk("   one saved, one not: U2 + U28; the same saved sound on both: SAME SOUND: PICK A PART", ok);
    SEL_BOTH = 0;
    song.sel = 0;
    pl_load(PL_FAC + 5u);
    sound_name(&trk[0], nm1);
    ok = ask_says("SAVE AS U28?", nm1);
    ui.confirm = 0;
    sl_load(OWN_SLOT[1]);
    ok &= ask_says("OVERWRITE U2 MINE 02?", "WITH MINE 02");
    ui.confirm = 0;
    nk("   one part: SAVE AS U28? for a factory sound, OVERWRITE U2 MINE 02? for a saved one", ok);

    pl_load(PL_FAC + 5u);
    fill();
    n = up_count();
    ask();
    ok = n == OWN_SAVE && !ui.confirm && str_eq(ui.msg, "STORE FULL");
    sl_load(OWN_SLOT[1]);
    snprintf(w, sizeof w, "OVERWRITE U2 MINE 02?");
    ok &= ask_says(w, 0);
    ui.confirm = 0;
    SEL_BOTH = 1;
    song.sel = 0; pl_load(PL_FAC + 5u);
    song.sel = 1; pl_load(PL_FAC + 6u);
    song.sel = 0;
    ask();
    ok &= !ui.confirm && str_eq(ui.msg, "STORE FULL");
    SEL_BOTH = 0;
    nk("   150 saved: STORE FULL for a factory sound, with one part and with both; a saved one can still be overwritten", ok);
    sl_restore(OWN_SLOT[60]);
    pl_load(PL_FAC + 5u);
    ok = ask_says("SAVE AS U61?", 0);
    press(B_OCTUP);
    SEL_BOTH = 1;
    sl_restore(OWN_SLOT[60]);
    song.sel = 0; pl_load(PL_FAC + 5u);
    song.sel = 1; pl_load(PL_FAC + 6u);
    song.sel = 0;
    ask();
    ok &= !ui.confirm && str_eq(ui.msg, "STORE FULL");
    SEL_BOTH = 0;
    nk("   one deleted: its place is offered; with both, one place for two sounds is STORE FULL", ok);

    /* the store's two rooms (126 records below slot 128, 24 past it): an earlier build let a sound be saved over any factory sound, so also in the slots past U150 */
    for (i = 0; i < 2u; i++) {
        uint32_t k, refused = 0;
        start25();
        song.sel = 0;
        pl_load(PL_FAC + 5u);
        for (k = 0; k < (i ? 3u : 20u); k++)
            refused += up_store_trk(&trk[0], i ? 116u + k : UP_SLOTS - 1u - k, "FAR", CAT_PAD) != 0;
        n = up_count();
        while ((k = own_free(UP_SLOTS)) < UP_SLOTS) {
            if (up_store_trk(&trk[0], k, "MORE", CAT_PAD)) { refused++; break; }
        }
        printf("numbers:   %u saved before, %u at the end, %u refused\n", n, up_count(), refused);
        ok = !refused && up_count() == OWN_SAVE;
        ask();
        ok &= !ui.confirm && str_eq(ui.msg, "STORE FULL");
        nk(i ? "   the same with sounds in slots below 128" : "   sounds saved past U150 by an earlier build: SAVE never offers a place the store cannot take, 150 in all", ok);
    }
}

/* ---- 8 ---- */
static void t_old_stars(void)
{
    uint32_t e = 0, fk = 0, i, n = 0;
    start25();
    favorite_set(NENGINES, 30u, 1);                        /* slot 31, a factory sound: an earlier build kept its star by the slot */
    favorite_set(NENGINES, OWN_SLOT[1], 1);                /* U2 */
    favorite_set(NENGINES, UP_USER0 + 1u, 1);              /* an empty USER slot */
    settings_save();
    settle_settings();
    restart();
    sl_fac(30u, &e, &fk);
    for (i = 0; i < DS_N; i++) n += list_fav(PL_FAC + i);
    nk("8  stars of an earlier build: the factory sound of the slot has it, U2 keeps its own, an empty place has none",
       favorite_has(e, fk) && n == 1u && !favorite_has(NENGINES, 30u) && list_fav(OWN_SLOT[1]) && !favorite_has(NENGINES, UP_USER0 + 1u));
    settle_settings();
    restart();
    nk("   once: the next start changes nothing", favorite_has(e, fk) && list_fav(OWN_SLOT[1]) && !persist_pending);
}

int main(void)
{
    make25();
    nk("(25 made-up sounds saved in the places of U1 .. U25)", up_count() == N25);
    t_lists();
    nk("(tools/sound_numbering.pin read: 188 places)", read_pin());
    restart_empty();
    t_programs(0u);
    start25();
    t_programs(N25);
    t_multis();
    t_delete();
    t_delete_playing();
    t_engine();
    t_engine_slots();
    t_save();
    t_old_stars();
    printf("numbers: %s (%d)\n", nbad ? "FAILED" : "all ok", nbad);
    return nbad != 0;
}
