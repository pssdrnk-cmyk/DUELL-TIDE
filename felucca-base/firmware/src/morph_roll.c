/* SPDX-License-Identifier: GPL-3.0-only */
/* MORPH's roll: an end drawn from an Original, a seed and AMOUNT (the values, the matrix, FM6's patch bytes), and the loudness and filter rules it keeps. Pure: no part's state. Included by morph.c. */
/* ----------------------------------------------------------------- the roll (pure) --- */
static uint32_t mr_below(uint32_t *s, uint32_t n) { return (uint32_t)(((uint64_t)xs32(s) * n) >> 32); }
/* a continuous move from v (one draw): |offset| uniform over 1 .. maxoff (= AMOUNT % of the range: a
 * uniform 0..AMOUNT rounded up to a step, so a value that is rolled moves), random sign; the end stays in [alo, ahi]
 * (which holds v): a move that leaves it goes the other way by as much, and only when neither way fits does it stop at
 * the bound with more room. |end - v| <= maxoff always */
static int32_t morph_move(uint32_t *s, int32_t v, int32_t maxoff, int32_t alo, int32_t ahi)
{
    uint32_t r = xs32(s);
    int32_t m, x;
    if (maxoff <= 0)
        return v;
    m = 1 + (int32_t)(((uint64_t)(r & 0x7FFFFFFFu) * (uint32_t)maxoff) >> 31);
    x = (r >> 31) ? v - m : v + m;
    if (x < alo || x > ahi) {
        x = 2 * v - x;                                  /* the other way */
        if (x < alo || x > ahi)
            x = ahi - v >= v - alo ? ahi : alo;
    }
    return x;
}
static uint32_t morph_state(uint32_t seed, uint32_t part)   /* the generator of seed on part */
{
    uint32_t x = (seed & 0xFFFFu) * 0x9E3779B1u ^ (part + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    x *= 0x297A2D39u;
    x ^= x >> 15;
    return x ? x : 0x6D2B79F5u;
}

#define MS_PERF(s) ((s) == MS_MODW || (s) == MS_AT || (s) == MS_EXPR || (s) == MS_BREATH || (s) == MS_FOOT)   /* performance controllers: never rolled */
static int morph_loop(uint32_t s, uint32_t d)          /* an LFO that would modulate itself */
{
    return ((s == MS_LFO || s == MS_SH || s == MS_SLEW) && (d == MD_RATE || d == MD_DEPTH)) ||
           (s == MS_LFO2 && (d == MD_RATE2 || d == MD_DEPTH2));
}
#define MS_N_OLD (MS_DUCK + 1)                           /* the sources of cloud/base3: a WILD roll picks a route's new source among these only, so a stored seed (a patch's saved End B) rolls the End B it did;
                                                          * the CYCLE source is not drawn for (a roll's draws would move), a stored route from it is left whole like MORPH's */
static int morph_src_ok(uint32_t s) { return s > MS_OFF && s < MS_N_OLD && !MS_PERF(s) && s != MS_MORPH; }   /* (never MORPH) */
/* engine parameter k that rolls though its tag once kept it out (pitch-like: WAVE DETUNE; PHYSICAL BOW on MEMBRANE): it is still no route destination */
static int morph_pitchlike_e(const engine_t *e, const int8_t *o, uint32_t k)
{
    return (e == &ENG_WAVE && k == 5u) ||
           (e == &ENG_PHYS && k == 6u && o[P_E0] == PM_MEMB);
}
static int morph_dst_ok(const engine_t *e, const int8_t *o, uint32_t s, uint32_t d, uint32_t stereo)
{
    if (d == MD_OFF || d >= MD_N_026 || d == MD_PITCH || d == MD_VIB || morph_loop(s, d))
        return 0;                                       /* (a WILD roll moves a route only among the destinations below MD_N_026, so a
                                                         * saved seed rolls the same End B; a route INTO a newer one keeps its rules) */
    if (d == MD_PAN)
        return (int)stereo;
    if (MD_ENGINE(d))
        return !morph_pitchlike_e(e, o, d - MD_E1) && morph_tag(e, o, P_E0 + d - MD_E1, stereo).kind == MK_CONT;
    return 1;
}

/* a route the morph leaves whole (only its amount moves, or nothing): to PITCH / VIB (3a), from a performance controller,
 * onto an engine parameter that is not continuous (FM6 MRAT, a SET, ..) */
static int morph_route_fixed(const engine_t *e, const int8_t *o, uint32_t s, uint32_t d)
{
    return d == MD_PITCH || d == MD_VIB || MS_PERF(s) ||
           (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT);
}

/* a continuous value of id (tag g, range pd): one step from the start v (ROLL CHAINED: the end's value before this roll; the Original
 * itself on a first roll), the limits measured against the Original o: MF_CAP a window of lim around o (and a step of at most lim),
 * MF_FLOOR / MF_CEIL min(o, lim) / max(o, lim), MF_RISE o + lim, MF_ZERO a zero of o. The start itself is always inside (a WILD end or an edit may have left it
 * outside: the step never jumps back). v == o: exactly the roll of before (the same draws, the same end) */
static int32_t morph_cont(uint32_t *rs, mtag_t g, const param_desc_t *pd, int32_t v, int32_t o, uint32_t amount)
{
    int32_t lo = pd->min, hi = pd->max, maxoff = (int32_t)amount * (hi - lo) / 100;   /* (truncated: |offset| <= maxoff) */
    v = clamp(v, lo, hi);
    o = clamp(o, lo, hi);
    if ((g.flags & MF_ZERO) && !o) {
        (void)xs32(rs);                              /* (a pitch item reaching here is never zero-locked: PITCH lifts MF_ZERO; kept as a guard) */
        return v;
    }
    if (g.flags & MF_CAP) {
        if (maxoff > g.lim)
            maxoff = g.lim;
        if (lo < o - g.lim)
            lo = o - g.lim;
        if (hi > o + g.lim)
            hi = o + g.lim;
    }
    if ((g.flags & MF_FLOOR) && lo < (o < g.lim ? o : g.lim))
        lo = o < g.lim ? o : g.lim;
    if ((g.flags & MF_CEIL) && hi > (o > g.lim ? o : g.lim))
        hi = o > g.lim ? o : g.lim;
    if ((g.flags & MF_RISE) && hi > o + g.lim)
        hi = o + g.lim;
    if (lo > v)
        lo = v;
    if (hi < v)
        hi = v;
    return morph_move(rs, v, maxoff, lo, hi);
}

/* a different value in [lo, n) than v, uniformly (v itself when there is none) */
static int32_t morph_other(uint32_t *rs, int32_t lo, int32_t n, int32_t v)
{
    int32_t k;
    if (n - lo < 2)
        return v;
    k = lo + (int32_t)mr_below(rs, (uint32_t)(n - lo - 1));
    return k >= v ? k + 1 : k;
}

/* matrix slot k: the route as one. ROLL CHAINED: the route and amount of the start st (the end before this roll); o: the tags (the start's modes, the
 * Original's on / off locks, morph_roll_full tv); org: the Original (SMART: an amount of 0 in the saved patch stays 0, a 0 a roll made rolls again) */
static void morph_slot(uint32_t *rs, uint32_t *rz, const engine_t *e, const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, uint32_t k,
                       uint32_t amount, uint32_t stereo)
{
    uint32_t id = MSLOT_ID(k), s = (uint32_t)st[id], d = (uint32_t)st[id + 1u], i, n;
    int32_t a = st[id + 2u];
    uint8_t cand[MD_N];
    if (!s || !d || s >= MS_N || d >= MD_N)
        return;                                         /* no route assigned: never rolled (SMART adds none; WILD: morph_add_routes) */
    if (!(mrc & MC_WILD) && (!org[id] || !org[id + 1u] || !org[id + 2u]))
        return;                                         /* SMART: no live route in the saved patch here (AMOUNT 0, or a route a WILD roll made): left as the start has it */
    if (!a && (mrc & MC_WILD)) {                        /* AMOUNT 0 = nobody switched the route on: SMART leaves it at 0 (above: a 0 of the Original); WILD rolls the amount too, SRC and DST untouched, on a
                                                         * stream of its own (rz: no other value of a saved End B moves), by the one %, with the guards of the active routes below and the cap of 4 active routes */
        if (s == MS_MORPH || (d == MD_PAN && !stereo) || ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) ||
            (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT))
            return;
        for (i = 0, n = 0; i < NMSLOT; i++) {           /* (the slots before this one as rolled, the others as they are) */
            const int8_t *q = i < k ? end : st;
            n += q[MSLOT_ID(i)] && q[MSLOT_ID(i) + 1u] && q[MSLOT_ID(i) + 2u];
        }
        if (n < 4u)
            end[id + 2u] = (int8_t)morph_cont(rz, (mtag_t)T_C, &TP[id + 2u], 0, 0, amount);
        return;
    }
    if (!(mrc & MC_WILD)) {                             /* SMART: every active route's AMT rolls by the one %, also one whose */
        end[id] = (int8_t)s;                            /* destination the roll does not move (BOW 0, a pitch item, PAN, ..); SRC, DST stay */
        end[id + 1u] = (int8_t)d;
        if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {   /* pitch stays while the PITCH roll is OFF: the amount too */
            (void)xs32(rs);
            end[id + 2u] = (int8_t)a;
            return;
        }
        end[id + 2u] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[id + 2u], a, a, amount);
        return;
    }
    if (s == MS_MORPH)
        return;                                         /* (4b) a route from the fader itself: left whole (no feedback) */
    if (d == MD_PAN && !stereo)
        return;                                         /* rule 3b, the route too */
    if (MD_ENGINE(d) && morph_tag(e, o, P_E0 + d - MD_E1, 1).kind != MK_CONT)
        return;                                         /* into a parameter the morph does not move: left alone */
    if ((d == MD_PITCH || d == MD_VIB) && !(mrc & MC_PIT)) {
        (void)xs32(rs);                              /* v2: PITCH OFF: pitch modulation is left as it is (the draw it had) */
        return;
    }
    if (!morph_route_fixed(e, o, s, d)) {
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MS_N; i++)
                if (i != s && morph_src_ok(i) && !morph_loop(i, d))
                    cand[n++] = (uint8_t)i;
            if (n)
                s = cand[mr_below(rs, n)];
        }
        if (mr_below(rs, 100u) < amount) {
            for (i = 1, n = 0; i < MD_N; i++)
                if (i != d && morph_dst_ok(e, o, s, i, stereo))
                    cand[n++] = (uint8_t)i;
            if (n)
                d = cand[mr_below(rs, n)];
        }
    }
    if (!(mrc & MC_WILD)) {                             /* SMART: the route stays as it is, only its amount rolls */
        s = (uint32_t)st[id];
        d = (uint32_t)st[id + 1u];
    }
    end[id] = (int8_t)s;
    end[id + 1u] = (int8_t)d;
    end[id + 2u] = (int8_t)morph_cont(rs, (mtag_t)T_C, &TP[id + 2u], a, a, amount);
}

