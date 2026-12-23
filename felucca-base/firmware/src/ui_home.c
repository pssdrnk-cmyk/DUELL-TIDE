/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME as the sound (b22, TIDE_HOME 1 and 2; tide.h): the chosen part's sound by its name in large capitals (face Y) with its type beside it, both parts' moving waves
 * (ui_scope.c, unchanged), and four knobs that belong to that sound, named in whole words. Included by ui_draw.c.
 *   rows   0 ..  23  the header: the capsules and the loop dots; in the title's place, quiet, the engine and the sound's number; a turned knob's name and value over it, as today
 *         25 ..  49  the name (HM_NAME_BASE its capitals' last row), the type at the right on the same line
 *         UT_HM_WV_Y .. UT_HM_WV_END - 1  the waves, two lanes of 65 rows (68 on the MORPH page): 13 ridges each as before
 *        184 .. 210  the knobs: the name (S, grey) and under it the value (S, the part's colour), spread over x HM_X0 .. HM_X1
 *        217 .. 239  the footer's one row: the other part's number and name, the tempo, the page's number, the battery
 * Everything but the waves is a strip of its own, drawn again only when what it says changes: the page costs what the MORPH page cost.
 * TIDE_HOME 1 (A): knob 1 stays MORPH (the A-B rail in its column), knobs 2 .. 4 three of the sound's four (hm_set's last byte: the one left out).
 * TIDE_HOME 2 (B): all four are the sound's; MORPH is knob 1 of AUTO TIDE */
#define HM_X0 5                                          /* the left edge of the name, the knobs and the footer (UT_FOOT_X) */
#define HM_X1 236                                        /* the right edge: the battery's and the capsule's */
#define HM_NAME_Y 25
#define HM_NAME_H (UT_HM_WV_Y - HM_NAME_Y)
#define HM_NAME_BASE 46
#define HM_NGAP 9                                        /* the name to its type, at least */
#define HM_K_Y UT_HM_WV_END
#define HM_K_H (Y_FOOT + 15 - HM_K_Y)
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
static int32_t tide_heard_to(uint32_t pi);              /* (tide_ui.c) */
/* the sound part pi plays now: its name (nm holds 14), its number (no holds 6: "#131", empty in no slot) -> its category (CAT_*). The heard one, as the footer names it (tide_ui.c) */
static uint32_t home_sound(uint32_t pi, char *nm, char *no)
{
    char b[20];
    const track_t *t = &trk[pi % NSHOWN];
    const int32_t to = tide_heard_to(pi);
    uint32_t i = 0;
    tide_part_name(pi, b);
    no[0] = 0;
    if (b[0] == '#') {
        for (; b[i] && b[i] != ' ' && i < 5u; i++)
            no[i] = b[i];
        no[i] = 0;
        i += b[i] == ' ';
    }
    str_cpy(nm, b + i, 14);
    return to >= 0 ? preset_cat(t->eng_req % NENGINES, (uint32_t)to) : UP_REC_USER(t) ? sl_cat((uint32_t)t->user - 1u) : preset_cat(t->eng_req % NENGINES, t->preset);
}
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
static uint32_t home_ctl(uint32_t pi, uint32_t k)        /* the control knob k of part pi turns now */
{
    char nm[14], no[6];
    return home_pick(home_set(pi, home_sound(pi, nm, no)), k);
}
static void home_take(uint32_t pi)                       /* a sound was loaded into part pi (morph.c h1_take) */
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        const hm_ctl_t *c = &HM_CTL[home_ctl(pi, k)];
        hm_orig[pi][k][0] = trk[pi].p[c->id];
        hm_orig[pi][k][1] = trk[pi].p[c->id2];
    }
}
static int home_on(void)
{
    return TIDE_WAVE_PAGE(cur_page()) && !ui.perf && !ui.layer && !ui.menu && !ui.guide && !ui.uboot && !ui.confirm && !ui.ml.on && !name_on() && !oct_show_on() && !seq_counting();
}
static void home_title(char *tb)
{
    char nm[14], no[6];
    (void)home_sound(song.sel, nm, no);
    str_cpy(tb, eng_shown(ENGINES[TSEL->eng_req % NENGINES]->name), 16);
    if (no[0])
        str_cpy(tb + str_len(tb), " ", 2);
    str_cpy(tb + str_len(tb), no, 6);
}
static void home_foot(char *no, char *nm)
{
    (void)home_sound(song.sel ^ 1u, nm, no);
}
/* knob k's value of part pi as the page shows it (v holds PV_LEN + 4) */
static void home_val(uint32_t pi, uint32_t c, char *v)
{
    const track_t *t = &trk[pi % NSHOWN];
    h1_fmt(track_desc(t, HM_CTL[c].id), card_vv(&t->p[HM_CTL[c].id]), v);
}
/* the name strip */
static uint32_t home_name(void)                         /* -> the sound's category */
{
    static uint32_t last;
    char nm[14], no[6];
    const uint32_t pi = song.sel, cat = home_sound(pi, nm, no);
    const uint32_t key = str_hash(pi * 77u + cat * 1931u + ux.pal * 40503u + 1u, nm);
    const int32_t base = HM_NAME_BASE - HM_NAME_Y;
    const char *ty = CAT_NAME[cat % CAT_N];
    const int typed = cat && cat != CAT_OTHER;
    if (!ui.force && key == last)
        return cat;
    last = key;
    cv_begin(240, HM_NAME_H, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    const int32_t room = HM_X1 - HM_X0 + 1 - (typed ? text_w(&AF_S, ty) + HM_NGAP : 0);
    if (text_w(&AF_Y, nm) <= room)                       /* (every factory name; a longer one the player typed: the next smaller face) */
        cv_text_on(HM_X0 - 1, UT_TY(Y, base), &AF_Y, nm, T_TEXT, T_BG);
    else
        cv_text_on(HM_X0 - 1, UT_TY(L, base), &AF_L, nm, T_TEXT, T_BG);
    if (typed && text_w(&AF_L, nm) <= room)
        cv_text_r(HM_X1, UT_TY(S, base), &AF_S, ty, part_col(pi), T_BG);
    cv_blit(0, HM_NAME_Y);
    return cat;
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
/* the knob strip */
static void home_knobs(uint32_t cat)
{
    static uint32_t last;
    const uint32_t pi = song.sel;
    const uint8_t *s = home_set(pi, cat);
    const int dim = h1_echo_why() != 0, hint = ui.save_t0 != 0u;
    uint32_t i, key = pi * 77u + (uint32_t)dim * 3u + (uint32_t)hint * 5u + ux.pal * 40503u + (ui.hot_t ? ui.hot_col % 4u + 1u : 0u) * 911u + 1u, c[4];
    char v[4][PV_LEN + 4];
    int32_t x[4], trk;
    for (i = 0; i < 4u; i++) {
        c[i] = home_pick(s, i);
        v[i][0] = 0;
        if (c[i])
            home_val(pi, c[i], v[i]);
        key = str_hash(key + c[i] * 131u, v[i]);
    }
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
    cv_begin(240, HM_K_H, T_BG);
    cv_bg = T_BG;
    cv_oy = 0;
    if (hint)
        cv_text_in(0, UT_TY(S, (HM_K_NBASE + HM_K_VBASE) / 2 - HM_K_Y), 240, &AF_S, "HOLD SAVE = SAVE PATCH", T_DIM, T_BG);
    trk = home_cols(c, x);
    for (i = 0; i < 4u && !hint; i++) {
        const int hot = ui.hot_t && ui.hot_col == i, d = dim && c[i] == HC_ECHO;
        home_word(x[i], UT_TY(S, HM_K_NBASE - HM_K_Y), HM_CTL[c[i]].name, c[i] ? trk : 0, d ? T_DIM : hot ? T_ACCENT : T_MID);
#if TIDE_HOME == 1
        if (!c[i]) {
            k1_rail_w = HM_RAILW - 2 * (3 + 8);
            (void)k1_rail_draw(x[i] >> 4, HM_K_VBASE - HM_K_Y, 0);
            k1_rail_w = 0;
            continue;
        }
#endif
        cv_text_x16(x[i], UT_TY(S, HM_K_VBASE - HM_K_Y), &AF_S, v[i], d ? T_DIM : VAL(i), T_BG);
    }
    k1_rail = 0;
    cv_blit(0, HM_K_Y);
}
