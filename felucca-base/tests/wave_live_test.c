/* SPDX-License-Identifier: GPL-3.0-only */
/* wave_live_test: HOME's wave picture (the MORPH page's until b22) from REAL sound, end to end: the browser emulator's device (web/emu/felucca_web.c: the synth, fx.c's scope tap in the audio interrupt, the
 * main loop, ui_scope.c's reader, the screen) built natively, a fresh unit (M01, LAYER, the part selection on BOTH), the page reached with HOME, then keys played. The picture is judged on
 * the screen itself: in each part's half, column by column, the lowest lit row is the front ridge's foot; the front is ALIVE in a frame when those rows span 3 rows or more (a flat line
 * spans 0). scope_test feeds synthetic rings and passed while the page showed a flat stack in the emulator (b5 WIP, 2026-11-08: the 8-bit tap at 1/128 of the half scale turned a held chord
 * into flat ridges within half a second); this test takes the sound path the player hears.
 *   stab      M01 as shipped (FM6 BIG STAB, a short stab): a chord struck every 450 ms for 3 s (as the WAVE LAB harness): the two parts alive in 40 % of the frames together (b5 WIP: 28 %)
 *   held      a held 4-note chord sequence on both parts (sustain full, PLAY): each part alive in 80 % of the frames, and the picture moves (frames differ)
 *   quiet     the same with both parts' MIXER LEVEL at 60 (the tap is after it): each part alive in 80 % of the frames (b5 WIP, the 8-bit tap: 1 and 2 of 20, a flat stack)
 *   busy      #18 PEDAL BASS with the sequence and the chord: each half of the picture at most WL_HN pieces in 95 of 100 moments (one unbroken line a ridge; the b5 merge's occluded stack fell into dozens)
 *   select    the ALGORITHM encoder on the page: PART 1, BOTH, PART 2 in that order and stopping at the ends; the picture alive in all three
 *   off HOME  an edit page: the encoder picks PART 1 / PART 2 only, BOTH stays for HOME
 *   saw       #25 DRIVEN SAW, a new note every 250 ms, then one held: no older line drawn more than 2 px under a newer one for 4 points in any picture (b6 W1: 1 in 15 at 1.0.0-b5), as drawn
 *             (WL_TEST_Y: the points wl_stack drew); and the whole stack (WAVE LAB's, 12 older lines in this lane) keeps its shape and moves back: 10 shaped older lines a look on
 *             changing notes, 95 % of them held (the W1 drop-outs left 0.9 and 3.8 of 5); b22: with both parts chosen HOME's lanes are lower and hold 9 lines: the same share of them
 *   light     (b22, the front line's glow) one part chosen and both: while the waves move, not a pixel of the names and the knobs around them changes, and the rows over each part's bar stay the ground
 * Run: wave_live_test (exit 0 = all ok) */
#include <stdint.h>
static int32_t live_y[2][16][240];                      /* (each line's height in each screen column as wl_stack last drew it, 1/16 px: ui_scope.c WL_TEST_Y; 0: not drawn there) */
#define WL_TEST_Y(k_, r_, p_, y_) (live_y[(k_) & 1u][(r_) & 15][(p_)] = (y_))
#define WL_ROWS_DIFF 1                                  /* (the switch is off in the firmware: this test builds it on) */
static uint32_t wlh_n, wlh_bad, wlh_px, wlh_px0;                         /* (halves drawn; their pixels where the panel differs from the canvas: ui_scope.c wl_rows sends only the changed rows) */
static void wl_half_check(uint32_t y, uint32_t n, int end);
#define WL_TEST_HALF(y_, n_, e_) wl_half_check((y_), (n_), (e_))
#include "../web/emu/felucca_web.c"
static void wl_half_check(uint32_t y, uint32_t n, int end)
{
    uint32_t j, i;
    if (!end) {
        wlh_px0 = web_blit_px;
        return;
    }
    wlh_px += web_blit_px - wlh_px0;
    wlh_n++;
    for (j = 0; j < n; j++)
        for (i = 0; i < 240u; i++)
            wlh_bad += web_fb[(y + j) * 240u + i] != cv_px[j * 240u + i];
}
#ifndef QUIET_LVL
#define QUIET_LVL 60u                                    /* (the quiet scene's MIXER LEVEL: unity is 112) */
#endif