/* ----------------------------------------------------------- new matrix routes (B) --- */
/* A roll may add routes into inactive slots, so a default patch (empty matrix) can move. Per end: at most 2 new routes,
 * each with 2 x AMOUNT % chance, at most 4 active routes in all; sources LFO, LFO 2, ENV (not where the engine's own envelopes
 * rule: FM6), ENV 2, VEL, KEY, RAND; destinations only what the engine answers to: CUT, SHP, AMP, PAN (STEREO), the
 * continuous E1..E8 (no pitch-like, capped or loudness-limited one, no stepped one), RATE / DEPTH of an LFO that is used.
 * Moderate amounts (6 .. 24 of 64 with AMOUNT; a cutoff up to 16, unipolar sources only opening it; SHP up to 20). The route fades in as any route absent at one end (morph_apply) */
static int morph_resp(const engine_t *e, const int8_t *end, uint32_t d)
{
    if (d == MD_CUT)                                    /* a multimode-filter engine answers to CUT even bypassed (WHEEL too) */
        return 1;                                           /* (the multimode filter is on every engine, bypassed or not: a route to CUT may be added) */
    if (d == MD_SHP)
        return e == &ENG_ANALOG || e == &ENG_FM6 || e == &ENG_NOISE ||
               e == &ENG_WAVE || e == &ENG_GROUND;   /* (WAVE, DUELL: SHP is its POS; a new engine, no saved seed rolls differently) */
    return 1;
}
static int morph_route_e_ok(const engine_t *e, const int8_t *o, uint32_t k, uint32_t stereo)
{
    mtag_t g = morph_tag(e, o, P_E0 + k, stereo);
    if (g.kind != MK_CONT || (g.flags & (MF_ZERO | MF_CAP | MF_RISE | MF_CEIL | MF_FLOOR)) || morph_pitchlike_e(e, o, k))
        return 0;
    if (e == &ENG_NOISE && k == 7u)
        return 0;                                       /* CRSH */
    if (e == &ENG_FM6 && k != 1u && k != 2u)
        return 0;                                       /* only FB and MLVL answer smoothly */
    return 1;
}
static void morph_add_routes(uint32_t *rs, const engine_t *e, const int8_t *o, int8_t *end, uint32_t amount, uint32_t stereo)
{
    uint32_t tries, k, i, n, active = 0;
    for (k = 0; k < NMSLOT; k++)
        active += end[MSLOT_ID(k)] && end[MSLOT_ID(k) + 1u] && end[MSLOT_ID(k) + 2u];
    for (tries = 0; tries < 2u && active < 4u; tries++) {
        uint8_t ss[8], dd[24];
        uint32_t ns = 0, nd = 0, s, d, q, lfo1 = end[P_LD_FLT] || end[P_LD_SHP] || end[P_LD_AMP], lfo2 = end[P_L2FLT] || end[P_L2SHP], m;
        int32_t a;
        if (mr_below(rs, 100u) >= 2u * amount)          /* (2 x AMOUNT % a try: at 20 %, ~0.8 new routes an end) */
            continue;
        for (k = 0; k < NMSLOT; k++) {
            uint32_t es = (uint32_t)end[MSLOT_ID(k)];
            if (end[MSLOT_ID(k) + 1u] && end[MSLOT_ID(k) + 2u]) {
                lfo1 |= es == MS_LFO;
                lfo2 |= es == MS_LFO2;
            }
        }
        for (s = MS_LFO; s < MS_N; s++)
            if (s == MS_LFO || s == MS_LFO2 || (s == MS_ENV && !e->ownenv) || s == MS_ENV2 || s == MS_VEL || s == MS_KEY ||
                s == MS_RAND)
                ss[ns++] = (uint8_t)s;
        s = ss[mr_below(rs, ns)];
        for (d = MD_CUT; d < MD_N_026; d++) {           /* (the older destinations: never a new route, as the sends) */
            if (d == MD_CUT || d == MD_SHP || d == MD_AMP) {
                if (!morph_resp(e, end, d))
                    continue;
            } else if (d == MD_PAN) {
                if (!stereo)
                    continue;
            } else if (MD_ENGINE(d)) {
                if (!morph_route_e_ok(e, o, d - MD_E1, stereo))
                    continue;
            } else if (d == MD_RATE || d == MD_DEPTH) {
                if (!lfo1 || morph_loop(s, d))
                    continue;
            } else if (d == MD_RATE2 || d == MD_DEPTH2) {
                if (!lfo2 || morph_loop(s, d))
                    continue;
            } else {
                continue;                               /* sends: not here */
            }
            for (q = 0; q < NMSLOT; q++)                /* (the same route twice: no) */
                if ((uint32_t)end[MSLOT_ID(q)] == s && (uint32_t)end[MSLOT_ID(q) + 1u] == d &&
                    end[MSLOT_ID(q) + 2u])
                    break;
            if (q == NMSLOT)
                dd[nd++] = (uint8_t)d;
        }
        if (!nd)
            continue;
        d = dd[mr_below(rs, nd)];
        m = 6u + mr_below(rs, 1u + amount * 18u / 100u);   /* 6 .. 24 (heard: CUT 6 is +-0.4 octave) */
        if (d == MD_CUT)
            m = m > 16u ? 16u : m;                      /* a cutoff: ~1 octave at most (a dead filter is no sound) .. */
        else if (d == MD_SHP)
            m = m > 20u ? 20u : m;
        a = (mr_below(rs, 2u) ? -(int32_t)m : (int32_t)m);
        if (a < 0 && !MS_BIPOLAR(s) && d == MD_CUT)
            a = -a;                                     /* .. and an envelope / VEL never closes it below the floor */
        for (i = 0, n = 0; i < NMSLOT; i++)
            if (!(end[MSLOT_ID(i)] && end[MSLOT_ID(i) + 1u] && end[MSLOT_ID(i) + 2u])) {
                n = i + 1u;
                break;
            }
        if (!n)
            break;
        k = n - 1u;
        end[MSLOT_ID(k)] = (int8_t)s;
        end[MSLOT_ID(k) + 1u] = (int8_t)d;
        end[MSLOT_ID(k) + 2u] = (int8_t)clamp(a, -64, 63);
        active++;
    }
}

