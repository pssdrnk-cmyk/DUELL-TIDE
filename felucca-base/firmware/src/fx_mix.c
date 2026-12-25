/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* One block's mix, in stages: a part's gain, PAN, SPREAD, SAT, DUCK and effect chain into its accumulators (part_voice, part_fx, part_mix), the gathering of the parts, the sends into the buses, the master stages, and mix_block, which runs them. The effects, the buses and the master stages themselves are fx.c */
/* SPREAD (#148): a POLY or UNISON part whose SPRD is above 0. Its voices start left and right of PAN in turn (voice.c
 * voice_start; UNISON's detuned voices alternate), at PAN -/+ SPRD / 2 (SPRD 127: hard left and right), with the pan
 * law PAN has (the far side down, the near one as it is). track_render gives every voice (b, as always) and the left
 * ones (the part's pscr sbuf); here d = left - right, the side signal, so for a pair of pans L = b (gla + glb) / 2 + d (gla - glb)
 * / 2 (R alike): the mono sum is b's, the level of a centre pan less by SPRD / 256 at most. b goes through DIST as always; d passes DIST by (the spread of a distorted chord is its voices' clean difference). The sends
 * take b, mono, as before. SPRD 0, MONO or LEGATO: mix_part's own loop, bit for bit as before. The cost: a block's
 * clear and sum of sbuf, the side and a wider mix loop, per part; per voice none (it picks its buffer) */
static void duck_run(track_t *t, int32_t *b, int32_t *d, uint32_t n);
/* SPACE to the right (sp_tap: SPACE adds space also when the sends are 0): each send of the part at least its floor. The
 * effective send is a soft max of the part's own (x SPACE's gain) and the floor (sv.ac / ad / ar, SV_ADD_*: SHIM's reverb SV_SHIM_ADD of it,
 * RESO's SV_RESO_ADD): the floor adds max(0, floor - send) with a quadratic knee of SV_KNEE either side (no kink); a send above floor + knee
 * gets nothing added (SPACE's x 1.13), a send of 0 gets the floor. Its dry signal at its level x that, into the part's accumulators fc / fd / fr (pacc). The
 * values are the last block's (SPACE glides 0.25 % a block: a step under -50 dB), as a send's knob */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static int32_t sp_knee(int32_t dd)
{
    return dd <= -SV_KNEE ? 0 : dd >= SV_KNEE ? dd : (int32_t)(((int64_t)(dd + SV_KNEE) * (dd + SV_KNEE)) / (4 * SV_KNEE));
}
static __attribute__((noinline)) void space_tap(const int32_t *b, int32_t lvl, int32_t c, int32_t d, int32_t r, uint32_t n, part_acc_t *ac, uint8_t *on)
{
    uint32_t i;
    int32_t g = sv.sg, rg = song.g[G_RTYPE] == 4 && g > 32768 ? 32768 : g, fr = sv.ar, kc, kd, kr;
    if (song.g[G_RTYPE] == 4 || song.g[G_RTYPE] == 3)   /* (RESO, SHIM: a part of the floor, their combs off their limit) */
        fr = (fr * (song.g[G_RTYPE] == 4 ? SV_RESO_ADD : SV_SHIM_ADD)) >> 8;
    kc = sp_knee(sv.ac - (int32_t)(((int64_t)c * g) >> 15));
    kd = sp_knee(sv.ad - (int32_t)(((int64_t)d * g) >> 15));
    kr = sp_knee(fr - (int32_t)(((int64_t)r * rg) >> 15));
    if (!(kc | kd | kr))
        return;
    *on |= 16u;                                         /* (the floors are written: bit 4; with nothing to add they are not, and mix_gather reads none) */
    for (i = 0; i < n; i++) {
        int32_t x = clamp((b[i] * LV4(lvl)) >> 10, -109000, 109000);   /* (as the sends take it; x k fits 32 bits) */
        ac->fc[i] = (x * kc) >> 15;
        ac->fd[i] = (x * kd) >> 15;
        ac->fr[i] = (x * kr) >> 15;
    }
}
/* The part's gain, Q12: the sound's PATCH TRIM times the MIXER LEVEL, as a real synth does: both are the same
 * 0.5 dB steps (LEVEL_Q12, 112 = 0 dB = 4096), so the product is their dB sum. A mixer level at unity (112) leaves the trim exactly (a * 4096 >> 12 = a): a part plays
 * at its trim. The product is held to the top of the table (+7.5 dB: LEVEL_Q12[127]), the headroom the stages after it were made for
 * (a loud chord x gain stays inside 32 bits); it binds only where the trim and the mixer together are above +7.5 dB. 0 in either = silent. One call a block, out of
 * line (the hot mix functions keep their size) */
static inline int32_t lvl_of(int32_t trim, int32_t level)
{
    int32_t g = ((int32_t)LEVEL_Q12[trim & 127] * (int32_t)LEVEL_Q12[level & 127]) >> 12;
    return g > (int32_t)LEVEL_Q12[127] ? (int32_t)LEVEL_Q12[127] : g;
}
static __attribute__((noinline)) int32_t part_lvl(const track_t *t) { return lvl_of(t->p[P_TRIM], t->p[P_LEVEL]); }
/* before the mix of a part whose EQ runs: its block (and SPREAD's side d, 0: none) held at what the products with the level take (LV4_TOP). Three bands at +12 dB on top of each other
 * lift a loud chord past it; nothing below it is touched. Here, not in the mix loops: a part without EQ pays nothing */
static inline __attribute__((always_inline)) void eq_hold(const track_t *t, int32_t *b, int32_t *d, uint32_t n)
{
    int32_t g = LV4(part_lvl(t)), top = 0x7FFFFFFF / (g ? g : 1);
    uint32_t i;
    for (i = 0; i < n; i++) {
        b[i] = clamp(b[i], -top, top);
        if (d)
            d[i] = clamp(d[i], -top, top);
    }
}
/* GLO > MODULES, PART FX (core.h MODS_PFX): each part's DIST, INSERT, EQ and DUCK (the DUCK's key follower too) skipped while
 * OFF: the part's block passes as it came out of the voices (PERFORM's MUTE still applies: it is no part effect), bit for bit. A change
 * is a crossfade of 993 samples (22.5 ms) between the processed and the dry block (pfx_x: the dry share, Q15; 0 = all processed, as
 * ever; zero at power-on). Switching ON again starts the four from rest (pfx_restart: no stale filter or DIST state, no duck in the middle
 * of a dip; a SRC PUMP keeps its place in the beat). A silent part takes the new state at once (nothing to fade). The stored values of
 * the four are never touched (the morph, the matrix, CCs still change them: they act again when ON) */
enum { PFX_RUN, PFX_FADE, PFX_SKIP };
static __attribute__((noinline)) void pfx_restart(track_t *t)
{
    duck_t *k = &duck_st[(uint32_t)(t - trk) % NTRK];
    t->dist_hp = DIST_OFF;                              /* (DIST starts from its first sample when it runs: the blend's switch-on init, fxdiag) */
    t->dist_lp1 = t->dist_lp2 = 0;
    ins_rest(t);
    eq_rest(t);
    k->dn = k->key = k->tg = 0;                         /* (the DUCK at rest; a PUMP's run / pos stay: it ducks on the beat) */
    k->cnt = 0;
    k->ph = k->on = 0;
}
/* the part's PART FX this block: PFX_RUN (as ever), PFX_FADE (the four run and pfx_mix crossfades) or PFX_SKIP (none run) */
static uint32_t pfx_mode(track_t *t, const blockstate_t *bs)
{
    uint32_t p = (uint32_t)(t - trk) % NLIVE;
    int32_t want = (bs->mods_off & MODS_PFX) ? 32768 : 0;
    if (pfx_x[p] == want)
        return want ? PFX_SKIP : PFX_RUN;
    if (!want && pfx_x[p] == 32768)
        pfx_restart(t);                                 /* (ON again: from rest) */
    return PFX_FADE;
}
/* a silent part (mix_part's early way out): the state asked for at once; OFF: the DUCK at rest too (the matrix's DUCK source reads 0) */
static __attribute__((noinline)) void pfx_snap(track_t *t, const blockstate_t *bs)
{
    uint32_t p = (uint32_t)(t - trk) % NLIVE;
    int32_t want = (bs->mods_off & MODS_PFX) ? 32768 : 0;
    if (pfx_x[p] == want)
        return;
    if (want) {
        duck_t *k = &duck_st[(uint32_t)(t - trk) % NTRK];
        k->dn = k->tg = 0, k->ph = k->on = 0;
    } else if (pfx_x[p] == 32768)
        pfx_restart(t);
    pfx_x[p] = want;
}
/* PFX_FADE: b (and SPREAD's side d) = the processed block toward the dry one (the part's pscr dry, dryd), a sample at a time; at the end of a fade
 * out the DUCK at rest (as pfx_snap) */
static __attribute__((noinline)) void pfx_mix(track_t *t, int32_t *b, int32_t *d, uint32_t n, const blockstate_t *bs)
{
    uint32_t p = (uint32_t)(t - trk) % NLIVE, i;
    int32_t x = pfx_x[p], st = (bs->mods_off & MODS_PFX) ? MF_STEP : -MF_STEP;
    const int32_t *dry = pscr[p].dry, *dryd = pscr[p].dryd;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)x << 1;                           /* (Q16: the dry share) */
        b[i] += mulq16(dry[i] - b[i], g);
        if (d)
            d[i] += mulq16(dryd[i] - d[i], g);
    }
    pfx_x[p] = x;
    if (x == 32768) {
        duck_t *k = &duck_st[(uint32_t)(t - trk) % NTRK];
        k->dn = k->tg = 0, k->ph = k->on = 0;
    }
}
/* PERFORM's MUTE during a PART FX fade: the same ramp on the processed block and on the dry one (its gain run twice from the same start) */
static __attribute__((noinline)) void pfx_mute(uint32_t k, int32_t *b, int32_t *d, uint32_t n, int32_t tg)
{
    int32_t g0 = pf.mg[k];
    if (d) {
        perf_mute_sd(k, b, d, n, tg);
        pf.mg[k] = g0;
        perf_mute_sd(k, pscr[k].dry, pscr[k].dryd, n, tg);
    } else {
        perf_mute(k, b, n, tg);
        pf.mg[k] = g0;
        perf_mute(k, pscr[k].dry, n, tg);
    }
}
/* PAN without a zipper (a PAN turned from the editor or the knob would crackle). The part's STORED pan is followed in Q8 (pan_x, pan x 256) a block at a
 * time: 5/16 of what is left each block, the rest snapped under 1/16 of a step (a step of the knob is smooth within ~13 ms, a jump across the whole range within ~30 ms);
 * a silent part takes the new pan at once (nothing to click). The matrix's offset on PAN (mod_begin writes the modulated value for the block) is added on top:
 * a modulated pan steps per block, and a render is bit for bit the same while the stored pan does not move. In the plain (no SPREAD) mix
 * the gains of a moving block go in a straight line from the block before's gains (pan_g) to this block's; mix_spread (hot) takes the Q8 pan and steps once a block
 * (its gains are the Q8 pan >> 2: the same numbers as pan x 64). pan_follow is not hot code */
static int32_t pan_x[NLIVE];                            /* the stored PAN as the mix has it, Q8 */
static int32_t pan_g[NLIVE][2];                         /* the plain mix's gains the last block ended at (gl, gr; Q12) */
static uint8_t pan_gv[NLIVE];                           /* .. valid (the block before was a plain sounding block) */
static __attribute__((noinline)) int32_t pan_follow(uint32_t p, int32_t stored, int silent, int fine)
{
    int32_t tg = stored * 256, d = tg - pan_x[p];
    if (silent || (d > -16 && d < 16)) {
        pan_x[p] = tg;
        return 0;
    }
    pan_x[p] += fine ? d >> 3 : (d * 5) >> 4;           /* (fine: the SPREAD mix, whose gains step once a block (hot code, no ramp): 1/8 of what is left, ~30 ms for a knob step) */
    return 1;
}
/* SAT (the part's DIST drive) without a zipper (track_dist reads the drive once a block, so its gain, tone, make-up
 * and wet blend would step at the block boundary). The part's SAT (the stored value plus the matrix's offset, clamped: what mod_begin leaves in t->p) is followed in Q8 (dist_x, SAT x 256) a block at a time, 1/4 of what is left but at most 1.5 steps (snapped under 1/16 of a
 * step: a knob step lands within ~10 ms, the whole range within ~140 ms), and track_dist (hot) gets the followed value as an integer in t->p[P_DIST] for the block (put back after
 * it). A jump of the modulated SAT (an LFO restarted by a note, a fast LFO, an envelope) ramps the same way; a SAT that does not move is bit for bit unchanged. A part that was
 * silent takes the new SAT at once (dist_live: nothing to click, the first sounding block is at the SAT). dist_follow is not hot code */
#define DIST_SLEW 384                                   /* at most 1.5 steps of SAT a block (1 step of the blend below 12 is 8 % of the wet / dry difference) */
static int32_t dist_x[NLIVE];                           /* the stored SAT as track_dist has it, Q8 */
static uint8_t dist_live[NLIVE];                        /* the block before was a sounding one */
static __attribute__((noinline)) int32_t dist_follow(uint32_t p, int32_t now, int silent)
{
    int32_t tg = now << 8, d = tg - dist_x[p];
    if (silent || !dist_live[p] || (d > -16 && d < 16))
        dist_x[p] = tg;
    else
        dist_x[p] += (d >> 2) > DIST_SLEW ? DIST_SLEW : ((d >> 2) < -DIST_SLEW ? -DIST_SLEW : d >> 2);
    dist_live[p] = (uint8_t)!silent;
    d = (dist_x[p] + 128) >> 8;
    return d < 0 ? 0 : (d > 127 ? 127 : d);
}
/* SAT's blend zone without a step: below SAT 12 track_dist blends dry and wet by
 * SAT / 12, and the follower's 1.5 steps a block are 12 % of the wet / dry difference at a block boundary (a modulated or turned SAT ticked there). While the
 * followed SAT (dist_x, Q8) moves and either end of the block is in that zone, this copy of track_dist's loop takes the blend in a straight line from the
 * block before's dist_x (w0) to this block's (w1) inside the block; the drive, tone and make-up are the integer SAT's, as in track_dist. At rest, and above
 * the zone, track_dist (hot) runs as ever: bit for bit as before. Flash code */