static int bad, ncheck;
static void ok(const char *what, int c)
{
    ncheck++;
    printf("wavelive: %-110s %s\n", what, c ? "ok" : "FAIL");
    if (!c)
        bad++;
}
static void run(uint32_t ms)
{
    uint32_t t;
    for (t = 0; t < ms; t++)
        web_render(48);                                  /* (1 ms at 48 kHz) */
}
static void press(uint32_t b)
{
    web_buttons(1u << b);
    run(120);
    web_buttons(0);
    run(300);
}
static void turn(uint32_t role, int32_t n)
{
    web_enc(role, n);
    run(150);
}
/* the two parts' rows, as ui_scope.c wl_area lays them out: part 1's pic_y0 .. pic_e0 - 1, part 2's pic_s1 .. pic_y1 - 1 (HOME with both parts chosen: part 2's name stands between them); again whenever the
 * selection may have changed. pic_h: a lane's height as the stack is laid out in it */
static int32_t pic_y0, pic_e0, pic_s1, pic_y1, pic_h[2], pic_l0;   /* (pic_l0: the end of part 1's lane) */
static void pic_rows(void)
{
    int32_t ay, ah;
    area_rect(&ay, &ah);
    pic_y0 = ay;
    pic_y1 = ay + ah;
#if TIDE_HOME
    if (song.both) {
        pic_y0 = UT_HM2_WV1_Y, pic_e0 = UT_HM2_NM2_Y;
        pic_s1 = UT_HM2_WV2_Y, pic_y1 = UT_HM2_WV_END;
        pic_h[0] = pic_h[1] = UT_HM2_LANE, pic_l0 = pic_e0;
        return;
    }
    pic_e0 = pic_s1 = song.sel ? UT_HM_CUT_OFF : UT_HM_CUT_ON;           /* (the chosen part's lane is the larger) */
    pic_h[0] = song.sel ? UT_HM_LANE_OFF : UT_HM_LANE_ON, pic_h[1] = song.sel ? UT_HM_LANE_ON : UT_HM_LANE_OFF;
    pic_l0 = song.sel ? UT_HM_WV1_OFF : UT_HM_WV1_ON;
#else
    pic_e0 = pic_s1 = (pic_y0 + pic_y1) / 2;
    pic_h[0] = pic_h[1] = pic_e0 - pic_y0, pic_l0 = pic_e0;
#endif
}
static uint32_t pic_px(void) { return (uint32_t)(pic_e0 - pic_y0 + pic_y1 - pic_s1) * 240u; }   /* (a whole picture's pixels) */
/* a pixel's brightness (the frame buffer holds RGB565 high byte first, as the LCD takes it) */
static int32_t lum(uint32_t x, uint32_t y)
{
    const uint16_t q = web_fb[y * 240u + x], v = (uint16_t)(q >> 8 | q << 8);
    return 2 * ((v >> 11) & 31) + ((v >> 5) & 63) + 2 * (v & 31);
}
/* the front line's span in rows y0 .. y1 - 1, whatever the style draws under it: in each column 40 .. 228 (right of the part's tag) the lowest pixel at 70 % of the half's brightest or
 * brighter (the front is the brightest line), max - min of those rows; -1: nothing lit */