/* ------------------------------------------------- FM6: the patch bytes (A) --- */
/* An FM6 sound is its patch (fm6_patch, 155 bytes), not t->p. The morph moves 65 of its bytes: per operator the four EG
 * rates and four EG levels and the output level OL (54), the pitch EG's rates and levels 1..3 (7), the LFO's speed, delay,
 * pitch depth and amp depth (4). The ends hold them (absolute, as the t->p ones), the blend goes into fm6_eff's copy of the
 * patch (eng_fm6.c fm6_sync, through fm6_morph), as live + (blend - base): the stored patch is never touched. Left out
 * (pitch-like or not fadable): algorithm, operator ratio / fine / detune / fixed-frequency mode, keyboard level and rate
 * scaling, sensitivities, LFO wave / sync, transpose. FB, MEG, MLVL, VMOD are the macros (t->p, tagged above) */
#define NFM 65u
static uint32_t fm_byte(uint32_t i)
{
    if (i < 54u)
        return (i / 9u) * FP_OP + ((i % 9u) < 4u ? FP_R1 + i % 9u : (i % 9u) < 8u ? FP_L1 + i % 9u - 4u : FP_OL);
    return i < 58u ? FP_PR1 + i - 54u : i < 61u ? FP_PL1 + i - 58u : FP_LFS + i - 61u;
}
typedef struct { uint8_t ex, zero, lo, rise, cap, pg; } fmtag_t;   /* lo: not below min(orig, lo); rise: at most rise above; cap: |offset|; pg: left by PITCH OFF (still draws) */
static fmtag_t fm_tag(uint32_t i, const uint8_t *bp, uint32_t car)
{
    fmtag_t g = {0, 0, 0, 99, 99, 0};
    uint32_t pitem = (i >= 54u && i < 61u) || i == 63u;   /* the pitch EG and the LFO's pitch depth (v2: pitch items) */
    if (mrc & MC_WILD) {
        /* no rule */
    } else if (i < 54u) {
        uint32_t j = i % 9u;
        if ((car >> (i / 9u)) & 1u) {                   /* a carrier: it must stay heard, and not much louder */
            if (j == 7u)
                g.ex = 1;                               /* L4: the rest level */
            else if (j == 0u || j == 3u)
                g.lo = 40;                              /* R1, R4: no endless attack or release (faster may be) */
            else if (j < 3u)
                g.cap = bp[(i / 9u) * 9u + 6u] < 80u ? 3 : 8;   /* R2, R3: how fast the body decays = its loudness where it
                                                         * decays (L3 under 80: a pluck's R2 +5 was -3 dB, +19 -9 dB) */
            else if (j < 7u) {
                g.lo = 60;                              /* L1 .. L3: the loudness of the note's body: +-1 (~0.75 dB; at 99,
                                                         * the usual, every move is down) */
                g.rise = g.cap = 1;
            } else {
                g.lo = 75;                              /* OL of a carrier: the loudness: +-2 steps (~1.5 dB) at most, either */
                g.rise = 2;                             /* way (a fixed AMOUNT move with "never louder" is always ~-14 dB;
                                                         * +-6 still left -5 dB on three carriers at 99). The timbre is the
                                                         * modulators' (+-12) */
                g.cap = 2;
            }
        } else if (j > 3u) {
            g.rise = g.cap = 12;                        /* a modulator's levels: brighter not without bounds; +-12 either way */
        }
    } else if (i < 61u) {
        /* (PITCH OFF leaves the pitch EG below: pitem. A test here read bp[FP_PL1..] = patch offsets 130..133 of this
         * 65-byte fm_byte-order copy, i.e. the next end's history: whether these items drew depended on it, so a seed
         * did not always give the same end. Gone: PITCH OFF they always draw (as nearly every time before)) */
        if (i >= 58u)
            g.cap = 8;                                  /* its levels: a few semitones at most */
    } else if (i == 63u) {
        g.zero = !(mrc & MC_PIT);                       /* the LFO's pitch depth (3a; PITCH ON lifts it) */
    } else if (i == 64u) {
        g.rise = 40;
    }
    if (pitem && !(mrc & MC_PIT)) {                     /* PITCH OFF: never touched, also in WILD */
        g.pg = !g.ex;
        g.ex = 1;
    }
    return g;
}
/* ROLL CHAINED: one step from the start bs (the end's bytes before this roll), the limits measured against the Original bo (lo, rise and the cap as a window
 * around it, as morph_cont), the start always inside; bs == bo: the roll of before */
