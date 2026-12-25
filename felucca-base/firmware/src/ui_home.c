/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME as the sound (b22, TIDE_HOME 2, the default; tide.h): the chosen part's sound by its name in large capitals (face Y) with its type beside it, both parts' moving waves
 * (ui_scope.c), and four knobs that belong to that sound, named in whole words. Included by ui_screen.c.
 * All of it in the colour of the wave it belongs to: the name and the knobs' values in the part's colour itself (T_PTHEME, which follows its MORPH fader from End A's to End B's), the knobs'
 * names, the engine, the type and the number in quieter tints of it (part_tint, ui_graph.c). What belongs to no part (the tempo, the page's number, the battery; both chosen: the knobs' names and
 * the header's word) is in the theme's quiet colour let down as far as those tints (home_mid), so the two parts' colours are what stands out.
 * One part chosen:
 *   rows   0 ..  23  the header: the capsules and the loop dots; in the title's place the sound's type and number
 *         25 ..  49  the name (HM_NAME_BASE its capitals' last row), its engine at the right on the same line
 *         UT_HM_WV_Y .. UT_HM_WV_END - 1  the waves, two lanes: the chosen part's in front (larger, wider, in full), the other's behind it (smaller, dimmed)
 *        184 .. 210  the knobs: the name (S) and under it the value (S), in four fixed columns; the one being turned: its value in a filled pill
 *        217 .. 239  the footer's one row: the other part's name and engine, the tempo, the page's number, the battery
 * Both parts chosen (song.both; ui_tokens.h UT_HM2_*): two equals. Each sound's name, number and engine directly above its own wave, both waves in full; the same four knobs whatever the sounds
 * are (HM_BOTH: they act on every engine), each with both parts' values under it; the header says how the two play (LAYER, STEREO, DUEL). The number PRESETS changes (the part chosen alone last)
 * is in the part's full colour, the other one quiet.
 * Everything but the waves is a strip of its own, drawn again only when what it says changes: the page costs what the MORPH page cost.
 * All four knobs are the sound's; MORPH is knob 1 of AUTO TIDE, and OCT+ held + that knob starts the glide (tide_ui.c). OCT- held + one of the four: what the part plays goes back to what it was as the
 * sound was loaded, at the place its MORPH is at (home_back) */
#define HM_X0 5                                          /* the left edge of the name, the knobs and the footer (UT_FOOT_X) */
#define HM_X1 236                                        /* the right edge: the battery's and the capsule's */
#define HM_NAME_Y 25
#define HM_NAME_H (UT_HM_WV_Y - HM_NAME_Y)
#define HM_NAME_BASE 46
#define HM_NGAP 6                                        /* the name to its number, and that or the name to the engine, at least */
#define HM_K_Y UT_HM_WV_END
#define HM_K_NBASE 194                                   /* the names' capitals end here */
#define HM_K_VBASE 210                                   /* the values' */
#define HM_PITCH 59                                      /* the four columns' places (5, 64, 123, 182), the same for every sound and with both parts chosen: a knob's name never moves */
#define HM_COLW 51                                       /* the widest name or value that leaves 8 px to the next column; a wider name (ENV MOD, RELEASE, POSITION, DAMPING): half a pixel closer letter by letter */
#define HM_TAG_X 227                                     /* MONO: the part's number at the end of its row of values */

/* a knob: its name, the parameter it turns and shows, and one that goes along with it (0: none) */
typedef struct {
    const char *name;
    uint8_t id, id2;
} hm_ctl_t;
enum { HC_CUT, HC_RES, HC_EMOD, HC_DEC3, HC_DEC, HC_DECF, HC_ATK, HC_REL, HC_ECHO, HC_REV, HC_DRV, HC_DRFT, HC_POS, HC_BRT, HC_BRTP, HC_DAMP, HC_BARS, HC_COL, HC_RUN,
       HC_TONE, HC_ALIVE, HC_TAIL, HC_A1, HC_A2, HC_A3, HC_A4, HC_N };
static const hm_ctl_t HM_CTL[HC_N] = {
    [HC_CUT] = {"CUTOFF", P_FREEA, 0},
    [HC_RES] = {"RES", P_FREEB, 0},                       /* (as the filter pages; RESONANCE is 73 px: it pushed the other three knobs out of their places) */
    [HC_EMOD] = {"ENV MOD", P_E2FLT, 0},                  /* a 303's: ENV 2 on the cutoff */
    [HC_DEC3] = {"DECAY", P_E2DEC, 0},                    /* .. and its decay: ENV 2's (the level is ACID's own) */
    [HC_DEC] = {"DECAY", P_DEC, P_E2DEC},                 /* the loudness's, and the filter's with it */
    [HC_DECF] = {"DECAY", P_DEC, P_E4},                   /* FM6: the loudness's, and the modulators' with it (how long it stays bright: a sound that is held has only that) */
    [HC_ATK] = {"ATTACK", P_ATK, 0},
    [HC_REL] = {"RELEASE", P_REL, 0},
    [HC_ECHO] = {"DELAY", P_DLY, 0},                      /* (as the FX page) */
    [HC_REV] = {"REVERB", P_REV, 0},
    [HC_DRV] = {"SAT", P_DIST, 0},                        /* (SATURATION on EQ 2/2, 77 px, is wider than its column; DRIVE is a knob of ANALOG's and WHEEL's own) */
    [HC_DRFT] = {"DRIFT", P_LD_FLT, 0},                   /* a pad's slow movement: LFO on the cutoff (its name in the AMB set before) */
    [HC_POS] = {"POSITION", P_E1, 0},                     /* WAVE: the place in the table */
    [HC_BRT] = {"BRIGHT", P_E2, 0},                       /* FM6: the modulators' level */
    [HC_BRTP] = {"BRIGHT", P_E2, 0},                      /* PHYS: how hard it is struck */
    [HC_DAMP] = {"DAMPING", P_E3, 0},                     /* PHYS: how long it rings */
    [HC_BARS] = {"BARS", P_E0, 0},                        /* WHEEL: the drawbars */
    [HC_COL] = {"COLOR", P_E1, 0},                        /* NOISE */
    [HC_RUN] = {"RUN", P_E0, 0},                          /* GROUND: rumble .. rolling sub */
    [HC_TONE] = {"TONE", P_E1, 0},
    [HC_ALIVE] = {"ALIVE", P_E3, 0},
    [HC_TAIL] = {"TAIL", P_E4, 0},
    [HC_A1] = {0, P_E1, 0}, [HC_A2] = {0, P_E2, 0}, [HC_A3] = {0, P_E3, 0}, [HC_A4] = {0, P_E4, 0}};   /* ATMOS: the scene's own four, by the names it gives them (home_name) */
/* the four knobs by engine and kind of sound, always in one order so the hand learns it: 1 how open, 2 its character, 3 its time, 4 its space (a 303 and GROUND have an order of
 * their own) */
enum { HK_BASS, HK_LEAD, HK_PAD, HK_KEYS, HK_FX, HK_N };
static const uint8_t HM_KIND[CAT_N] = {[CAT_NONE] = HK_FX, [CAT_BASS] = HK_BASS, [CAT_LEAD] = HK_LEAD, [CAT_PAD] = HK_PAD, [CAT_PLUCK] = HK_KEYS, [CAT_KEYS] = HK_KEYS,
                                       [CAT_PERC] = HK_KEYS, [CAT_FX] = HK_FX, [CAT_OTHER] = HK_FX, [CAT_ACID] = HK_BASS};
/* .. a lead that plays through a filter as good as open, where RES is not heard (measured: 45 dB under the sound and less): the filter's and the loudness's DECAY instead */
static const uint8_t HM_OPEN[4] = {HC_CUT, HC_DRV, HC_DEC, HC_ECHO};
static const uint8_t HM_ACID[4] = {HC_CUT, HC_RES, HC_EMOD, HC_DEC3}, HM_GROUND[4] = {HC_RUN, HC_TONE, HC_ALIVE, HC_TAIL}, HM_ATMOS[4] = {HC_A1, HC_A2, HC_A3, HC_A4};
static const uint8_t HM_SET[][HK_N][4] = {
    /*  BASS                                 LEAD                                   PAD                                   PLUCK KEYS PERC                       FX OTHER */
    {{HC_CUT, HC_RES, HC_DEC, HC_DRV},  {HC_CUT, HC_RES, HC_DRV, HC_ECHO},  {HC_CUT, HC_DRFT, HC_ATK, HC_REV}, {HC_CUT, HC_RES, HC_DEC, HC_ECHO},  {HC_CUT, HC_RES, HC_REL, HC_ECHO}},   /* ANALOG (and any engine without a row) */
    {{HC_CUT, HC_POS, HC_DEC, HC_DRV},  {HC_CUT, HC_POS, HC_DRV, HC_ECHO},  {HC_CUT, HC_POS, HC_ATK, HC_REV},  {HC_CUT, HC_POS, HC_DEC, HC_ECHO},  {HC_CUT, HC_POS, HC_REL, HC_REV}},    /* WAVE */
    {{HC_CUT, HC_BRT, HC_DECF, HC_DRV}, {HC_CUT, HC_BRT, HC_DRV, HC_ECHO},  {HC_CUT, HC_BRT, HC_ATK, HC_REV},  {HC_CUT, HC_BRT, HC_DECF, HC_ECHO}, {HC_CUT, HC_BRT, HC_REL, HC_REV}},    /* FM6 */
    {{HC_CUT, HC_BRTP, HC_DAMP, HC_DRV}, {HC_CUT, HC_BRTP, HC_DAMP, HC_ECHO}, {HC_CUT, HC_BRTP, HC_DAMP, HC_REV}, {HC_CUT, HC_BRTP, HC_DAMP, HC_ECHO}, {HC_CUT, HC_BRTP, HC_DAMP, HC_REV}}, /* PHYS */
    {{HC_CUT, HC_BARS, HC_DRV, HC_ECHO}, {HC_CUT, HC_BARS, HC_DRV, HC_ECHO}, {HC_CUT, HC_BARS, HC_ATK, HC_REV}, {HC_CUT, HC_BARS, HC_DRV, HC_ECHO}, {HC_CUT, HC_BARS, HC_DRV, HC_REV}},   /* WHEEL */
    {{HC_CUT, HC_RES, HC_COL, HC_DRV},  {HC_CUT, HC_RES, HC_COL, HC_ECHO},  {HC_CUT, HC_COL, HC_ATK, HC_REV},  {HC_CUT, HC_COL, HC_DEC, HC_ECHO},  {HC_CUT, HC_COL, HC_ATK, HC_REV}}};   /* NOISE */
/* BOTH parts chosen: four knobs every sound has, always the same four in the same places; a turn moves both parts, each from its own value */
static const uint8_t HM_BOTH[4] = {HC_CUT, HC_DRV, HC_ECHO, HC_REV};
static int32_t tide_heard_to(uint32_t pi);              /* (tide_ui.c) */
/* the sound part pi plays now: its name (nm holds 14), its number (no holds 6: "#57", "U1", empty for none) -> its category (CAT_*). The heard one, as the other pages' footers name it
 * (tide_ui.c tide_part_name) */
static uint32_t home_sound(uint32_t pi, char *nm, char *no)
{
    char b[20];
    const track_t *t = &trk[pi % NSHOWN];
    const int32_t to = tide_heard_to(pi);
    uint32_t i = 0;
    tide_part_name(pi, b);
    no[0] = 0;
    if (to >= 0 ? b[0] == '#' : slot_place(t) != PL_NONE) {   /* (the label starts with the number: "#57 SLOW TIDE", "U1 MY BASS") */
        for (; b[i] && b[i] != ' ' && i < 5u; i++)
            no[i] = b[i];
        no[i] = 0;
        i += b[i] == ' ';
    }
    str_cpy(nm, b + i, 14);
    return to >= 0 ? preset_cat(t->eng_req % NENGINES, (uint32_t)to) : track_cat(t);
}
static const char *home_eng(uint32_t pi) { return ENGINES[trk[pi % NSHOWN].eng_req % NENGINES]->name; }   /* (its short name, PHYS: the long one leaves a large name no room) */
/* part pi's set of controls (HM_SET's row), by its engine and its sound's category; the control (HC_*) of set s knob k (0 .. 3) turns. An FM6 algorithm of carriers only (32: DUB DRAWBAR's) has
 * no modulator to brighten and none to let fall: the four of BOTH, which it hears */
static const uint8_t *home_set(uint32_t pi)
{
    const track_t *t = &trk[pi % NSHOWN];
    const uint32_t e = t->eng_req % NENGINES, a = (uint32_t)t->p[P_E0];
    char nm[14], no[6];
    const uint32_t cat = home_sound(pi, nm, no);
    return e == ENGI_GROUND ? HM_GROUND
           : e == ENGI_ATMOS ? HM_ATMOS
           : !e && t->p[P_E0] >= ACID_WAVE ? HM_ACID
           : !e && (str_eq(nm, "DRIVEN SAW") || str_eq(nm, "TORCH SONG")) ? HM_OPEN
           : e == ENGI_FM6 && fm6_carriers(a - 1u < 32u ? a - 1u : fm6_patch[pi % NSHOWN][FP_ALG]) == 63u ? HM_BOTH
           : HM_SET[e == ENGI_WAVE ? 1 : e == ENGI_FM6 ? 2 : e == ENGI_PHYS ? 3 : e == 7u ? 4 : e == 11u ? 5 : 0][HM_KIND[cat % CAT_N]];
}
static uint32_t home_ctl(uint32_t pi, uint32_t k)        /* the control knob k of part pi turns now */
{
    return (song.both ? HM_BOTH : home_set(pi))[k & 3u];
}
static int home_on(void)
{
    return TIDE_WAVE_PAGE(cur_page()) && !ui.perf && !ui.layer && !ui.menu && !ui.guide && !ui.uboot && !ui.confirm && !name_on() && !oct_show_on() && !seq_counting();
}
static uint16_t home_mid(void) { return quiet_of(T_MID, 46, 500u); }   /* what belongs to no part: the theme's quiet colour, no brighter than the parts' own quiet words */
/* the header: the chosen sound's kind and number ("ACID #6"); both chosen: how the keys play them (LAYER, STEREO, DUEL) */
static void home_title(char *tb)
{
    char nm[14], no[6];
    uint32_t cat;
    if (song.both) {
        str_cpy(tb, PLS_NAME[play_pos()], 16);
        return;
    }
    cat = home_sound(song.sel, nm, no) % CAT_N;
    str_cpy(tb, cat && cat != CAT_OTHER ? CAT_NAME[cat] : "", 10);
    if (tb[0] && no[0])
        str_cpy(tb + str_len(tb), " ", 2);
    str_cpy(tb + str_len(tb), no, 6);
}
/* a strip of the page goes to the panel as the waves do, only the rows that changed (its rows change owners as the layout moves: ui_graph.c hm) */
static void home_put(int32_t y)
{
#if WL_ROWS_DIFF
    wl_rows((uint32_t)y);
#else
    cv_blit(0, (uint32_t)y);
#endif
}
static uint16_t home_title_col(void) { return song.both ? home_mid() : part_tint(song.sel, PT_QUIET); }
static int home_fits(const aafont_t *f, const char *s, int32_t room)   /* f has every character of s and s is no wider than room */
{
    const char *p;
    for (p = s; *p; p++)
        if (glyph_at(f, (uint8_t)*p) < 0)
            return 0;
    return text_w(f, s) <= room;
}
/* the footer's left: the other part's name (a) and engine (b); both chosen: nothing, the two names are above. Each holds 16 */
static void home_foot(char *a, char *b)
{
    char no[6];
    a[0] = b[0] = 0;
    if (hm.show > 1u)
        return;
    (void)home_sound(hm.show ^ 1u, a, no);
    str_cpy(b, home_eng(hm.show ^ 1u), 16);
}
/* .. drawn at the canvas row fy, up to x r: half a pixel closer letter by letter where the two are too long for it (HYPNO TUNNEL GROUND), then a alone */
static int32_t home_word(const aafont_t *f, int32_t x16, int32_t y, const char *s, int32_t trk, int32_t col);
static void home_foot_draw(const char *a, const char *b, int32_t fy, int32_t r)
{
    const uint32_t o = (hm.show ^ 1u) & 1u;
    int32_t trk = 0, x = UT_FOOT_X * 16;
    if (x + home_word(&AF_S, 0, 0, a, 0, -1) + UT_FOOT_WORD_GAP * 16 + home_word(&AF_S, 0, 0, b, 0, -1) > r * 16)
        trk = -8;
    x += home_word(&AF_S, x, fy, a, trk, hm_c(part_tint(o, PT_QUIET), hm.a)) + (a[0] ? UT_FOOT_WORD_GAP * 16 : 0);
    if (x + home_word(&AF_S, 0, 0, b, trk, -1) <= r * 16)
        home_word(&AF_S, x, fy, b, trk, hm_c(part_tint(o, PT_LOW), hm.a));
}
/* control c's value as the page shows it, p part pi's values as they sound now (morph_view_all: at the part's own MORPH fader); v holds PV_LEN + 4 */
static void home_val(uint32_t pi, uint32_t c, const int16_t *p, char *v)
{
    const param_desc_t *d = track_desc(&trk[pi % NSHOWN], HM_CTL[c].id);
    const int32_t x = p[HM_CTL[c].id];
    const char *unit;
    param_format(d, x, v, &unit);                        /* (with its whole unit, Hz and kHz too: the widest, 16.0kHz, is 50 px) */
    str_cpy(v + str_len(v), unit, 4);
    if (c == HC_BARS && text_w(&AF_S, v) > HM_COLW)      /* (CLARINET does not fit the column: the drawbars' own short word, CLARI) */
        str_cpy(v, d->names[x - d->min], PV_LEN);
}
/* a name strip: part k's sound in the part's colour, the engine that makes it at the right, quieter; rows y .. y + h - 1, the capitals' last row base. big: face Y (21 px capitals), else (both
 * chosen) L (17) with the sound's number between the two (the header has it with one part chosen): in the full colour where PRESETS changes it, else quieter still. A name that leaves the number too little room
 * (HYPNO TUNNEL) stands half a pixel closer letter by letter; one too long even so (one the player typed) in the next smaller face. al: how much of it shows, 0 .. 256, nal: .. of the number;
 * z: the name of face Y drawn this large, 1/256 (on the way between the two faces) */
static void home_zoom(int32_t x0, int32_t base, int32_t z)   /* what stands on the canvas from x0 on: made z / 256 as large in place, toward (x0, base) */
{
    int32_t x, y, i;
    for (i = 0; i < (int32_t)cv_h - 1; i++) {            /* (from the base up, then the row or two under it: each reads only rows not yet written) */
        y = i <= base ? base - i : i;
        const int32_t sy = base * 256 - (base - y) * 65536 / z, iy = sy >> 8;
        uint16_t *q = cv_px + (uint32_t)y * cv_w;
        for (x = x0; x < (int32_t)cv_w; x++) {
            const int32_t sx = x0 * 256 + (x - x0) * 65536 / z, ix = sx >> 8;
            const uint16_t *s;
            uint32_t a, b;
            if (iy < 0 || iy + 1 >= (int32_t)cv_h || ix + 1 >= (int32_t)cv_w) {
                q[x] = swap16(T_BG);
                continue;
            }
            s = cv_px + iy * (int32_t)cv_w + ix;
            a = wlg_lerp(wlg_sp(swap16(s[0])), wlg_sp(swap16(s[1])), (uint32_t)(sx & 255) >> 3);
            b = wlg_lerp(wlg_sp(swap16(s[cv_w])), wlg_sp(swap16(s[cv_w + 1u])), (uint32_t)(sx & 255) >> 3);
            q[x] = swap16(hm_gray(swap16(wlg_un(wlg_lerp(a, b, (uint32_t)(sy & 255) >> 3)))));
        }
    }
}
#define HM_ZL (256 * AF_L_CAP_H / AF_Y_CAP_H)             /* face Y this large is as high as face L */
static uint32_t home_last[2];                            /* (what the top strip shows, and the one between the waves; 0: nothing) */
static void home_name(uint32_t k, int32_t y, int32_t h, int32_t base, int big, int32_t al, int32_t nal, int32_t z)
{
    uint32_t *const last = &home_last[y != HM_NAME_Y];
    char nm[14], no[6];
    const char *en = home_eng(k);
    const int32_t room = HM_X1 - HM_X0 + 1 - text_w(&AF_S, en) - HM_NGAP;
    const uint16_t c = hm_c(T_PTHEME(k), al);
    const uint32_t mark = !big && k == song.sel;
    uint32_t key;
    int32_t x, r;
    (void)home_sound(k, nm, no);
    key = str_hash(str_hash(str_hash((uint32_t)y * 77u + ux.pal * 40503u + mark * 7919u + k * 3301u + (uint32_t)(base * 6151 + h * 521 + big * 97 + al * 12289 + nal * 24593 + z * 49157) + 1u, nm), en), no);
    if (!ui.force && key == *last)
        return;
    *last = key;
    base -= y;
    cv_begin(240, (uint32_t)h, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    if (al <= 0) {
        home_put(y);
        return;
    }
    r = room - (!big && no[0] ? text_w(&AF_S, no) + HM_NGAP : 0);   /* (the name's room) */
    if (big && home_fits(&AF_Y, nm, room)) {
        x = cv_text_on(HM_X0 - 1, UT_TY(Y, base), &AF_Y, nm, c, T_BG);
        if (z < 256) {
            home_zoom(HM_X0 - 1, base, z);
            x = HM_X0 - 1 + (x - HM_X0 + 1) * z / 256;
        }
    }
    else if (home_fits(&AF_L, nm, r))
        x = cv_text_on(HM_X0 - 1, UT_TY(L, base), &AF_L, nm, c, T_BG);
    else if (home_fits(&AF_L, nm, r + 8) && home_word(&AF_L, 0, 0, nm, -8, -1) <= (r + 3) * 16)
        x = (home_word(&AF_L, (HM_X0 - 1) * 16, UT_TY(L, base), nm, -8, c) >> 4) + HM_X0 - 1;
    else
        x = cv_text_on(HM_X0, UT_TY(T, base), &AF_T, nm, c, T_BG);
    if (nal > 0 && no[0]) {                                 /* (the number: HM_NGAP after the name, or in the middle of a room too small for that) */
        const int32_t g = HM_X1 + 1 - text_w(&AF_S, en) - text_w(&AF_S, no) - x;
        if (g >= 8)
            cv_text_on(x + (g >= 2 * HM_NGAP ? HM_NGAP : g / 2), UT_TY(S, base), &AF_S, no, hm_c(mark ? T_PTHEME(k) : part_tint(k, PT_LOW), nal), T_BG);
    }
    cv_text_r(HM_X1, UT_TY(S, base), &AF_S, en, hm_c(part_tint(k, PT_QUIET), al), T_BG);
    home_put(y);
}
static void home_names(void)
{
    const int both = hm.show > 1u, stay = hm.on && hm.was != 1u && hm.now != 1u;   /* (stay: sound 1's name is at the top before and after: it stays, and grows or shrinks) */
    const int32_t g0 = HM_GAP_Y, g1 = HM_GAP_END, na = both ? hm.a : 0, up = hm.show == hm.now ? (256 - hm.a) * 4 / 256 : 0;   /* (up: the new words rise the last 4 px) */
    hm.seen = fm1_ms;
    if (stay)
        home_name(0u, HM_NAME_Y, HM_NAME_H, hm_mix(HM_NAME_BASE, UT_HM2_NM1_BASE), 1, 256, na, hm_mix(256, HM_ZL));
    else
        home_name(both ? 0u : hm.show, HM_NAME_Y, HM_NAME_H, (both ? UT_HM2_NM1_BASE : HM_NAME_BASE) + up, !both, hm.a, na, 256);
    if (g1 > g0)
        home_name(1u, g0, g1 - g0, g1 - UT_HM2_WV2_Y + UT_HM2_NM2_BASE, 0, na, na, 256);
    else
        home_last[1] = 0;
}
/* a word in face f with tracking trk (1/16 px a letter; the space inside ENV MOD stays whole) from x16, drawn if col is not negative -> its width, 1/16 px */
static int32_t home_word(const aafont_t *f, int32_t x16, int32_t y, const char *s, int32_t trk, int32_t col)
{
    const int32_t x0 = x16;
    char ch[2] = {0, 0};
    for (; *s; s++) {
        ch[0] = *s;
        if (col >= 0)
            cv_text_x16(x16, y, f, ch, (uint16_t)col, T_BG);
        x16 += text_w16(f, ch) + (*s == ' ' ? 0 : trk);
    }
    return x16 - x0;
}
/* the control does nothing now for part k, whose values are p: its module is off (GLO > MODULES), the echo with the delay's MIX at 0, the resonance of a filter that is fully open and that nothing
 * closes (budget.c bd_slope: the bypass) */
static int home_idle(uint32_t k, uint32_t c, const int16_t *p)
{
    return mods_fade_vp(&trk[k].p[HM_CTL[c].id]) || (c == HC_ECHO && h1_echo_why()) ||
           (c == HC_RES && !bd_slope(ENGINES[trk[k].eng_req % NENGINES], p));
}
/* the knob strip: the names, and under each the value in the part's colour; both chosen: part 1's value, part 2's under it (MONO, where the two colours are one: at each row's right
 * end the part's number in its pill, as beside its wave). The knob being turned: its value in a pill of the part's colour, as the part's number beside its wave, its name bright */
static void home_knobs(void)
{
    static uint32_t last;
    const int both = hm.show > 1u;                       /* (the layout whose words show: ui_graph.c hm) */
    const uint32_t pi = both ? song.sel : hm.show, k0 = both ? 0u : pi, k1 = both ? 1u : pi, hot = ui.hot_t ? ui.hot_col % 4u : 4u;
    const int32_t yo = both ? UT_HM2_WV_END : HM_K_Y, y0 = hm_mix(HM_K_Y, UT_HM2_WV_END), nb = (both ? UT_HM2_K_NBASE : HM_K_NBASE) - yo, al = hm.a;   /* (the words ride on the strip's first row) */
    const int hint = ui.save_t0 != 0u && !ui.ml.on;
    const uint8_t *set = both ? HM_BOTH : home_set(pi);
    uint32_t i, k, idle = 0, key = pi * 77u + (uint32_t)both * 3u + (uint32_t)(y0 * 4099 + al * 12289) + (uint32_t)hint * 5u + ux.pal * 40503u + hot * 911u + 1u, c[4];
    char v[2][4][PV_LEN + 4];
    for (i = 0; i < 4u; i++)
        c[i] = set[i];
    for (k = k0; k <= k1; k++) {
        int16_t p[EXT_P_LEN];
        morph_view_all(k, p);                            /* (each part at its own fader; one blend a part) */
        for (i = 0; i < 4u; i++) {
            home_val(k, c[i], p, v[k][i]);
            idle |= (uint32_t)home_idle(k, c[i], p) << (k * 4u + i);
            key = str_hash(key + c[i] * 131u, v[k][i]);
        }
    }
    key += idle * 0x2F1Bu + (HM_CTL[c[0]].name ? 0u : (uint32_t)trk[pi].p[P_E0] * 7919u);   /* (ATMOS: the names change with the scene) */
    if (!ui.force && key == last)
        return;
    last = key;
    cv_begin(240, (uint32_t)(Y_FOOT + 15 - y0), T_BG);   /* (the footer has one row here) */
    cv_bg = T_BG;
    cv_oy = 0;
    if (hint)                                            /* (both chosen: the dialog it opens saves both) */
        cv_text_in(0, UT_TY(S, (HM_K_NBASE + HM_K_VBASE) / 2 - y0), 240, &AF_S, both ? "HOLD SAVE = SAVE BOTH" : "HOLD SAVE = SAVE PATCH", both ? home_mid() : part_tint(pi, PT_QUIET), T_BG);
    for (i = 0; i < 4u && !hint; i++) {
        const int off = both ? ((idle >> i) & 0x11u) == 0x11u : (idle >> (pi * 4u + i)) & 1u;
        const int32_t x = HM_X0 + HM_PITCH * (int32_t)i;
        const char *n = HM_CTL[c[i]].name ? HM_CTL[c[i]].name : track_desc(&trk[pi], HM_CTL[c[i]].id)->label;   /* (ATMOS: the scene's own) */
        home_word(&AF_S, x * 16, UT_TY(S, nb), n, text_w(&AF_S, n) > HM_COLW ? -8 : 0,
                  hm_c(both ? (off ? T_DIM : hot == i ? T_MID : home_mid()) : (off ? part_tint(pi, PT_LOW) : hot == i ? T_PTHEME(pi) : part_tint(pi, PT_QUIET)), al));
        for (k = k0; k <= k1; k++) {
            const int32_t vb = (!both ? HM_K_VBASE : k ? UT_HM2_K_V2BASE : UT_HM2_K_V1BASE) - yo;
            const uint16_t pc = hm_c((idle >> (k * 4u + i)) & 1u ? part_tint(k, PT_LOW) : T_PTHEME(k), al);
            if (hot == i)
                cv_rrect(x - 3, vb - AF_S_CAP_H, text_w(&AF_S, v[k][i]) + 6, AF_S_CAP_H + 2, 3, pc, T_BG);
            cv_text_on(x, UT_TY(S, vb), &AF_S, v[k][i], hot == i ? T_BG : pc, hot == i ? pc : T_BG);
            if (both && ux.bw && i == 3u) {
                ui_tag_x = HM_TAG_X;
                ui_part_tag(k, vb - AF_S_CAP_H / 2, 1);
                ui_tag_x = 6;
            }
        }
    }
    home_put(y0);
}
