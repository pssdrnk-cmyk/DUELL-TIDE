/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The panel's pictures of the EQ, the filters, SUB OSC, CYCLE ENV, the compressor and the arp, each from the sound's own formulas. Included by ui_graph.c. */
/* ---------------------------------------------- the pictures of the EQ, the filters, the compressor and the arp ---
 * (a natural picture wherever there is one, in place of the scope). All static (drawn when a value changes; graph_signature), in the UI loop only,
 * from the audio's own formulas (fx.c eq_design, cmp_gr, cmp_mk; voice.c uf_run's weights and dampings; seq.c's note order), at a low resolution:
 * the frequency pictures are 56 points 4 px apart over 20 Hz .. 20 kHz (a log axis, PANEL_W wide). Integer only (the device has no FPU) */
#define GF_N 56u                                     /* the points of a frequency curve, 4 px apart */
#define GF_STEP 74307u                               /* their ratio, 1000^(1/55) in Q16 (20 Hz .. 20 kHz) */
#define GF_F0 (20u << 8)                             /* the first point, 20 Hz in Q8 */
/* 256 x log2 of a power (a 64-bit value >= 1) */
static int32_t gr_lg64(uint64_t a)
{
    int32_t sh = 0;
    while (a >> 32) {
        a >>= 1;
        sh += 256;
    }
    return cmp_lg((uint32_t)a | 1u) + sh;
}
/* a power ratio num / den (as 256 log2 of each) in tenths of a dB */
static int32_t gr_db10(int32_t lgn, int32_t lgd) { return ((lgn - lgd) * 7706) >> 16; }   /* (10 log10 2 / 256 x 10, Q16) */
/* x of a frequency (Hz Q8) on the 20 Hz .. 20 kHz axis (0 .. PANEL_W - 4) */
static int32_t gf_x(uint32_t f_q8)
{
    int32_t x = (cmp_lg(f_q8 | 1u) - cmp_lg(GF_F0)) * (int32_t)(4u * (GF_N - 1u)) / 2551;   /* (256 log2 1000 = 2551) */
    return clamp(x, 0, (int32_t)(4u * (GF_N - 1u)));
}

/* EQ 1/2, 2/2: the curve of the three bands together (fx.c eq_design: the same coefficients the audio runs, a band at 0 dB is flat and left out), +-12 dB over
 * the panel's height, the 0 dB line RAISE; a dot at each band's frequency on the curve (the band of the knob just turned: the accent; a band at 0 dB: DIM).
 * |H|^2 of a biquad at w (phi = sin^2(w / 2), the form that keeps its precision at low frequencies):
 *   ((b0 + b1 + b2)^2 - 4 (b0 b1 + 4 b0 b2 + b1 b2) phi + 16 b0 b2 phi^2) / ((1 + a1 + a2)^2 - 4 (a1 + 4 a2 + a1 a2) phi + 16 a2 phi^2) */