static void morph_fm_roll(const uint8_t *bo, const uint8_t *bs, uint32_t car, uint8_t *end, uint32_t amount, uint32_t seed, uint32_t part)
{
    uint32_t rs = morph_state(seed, part + 4u), i;
    memcpy(end, bs, NFM);
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (i = 0; i < NFM; i++) {
        fmtag_t g = fm_tag(i, bs, car);
        int32_t v = bs[i] > 99 ? 99 : bs[i], o = bo[i] > 99 ? 99 : bo[i], maxoff = (int32_t)amount * 99 / 100, lo, hi;
        if (g.ex && !g.pg)
            continue;
        if (g.ex || (g.zero && !o)) {
            (void)xs32(&rs);                         /* (the draw it had) */
            continue;
        }
        if (maxoff > g.cap)
            maxoff = g.cap;
        lo = o < g.lo ? o : g.lo;
        hi = o + g.rise < 99 ? o + g.rise : 99;
        if (g.cap < 99) {                               /* (the cap: at most that far from the Original, as MF_CAP) */
            lo = lo > o - g.cap ? lo : o - g.cap;
            hi = hi < o + g.cap ? hi : o + g.cap;
        }
        lo = lo < v ? lo : v;                           /* (the start is always allowed) */
        hi = hi > v ? hi : v;
        end[i] = (uint8_t)morph_move(&rs, v, maxoff, lo, hi);   /* (the other way when blocked) */
    }
}

/* rule 4, simply: values moved back toward the original only (the AMOUNT bound holds) */
#define MORPH_CUT_DOWN 32                                /* a roll's net cutoff closing at most (morph_cut_steer) */
#define MORPH_UF_LO 45                                   /* the multimode filter: a low-pass / band-pass share never below this dial step (~1.3 kHz) ... */
#define MORPH_UF_HI 25                                   /* ... a high-pass / band-pass one never above this (~210 Hz); a pure band-pass up to MORPH_UF_BP1 */
#ifndef MORPH_UF_RESBP                                   /* (the retired record converter from version 7 to 8 defined the ceilings 40 and 60, to roll the End B that 1.0 rolled) */
#define MORPH_UF_RESBP 17                                /* the band-pass side: RES at most this (or the original's); audit P07: 17 has the damping 40 had under the linear RES law */
#endif
#define MORPH_UF_BP0 36                                  /* the band-pass side's CUT window */
#define MORPH_UF_BP1 50
#ifndef MORPH_UF_RES
#define MORPH_UF_RES 28                                  /* the multimode filter's RES: a roll never above max(original, this) (SMART); audit P07: 60's damping */
#endif
#define MORPH_RES_CEIL 108                               /* ANALOG RES: a roll never above max(original, this) (SMART) */
/* "no dead path" (morph_uf_open): a band-pass / high-pass end keeps its band where the notes are over the sweeps of ENV -> FLT and LFO -> FLT
 * (each moves the cutoff up to +-63; the LFO's counted half: it passes, a wah is no dead path): CUT + those inside the window wlo .. whi */
static int32_t morph_band_over(const int8_t *end, uint32_t cut, int32_t wlo, int32_t whi)   /* how far the sweeps leave the window (steps; 0 = inside) */
{
    int32_t ed = end[P_ED_FLT], e2 = end[P_E2FLT];      /* (ENV 2 DEST's FLT sweeps as ENV 1's; LFO 2's as LFO 1's) */
    int32_t lf = ((end[P_LD_FLT] < 0 ? -end[P_LD_FLT] : end[P_LD_FLT]) + (end[P_L2FLT] < 0 ? -end[P_L2FLT] : end[P_L2FLT])) >> 1;   /* (an LFO: half) */
    int32_t lo = end[cut] + (ed < 0 ? ed : 0) + (e2 < 0 ? e2 : 0) - lf, hi = end[cut] + (ed > 0 ? ed : 0) + (e2 > 0 ? e2 : 0) + lf;
    return (lo < wlo ? wlo - lo : 0) + (hi > whi ? hi - whi : 0);
}
/* ------------------------------------------------ loudness rules --- */
/* A SMART roll keeps the loudness near the Original's (tests/roll_loudness.c: at AMOUNT 20, 90 % of the rolls within +-4.5 dB,
 * 99 % within +-8 dB). Measured there, the big swings came from: the DIST insert switched on from 0 (its clipper and make-up,
 * ~-3 dB at any amount: a DIST from 0 rises only by the AMOUNT, up to its +40 limit), FM6 carriers' levels and decay rates (fm_tag),
 * the filter's net cutoff closing (CUT plus the envelopes' FLT depths), the sustain level and, on a sound that
 * decays, its decay time. The rules steer before they cap: a move that would push the loudness too far goes the other way
 * by as much (the move stays whole); only when that does not fit is it shortened. Tone parameters keep the full window.
 * The LFOs' -> FLT depths (LFO 1, LFO 2) move at most 32 steps (MT: at AMOUNT 100 a deep LFO trough, an ENV 2 sweep and a matrix route
 * together closed a pad to -26 dB for the first 0.6 s: tests/morph_test.c never silent) */
/* the net shift of the cutoff as the note's body hears it: CUT, and the ENV / ENV 2 -> FLT depths weighted toward their
 * peak (3/4 of the way from the sustain level: an onset gone dark is heard). Q7 */
static int morph_cut_route(const int8_t *o, const int8_t *x, uint32_t k)
{
    uint32_t id = MSLOT_ID(k);
    return o[id] && o[id] == x[id] && o[id + 1u] == MD_CUT && x[id + 1u] == MD_CUT && !MS_BIPOLAR((uint32_t)o[id]) &&
           !MS_PERF((uint32_t)o[id]);
}
static int32_t morph_cut_net(const int8_t *o, const int8_t *x, uint32_t cut)
{
    int32_t s1 = 96 + (x[P_SUS] >> 2), s2 = 96 + (x[P_E2SUS] >> 2), n, k;
    n = ((x[cut] - o[cut]) * 128) + (x[P_ED_FLT] - o[P_ED_FLT]) * s1 + (x[P_E2FLT] - o[P_E2FLT]) * s2;
    for (k = 0; k < (int32_t)NMSLOT; k++)                /* a route to CUT from a unipolar source (VEL, ENV, ..) the same at */
        if (morph_cut_route(o, x, (uint32_t)k))         /* both: its amount, at half (its mean) */
            n += (x[MSLOT_ID(k) + 2u] - o[MSLOT_ID(k) + 2u]) * 64;
    return n;
}
/* the low-pass's net cutoff shift kept within -win / 2 .. +win (win: the AMOUNT window, steps; closing costs loudness
 * faster than opening; closing never beyond MORPH_CUT_DOWN steps, ~2.3 octaves): the moves that push it out turn the other
 * way (the largest first), then are shortened. ft: the filter's type, 0 LP, 1 BP, 2 HP (the directions swap: a lower band
 * lets the note's body through), 3 notch (as LP); a band-pass within -win / 2 .. +win / 2 (lower is up to +12 dB on a
 * bell, higher as much quieter). A route to CUT from a unipolar source counts with its amount at half */
