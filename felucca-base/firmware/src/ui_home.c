/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME as the sound (b22, TIDE_HOME 1 and 2; tide.h): the chosen part's sound by its name in large capitals (face Y) with its type beside it, both parts' moving waves
 * (ui_scope.c), and four knobs that belong to that sound, named in whole words. Included by ui_draw.c.
 * All of it in the colour of the wave it belongs to: the name and the knobs' values in the part's colour itself (T_PTHEME, which follows its MORPH fader from End A's to End B's), the knobs'
 * names, the engine, the type and the number in quieter tints of it (part_tint, ui_graph.c). Only the tempo, the page's number and the battery keep the theme's own quiet colour.
 * One part chosen:
 *   rows   0 ..  23  the header: the capsules and the loop dots; in the title's place the sound's type and number
 *         25 ..  49  the name (HM_NAME_BASE its capitals' last row), its engine at the right on the same line
 *         UT_HM_WV_Y .. UT_HM_WV_END - 1  the waves, two lanes: the chosen part's in full, the other's dimmed
 *        184 .. 210  the knobs: the name (S) and under it the value (S), spread over x HM_X0 .. HM_X1; the one being turned: its value in a filled pill
 *        217 .. 239  the footer's one row: the other part's name and engine, the tempo, the page's number, the battery
 * Both parts chosen (song.both; ui_tokens.h UT_HM2_*): two equals. Each sound's name, number and engine directly above its own wave, both waves in full; the same four knobs whatever the sounds
 * are (HM_BOTH: they act on every engine), each with both parts' values under it; the header says how the two play (LAYER, STEREO, DUEL), the footer what kind of sound each is.
 * Everything but the waves is a strip of its own, drawn again only when what it says changes: the page costs what the MORPH page cost.
 * TIDE_HOME 1 (A): knob 1 stays MORPH (the A-B rail in its column), knobs 2 .. 4 three of the sound's four (hm_set's last byte: the one left out).
 * TIDE_HOME 2 (B): all four are the sound's; MORPH is knob 1 of AUTO TIDE */
#define HM_X0 5                                          /* the left edge of the name, the knobs and the footer (UT_FOOT_X) */
#define HM_X1 236                                        /* the right edge: the battery's and the capsule's */
#define HM_NAME_Y 25
#define HM_NAME_H (UT_HM_WV_Y - HM_NAME_Y)
#define HM_NAME_BASE 46
#define HM_NGAP 6                                        /* the name to its number, and that or the name to the engine, at least */
#define HM_K_Y UT_HM_WV_END
#define HM_K_NBASE 194                                   /* the names' capitals end here */
#define HM_K_VBASE 210                                   /* the values' */
#define HM_PITCH 59                                      /* the four columns' places (5, 64, 123, 182): a knob stays where it is from sound to sound .. */
#define HM_GAP 8                                         /* .. as long as this much stays free between two names; a set with a longer word (RESONANCE, POSITION): equal gaps instead */
#define HM_COLW 42                                       /* a knob's column is as wide as its name, at least this (every value fits it) */
#define HM_BARSW 60                                      /* the drawbars' settings are words (CLARINET) */
#define HM_RAILW 49                                      /* MORPH's: A, the track, B */

/* a knob: its name, the parameter it turns and shows, and one that goes along with it (0: none) */
typedef struct {
    const char *name;
    uint8_t id, id2;
} hm_ctl_t;
enum { HC_MORPH, HC_CUT, HC_RES, HC_EMOD, HC_DEC3, HC_DEC, HC_DECF, HC_ATK, HC_REL, HC_ECHO, HC_REV, HC_DRV, HC_DRFT, HC_POS, HC_BRT, HC_BRTP, HC_DAMP, HC_BARS, HC_COL, HC_RUN,
       HC_TONE, HC_ALIVE, HC_TAIL, HC_N };