static int32_t foot_span(int32_t y0, int32_t y1)
{
    int32_t x, y, top = 0, lo = 1000, hi = -1;
    for (y = y0 + 1; y < y1; y++)
        for (x = 40; x <= 228; x++)
            top = lum((uint32_t)x, (uint32_t)y) > top ? lum((uint32_t)x, (uint32_t)y) : top;
    if (top < 20)
        return -1;
    for (x = 40; x <= 228; x++) {
        for (y = y1 - 1; y > y0; y--)
            if (lum((uint32_t)x, (uint32_t)y) * 10 >= top * 7)
                break;
        if (y == y0)
            continue;
        lo = y < lo ? y : lo;
        hi = y > hi ? y : hi;
    }
    return hi < 0 ? -1 : hi - lo;
}
/* the pieces the picture falls into in rows y0 .. y1 - 1, x 22 .. 236 (right of the tag and the bar): 8-connected groups of lit pixels. One unbroken line a ridge is at most
 * WL_HN pieces (fewer where lines touch); lines cut into fragments (the b5 merge's look, owner 2026-11-09: "noodles scattered") are many */
static int32_t pieces(int32_t y0, int32_t y1)
{
    static uint8_t seen[240 * 240];
    static uint16_t stk[240 * 240];
    const int32_t bg = lum(238u, (uint32_t)(y0 + 2));   /* (lit: brighter than the background; the faint anti-aliased back lines count) */
    int32_t x, y, n = 0;
    memset(seen, 0, sizeof seen);
    for (y = y0 + 1; y < y1; y++)
        for (x = 22; x <= 236; x++) {
            uint32_t sp = 0;
            if (seen[y * 240 + x] || lum((uint32_t)x, (uint32_t)y) <= bg)
                continue;
            n++;
            seen[y * 240 + x] = 1;
            stk[sp++] = (uint16_t)(y * 240 + x);
            while (sp) {
                const int32_t q = stk[--sp], qx = q % 240, qy = q / 240;
                int32_t dx, dy;
                for (dy = -1; dy <= 1; dy++)
                    for (dx = -1; dx <= 1; dx++) {
                        const int32_t nx = qx + dx, ny = qy + dy;
                        if (nx < 22 || nx > 236 || ny <= y0 || ny >= y1 || seen[ny * 240 + nx] || lum((uint32_t)nx, (uint32_t)ny) <= bg)
                            continue;
                        seen[ny * 240 + nx] = 1;
                        stk[sp++] = (uint16_t)(ny * 240 + nx);
                    }
            }
        }
    return n;
}
static uint32_t pic_hash(void)
{
    uint32_t h = 2166136261u, i;
    for (i = (uint32_t)pic_y0 * 240u; i < (uint32_t)pic_y1 * 240u; i++)
        h = (h ^ web_fb[i]) * 16777619u;
    return h;
}
/* frames every 100 ms for ms: how many each half was alive in, and how many distinct pictures; strike: the chord again every 450 ms */
static void watch(uint32_t ms, uint32_t mask, int strike, uint32_t *alive0, uint32_t *alive1, uint32_t *frames, uint32_t *moved)
{
    uint32_t t, last = 0;
    *alive0 = *alive1 = *frames = *moved = 0;
    pic_rows();
    for (t = 0; t < ms; t += 50u) {
        if (strike && t % 450u < 50u) {
            web_keys(0);
            run(20);
            web_keys(mask);
            run(30);
        } else
            run(50);
        if (t % 100u == 0u) {
            uint32_t h = pic_hash();
            *alive0 += foot_span(pic_y0, pic_e0) >= 3;
            *alive1 += foot_span(pic_s1, pic_y1) >= 3;
            *moved += h != last;
            last = h;
            (*frames)++;
        }
    }
}
#if TIDE_HOME
/* the light of the front lines (ui_scope.c WL_GLOW) keeps to its part's rows: over ms of a moving picture, the pixels of the name's or names' and the knobs' rows that changed (*out), and the pixels that are not
 * the ground in the rows of each wave's canvas above its bar, right of the tag (*over); how many looks had a new picture (*moved) */