static __attribute__((noinline)) void track_dist_ramp(track_t *t, int32_t *b, uint32_t n, int32_t w0, int32_t w1)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0, q0, q1, acc = 0, st, g1, k1, mk1, gs, ks, mks, ga = 0, ka = 0, mka = 0, d0q, d1q, xl;
    if (!d && (w0 > 0 || w1 > 0))
        d = 1;                                           /* (hunt1: the followed SAT is between 0 and the integer 1, which it reaches at 128 / 256: the wet runs at SAT 1's drive from the first block and the blend goes
                                                          * from / to 0 in the line below. With the integer 0 as the bypass, the wet came in at the first block with the integer 1 from a cold start at a blend of 4 %:
                                                          * a click out of SAT 0 (PHASE #31, FM6 #83, WAVE #61 in the bench), and a step into 0 on the way back) */
    if (!d) {
        t->dist_hp = DIST_OFF;                           /* (as track_dist: the bypass) */
        return;
    }
    if (!n)
        return;
    if (t->dist_hp == DIST_OFF) {
        t->dist_hp = b[0];
        t->dist_lp1 = t->dist_lp2 = 0;
    }
    q0 = w0 >= 12 * 256 ? 32768 : (w0 < 0 ? 0 : w0 * 32 / 3);   /* the blend in Q15: SAT / 12 (w Q8: w * 32768 / 3072) */
    q1 = w1 >= 12 * 256 ? 32768 : (w1 < 0 ? 0 : w1 * 32 / 3);
    st = ((q1 - q0) * 1024) / (int32_t)n;
    /* SATURATION under modulation: the drive terms (g, k, mk) follow the FRACTIONAL followed SAT too (the integer SAT's for the whole block would be a step of up to 1.5 drive
     * steps at every block boundary while the SAT moves through the blend zone: small, but audible as a 1.4 kHz buzz under a fast LFO).
     * g, k and mk go in a straight line from their value at the block before's followed SAT (w0, Q8) to this block's (w1) inside the block, the same way as the blend q: the integer SAT
     * of track_dist (bit for bit at rest and above the zone) is the formula at a whole step, so the junction with track_dist's blocks has no step beyond the half step of rounding. */
    d0q = clamp(w0, 256, 127 * 256);
    d1q = clamp(w1, 256, 127 * 256);
    g = 4096 + (int32_t)(((int64_t)d0q * d0q) >> 15);
    g1 = 4096 + (int32_t)(((int64_t)d1q * d1q) >> 15);
    k = 32000 - ((d0q * 95) >> 8);
    k1 = 32000 - ((d1q * 95) >> 8);
    mk = 30000 - ((d0q * 120) >> 8);
    mk1 = 30000 - ((d1q * 120) >> 8);
    gs = ((g1 - g) * 1024) / (int32_t)n;
    ks = ((k1 - k) * 1024) / (int32_t)n;
    mks = ((mk1 - mk) * 1024) / (int32_t)n;
    b0 = softclip(bias);
    xl = (g > g1 ? g : g1) > 9000 ? 57500 : 230000;     /* the largest input whose product with the drive of the block stays in 32 bits (as track_dist) */
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], dry = x, y, q, gi = g + (ga >> 10), ki = k + (ka >> 10), mki = mk + (mka >> 10);
        t->dist_hp += (x - t->dist_hp + 64) >> 7;
        x = clamp(x - t->dist_hp, -xl, xl);
        y = softclip(((x * gi) >> 12) + bias) - b0;     /* (no pre-shift; the input is limited by the drive instead, xl, so the product stays in 32 bits) */
        t->dist_lp1 += mulq15(y - t->dist_lp1, ki);
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, ki);
        y = mulq15(t->dist_lp2, mki);
        ga += gs;
        ka += ks;
        mka += mks;
        acc += st;
        q = i == (int32_t)n - 1 ? q1 : q0 + (acc >> 10);      /* (the last sample on w1 exactly) */
        b[i] = q >= 32768 ? y : dry + (int32_t)(((int64_t)(y - dry) * q) >> 15);
    }
}

/* the one part's block context, built by part_voice and handed on by pointer. Nothing here is state across blocks (that lives in track_t
 * and in the per-part arrays indexed by pp: pan_x / pan_g / pan_gv, dist_x / dist_live, pfx_x, duck_st, ins[], the EQ states, pf.mg).
 *   t, n, pp      the part (trk[]), the block's samples, its index (0..NLIVE-1)
 *   b             the part's block: pscr[pp].buf (core.h), mono, Q15 x voices (written by part_voice, in place through part_fx, read by part_mix)
 *   acc           the part's own accumulators (pacc[pp]): part_mix and mix_spread add into these, mix_gather sums the parts' later
 *   scr           the part's scratch (pscr[pp])
 *   bs            the block's shared control state, read once (blockstate_t above): the stages only read it
 *   pan_st        the STORED pan before the matrix writes the block's (pan_follow);  dist_st  the stored SAT likewise (dist_follow)
 *   pan_mv        the pan is on its way (part_fx -> part_mix: the gains ramp)  pq  the pan this block mixes at, Q8
 *   fxm           PART FX mode (PFX_RUN / PFX_FADE / PFX_SKIP)  spread  SPREAD runs for this part (pscr[pp].spread_on) */
typedef struct {
    track_t *t;
    int32_t *b;
    part_acc_t *acc;
    part_scr_t *scr;
    const blockstate_t *bs;
    uint32_t n, pp, fxm;
    int32_t pan_st, dist_st, pan_mv, pq, dist_rw0;
    uint8_t spread;
} mixpart_t;

/* BYPASS of a part's effect (SATURATOR, INSERT, EQUALIZER, DUCKING; web/EDITOR_PROTOCOL.md "BYPASS"): while the bit is set the stage is skipped. On the block where the bit changes the stage still runs on
 * a copy and the block goes from the wet to the dry (or back) in a line over the block (the way the PART FX switch crossfades), so there is no click. byp_was: the bits as the last block saw them. Nothing
 * is added to the stage's own code; with no bit set the cost is the test of two words */
static uint16_t byp_was[NLIVE];
static __attribute__((noinline)) void fxb_mix(int32_t *b, const int32_t *dry, uint32_t n, uint32_t by)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t w = by ? (int32_t)(i + 1u) : (int32_t)(n - 1u - i);          /* the dry share, 0..n */
        b[i] += ((dry[i] - b[i]) * w) / (int32_t)n;
    }
}
static int32_t byp_dry[NLIVE][2][CTL];           /* the dry block (and side) of a stage that is being bypassed or brought back */
static __attribute__((noinline)) void fxb_save(uint32_t pp, const int32_t *b, const int32_t *d, uint32_t n)
{
    memcpy(byp_dry[pp][0], b, n * sizeof b[0]);
    if (d)
        memcpy(byp_dry[pp][1], d, n * sizeof d[0]);
}
static __attribute__((noinline)) void fxb_done(uint32_t pp, int32_t *b, int32_t *d, uint32_t n, uint32_t by)
{
    fxb_mix(b, byp_dry[pp][0], n, by);
    if (d)
        fxb_mix(d, byp_dry[pp][1], n, by);
}
/* fxb_pre decides for the stage (bit) of part pp: 1 = held bypassed, skip it; 0 = run it as ever; 2 / 3 = the switch just went on / off: the dry block is kept (fxb_save) and fxb_done crossfades after the call.
 * It also notes the bit for the next block. In the flash: the stages' calls in part_fx (hot RAM of the second core) stay one call and one test each */
static __attribute__((noinline)) uint32_t fxb_pre(uint32_t pp, uint32_t bit, const int32_t *b, const int32_t *d, uint32_t n)
{
    uint32_t by = byp_m[pp] & bit, wb = byp_was[pp] & bit;
    byp_was[pp] = (uint16_t)((byp_was[pp] & ~bit) | by);
    if (by && wb)
        return 1u;
    if (!(by | wb))
        return 0u;
    fxb_save(pp, b, d, n);
    return by ? 2u : 3u;
}
#define FXSTAGE(pp, bit, b, d, n, ...) do { \
        uint32_t s_ = fxb_pre(pp, bit, b, d, n); \
        if (s_ != 1u) { \
            __VA_ARGS__; \
            if (s_) \
                fxb_done(pp, b, d, n, s_ == 2u); \
        } \
    } while (0)

/* the part's accumulators, before its mix loop (part_fx for SPREAD, part_mix): marks them written (pacc_on bit 0) and which sends the loop will assign (bits 1..3: a
 * send at 0, or all of them with SENDS OFF, is not assigned and not read by mix_gather); space_tap sets bit 4 when it assigns the floors.
 * Out of line, once a block, so the loops (mix_spread is hot) do not carry it */
static __attribute__((noinline)) void acc_prep(const mixpart_t *m)
{
    const track_t *t = m->t;
    uint32_t sn = m->bs->snd_st != SND_OFF;
    pacc_on[m->pp] = (uint8_t)(1u | (sn && t->p[P_CHOR] ? 2u : 0u) | (sn && t->p[P_DLY] ? 4u : 0u) | (sn && t->p[P_REV] ? 8u : 0u));
    far_v[m->pp] = (uint8_t)XV(t, X_FAR);
}

/* PAN, PATCH LEVEL and the sends moved by the MATRIX without a step: mod_begin writes the modulated values once a block, so the plain mix's gains (left / right, the level, the three sends)
 * would step at the block boundary, a click on a jump and a 1.4 kHz zipper under an LFO. Since 1.4.0-b16 whatever moves them (a route, a knob, a MIDI CC, the box) gets the
 * line below, not the matrix alone: a value that differs from the block before's is enough. While a matrix route moves one of them (mod.c mod_mixmv[pp]), and one block
 * after it stops (the step back to the stored value), the plain mix takes all six in a straight line from the values the block before ended at to this
 * block's. A part with no such route mixes as ever (bit for bit); the stored pan's own follower (pan_follow) is unchanged. Not the SPREAD mix (mix_spread is
 * hot code: its gains still step a block, as before). 1 .. 15 host instructions a sample while the values move; flash code */
static int32_t mx_lv[NLIVE] MXR_BSS, mx_sd[NLIVE][3] MXR_BSS;   /* the level and the sends the plain mix's last block ended at (mod.c MXR_BSS: a section of their own) */
#define SPG_N 8
static int32_t sp_cur[NLIVE][SPG_N] MXR_BSS;            /* hunt1: SPREAD's mix of this block, as spread_run notes it for spread_post: P_TRIM, P_LEVEL, the CHORUS / DELAY / REVERB sends (0..127), P_SPRD, the Q8 pan, SENDS OFF (1) (BALANCE's word gone) */
static int32_t sp_prv[NLIVE][SPG_N] MXR_BSS;            /* .. and the SPREAD block before's */
static uint8_t sp_go[NLIVE] MXR_BSS;                    /* .. 1: this block was a SPREAD one (bit 1: a route or the MORPH moves the gains); the plain mix and a silent part write 0 */
static uint8_t mx_was[NLIVE] MXR_BSS;                   /* per part (0 / 1): mod_mixmv[pp] of the block before (the ramp back after a route stops). A byte each, not bits of one byte: join0233,
                                                         * the two parts' stages may run on two cores */
/* the ramped plain mix (join0233: A's mix_ramp on the two-core line's per-part accumulators): the part's block m->b into m->acc (assigned, not added: part_mix's
 * way), the sends whose pacc_on bit acc_prep set (a send that ramps down to 0 from a value has its bit set by part_mix before the call) */
static __attribute__((noinline)) int32_t mix_ramp(const mixpart_t *m, int32_t pk, int32_t gl, int32_t gr, int32_t lvl, int32_t c, int32_t d, int32_t r)
{
    const int32_t *b = m->b;
    part_acc_t *ac = m->acc;
    uint32_t n = m->n, pp = m->pp;
    uint32_t on = pacc_on[pp];
    int32_t gl0 = pan_gv[pp] ? pan_g[pp][0] : gl, gr0 = pan_gv[pp] ? pan_g[pp][1] : gr, ni = (int32_t)n, i, xmax = 1;
    int32_t glq = gl0 * 65536, grq = gr0 * 65536, dgl = ((gl - gl0) * 65536) / ni, dgr = ((gr - gr0) * 65536) / ni;
    int32_t lq = mx_lv[pp] << 8, dl = ((lvl - mx_lv[pp]) * 256) / ni;
    int32_t cq = mx_sd[pp][0] << 8, dq = mx_sd[pp][1] << 8, rq = mx_sd[pp][2] << 8;
    int32_t dc = ((c - mx_sd[pp][0]) * 256) / ni, dd = ((d - mx_sd[pp][1]) * 256) / ni, dr = ((r - mx_sd[pp][2]) * 256) / ni;
    for (i = 0; i < 3; i++)                             /* (sends: the largest of either end, as the plain loop's guard) */
        xmax = mx_sd[pp][i] > xmax ? mx_sd[pp][i] : xmax;
    xmax = c > xmax ? c : xmax;
    xmax = d > xmax ? d : xmax;
    xmax = r > xmax ? r : xmax;
    xmax = 0x7FFFFFFF / (xmax | 1);
    for (i = 0; i < ni; i++) {
        int32_t x, a, xs, l, sc, sd, sr, gli, gri;
        lq += dl; cq += dc; dq += dd; rq += dr; glq += dgl; grq += dgr;
        if (i == ni - 1) {                              /* (the last sample on this block's values exactly) */
            l = lvl, sc = c, sd = d, sr = r, gli = gl, gri = gr;
        } else {
            l = lq >> 8, sc = cq >> 8, sd = dq >> 8, sr = rq >> 8, gli = glq >> 16, gri = grq >> 16;
        }
        x = clamp(mulsh(b[i], l >> 2, 10), -LV4_TOP, LV4_TOP);   /* (eq_hold holds the block at what this block's level takes: a level on its way down starts above it) */
        a = x < 0 ? -x : x;
        xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (on & 2u)
            ac->sc[i] = mulq15(xs, sc);
        if (on & 4u)
            ac->sd[i] = mulq15(xs, sd);
        if (on & 8u)
            ac->sr[i] = mulq15(xs, sr);
        ac->l[i] = mulsh(x, gli, 12);                   /* (a loud chord at a high level passes 2^19: 64-bit products, here and in the other mix loops) */
        ac->r[i] = mulsh(x, gri, 12);
    }
    return pk;
}