typedef struct { int64_t s, p, q; } gq_t;            /* a quadratic in phi: s (Q28, squared Q56), p, q (Q28) */
static void eq_quad(gq_t *n, gq_t *d, const eqc_t *c)
{
    int64_t b0 = c->b0, b1 = c->b1, b2 = c->b2, a1 = c->a1, a2 = c->a2, one = EQ_ONE;
    n->s = b0 + b1 + b2;
    n->p = (b0 * b1 + 4 * b0 * b2 + b1 * b2) >> 28;
    n->q = (b0 * b2) >> 28;
    d->s = one + a1 + a2;
    d->p = (a1 + 4 * a2 + ((a1 * a2) >> 28));
    d->q = a2;
}
static uint64_t gq_at(const gq_t *g, int64_t ph30)   /* the quadratic at phi (Q30): Q52, >= 1 (phi^2 kept to its bits: a low shelf's terms are tiny there) */
{
    int64_t v = ((g->s * g->s) >> 4) - 4 * g->p * (ph30 >> 6) + 16 * ((((g->q * ph30) >> 30) * ph30) >> 6);
    return v > 0 ? (uint64_t)v : 1u;
}
/* phi = sin^2(pi f / FS) in Q30 for f in Hz Q8 (the sine as fx.c eq_design makes it: Taylor to h^9) */
static int64_t gr_phi30(uint32_t f_q8)
{
    int64_t h = ((int64_t)f_q8 * EQ_HK) >> 10, h2, t;
    if (h > 413000000ll)                             /* (0.49 FS at most: the top of the axis, 20 kHz, is under it) */
        h = 413000000ll;
    h2 = (h * h) >> 28;
    t = EQ_ONE - h2 / 72;
    t = EQ_ONE - (h2 * t >> 28) / 42;
    t = EQ_ONE - (h2 * t >> 28) / 20;
    t = EQ_ONE - (h2 * t >> 28) / 6;
    t = h * t >> 28;                                 /* sin, Q28 */
    return (t * t) >> 26;
}
static int32_t eq_curve_db10(const gq_t *n, const gq_t *d, uint32_t on, uint32_t f_q8)
{
    int64_t ph = gr_phi30(f_q8);
    int32_t db = 0;
    uint32_t k;
    for (k = 0; k < 3u; k++)
        if ((on >> k) & 1u)
            db += gr_db10(gr_lg64(gq_at(&n[k], ph)), gr_lg64(gq_at(&d[k], ph)));
    return db;
}
static void graph_eq(const track_t *t, uint16_t c)
{
    static const uint8_t GK[3] = {P_EQLG, P_EQMG, P_EQHG}, FK[3] = {P_EQLF, P_EQMF, P_EQHF};
    static const int8_t FMAX[3] = {24, 24, 12};
    gq_t n[3], d[3];
    eqc_t cf;
    uint32_t k, i, on = 0, f = GF_F0, hot = 3u;
    int32_t cy = graph_ht / 2, a = 40, px = 0, py = cy;
    const page_t *pg = cur_page();
    if (ui.hot_t)                                    /* the band of the knob just turned: EQ 1/2 K1 K2 LOW, K3 K4 MID; EQ 2/2 K1 MID (Q), K2 K3 HIGH */
        hot = knob_slot(pg, ui.hot_col) > 3u ? 3u : pg->id[0] == P_EQLF ? knob_slot(pg, ui.hot_col) / 2u : knob_slot(pg, ui.hot_col) ? 2u : 1u;   /* (the card's slot) */
    for (k = 0; k < 3u; k++) {
        int32_t g = clamp(t->p[GK[k]], -12, 12);
        if (!g)
            continue;
        eq_design(&cf, k, g, clamp(t->p[FK[k]], -24, FMAX[k]), k == 1u ? clamp(t->p[P_EQMQ], -12, 12) : 0);
        eq_quad(&n[k], &d[k], &cf);
        on |= 1u << k;
    }
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);      /* 0 dB */
    for (i = 0; i < GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
        int32_t x = PANEL_X0 + 4 * (int32_t)i, y = cy - clamp(eq_curve_db10(n, d, on, f), -120, 120) * a / 120;
        if (i)
            cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
    for (k = 0; k < 3u; k++) {                       /* the bands' dots, on the curve at their frequency */
        uint32_t fk = eq_hz_q8(k, clamp(t->p[FK[k]], -24, FMAX[k]));
        int32_t x = PANEL_X0 + gf_x(fk), y = cy - clamp(eq_curve_db10(n, d, on, fk), -120, 120) * a / 120;
        cv_rect(x - 2, y - 2, 5, 5, k == hot ? T_ACCENT : ((on >> k) & 1u) ? c : T_DIM);
    }
}

/* MULTI FILTER and ANALOG's VCF: the response of the state-variable filter (voice.c uf_run; ANALOG's VCF is this filter) at its CUT and RES, from the
 * analog prototype the trapezoidal SVF follows: H(s) = (wl + wb kb s + wh s^2) / (s^2 + k s + 1), s = j f / fc; the MULTI FILTER's MODE as uf_run's weights (LP .. BP .. HP),
 * its band-pass normalised (kb = k), SLOPE 24 dB a second stage of the same MODE with the Butterworth pair's dampings. +18 .. -42 dB over the panel (0 dB RAISE), a tick at the cutoff. The MULTI FILTER at its open end with MODE LP is not run: a flat line */
static int32_t svf_db10(uint32_t f_q8, uint32_t fc, int32_t wl, int32_t wb, int32_t wh, int32_t k, int32_t kb)
{
    uint64_t r = ((uint64_t)f_q8 << 8) / (fc ? fc : 1u), u;   /* f / fc, Q16 */
    int64_t u2, A, B, Dr, Di, W_l = (int64_t)wl << 6, W_b = (int64_t)wb << 6, W_h = (int64_t)wh << 6, K = (int64_t)k << 4, KB = (int64_t)kb << 4;
    u = r <= 65536u ? r : ((uint64_t)1 << 32) / (r ? r : 1u);   /* (above the cutoff: the same in 1 / r, every term divided by r^4) */
    u2 = (int64_t)((u * u) >> 16);
    A = r <= 65536u ? W_l - ((W_h * u2) >> 16) : ((W_l * u2) >> 16) - W_h;
    B = (((W_b * KB) >> 16) * (int64_t)u) >> 16;
    Dr = r <= 65536u ? 65536 - u2 : u2 - 65536;
    Di = (K * (int64_t)u) >> 16;
    return gr_db10(gr_lg64((uint64_t)(A * A + B * B) + 1u), gr_lg64((uint64_t)(Dr * Dr + Di * Di) + 1u));
}
static uint32_t gf_cut_hz(int32_t idx_q8)            /* CUTOFF_HZ between its entries (the filters' index, Q8) */
{
    int32_t i = clamp(idx_q8, 0, 127 << 8) >> 8, fr = idx_q8 & 255;
    return CUTOFF_HZ[i] + (i < 127 ? (uint32_t)(((int32_t)(CUTOFF_HZ[i + 1] - CUTOFF_HZ[i]) * fr) >> 8) : 0u);
}
/* The MULTI FILTER from the knobs, for every picture of it (graph_filt, the live curve of ui_live.c, filter 1 of twin_graph.c): gf_bypass: it is not run. gf_multi: MODE's mix, the two
 * stages' damping k1 and k2 (voice.c uf_run, UF_K / UF_K24A / UF_K24B), and ACID's diode ladder (voice.c uf_pic) applied to the cutoff *fc; 1: two stages (24 dB) */