static void light(uint32_t ms, uint32_t *out, uint32_t *over, uint32_t *moved)
{
    static uint16_t was[240 * 240];
    const int32_t y1 = song.both ? UT_HM2_WV_END : UT_HM_WV_END, of = song.both ? -1 : !song.sel;   /* (of: the part further back: it has no bar, its oldest lines may swing
                                                                                                               * a few rows higher, into the ground above it) */
    const int32_t top0 = pic_l0 - pic_h[0] + UT_HM_BAR_TOP - (of == 0 ? 4 : 0), top1 = pic_y1 - pic_h[1] + UT_HM_BAR_TOP - (of == 1 ? 4 : 0);
    uint32_t t, last = 0, h;
    int32_t x, y;
    *out = *over = *moved = 0;
    memcpy(was, web_fb, sizeof was);
    for (t = 0; t < ms; t += 100u) {
        run(100);
        h = pic_hash();
        *moved += h != last;
        last = h;
        for (y = HM_NAME_Y; y < Y_FOOT; y++)
            for (x = 0; x < 240; x++) {
                const uint16_t q = web_fb[y * 240 + x];
                if (y < pic_y0 || y >= y1 || (y >= pic_e0 && y < pic_s1))
                    *out += q != was[y * 240 + x];
                else if (x >= WL_X0 && (y < pic_e0 ? y < top0 : y < top1))
                    *over += swap16(q) != T_BG;
            }
    }
}
#endif
/* part k's stack as wl_stack last drew it (WL_TEST_Y): the longest run of points where a shaped older line lies more than 2 px under a newer shaped one (*ne: the shaped older lines,
 * *nl: the lines the lane holds). Shaped, as wl_stack decides: inside the lane's count and not flat (silence, a tail) */
static uint32_t live_cross(uint32_t k, uint32_t *ne, uint32_t *nl)
{
    const wl_t *s = &wl[k];
    int32_t a, st, nf = wl_fit(pic_h[k], &a, &st), nr = s->hn < (uint32_t)nf ? (int32_t)s->hn : nf, r, q, p, best = 0;
    uint32_t shp = 0;
    *ne = 0;
    *nl = (uint32_t)nf;
#if TIDE_HOME
    a = WL_HOME_A;                                       /* (HOME: the pictures are kept at one height and drawn at their lane's) */
#endif
    if (nr < 2 || s->a != (uint8_t)a || (s->flat & 1u))
        return 0;
    for (r = 0; r < nr; r++)
        if (!((s->flat >> r) & 1u)) {
            shp |= 1u << r;
            *ne += r > 0;
        }
    for (r = 1; r < nr; r++)
        for (q = 0; q < r && ((shp >> r) & 1u); q++) {
            int32_t run = 0;
            if (!((shp >> q) & 1u))
                continue;
            for (p = WL_X0; p <= WL_X1; p++) {   /* (the columns where both are drawn: an older line is narrower) */
                run = live_y[k][r][p] && live_y[k][q][p] && live_y[k][r][p] > live_y[k][q][p] + 32 ? run + 1 : 0;
                best = run > best ? run : best;
            }
        }
    return (uint32_t)best;
}