static const hm_ctl_t HM_CTL[HC_N] = {
    [HC_MORPH] = {"MORPH", 0, 0},
    [HC_CUT] = {"CUTOFF", P_FREEA, 0},
    [HC_RES] = {"RESONANCE", P_FREEB, 0},
    [HC_EMOD] = {"ENV MOD", P_E2FLT, 0},                  /* a 303's: ENV 2 on the cutoff */
    [HC_DEC3] = {"DECAY", P_E2DEC, 0},                    /* .. and its decay: ENV 2's (the level is ACID's own) */
    [HC_DEC] = {"DECAY", P_DEC, P_E2DEC},                 /* the loudness's, and the filter's with it */
    [HC_DECF] = {"DECAY", P_DEC, P_E4},                   /* FM6: the loudness's, and the modulators' with it (how long it stays bright: a sound that is held has only that) */
    [HC_ATK] = {"ATTACK", P_ATK, 0},
    [HC_REL] = {"RELEASE", P_REL, 0},
    [HC_ECHO] = {"ECHO", P_DLY, 0},
    [HC_REV] = {"REVERB", P_REV, 0},
    [HC_DRV] = {"DRIVE", P_DIST, 0},
    [HC_DRFT] = {"DRIFT", P_LD_FLT, 0},                   /* a pad's slow movement: LFO on the cutoff (its name in the AMB set before) */
    [HC_POS] = {"POSITION", P_E1, 0},                     /* WAVE: the place in the table */
    [HC_BRT] = {"BRIGHT", P_E2, 0},                       /* FM6: the modulators' level */
    [HC_BRTP] = {"BRIGHT", P_E2, 0},                      /* PHYS: how hard it is struck */
    [HC_DAMP] = {"DAMP", P_E3, 0},                        /* PHYS: how long it rings */
    [HC_BARS] = {"BARS", P_E0, 0},                        /* WHEEL: the drawbars */
    [HC_COL] = {"COLOUR", P_E1, 0},                       /* NOISE */
    [HC_RUN] = {"RUN", P_E0, 0},                          /* GROUND: rumble .. rolling sub */
    [HC_TONE] = {"TONE", P_E1, 0},
    [HC_ALIVE] = {"ALIVE", P_E3, 0},
    [HC_TAIL] = {"TAIL", P_E4, 0}};
/* the four knobs by engine and kind of sound, always in one order so the hand learns it: 1 how open, 2 its character, 3 its time, 4 its space (a 303 and GROUND have an order of
 * their own); the fifth number: which of the four TIDE_HOME 1 leaves out (0 .. 3) */
enum { HK_BASS, HK_LEAD, HK_PAD, HK_KEYS, HK_FX, HK_N };
static const uint8_t HM_KIND[CAT_N] = {[CAT_NONE] = HK_FX, [CAT_BASS] = HK_BASS, [CAT_LEAD] = HK_LEAD, [CAT_PAD] = HK_PAD, [CAT_PLUCK] = HK_KEYS, [CAT_KEYS] = HK_KEYS,
                                       [CAT_PERC] = HK_KEYS, [CAT_FX] = HK_FX, [CAT_OTHER] = HK_FX, [CAT_ACID] = HK_BASS};
static const uint8_t HM_ACID[5] = {HC_CUT, HC_RES, HC_EMOD, HC_DEC3, 2}, HM_GROUND[5] = {HC_RUN, HC_TONE, HC_ALIVE, HC_TAIL, 3};
static const uint8_t HM_SET[][HK_N][5] = {
    /*  BASS                                 LEAD                                   PAD                                   PLUCK KEYS PERC                       FX OTHER */
    {{HC_CUT, HC_RES, HC_DEC, HC_DRV, 3},  {HC_CUT, HC_RES, HC_DRV, HC_ECHO, 2},  {HC_CUT, HC_DRFT, HC_ATK, HC_REV, 1}, {HC_CUT, HC_RES, HC_DEC, HC_ECHO, 1},  {HC_CUT, HC_RES, HC_REL, HC_ECHO, 2}},   /* ANALOG (and any engine without a row) */
    {{HC_CUT, HC_POS, HC_DEC, HC_DRV, 3},  {HC_CUT, HC_POS, HC_DRV, HC_ECHO, 2},  {HC_CUT, HC_POS, HC_ATK, HC_REV, 1},  {HC_CUT, HC_POS, HC_DEC, HC_ECHO, 1},  {HC_CUT, HC_POS, HC_REL, HC_REV, 2}},    /* WAVE */
    {{HC_CUT, HC_BRT, HC_DECF, HC_DRV, 3}, {HC_CUT, HC_BRT, HC_DRV, HC_ECHO, 2},  {HC_CUT, HC_BRT, HC_ATK, HC_REV, 1},  {HC_CUT, HC_BRT, HC_DECF, HC_ECHO, 1}, {HC_CUT, HC_BRT, HC_REL, HC_REV, 2}},    /* FM6 */
    {{HC_CUT, HC_BRTP, HC_DAMP, HC_DRV, 3}, {HC_CUT, HC_BRTP, HC_DAMP, HC_ECHO, 1}, {HC_CUT, HC_BRTP, HC_DAMP, HC_REV, 1}, {HC_CUT, HC_BRTP, HC_DAMP, HC_ECHO, 1}, {HC_CUT, HC_BRTP, HC_DAMP, HC_REV, 1}}, /* PHYS */
    {{HC_CUT, HC_BARS, HC_DRV, HC_ECHO, 3}, {HC_CUT, HC_BARS, HC_DRV, HC_ECHO, 2}, {HC_CUT, HC_BARS, HC_ATK, HC_REV, 1}, {HC_CUT, HC_BARS, HC_DRV, HC_ECHO, 2}, {HC_CUT, HC_BARS, HC_DRV, HC_REV, 2}},   /* WHEEL */
    {{HC_CUT, HC_RES, HC_COL, HC_DRV, 3},  {HC_CUT, HC_RES, HC_COL, HC_ECHO, 2},  {HC_CUT, HC_COL, HC_ATK, HC_REV, 1},  {HC_CUT, HC_COL, HC_DEC, HC_ECHO, 1},  {HC_CUT, HC_COL, HC_ATK, HC_REV, 1}}};   /* NOISE */