/* SPREAD's part (the mix too): the part t's block b (n samples), fxm the PART FX mode, pan the Q8 pan this block mixes at; m: the part's stage context
 * (its accumulators, the block's snapshot, its index) */
/* mix_spread's effect stages with their BYPASS crossfades, in the flash (mix_spread is in the hot RAM block, which has no room for the four stage copies) */
static __attribute__((noinline)) void spread_fx(track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp)
{
    FXSTAGE(pp, BY_SAT, b, (int32_t *)0, n, track_dist(t, b, n));
    FXSTAGE(pp, BY_INS, b, (int32_t *)0, n,
            if (t->p[P_ITYPE] | t->ins_run)
                track_insert(t, b, n));
    FXSTAGE(pp, BY_EQ, b, d, n,
            if (EQ_ON(t)) {
                track_eq(t, b, n, 0u);
                track_eq(t, d, n, 1u);
            });
}
static __attribute__((noinline)) void spread_duck(track_t *t, int32_t *b, int32_t *d, uint32_t n, uint32_t pp)
{
    if (duck_st[(uint32_t)(t - trk) % NTRK].ph)
        FXSTAGE(pp, BY_DUCK, b, d, n, duck_run(t, b, d, n));
    if (t->eqlv)
        eq_hold(t, b, d, n);
}
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n, uint32_t fxm, int32_t pan, const mixpart_t *m)
{
    part_acc_t *ac = m->acc;
    const blockstate_t *bs = m->bs;
    part_scr_t *sc = m->scr;
    int32_t *d = sc->sbuf;
    uint32_t i;
    int32_t lvl = part_lvl(t), s = (t->p[P_SPRD] + 1) >> 1 << 8;   /* (pan, s: Q8) */
    int32_t pa = clamp(pan - s, -64 * 256, 63 * 256), pb = clamp(pan + s, -64 * 256, 63 * 256);
    int32_t gla = 4096 - (pa > 0 ? pa >> 2 : 0), gra = 4096 + (pa < 0 ? pa >> 2 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb >> 2 : 0), grb = 4096 + (pb < 0 ? pb >> 2 : 0);
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
    int32_t c = Q15_FROM_127(t->p[P_CHOR]), dl = Q15_FROM_127(t->p[P_DLY]), r = Q15_FROM_127(t->p[P_REV]), pk = t->peak;
    int32_t xmax;
    if (bs->snd_st == SND_OFF || (byp_m[m->pp] & BY_SEND))
        c = dl = r = 0;                                 /* (MODULES SENDS OFF: nothing sent; BYPASS of the part's SENDS likewise) */
    xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    for (i = 0; i < n; i++)
        d[i] = (d[i] * 2) - b[i];                      /* left - right */
    if (fxm == PFX_FADE) {                              /* (MODULES PART FX: the dry block kept for the crossfade) */
        memcpy(sc->dry, b, n * sizeof b[0]);
        memcpy(sc->dryd, d, n * sizeof d[0]);
    }
    if (fxm != PFX_SKIP)
        spread_fx(t, b, d, n, m->pp);                   /* SAT, INSERT (the mono sum), EQ (the sum and the side alike) */
    if ((bs->pf_mute >> m->pp) & 1u) {                  /* PERFORM: MUTE 1 / 2 held (perform.c) */
        if (fxm == PFX_FADE)
            pfx_mute(m->pp, b, d, n, bs->mute_tg[m->pp]);
        else
            perf_mute_sd(m->pp, b, d, n, bs->mute_tg[m->pp]);
    }
    if (fxm != PFX_SKIP && (duck_st[(uint32_t)(t - trk) % NTRK].ph | t->eqlv))
        spread_duck(t, b, d, n, m->pp);                 /* the DUCK (DUELL), then eq_hold: the sum and the side alike */
    if (fxm == PFX_FADE)
        pfx_mix(t, b, d, n, bs);
    for (i = 0; i < n; i++) {
        int32_t x = (b[i] * LV4(lvl)) >> 10, a = x < 0 ? -x : x, y = (d[i] * LV4(lvl)) >> 10;
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            ac->sc[i] = mulq15(xs, c);
        if (dl)
            ac->sd[i] = mulq15(xs, dl);
        if (r)
            ac->sr[i] = mulq15(xs, r);
        ac->l[i] = mulsh(x, glm, 12) + mulsh(y, gld, 12);
        ac->r[i] = mulsh(x, grm, 12) + mulsh(y, grd, 12);
    }
    t->peak = pk;
    if (bs->sp_tap)
        space_tap(b, lvl, c, dl, r, n, ac, &pacc_on[m->pp]);
}

/* SPREAD's mix without a step (hunt1). mix_spread (hot code) runs SAT at its integer and mixes a block at one set of gains: PATCH LEVEL, the
 * pan gains (mid and side) and the three sends step at the block boundary, and so does SAT's blend zone (SAT 0..12): a click on every jump (the MORPH fader's steps, an S&H
 * or a square LFO on the matrix), a 1.4 kHz zipper under an LFO. mix_ramp and track_dist_ramp ramp them for the plain mix, and only for the matrix. Two pieces, neither touches
 * mix_spread (hot RAM keeps its 232 B):
 *   spread_run   (part 2's chain: range X, with mix_ramp) around mix_spread: SAT moving in its blend zone (the plain mix's test): track_dist_ramp runs on the mid before
 *                mix_spread, whose own track_dist is switched off for the call (SAT 0; dist_hp, which that resets, put back), and the side d, which mix_spread forms as 2 d - b
 *                from the mid after SAT, gets half of SAT's change of the mid in advance so that it is still 2 d - b of the mid before SAT (at most 1 LSB of the side off, only in a
 *                block where SAT moves in its blend zone with SPREAD on; not in a PART FX fade, where the dry block is copied inside mix_spread). Then it notes the block's level,
 *                SPREAD, pan for the post-pass.
 *   spread_post  (core 0, flash, from mix_gather, both parts' chains done) when a matrix route or the MORPH window moves one of the gains (mod_mixmv: mix_ramp's test) and the
 *                block before was a SPREAD block too: the part's block is mixed again from b and d (the mid and the side after every stage) with the gains going in a straight line
 *                from the block before's to this block's, and that replaces mix_spread's accumulators. At rest it compares nine words with the block before's and copies them: nothing else runs (bit for bit) */
static void spread_post(uint32_t pp, uint32_t n, const blockstate_t *bs);
static __attribute__((noinline)) void spread_run(mixpart_t *m, uint32_t fxm, int32_t pan)
{
    track_t *t = m->t;
    uint32_t pp = m->pp, n = m->n, i;
    int32_t *b = m->b, hp = 0, di = t->p[P_DIST];
    volatile int sat = fxm == PFX_RUN && !(byp_m[pp] & BY_SAT) && m->dist_rw0 != dist_x[pp] && (m->dist_rw0 < 12 * 256 || dist_x[pp] < 12 * 256);   /* (volatile: the test below is not made into a second copy of the call) */
    if (sat) {
        int32_t *d = m->scr->sbuf, *dry = m->scr->dry;  /* (dry: unused outside a PART FX fade) */
        for (i = 0; i < n; i++)
            dry[i] = b[i];
        track_dist_ramp(t, b, n, m->dist_rw0, dist_x[pp]);
        for (i = 0; i < n; i++)
            d[i] += (b[i] - dry[i]) >> 1;
        hp = t->dist_hp;
        t->p[P_DIST] = 0;                               /* (mix_spread's track_dist: the bypass, which resets dist_hp) */
    }
    mix_spread(t, b, n, fxm, pan, m);
    if (sat) {
        t->p[P_DIST] = (int16_t)di;
        t->dist_hp = hp;
    }
    {
        int32_t *q = sp_cur[pp];
        q[0] = t->p[P_TRIM], q[1] = t->p[P_LEVEL], q[2] = t->p[P_CHOR], q[3] = t->p[P_DLY], q[4] = t->p[P_REV], q[5] = t->p[P_SPRD];
        q[6] = pan, q[7] = m->bs->snd_st == SND_OFF || (byp_m[pp] & BY_SEND) != 0u;
    }
    sp_go[pp] = 1;
    pan_gv[pp] = 0;
    mx_ok[pp] = 0;                                      /* (the plain mix starts again from its own block's values) */
}
/* the mix's gains of a noted block (flash, core 0): g[0] the level, g[1..3] the three sends (Q15 gains), g[4] g[5] the mid pan gains (left, right), g[6] g[7] the side gains; as mix_spread's */
static void spread_gains(uint32_t pp, const int32_t *q, int32_t *g)
{
    int32_t s = (q[5] + 1) >> 1 << 8, pa = clamp(q[6] - s, -64 * 256, 63 * 256), pb = clamp(q[6] + s, -64 * 256, 63 * 256);
    int32_t gla = 4096 - (pa > 0 ? pa >> 2 : 0), gra = 4096 + (pa < 0 ? pa >> 2 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb >> 2 : 0), grb = 4096 + (pb < 0 ? pb >> 2 : 0);
    (void)pp;                                           /* (the part does not matter here) */
    g[0] = lvl_of(q[0], q[1]);
    g[1] = q[7] ? 0 : Q15_FROM_127(q[2]), g[2] = q[7] ? 0 : Q15_FROM_127(q[3]), g[3] = q[7] ? 0 : Q15_FROM_127(q[4]);
    g[4] = (gla + glb) >> 1, g[5] = (gra + grb) >> 1, g[6] = (gla - glb) >> 1, g[7] = (gra - grb) >> 1;
}
/* core 0, flash (mix_gather): see the comment above. At rest (the notes equal the block before's, or no route and no morph window) this is a comparison of nine words and a copy */
static __attribute__((noinline)) void spread_post(uint32_t pp, uint32_t n, const blockstate_t *bs)
{
    int32_t *q = sp_cur[pp], *pq = sp_prv[pp];
    uint32_t go = sp_go[pp], k, mv = 0;
    (void)bs;
    if (!go) {
        sp_ok[pp] = 0;
        return;
    }
    sp_go[pp] = 0;
    for (k = 0; k < SPG_N; k++)
        mv |= (uint32_t)(q[k] != pq[k]);
    if (mv && sp_ok[pp]) {
        int32_t cur[8], prv[8];
        spread_gains(pp, q, cur);
        spread_gains(pp, pq, prv);
        for (k = 0, mv = 0; k < 8u; k++)
            mv |= (uint32_t)(cur[k] != prv[k]);
        if (mv) {
            part_acc_t *ac = &pacc[pp];
            const int32_t *b = pscr[pp].buf, *d = pscr[pp].sbuf;
            int32_t ni = (int32_t)n, xmax = 1, i, pm;
            int32_t lq = prv[0] * 256, dlq = ((cur[0] - prv[0]) * 256) / ni;   /* the level, the three sends (Q8), the four pan gains (Q16): each a line from the block before's to this block's */
            int32_t cq = prv[1] * 256, dcq = ((cur[1] - prv[1]) * 256) / ni, eq = prv[2] * 256, deq = ((cur[2] - prv[2]) * 256) / ni, rq = prv[3] * 256, drq = ((cur[3] - prv[3]) * 256) / ni;
            int32_t aq = prv[4] * 65536, daq = ((cur[4] - prv[4]) * 65536) / ni, bq = prv[5] * 65536, dbq = ((cur[5] - prv[5]) * 65536) / ni;
            int32_t gq = prv[6] * 65536, dgq = ((cur[6] - prv[6]) * 65536) / ni, hq = prv[7] * 65536, dhq = ((cur[7] - prv[7]) * 65536) / ni;
            uint32_t on = pacc_on[pp] | (prv[1] ? 2u : 0u) | (prv[2] ? 4u : 0u) | (prv[3] ? 8u : 0u);   /* (a send ramping down to 0 still has samples to write) */
            for (k = 1; k < 4u; k++) {
                xmax = prv[k] > xmax ? prv[k] : xmax;
                xmax = cur[k] > xmax ? cur[k] : xmax;
            }
            pacc_on[pp] = (uint8_t)on;
            xmax = 0x7FFFFFFF / (xmax | 1);
            pm = cur[4] != prv[4] || cur[5] != prv[5] || cur[6] != prv[6] || cur[7] != prv[7];   /* (the pan gains stand still unless the stored PAN, the matrix or SPREAD moves them: then four more lines) */
            for (i = 0; i < ni; i++) {
                int32_t x, y, l = cur[0], ga = cur[4], gb = cur[5], gc = cur[6], gd = cur[7];
                lq += dlq, cq += dcq, eq += deq, rq += drq;
                if (i != ni - 1) {                      /* (the last sample on this block's values exactly, as mix_ramp) */
                    l = lq >> 8;
                    if (pm) {
                        aq += daq, bq += dbq, gq += dgq, hq += dhq;
                        ga = aq >> 16, gb = bq >> 16, gc = gq >> 16, gd = hq >> 16;
                    }
                } else {
                    cq = cur[1] * 256, eq = cur[2] * 256, rq = cur[3] * 256;
                }
                x = clamp(mulsh(b[i], l >> 2, 10), -LV4_TOP, LV4_TOP);   /* (as mix_ramp) */
                y = clamp(mulsh(d[i], LV4(l), 10), -LV4_TOP, LV4_TOP);
                if (on & 14u) {
                    int32_t xs = clamp(x, -xmax, xmax);
                    if (on & 2u)
                        ac->sc[i] = mulq15(xs, cq >> 8);
                    if (on & 4u)
                        ac->sd[i] = mulq15(xs, eq >> 8);
                    if (on & 8u)
                        ac->sr[i] = mulq15(xs, rq >> 8);
                }
                ac->l[i] = mulsh(x, ga, 12) + mulsh(y, gc, 12);
                ac->r[i] = mulsh(x, gb, 12) + mulsh(y, gd, 12);
            }
        }
    }
    for (k = 0; k < SPG_N; k++)
        pq[k] = q[k];
    sp_ok[pp] = 1;
}