static int gf_bypass(const track_t *t) { return clamp(t->p[P_FREEA], 0, UF_STEPS) >= UF_STEPS && clamp(t->p[P_FREEC], 0, UF_HP) <= 0; }
static int gf_multi(const track_t *t, int32_t *wl, int32_t *wb, int32_t *wh, int32_t *k1, int32_t *k2, uint32_t *fc)
{
    const int32_t md = clamp(t->p[P_FREEC], 0, UF_HP), res = clamp(t->p[P_FREEB], 0, 127);
    const int s24 = t->p[P_FREED] == 2;
    *wb = md <= 64 ? md << 4 : ((UF_HP - md) * 65) >> 2, *wl = md < 64 ? 1024 - *wb : 0, *wh = md > 64 ? 1024 - *wb : 0;
    *k1 = s24 ? UF_K24A : UF_K(t, res);
    *k2 = UF_K24B(t, res);
    return uf_pic(t, wl, wb, wh, k1, fc) || s24;
}
static void graph_twin(const track_t *t, uint16_t c, uint32_t kind);
static void graph_filt(const track_t *t, uint16_t c)
{
    const page_t *pg = cur_page();
    {   /* the TWIN FILTER's three pages, and MULTI FILTER while filter 2 runs, draw both filters (graph_twin); with filter 2 OFF the MULTI FILTER page is drawn as ever */
        uint32_t id0 = pg->id[0], kind = id0 == P_TWTYPE ? 1u : id0 == XW_BASE + X_KTRK2 ? 2u : id0 == XW_BASE + X_ROUTE ? 3u : (id0 == P_FREEA || id0 == P_KTRK) && twin_on(t) ? 4u : 0u;
        if (kind) {
            graph_twin(t, c, kind);
            return;
        }
    }
    int32_t wl, wb, wh, k1, k2, z = 30, px = 0, py = 0;
    uint32_t fc = gf_cut_hz(40 + 396 * clamp(t->p[P_FREEA], 0, UF_STEPS)), i, f = GF_F0;
    const int flat = gf_bypass(t), s24 = gf_multi(t, &wl, &wb, &wh, &k1, &k2, &fc);
    cv_rect(PANEL_X0, z, PANEL_W, 1, T_RAISE);       /* 0 dB */
    if (!flat)
        cv_rect(PANEL_X0 + gf_x(fc << 8), 4, 1, 92, T_RAISE);   /* the cutoff */
    for (i = 0; i < GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
        int32_t db = 0, x = PANEL_X0 + 4 * (int32_t)i, y;
        if (!flat) {
            db = svf_db10(f, fc, wl, wb, wh, k1, k1);
            if (s24)
                db += svf_db10(f, fc, wl, wb, wh, k2, k2);
        }
        y = z - clamp(db, -420, 180) * 3 / 20;       /* 1.5 px a dB */
        if (i)
            cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
}

/* The TWIN FILTER's pictures: ONE graph for both filters, the same axes as graph_filt. kind 1 TWIN FILTER, 2 TWIN MOD (filter 2's curve bright, filter 1's dim; filter 2 OFF: filter 1 bright
 * alone), 4 MULTI FILTER with filter 2 on (filter 1 bright, filter 2 dim), 3 TWIN CHAIN (the whole chain bright, both single curves dim, no ticks, the flow strip under it). A tick for each cutoff (the numeral 1 or 2
 * beside it while both run), the caption row under the curves. The curves are twin_graph_db's (twin_graph.c, 1/16 dB: DRIVE is in none of them). COMB has no cutoff: no tick 2 */
static void graph_twin(const track_t *t, uint16_t c, uint32_t kind)
{
    const int on = twin_on(t), comb = t->p[P_TWTYPE] == TT_COMB, link = XV(t, X_LINK) != 0;
    const int bright = kind == 3u ? 2 : (kind == 1u || kind == 2u) && on ? 1 : 0;
    int32_t cut1 = clamp(t->p[P_FREEA], 0, UF_STEPS), cut2 = link ? clamp(cut1 * 256 + TW_OFF_Q8(clamp(t->p[P_CUT2], -TW_OFF_MAX, TW_OFF_MAX)), 0, UF_STEPS * 256) : clamp(t->p[P_CUT2], 0, UF_STEPS) * 256;   /* (cut2 in Q8 dial steps) */
    int32_t flat1 = gf_bypass(t), x1 = PANEL_X0 + gf_x(gf_cut_hz(40 + 396 * cut1) << 8), x2 = PANEL_X0 + gf_x(gf_cut_hz(40 + ((396 * cut2) >> 8)) << 8);
    char cap[40];
    uint32_t pass;
    /* the card is 76 px high (rows 0 .. 75), the caption row 64 .. 74 (graph_cap). The curves: the 0 dB line on row 20 and 1 px a dB (-36 dB on row 56) on the single pages; on the chain page
     * (curves, then the flow strip under them) the 0 dB line on row 10 and 1/2 px a dB (the curves fill rows 1 .. 31); the single pages' curves end at -36 dB, row 56 */
    const int32_t zc = kind == 3u ? 10 : 20, zs = kind == 3u ? 1 : 2;
    cv_rect(PANEL_X0, zc, PANEL_W, 1, T_RAISE);      /* 0 dB */
    if (kind != 3u) {                                /* the ticks: the filter being edited stronger */
        if (!flat1)
            cv_rect(x1, 4, 1, 58, bright == 0 ? T_MID : T_RAISE);
        if (on && !comb)
            cv_rect(x2, 4, 1, 58, bright == 1 ? T_MID : T_RAISE);
        if (on && !flat1 && !comb) {                 /* .. and which is which: the name outside, away from the other tick (MULTI left of the left one, TWIN right of the right one; equal: MULTI left, TWIN right; the filters' names, not 1 and 2).
                                                      * Where a word would leave the panel it goes to the other side of its tick */
            const int32_t w1 = text_w(&AF_S, "MULTI"), w2 = text_w(&AF_S, "TWIN");
            int32_t a1 = x2 < x1 ? x1 + 3 : x1 - 2 - w1, a2 = x2 < x1 ? x2 - 2 - w2 : x2 + 3;
            if (a1 < PANEL_X0)
                a1 = x1 + 3;
            else if (a1 + w1 > PANEL_X0 + PANEL_W)
                a1 = x1 - 2 - w1;
            if (a2 < PANEL_X0)
                a2 = x2 + 3;
            else if (a2 + w2 > PANEL_X0 + PANEL_W)
                a2 = x2 - 2 - w2;
            cv_text_on(a1, 2, &AF_S, "MULTI", bright == 0 ? T_TEXT : T_MID, T_BG);
            cv_text_on(a2, a2 < a1 + w1 + 2 && a2 + w2 + 2 > a1 ? 14 : 2, &AF_S, "TWIN", bright == 1 ? T_TEXT : T_MID, T_BG);   /* (the two words would touch: TWIN goes one line down) */
        }
    }
    for (pass = 0; pass < 2u; pass++) {              /* the dim curves first, the bright one over them */
        uint32_t w;
        for (w = 0; w < 3u; w++) {
            int dim = (int)w != bright;
            uint32_t i, f = GF_F0;
            int32_t px = 0, py = 0;
            if ((pass == 0u) != dim)
                continue;
            if (kind != 3u && (w == 2u || (w != (uint32_t)bright && !on)))   /* (the chain page: all three; the others: filters 1 and 2, the one not edited only while filter 2 runs) */
                continue;
            for (i = 0; i < GF_N; i++, f = (uint32_t)(((uint64_t)f * GF_STEP) >> 16)) {
                int32_t db = twin_graph_db(t, (int)w, f >> 8) * 10 / 16, x = PANEL_X0 + 4 * (int32_t)i, y = zc - clamp(db, grid_on && kind != 3u ? -360 : -420, 180) * zs / 20;   /* (on the card the floor is -36 dB, row 56, clear of the caption row) */
                if (i)
                    cv_line_t(px, py, x, y, dim ? T_DIM : c, dim ? 1 : 2);
                px = x;
                py = y;
            }
        }
    }
    cap[0] = 0;
    if (kind == 3u) {                                /* the flow strip: the filters by name. SERIES one line, as chain_f2 runs it: the engine, MULTI, DRIVE (before TWIN's input), TWIN, AMP.
                                                      * PARALLEL two branches: DRIVE acts on the signal that enters both (chain_f2_pre), then MULTI on one line and TWIN on the other, merging into AMP, caption MULTI + TWIN */
        const uint16_t wc = T_MID, ac = T_DIM, lcol = T_MID, dc = t->p[P_DRV2] > 0 ? T_TEXT : T_DIM;   /* (DRIVE dim while it is OFF: not run) */
        int32_t x = grid_on ? UT_GR_NOTE_X : PANEL_X0 + 2;   /* (from the caption's own left edge) */
        if (!XV(t, X_ROUTE)) {
            x = cv_text_on(x, 55, &AF_S, "ENGINE", wc, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, ">", ac, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, "MULTI", T_TEXT, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, ">", ac, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, "DRIVE", dc, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, ">", ac, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, "TWIN", T_TEXT, T_BG) + 2;
            x = cv_text_on(x, 55, &AF_S, ">", ac, T_BG) + 2;
            cv_text_on(x, 55, &AF_S, "AMP", wc, T_BG);
        } else {
            const int32_t y1 = 34, y2 = 52, ym = 43, h = 9;   /* the text tops of the two branches and of the trunk (in the 76 px card, under the curves); h: from a text top to the middle of its capitals */
            int32_t xf, xb, xm;
            x = cv_text_on(x, ym, &AF_S, "ENGINE", wc, T_BG) + 3;
            x = cv_text_on(x, ym, &AF_S, ">", ac, T_BG) + 3;
            x = cv_text_on(x, ym, &AF_S, "DRIVE", dc, T_BG) + 4;
            xf = x + 2;                                   /* the fork */
            cv_rect(x, ym + h, xf - x, 1, lcol);
            cv_rect(xf, y1 + h, 1, y2 - y1 + 1, lcol);
            xb = xf + 8;
            cv_rect(xf, y1 + h, xb - xf, 1, lcol);
            cv_rect(xf, y2 + h, xb - xf, 1, lcol);
            xm = cv_text_on(xb + 2, y1, &AF_S, "MULTI", T_TEXT, T_BG);
            x = cv_text_on(xb + 2, y2, &AF_S, "TWIN", T_TEXT, T_BG);
            xm = (xm > x ? xm : x) + 4;                   /* the merge, right of the longer word */
            cv_rect(xb + 2 + text_w(&AF_S, "MULTI") + 1, y1 + h, xm - (xb + 2 + text_w(&AF_S, "MULTI") + 1), 1, lcol);
            cv_rect(xb + 2 + text_w(&AF_S, "TWIN") + 1, y2 + h, xm - (xb + 2 + text_w(&AF_S, "TWIN") + 1), 1, lcol);
            cv_rect(xm, y1 + h, 1, y2 - y1 + 1, lcol);
            cv_rect(xm, ym + h, 5, 1, lcol);
            x = cv_text_on(xm + 7, ym, &AF_S, ">", ac, T_BG) + 3;
            cv_text_on(x, ym, &AF_S, "AMP", wc, T_BG);
            str_cpy(cap, "MULTI + TWIN", sizeof cap);
        }
    } else if (kind == 4u) {
        if (link && !comb)
            str_cpy(cap, "TWIN FOLLOWS MULTI", sizeof cap);
    } else if (!on) {
        str_cpy(cap, "TWIN FILTER OFF", sizeof cap);
    } else if (kind == 1u) {
        str_cpy(cap, comb ? "SHOWN AT C3" : link ? "TWIN = MULTI + OFFSET" : "TWIN FILTER ON ITS OWN", sizeof cap);
    } else {
        str_cpy(cap, link && !comb ? "ADDED TO WHAT MULTI SENDS" : "TWIN FILTER ONLY", sizeof cap);
    }
    if (cap[0])
        graph_cap(cap, T_MID);
}

/* SUB OSC: the sub's wave small across four cycles of the note, its octave copies when HARM is up. OCTAVE -2, -1, 0 (stored 0..2) makes the sub one cycle, two or four
 * cycles over those four of the note; HARM adds the same wave an octave above the sub (HARM 0 .. 64: up to half the sub's level) and then two octaves above it (64 .. 127, up to half). LEVEL sets the height; at 0 the sub
 * is not run and the picture says so. The sum bright, the copies dim */
static int32_t sub_wave(uint32_t wave, uint32_t ph)    /* one cycle at phase ph (32 bit): -32767 .. +32767; PULSE is a width of 1/4 */
{
    int32_t x = (int32_t)(ph >> 17);                   /* 0 .. 32767 a cycle */
    switch (wave & 3u) {
    case 0:
        return sine_i(ph);
    case 1:
        return clamp(x < 8192 ? 4 * x : x < 24576 ? 65536 - 4 * x : 4 * x - 131072, -32767, 32767);   /* triangle: up through zero to +1 at 1/4, down to -1 at 3/4 (the engine's osc_tri starts where the sine does) */
    case 2:
        return x < 16384 ? 32767 : -32767;
    default:
        return x < 8192 ? 32767 : -32767;
    }
}
static void graph_sub(const track_t *t, uint16_t c)
{
    int32_t cy = graph_ht / 2, lv = clamp(XV(t, X_SUBLVL), 0, 127), oct = clamp(XV(t, X_SUBOCT), 0, 2), amp = 4 + lv * 36 / 127;
    uint32_t wave = (uint32_t)XV(t, X_SUBWAVE), cyc = 1u << (uint32_t)oct, i, k;      /* cycles of the sub over four of the note: 1, 2, 4 */
    int32_t a1 = 0, a2 = 0 /* no harmonic terms */, px[3] = {0, 0, 0}, py[3] = {0, 0, 0};
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (i = 0; i <= 110u; i++) {
        int32_t x = PANEL_X0 + 2 * (int32_t)i, y[3], sum;
        uint32_t ph = (uint32_t)(((uint64_t)i * cyc << 32) / 110u);
        y[0] = lv ? sub_wave(wave, ph) * amp / 32767 : 0;
        y[1] = a1 ? sub_wave(wave, ph * 2u) * a1 / 32767 : 0;
        y[2] = a2 ? sub_wave(wave, ph * 4u) * a2 / 32767 : 0;
        sum = y[0] + y[1] + y[2];
        if (i) {
            if (a1)
                cv_line_t(px[1], py[1], x, cy - y[1], T_DIM, 1);
            if (a2)
                cv_line_t(px[2], py[2], x, cy - y[2], T_DIM, 1);
            cv_line_t(px[0], py[0], x, cy - clamp(sum, -46, 46), lv ? c : T_DIM, 2);
        }
        for (k = 0; k < 3u; k++) {
            px[k] = x;
            py[k] = cy - (k == 0u ? clamp(sum, -46, 46) : y[k]);
        }
    }
    if (!lv)
        graph_cap("OFF AT LEVEL 0", T_MID);              /* (I13: plain words) */
}

/* CYCLE ENV 1/2 and 2/2: the cycle's shape as cycle.c makes it (y = x + c (x^2 - x), c = CURVE / 64, on the rise; the fall is 1 - that of the progress), RISE and FALL in the
 * proportion of their times (ENV_LIN's steps; with SYNC the note values' share of a bar), three rise-fall shapes for LOOP, one then rest for ONCE. 2/2 draws the one cycle large, rise and fall the same width, with the straight line behind it
 * (CURVE 0) so the bend shows. The times themselves are on the cards: the picture is the shape, not a time scale */
#define CY_TOP 6                                    /* (the base leaves the 7 px playhead dot clear of the PREVIEW caption, graph_cap) */
#define CY_BASE 56
static void graph_cycle(const track_t *t, uint16_t c)
{
    const int big = cur_page()->id[0] == XW_BASE + X_CYCURVE;
    int32_t top = CY_TOP, base = CY_BASE, cv = clamp(XV(t, X_CYCURVE), -64, 63) * 512, w = PANEL_W - 4, n = big || XV(t, X_CYMODE) ? 1 : 3, x0 = PANEL_X0 + 2, px = 0, py = 0, cw, rw, fw, i;
    uint32_t pass;
    uint64_t dr, df;
    uint32_t r = (uint32_t)XV(t, X_CYRISE) & 127u, f = (uint32_t)XV(t, X_CYFALL) & 127u;
    if (XV(t, X_CYSYNC)) {                            /* note values: ESYNC_UNITS (1/384 of a bar), 0 the shortest step */
        dr = (uint64_t)ESYNC_UNITS[esync_idx((int32_t)r)] + 2u;
        df = (uint64_t)ESYNC_UNITS[esync_idx((int32_t)f)] + 2u;
    } else {                                          /* the table's step a block (Q24): the time is 1 / step */
        dr = (uint64_t)((1ull << 40) / (ENV_LIN[r] ? ENV_LIN[r] : 1u));
        df = (uint64_t)((1ull << 40) / (ENV_LIN[f] ? ENV_LIN[f] : 1u));
    }
    cw = XV(t, X_CYMODE) && !big ? w * 2 / 3 : w / n;  /* ONCE: the one shape in two thirds, then rest */
    rw = big ? cw / 2 : (int32_t)((uint64_t)cw * dr / (dr + df));   /* (2/2: both segments the same width, so the bend of each shows; 1/2: the proportion of the times) */
    rw = clamp(rw, 3, cw - 3);
    fw = cw - rw;
    cv_rect(PANEL_X0, base, PANEL_W, 1, T_RAISE);
    for (pass = 0; pass < (big && cv ? 2u : 1u); pass++) {   /* 2/2: the straight line first, dim */
        int32_t cc = pass == 0u && big && cv ? 0 : cv, k;
        for (k = 0; k < (n); k++) {
            int32_t xs = x0 + k * cw;
            for (i = 0; i <= cw; i++) {
                int32_t y01, x, y;
                if (i <= rw) {
                    int32_t u = i * 32768 / rw;
                    y01 = u + ((cc * ((u * u >> 15) - u)) >> 15);
                } else {
                    int32_t u = (i - rw) * 32768 / fw;
                    y01 = 32768 - (u + ((cc * ((u * u >> 15) - u)) >> 15));
                }
                x = xs + i;
                y = base - clamp(y01, 0, 32768) * (base - top) / 32768;
                if (i || k)
                    cv_line_t(px, py, x, y, pass == 0u && big && cv ? T_DIM : c, pass == 0u && big && cv ? 1 : 2);
                px = x;
                py = y;
            }
        }
        if (XV(t, X_CYMODE) && !big)                  /* ONCE: it rests at 0 */
            cv_line_t(px, py, PANEL_X0 + PANEL_W - 2, base, c, 2);
    }
}

/* "NOT IN DUEL MODE" (PAGES_V2_glo-a.png): the heading Bold 23, two lines under it; the first gap is the widest, the text sits as low as the panel allows */
static void duel_note(void)
{
    int32_t o = cv_oy;
    cv_oy = 0;
    cv_text_on(12, 12, &AF_L, "NOT IN DUEL MODE", T_TEXT, T_BG);
    cv_text_on(12, 42, &AF_M, "Part 1 left, part 2 right", T_MID, T_BG);
    cv_text_on(12, 58, &AF_M, "No stereo mix to process", T_MID, T_BG);
    cv_oy = o;
}
/* COMPRESSOR (fx.c comp_stage): the transfer curve, input -48 .. 0 dB across, output up on the same scale, with the soft knee and the automatic makeup (cmp_gr, cmp_mk: the
 * stage's own gain computer); the 1:1 line RAISE. RATIO OFF: the 1:1 line alone, DIM. At the right a bar of the gain reduction now (0 .. 12 dB down, live: comp_meter,
 * its own strip, redrawn only when it moved). In DUEL the stage does not run: the note says why */
#define CMP_GX1 196                                  /* the curve's box: x PANEL_X0 .. CMP_GX1, y 6 .. 106 */
#define CMP_GY0 6
#define CMP_GH 100
#define CMPM_X 210                                   /* the bar: x 210 .. 222 */
#define CMPM_W 12
static uint32_t cmpm_sig;
static int32_t comp_y(int32_t q8)                    /* a level (Q8 octaves, 4096 = 0 dB) -> y on the -48 .. 0 dB scale */
{
    return CMP_GY0 + clamp((4096 - q8) * CMP_GH / (48 * 10886 / 256), 0, CMP_GH);
}
static void graph_comp(uint16_t c)
{
    uint32_t r = (uint32_t)clamp(song.cp[1], 0, 8), i;
    int32_t thr = cmp_thr_q8((uint32_t)clamp(song.cp[0], 0, 40)), sl = (int32_t)CMP_SLOPE[r], mk = cmp_mk(thr, sl), w = CMP_GX1 - PANEL_X0, x, px = 0, py = 0;
    if (duell_mode == DM_SPLIT) {
        duel_note();
        return;
    }
    cv_line(PANEL_X0, CMP_GY0 + CMP_GH, CMP_GX1, CMP_GY0, r ? T_RAISE : T_DIM);   /* 1:1 */
    if (!r)
        return;
    for (i = 0; i <= 46u; i++) {
        int32_t in = 4096 - (46 - (int32_t)i) * (48 * 10886 / 256) / 46, y;
        x = PANEL_X0 + (int32_t)i * w / 46;
        y = comp_y(in - cmp_gr(in - thr, sl) + mk);
        if (i)
            cv_line_t(px, py, x, y, c, 2);
        px = x;
        py = y;
    }
    cv_rect(PANEL_X0 + (int32_t)((thr - (4096 - 48 * 10886 / 256)) * w / (48 * 10886 / 256)), comp_y(thr - cmp_gr(0, sl) + mk) - 2, 1, 5, T_MID);   /* THRESH's place on the curve */
}
static void comp_meter(void)
{
    int32_t gr = 0, px;
    uint32_t sig;
    if (duell_mode == DM_SPLIT || !song.cp[1])
        return;
    if (cmp.a > 0) {                                 /* (the stage runs: what its gain computer takes now, the detector's level as comp_stage reads it, PERFORM idle) */
        gr = cmp_gr((cmp.pk >> 12) - cmp.thr, cmp.slope) * (cmp.a >> 7) >> 8;
    }
    px = clamp(gr * 64 / 511, 0, 64);                /* 0 .. 12 dB (511 Q8 octaves) over 64 px */
    sig = (uint32_t)px * 31u + ux.gen * 4099u + (uint32_t)T_BG * 131u + 1u;
    if (!ui.force && sig == cmpm_sig)
        return;
    cmpm_sig = sig;
    cv_begin(CMPM_W, 66, T_BG);
    CV_HL(0, 0, CMPM_W, 66);                         /* (a meter: its track and the reduction) */
    cv_rect(0, 0, CMPM_W, 66, T_RAISE);
    if (px > 0)
        cv_rect(0, 1, CMPM_W, px, T_ACCENT);         /* from the top down: the reduction */
    cv_blit(CMPM_X, Y_GRAPH + CMP_GY0);
}

/* ARP 1/3, 2/3: the MODE's pattern, 16 steps as dots in a small piano roll: the keys held (else a C major chord, C E G from C4; "EXAMPLE: C E G" is said on the knob-1 line, ui_draw.c
 * k1_after_of) over OCT octaves in the MODE's order (seq.c arp_list, arp_index: the same list and order; RANDOM and WALK as an example, a fixed seed), CHORD every step all the notes an octave
 * up a step; GATE the dots' length, SWING the off-steps later, CHANCE under 100 % the dots DIM. OFF and SEQ: the calm flat baseline (draw_graph's area; no pattern of their own).
 * TEMPLATE 9 (NEW_LAYOUT_SHEET_V2.png, ARP 2/3): drawn in SCREEN rows into the big area, the dots between rows ARP_TOP and ARP_BOT (the picture's dots, rows 68 .. 127) */
#define ARP_TOP (UT_A_GR_Y + 10)                     /* rows 58 .. 136: the picture's rows 8 .. 86, 50 rows down */
#define ARP_BOT (UT_A_GR_Y + 88)
static int arp_drawn(const track_t *t) { uint32_t m = (uint32_t)t->p[P_AMODE]; return m != AM_OFF && m != AM_SEQ && m < 16u; }
static uint32_t arp_view_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t i, n, o, len = 0;
    if (t->nheld)
        return arp_list(t, list, cnt);
    n = 3u;
    for (o = 0; o < (uint32_t)clamp(t->p[P_AOCT], 1, 4); o++)
        for (i = 0; i < n; i++)
            list[len++] = 60u + (uint32_t)(i == 0u ? 0 : i == 1u ? 4 : 7) + 12u * o;
    *cnt = n;
    if (t->p[P_AMODE] == AM_REPEAT)
        list[0] = 67u, len = 1u;
    return len;
}
static uint32_t arp_view_sig(const track_t *t)
{
    uint32_t h = t->nheld * 977u, i;
    for (i = 0; i < t->nheld && i < 16u; i++)
        h = (h ^ t->held[i]) * 16777619u;
    return h;
}
static uint32_t arp_view_n;
static uint32_t arp_view_rnd(void)                   /* RANDOM and WALK in the picture: a fixed sequence (graph_arp restarts it, so the picture is the same every time it is drawn) */
{
    return (++arp_view_n * 2654435761u) >> 12;
}
static void graph_arp(const track_t *t, uint16_t c)
{
    uint32_t list[66], cnt = 0, len = arp_view_list(t, list, &cnt), m = (uint32_t)t->p[P_AMODE], i, j, walk = 0, lo = 127, hi = 0;
    int32_t gw = 2 + clamp(t->p[P_AGATE], 1, 127) * 8 / 127, sw = clamp(t->p[P_ASWING] - 50, 0, 25) * 6 / 25, rows, rh;   /* (SWING 50 .. 75 %, 50 = straight: no shift; 75: the full 6 px) */
    uint16_t dc = t->p[P_APROB] < 127 ? T_MID : c;
    uint8_t nt[16][4], nn[16];
    if (!len)
        return;
    arp_view_n = 0;
    if (m == AM_UP8 && len < 64u)                    /* UP+8: the first note again over the top (arp_pick) */
        list[len++] = (uint32_t)clamp((int32_t)list[0] + 12 * t->p[P_AOCT], 0, 127);
    for (i = 0; i < 16u; i++) {
        nn[i] = 0;
        if (m == AM_CHORD) {                         /* CHORD: the first 4 notes, an octave up each step through OCT */
            uint32_t o = (i + 1u) % (uint32_t)clamp(t->p[P_AOCT], 1, 4);
            for (j = 0; j < cnt && j < 4u; j++)
                nt[i][nn[i]++] = (uint8_t)clamp((int32_t)list[j] + 12 * (int32_t)o, 0, 127);
        } else {
            nt[i][nn[i]++] = (uint8_t)list[arp_index(m, i, len, &walk, arp_view_rnd) % len];
        }
        for (j = 0; j < nn[i]; j++) {
            lo = nt[i][j] < lo ? nt[i][j] : lo;
            hi = nt[i][j] > hi ? nt[i][j] : hi;
        }
    }
    rows = (int32_t)(hi - lo) + 1;
    rh = rows <= 1 ? 4 : clamp(72 / rows, 2, 8);
    for (i = 0; i < 16u; i++) {                      /* (the step's place, a RAISE mark under each step, is not in the picture: removed) */
        int32_t x = bar_x(i) + ((i & 1u) ? sw : 0);
        for (j = 0; j < nn[i]; j++) {
            int32_t y = ARP_BOT - ((int32_t)nt[i][j] - (int32_t)lo) * rh - (rows <= 1 ? 36 : (ARP_BOT - ARP_TOP - rows * rh) / 2);
            cv_rrect(x, y - 2, gw, rh < 4 ? 3 : rh - 1, 1, dc, T_BG);
        }
    }
}