/* ROLL CHAINED: the net shift is still measured from the Original o (the loudness window stays around the saved sound); the moves are this roll's, from
 * the start st: they turn the other way about st and are shortened toward st (a start already outside the window is left as it is). st == o: as before */
static void morph_cut_steer(int8_t *end, const int8_t *o, const int8_t *st, uint32_t cut, int32_t win, int32_t ft)
{
    int32_t dn = win / 2 < MORPH_CUT_DOWN ? win / 2 : MORPH_CUT_DOWN, lo = -(dn << 7), hi = ft == 1 ? dn << 7 : win << 7;
    int32_t n, k, pass, ni = 3, sg = ft == 1 || ft == 2 ? -1 : 1;
    uint32_t id[3 + NMSLOT];
    id[0] = cut;
    id[1] = P_ED_FLT;
    id[2] = P_E2FLT;
    for (k = 0; k < (int32_t)NMSLOT; k++)
        if (morph_cut_route(o, end, (uint32_t)k))
            id[ni++] = MSLOT_ID(k) + 2u;
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < ni; k++) {
            int32_t best = -1, bm = 0, j;
            n = morph_cut_net(o, end, cut) * sg;
            if (n >= lo && n <= hi)
                return;
            for (j = 0; j < ni; j++) {                  /* the largest move pushing out (weighted as in the net); first */
                int32_t m = (end[id[j]] - st[id[j]]) * sg * (j ? (j < 3 ? 112 : 64) : 128), r = 2 * st[id[j]] - end[id[j]];
                if (!pass && (r < (j ? -64 : 0) || r > (j ? 63 : 127)))
                    continue;                           /* (only those that can turn: first) */
                if ((n < lo ? -m : m) > bm) {
                    bm = n < lo ? -m : m;
                    best = j;
                }
            }
            if (best < 0)
                break;
            if (!pass) {
                end[id[best]] = (int8_t)(2 * st[id[best]] - end[id[best]]);   /* the other way, as far */
            } else {                                    /* shortened toward the start until inside */
                while (end[id[best]] != st[id[best]]) {
                    end[id[best]] = (int8_t)(end[id[best]] + (st[id[best]] > end[id[best]] ? 1 : -1));
                    n = morph_cut_net(o, end, cut) * sg;
                    if (n >= lo && n <= hi)
                        return;
                }
            }
        }
}
/* the envelope's loudness: SUS within about -2 / +2 dB of the Original's (a level, not a tone); on a sound that decays
 * (SUS under 48), DEC within ~28 % of the AMOUNT window (its length is the body's loudness there: a pluck's DEC 1 s ->
 * 0.4 s is -4 dB) */
/* ROLL CHAINED: both windows stay around the Original o (the saved sound's loudness); a move turns the other way about the start st, and the start's own
 * value is always allowed (st == o: as before) */
static void morph_env_level(int8_t *end, const int8_t *o, const int8_t *st, uint32_t amount)
{
    int32_t s = o[P_SUS], lo = s - s / 5, hi = s + s / 4 + 2, d = (int32_t)amount * 127 / 450, v = st[P_SUS];
    int32_t dlo = o[P_DEC] - d, dhi = o[P_DEC] + d;
    lo = v < lo ? v : lo;
    hi = v > hi ? v : hi;
    if (s >= 24 && end[P_SUS] < lo)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] <= (hi < 127 ? hi : 127) ? 2 * v - end[P_SUS] : lo);
    if (end[P_SUS] > hi && hi < 127)
        end[P_SUS] = (int8_t)(2 * v - end[P_SUS] >= (s >= 24 ? lo : 0) ? 2 * v - end[P_SUS] : hi);
    dlo = st[P_DEC] < dlo ? st[P_DEC] : dlo;
    dhi = st[P_DEC] > dhi ? st[P_DEC] : dhi;
    if (s < 48 && d > 0 && (end[P_DEC] > dhi || end[P_DEC] < dlo))
        end[P_DEC] = (int8_t)(end[P_DEC] > dhi ? dhi : dlo);
}
/* the multimode filter's rolled CUT / RES / MODE / SLOPE (SMART and WILD): never silent or dead. The output is the low-pass, band-pass and
 * high-pass shares of the rolled MODE (voice.c uf_run: lw, bw, hw in 1/64); a share of at least a quarter needs its CUT where the content is:
 * band-pass share: CUT 30 .. 50 (~500 Hz .. 2 kHz) and SLOPE 12 dB, RES at most MORPH_UF_RESBP (a thin resonant slice otherwise); low-pass share
 * also CUT >= 45 (~1.3 kHz); high-pass share also CUT <= 40 (with a band-pass share) or <= 25 (~210 Hz, without one). So no kill zone, no closed end,
 * and the level stays within ~26 dB of the original's. The original's own CUT is kept where it is already beyond and its MODE is near (within 8).
 * RES never above max(original, MORPH_UF_RES), no self-oscillation level */
static void morph_uf_range(const int8_t *o, int32_t m, int32_t *lo, int32_t *hi, int32_t *bp)
{
    int32_t oc = o[P_FREEA];
    int32_t bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
    *lo = 0;
    *hi = UF_STEPS;
    *bp = bw >= 16;
    if (bw >= 16) {
        *lo = lw >= 16 ? MORPH_UF_LO : hw >= 16 ? 24 : MORPH_UF_BP0;
        *hi = hw >= 16 ? 30 : MORPH_UF_BP1;
    } else if (lw >= 16) {
        *lo = MORPH_UF_LO;
    } else if (hw >= 16) {
        *hi = MORPH_UF_HI;
    }
    if (m - o[P_FREEC] <= 8 && o[P_FREEC] - m <= 8) {
        *lo = oc < *lo ? oc : *lo;
        *hi = oc > *hi ? oc : *hi;
    }
}
/* ROLL CHAINED: o is the start (the end before this roll: MODE comes back toward the start's, CUT within AMOUNT of the start's, the start's own CUT kept as the
 * Original's was); org the Original, for the RES ceilings only (never above max(Original, start, the ceiling)). o == org: the plain roll */