/* DUELL DUCK (SPEC 5c.4): the part's sidechain; the trigger is ONE setting, SRC (P_DKSRC: 0 PUMP, 1 PART, 2 MIDI; two pages,
 * DUCK 1: SRC, the context knob RATE / THR of the SRC (params.c duck_ctx_id; MIDI has none), DEPTH, ATK; DUCK 2: RLS, CURVE EXP / LIN).
 * With SRC MIDI: a note-on on the part's SIDECHAIN channel (sc_midi, MENU > MIDI: a device setting, not part of the sound) whose note is the
 * part's SIDECHAIN NOTE (0 ANY, n the note n: 1..127) starts the envelope (duck_st, mod.c): the gain goes down by DEPTH % in ATK ms (a
 * ramp), then comes back to full in RLS ms: CURVE EXP (the default, a pump's release: a share of what is left of the reduction
 * every sample, fast at first and settling smoothly, 3 time constants in RLS) or LIN (a straight line in the gain, the earlier
 * curve). There is no HOLD (its legacy id is the PATCH TRIM, core.h P_TRIM); a new note-on goes down again from where the gain is. Note-offs are
 * ignored. DEPTH 0 or an envelope at rest: nothing, no sample touched. The latency is under a block: a note-on is
 * read at the block's start (events_block), the envelope runs from its first sample. The gain multiplies the part's block
 * where its level does (mix_part / mix_spread: after INSERT, EQ, DIST and mute, before the level, pan and the sends)
 * and runs on while the part is silent. Which notes play: a note matching a part's trigger is a trigger and no more when
 * NOTE is one note, or when the channel plays no part (midi_event: `plays`); with NOTE ANY on a channel that plays a part
 * (its own, or part 1's in LAYER, or any under SEL routing) the notes also play and trigger. Each part has its own
 * setup, so one channel can duck both parts, or two channels one part each. */
/* The sidechain's MIDI setup (core.h SC_CH_DEF): per part its channel (0..15) and its note (0 ANY, 1..127), the device's, read from the settings bytes by ui.c midi_ch_sync */
static uint8_t sc_midi[4] = {SC_CH_DEF, SC_NOTE_DEF, SC_CH_DEF, SC_NOTE_DEF};   /* P1 channel, P1 note, P2 channel, P2 note */
static uint32_t duck_note(uint32_t ch, uint32_t note, uint32_t vel, uint32_t plays)   /* (vel 0: a note-off) */
{
    uint32_t i, swallow = 0, on = vel;
    if (on)
        room_kick(ch, note, vel);                            /* KICK DUCK (fx_room.c): whatever the parts' SRC, and it takes no note away */
    for (i = 0; i < NSHOWN; i++) {
        uint32_t n = sc_midi[2u * i + 1u];
        if (trk[i].p[P_DKSRC] != 2 || sc_midi[2u * i] != ch || (n && note != n))   /* (SRC 2 = MIDI) */
            continue;
        if (on && (trk[i].p[P_DKDEP] > 0 || trk[i].mdk))   /* (or the matrix moves DEPTH) */
            duck_st[i].ph = 1, duck_st[i].sh = (uint16_t)kick_share(vel);
        swallow |= (uint32_t)(n != 0) | (plays ^ 1u);
    }
    return swallow;
}
/* SRC, the trigger source. MIDI: the notes above. PUMP (stored 0, the default): no notes, a duck starts
 * on every RATE division (N_DIV, 1/4 = four on the floor) of the tempo, the same envelope (ATK, HOLD, RLS). It counts the
 * samples as the arp does (events_block: seq.c arp_step): CLK INT: n a block, free-running, the transport or not, on
 * div_samples (BPM); CLK USB / TRS: the samples the incoming MIDI clock advances (midi_clock_advance), so it follows
 * the external tempo and stands still while no clock runs (a stopped transport). PLAY / MIDI Start (seq_start, duck_start)
 * restarts the phase: a duck on the first block, then every division. With SRC PUMP the division count runs on while DEPTH is 0
 * (nothing ducks), so a DEPTH raised later ducks on the beat of the transport, not at the instant of the turn. A duck starts at
 * the block's start (under a block of latency). PART: a keyed compressor with the other part (1 by 2, 2 by 1) as the key: duck_part follows the other
 * part's level once a block (mix_part: its render times its LEVEL, before its own DIST, INSERT, EQ and duck, so the two
 * never key each other round; attack ~2 ms, release ~60 ms), the part just rendered's, or the last block's of the part
 * still to come (one block of latency). The reduction asked = DEPTH x clamp((key - THR) / (full - THR)), the full level
 * DUCK_KEY_FS (a part's x at 16384 of 32768); the gain goes down by ATK (the DEPTH-wide slope) and up by RLS (CURVE). The cost: nothing but a test of SRC in mix_part; a part used as a key, one
 * pass over its block's abs; a keyed part, a few multiplies a block and duck_run. MIDI notes do not trigger a part whose SRC is not MIDI. */
#define DUCK_KEY_FS 16384
static void duck_start(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        duck_st[i].run = 0;
}
static __attribute__((noinline)) void duck_pump(uint32_t adv)
{
    uint32_t i;
    for (i = 0; i < NSHOWN; i++) {
        duck_t *k = &duck_st[i];
        uint32_t period, on = trk[i].p[P_DKDEP] > 0 || trk[i].mdk;   /* (or the matrix moves DEPTH) */
        if (trk[i].p[P_DKSRC] != 0) {
            k->run = 0;
            continue;
        }
        if (!adv)
            continue;                                   /* (an external clock not running) */
        period = div_samples((uint32_t)clamp(trk[i].p[P_DKRATE], 0, 16));
        period = period ? period : 1u;
        if (!k->run) {
            k->run = 1;
            k->pos = 0;
            k->ph = on ? 1 : k->ph;                     /* (DEPTH 0: the beats are counted, nothing ducks) */
            continue;
        }
        k->pos += adv;
        if (k->pos >= period) {
            k->pos -= period;
            if (k->pos >= period)
                k->pos = 0;
            k->ph = on ? 1 : k->ph;
        }
    }
}
/* t's block b (0: silent), n samples: the key follower for the other part, and this part's reduction asked by it.
 * DUCK SRC PART is on ONE part only (job 3; params.c duck_set_part): the ducked part D has SRC = PART, the other part K has none (SRC OFF) and only keys: K's
 * stage updates its own follower k->key (above), D's stage reads K's follower of the BLOCK BEFORE from the block's snapshot (bs->duck_key, filled by blk_snap before
 * either part runs). One direction, no waiting, whichever stage runs first or on which core. Before job 3 a ducked part 2 read part 1's key of THIS block: 0.73 ms
 * (one block) earlier than now, the ducker's fastest attack is 1 ms; a ducked part 1 read part 2's of the block before, as now (bit for bit) */
static __attribute__((noinline)) void duck_part(track_t *t, const int32_t *b, uint32_t n, const blockstate_t *bs)
{
    uint32_t id = (uint32_t)(t - trk) % NTRK, o = id ^ 1u, i;
    duck_t *k = &duck_st[id];
    if (trk[o].p[P_DKSRC] == 1) {                       /* the other part is keyed by this one */
        int32_t pk = 0, c;
        if (b)
            for (i = 0; i < n; i++) {
                int32_t a = b[i] < 0 ? -b[i] : b[i];
                if (a > pk)
                    pk = a;
            }
        pk = ((pk >> 2) * part_lvl(t)) >> 10;
        pk = pk > 32767 ? 32767 : pk;
        c = (int32_t)(n * 32768u / (n + (pk > k->key ? 88u : 2646u)));   /* 2 ms up, 60 ms down */
        k->key += ((pk - k->key) * c) >> 15;
    }
    if (t->p[P_DKSRC] == 1 && t->p[P_DKDEP] > 0) {
        int32_t thr = clamp(t->p[P_DKTHR], 0, 100) * (DUCK_KEY_FS / 100), kv = bs->duck_key[o], raw = 0;   /* (the other part's key of the block before) */
        int32_t top = (int32_t)((uint32_t)clamp(t->p[P_DKDEP], 0, 100) << 16) / 100;
        if (kv > thr && thr < DUCK_KEY_FS) {
            int32_t f = ((kv - thr) << 12) / (DUCK_KEY_FS - thr);
            raw = (top * (f > 4096 ? 4096 : f)) >> 12;
        }
        k->on = raw > 0;
        k->tg = raw;                                    /* (no HOLD: the reduction follows the key) */
        if (raw > 0 || k->tg || k->dn)
            k->ph = 4;
    } else if (k->ph == 4)
        k->ph = 3;
}
/* b (and the side signal d of mix_spread) times the gain, n samples; b 0: the envelope only */
static __attribute__((noinline)) void duck_run(track_t *t, int32_t *b, int32_t *d, uint32_t n)
{
    duck_t *k = &duck_st[(uint32_t)(t - trk) % NTRK];
    int32_t top = (int32_t)((uint32_t)clamp(t->p[P_DKDEP], 0, 100) << 16) / 100;
    int32_t as = top / (clamp(t->p[P_DKATK], 1, 100) * 441 / 10), rs = top / (int32_t)(duck_rls_ms(t->p[P_DKRLS]) * 441u / 10u);
    int32_t ek = t->p[P_DKCRV] ? (int32_t)(31457280u / (duck_rls_ms(t->p[P_DKRLS]) * 441u)) : 0;   /* CURVE EXP: dn x ek / 2^20 a sample */
    int32_t kt = t->p[P_DKSRC] == 2 && k->sh < 65535u ? (top >> 8) * k->sh >> 8 : top;   /* (MIDI: a soft hit's share; PUMP: all of it) */
    uint32_t i;
    if (as < 1)
        as = 1;
    if (rs < 1)
        rs = 1;
    if (k->ph == 4 && t->p[P_DKSRC] != 1)
        k->ph = 3;
    for (i = 0; i < n; i++) {
        if (k->ph == 4) {                               /* SRC PART: towards the asked reduction */
            if (k->dn < k->tg) {
                k->dn += as;
                if (k->dn > k->tg)
                    k->dn = k->tg;
            } else if (k->dn > k->tg) {
                k->dn -= ek ? (((k->dn * ek) >> 20) | 1) : rs;
                if (k->dn < k->tg)
                    k->dn = k->tg;
            }
            if (!k->dn && !k->tg && !k->on)
                k->ph = 0;
        } else if (k->ph == 1) {
            if (k->dn < kt) {
                k->dn += as;
                if (k->dn > kt)
                    k->dn = kt;
            }
            if (k->dn >= kt)                            /* (a soft hit while the gain is lower than it asks for: the way back goes on) */
                k->ph = 3;                              /* (no HOLD: the release follows the attack) */
        } else if (k->ph == 3) {
            k->dn -= ek ? (((k->dn * ek) >> 20) | 1) : rs;   /* (CURVE EXP: a share of what is left, 3 time constants in RLS) */
            if (k->dn <= 0) {
                k->dn = 0;
                k->ph = 0;
            }
        }
        if (b && k->dn) {
            int32_t g = (65536 - k->dn) >> 4;           /* (>> 2 first, not >> 4: the 4 low bits cut off a ducked sample would be a hiss of up to 15 LSB that pulses with every duck
                                                         * and is gone between ducks, about 2 LSB rms at a PUMP DEPTH 14, and a DC wobble; |b| may reach 2^21 = 64 x full scale, the corpus peaks at 0.8 x) */
            b[i] = ((b[i] >> 2) * g) >> 10;
            if (d)
                d[i] = ((d[i] >> 2) * g) >> 10;
        }
    }
}

/* ------------------------------------------------------------------------------------------------------------------------------
 * MIXSPLIT (test line, job 1 of the second-core work; docs/MIXSPLIT_NOTES.md has the table of what is shared). mix_block is a
 * chain of stages with explicit inputs and outputs, each a function of its own (noinline), the arithmetic of each exactly what a single inline mix_block would compute
 * (renders bit for bit; tests/mixsplit_test.c):
 *   mix_events    EVENTS  notes, sequencer, arp, MIDI, clock, the MODE and SENDS state machines. Control: writes the voices' note state, the
 *                         parts' parameters and the mode/sends flags; reads and writes no audio buffer. Runs before the parts, never between
 *   per part, in this order (mix_part below), the data in a mixpart_t:
 *   part_voice    VOICES  the part's voices into its pscr buf (mod_begin first: the matrix's values into t->p), or the silent way out
 *   part_rest     (silent part) the effects' state at rest, the pan and SAT taken at once; mod_end; nothing is mixed
 *   part_fx       EFFECTS PAN / SAT follow, DUCK key, SAT (track_dist), INSERT, EQ, PERFORM's MUTE, the DUCK, PART FX crossfade (or
 *                         mix_spread, which also mixes: SPREAD); in place on the part's buf
 *   part_mix      LEVEL, PAN into the part's own accumulators pacc[pp] (dry mix, sends, SPACE's floors) and the part's peak
 *   mix_gather    GATHER  the parts' accumulators summed, in a fixed order, into mix_l / mix_r / send_* / sp_f* (SPLIT: part 1's to bus A's sa_*)
 *   mix_sends     SENDS   the shared buses (chorus, delay, reverb; DUEL's A and B) take both parts' sends and add the return (wet)
 *   mix_master    MASTER  PERFORM's master, SPACE's width, the MODE's dip, WIDTH, BASS MONO, COMP, the level, the DC blocker, limiter and soft
 *                         clip (master_out), or DUEL's split_master. Reads mix_l / mix_r / wet, writes out
 * The parts' stages share nothing but the scratch and accumulators named in each stage's comment; two parts today run one after the other
 * in one core and the order matters only where the comments say so (DUCK SRC PART: the other part's key, one block old for part 1).
 * ------------------------------------------------------------------------------------------------------------------------------ */