/* BOTH parts chosen: four knobs every sound has, always the same four in the same places; a turn moves both parts, each from its own value */
static const uint8_t HM_BOTH[5] = {HC_CUT, HC_DRV, HC_ECHO, HC_REV, 1};
static int32_t tide_heard_to(uint32_t pi);              /* (tide_ui.c) */
/* the sound part pi plays now: its name (nm holds 14), its number (no holds 6: "#131", "U1", empty in no slot) -> its category (CAT_*). The heard one, as the other pages' footers name it
 * (tide_ui.c tide_part_name) */
static uint32_t home_sound(uint32_t pi, char *nm, char *no)
{
    char b[20];
    const track_t *t = &trk[pi % NSHOWN];
    const int32_t to = tide_heard_to(pi);
    uint32_t i = 0;
    tide_part_name(pi, b);
    no[0] = 0;
    if (to >= 0 ? b[0] == '#' : slot_place(t) < UP_VSLOTS) {   /* (the label starts with the number: "#131 SLOW TIDE", "U1 MY BASS") */
        for (; b[i] && b[i] != ' ' && i < 5u; i++)
            no[i] = b[i];
        no[i] = 0;
        i += b[i] == ' ';
    }
    str_cpy(nm, b + i, 14);
    return to >= 0 ? preset_cat(t->eng_req % NENGINES, (uint32_t)to) : UP_REC_USER(t) ? sl_cat((uint32_t)t->user - 1u) : preset_cat(t->eng_req % NENGINES, t->preset);
}
static const char *home_eng(uint32_t pi) { return ENGINES[trk[pi % NSHOWN].eng_req % NENGINES]->name; }   /* (its short name, PHYS: the long one leaves a large name no room) */
/* part pi's set of controls (HM_SET's row), by its engine and its sound's category; the control (HC_*) of set s knob k (0 .. 3) turns */
static const uint8_t *home_set(uint32_t pi, uint32_t cat)
{
    const track_t *t = &trk[pi % NSHOWN];
    const uint32_t e = t->eng_req % NENGINES;
    return e == ENGI_GROUND ? HM_GROUND
           : !e && t->p[P_E0] >= ACID_WAVE ? HM_ACID
           : HM_SET[e == ENGI_WAVE ? 1 : e == ENGI_FM6 ? 2 : e == ENGI_PHYS ? 3 : e == 7u ? 4 : e == 11u ? 5 : 0][HM_KIND[cat % CAT_N]];
}
static uint32_t home_pick(const uint8_t *s, uint32_t k)
{
#if TIDE_HOME == 1
    if (!k)
        return HC_MORPH;
    k--;
    k += k >= s[4];
#endif
    return s[k & 3u];
}
static uint32_t home_ctl1(uint32_t pi, uint32_t k)       /* the control knob k of part pi turns while the part is chosen alone */
{
    char nm[14], no[6];
    return home_pick(home_set(pi, home_sound(pi, nm, no)), k);
}
static uint32_t home_ctl(uint32_t pi, uint32_t k)        /* .. and now */
{
    return song.both ? home_pick(HM_BOTH, k) : home_ctl1(pi, k);
}
static void home_take(uint32_t pi)                       /* a sound was loaded into part pi (morph.c h1_take) */
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        const hm_ctl_t *c = &HM_CTL[home_ctl1(pi, k)];
        hm_orig[pi][k][0] = trk[pi].p[c->id];
        hm_orig[pi][k][1] = trk[pi].p[c->id2];
    }
}
static int home_on(void)
{
    return TIDE_WAVE_PAGE(cur_page()) && !ui.perf && !ui.layer && !ui.menu && !ui.guide && !ui.uboot && !ui.confirm && !ui.ml.on && !name_on() && !oct_show_on() && !seq_counting();
}
/* "ACID #6": what kind of sound part pi plays, and with num its number (b holds 16); a sound with neither: empty */
static void home_kind(uint32_t pi, char *b, int num)
{
    char nm[14], no[6];
    const uint32_t cat = home_sound(pi, nm, no) % CAT_N;
    str_cpy(b, cat && cat != CAT_OTHER ? CAT_NAME[cat] : "", 10);
    if (!num)
        return;
    if (b[0] && no[0])
        str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), no, 6);
}
/* the header: the chosen sound's kind and number; both chosen: how the keys play them (LAYER, STEREO, DUEL) */
static void home_title(char *tb)
{
    if (song.both)
        str_cpy(tb, PLS_NAME[play_pos()], 16);
    else
        home_kind(song.sel, tb, 1);
}
static uint16_t home_title_col(void) { return song.both ? T_MID : part_tint(song.sel, PT_QUIET); }
static int home_fits(const aafont_t *f, const char *s, int32_t room)   /* f has every character of s and s is no wider than room */
{
    const char *p;
    for (p = s; *p; p++)
        if (glyph_at(f, (uint8_t)*p) < 0)
            return 0;
    return text_w(f, s) <= room;
}
/* both chosen: the px left on part pi's name line beside its name, its number and its engine; under 7 the number has no place there (GLASS SHARDS, HYPNO TUNNEL): the footer says it */
static int32_t home_no_room(uint32_t pi)
{
    char nm[14], no[6];
    int32_t w;
    (void)home_sound(pi, nm, no);
    w = HM_X1 + 1 - HM_X0 - text_w(&AF_S, home_eng(pi)) - text_w(&AF_S, no);
    return w - (home_fits(&AF_L, nm, w + text_w(&AF_S, no) - HM_NGAP) ? text_w(&AF_L, nm) - 1 : text_w(&AF_T, nm));
}
/* the footer's left: the other part's name (a) and engine (b); both chosen: what kind of sound each is, part 1's (a) and part 2's (b). Each holds 16 */
static void home_foot(char *a, char *b)
{
    char no[6];
    if (song.both) {
        home_kind(0u, a, home_no_room(0u) < 7);
        home_kind(1u, b, home_no_room(1u) < 7);
    } else {
        (void)home_sound(song.sel ^ 1u, a, no);
        str_cpy(b, home_eng(song.sel ^ 1u), 16);
    }
}
/* .. drawn at the canvas row fy, up to x r: half a pixel closer letter by letter where the two are too long for it (HYPNO TUNNEL GROUND), then a alone */
static int32_t home_word(int32_t x16, int32_t y, const char *s, int32_t trk, int32_t col);
static void home_foot_draw(const char *a, const char *b, int32_t fy, int32_t r)
{
    const uint32_t o = song.both ? 0u : song.sel ^ 1u;
    int32_t trk = 0, x = UT_FOOT_X * 16;
    if (x + home_word(0, 0, a, 0, -1) + UT_FOOT_WORD_GAP * 16 + home_word(0, 0, b, 0, -1) > r * 16)
        trk = -8;
    x += home_word(x, fy, a, trk, part_tint(o, PT_QUIET)) + (a[0] ? UT_FOOT_WORD_GAP * 16 : 0);
    if (x + home_word(0, 0, b, trk, -1) <= r * 16)
        home_word(x, fy, b, trk, song.both ? part_tint(1u, PT_QUIET) : part_tint(o, PT_LOW));
}
/* knob k's value of part pi as the page shows it (v holds PV_LEN + 4) */
static void home_val(uint32_t pi, uint32_t c, char *v)
{
    const track_t *t = &trk[pi % NSHOWN];
    h1_fmt(track_desc(t, HM_CTL[c].id), card_vv(&t->p[HM_CTL[c].id]), v);
}
/* a name strip: part k's sound in the part's colour, the engine that makes it at the right, quieter; rows y .. y + h - 1, the capitals' last row base. big: face Y (21 px capitals), else (both
 * chosen) L (17) and the sound's number after the name, quieter still, where it leaves room (the header has it with one part chosen); a name too long for it (one the player typed: every factory name fits) the next smaller face */