static void morph_uf_safe(const int8_t *o, const int8_t *org, int8_t *end, uint32_t amount)
{
    int32_t m = end[P_FREEC], c = end[P_FREEA], oc = o[P_FREEA], lo, hi, bp, cc, lim = (int32_t)amount * UF_STEPS / 100, it;
    int32_t rq = org[P_FREEB] > o[P_FREEB] ? org[P_FREEB] : o[P_FREEB];   /* (the RES the ceilings allow) */
    for (it = 0; it < 64; it++) {                         /* MODE comes back toward the original's until the CUT it needs is within AMOUNT of the original's */
        morph_uf_range(o, m, &lo, &hi, &bp);
        cc = c < lo ? lo : c > hi ? hi : c;
        if (((cc - oc <= lim && oc - cc <= lim) && !(bp && o[P_FREED] == 2 && !(mrc & MC_WILD))) || m == o[P_FREEC])   /* (SMART never changes SLOPE: a 24 dB original is not rolled into a band-pass, which would need 12 dB) */
            break;
        m += m < o[P_FREEC] ? 2 : -2;
        if ((m - o[P_FREEC]) * (end[P_FREEC] - o[P_FREEC]) < 0)
            m = o[P_FREEC];
    }
    end[P_FREEC] = (int8_t)m;
    morph_uf_range(o, m, &lo, &hi, &bp);
    end[P_FREEA] = (int8_t)(c < lo ? lo : c > hi ? hi : c);
    if (bp) {
        if (mrc & MC_WILD)                              /* (SMART: SLOPE stays the original's, a switch; a 24 dB original does not get here unless it is itself a band-pass) */
            end[P_FREED] = 1;
        if (end[P_FREEB] > MORPH_UF_RESBP && end[P_FREEB] > rq)
            end[P_FREEB] = (int8_t)(rq > MORPH_UF_RESBP ? rq : MORPH_UF_RESBP);
    }
    if (end[P_FREEB] > (rq > MORPH_UF_RES ? rq : MORPH_UF_RES))
        end[P_FREEB] = (int8_t)(rq > MORPH_UF_RES ? rq : MORPH_UF_RES);
}
/* "no dead path" on the multimode filter: a band-pass or high-pass share keeps its band where the notes
 * are over the sweeps of ENV 1 / ENV 2 / LFO -> FLT (dial steps: a depth of 58 moves the cutoff 58 steps, 7 octaves: the band left the sound). The depths go back toward the original's, then CUT
 * (inside morph_uf_safe's window again). A sine or triangle source has no harmonics above the note: its window is the lower one */
static void morph_uf_open(const int8_t *o, int8_t *end, const engine_t *e)
{
    static const uint8_t DEP[4] = {P_ED_FLT, P_E2FLT, P_LD_FLT, P_L2FLT};
    int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, hw = m > 64 ? (m - 64) * 64 / 63 : 0, wlo, whi, k, over;
    uint32_t tried = 0;
    int sine = e == &ENG_ANALOG && (end[P_E0] == 2 || end[P_E0] == 3);   /* (WAVE 2 TRI, 3 SIN: eng_analog.c N_ANALOG_WAVE) */
    if (bw < 16 && hw < 16)
        return;
    wlo = bw >= 16 && hw < 16 ? MORPH_UF_BP0 - 6 : -255;
    whi = bw >= 16 ? (sine ? MORPH_UF_BP1 : MORPH_UF_BP1 + 10) : MORPH_UF_HI + 15;
    {                                                   /* the window the Original's own depths leave at this CUT (a roll that moved MODE to a band-pass share may find even those outside it: then the depths may stay as long as they are no worse) */
        int8_t mine[4];
        for (k = 0; k < 4; k++) {
            mine[k] = end[DEP[k]];
            end[DEP[k]] = o[DEP[k]];
        }
        over = morph_band_over(end, P_FREEA, wlo, whi);
        for (k = 0; k < 4; k++)
            end[DEP[k]] = mine[k];
    }
    while (morph_band_over(end, P_FREEA, wlo, whi) > over) {    /* The four depths go back TOGETHER, one step at a time, the one that moved the most first (ties: the order of DEP).
                                                         * Not each all the way back to the Original before the next is touched: a part of the way is often enough, and the LFO 1 depth (third in the list) would be sent home
                                                         * whenever an ENV 2 or LFO 2 depth rolled far. A depth that would only be
                                                         * allowed with a smaller sweep first goes the other way by as much (the roll's own rule for a move that leaves its interval), as the Original is the sweep that is
                                                         * allowed, so the End differs from it whenever the window has room on the other side */
        int32_t best = -1, far = 0, v, mv;
        for (k = 0; k < 4; k++) {
            int32_t d = end[DEP[k]] - o[DEP[k]];
            d = d < 0 ? -d : d;
            if (d > far) {
                far = d;
                best = k;
            }
        }
        if (best < 0)
            break;
        v = end[DEP[best]];
        mv = 2 * o[DEP[best]] - v;
        if (!(tried >> best & 1u) && mv >= TP[DEP[best]].min && mv <= TP[DEP[best]].max) {
            tried |= 1u << best;
            end[DEP[best]] = (int8_t)mv;
            if (morph_band_over(end, P_FREEA, wlo, whi) <= over)
                break;
            end[DEP[best]] = (int8_t)v;
        }
        end[DEP[best]] = (int8_t)(v + (o[DEP[best]] > v ? 1 : -1));
    }
}
/* ROLL CHAINED: o the Original (the windows of the loudness rules), st the start (this roll's moves, the sides a value stays on; st == o: as before) */
static void morph_rules(const engine_t *e, const int8_t *o, const int8_t *st, int8_t *end, uint32_t amount)
{
    int32_t win = (int32_t)amount * 127 / 100;
    morph_env_level(end, o, st, amount);
    if (e == &ENG_ANALOG) {                             /* its cutoff steering (morph_cut_steer, with ENV 1 / ENV 2 / matrix routes to CUT): filter 1 closed by a rolled ENV -> FLT depth and a lower CUT would
                                                         * silence the sound. Steered on filter 1's CUT with filter 1's MODE as the type (morph_uf_safe then keeps its windows) */
        int32_t m = end[P_FREEC], bw = m <= 64 ? m : (127 - m) * 64 / 63, lw = m < 64 ? 64 - m : 0, hw = m > 64 ? (m - 64) * 64 / 63 : 0;
        morph_cut_steer(end, o, st, P_FREEA, win, bw >= lw && bw >= hw && bw >= 16 ? 1 : hw > lw ? 2 : 0);
    }
}

/* There is no wake-up coin (rule 3g): SMART rolls every smooth value also from 0.
 * What keeps a value at 0: the TWIN values while TYPE is OFF, a matrix amount of 0, a DUCK or INSERT that is off. The multimode filter has no bypass guards */

/* The five ids the TWIN FILTER uses (RES 2 25, DRIVE 26, TYPE 43, CUTOFF 2 106, BLEND 101) keep the draws the tags of their earlier use (ROOT and SCALE, ALLOC, the DUCK NOTE, ANALOG's filter TYPE) made on the roll's stream, so every other id of a stored seed rolls the End B it did (a patch's saved End B is regenerated from its seed): ROOT and SCALE (a pitch item) a step only
 * with PITCH on, ALLOC (a hard switch) only in WILD, ANALOG's TYPE (a fade) on ANALOG in both, the DUCK NOTE (never) none; a step is a coin, then, when it comes up, a second draw for the
 * other value. Their new values roll from a stream of their own (morph_roll_pure rsx) */
static void morph_old_draw(uint32_t *r, const engine_t *e, uint32_t id, uint32_t amount)
{
    uint32_t step = id == P_RES2 || id == P_DRV2 ? (mrc & MC_PIT) : id == P_TWTYPE ? (mrc & MC_WILD) : id == P_BLEND ? e == &ENG_ANALOG : 0u;
    if (step && mr_below(r, 100u) < amount)
        (void)xs32(r);
}

/* The TWIN FILTER's five ids and the extension slots (ext.h) roll from a stream of their own (part + 40), in id order and then slot order, after every other value: the draws of every
 * other id do not change. A value rolls by its tag (morph_tag: continuous, or a switch that flips in WILD only); TYPE never to OFF nor, on WAVE and PHYS, to COMB */