/* VOICE stage. Reads: t (voices, parameters, envelope and LFO state), the matrix and MORPH values (morph_begin has already written the
 * block's values into t->p; mod_begin adds the matrix's), song.g's shared voice settings (tune, MIDI bend, vage), dm_split. Writes: the part's buf
 * (via b), t's voices / envelopes / LFOs / tail, mod (the part in its window: shared scratch, one part at a time), the SPREAD scratch
 * (pscr[pp].spread_on and sbuf, the part's own), the FM6 operator buses (on fm6_render's stack), the engine memory of the part (eng_mem[pp], its own).
 * Returns 1 when the part sounds (a voice, or the DIST / INSERT / EQ tail running out), 0 when silent (part_rest then follows) */
static __attribute__((noinline)) int part_voice(mixpart_t *m, track_t *t, uint32_t n, const blockstate_t *bs)
{
    int32_t *b = pscr[PART_OF(t)].buf;
    m->t = t;
    m->n = n;
    m->b = b;
    m->pp = (uint32_t)(t - trk) % NLIVE;
    m->acc = &pacc[m->pp];
    m->scr = &pscr[m->pp];
    m->bs = bs;
    pacc_on[m->pp] = 0;                                 /* (the part has not written its accumulators: part_mix / mix_spread do, a silent part not) */
    m->pan_st = t->p[P_PAN];                             /* (the STORED pan before the matrix writes the block's; pan_follow) */
    m->dist_st = t->p[P_DIST];                           /* (the STORED SAT likewise; dist_follow) */
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    extern volatile uint32_t prb_sum[14];
    uint32_t pv0 = fm1_ticks(), pv1, pv2;
#endif
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    pv1 = fm1_ticks();
#endif
    m->spread = pscr[m->pp].spread_on = t->p[P_SPRD] > 0 && (trk_vmode(t) == V_POLY || trk_vmode(t) == V_UNISON) && !bs->dm_split;   /* (SPREAD,
                                                         * mix_spread; SPLIT: none, the part is mono on its side) */
    uint32_t sounding = track_render(t, b, n);
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    pv2 = fm1_ticks();
#endif
    if (m->pp < NSHOWN) {                               /* (the valley and the wash keep the shown parts' state: mxs[NSHOWN]; the host rig's NPART=4 has more) */
        if (sounding) morph_valley(m->pp, b, m->spread ? pscr[m->pp].sbuf : 0, n);
        else morph_vrest(m->pp);
    }
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    if (t == &trk[0]) {
        uint32_t vi, vc = 0;
        prb_sum[8] += pv1 - pv0, prb_sum[9] += pv2 - pv1, prb_sum[10] += fm1_ticks() - pv2;
        for (vi = 0; vi < NVOICE; vi++)
            vc += t->v[vi].active != 0;
        prb_sum[12] += 24u * vc;                        /* (part 1's voices active after the render, x 24: reads back as voices x 10 a block) */
    }
#endif
    if (sounding)
        t->tail = t->p[P_ITYPE] ? 64 : 16;              /* blocks of DIST / INSERT state to run out after the last
                                                         * voice (the INSERT's: 46 ms, a flanger's feedback) */
    else if (!(t->p[P_DIST] | t->p[P_ITYPE] | t->p[P_EQLG] | t->p[P_EQMG] | t->p[P_EQHG]) ||
             pfx_x[(uint32_t)(t - trk) % NLIVE] == 32768) {  /* (MODULES PART FX OFF: no DIST / INSERT tail to run out) */
        t->tail = 0;                                    /* (nothing to run out, the count ends: kept, it ran later, after a load or a SAT switched on again,
                                                         * the new settings over the old sound's states, a DC into the sends) */
        return 0;
    } else if (!t->tail || !--t->tail)
        return 0;
    return 1;
}

/* SILENT part (part_voice returned 0): a part with no voice sounding costs the LFO tick and a cleared buffer only (after the DIST tail has run
 * out). Reads: t, the other part's DUCK source (P_DKSRC), the block's snapshot (mods_off, pf_mute, mute_tg). Writes: t's EQ / INSERT / PART FX / DUCK state at rest,
 * pan_x[pp], dist_x[pp], dist_live[pp], pan_gv[pp], pf.mg[pp] (PERFORM's MUTE gain), duck_st[pp] and, for DUCK SRC PART, duck_st[pp].key
 * (the key follower the other part reads), t->p[P_PAN / P_DIST] as stored again (mod_end). No audio buffer is touched */
static __attribute__((noinline)) void part_rest(mixpart_t *m)
{
    track_t *t = m->t;
    uint32_t n = m->n, pp = m->pp;
    int32_t pan_st = m->pan_st;
    if (t->eqlv)
        eq_rest(t);                                     /* (the EQ's states clear with the tail) */
    pfx_snap(t, m->bs);                                 /* (PART FX: what is asked, at once: nothing sounds) */
    if (!(m->bs->mods_off & MODS_PFX)) {
        if (t->p[P_DKSRC] == 1 || trk[(uint32_t)(t - trk) ^ 1u].p[P_DKSRC] == 1)
            duck_part(t, 0, n, m->bs);                  /* (SRC PART: a silent key, and the part keyed by the other) */
        if (duck_st[(uint32_t)(t - trk) % NTRK].ph)
            duck_run(t, 0, 0, n);                       /* (the DUCK's envelope runs on) */
    }
    if (t->ins_run && !t->p[P_ITYPE])
        ins_rest(t);                                    /* TYPE OFF while silent: no fade-out left for the next note */
    if ((m->bs->pf_mute >> pp) & 1u)
        perf_mute_rest(pp, m->bs->mute_tg[pp]);         /* (PERFORM's MUTE: silent, its gain where it goes) */
    pan_follow(pp, pan_st, 1, 0);                       /* (silent: the pan at once) */
    dist_follow(pp, t->p[P_DIST], 1);                   /* (.. and the SAT: what mod_begin left in t->p, as A's mix_part) */
    pan_gv[pp] = 0;
    mx_ok[pp] = 0;                                      /* (the matrix's mix ramp starts again from this block's values) */
    sp_go[pp] = 0;
    mx_was[pp] = mod_mixmv[pp];
    if (m->bs->wv_on)                                   /* (the scope tap: a flag, no zeros) */
        wv_sil[pp] = 1;
    if (MODW(t).on)
        mod_end(t);
}

/* BYPASS of the part's SENDS: the block where the switch changes is mixed like a block the matrix moves a send in (the ramp from the block before's sends to this block's, mix_ramp / spread_post): mx_was says so (part_mix and spread_run set it back to mod_mixmv at the end of the block) */
static __attribute__((noinline)) void fxb_sends(uint32_t pp)
{
    if ((byp_m[pp] ^ byp_was[pp]) & BY_SEND)
        mx_was[pp] |= 1u;
    byp_was[pp] = (uint16_t)((byp_was[pp] & ~BY_SEND) | (byp_m[pp] & BY_SEND));
}
/* part_fx's SAT, INSERT and EQ stages with their BYPASS crossfades, in the flash (part_fx is in the second core's RAM block, which has no room for the three stage copies) */
static __attribute__((noinline)) void plain_fx(track_t *t, int32_t *b, uint32_t n, uint32_t pp, int32_t rw0)
{
    FXSTAGE(pp, BY_SAT, b, (int32_t *)0, n,
            if (rw0 != dist_x[pp] && (rw0 < 12 * 256 || dist_x[pp] < 12 * 256))
                track_dist_ramp(t, b, n, rw0, dist_x[pp]);   /* (SAT moving in its blend zone: the blend ramps inside the block) */
            else
                track_dist(t, b, n));
    FXSTAGE(pp, BY_INS, b, (int32_t *)0, n,
            if (t->p[P_ITYPE] | t->ins_run)
                track_insert(t, b, n));         /* the INSERT (1.5): off, nothing */
    FXSTAGE(pp, BY_EQ, b, (int32_t *)0, n,
            if (EQ_ON(t))
                track_eq(t, b, n, 0u));         /* the EQ (DUELL): all bands at 0 dB, nothing */
}
/* EFFECT stage (the part's insert chain), on the part's block b in place. Reads: t's parameters (SAT, INSERT, EQ, DUCK, PAN), the block's snapshot (mods_off for PART FX,
 * pf_mute, mute_tg), the OTHER part's DUCK source and its key follower (duck_st[pp ^ 1].key: DUCK SRC PART, the other part's level of this block or the
 * block before), the morph's / matrix's values already in t->p. Writes: b (the part's buf), t's INSERT / EQ / SAT states, pan_x[pp], dist_x[pp],
 * dist_live[pp], pfx_x[pp], pscr[pp].dry / dryd (the part's own), pscr[pp].sbuf (SPREAD), duck_st[pp] (its own key follower: read by
 * the other part), pf.mg[pp], t->p[P_DIST] (the SAT of the block; part_end puts the stored back), and with SPREAD the whole mix (mix_spread:
 * the part's pacc, t->peak: see part_mix). Fills m->fxm, m->pan_mv, m->pq for part_mix */
static __attribute__((noinline)) void part_fx(mixpart_t *m)
{
    track_t *t = m->t;
    int32_t *b = m->b;
    uint32_t n = m->n, pp = m->pp, fxm;
    int32_t pan_mv, pq;
    pan_mv = pan_follow(pp, m->pan_st, 0, m->spread);
    pq = pan_x[pp] + ((t->p[P_PAN] - m->pan_st) * 256) + atmos_pan(t);  /* the pan this block mixes at, Q8: the smoothed stored pan plus the matrix's offset */
    {
        int32_t dw0 = dist_x[pp], dlv = dist_live[pp];  /* (the followed SAT before and after this block's step, for the blend ramp) */
        t->p[P_DIST] = (int16_t)dist_follow(pp, t->p[P_DIST], 0);   /* the SAT this block runs at (put back below; mod_end puts the stored back too) */
        m->dist_rw0 = dlv ? dw0 : dist_x[pp];           /* (in the part's own context: with two cores the parts' stages overlap) */
    }
    fxb_sends(pp);
    fxm = pfx_mode(t, m->bs);                           /* (MODULES PART FX: PFX_RUN as ever, PFX_FADE, PFX_SKIP) */
    if (fxm != PFX_SKIP && (t->p[P_DKSRC] == 1 || trk[(uint32_t)(t - trk) ^ 1u].p[P_DKSRC] == 1))
        duck_part(t, b, n, m->bs);                      /* DUCK SRC PART: this block's level for the other part, its key for this */
    if (m->spread) {
        acc_prep(m);
        spread_run(m, fxm, pq);
        mx_was[pp] = mod_mixmv[pp];
    } else {
        if (fxm == PFX_FADE)
            memcpy(pscr[pp].dry, b, n * sizeof b[0]);   /* (PART FX changing: the dry block for the crossfade) */
        if (fxm != PFX_SKIP) {
            plain_fx(t, b, n, pp, m->dist_rw0);        /* SAT, INSERT, EQ (with their BYPASS crossfades) */
        }
        if ((m->bs->pf_mute >> pp) & 1u) {              /* PERFORM: MUTE 1 / 2 held (perform.c) */
            if (fxm == PFX_FADE)
                pfx_mute(pp, b, 0, n, m->bs->mute_tg[pp]);
            else
                perf_mute(pp, b, n, m->bs->mute_tg[pp]);
        }
        if (fxm != PFX_SKIP && duck_st[(uint32_t)(t - trk) % NTRK].ph)
            FXSTAGE(pp, BY_DUCK, b, (int32_t *)0, n, duck_run(t, b, 0, n));   /* the DUCK (DUELL): before the level, pan and the sends */
        if (fxm == PFX_FADE)
            pfx_mix(t, b, 0, n, m->bs);
    }
    m->fxm = fxm;
    m->pan_mv = pan_mv;
    m->pq = pq;
}

/* MIX stage (the plain, no SPREAD, part: with SPREAD part_fx's mix_spread has done this). The part's block into the dry mix and the sends.
 * Reads: b (the part's buf), t's LEVEL / TRIM / CHOR / DLY / REV / PEAK, snd_st, dm_split, sp_tap, the pan state (pan_g[pp],
 * pan_gv[pp]). Writes (assigns, into the part's OWN accumulators pacc[pp]): l, r, sc, sd, sr, fc / fd / fr (SPACE's floors, via space_tap, which adds),
 * pan_g[pp], pan_gv[pp], t->peak. Nothing is shared with the other part: mix_gather sums the parts' accumulators */