static void home_name(uint32_t k, int32_t y, int32_t h, int32_t base, int big)
{
    static uint32_t last[2];
    char nm[14], no[6];
    const char *en = home_eng(k);
    const int32_t room = HM_X1 - HM_X0 + 1 - text_w(&AF_S, en) - HM_NGAP;
    const uint16_t c = T_PTHEME(k);
    uint32_t key;
    (void)home_sound(k, nm, no);
    int32_t x;
    key = str_hash(str_hash(str_hash((uint32_t)y * 77u + ux.pal * 40503u + 1u, nm), en), no);
    if (!ui.force && key == last[k & 1u])
        return;
    last[k & 1u] = key;
    base -= y;
    cv_begin(240, (uint32_t)h, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    if (big && home_fits(&AF_Y, nm, room))
        x = cv_text_on(HM_X0 - 1, UT_TY(Y, base), &AF_Y, nm, c, T_BG);
    else if (home_fits(&AF_L, nm, room))
        x = cv_text_on(HM_X0 - 1, UT_TY(L, base), &AF_L, nm, c, T_BG);
    else
        x = cv_text_on(HM_X0, UT_TY(T, base), &AF_T, nm, c, T_BG);
    if (!big && no[0]) {                                 /* (the number: HM_NGAP after the name; between the longest name and the engine in the middle) */
        const int32_t g = home_no_room(k);
        if (g >= 7)
            cv_text_on(x + (g >= 2 * HM_NGAP ? HM_NGAP : (g + 1) / 2), UT_TY(S, base), &AF_S, no, part_tint(k, PT_LOW), T_BG);
    }
    cv_text_r(HM_X1, UT_TY(S, base), &AF_S, en, part_tint(k, PT_QUIET), T_BG);
    cv_blit(0, (uint32_t)y);
}
static void home_names(void)
{
    if (song.both) {
        home_name(0u, UT_HM2_NM1_Y, UT_HM2_NM_H, UT_HM2_NM1_Y + UT_HM2_NM_BASE, 0);
        home_name(1u, UT_HM2_NM2_Y, UT_HM2_NM_H, UT_HM2_NM2_Y + UT_HM2_NM_BASE, 0);
    } else
        home_name(song.sel, HM_NAME_Y, HM_NAME_H, HM_NAME_BASE, 1);
}
/* a name with tracking trk (1/16 px a letter; the space inside ENV MOD stays whole) from x16, drawn if col is not negative -> its width, 1/16 px */
static int32_t home_word(int32_t x16, int32_t y, const char *s, int32_t trk, int32_t col)
{
    const int32_t x0 = x16;
    char ch[2] = {0, 0};
    for (; *s; s++) {
        ch[0] = *s;
        if (col >= 0)
            cv_text_x16(x16, y, &AF_S, ch, (uint16_t)col, T_BG);
        x16 += text_w16(&AF_S, ch) + (*s == ' ' ? 0 : trk);
    }
    return x16 - x0;
}
/* the columns of the controls c[4]: their left edges x16[4] in 1/16 px -> the names' tracking (0, or -8 = half a pixel closer letter by letter where the four words would stand
 * nearly as close to each other as two words of one name: a 303's CUTOFF RESONANCE ENV MOD DECAY) */
static int32_t home_cols(const uint32_t *c, int32_t *x16)
{
    int32_t w[4], sum, trk = 0, gap, grid = 1;
    uint32_t i;
    for (;;) {
        for (i = 0, sum = 0; i < 4u; i++) {
            const int32_t lo = (!c[i] ? HM_RAILW : c[i] == HC_BARS ? HM_BARSW : HM_COLW) * 16;
            w[i] = home_word(0, 0, HM_CTL[c[i]].name, c[i] ? trk : 0, -1);
            w[i] = w[i] < lo ? lo : w[i];
            sum += w[i];
            grid &= i == 3u || w[i] <= (HM_PITCH - HM_GAP) * 16;
        }
        gap = ((HM_X1 - HM_X0) * 16 - sum) / 3;
        if (grid || trk || gap >= HM_GAP * 16)
            break;
        trk = -8;
    }
    for (i = 0; i < 4u; i++)
        x16[i] = grid ? (HM_X0 + HM_PITCH * (int32_t)i) * 16 : i ? x16[i - 1u] + w[i - 1u] + gap : HM_X0 * 16;
    return trk;
}
/* the control does nothing now for part k: its module is off (GLO > MODULES), or the echo with the delay's MIX at 0 */
static int home_idle(uint32_t k, uint32_t c)
{
    return mods_fade_vp(&trk[k].p[HM_CTL[c].id]) || (c == HC_ECHO && h1_echo_why());
}
/* the knob strip: the names, and under each the value in the part's colour; both chosen: part 1's value, part 2's under it. The knob being turned: its value in a pill of the part's colour,
 * as the part's number beside its wave, its name bright */
static void home_knobs(void)
{
    static uint32_t last;
    const uint32_t pi = song.sel, k0 = song.both ? 0u : pi, k1 = song.both ? 1u : pi, hot = ui.hot_t ? ui.hot_col % 4u : 4u;
    const int32_t y0 = song.both ? UT_HM2_WV_END : HM_K_Y, nb = (song.both ? UT_HM2_K_NBASE : HM_K_NBASE) - y0;
    const int hint = ui.save_t0 != 0u;
    uint32_t i, k, idle = 0, key = pi * 77u + song.both * 3u + (uint32_t)hint * 5u + ux.pal * 40503u + hot * 911u + 1u, c[4];
    char v[2][4][PV_LEN + 4];
    int32_t x[4], trk;
    for (i = 0; i < 4u; i++) {
        c[i] = home_ctl(pi, i);
        for (k = k0; k <= k1; k++) {
            v[k][i][0] = 0;
            if (c[i]) {
                home_val(k, c[i], v[k][i]);
                idle |= (uint32_t)home_idle(k, c[i]) << (k * 4u + i);
            }
            key = str_hash(key + c[i] * 131u, v[k][i]);
        }
    }
    key += idle * 0x2F1Bu;
#if TIDE_HOME == 1
    k1_rail = song.both ? 3u : (uint8_t)(1u << pi);
    k1_rail_to = tide_moves(pi) ? tide_rail_to() : 0u;
    key += k1_rail_key();
#endif
    if (!ui.force && key == last) {
        k1_rail = 0;
        return;
    }
    last = key;
    cv_begin(240, (uint32_t)(Y_FOOT + 15 - y0), T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    if (hint)
        cv_text_in(0, UT_TY(S, (HM_K_NBASE + HM_K_VBASE) / 2 - y0), 240, &AF_S, "HOLD SAVE = SAVE PATCH", part_tint(pi, PT_QUIET), T_BG);
    trk = home_cols(c, x);
    for (i = 0; i < 4u && !hint; i++) {
        const int off = song.both ? ((idle >> i) & 0x11u) == 0x11u : (idle >> (pi * 4u + i)) & 1u;
        home_word(x[i], UT_TY(S, nb), HM_CTL[c[i]].name, c[i] ? trk : 0,
                  song.both ? (off ? T_DIM : hot == i ? T_TEXT : T_MID) : (off ? part_tint(pi, PT_LOW) : hot == i ? T_PTHEME(pi) : part_tint(pi, PT_QUIET)));
#if TIDE_HOME == 1
        if (!c[i]) {
            k1_rail_w = HM_RAILW - 2 * (3 + 8);
            (void)k1_rail_draw(x[i] >> 4, HM_K_VBASE - y0, 0);
            k1_rail_w = 0;
            continue;
        }
#endif
        for (k = k0; k <= k1; k++) {
            const int32_t vb = (!song.both ? HM_K_VBASE : k ? UT_HM2_K_V2BASE : UT_HM2_K_V1BASE) - y0;
            const uint16_t pc = (idle >> (k * 4u + i)) & 1u ? part_tint(k, PT_LOW) : T_PTHEME(k);
            if (hot == i)
                cv_rrect((x[i] >> 4) - 3, vb - AF_S_CAP_H, text_w(&AF_S, v[k][i]) + 6, AF_S_CAP_H + 2, 3, pc, T_BG);
            cv_text_x16(x[i], UT_TY(S, vb), &AF_S, v[k][i], hot == i ? T_BG : pc, hot == i ? pc : T_BG);
        }
    }
    k1_rail = 0;
    cv_blit(0, (uint32_t)y0);
}