/* ROLL CHAINED: o the tags (morph_roll_full tv), st the start the values step from, org the Original (morph_cont's limits) */
static void morph_twin_roll(const int8_t *o, const int8_t *st, const int8_t *org, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed, uint32_t part)
{
    static const uint8_t TWI[5] = {P_RES2, P_DRV2, P_TWTYPE, P_BLEND, P_CUT2};
    uint32_t rsx = morph_state(seed, part + 40u), k, comb = end[P_TWTYPE] == TT_COMB;
    for (k = 0; k < 5u + X_L2BLD + 1u; k++) {      /* (X15 .. X24 come after X14: the draws of every value before them do not move) */
        uint32_t id = k < 5u ? TWI[k] : XW_BASE + k - 5u;
        mtag_t g = morph_tag(e, o, id, 1);
        const param_desc_t *pd = morph_desc(e, id);
        if (g.kind == MK_CONT) {
            end[id] = (int8_t)morph_cont(&rsx, g, pd, st[id], org[id], amount);
        } else if (g.kind == MK_STEP) {
            if (mr_below(&rsx, 100u) < amount)
                end[id] = (int8_t)(id == P_TWTYPE ? morph_other(&rsx, TT_LP, (e == &ENG_WAVE || e == &ENG_PHYS || e == &ENG_GROUND || e == &ENG_ATMOS ? TT_LADDER : TT_COMB) + 1, st[id])
                                                  : morph_other(&rsx, pd->min, pd->max + 1, st[id]));
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)xs32(&rsx);
        }
    }
    comb = end[P_TWTYPE] == TT_COMB;                    /* each value in the range of its meaning at this end (CUTOFF 2: OFFSET / CUTOFF / TUNE, RES 2: RES / FDBK) */
    if (end[P_CUT2] != st[P_CUT2])
        end[P_CUT2] = (int8_t)clamp(end[P_CUT2], comb ? -24 : end[XW_BASE + X_LINK] ? -TW_OFF_MAX : 0, comb ? 24 : end[XW_BASE + X_LINK] ? TW_OFF_MAX : UF_STEPS);
    if (end[P_RES2] != st[P_RES2])
        end[P_RES2] = (int8_t)clamp(end[P_RES2], comb ? -64 : 0, comb ? 63 : 127);
}
/* SMART's safety rules for filter 2 (TWIN_FILTER_DESIGN 3.3, the multimode filter's morph_uf_range / ANALOG's resonance rule): RES 2 above 100 is never rolled with more DRIVE; no dead cutoff 2: the
 * cutoff it works at (filter 1's, plus OFFSET, with LINK on; CUTOFF 2 itself with LINK off) stays where the type is heard: a low-pass or LADDER at or above min(the original's, MORPH_UF_LO), a
 * high-pass at or below max(the original's, MORPH_UF_HI), a band-pass within min .. max of its own and MORPH_UF_BP0 .. MORPH_UF_BP1. CUTOFF 2 itself moves the least that is needed (filter 1's own
 * end has its rules). DRIVE's "never far above the original" is the tag (MF_RISE). A notch (never silent) and COMB (TUNE follows the key) have no window. TYPE OFF: nothing */
/* the cutoff 2 filter 2 works at in r (dial steps) */
static int32_t morph_twin_eff(const int8_t *r)
{
    int32_t bo = r[XW_BASE + X_LINK] ? r[P_FREEA] : 0;
    return bo + (r[XW_BASE + X_LINK] ? TW_OFF_STEPS(clamp(r[P_CUT2], -TW_OFF_MAX, TW_OFF_MAX)) : r[P_CUT2]);
}
/* ROLL CHAINED: the resonance-against-drive rule is this roll's (from the start st: a roll that lifts RES 2 above max(start's, 100) does not lift DRIVE above the
 * start's); the cutoff windows let the Original o's and the start's own cutoff stay (st == o: as before) */
static void morph_twin_rules(const int8_t *o, const int8_t *st, int8_t *end)
{
    int32_t ty = end[P_TWTYPE], link = end[XW_BASE + X_LINK], be = link ? end[P_FREEA] : 0, eo = morph_twin_eff(o), es = morph_twin_eff(st), lo = -255, hi = 255, c, cd;   /* (1.0: with LINK on CUTOFF 2 is whole semitones, the window is in dial steps) */
    int32_t el = eo < es ? eo : es, eh = eo > es ? eo : es;
    if (ty <= TT_OFF)
        return;
    if (ty != TT_COMB && end[P_RES2] > (st[P_RES2] > 100 ? st[P_RES2] : 100) && end[P_DRV2] > st[P_DRV2])
        end[P_DRV2] = st[P_DRV2];
    if (ty == TT_LP || ty == TT_LADDER)
        lo = el < MORPH_UF_LO ? el : MORPH_UF_LO;
    else if (ty == TT_HP)
        hi = eh > MORPH_UF_HI ? eh : MORPH_UF_HI;
    else if (ty == TT_BP) {
        lo = el < MORPH_UF_BP0 ? el : MORPH_UF_BP0;
        hi = eh > MORPH_UF_BP1 ? eh : MORPH_UF_BP1;
    } else
        return;
    c = end[P_CUT2];
    cd = link ? TW_OFF_STEPS(clamp(c, -TW_OFF_MAX, TW_OFF_MAX)) : c;
    if (cd + be < lo)
        c = link ? TW_STEPS_OFF(lo - be) : lo - be;
    else if (cd + be > hi)
        c = link ? TW_STEPS_OFF(hi - be) : hi - be;
    end[P_CUT2] = (int8_t)clamp(c, link ? -TW_OFF_MAX : 0, link ? TW_OFF_MAX : UF_STEPS);
}

/* an end from the start st, one step (ROLL CHAINED: st is the end's sound before this roll; the Original itself on a first roll), with the
 * Original org (EXT_P_LEN values of the part: the ids, a gap at 127, the extension slots; its engine e): AMOUNT 0..100 (the size of the one step), seed 1..65535,
 * the part (its own stream), stereo: STEREO mode. What reads which: the values step from st; the tags read st's modes (o below: the
 * tag view) but the Original's on / off locks (DUCK DEPTH, INSERT TYPE, TWIN TYPE); every zero lock (a matrix amount, MF_ZERO, ARP off, the pitch draws) is a
 * zero of the Original; the limits of the tags (MF_CAP, MF_FLOOR, MF_CEIL, MF_RISE) and the loudness rules' windows stay around the Original; the moves of a
 * rule (the other way, back toward) and the sides a value keeps are the start's. Pure: the same arguments give the same end; st == org: the roll of before */