static __attribute__((noinline)) void part_mix(const mixpart_t *m)
{
    track_t *t = m->t;
    int32_t *b = m->b;
    part_acc_t *ac = m->acc;
    const blockstate_t *bs = m->bs;
    uint32_t n = m->n, pp = m->pp, i;
    int32_t pq = m->pq;
    int32_t pan_mv = m->pan_mv;
    if (!m->spread) {                                   /* (the mix's values read after the calls: none is held over
                                                         * them, no spill in the loop: the ISR's cost) */
        if (t->eqlv)
            eq_hold(t, b, 0, n);
        int32_t lvl = part_lvl(t);
        int32_t gl = 4096 - (pq > 0 ? pq >> 2 : 0), gr = 4096 + (pq < 0 ? pq >> 2 : 0);   /* (pq Q8: pq >> 2 = pan x 64, the gains of before) */
        int32_t c = Q15_FROM_127(t->p[P_CHOR]), d = Q15_FROM_127(t->p[P_DLY]), r = Q15_FROM_127(t->p[P_REV]), pk = t->peak;
        int ramp = 0;
        if (bs->snd_st == SND_OFF || (byp_m[pp] & BY_SEND))
            c = d = r = 0;                              /* (MODULES SENDS OFF: nothing sent; BYPASS of the part's SENDS likewise) */
        if (bs->dm_split) {                             /* SPLIT: part 1 left, the others right, PAN not heard */
            gl = t == trk ? 4096 : 0;
            gr = 4096 - gl;
        } else if (pan_mv) {                            /* (the stored pan on its way: the gains in a straight line from the block before's) */
            ramp = pan_gv[pp] && (pan_g[pp][0] != gl || pan_g[pp][1] != gr);
        }
        int32_t xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        acc_prep(m);
        if (mx_ok[pp] &&                                /* (PAN, PATCH LEVEL or a send has moved since the block before: all six in a line inside the block) */
            (mx_lv[pp] != lvl || mx_sd[pp][0] != c || mx_sd[pp][1] != d || mx_sd[pp][2] != r || (pan_gv[pp] && (pan_g[pp][0] != gl || pan_g[pp][1] != gr)))) {
            pacc_on[pp] |= (uint8_t)((mx_sd[pp][0] ? 2u : 0u) | (mx_sd[pp][1] ? 4u : 0u) | (mx_sd[pp][2] ? 8u : 0u));   /* (a send ramping down to 0 still has samples to write) */
            pk = mix_ramp(m, pk, gl, gr, lvl, c, d, r);
        } else if (ramp) {
            int32_t glq = pan_g[pp][0] * 65536, grq = pan_g[pp][1] * 65536, dgl = ((gl - pan_g[pp][0]) * 65536) / (int32_t)n, dgr = ((gr - pan_g[pp][1]) * 65536) / (int32_t)n;
            for (i = 0; i < n; i++) {
                int32_t x = (b[i] * LV4(lvl)) >> 10, a = x < 0 ? -x : x;
                int32_t xs = clamp(x, -xmax, xmax);
                if (a > pk)
                    pk = a;
                if (c)
                    ac->sc[i] = mulq15(xs, c);
                if (d)
                    ac->sd[i] = mulq15(xs, d);
                if (r)
                    ac->sr[i] = mulq15(xs, r);
                glq += dgl;
                grq += dgr;
                ac->l[i] = mulsh(x, glq >> 16, 12);
                ac->r[i] = mulsh(x, grq >> 16, 12);
            }
        } else
        for (i = 0; i < n; i++) {
            int32_t x = (b[i] * LV4(lvl)) >> 10, a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                ac->sc[i] = mulq15(xs, c);
            if (d)
                ac->sd[i] = mulq15(xs, d);
            if (r)
                ac->sr[i] = mulq15(xs, r);
            ac->l[i] = mulsh(x, gl, 12);
            ac->r[i] = mulsh(x, gr, 12);
        }
        pan_g[pp][0] = gl;
        pan_g[pp][1] = gr;
        pan_gv[pp] = (uint8_t)!bs->dm_split;
        mx_lv[pp] = lvl, mx_sd[pp][0] = c, mx_sd[pp][1] = d, mx_sd[pp][2] = r;
        mx_ok[pp] = 1;
        sp_go[pp] = 0;
        mx_was[pp] = mod_mixmv[pp];
        t->peak = pk;
        if (bs->sp_tap)
            space_tap(b, lvl, c, d, r, n, ac, &pacc_on[pp]);  /* (SPACE right: the part's send floors) */
    }
}

/* an entry's code: v in 1/4,096 of the half scale (clamped at it), as a sign and 7 bits: segment e 0..7 (from 2 x 16 << e up, e 0 the 32 below linear), 4 bits in it (a step 2 << (e - 1), e 0: 2).
 * A short loop, a shift and a mask, small enough that part_end stays inlined; no library call (the audio interrupt's code, inlined into wv_tap) */
static inline __attribute__((always_inline)) int8_t wvr_code(int32_t v)
{
    uint32_t m = (uint32_t)(v < 0 ? -v : v), e = 0, c;
    m = m > 4095u ? 4095u : m;
    for (c = m >> 5; c; c >>= 1)                        /* (the segment: the bits above the lowest 5, at most 7 turns) */
        e++;
    c = e ? e << 4 | ((m >> e) & 15u) : m >> 1;
    return (int8_t)(v < 0 ? -(int32_t)c : (int32_t)c);
}
/* The scope tap (see wv_m above), inlined into part_end, so into both callers (mix_part on core 0, tc_job_run on core 1): no function of its own. 16 entries a block */
static inline __attribute__((always_inline)) void wv_tap(const mixpart_t *m)
{
    uint32_t pp = m->pp, w, i;
    const part_acc_t *ac = m->acc;
    if (!m->bs->wv_on)
        return;
    w = wv_cnt[pp];
    if (!(pacc_on[pp] & 1u)) {                          /* (a sounding part that wrote no mix: counted silent) */
        wv_sil[pp] = 1;
        return;
    }
    wv_sil[pp] = 0;
    if (wv_last[pp] + 1u != m->bs->wv_blk)              /* a block missing since the last tap (silence, a shut gate, a skipped job) */
        wv_gap[pp] = w;
    wv_last[pp] = m->bs->wv_blk;
    for (i = 0; i + 3u < m->n; i += 4u) {             /* (one entry per four frames: 11.025 kHz, 46 ms of ring, two cycles of a 43 Hz bass) */
        wv_m[pp][w & (WVR_N - 1u)] = wvr_code((ac->l[i] + ac->l[i + 1u] + ac->l[i + 2u] + ac->l[i + 3u] + ac->r[i] + ac->r[i + 1u] + ac->r[i + 2u] + ac->r[i + 3u]) >> 6);   /* (the mean of eight values, at half scale, in 1/4,096 steps) */
        w++;
    }
#if DUELL_TWOCORE
    TC_SYNC();                                          /* (the entries before the counter that says they are there) */
#endif
    wv_cnt[pp] = w;
}

/* the end of a sounding part's window: the stored SAT back (mod_end below also does), then the matrix's stored values */
static inline __attribute__((always_inline)) void part_end(const mixpart_t *m)   /* (always inlined: core 1 calls it from RAM, fm1_c1_main, which cannot reach a flash copy) */
{
    wv_tap(m);                                          /* the MORPH card's scope tap */
    m->t->p[P_DIST] = (int16_t)m->dist_st;              /* (the stored SAT back; mod_end below also does) */
    if (MODW(m->t).on)
        mod_end(m->t);                                  /* the stored values back */
}

/* one synth part into the dry mix and the sends: its stages in order (a part with no voice sounding costs the LFO tick and a cleared buffer only).
 * The callers' morph_begin / morph_end bracket it (mix_block); this function is the one place that fixes the order of a part's stages */
#if DUELL_PROBE_STAGES
volatile uint32_t prb_stage_pk[10];
#if DUELL_MEASURE
volatile uint32_t prb_sum[14], prb_nblk;           /* (measuring builds: the stages' totals since the last READ, ticks: 0 before the parts (events, note-ons), 1 morph_begin, 2 part 1, 3 part 2 wait, 4 gather + sends, 5 master, 6 the whole block, 7 part 1's fm6_block, part 1's 8 mod_begin, 9 track_render, 10 morph_valley, 11 part_fx + part_mix + part_end; 12 part 1's FM6 voice renders x 24, 13 their bridge stand-ins x 24) */
#endif                  /* (probe) the longest block's morph_begin, part 1, part 2 wait, fm6_xblock, part 1 voices; [5]: the deadline's budget figures at a half's block 0 (twocore_run.c tcr_deadline: part_dl x2 + global_cost_dl; TIMER4 ticks) */
#endif
#if DUELL_PROBE_STAGES && DUELL_MEASURE && DUELL_TWOCORE
/* A TRACE of 48 blocks around a note start (measuring builds; MEASURE 4 arms it, 5 reads it): per block, in 4 us steps: 0 the events, 1 part 1, 2 part 2 on core 1, 3 how late core 1 began, 4 the wait for it,
 * 5 the buses and the master; then a count each: 6 the voices of part 1 | part 2 << 4 (after the render), 7 the ones fading out | part 2's << 4 */
#define TRB_N 48u
static uint8_t trb[TRB_N][8];
static uint32_t trb_i, trb_left;                        /* the next row; the rows still to write (0: stopped) */
static uint8_t trb_arm;
static volatile uint32_t prb_c1a, prb_c1b;              /* core 1's job: its first and last tick (tc_job_run) */
static uint8_t trb_u(uint32_t d) { d /= 96u; return (uint8_t)(d > 255u ? 255u : d); }
static inline __attribute__((always_inline)) uint8_t trb_v(uint32_t st)
{
    uint32_t p, i, c[2] = {0, 0};
    for (p = 0; p < 2u; p++)
        for (i = 0; i < NVOICE; i++)
            c[p] += trk[p].v[i].active && (!st || trk[p].v[i].stage == 4u);
    return (uint8_t)(c[0] | c[1] << 4);
}
#endif
static void mix_part(track_t *t, uint32_t n, const blockstate_t *bs)
{
    mixpart_t m;
#if DUELL_PROBE_STAGES
    uint32_t v0 = fm1_ticks();
#endif
    if (!part_voice(&m, t, n, bs)) {
        part_rest(&m);
        return;
    }
#if DUELL_PROBE_STAGES
    if (t == &trk[0] && fm1_ticks() - v0 > prb_stage_pk[4]) prb_stage_pk[4] = fm1_ticks() - v0;
#endif
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    uint32_t pf0 = fm1_ticks();
#endif
    part_fx(&m);
    part_mix(&m);
    part_end(&m);
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    if (t == &trk[0])
        prb_sum[11] += fm1_ticks() - pf0;
#endif
}

#if DUELL_TWOCORE
#include "twocore_run.c"                             /* DUELL TWO-CORE stage 1: the job core 1 plays (part 2) and the runner (docs/TWOCORE_STAGE1.md) */
#endif
#ifndef MPJ_ON
#define MPJ_ON 0                                     /* (MPJ, the master on core 1: twocore_run.c; none without the second core) */
#endif
#ifndef MPJ_SYNC
#define MPJ_SYNC() ((void)0)
#endif

/* GATHER stage, after the last part and before mix_sends: the parts' accumulators that were written this block (pacc_on; in the order pacc[0], pacc[1] ..) summed
 * into the globals the send stage and the master read: mix_l, mix_r, send_*, and with sp_tap SPACE's floors sp_f*. A silent part wrote nothing and costs nothing
 * here; with no part on the arrays are 0 (the clear at the head of a block). SPLIT (DUEL, sends on): part 1's sends and floors go to bus
 * A's arrays (sa_*, sp_f*_a), the others' sum to bus B's (send_*, sp_f*). Integer adds: the sum does not depend on the order the parts ran in */
static void acc_sum(int32_t *d, part_acc_t *const *u, uint32_t nu, uint32_t k, uint32_t n)
{
    uint32_t i, j;
    if (!nu) {
        for (i = 0; i < n; i++)
            d[i] = 0;
    } else if (nu == 1u) {
        const int32_t *a = &u[0]->l[0] + k * CTL;
        for (i = 0; i < n; i++)
            d[i] = a[i];
    } else if (nu == 2u) {
        const int32_t *a = &u[0]->l[0] + k * CTL, *b = &u[1]->l[0] + k * CTL;
        for (i = 0; i < n; i++)
            d[i] = a[i] + b[i];
    } else {
        for (i = 0; i < n; i++) {
            int32_t x = 0;
            for (j = 0; j < nu; j++)
                x += (&u[j]->l[0] + k * CTL)[i];
            d[i] = x;
        }
    }
}
/* the general case: the lists of the parts that wrote each array, bus A's (SPLIT: part 1) and the others' */
static void gather_general(uint32_t n, uint32_t st, uint32_t sp, uint32_t sends)
{
    part_acc_t *all[NLIVE], *ba[3][NLIVE], *bb[3][NLIVE], *fa[NLIVE], *fb[NLIVE];
    uint32_t p, k, nl = 0, na[3] = {0, 0, 0}, nb[3] = {0, 0, 0}, nfa = 0, nfb = 0;
    for (p = 0; p < NLIVE; p++) {
        uint32_t on = pacc_on[p];
#if DUELL_TWOCORE
        if (p == 1u && tcr.skip2)
            continue;                                   /* (part 2 is silent this block and core 1 may still be writing it: not even read) */
#endif
        if (!on)
            continue;
        all[nl++] = &pacc[p];
        for (k = 0; k < 3u; k++)
            if ((on >> (k + 1u)) & 1u) {
                if (st && p == 0u)
                    ba[k][na[k]++] = &pacc[p];
                else
                    bb[k][nb[k]++] = &pacc[p];
            }
        if (on & 16u) {
            if (st && p == 0u)
                fa[nfa++] = &pacc[p];
            else
                fb[nfb++] = &pacc[p];
        }
    }
    if (sends) {
        acc_sum(mix_l, all, nl, 0u, n);
        acc_sum(mix_r, all, nl, 1u, n);
        if (st) {                                       /* (SPLIT: part 1 is bus A) */
            acc_sum(sa_c, ba[0], na[0], 2u, n);
            acc_sum(sa_d, ba[1], na[1], 3u, n);
            acc_sum(sa_r, ba[2], na[2], 4u, n);
        }
        acc_sum(send_c, bb[0], nb[0], 2u, n);
        acc_sum(send_d, bb[1], nb[1], 3u, n);
        acc_sum(send_r, bb[2], nb[2], 4u, n);
    }
    if (sp) {
        if (st) {
            acc_sum(sp_fc_a, fa, nfa, 5u, n);
            acc_sum(sp_fd_a, fa, nfa, 6u, n);
            acc_sum(sp_fr_a, fa, nfa, 7u, n);
        }
        acc_sum(sp_fc, fb, nfb, 5u, n);
        acc_sum(sp_fd, fb, nfb, 6u, n);
        acc_sum(sp_fr, fb, nfb, 7u, n);
    }
}
#if DUELL_TWOCORE
/* part 2 around a block it misses (tcr.skip2: core 1 not done by the wait limit): its last samples fade to 0 over that block and it fades in when it is back, as the reverb
 * does (twocore_run.c tcb_silent, tcb_fadein), so nothing steps. p2h: the last sample of its eight arrays (part_acc_t's order), which of them it
 * wrote (pacc_on's bits), and that it was missed */
