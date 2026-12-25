/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Icons: 4-bit alpha cells of the Fukiai icon font (MIT), Huffman-coded (cv_alpha_hc), 12 px (parameters, lists, the
 * header's lock): web/fukiai.ttf -> build/gen/ui_icons.h
 * (tools/gen_aa_icons.py; names from assets/icons.json). Which icon a parameter gets is decided
 * here, by its label. FELUCCA_ICONS=0 turns the parameter icons off (labels get their full width back). */
#include "ui_icons.h"
#ifndef FELUCCA_ICONS
#define FELUCCA_ICONS 1
#endif
#define ICON_CELL 12

/* track k's indicator: not an icon of the font (its numerals alias at 12 to 16 px) but the digit 1..4 in
 * Inter Tight on a cushion, a rounded square in the keycap's language, drawn by cv_icon_on: the cushion in the
 * icon's ink (the selected track's: the accent), the digit in what lies under it; rounded, as the
 * keycaps are. (filled: kept for the callers; every cushion is filled) */
#define ICON_TRK 0xF0u                                /* + k (above ICON_COUNT, below ICON_AUTO) */
static uint32_t trk_icon(uint32_t k, int filled) { (void)filled; return ICON_TRK + k % NTRK; }
static int32_t cv_trk_r(int32_t x, int32_t y, uint32_t size, uint32_t k, uint16_t fill, uint16_t under, uint32_t ring)
{
    const aafont_t *f = size > 16u ? &AF_M : &AF_S;
    char s[2] = {(char)('1' + k), 0};
    const aag_t *g = &f->g[glyph(f, (uint8_t)s[0])];
    const aagm_t *m = &f->metrics[glyph(f, (uint8_t)s[0]) >> f->psh];
    int32_t in = size > 16u ? 2 : 0, w = (int32_t)size - 2 * in;
    int32_t nud = k == 0u ? 1 : 0;   /* the 1's ink centred looks right of centre (its flag): nudged left 1 px (2 looked left) */
    cv_rrect(x + in, y + in, w, w, -(w / 4), fill, under);
    if (ring)                        /* an outline: MONO's part 2 (the digit in the fill's colour on what lies under it) */
        cv_rrect(x + in + 2, y + in + 2, w - 4, w - 4, -((w - 4) / 4), under, fill);
    GFX_HOOK_ALIGN(x + in - nud, y + in, x + in + w - nud, y + in + w, AL_HV, "track cushion digit");   /* (the 1: measured against its nudge) */
    if (ring)
        cv_text_on(x + in + (w - (int32_t)glyph_bw(g)) / 2 - glyph_bx(g) - nud, y + in + (w - m->bh) / 2 - m->by, f, s, fill, under);
    else
        cv_text_on(x + in + (w - (int32_t)glyph_bw(g)) / 2 - glyph_bx(g) - nud, y + in + (w - m->bh) / 2 - m->by, f, s, under, fill);   /* its ink centred */
    GFX_HOOK_ITEM(x + in, y + in, x + in + w, y + in + w);
    return (int32_t)size;
}
static int32_t cv_trk(int32_t x, int32_t y, uint32_t size, uint32_t k, uint16_t fill, uint16_t under)
{
    return cv_trk_r(x, y, size, k, fill, under, 0u);
}
/* part k's badge (DUELL 5a): lit, a filled cushion in the part's colour (MONO: part 1 solid white, part 2 a white
 * outline); not lit, DIM (faded). Size 16: S digit, 24: M digit on a 20 px cushion */
static int32_t cv_part(int32_t x, int32_t y, uint32_t size, uint32_t k, uint32_t lit, uint16_t under)
{
    return cv_trk_r(x, y, size, k, lit ? T_PTHEME(k) : T_DIM, under, lit && ux.bw && k == 1u);
}

/* icon id's cell number, -1: none. Every cell is 12 px (*size 12): the icons are made at 12 px only (tools/gen_aa_icons.py --sizes;
 * b20 flash room: the 16 and 24 px cells were never drawn: the one 16 px call, the header's lock, had none and drew its 12 px cell,
 * as an icon asked for at 16 or 24 px without a cell of that size always did) */
static int32_t icon_cell(uint32_t *size, uint32_t id)
{
    if (id >= ICON_COUNT || AI12_IDX[id] == 0xFFu)
        return -1;
    *size = 12u;
    return AI12_IDX[id];
}
/* the ink box of icon id drawn at (0, 0) in a size px cell: b = x0 y0 x1 y1 (past the ink), from the generator's
 * table (tools/gen_aa_icons.py AI*_INK); a cushion: the cushion; nothing: the cell */
static void icon_ink(uint32_t size, uint32_t id, int32_t *b)
{
    uint32_t sz = size, v, i;
    int32_t k = id - ICON_TRK < NTRK ? -1 : icon_cell(&sz, id), in = id - ICON_TRK < NTRK && size > 16u ? 2 : 0;
    if (k < 0) {
        b[0] = b[1] = in;
        b[2] = b[3] = (int32_t)size - in;
        return;
    }
    v = AI12_INK[k];                                /* a nibble each, x1-1 y1-1 */
    v = ((v & 15u) | (v & 0xF0u) << 4 | (v & 0xF00u) << 8 | (v & 0xF000u) << 12) + 0x01010000u;
    for (i = 0; i < 4u; i++)
        b[i] = (int32_t)(v >> (8u * i) & 255u);
}

/* icon id (its 12 px cell, also when asked for at 16 or 24 px; a part's cushion at size), fg on bg; returns its width */
static int32_t cv_icon_on(int32_t x, int32_t y, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t k;
    if (id - ICON_TRK < NTRK)       /* a part's cushion in MID or THEME: that part's colour (SPEC 5a); DIM, ACCENT, INK stay */
        return cv_trk(x, y, size, id - ICON_TRK, fg == T_MID || fg == T_THEME ? T_PTHEME(id - ICON_TRK) : fg, bg);
    if ((k = icon_cell(&size, id)) < 0)
        return 0;
    cv_alpha_hc(x, y, size, size, AI12_DATA + AI12_OFF[k], AI_HC, ramp(fg, bg));
    GFX_HOOK_ICON(x, y, size, id);
    GFX_HOOK_TEXT(x, y + CV_Y, x + (int32_t)size, y + CV_Y + (int32_t)size, "icon", 4u);
    return (int32_t)size;
}
/* the same, its ink centred across x .. x + w (w 0: the cell at x) and up and down in y .. y + h (h 0: the cell at y);
 * a pixel left over goes left / up */
static int32_t cv_icon_in(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    int32_t b[4];
    icon_ink(size, id, b);
    if (w)
        x += HALF_UP(w - (b[2] - b[0])) - b[0];
    if (h)
        y += HALF_UP(h - (b[3] - b[1])) - b[1];
    return cv_icon_on(x, y, size, id, fg, bg);
}
/* the same, its ink centred on the line cy (between rows cy - 1 and cy: the middle of rows 0 .. 2 cy - 1, the odd row
 * left over going up; header icons: each glyph sits differently in its cell) */
static int32_t cv_icon_mid(int32_t x, int32_t cy, uint32_t size, uint32_t id, uint16_t fg, uint16_t bg)
{
    GFX_HOOK_ALIGN(0, 0, 0, 2 * cy, AL_V | AL_PASS, "header icon on its middle");
    return cv_icon_in(x, 0, 0, 2 * cy, size, id, fg, bg);
}
#define ICON_X_QUICK ICON_ACCENT          /* the QUICK layers' header mark, a lightning bolt (Fukiai symbol_thunder_f, the ACCENT
                                           * icon's glyph, drawn at 12 px: no new cell, ui_draw.c head_msg) */
#define ICON_NONE 0xFFu                   /* no icon (empty column) */
#define ICON_AUTO 0xFEu                   /* draw_column: look the label up */
#define ICON_GAP 2                        /* px between the icon and the label */

#if FELUCCA_ICONS
typedef struct {
    const char *label;
    uint8_t icon;
} icon_map_t;

/* label -> icon. Labels shared by several parameters (RATE, WAVE, SET) are
 * told apart by descriptor in param_icon(). Unknown labels get ICON_GENERIC. */
#define ICON_MAP_(X) \
    /* track: ENV, LFO, destinations */ \
    X("LVL", ICON_LEVEL) X("ATK", ICON_ATTACK) X("DEC", ICON_DECAY) X("SUS", ICON_SUSTAIN) \
    X("REL", ICON_RELEASE) X("FLT", ICON_CUTOFF) X("PIT", ICON_PITCH) X("SHP", ICON_SHAPE) \
    X("FX", ICON_MOD) X("RATE", ICON_RATE) X("WAVE", ICON_WAVE) X("PHS", ICON_PHASE) \
    X("FADE", ICON_FADE) X("AMP", ICON_LEVEL) \
    /* arp, scale, pattern */ \
    X("MODE", ICON_ARP) X("OCT", ICON_OCTAVE) X("GATE", ICON_GATE) X("SWG", ICON_SWING) \
    X("PROB", ICON_PROB) X("HOLD", ICON_HOLD) X("ORD", ICON_ORDER) X("ROOT", ICON_PITCH) \
    X("SCALE", ICON_SCALE) X("QNT", ICON_QUANTIZE) X("TRN", ICON_TRANSPOSE) X("LEN", ICON_LENGTH) \
    X("DIV", ICON_DIVISION) X("VOIC", ICON_OCTAVE) /* (CHRD: below, PHYS's) */ \
    /* fx sends, voice */ \
    X("SAT", ICON_DIST) X("FAR", ICON_LEVEL) X("LOW", ICON_TONE) X("MID", ICON_TONE) X("HIGH", ICON_TONE) X("LO HZ", ICON_CUTOFF) \
    X("MD HZ", ICON_CUTOFF) X("HI HZ", ICON_CUTOFF) X("PING", ICON_DELAY) X("CHO", ICON_CHORUS) X("DLY", ICON_DELAY) X("REV", ICON_REVERB) \
    X("VCE", ICON_VOICE) X("GLD", ICON_GLIDE) X("GLMOD", ICON_GLIDE) X("PRIO", ICON_ORDER) \
    X("ALLOC", ICON_VOICE) X("DTUNE", ICON_DETUNE) X("PAN", ICON_PAN) X("MUTE", ICON_MUTE) \
    /* global */ \
    X("TEMPO", ICON_TEMPO) X("CLK", ICON_TEMPO) X("TUNE", ICON_TUNE) X("TIME", ICON_TIME) \
    X("FDBK", ICON_FEEDBACK) X("COLR", ICON_TONE) X("MIX", ICON_MIX) X("SIZE", ICON_SIZE) \
    X("DAMP", ICON_DAMP) X("TYPE", ICON_REVERB) X("CRT", ICON_RATE) X("CDP", ICON_MOD) X("MIDI", ICON_MIDI) \
    X("SYNC", ICON_TEMPO) X("ROUT", ICON_MIX) X("CPU", ICON_CHIP) X("SLOT", ICON_SAVE) \
    X("LOAD", ICON_LOAD) X("SAVE", ICON_SAVE) X("ENG", ICON_WAVE) X("CLFO", ICON_TONE) X("ERTR", ICON_REVERB) X("KDUCK", ICON_GATE) \
    X("INIT", ICON_CLEAR) X("ERASE", ICON_CLEAR) X("CH", ICON_MIDI) X("LEVEL", ICON_LEVEL) \
    /* engines (eng_*.c edit[] labels) */ \
    X("DTN", ICON_DETUNE) X("NOIS", ICON_NOISE) X("CUT", ICON_CUTOFF) X("RES", ICON_RESO) \
    X("DRV", ICON_DRIVE) X("KTR", ICON_KEYTRACK) X("ALG", ICON_ALGORITHM) X("R2", ICON_RATIO) \
    X("R3", ICON_RATIO) X("R4", ICON_RATIO) X("IDX", ICON_MOD) X("MDEC", ICON_DECAY) \
    X("FB", ICON_FEEDBACK) X("CRSH", ICON_BITS) \
    X("VIB", ICON_VIBRATO) X("ARP", ICON_ARP) X("TONE", ICON_TONE) \
    X("BITS", ICON_BITS) X("WAVE2", ICON_WAVE) X("SUB", ICON_SUB) \
    X("FOLD", ICON_FOLD) X("INT2", ICON_TRANSPOSE) \
    X("PW", ICON_PULSE) \
    X("REG", ICON_DRAWBAR) X("BODY", ICON_LEVEL) X("TOP", ICON_TONE) X("PERC", ICON_DECAY) \
    X("CLICK", ICON_ATTACK) X("ROTR", ICON_VIBRATO) \
    X("POS", ICON_PHASE) X("DENS", ICON_GRAIN) X("SPRD", ICON_NOISE) \
    X("MODEL", ICON_PHYS) X("STRC", ICON_SHAPE) X("BRIT", ICON_TONE) X("BOW", ICON_SUSTAIN) X("EXC", ICON_MIX) /* PHYS */ \
    X("HARM", ICON_RATIO) X("BEND", ICON_SWEEP) X("CHRD", ICON_SCALE) X("SYMP", ICON_MIX) X("DECY", ICON_DECAY) \
    X("RUN", ICON_STEPS) X("DIRT", ICON_DRIVE) X("ALIVE", ICON_VIBRATO) X("TAIL", ICON_REVERB) /* GROUND (TONE: above) */ \
    X("SNAP", ICON_NOISE) /* PHYS: MEMB, SYMP */ \
    X("BUZZ", ICON_PULSE) X("Q", ICON_RESO) \
    X("FREQ", ICON_CUTOFF) X("TRK", ICON_KEYTRACK) X("DRFT", ICON_SWEEP) /* NOISE (COLR, DENS, CRSH: above) */ \
    X("MLVL", ICON_MOD) X("MRAT", ICON_RATIO) X("MEG", ICON_DECAY) X("VMOD", ICON_ACCENT) X("DTUN", ICON_DETUNE) \
    X("SLOT", ICON_LOAD) /* FM6 (ALG, FB: above) */ \
    /* fixed columns drawn by ui_draw.c (STEP page, preset browser) */ \
    X("NOTE", ICON_PITCH) X("STEP", ICON_STEPS) X("FLAG", ICON_ACCENT) X("ACC", ICON_ACCENT) X("SLD", ICON_SLIDE) \
    X("TRACK", ICON_MIX) /* TRACKS page (LEVEL, LEN, PAN: above) */ \
    X("RLS", ICON_RELEASE) X("DEPTH", ICON_MIX) /* (DUCK, INSERT's DEPTH) */ \
    X("KTRK", ICON_KEYTRACK) X("MKTRK", ICON_KEYTRACK) X("ENV 2", ICON_ENV) X("LFO 1", ICON_LFO_WAVE)
#define IM_L(l, i) l,
#define IM_I(l, i) i,
static const char *const ICON_LABEL[] = { ICON_MAP_(IM_L) };      /* (two arrays: 5 B a label, a struct would take 8) */
static const uint8_t ICON_LABEL_ICON[] = { ICON_MAP_(IM_I) };

static uint32_t icon_for_label(const char *l)
{
    uint32_t i;
    if (!l || !l[0] || l[0] == '-')
        return ICON_NONE;
    for (i = 0; i < sizeof(ICON_LABEL_ICON); i++)
        if (str_eq(l, ICON_LABEL[i]))
            return ICON_LABEL_ICON[i];
    return ICON_GENERIC;
}

/* WAVE / WAVE2 set to a shape: that shape's icon (value names of the engines and the LFO) */
static const icon_map_t WAVE_ICON[] = {
    {"SIN", ICON_W_SIN}, {"TRI", ICON_W_TRI}, {"SAW", ICON_W_SAW}, {"SQR", ICON_W_SQR},
    {"PWM", ICON_W_PWM}, {"S&H", ICON_W_SH}, {"NOIS", ICON_NOISE},
    {"NOISE", ICON_NOISE}, {"SQUARE", ICON_W_SQR}, {"PULSE", ICON_W_PLS},
};

static uint32_t param_icon(const param_desc_t *d, int32_t v)
{
    uint32_t i;
    if (!d)
        return ICON_NONE;
    if (d->fmt == F_ENUM && d->names && v >= d->min && v <= d->max &&
        (str_eq(d->label, "WAVE") || str_eq(d->label, "WAVE2")))
        for (i = 0; i < sizeof(WAVE_ICON) / sizeof(WAVE_ICON[0]); i++)
            if (str_eq(d->names[v], WAVE_ICON[i].label))
                return WAVE_ICON[i].icon;
    if (d == &TP[P_LWAVE])
        return ICON_LFO_WAVE;                 /* "WAVE" is also the oscillator wave */
    if (d == &TP[P_ARATE])
        return ICON_DIVISION;                 /* the arp's RATE is a note division, not Hz */
    if (d == &TP[P_TWTYPE] || d == &TP[P_FREEC] || d == &TP[P_FREED])
        return ICON_CUTOFF;                   /* ANALOG's filter TYPE: "TYPE" is also the reverb's; the multimode filter's MODE, SLOPE */
    if (d == &TP[P_DKRATE])
        return ICON_DIVISION;                 /* DUCK 1: PUMP's RATE, a note division */
    if (d == &TP[P_DKSRC])
        return ICON_MIX;
    if (d == &TP[P_DKTHR])
        return ICON_GATE;
    if (d == &TP[P_ESYNC])
        return ICON_TEMPO;                    /* ENV SYNC: as LFO 2's SYNC */
    if (d->names == N_NOISE_MODE)
        return ICON_NOISE;                    /* NOISE's MODE is the source; its CLK the register clock */
    if (d == &NOISE_CLK)
        return ICON_RATE;
    return icon_for_label(d->label);
}

/* the MOD page: the icon of a source, of a destination (an engine parameter: its own) */
static uint32_t mod_src_icon(int32_t s)
{
    static const uint8_t I[MS_N] = {ICON_MOD, ICON_LFO_WAVE, ICON_ENV, ICON_ACCENT, ICON_KEYTRACK, ICON_PROB,
                                    ICON_MOD, ICON_MIDI, ICON_LEVEL, ICON_W_SH, ICON_GLIDE, [MS_ENV2] = ICON_ENV, [MS_LFO2] = ICON_LFO_WAVE,
                                    [MS_MORPH] = ICON_MIX, [MS_DUCK] = ICON_LEVEL, [MS_CYCLE] = ICON_ENV, [MS_BREATH] = ICON_MIDI, [MS_FOOT] = ICON_MIDI};
    return I[clamp(s, 0, MS_N - 1)];
}
static uint32_t mod_dst_icon(const track_t *t, int32_t d)
{
    static const uint8_t I[MD_E1] = {ICON_MOD, ICON_PITCH, ICON_CUTOFF, ICON_SHAPE, ICON_LEVEL, ICON_PAN, ICON_DIST,
                                     ICON_CHORUS, ICON_DELAY, ICON_REVERB, ICON_RATE, ICON_VIBRATO};
    uint32_t id;
    d = clamp(d, 0, MD_N - 1);
    if (d == MD_DEPTH || d == MD_DEPTH2)
        return ICON_LFO_WAVE;
    if (d == MD_RATE2)
        return ICON_RATE;
    if (d >= MD_CUT2 && d <= MD_BLEND)                  /* filter 2's values; the SUB LEVEL below */
        return ICON_CUTOFF;
    if (d == MD_SUBLVL)
        return ICON_LEVEL;
    if (d < MD_E1)
        return I[d];
    if (MD_IS_BUS(d))                                   /* a bus value: its effect's (FMODE after them is a part value) */
        return d <= MD_CDEP ? ICON_CHORUS : d <= MD_DMRATE ? ICON_DELAY : ICON_REVERB;
    id = mod_param((uint32_t)d);                        /* an engine parameter, a part's: its own */
    return param_icon(track_desc(t, id), t->p[id]);
}

/* engine name (ENGINES[]->name) -> icon */
static uint32_t engine_icon(const char *name)
{
    static const icon_map_t M[] = {
        {"ANALOG", ICON_WAVE},
        {"WHEEL", ICON_DRAWBAR},
        {"PHYS", ICON_PHYS},
        {"NOISE", ICON_NOISE},
        {"GROUND", ICON_SUB},
        {"ATMOS", ICON_NOISE},
        {"FM6", ICON_MOD},                    /* (symbol_modular: six operators patched; a glyph of its own wanted) */
    };
    uint32_t i;
    for (i = 0; i < sizeof M / sizeof M[0]; i++)
        if (str_eq(name, M[i].label))
            return M[i].icon;
    return ICON_GENERIC;
}

/* MOTION: the knob and its trace; recording into it (REC armed on the selected track, playing): its REC form */
static uint32_t motion_icon(void) { return rec_on(TSEL) ? ICON_X_MOTION_REC : ICON_X_MOTION; }

/* the icon beside a page's title in the footer (the pages that have one of their own; else ICON_NONE) */
static uint32_t page_icon(const page_t *pg)
{
    switch (pg->graph) {
    case GR_GLO: return ICON_X_MIXER;         /* MIXER (GLO's first page): vertical faders */
    case GR_PATS: return ICON_X_PATTERN;      /* SAVE > PATTERNS: the pattern loader */
    case GR_EVENTS: return motion_icon();     /* PARAMETER LOCKS */
    default: return ICON_NONE;
    }
}

#else
static uint32_t icon_for_label(const char *l) { (void)l; return ICON_NONE; }
static uint32_t param_icon(const param_desc_t *d, int32_t v) { (void)d; (void)v; return ICON_NONE; }
static uint32_t engine_icon(const char *name) { (void)name; return ICON_NONE; }
static uint32_t mod_src_icon(int32_t s) { (void)s; return ICON_NONE; }
static uint32_t mod_dst_icon(const track_t *t, int32_t d) { (void)t; (void)d; return ICON_NONE; }
static uint32_t motion_icon(void) { return ICON_NONE; }
static uint32_t page_icon(const page_t *pg) { (void)pg; return ICON_NONE; }
#endif