#include "morph_music.c"         /* TIDE hook (H4): MUSICAL MORPH (MC_MUSIC) */
#include "morph_fm_shape.c"      /* .. FM6's SHAPE coordinate */
static void morph_roll_step(const int8_t *org, const int8_t *st, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    uint32_t rs = morph_state(seed, part), rs2 = morph_state(seed, part + 8u), rs3 = morph_state(seed, part + 16u), rs5 = morph_state(seed, part + 32u), rs6 = morph_state(seed, part + 48u), id;
    int8_t tv[EXT_P_LEN];                                /* the tag view: the start, with the Original's on / off locks */
    const int8_t *o = tv;
    for (id = 0; id < EXT_P_LEN; id++)
        end[id] = tv[id] = st[id];
    tv[P_DKDEP] = org[P_DKDEP];                          /* (SMART: a ducker off in the saved patch stays off, one a roll turned to 0 rolls again) */
    tv[P_ITYPE] = org[P_ITYPE];                          /* (SMART: an INSERT off in the saved patch: its values stay) */
    tv[P_TWTYPE] = org[P_TWTYPE] ? st[P_TWTYPE] : org[P_TWTYPE];   /* (TWIN TYPE OFF in the saved patch: never switched on, its values held) */
    if (!amount)
        return;
    amount = amount > 100u ? 100u : amount;
    for (id = 0; id < P_COUNT; id++) {
        mtag_t g = morph_tag(e, o, id, stereo);
        const param_desc_t *pd = (e == &ENG_WAVE && (id == P_E6 || id == P_E4 || id == P_E7)) || (e == &ENG_ANALOG && (id == P_E5 || id == P_E7)) ? &MORPH_E7_OLD : e == &ENG_FM6 && id == P_E7 ? &MORPH_FS_OLD : e == &ENG_ANALOG && id == P_E0 ? &MORPH_AW_OLD : id == P_LWAVE || id == P_L2WAVE ? &MORPH_LW_OLD : morph_desc(e, id);
        uint32_t *r = id >= P_E2FLT && id <= P_L2SHP ? &rs2 : &rs;   /* (ENV 2 / LFO 2 DEST: their own stream, so a seed of
                                                                       * before draws every other value as it did) */
        if (MORPH_OLD(id)) {                             /* the TWIN FILTER's ids: the draws they had (task 3 rolls their new values) */
            morph_old_draw(r, e, id, amount);
            continue;
        }
        if (id == P_KTRK) {                              /* KEY TRK, on a stream of its own (morph_tag) */
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs5, g, pd, st[id], org[id], amount);
            continue;
        }
        if (id >= P_FREEA && id <= P_FREED && e->ufilt) {   /* the filter's CUT, RES, MODE, SLOPE: rs3 (so a stored seed draws every */
            if (id == P_FREED)                           /* other value as it did); the SLICER's draws they had stay on rs */
                (void)xs32(r);
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)xs32(r);
            if (g.kind == MK_CONT)
                end[id] = (int8_t)morph_cont(&rs3, g, pd, st[id], org[id], amount);
            else if (g.kind == MK_FADE && mr_below(&rs3, 100u) < amount) {
                int32_t v = morph_other(&rs3, pd->min, pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: SLOPE is a switch, the draws are made and the start's stays) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_CONT) {
            int32_t v = morph_cont(r, g, pd, st[id], org[id], amount);   /* (MF_SW: a pitch item SMART leaves: its depths always, a zero of the others (the lift): drawn, not set) */
            if (!(g.flags & MF_SW) || (org[id] && id != P_ED_PIT && id != P_LD_PIT && id != P_L2PIT))
                end[id] = (int8_t)v;
        } else if (g.kind == MK_FADE) {
            if (mr_below(r, 100u) < amount) {
                int32_t v = morph_other(r, 0, (g.flags & MF_NFADE) ? g.lim : pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: an engine's choice is a switch: drawn, not set) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_EX && (g.flags & MF_DRAW)) {
            (void)xs32(r);                           /* (a pitch item PITCH OFF leaves alone: its draw) */
        } else if (g.kind == MK_EX && (g.flags & MF_GONE)) {   /* the SLICER's ids with no card: their draws, nothing set */
            if (g.lim)
                (void)xs32(r);                       /* DEPTH (continuous): its move, SMART and WILD */
            else if ((mrc & MC_WILD) && mr_below(r, 100u) < amount)
                (void)xs32(r);                       /* SLCR PAT RATE (WILD: a switch that flips, the pick's draw) */
        } else if (g.kind == MK_STEP) {                 /* v2: a choice that flips (WILD, PITCH, ARP) */
            if (mr_below(r, 100u) < amount && !(id == P_AMODE && (!org[id] || TIDE_AMODE_KEEP(org[id])))) {   /* (an arp that is off in the saved patch stays off; TIDE hook: SEQ too) */
                int32_t v = morph_other(r, id == P_AMODE ? 1 : pd->min, id == P_AMODE ? TIDE_AMODE_END(pd->max + 1) : pd->max + 1, st[id]);
                if (!(g.flags & MF_SW))                  /* (SMART: ARP MODE, RATE and OCTAVES and the whole-number pitch values are switches: drawn, not set) */
                    end[id] = (int8_t)v;
            }
        } else if (g.kind == MK_SLOT && id >= P_M1SRC && (id - P_M1SRC) % 3u == 0u) {
            morph_slot(&rs, &rs6, e, o, st, org, end, (id - P_M1SRC) / 3u, amount, stereo);
        }
    }
    /* (no bypass guard holds the depths of ENV, ENV 2, LFO 1 and LFO 2 to MULTI CUTOFF at 0 while the Original's filter is bypassed: the filter is bypassed only in the editor's test bypass, which rolls too) */
    end[P_TRIM] = org[P_TRIM];                            /* the PATCH TRIM never moves (a morph keeps the sound's loudness; the MIXER level, P_LEVEL, is T_NEV). Its table
                                                         * entry and draw are those of the legacy DUCK HOLD (never read, value never moved), so the streams of stored seeds
                                                         * (a patch's saved End B) stay */
    if (mrc & MC_WILD)                                  /* SMART adds no route */
        morph_add_routes(&rs, e, o, end, amount, stereo);
    if (!(mrc & MC_WILD))
        morph_rules(e, org, st, end, amount);                 /* (WILD: no dead-filter, resonance, tone or loudness rule) */
    if (e->ufilt)
        morph_uf_safe(st, org, end, amount);                 /* (the multimode filter, SMART and WILD: never a silent or dead combination) */
    if (e == &ENG_ANALOG && !(mrc & MC_WILD))
        morph_uf_open(st, end, e);
    morph_twin_roll(o, st, org, end, e, amount, seed, part);     /* the TWIN FILTER's, the sub's and CYCLE's values: their own stream, after everything else */
    if (!(mrc & MC_WILD))
        morph_twin_rules(org, st, end);
}
/* an end from the Original o itself (the roll of before ROLL CHAINED; the tests' and the re-makes' one) */
static void morph_roll_full(const int8_t *o, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed, uint32_t part, uint32_t stereo)
{
    morph_roll_step(o, o, end, e, amount, seed, part, stereo);
}
/* the ids only (P_COUNT values in and out; the extension slots at their defaults): the roll of the values every store has, the one the tests of the plain ids use */
static void morph_roll_pure(const int8_t *o, int8_t *end, const engine_t *e, uint32_t amount, uint32_t seed,
                            uint32_t part, uint32_t stereo)
{
    int8_t of[EXT_P_LEN], ef[EXT_P_LEN];
    uint32_t k;
    memcpy(of, o, P_COUNT);
    of[P_COUNT] = 0;
    for (k = 0; k < NX; k++)
        of[XW_BASE + k] = (int8_t)XTP[k].def;
    morph_roll_full(of, ef, e, amount, seed, part, stereo);
    memcpy(end, ef, P_COUNT);
}