#define P2_ON(on, k) ((on) >> ((k) < 2u ? 0u : (k) < 5u ? (k) - 1u : 4u) & 1u)
static struct { int32_t v[8]; uint8_t on, fin; } p2h;
static __attribute__((noinline)) void part2_out(uint32_t n, uint32_t sp)
{
    int32_t *d[8];
    uint32_t i, k, dg = 65536u / n;
    d[0] = mix_l, d[1] = mix_r, d[2] = send_c, d[3] = send_d, d[4] = send_r, d[5] = sp_fc, d[6] = sp_fd, d[7] = sp_fr;   /* (SPLIT too: part 2 is the bus of send_*) */
    for (k = 0; k < (sp ? 8u : 5u); k++) {
        int32_t v = p2h.v[k];
        uint32_t g = 65536u;
        for (i = 0; P2_ON(p2h.on, k) && i < n; i++) {
            g -= dg;
            d[k][i] += mulq16(v, g);
        }
    }
    p2h.on = 0;                                         /* (a second missed block in a row is silent) */
}
static __attribute__((noinline)) void part2_in(uint32_t n)
{
    uint32_t i, k, dg = 65536u / n;
    for (k = 0; k < 8u; k++) {
        int32_t *a = &pacc[1].l[0] + k * CTL;
        uint32_t g = dg;
        for (i = 0; P2_ON(pacc_on[1], k) && i < n; i++, g += dg)
            a[i] = mulq16(a[i], g);
    }
}
#endif
static __attribute__((noinline)) void mix_gather(uint32_t n, const blockstate_t *bs)
{
    const part_acc_t *a = 0, *b = 0, *fl0 = 0, *fl1 = 0;   /* the first two parts that wrote l / r, and the floors */
    uint32_t p, i, nl = 0, nf = 0, am = 15u, om = 0, st = bs->dm_split && bs->snd_st != SND_OFF, sp = bs->sp_tap;
    MPJ_SYNC();                                         /* (MPJ: the block before's master on core 1 reads mix_l / mix_r / wet: closed before they are rewritten) */
    for (p = 0; p < NLIVE; p++) {
        uint32_t on = pacc_on[p];
#if DUELL_TWOCORE
        if (p == 1u && tcr.skip2)
            continue;                                   /* (part 2 is silent this block and core 1 may still be writing it: not even read) */
#endif
        spread_post(p, n, bs);                          /* (hunt1: SPREAD's gains in a line while a route or the MORPH moves them; changes pacc_on) */
        on = pacc_on[p];
#if DUELL_TWOCORE
        if (p == 1u) {
            if (p2h.fin && on)
                part2_in(n);
            p2h.on = (uint8_t)on, p2h.fin = 0;
        }
#endif
        if (!on) {
            far_d[p] = -1;
            continue;
        }
        if (far_v[p] | far_d[p])
            room_far(p, n);                             /* DISTANCE: the dry sound back, the sends as they are (0: this test only) */
#if DUELL_TWOCORE
        if (p == 1u)
            for (i = 0; i < 8u; i++)
                p2h.v[i] = (&pacc[1].l[0])[(i + 1u) * CTL - 1u];   /* (what part2_out fades from, should the next block be missed) */
#endif
        am &= on;
        om |= on;
        if (!nl)
            a = &pacc[p];
        else if (nl == 1u)
            b = &pacc[p];
        nl++;
        if (on & 16u) {
            if (!nf)
                fl0 = &pacc[p];
            else if (nf == 1u)
                fl1 = &pacc[p];
            nf++;
        }
    }
    uint32_t fast = !st && nl < 3u && ((am & 15u) == 15u || !(om & 14u)), flfast = sp && !st && nf < 3u;
    if (fast) {   /* the common blocks in one loop each: nothing sounding (the clear of before), one part, two; the sends all there or all 0 */
        uint32_t snd = nl && (am & 15u) == 15u;
        if (!nl) {
            for (i = 0; i < n; i++)
                send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
        } else if (nl == 1u && snd) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i];
                mix_r[i] = a->r[i];
                send_c[i] = a->sc[i];
                send_d[i] = a->sd[i];
                send_r[i] = a->sr[i];
            }
        } else if (nl == 1u) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i];
                mix_r[i] = a->r[i];
                send_c[i] = send_d[i] = send_r[i] = 0;
            }
        } else if (snd) {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i] + b->l[i];
                mix_r[i] = a->r[i] + b->r[i];
                send_c[i] = a->sc[i] + b->sc[i];
                send_d[i] = a->sd[i] + b->sd[i];
                send_r[i] = a->sr[i] + b->sr[i];
            }
        } else {
            for (i = 0; i < n; i++) {
                mix_l[i] = a->l[i] + b->l[i];
                mix_r[i] = a->r[i] + b->r[i];
                send_c[i] = send_d[i] = send_r[i] = 0;
            }
        }
    }
    if (!fast || (sp && !flfast))
        gather_general(n, st, sp && !flfast, !fast);   /* (everything else: SPLIT, three parts or more, mixed sends) */
    if (flfast) {                         /* SPACE's floors: only the parts whose space_tap ran wrote them; none: 0, as the clear left them */
        if (!nf) {
            for (i = 0; i < n; i++)
                sp_fc[i] = sp_fd[i] = sp_fr[i] = 0;
        } else if (nf == 1u) {
            for (i = 0; i < n; i++) {
                sp_fc[i] = fl0->fc[i];
                sp_fd[i] = fl0->fd[i];
                sp_fr[i] = fl0->fr[i];
            }
        } else {
            for (i = 0; i < n; i++) {
                sp_fc[i] = fl0->fc[i] + fl1->fc[i];
                sp_fd[i] = fl0->fd[i] + fl1->fd[i];
                sp_fr[i] = fl0->fr[i] + fl1->fr[i];
            }
        }
    }
#if DUELL_TWOCORE
    if (tcr.skip2) {
        if (p2h.on)
            part2_out(n, sp);
        p2h.fin = 1;
    }
#endif
}

/* Host-only capture for the metronome routing regression. No hardware page
 * reads the retired HOME scope, so its buffer and ISR work are not built. */
#if defined(FELUCCA_HOST_SCOPE) && FELUCCA_HOST_SCOPE
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)                         /* (((x >> 2) * MASTER_FULL) >> 10 is x) */
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
}

#endif

/* DUELL GLO's level meters (ui_layer.c glo_meters). STEREO and LAYER read each part's own peak, t->peak (mix_part, kept anyway).
 * SPLIT also scans the two buses after their effect returns (mix_l: part 1's side, mix_r: part 2's) while the page shows: the UI
 * sets meter_on, every block takes one off, so the scan stops by itself a moment after the page is left. meter_bus: the running
 * maximum |sample| of each side, cleared by the UI when it reads it (before MASTER, Q15 where 32768 is 0 dBFS) */
static volatile int32_t meter_bus[2];
static volatile uint8_t meter_on;
static __attribute__((noinline)) void meter_scan(uint32_t n)
{
    uint32_t i;
    int32_t a = meter_bus[0], b = meter_bus[1];
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        l = l < 0 ? -l : l;
        r = r < 0 ? -r : r;
        a = l > a ? l : a;
        b = r > b ? r : b;
    }
    meter_bus[0] = a;
    meter_bus[1] = b;
}

/* PERFORM at work (perform.c): DRIVE, the master level, its master stages (stereo, both channels: in DUEL the left is part 1 and the right
 * part 2, and every stage keeps the two apart). mix_block goes on as ever after it (the MODE's dip, then master_out or master_out_split)
 * with its level at 1024 on mix_l / mix_r x 4: ((x << 2) >> 2) * 1024 >> 10 = x, exactly. So master_out has its one call site still
 * (no second copy of the limiter in the audio ISR, no change to its path when PERFORM rests) */
#define PERF_MG 1024
static __attribute__((noinline)) void perf_master(uint32_t n)
{
    uint32_t i;
    int32_t mg = MIX_MG();                              /* (the device: the default level, MASTER scales the DAC after: audio.c master_dac; host tests: see MIX_MG) */
    if ((pf.act & PF_BIT(PF_DRV)) || pf.dw) {           /* DRIVE: before the level (MASTER scales what it gives) */
        for (i = 0; i < n; i++) {
            mix_l[i] += wet[i];
            mix_r[i] += wet[i];
            wet[i] = 0;
        }
        perf_drive(mix_l, mix_r, n);
    }
    for (i = 0; i < n; i++) {
        mix_l[i] = ((mix_l[i] + wet[i]) * LV4(mg)) >> 10;
        mix_r[i] = ((mix_r[i] + wet[i]) * LV4(mg)) >> 10;
        wet[i] = 0;
    }
    perf_block(mix_l, mix_r, n);
    for (i = 0; i < n; i++) {                           /* (for mix_block's level at PERF_MG; times 4, not << 2: a negative sample shifted left is undefined in C, the same bits) */
        mix_l[i] *= 4;
        mix_r[i] *= 4;
    }
}

/* EVENT stage: everything that is not audio and runs at the head of a block. events_block (seq.c: MIDI in, notes, the sequencer, the arp, the
 * clocks, the PUMP DUCK's beat count), then the MODE's step (the dip, dm_step) and MODULES SENDS' (snd_step). Reads: the MIDI / USB queues,
 * the transport, song.*. Writes: the voices' note state (t->v, envelopes, midi_bend_target), the parts' parameters (t->p, via the sequencer, CCs
 * and the morph's queue), duck_st[].ph / run / pos, dm_*, snd_st, mod_dk. It touches NO audio buffer (mix_l, send_*, pscr[].buf, ...), so it
 * can run on the core that owns the events while the other core renders: its outputs are the parts' and the buses' controls the
 * render stages then read (see MIXSPLIT_NOTES.md). Takes and gives no audio data */
static __attribute__((noinline)) void mix_events(uint32_t n)
{
    duck_src_norm();                                    /* DUCK SRC PART on one part only (params.c): a pair that breaks the rule (a multi, a project) is mended here */
    events_block(n);
    if (dm_cur != duell_mode || dm_g != DM_ONE || dm_clr) {
        MPJ_SYNC();                                     /* (MPJ: dm_* and the master's states are the master's inputs) */
        dm_step();                                      /* DUELL step 5: the MODE changing (the dip) */
    }
    if (snd_st != SND_ON || (mods_off & MODS_SENDS) || snd_panic) {
        MPJ_SYNC();
        snd_step();                                     /* MODULES SENDS: OFF, fading, clearing its lines */
    }
}

/* the buffer x times a gain that goes in a line from g0 to g1 (Q15) over the block (BYPASS of the chorus and the delay) */
static __attribute__((noinline)) void byp_scale(int32_t *x, uint32_t n, int32_t g0, int32_t g1)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        x[i] = mulq16(x[i], (uint32_t)(g0 + (g1 - g0) * (int32_t)(i + 1u) / (int32_t)n) << 1);
}
#include "fx_room.c"
/* SEND stage: the shared buses. Takes both parts' sends (send_c / send_d / send_r, summed from the parts' accumulators by mix_gather; in DUEL part 1's are
 * sa_*) and SPACE's floors (sp_f*), gives the effect return wet[] and the side
 * returns added to mix_l / mix_r (HALL, PING-PONG), and in DUEL each bus's return into its side. Reads: song.g (the bus settings), sv (SPACE),
 * snd_st, dm_*, hl / dly_side, the matrix's bus values (mod_gon / mod_goff: both parts' offsets). Writes: wet, mix_l, mix_r (the side
 * returns), snd_dl / snd_dr (a SENDS fade's dry copy), the buses' delay lines / reverb / chorus states (the pool: the one owner of each),
 * sv.*, mod_gkeep / mod_gw (the bus values written over for the block and put back at its end) */