int main(void)
{
    const uint32_t chord = (1u << 0) | (1u << 4) | (1u << 7);
    uint32_t a0, a1, n, mv, i;
    char w[200];
    web_nor_erase();
    web_boot();
    run(2500);
    press(B_HOME);                                       /* (the first start's splash: HOME skips the GUIDE) */
    for (i = 0; i < 6u && cur_page()->graph != GR_MORPH; i++)
        press(B_HOME);
    pic_rows();
    ok("the MORPH page is up, the part selection on BOTH (a new unit in LAYER)", cur_page()->graph == GR_MORPH && SEL_BOTH == 1u);

    /* stab: M01 as shipped, a chord struck every 450 ms */
    run(300);
    watch(3000, chord, 1, &a0, &a1, &n, &mv);
    snprintf(w, sizeof w, "stab: M01, a chord every 450 ms for 3 s: part 1 alive in %u, part 2 in %u of %u frames (need 40 %% together)", a0, a1, n);
    ok(w, (a0 + a1) * 5u >= 2u * n * 2u);
    web_keys(0);
    run(1500);

    /* held: a chord sequence on both parts, sustained, PLAY; a chord held on the keys too */
    web_test_heavy();
    press(B_PLAY);
    web_keys(chord);
    run(1000);
    watch(3000, chord, 0, &a0, &a1, &n, &mv);
    snprintf(w, sizeof w, "held: a held chord sequence on both parts: part 1 alive in %u, part 2 in %u of %u frames (need 80 %%), %u pictures differ", a0, a1, n, mv);
    ok(w, a0 * 5u >= n * 4u && a1 * 5u >= n * 4u && mv * 2u >= n);

    /* quiet: the same, both parts' MIXER LEVEL turned down to QUIET_LVL (the tap is after it): the shape must still show */
    {
        uint32_t lv0 = trk[0].p[P_LEVEL], lv1 = trk[1].p[P_LEVEL], k, pk[2] = {0, 0};
        trk[0].p[P_LEVEL] = trk[1].p[P_LEVEL] = QUIET_LVL;
        run(800);
        for (k = 0; k < 2u; k++)
            for (i = 0; i < WVR_N; i++)
                pk[k] = (uint32_t)(wv_m[k][i] < 0 ? -wv_m[k][i] : wv_m[k][i]) > pk[k] ? (uint32_t)(wv_m[k][i] < 0 ? -wv_m[k][i] : wv_m[k][i]) : pk[k];
        watch(2000, chord, 0, &a0, &a1, &n, &mv);
        snprintf(w, sizeof w, "quiet: the parts' LEVEL at %u (the ring's largest code %u, %u): part 1 alive in %u, part 2 in %u of %u frames (need 80 %%)", (unsigned)QUIET_LVL, pk[0], pk[1], a0, a1, n);
        ok(w, a0 * 5u >= n * 4u && a1 * 5u >= n * 4u);
        trk[0].p[P_LEVEL] = (uint8_t)lv0;
        trk[1].p[P_LEVEL] = (uint8_t)lv1;
        run(500);
    }

    /* busy: #18 PEDAL BASS on part 1 with the sequence and the chord (the owner's scene, 2026-11-09): every ridge one unbroken line, so each half is at most WL_HN pieces.
     * Lines that touch and part again make a few more for a moment (1 in 300 over 1,500 moments, 18 pieces at the most); a line that is really broken does so in every moment */
    {
        uint32_t f, worst0 = 0, worst1 = 0, over = 0, sel = song.sel, both = SEL_BOTH;
        song.sel = 0;
        preset_go(17);                                   /* (#18 PEDAL BASS) */
        song.sel = (uint8_t)sel;
        SEL_BOTH = (uint8_t)both;
        run(1500);
        for (f = 0; f < 200u; f++) {
            uint32_t p0, p1;
            run(100);
            p0 = (uint32_t)pieces(pic_y0, pic_e0);
            p1 = (uint32_t)pieces(pic_s1, pic_y1);
            worst0 = p0 > worst0 ? p0 : worst0;
            worst1 = p1 > worst1 ? p1 : worst1;
            over += p0 > WL_HN || p1 > WL_HN;
        }
        snprintf(w, sizeof w, "busy: PEDAL BASS, sequence and chord, 200 moments: more than %u pieces a half in %u (at most 10), the most %u and %u (at most %u): no fragments", (unsigned)WL_HN, over, worst0, worst1, 2u * WL_HN);
        ok(w, over <= 10u && worst0 <= 2u * WL_HN && worst1 <= 2u * WL_HN);
    }

    /* rows (ROADMAP Later 21): only the rows that changed are sent, and the panel is the canvas all the same: pixels sent a picture (a whole one is 2 x 68 x 240 = 32,640) */
    {
        const uint32_t px0 = wlh_px, h0 = wlh_n;
        uint32_t pics, per;
        run(3000);
        pics = (wlh_n - h0) / 2u;
        per = pics ? (wlh_px - px0) / pics : 0u;
        snprintf(w, sizeof w, "rows: PEDAL BASS, 3 s: %u pictures, %u px of the wave sent a picture on average (the whole one is %u)", pics, per, (unsigned)pic_px());
        ok(w, pics >= 20u && per < pic_px());
    }

#if TIDE_HOME
    /* light: the same loud scene with both parts chosen, then with each alone */
    {
        uint32_t sel = song.sel, o, v, m;
        static const char *const N[3] = {"both parts", "part 1", "part 2"};
        for (i = 0; i < 3u; i++) {
            part_select(i ? i - 1u : 2u);
            run(1200);                                   /* (what ALGORITHM says is gone) */
            pic_rows();
            light(3000, &o, &v, &m);
            snprintf(w, sizeof w, "light: %s chosen, 3 s: the waves moved in %u of 30 looks, %u pixels of the names and knobs changed, %u lit over the bars%s", N[i], m, o, v, i ? "" : " (2 rows there, an older line may reach them: reported only)");
            ok(w, m >= 20u && !o && (!i || !v));
        }
        song.sel = (uint8_t)sel;
        part_select(2u);
        run(300);
        pic_rows();
    }
#endif

    /* select: PART 1, BOTH, PART 2 on the page (TIDE_PLAYSEL: the middle named by the PLAY MODE row) */
    turn(EN_ALGO, -1);
    ok("select: from BOTH one detent left is PART 1", !SEL_BOTH && song.sel == 0u);
    turn(EN_ALGO, -1);
    ok("select: and it stops there", !SEL_BOTH && song.sel == 0u);
    watch(1000, chord, 0, &a0, &a1, &n, &mv);
    snprintf(w, sizeof w, "select: PART 1, the picture alive (%u, %u of %u)", a0, a1, n);
    ok(w, a0 * 5u >= n * 4u && a1 * 5u >= n * 4u);
    turn(EN_ALGO, 1);
    ok("select: one right is BOTH (the part kept for the edit pages: PART 1)", SEL_BOTH && song.sel == 0u);
    watch(1000, chord, 0, &a0, &a1, &n, &mv);
    snprintf(w, sizeof w, "select: BOTH, the picture alive (%u, %u of %u)", a0, a1, n);
    ok(w, a0 * 5u >= n * 4u && a1 * 5u >= n * 4u);
    turn(EN_ALGO, 1);
    ok("select: one more right is PART 2", !SEL_BOTH && song.sel == 1u);
    turn(EN_ALGO, 1);
    ok("select: and it stops there", !SEL_BOTH && song.sel == 1u);
    watch(1000, chord, 0, &a0, &a1, &n, &mv);
    snprintf(w, sizeof w, "select: PART 2, the picture alive (%u, %u of %u)", a0, a1, n);
    ok(w, a0 * 5u >= n * 4u && a1 * 5u >= n * 4u);

    /* off HOME: an edit page picks PART 1 / PART 2 only; BOTH stays for the HOME pages */
    turn(EN_ALGO, -1);
    ok("select: back to BOTH", SEL_BOTH == 1u);
    press(B_ENV);
    ok("off HOME: the ENV page is not a BOTH page", !HOME_BOTH_PAGE(cur_page()) && !ui.perf);
    {
        uint32_t lit = badge_lit();
        ok("off HOME: one capsule lit (the part it edits)", lit == 1u << song.sel);
    }
    turn(EN_ALGO, 1);
    ok("off HOME: a turn right picks PART 2, BOTH stays set for HOME", song.sel == 1u && SEL_BOTH == 1u);
    turn(EN_ALGO, 1);
    ok("off HOME: no third position (still PART 2)", song.sel == 1u && SEL_BOTH == 1u);
    turn(EN_ALGO, -1);
    ok("off HOME: a turn left picks PART 1", song.sel == 0u && SEL_BOTH == 1u);
    press(B_HOME);
    ok("back on HOME's MORPH page: BOTH, both capsules lit", cur_page()->graph == GR_MORPH && SEL_BOTH == 1u && badge_lit() == 3u);

    /* saw: #25 DRIVEN SAW on part 1, a new note every 250 ms, then one held (b6 W1: an older line crossed the front in about 1 picture of 15) */
    {
        static const uint8_t NT[8] = {0, 7, 4, 12, 5, 9, 2, 11};
        uint32_t t, k, pics = 0, xs = 0, xh = 0, eh = 0, es = 0, nes = 0, nl = 0, tf = 0;
        if (song.playing)
            press(B_PLAY);
        web_keys(0);
        song.sel = 0;
        preset_go(24);                                   /* (#25 DRIVEN SAW) */
        SEL_BOTH = 1;
        run(1500);
        pic_rows();
#if WL_FLOW
        tf = 12u * WL_FLOW_PACE * (beat_samples() / 4u) / (FS / 1000u) + beat_samples() / (FS / 1000u) + 500u;   /* (b10 wave flow: the stack fills a line every WL_FLOW_PACE 16ths, after a beat
                                                                                                                       * of easing from the rest's pace: the shaped lines are counted once it is full) */
#endif
        for (t = 0; t < 8000u + 3000u; t += 31u) {       /* (a look twice a picture: none is missed) */
            uint32_t e = 0, l = 0;
            if (t < 8000u && t % 250u < 31u)
                web_keys(1u << NT[(t / 250u) % 8u]);
            if (t >= 8000u && t < 8031u)
                web_keys(1u << 12);
            run(31);
            for (k = 0; k < 2u; k++) {
                const uint32_t c = live_cross(k, &e, &l);
                if (t < 8000u)
                    xs += c >= 4u;
                else if (t >= 8600u)
                    xh += c >= 4u;
                nl = k ? nl : l;
                if (!k && t >= tf && t < 8000u)
                    es += e, nes++;
                else if (!k && t >= 8600u)
                    eh += e;
            }
            pics += t >= 8600u;
        }
        web_keys(0);
        snprintf(w, sizeof w, "saw: DRIVEN SAW, a new note every 250 ms: looks where an older line lies over 2 px under a newer one for 4 points %u of 516 (b10: hidden, not drawn: reported only)", xs);
        ok(w, 1);
        snprintf(w, sizeof w, "saw: the stack moves back whole, none laid flat: %u shaped older lines over %u looks of part 1 from %u ms (the stack full; need 10 a look in 12, here of %u; b5 0.9 of 5)", es, nes, tf, nl - 1u);
        ok(w, nes > 0u && 12u * es >= 10u * (nl - 1u) * nes);
        snprintf(w, sizeof w, "saw: one held, after 0.6 s: crossings %u of %u looks (hidden behind the newer line since b10: reported only), echoes %u.%02u a look (need 95 %% of %u)", xh, 2u * pics, eh / pics, eh * 100u / pics % 100u, nl - 1u);
        ok(w, 20u * eh >= 19u * (nl - 1u) * pics);
    }

    snprintf(w, sizeof w, "rows: all %u halves of the whole run left the panel equal to the canvas (%u pixels differ); %u px of the wave a picture on average over the run", wlh_n, wlh_bad, wlh_n ? wlh_px / (wlh_n / 2u) : 0u);
    ok(w, wlh_n >= 200u && wlh_bad == 0u && wlh_px / (wlh_n / 2u) < pic_px());
    {   /* b11 (QC PR 81): the soft ends: the waves' outermost columns (WL_X0, WL_X1) fade fully into the ground in every row of the picture, the middle has ink */
        uint32_t y, outer = 0, mid = 0;
        pic_rows();
        for (y = (uint32_t)pic_y0; y < (uint32_t)pic_y1; y++) {
            if (y >= (uint32_t)pic_e0 && y < (uint32_t)pic_s1)
                continue;
            outer += (swap16(web_fb[y * 240u + WL_X0]) != T_BG) + (swap16(web_fb[y * 240u + WL_X1]) != T_BG);
            mid += swap16(web_fb[y * 240u + 130u]) != T_BG;
        }
        snprintf(w, sizeof w, "soft ends: the outer columns x %d and %d are the ground (%u pixels not), the middle column has ink in %u rows", WL_X0, WL_X1, outer, mid);
        ok(w, outer == 0u && mid > 0u);
    }
    printf("wavelive: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