static __attribute__((noinline)) void mix_sends(uint32_t n)
{
    uint32_t i;
    if (mod_gon_any())                                  /* the parts' matrix offsets on the bus values (mod.c mod_bus): DUEL bus A part 1's, */
        mod_bus(dm_split ? 1u : ~0u);                   /* (split_buses: bus B part 2's), STEREO / LAYER the shared buses both parts' added */
    sv.spc0 = sv.spc;                                   /* (the width's ramp starts where the last block ended) */
    if (space_goal() || sv.spc) {                       /* PERFORM's SPACE (above; in the middle and at rest: nothing; SENDS OFF: to the middle) */
        space_step();
        if (snd_st != SND_OFF && (sv.on || sv.sg0 != 32768)) {
            space_sends(send_c, send_d, send_r, sp_fc, sp_fd, sp_fr, n);
            if (dm_split)
                space_sends(sa_c, sa_d, sa_r, sp_fc_a, sp_fd_a, sp_fr_a, n);   /* (DUEL: bus A's, part 1's) */
        }
    } else if (sv.on || sv.sg != 32768) {
        sv.on = 0;                                      /* (back in the middle: the stored values again, no gain left) */
        sv.sg = sv.sg0 = 32768;
        sv.ac = sv.ad = sv.ar = 0;
    }
    if (snd_st == SND_FADE) {                           /* (MODULES SENDS changing: the dry mix kept, snd_fade below) */
        memcpy(snd_dl, mix_l, n * sizeof mix_l[0]);
        memcpy(snd_dr, mix_r, n * sizeof mix_r[0]);
    }
    byp_blk = byp_sh;                                   /* BYPASS of CHORUS / DELAY / REVERB (the reverb: fx_bus.c rev_byp): the chorus's input and the delay's input, return and feedback go down in 8 blocks (a line), the tail of each stops */
    {
        int32_t cg = byp_cg, dg = byp_dg, ct = (byp_blk & BYS_CHO) ? 0 : 32768, dt = (byp_blk & BYS_DLY) ? 0 : 32768;
        cg += clamp(ct - cg, -4096, 4096);
        byp_dg = dg + clamp(dt - dg, -4096, 4096);
        if (cg != 32768 || byp_cg != 32768) {
            byp_scale(send_c, n, byp_cg, cg);
            byp_scale(sa_c, n, byp_cg, cg);
        }
        if (byp_dg != 32768 || dg != 32768) {
            byp_scale(send_d, n, dg, byp_dg);
            byp_scale(sa_d, n, dg, byp_dg);
        }
        byp_cg = cg;
    }
    if (er_sel | er_g)
        room_feed(n);                                   /* ECHO TO ROOM: the block before's echoes into the reverb's input (0: this test only) */
    if (kd_run)
        room_breathe();                                 /* KICK DUCK: this block's gains of the returns (no kick: this test only) */
    if (dm_hold || snd_st == SND_OFF) {                 /* (the dip's silence: the lines being cleared; MODULES SENDS OFF: no bus) */
        for (i = 0; i < n; i++)
            wet[i] = dly_ret[i] = dly_ret_b[i] = 0;     /* (no return is left for the first block after: ECHO TO ROOM) */
    } else if (dm_split) {
        split_buses(n);
    } else {
#if TCB_ON
        uint32_t tb = TC_TICKS();                       /* (core 0's bus stage, with what it waits for core 1's reverb: console k4) */
        fx_buses(send_c, send_d, send_r, wet, n);
        tcb_c0(TC_TICKS() - tb);
#else
        fx_buses(send_c, send_d, send_r, wet, n);
#endif
        if (hl.side TCB_SIDE_OK)
            rev_side_mix(mix_l, mix_r, n);              /* HALL: stereo */
        if (kd_run && hl.side TCB_SIDE_OK)
            room_side(rev_side, n);                     /* (KICK DUCK: its side down with it) */
        if (dly_side)
            dly_side_mix(mix_l, mix_r, n);              /* PING-PONG: the repeats left and right */
    }
    if (snd_st == SND_FADE)
        snd_fade(n);                                    /* (MODULES SENDS: the buses' share of the mix toward OFF or ON) */
    if (mod_gw)
        mod_bus_end();                                  /* (the stored bus values back: the main loop never sees a modulated one) */
}

/* MASTER stages, after the buses: PERFORM's master (when held), SPACE's width, the MODE's dip, WIDTH, BASS MONO, COMP, then the level and
 * master_out's DC blocker, limiter and soft clip (DUEL: split_master, each side apart). Takes mix_l / mix_r (the dry mix with the side returns) and
 * wet (the return), gives out[2n] (interleaved L R). mg: the master level Q12 (the reference MASTER_USB_REF; mix_block);
 * perf: PERFORM at work this block. Reads: song.* (master, WIDTH, BASS MONO, COMP settings), the pf.* / sv.* / dm_* state. Writes: mix_l, mix_r,
 * wet (PERFORM's stage), the stages' own states (bm, wdn, cmp, the limiter's envelope and DC states: only these stages touch them) and out.
 * Nothing of the parts' states is touched, so this is the one stage that must see the sum of both parts */
#ifdef SIL_SKIP_STATS
static uint32_t mst_skipped;                            /* (tests/silentskip_test.c: the blocks mix_master left the DC blocker, limiter and knee out of) */
#endif
#if SIL_SKIP
/* (mix_master; range Z): the mix is 0 (after every master stage), the DC blockers at 0 (their remainders stay: with the state 0 an input of 0 does not move them) and
 * the limiters' envelopes back at LIM_T (no gain): the DC blocker, the limiter and the knee would give exactly 0 and leave their states as they are. Returns 1 then (mix_master
 * sets out to 0 and does not run its loop). Stops at the first state or sample not 0 */
static __attribute__((noinline)) uint32_t sil_mst(uint32_t n)
{
    uint32_t i;
    if (dc_l | dc_r | (lim_env + lim_env_r - 2 * LIM_T))   /* (an envelope is never under LIM_T: the sum is 2 LIM_T only with both at LIM_T; lim_env_r: SPLIT's right, LIM_T outside SPLIT, dm_lines_clear) */
        return 0;
    for (i = 0; i < n; i++)
        if (mix_l[i] | mix_r[i] | wet[i])
            return 0;
    return 1;
}
#endif
static __attribute__((noinline)) void mix_master(int32_t *out, uint32_t n, int perf, int32_t mg)
{
    uint32_t i;
    int32_t mg0 = mg;
    if (perf) {
        perf_master(n);                                 /* (then the dip and master_out as ever, the level done) */
        mg = PERF_MG;
    }
    uint32_t wds = wd_sel, bms = bm_sel, ccf = cmp_cfg;
    if (byp_sh & BYS_MST) {                             /* BYPASS of the master stereo stage (WIDTH and BASS MONO) and of the COMPRESSOR: the stage's setting reads as neutral for this block, so its own fade takes it out and back in (no click) */
        wd_sel = 100;
        bm_sel = 0;
    }
    if (byp_sh & BYS_CMP)
        cmp_cfg &= ~0xF00u;
    if (!dm_split && sw_on())
        space_width(n);                                 /* SPACE's stereo width (STEREO, LAYER; never DUEL: its sides are the two parts) */
    if (dm_g != DM_ONE || dm_dir)
        dm_ramp(n);
    if (!dm_split && (wd_sel != 100u || wdn.k))
        width_stage(n);                                 /* WIDTH, the master stereo width (STEREO, LAYER; not in DUEL; 100 %: this test only) */
    if (!dm_split && (bm_sel || bm.a))
        bass_mono(n);                                   /* BASS MONO (STEREO, LAYER; not in DUEL; OFF: this test only) */
    if (!dm_split && ((cmp_cfg & 0xF00u) || cmp.a))
        comp_stage(n, perf ? cmp_poff(mg0) : 0);        /* COMP, the master compressor (STEREO, LAYER; not in DUEL; RATIO 1:1: this test only; PERFORM's stage has applied MASTER: poff) */
    wd_sel = (uint8_t)wds;                              /* (BYPASS: the settings back) */
    bm_sel = (uint8_t)bms;
    cmp_cfg = ccf;
#if SIL_SKIP
    if (sil_mst(n)) {                                   /* (the mix and the master's states at rest: out is 0, the loop not run) */
        memset(out, 0, 2u * n * sizeof out[0]);
#ifdef SIL_SKIP_STATS
        mst_skipped++;
#endif
        return;
    }
#endif
    if (dm_split) {
        split_master(out, n, mg);
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t l = ((mix_l[i] + wet[i]) * LV4(mg)) >> 10;
        int32_t r = ((mix_r[i] + wet[i]) * LV4(mg)) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

/* the block's snapshot (blockstate_t): called once, after EVENTS and PERFORM's begin, before the first part; plain reads of the variables the parts'
 * stages read (the UI-written ones are volatile) */
static __attribute__((noinline)) void blk_snap(blockstate_t *bs, uint32_t sp)
{
    uint32_t k;
    for (k = 0; k < NLIVE; k++)
        bs->duck_key[k] = duck_st[k].key;
    for (k = 0; k < NLIVE; k++)
        bs->mute_tg[k] = (perf_held >> (PF_M1 + k)) & 1u && !perf_kill ? 0 : 32768;
    bs->dm_split = dm_split;
    bs->snd_st = snd_st;
    bs->mods_off = mods_off;
    bs->sp_tap = (uint8_t)sp;
    bs->pf_mute = pf.mute;
}

/* One block, in the stages above: EVENTS, the PARTS (voices, effects, mix), GATHER, SENDS, the meters, MASTER. The order is the data flow: each part
 * clears and adds into its own accumulators (pacc), mix_gather sums them into mix_l / mix_r / send_*, the sends read them, the master reads the sum. The block's frame setup (SPACE's tap, PERFORM's begin) stays here: a few tests and the PERFORM calls */
static void mix_block(int32_t *out, uint32_t n)
{
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    uint32_t mb0 = fm1_ticks();
#endif
#if !DUELL_TWOCORE
    uint32_t i;
#endif
    int perf;
    blockstate_t bs;
    int32_t mg = MIX_MG();                              /* (the device: the default level, MASTER scales the DAC after: audio.c master_dac; host tests: see MIX_MG) */
    EVL_T0(evx);
    mix_events(n);
    EVL(5u, evx);
#if DUELL_PROBE_STAGES && DUELL_MEASURE && DUELL_TWOCORE
    evl_b = trb_i;
    uint8_t trf = trb_v(1u);
    uint8_t *trw = trb[trb_i % TRB_N];
    if (trb_arm && (vs_n[0] | vs_n[1])) trb_arm = 0, trb_left = TRB_N - 6u;
#endif
    sp_tap = snd_st != SND_OFF && (perf_space + mod_space_off() > 0 || sv.spc > 0);   /* (SPACE right of the middle, or gliding there: the parts' dry mix for its floor) */
    if (perf_idle()) {                                  /* PERFORM (perform.c) idle: nothing but its 1/16's clock */
        perf_tick(n);
        perf = 0;
    } else {
        perf = perf_begin(n);
    }
    blk_snap(&bs, sp_tap);                              /* the shared control state, once: the parts only read it */
    wv_blk++;                                           /* the scope tap: the block count, and the gate (the card wants the tap until block wv_want), read once and stamped into the block's state for both parts */
    bs.wv_blk = wv_blk;
    bs.wv_on = (uint32_t)((int32_t)(wv_want - wv_blk) > 0);
#if DUELL_TWOCORE
    tcr_begin(&bs, n);                                  /* DUELL TWO-CORE stage 1: part 2 goes to core 1 (twocore_run.c), part 1 stays here */
    {
#if DUELL_PROBE_STAGES
        EVL(6u, evx);
        uint32_t s0 = fm1_ticks(), s1, s2;              /* (probe: console `cpu` prints each stage's longest block, ticks; cleared there) */
#endif
#if DUELL_PROBE_STAGES && DUELL_MEASURE
        prb_sum[0] += s0 - mb0;
#endif
        int mo = morph_begin(&trk[0], 1);
#if DUELL_PROBE_STAGES
        s1 = fm1_ticks();
#endif
        mix_part(&trk[0], n, &bs);
        if (mo)
            morph_end(&trk[0]);
#if DUELL_PROBE_STAGES
        s2 = fm1_ticks();
        tcr_part2(&bs, n);
        {
            uint32_t s3 = fm1_ticks(), d[3] = {s1 - s0, s2 - s1, s3 - s2}, k;
            for (k = 0; k < 3u; k++)
                if (d[k] > prb_stage_pk[k]) prb_stage_pk[k] = d[k];
#if DUELL_MEASURE
            if (trb_left | trb_arm)
                trw[0] = trb_u(s0 - mb0), trw[1] = trb_u(s2 - s0), trw[2] = trb_u(prb_c1b - prb_c1a), trw[3] = trb_u(prb_c1a - s0 > 0x80000000u ? 0u : prb_c1a - s0), trw[4] = trb_u(s3 - s2), trw[6] = trb_v(0u), trw[7] = trf;
            prb_sum[1] += d[0], prb_sum[2] += d[1], prb_sum[3] += d[2];
#endif
        }
#endif
    }
#if !DUELL_PROBE_STAGES
    tcr_part2(&bs, n);                                  /* (core 1's part 2 awaited, or core 0 plays it, or it is silent) */
#endif
#else
    for (i = 0; i < NLIVE; i++) {                      /* (DUELL: tracks 3..4 do not render) */
        int mo = morph_begin(&trk[i], 1);               /* DUELL MORPH: the fader's values into t->p (morph.c) */
        mix_part(&trk[i], n, &bs);
        if (mo)
            morph_end(&trk[i]);                         /* .. and the stored ones back */
    }
#endif
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    uint32_t sg0 = fm1_ticks();                         /* (measuring builds: [6] the gather + the send buses, [7] the master) */
#endif
    mix_gather(n, &bs);                                 /* the parts' accumulators into mix_l / mix_r / send_* (SPLIT: part 1's sends to bus A) */
    mix_sends(n);
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    uint32_t sg1 = fm1_ticks();
    if (sg1 - sg0 > prb_stage_pk[6]) prb_stage_pk[6] = sg1 - sg0;
    prb_sum[4] += sg1 - sg0;
#endif
    if (meter_on) {
        meter_on--;
        if (dm_split)
            meter_scan(n);                              /* (GLO's page shows: SPLIT's two buses) */
    }
#if defined(FELUCCA_HOST_SCOPE) && FELUCCA_HOST_SCOPE
    if (scope_mix)
        scope_take_mix(n);
#endif
#if MPJ_ON
    if (!mpj_post(out, perf, mg)) {                     /* MPJ: blocks 0 .. 2's plain master to core 1 (twocore_run.c), else here */
        MPJ_SYNC();
        mix_master(out, n, perf, mg);
    }
    mpj.k++;
#else
    mix_master(out, n, perf, mg);
#endif
#if DUELL_PROBE_STAGES && DUELL_MEASURE
    if (fm1_ticks() - sg1 > prb_stage_pk[7]) prb_stage_pk[7] = fm1_ticks() - sg1;
    prb_sum[5] += fm1_ticks() - sg1, prb_sum[6] += fm1_ticks() - mb0, prb_nblk++;
#if DUELL_TWOCORE
    if (trb_left | trb_arm) {
        trw[5] = trb_u(fm1_ticks() - sg0);
        trb_i++;
        trb_left -= trb_left != 0u;
    }
#endif
#endif
}
