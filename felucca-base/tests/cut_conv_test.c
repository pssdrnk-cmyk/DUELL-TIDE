/* SPDX-License-Identifier: GPL-3.0-only */
/* b22: the sounds of an engine that was cut (core.h ENGI_CUT_MASK) are converted as they load (firmware/src/engconv.c). The records are the ones the firmware that still had the engine
 * stored (tests/cut_conv_fixture.h, made by tests/cut_conv_gen.c), each with the loudness that firmware gave it. For each cut engine:
 *   patches   the part plays a kept engine, it sounds, within 3 LU of the original (5 where the sound itself cannot follow: filter 2's COMB on WAVE, LOFI's SWEEP) and without a click at the start; the lists, the editor's values and the load agree on
 *             the engine; End B is there and sounds; the stored bytes are the same after it all, and after a rename only the name differs
 *   multi     the converted part 1 with its locks (each on a value of the new engine, the common ones as they were), part 2 untouched, the stored bytes untouched
 *   project   the same part out of a stored project
 *   stars     a starred factory sound of the engine is starred where it is now
 * Env: CUT_LIST=1 a line a sound; CUT_WAV=dir each render as raw int16 stereo. */
#define PATCH_TEST_MAIN patch_main_unused
#include "patch_test.c"
#include "cut_conv.h"
#include "cut_conv_fixture.h"

static uint32_t cc_bad, cc_checks;
#define CK(c, ...) do { cc_checks++; if (!(c)) { cc_bad++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int kept(uint32_t e) { return e < NENGINES && !ENGI_CUT(e) && !ENGI_RETIRED(e); }
static uint8_t raw0[800], raw1[800];
static int16_t vals[EXT_P_LEN];

static void values_ok(const track_t *t, const char *tag)      /* each value of the part inside its range on the engine it plays */
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = param_desc_of(t->eng_req, i);
        if (mbv_wid(i))
            CK(t->p[i] >= d->min && t->p[i] <= d->max, "%s: value %u is %d (%d..%d)", tag, i, t->p[i], d->min, d->max);
    }
}
/* the part's End B against the stored block, read here with the old engine's ranges: every value the engines have in common (and no row of the table writes) as it was stored; the
 * engine's own eight what the table makes of the stored ones */
static uint32_t cc_endbs;
static void cc_endb(const cc_case_t *c)
{
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    int16_t v[EXT_P_LEN], x[EXT_P_LEN];
    uint32_t i, k, n = pt_mb_copy(5u, bv);
    if (!n)
        return;
    cc_endbs++;
    pt_wide(CC_REC + c->at, vals);
    for (i = 0; i < EXT_P_LEN; i++)
        e[i] = mbv_wid(i) ? (int8_t)vals[i] : 0;
    morph_bv_get(c->eng, bv, e);
    morph_effective_x(0, 1u, v);
    for (i = 0; i < EXT_P_LEN; i++) {
        for (k = 0; k < NELEM(EC) && (EC[k].op < EC_AT || EC[k].to != i); k++)
            ;
        if (k == NELEM(EC) && mbv_wid(i) && !mbv_never(i) && (i < P_E0 || i > P_E7) && (i < P_M1SRC || i > P_M8AMT) && trk[0].p[i] == vals[i])   /* (not the arp, which every load sets) */
            CK(v[i] == e[i], "%s: End B's value %u (%s) is %d, stored %d; the Original %d", c->tag, i, param_desc_of(0, i)->label, v[i], e[i], trk[0].p[i]);
    }
    for (i = 0; i < EXT_P_LEN; i++)
        ec_a[i] = mbv_wid(i) ? (int8_t)vals[i] : 0;
    ec_run(c->eng, e, x);
    for (i = P_E0; i <= P_E7; i++)
        CK(v[i] == x[i], "%s: End B's EDIT %u is %d, by the table %d", c->tag, i - P_E0 + 1u, v[i], x[i]);
}
static void patches(void)
{
    uint32_t i, j, n;
    int32_t out[2 * CTL];
    for (i = 0; i < NELEM(CC_CASES); i++) {
        const cc_case_t *c = &CC_CASES[i];
        char fn[300];
        cc_t r;
        double was = c->lufs / 10.0, far = !strncmp(c->tag, "COMB", 4) || !strncmp(c->tag, "SWP", 3) ? 5.0 : 3.0;
        uint32_t e;
        if (!ENGI_CUT(c->eng))
            continue;
        CK(up_put_raw(5u, CC_REC + c->at, c->len) == 0, "%s: the record is not taken", c->tag);
        power_cycle();
        song.sel = 0;
        e = up_engine(5u);
        CK(kept(e), "%s: the list says engine %u", c->tag, e);
        CK(up_rec(5u)->engine == e, "%s: the list's engine %u, the record's %u", c->tag, e, up_rec(5u)->engine);
        up_values(up_rec(5u), vals);
        CK(sl_load(5u) == 1, "%s: does not load", c->tag);
        for (j = 0; j < 8u; j++)
            frame();
        CK(trk[0].eng_req == e, "%s: plays engine %u, the list says %u", c->tag, trk[0].eng_req, e);
        for (j = 0; j < P_COUNT; j++)
            if (mbv_wid(j) && !mbv_never(j) && j != P_LEVEL && (j < P_M1SRC || j > P_M8AMT))   /* (the matrix: a load closes its gaps and offers the ready routes, mod.c) */
                CK(trk[0].p[j] == vals[j], "%s: value %u loads as %d, the editor sees %d", c->tag, j, trk[0].p[j], vals[j]);
        values_ok(&trk[0], c->tag);
        CK(XV(&trk[0], X_FAR) == 0, "%s: plays at DISTANCE %d", c->tag, XV(&trk[0], X_FAR));
        CK(!(trk[0].p[P_ED_FLT] | trk[0].p[P_E2SHP] | trk[0].p[P_L2PIT] | trk[0].p[P_L2FLT] | trk[0].p[P_L2SHP]), "%s: a depth stays where nothing reads it (no free matrix slot at the load: mod.c mod_legacy_move)", c->tag);
        if (getenv("CUT_WAV")) {
            snprintf(fn, sizeof fn, "%s/%u_%03u.raw", getenv("CUT_WAV"), c->eng, i);
            cc_wav = fn;
        }
        r = cc_render();
        cc_wav = 0;
        if (getenv("CUT_LIST")) {
            printf("%-12s -> %-6s E", c->tag, ENGINES[e]->name);
            for (j = 0; j < 8u; j++)
                printf(" %d", trk[0].p[P_E0 + j]);
            printf("  TRIM %d | LUFS %.1f was %.1f d %+.1f | start %.1f was %.1f\n", trk[0].p[P_TRIM], r.lufs, was, r.lufs - was, r.start - r.peak, (c->start - c->peak) / 10.0);
        }
        CK(r.lufs > -50.0, "%s: silent (%.1f LUFS)", c->tag, r.lufs);
        CK(fabs(r.lufs - was) <= far, "%s: %.1f LUFS, it was %.1f", c->tag, r.lufs, was);
        /* (a click: the first 6 ms stand out of the note more than they did, and are louder than they were: ICE STAB's lower peak alone is none) */
        CK(r.start - r.peak <= (c->start - c->peak) / 10.0 + 3.0 || r.start <= r.peak - 2.0 || r.start <= c->start / 10.0 + 2.0, "%s: a click: the first 6 ms at %.1f dB, the note's peak %.1f (it was %.1f and %.1f)", c->tag, r.start, r.peak,
           c->start / 10.0, c->peak / 10.0);
        CK(r.tail < r.peak - 12.0 || r.tail < -20.0, "%s: it does not end (%.1f dB)", c->tag, r.tail);
        /* End B: ready, and it sounds */
        for (j = 0; j < 16u; j++)
            mix_block(out, CTL);
        CK(morph_ready(0), "%s: no End B", c->tag);
        cc_endb(c);
        n = up_raw_get(5u, raw1);
        CK(n == c->len && !memcmp(raw1, CC_REC + c->at, n), "%s: the stored bytes changed", c->tag);
        if (!(i % 7u)) {                                /* a rename writes the name and converts nothing */
            uint32_t d = 0;
            power_cycle();
            up_rename_cat(5u, "NEW NAME", 0);
            n = up_raw_get(5u, raw1);
            CK(n == c->len && raw1[5] == c->eng, "%s: a rename converted the record", c->tag);
            for (j = 0; j < n && n == c->len; j++)
                d += raw1[j] != CC_REC[c->at + j] && (j < 7u || j >= 19u) && j > 4u;
            CK(d == 0, "%s: a rename changed %u other bytes", c->tag, d);
        }
    }
}
static uint32_t locks_ok(uint32_t part, const char *tag)     /* the locks of a part: how many are on an engine's own value; each one inside its range */
{
    uint32_t i, n = 0;
    for (i = 0; i < motion.count; i++) {
        const motion_event_t *ev = &motion.event[i];
        uint32_t id = MOTION_TID(ev);
        const param_desc_t *d = param_desc_of(trk[part].eng_req, id);
        if (MOTION_TRK(ev) != part)
            continue;
        CK(ev->value >= d->min && ev->value <= d->max && motion_param(id), "%s: a lock on %u at %d (%d..%d)", tag, id, ev->value, d->min, d->max);
        n += id >= P_E0 && id <= P_E7;
    }
    return n;
}
/* what the locks of the fixture's multis become (step k: the old engine's K(k + 1) at the middle of its range): eng, step, the new id, the value; -1: no lock there */
static const struct { uint8_t eng, step, id; int16_t v; } LOCKS[] = {
    {2, 0, P_E0, -1}, {2, 1, P_E1, -1}, {2, 2, P_E2, 26}, {2, 4, P_E5, 63},    /* PHASE, a SAW: DCW 63 is WARP 26 (DTN is DETUNE) .. */
    {2, 3, P_E3, -1}, {2, 5, P_E4, -1},                  /* .. ENV (a route now) and LINE have no knob there */
    {3, 2, P_E4, 79}, {3, 2, P_E2, -1},                  /* LOFI, a PLS sound: PULSE WIDTH 63 is ANALOG's PWM width .. */
    {3, 4, P_E4, -1}, {3, 5, P_E5, -1}, {3, 6, P_E6, -1},    /* .. SWP, VIB and ARP have no knob there */
    {3, 7, P_FREEA, 66},                                 /* .. TONE 63 is a cutoff of 69, but this sound has 66: the lower one */
    {5, 0, P_E1, 63}, {5, 1, P_E1, 63}, {5, 4, P_FREEA, 55},    /* VOICE, a TALK sound: both vowels are WAVE's POSITION, BUZZ 63 a cutoff of 55 .. */
    {5, 2, P_E1, -1}, {5, 3, P_E1, -1}, {5, 6, P_FREEB, -1}, {5, 7, P_E7, -1},    /* .. TALK, SHIFT, Q and RAND have no knob there */
    {6, 0, P_E0, -1}, {6, 1, P_E7, 0}, {6, 2, P_E7, -1},     /* TRIO, a SAW SYNC sound: INT2 is OSC 2's INTERVAL; the set, INT3 .. */
    {6, 3, P_E1, -1}, {6, 7, P_E4, -1},                      /* .. DTN (DETUNE is the sync interval there) and PW do nothing in it */
};
static void multis(void)
{
    uint32_t c, i, o, h, len, cut, e;
    static project_store_t st;
    static project_t q;
    int16_t v;
    for (c = 0; c < NELEM(CC_MULTIS); c++) {
        const uint32_t was = CC_MULTIS[c].eng, slot = 4u;
        const uint8_t *r;
        char tag[20];
        cc_t s;
        if (!ENGI_CUT(was))
            continue;
        snprintf(tag, sizeof tag, "multi of %u", was);
        o = slot / 2u, h = slot & 1u;
        mu_obj_read(o);
        len = mu_put_rec(h, 1, &cut, CC_REC + CC_MULTIS[c].at, CC_MULTIS[c].len);
        CK(mu_obj_write(o, len) == 0, "%s: not written", tag);
        power_cycle();
        project_load(slot);
        for (i = 0; i < 8u; i++)
            frame();
        e = trk[0].eng_req;
        CK(kept(e), "%s: part 1 plays engine %u", tag, e);
        CK(mu_vp[slot][0][0] == e, "%s: the list says engine %u, it plays %u", tag, mu_vp[slot][0][0], e);
        CK(trk[1].eng_req == 0u, "%s: part 2 plays engine %u", tag, trk[1].eng_req);
        values_ok(&trk[0], tag);
        CK(motion_lock_get(&trk[0], 9u, P_REL, &v) && v == 33, "%s: part 1's RELEASE lock is not 33", tag);
        CK(motion_lock_get(&trk[1], 4u, P_E3, &v) && v == 21, "%s: part 2's lock is not 21", tag);
        CK(locks_ok(1u, tag) == 1u, "%s: part 2's locks", tag);
        i = locks_ok(0u, tag);
        for (cut = 0; cut < NELEM(LOCKS); cut++)         /* (by hand from the table: a mapping that lands on the wrong knob is in range too) */
            if (LOCKS[cut].eng == was)
                CK(motion_lock_get(&trk[0], LOCKS[cut].step, LOCKS[cut].id, &v) == (LOCKS[cut].v >= 0) && (LOCKS[cut].v < 0 || v == LOCKS[cut].v), "%s: the lock of step %u on %u is not %d (%d)",
                   tag, LOCKS[cut].step + 1u, LOCKS[cut].id, LOCKS[cut].v, v);
        for (cut = 0; cut < motion.count; cut++)         /* (a route's amount is no place for one: the route may sit in another slot) */
            CK(MOTION_TRK(&motion.event[cut]) || MOTION_TID(&motion.event[cut]) < P_M1SRC || MOTION_TID(&motion.event[cut]) > P_M8AMT, "%s: a lock landed on the matrix (id %u)", tag, MOTION_TID(&motion.event[cut]));
        if (getenv("CUT_LIST"))
            printf("%s: engine %u (%s), %u locks on its own values, preset %u\n", tag, e, ENGINES[e]->name, i, trk[0].preset);
        CK(trk[0].preset == DS_NONE || trk[0].preset < ds_count(e), "%s: preset %u", tag, trk[0].preset);
        s = cc_render();
        CK(s.lufs > -50.0, "%s: silent (%.1f LUFS)", tag, s.lufs);
        mu_obj_read(o);
        r = mu_rec(h, &len);
        CK(len == CC_MULTIS[c].len && !memcmp(r, CC_REC + CC_MULTIS[c].at, len), "%s: the stored bytes changed", tag);
        /* the same part out of a stored project (a capture with part 1 set back to the old engine: only its engine and own values matter here) */
        project_capture(&q);
        for (i = 0; i < NELEM(CC_CASES) && CC_CASES[i].eng != was; i++)
            ;
        pt_wide(CC_REC + CC_CASES[i].at, vals);
        q.t[0].engine = (uint8_t)was;
        q.t[0].preset = 1u;
        for (i = 0; i < P_COUNT; i++)
            q.t[0].p[i] = vals[i];
        for (i = 0; i < NX; i++)
            q.t[0].x[i] = vals[XW_BASE + i];
        q.bvn[0] = 0;
        memset(&st, 0, sizeof st);
        CK(proj_pack(&st, &q), "%s: the project does not pack", tag);
        CK(proj_unpack(&q, (const uint8_t *)&st, PROJ_STORE_SIZE), "%s: the project does not unpack", tag);
        CK(kept(q.t[0].engine), "%s: the project's part 1 is engine %u", tag, q.t[0].engine);
        CK(q.t[1].engine == 0u, "%s: the project's part 2 is engine %u", tag, q.t[1].engine);
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = &ENGINES[q.t[0].engine]->edit[i];
            CK(q.t[0].p[P_E0 + i] >= d->min && q.t[0].p[P_E0 + i] <= d->max, "%s: the project's EDIT %u is %d", tag, i + 1u, q.t[0].p[P_E0 + i]);
        }
    }
}
/* one LOFI sound by hand: PLS, PULSE WIDTH 70, a route to PULSE WIDTH and one to VIB, End B with PULSE WIDTH 10 and marks on PULSE WIDTH, VIB and RELEASE */
static void lofi(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN];
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    uint32_t i, n, ne, at;
    if (!ENGI_CUT(3u))
        return;
    for (i = 0; i < EXT_P_LEN; i++)
        a[i] = (int16_t)(i < P_COUNT ? up_def(3u, i) : i >= XW_BASE ? (int32_t)xb_def(i - XW_BASE) - 64 : 0);
    a[P_E1] = 0, a[P_E2] = 70;
    a[MSLOT_ID(0)] = MS_ENV2, a[MSLOT_ID(0) + 1u] = MD_E1 + 2, a[MSLOT_ID(0) + 2u] = 40;
    a[MSLOT_ID(1)] = MS_ENV2, a[MSLOT_ID(1) + 1u] = MD_E1 + 5, a[MSLOT_ID(1) + 2u] = 40;
    memcpy(b, a, sizeof b);
    b[P_E2] = 10, b[P_REL] = (int16_t)(a[P_REL] + 9);
    memset(bv, 0, sizeof bv);
    bv[0] = MBV_W4 | MBV_PINS, bv[1] = 77;
    n = morph_bv_put(3u, b, a, bv) / 8u;
    bv[n + P_E2 / 8u] |= (uint8_t)(1u << (P_E2 % 8u)), bv[n + P_E5 / 8u] |= (uint8_t)(1u << (P_E5 % 8u)), bv[n + P_REL / 8u] |= (uint8_t)(1u << (P_REL % 8u));
    n += PIN_BYTES;
    ne = ec_sound(3u, a, bv, &n);
    CK(ne == 0u && a[P_E0] == 4 && a[P_E4] == 40 && a[P_E2] == 0 && a[P_E1] == 0, "LOFI: engine %u, WAVE %d, PWM %d", ne, a[P_E0], a[P_E4]);
    CK(a[MSLOT_ID(0)] == MS_ENV2 && a[MSLOT_ID(0) + 1u] == MD_E1 + 4 && a[MSLOT_ID(0) + 2u] <= -35 && a[MSLOT_ID(0) + 2u] >= -40, "LOFI: the PULSE WIDTH route: %d %d", a[MSLOT_ID(0) + 1u], a[MSLOT_ID(0) + 2u]);
    CK(!a[MSLOT_ID(1)] && !a[MSLOT_ID(1) + 1u] && !a[MSLOT_ID(1) + 2u], "LOFI: the VIB route is still there");
    CK(morph_bv_size(bv, n, ne) == n && bv[1] == 77, "LOFI: End B's block does not read (%u bytes)", n);
    for (i = 0; i < EXT_P_LEN; i++)
        e[i] = (int8_t)a[i];
    at = morph_bv_get(ne, bv, e) / 8u;
    CK(e[P_E0] == 4 && e[P_E4] == 119 && e[P_REL] == a[P_REL] + 9, "LOFI: End B: WAVE %d, PWM %d, RELEASE %d", e[P_E0], e[P_E4], e[P_REL]);
    CK((bv[at + P_E4 / 8u] >> (P_E4 % 8u) & 1u) && (bv[at + P_REL / 8u] >> (P_REL % 8u) & 1u) && !(bv[at + P_E2 / 8u] >> (P_E2 % 8u) & 1u) && !(bv[at + P_E5 / 8u] >> (P_E5 % 8u) & 1u),
       "LOFI: End B's marks did not move with their values");
}
/* LOFI's SWEEP: the note starts where it is played (from the unit's keys and by MIDI alike: no TRANSPOSE) and CYCLE pulls it down; a CYCLE with other work stays as it is */
static void sweep(void)
{
    static int16_t a[EXT_P_LEN];
    uint32_t i, k;
    if (!ENGI_CUT(3u))
        return;
    for (k = 0; k < 2u; k++) {
        for (i = 0; i < EXT_P_LEN; i++)
            a[i] = (int16_t)(i < P_COUNT ? up_def(3u, i) : i >= XW_BASE ? (int32_t)xb_def(i - XW_BASE) - 64 : 0);
        a[P_E1] = 2, a[P_E4] = 40, a[P_TRANS] = 5, a[P_ATK] = 90;
        a[XW_BASE + X_CYPAN] = k ? 20 : 0, a[XW_BASE + X_CYRISE] = 99;
        (void)ec_sound(3u, a, 0, 0);
        CK(a[P_TRANS] == 5 && !a[P_ED_PIT] && !a[P_SUS] && a[P_DEC] == 94 && a[P_ATK] == 55, "LOFI SWEEP: TRANSPOSE %d, AMP ENV to PITCH %d, SUSTAIN %d, DECAY %d, ATTACK %d", a[P_TRANS], a[P_ED_PIT], a[P_SUS], a[P_DEC], a[P_ATK]);
        CK(a[XW_BASE + X_CYPIT] == (k ? 0 : -64) && a[XW_BASE + X_CYRISE] == (k ? 99 : 48) && a[XW_BASE + X_CYMODE] == !k, "LOFI SWEEP: CYCLE to PITCH %d, RISE %d, MODE %d (%s)", a[XW_BASE + X_CYPIT], a[XW_BASE + X_CYRISE],
           a[XW_BASE + X_CYMODE], k ? "in use" : "free");
    }
}
static void trio_def(int16_t *a, int32_t wave)
{
    uint32_t i;
    for (i = 0; i < EXT_P_LEN; i++)
        a[i] = (int16_t)(i < P_COUNT ? up_def(6u, i) : i >= XW_BASE ? (int32_t)xb_def(i - XW_BASE) - 64 : 0);
    a[P_E0] = (int16_t)wave;
}
static void trio(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN];
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    uint32_t i, n, ne;
    int32_t trim;
    if (!ENGI_CUT(6u))
        return;
    trio_def(a, 1);                                      /* 3xPULSE, a fifth up and an octave down, 10 ct, a width over 50 % */
    a[P_E1] = 7, a[P_E3] = 10, a[P_E7] = 90, a[P_LD_SHP] = 10, a[P_ATGT] = 5;
    a[MSLOT_ID(0)] = MS_ENV2, a[MSLOT_ID(0) + 1u] = MD_E1 + 7, a[MSLOT_ID(0) + 2u] = 20;
    a[MSLOT_ID(1)] = MS_ENV2, a[MSLOT_ID(1) + 1u] = MD_E1 + 1, a[MSLOT_ID(1) + 2u] = 30;
    a[MSLOT_ID(2)] = MS_ENV2, a[MSLOT_ID(2) + 1u] = MD_E1 + 2, a[MSLOT_ID(2) + 2u] = 30;
    trim = a[P_TRIM];
    memcpy(b, a, sizeof b);
    b[P_E7] = 30, b[P_E1] = 12;
    memset(bv, 0, sizeof bv);
    bv[0] = MBV_W4;
    n = morph_bv_put(6u, b, a, bv) / 8u;
    ne = ec_sound(6u, a, bv, &n);
    CK(ne == 0u && a[P_E0] == 4 && a[P_E1] == 10 && a[P_E7] == 7 && a[P_E4] >= 63 && a[P_E4] <= 66 && a[P_LD_SHP] >= 38 && a[P_LD_SHP] <= 40 && a[P_ATGT] == 2 && a[P_TRIM] == trim + 7,
       "TRIO 3xPULSE: engine %u, WAVE %d, DETUNE %d, INTERVAL %d, PWM %d, TIMBRE %d, TARGET %d, TRIM %d", ne, a[P_E0], a[P_E1], a[P_E7], a[P_E4], a[P_LD_SHP], a[P_ATGT], a[P_TRIM]);
    CK(a[XW_BASE + X_SUBLVL] == 60 && a[XW_BASE + X_SUBWAVE] == 2, "TRIO 3xPULSE: SUB %d %d", a[XW_BASE + X_SUBLVL], a[XW_BASE + X_SUBWAVE]);
    CK(a[MSLOT_ID(0) + 1u] == MD_E1 + 4 && a[MSLOT_ID(0) + 2u] > 40 && a[MSLOT_ID(1) + 1u] == MD_E1 + 7 && a[MSLOT_ID(1) + 2u] == 30 && !a[MSLOT_ID(2)] && !a[MSLOT_ID(2) + 1u],
       "TRIO 3xPULSE: the routes: %d %d, %d %d, %d %d", a[MSLOT_ID(0) + 1u], a[MSLOT_ID(0) + 2u], a[MSLOT_ID(1) + 1u], a[MSLOT_ID(1) + 2u], a[MSLOT_ID(2) + 1u], a[MSLOT_ID(2) + 2u]);
    for (i = 0; i < EXT_P_LEN; i++)
        e[i] = (int8_t)a[i];
    morph_bv_get(ne, bv, e);
    CK(morph_bv_size(bv, n, ne) == n && e[P_E0] == 4 && e[P_E4] == 0 && e[P_E7] == 12, "TRIO 3xPULSE: End B: WAVE %d, PWM %d, INTERVAL %d", e[P_E0], e[P_E4], e[P_E7]);
    trio_def(a, 0);                                      /* 3xSAW: INT2 at 0, so OSC 2 takes INT3 */
    a[P_E2] = 19;
    ne = ec_sound(6u, a, 0, 0);
    CK(ne == 0u && !a[P_E0] && a[P_E7] == 19 && !a[XW_BASE + X_SUBLVL], "TRIO 3xSAW with INT3 19: engine %u, WAVE %d, INTERVAL %d, SUB %d", ne, a[P_E0], a[P_E7], a[XW_BASE + X_SUBLVL]);
    trio_def(a, 8);                                      /* NOISE: the engine NOISE */
    ne = ec_sound(6u, a, 0, 0);
    CK(ne == 11u && a[P_E0] == 2, "TRIO NOISE: engine %u, MODE %d", ne, a[P_E0]);
    trio_def(a, 9);                                      /* SAW SYNC: the sync interval is INT2 */
    a[P_E1] = 12, a[P_E3] = 30;
    ne = ec_sound(6u, a, 0, 0);
    CK(ne == 0u && a[P_E0] == 5 && a[P_E7] == 12 && !a[P_E1], "TRIO SAW SYNC: engine %u, WAVE %d, INTERVAL %d, DETUNE %d", ne, a[P_E0], a[P_E7], a[P_E1]);
}
static void phase_def(int16_t *a, int32_t w1, int32_t w2, int32_t dcw, int32_t env)
{
    uint32_t i;
    for (i = 0; i < EXT_P_LEN; i++)
        a[i] = (int16_t)(i < P_COUNT ? up_def(2u, i) : i >= XW_BASE ? (int32_t)xb_def(i - XW_BASE) - 64 : 0);
    a[P_E0] = (int16_t)w1, a[P_E1] = (int16_t)w2, a[P_E2] = (int16_t)dcw, a[P_E3] = (int16_t)env;
}
static void phase(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN];
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    uint32_t i, n, ne;
    int32_t trim;
    if (!ENGI_CUT(2u))
        return;
    phase_def(a, 0, 0, 60, 64);                          /* SAW, DCW 60 with ENV 64, 10 ct, a route to TIMBRE and one to ENV; End B: DCW 100 */
    a[P_E4] = 10;
    a[MSLOT_ID(0)] = MS_LFO2, a[MSLOT_ID(0) + 1u] = MD_SHP, a[MSLOT_ID(0) + 2u] = 40;
    a[MSLOT_ID(1)] = MS_LFO2, a[MSLOT_ID(1) + 1u] = MD_E1 + 3, a[MSLOT_ID(1) + 2u] = 30;
    a[P_M8SRC] = MS_AT, a[P_M8DST] = MD_REV, a[P_M8AMT] = 0;
    trim = a[P_TRIM];
    memcpy(b, a, sizeof b);
    b[P_E2] = 100;
    memset(bv, 0, sizeof bv);
    bv[0] = MBV_W4;
    n = morph_bv_put(2u, b, a, bv) / 8u;
    ne = ec_sound(2u, a, bv, &n);
    CK(ne == ENGI_WAVE && a[P_E0] == 30 && !a[P_E1] && a[P_E2] == 25 && !a[P_E3] && !a[P_E4] && a[P_E5] == 10 && !a[P_E6] && !a[P_E7] && a[P_TRIM] == clamp(trim + 18, 0, 127),
       "PHASE SAW: engine %u, TABLE %d, POSITION %d, WARP %d, SYNC %d, DETUNE %d, TRIM %d", ne, a[P_E0], a[P_E1], a[P_E2], a[P_E3], a[P_E5], a[P_TRIM]);
    CK(a[MSLOT_ID(0)] == MS_LFO2 && a[MSLOT_ID(0) + 1u] == MD_E1 + 2 && a[MSLOT_ID(0) + 2u] >= 8 && a[MSLOT_ID(0) + 2u] <= 10, "PHASE SAW: the TIMBRE route: %d %d", a[MSLOT_ID(0) + 1u], a[MSLOT_ID(0) + 2u]);
    CK(a[MSLOT_ID(1)] == MS_ENV && a[MSLOT_ID(1) + 1u] == MD_E1 + 2 && a[MSLOT_ID(1) + 2u] >= 14 && a[MSLOT_ID(1) + 2u] <= 15 && !a[P_M8SRC], "PHASE SAW: ENV is no route of its own: %d %d %d", a[MSLOT_ID(1)],
       a[MSLOT_ID(1) + 1u], a[MSLOT_ID(1) + 2u]);
    for (i = 0; i < EXT_P_LEN; i++)
        e[i] = (int8_t)a[i];
    morph_bv_get(ne, bv, e);
    CK(morph_bv_size(bv, n, ne) == n && e[P_E0] == 30 && e[P_E2] == 43 && e[MSLOT_ID(1)] == MS_ENV && e[MSLOT_ID(1) + 2u] >= 5 && e[MSLOT_ID(1) + 2u] <= 7, "PHASE SAW: End B: TABLE %d, WARP %d, its ENV route %d", e[P_E0],
       e[P_E2], e[MSLOT_ID(1) + 2u]);                    /* (DCW 100: ENV has less room above it) */
    phase_def(a, 1, 0, 127, 0);                          /* SQUARE: ODD's scan */
    ne = ec_sound(2u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 3 && a[P_E1] == 54 && !a[P_E2] && !a[P_E3], "PHASE SQUARE: TABLE %d, POSITION %d, WARP %d, SYNC %d", a[P_E0], a[P_E1], a[P_E2], a[P_E3]);
    phase_def(a, 3, 0, 40, 0);                           /* DOUBLE SINE: a sine started again */
    ne = ec_sound(2u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 30 && !a[P_E1] && !a[P_E2] && a[P_E3] == 28, "PHASE DOUBLE SINE: TABLE %d, POSITION %d, WARP %d, SYNC %d", a[P_E0], a[P_E1], a[P_E2], a[P_E3]);
    phase_def(a, 5, 0, 70, 0);                           /* RESONANT SAW: DCW is the peak */
    ne = ec_sound(2u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 30 && a[P_E1] == 30 && !a[P_E2] && a[P_E3] == 71 && !a[XW_BASE + X_SUBLVL], "PHASE RESONANT SAW: TABLE %d, POSITION %d, WARP %d, SYNC %d", a[P_E0], a[P_E1], a[P_E2], a[P_E3]);
    phase_def(a, 0, 1, 60, 0);                           /* WAVE 2 the same as WAVE 1: one wave, no octave below */
    ne = ec_sound(2u, a, 0, 0);
    CK(!a[XW_BASE + X_SUBLVL], "PHASE SAW + SAW: SUB %d", a[XW_BASE + X_SUBLVL]);
    phase_def(a, 0, 4, 60, 0);                           /* another WAVE 2: every other cycle, an octave below */
    ne = ec_sound(2u, a, 0, 0);
    CK(a[XW_BASE + X_SUBLVL] == 74 && a[XW_BASE + X_SUBWAVE] == 2, "PHASE SAW + DOUBLE SINE: SUB %d %d", a[XW_BASE + X_SUBLVL], a[XW_BASE + X_SUBWAVE]);
    phase_def(a, 0, 0, 60, 0);                           /* LINE RING */
    a[P_E5] = 1;
    ne = ec_sound(2u, a, 0, 0);
    CK(a[P_E2] == 50, "PHASE RING: WARP %d", a[P_E2]);
}
static void voice_def(int16_t *a, int32_t v1, int32_t v2, int32_t talk)
{
    uint32_t i;
    for (i = 0; i < EXT_P_LEN; i++)
        a[i] = (int16_t)(i < P_COUNT ? up_def(5u, i) : i >= XW_BASE ? (int32_t)xb_def(i - XW_BASE) - 64 : 0);
    a[P_E0] = (int16_t)v1, a[P_E1] = (int16_t)v2, a[P_E2] = (int16_t)talk, a[P_E3] = 0, a[P_E4] = 64, a[P_E5] = 0, a[P_E7] = 0;
}
static void voice(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN];
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    uint32_t i, n, ne;
    if (!ENGI_CUT(5u))
        return;
    voice_def(a, 20, 100, 40);                           /* TALK from VOWEL 20 to 100, RANDOM 40 (the vowel goes towards the middle by it), a route to VOWL 1 and one to BUZZ; End B with VOWL 2 at 30 (it moves with the Original) */
    a[P_E7] = 40;
    a[MSLOT_ID(0)] = MS_LFO2, a[MSLOT_ID(0) + 1u] = MD_E1 + 0, a[MSLOT_ID(0) + 2u] = 20;
    a[MSLOT_ID(1)] = MS_LFO2, a[MSLOT_ID(1) + 1u] = MD_E1 + 4, a[MSLOT_ID(1) + 2u] = 30;
    a[P_E2FLT] = 0, a[P_E2SHP] = 0;
    a[P_M8SRC] = MS_AT, a[P_M8DST] = MD_REV, a[P_M8AMT] = 0;    /* (what a load leaves in an empty slot: a pair at amount 0) */
    memcpy(b, a, sizeof b);
    b[P_E1] = 30;
    memset(bv, 0, sizeof bv);
    bv[0] = MBV_W4;
    n = morph_bv_put(5u, b, a, bv) / 8u;
    ne = ec_sound(5u, a, bv, &n);
    CK(ne == ENGI_WAVE && a[P_E0] == 5 && a[P_E1] == 89 && !a[P_E2] && !a[P_E3] && !a[P_E4] && !a[P_E5] && !a[P_E6] && !a[P_E7], "VOICE TALK: engine %u, TABLE %d, POSITION %d", ne, a[P_E0], a[P_E1]);
    CK(a[P_E2SHP] <= -38 && a[P_E2SHP] >= -41 && !a[P_E2ATK] && a[P_E2DEC] == 40 && !a[P_E2SUS], "VOICE TALK: FILTER ENV on POSITION %d, A %d D %d S %d", a[P_E2SHP], a[P_E2ATK], a[P_E2DEC], a[P_E2SUS]);
    CK(a[XW_BASE + X_SUBLVL] == 40 && a[XW_BASE + X_SUBOCT] == 2 && !a[XW_BASE + X_SUBWAVE], "VOICE TALK: SUB %d", a[XW_BASE + X_SUBLVL]);
    CK(a[MSLOT_ID(0) + 1u] == MD_E1 + 1 && a[MSLOT_ID(0) + 2u] == 20 && a[MSLOT_ID(1) + 1u] == MD_CUT && a[MSLOT_ID(1) + 2u] >= 4 && a[MSLOT_ID(1) + 2u] <= 5 && a[MSLOT_ID(2)] == MS_RAND && a[MSLOT_ID(2) + 1u] == MD_E1 + 1 && a[MSLOT_ID(2) + 2u] >= 15 && a[MSLOT_ID(2) + 2u] <= 16 && !a[P_M8SRC] && !a[P_M8DST] && !a[P_M8AMT],
       "VOICE TALK: the routes: %d %d, %d, RAND %d %d %d", a[MSLOT_ID(0) + 1u], a[MSLOT_ID(0) + 2u], a[MSLOT_ID(1) + 1u], a[MSLOT_ID(2)], a[MSLOT_ID(2) + 1u], a[MSLOT_ID(2) + 2u]);
    for (i = 0; i < EXT_P_LEN; i++)
        e[i] = (int8_t)a[i];
    morph_bv_get(ne, bv, e);
    CK(morph_bv_size(bv, n, ne) == n && e[P_E0] == 5 && e[P_E1] == 19, "VOICE TALK: End B: TABLE %d, POSITION %d", e[P_E0], e[P_E1]);
    voice_def(a, 20, 100, 0);                            /* .. every slot in use: RANDOM finds none, and no route is lost */
    a[P_E7] = 40;
    for (i = 0; i < NMSLOT; i++)
        a[MSLOT_ID(i)] = MS_LFO2, a[MSLOT_ID(i) + 1u] = MD_CUT, a[MSLOT_ID(i) + 2u] = (int16_t)(i + 1u);
    (void)ec_sound(5u, a, 0, 0);
    for (i = 0; i < NMSLOT; i++)
        CK(a[MSLOT_ID(i)] == MS_LFO2 && a[MSLOT_ID(i) + 1u] == MD_CUT && a[MSLOT_ID(i) + 2u] == (int16_t)(i + 1u), "VOICE RANDOM with a full matrix: slot %u is %d %d %d", i + 1u, a[MSLOT_ID(i)], a[MSLOT_ID(i) + 1u],
           a[MSLOT_ID(i) + 2u]);
    voice_def(a, 20, 100, 40);                           /* .. with a FILTER ENV that does other work already: its times stay, the vowel is VOWL 2 from the start */
    a[P_E2FLT] = 40, a[P_E2ATK] = 60, a[P_E2DEC] = 77, a[P_E2SUS] = 90;
    ne = ec_sound(5u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 5 && a[P_E1] == 100 && !a[P_E2SHP] && a[P_E2FLT] == 40 && a[P_E2ATK] == 60 && a[P_E2DEC] == 77 && a[P_E2SUS] == 90, "VOICE TALK, a busy FILTER ENV: POSITION %d, on it %d, A %d D %d S %d",
       a[P_E1], a[P_E2SHP], a[P_E2ATK], a[P_E2DEC], a[P_E2SUS]);
    voice_def(a, 0, 100, 0);                             /* an A that stays: the table FORMANT, SHIFT its POSITION */
    a[P_E3] = 12;
    ne = ec_sound(5u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 29 && a[P_E1] == 97 && a[P_M8SRC] == 0, "VOICE A: engine %u, TABLE %d, POSITION %d", ne, a[P_E0], a[P_E1]);
    voice_def(a, 64, 100, 0);                            /* an I that stays */
    ne = ec_sound(5u, a, 0, 0);
    CK(ne == ENGI_WAVE && a[P_E0] == 5 && a[P_E1] == 64 && !a[P_E2SHP], "VOICE I: engine %u, TABLE %d, POSITION %d", ne, a[P_E0], a[P_E1]);
}
/* filter 2 on COMB. WAVE has none: a low-pass wide open that nothing moves, and the rest of filter 2 as it was, on both ends; what was TUNE's and FEEDBACK's own (routes, locks) goes. ANALOG has one: it stays */
static void comb(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN];
    static uint8_t bv[MBV_MAX];
    static int8_t e[EXT_P_LEN];
    static motion_store_t m;
    static const uint8_t ENG[2] = {2u, 6u}, LK[4][2] = {{0, P_CUT2}, {0, P_RES2}, {0, P_DRV2}, {1, P_CUT2}};
    uint32_t i, k, n, ne;
    int32_t trim;
    for (k = 0; k < 2u; k++) {
        if (!ENGI_CUT(ENG[k]))
            continue;
        if (k)
            trio_def(a, 0);
        else
            phase_def(a, 0, 0, 60, 0);
        ne = ec_sound(ENG[k], a, 0, 0);
        trim = a[P_TRIM];                                /* (what the engine's own rows make of it) */
        if (k)
            trio_def(a, 0);
        else
            phase_def(a, 0, 0, 60, 0);
        a[P_TWTYPE] = TT_COMB, a[P_CUT2] = 12, a[P_RES2] = -30, a[P_DRV2] = 50, a[P_BLEND] = 9;
        a[XW_BASE + X_ROUTE] = 1, a[XW_BASE + X_LINK] = 1, a[XW_BASE + X_KTRK2] = 20, a[XW_BASE + X_LFO2] = 15, a[XW_BASE + X_CYCUT2] = 11, a[XW_BASE + X_L2RES2] = 12, a[XW_BASE + X_L2BLD] = 13;
        a[MSLOT_ID(0)] = MS_VEL, a[MSLOT_ID(0) + 1u] = MD_CUT2, a[MSLOT_ID(0) + 2u] = 40;
        a[MSLOT_ID(1)] = MS_VEL, a[MSLOT_ID(1) + 1u] = MD_RES2, a[MSLOT_ID(1) + 2u] = 41;
        a[MSLOT_ID(2)] = MS_VEL, a[MSLOT_ID(2) + 1u] = MD_DRIVE, a[MSLOT_ID(2) + 2u] = 42;
        memcpy(b, a, sizeof b);
        b[P_CUT2] = -5, b[P_DRV2] = 60;
        memset(bv, 0, sizeof bv);
        bv[0] = MBV_W4;
        n = morph_bv_put(ENG[k], b, a, bv) / 8u;
        i = ec_sound(ENG[k], a, bv, &n);
        CK(i == ne && a[P_DRV2] == 50 && a[P_BLEND] == 9 && a[XW_BASE + X_ROUTE] == 1 && a[XW_BASE + X_L2BLD] == 13 && a[MSLOT_ID(2) + 1u] == MD_DRIVE && a[MSLOT_ID(2) + 2u] == 42,
           "COMB of engine %u: DRIVE %d, BLEND %d, ROUTE %d and what moves them (%d %d)", ENG[k], a[P_DRV2], a[P_BLEND], a[XW_BASE + X_ROUTE], a[XW_BASE + X_L2BLD], a[MSLOT_ID(2) + 2u]);
        for (i = 0; i < EXT_P_LEN; i++)
            e[i] = (int8_t)a[i];
        morph_bv_get(ne, bv, e);
        if (k) {
            CK(a[P_TWTYPE] == TT_COMB && a[P_CUT2] == 12 && a[P_RES2] == -30 && a[XW_BASE + X_KTRK2] == 20 && a[XW_BASE + X_LFO2] == 15 && a[XW_BASE + X_CYCUT2] == 11 && a[MSLOT_ID(0) + 2u] == 40 && a[MSLOT_ID(1) + 2u] == 41
               && a[P_TRIM] == trim && e[P_TWTYPE] == TT_COMB && e[P_CUT2] == -5, "COMB on ANALOG: TYPE %d, TUNE %d, FEEDBACK %d; End B %d %d", a[P_TWTYPE], a[P_CUT2], a[P_RES2], e[P_TWTYPE], e[P_CUT2]);
        } else {
            CK(a[P_TWTYPE] == TT_LP && a[P_CUT2] == UF_STEPS && !a[P_RES2] && a[P_TRIM] == trim - 5, "COMB on WAVE: TYPE %d, CUTOFF %d, RES %d, TRIM %d (%d)", a[P_TWTYPE], a[P_CUT2], a[P_RES2], a[P_TRIM], trim);
            CK(!a[XW_BASE + X_LINK] && !a[XW_BASE + X_KTRK2] && !a[XW_BASE + X_LFO2] && !a[XW_BASE + X_CYCUT2] && !a[XW_BASE + X_L2RES2] && !a[MSLOT_ID(0)] && !a[MSLOT_ID(0) + 2u] && !a[MSLOT_ID(1)] && !a[MSLOT_ID(1) + 2u],
               "COMB on WAVE: something still moves the low-pass");
            CK(e[P_TWTYPE] == TT_LP && e[P_CUT2] == UF_STEPS && !e[XW_BASE + X_LINK] && e[P_DRV2] == 60, "COMB on WAVE: End B: TYPE %d, CUTOFF %d, DRIVE %d", e[P_TWTYPE], e[P_CUT2], e[P_DRV2]);
        }
        memset(&m, 0, sizeof m);
        for (i = 0; i < 4u; i++)
            m.event[i] = (motion_event_t){MOTION_PLACE(LK[i][0], 3u, LK[i][1]), MOTION_PARAM(LK[i][1], MOTION_LOCK), 12};
        m.count = 4;
        ec_motion(&m, 0, ENG[k], ne);
        CK(m.count == (k ? 4u : 2u) && (k || (MOTION_TID(&m.event[0]) == P_DRV2 && MOTION_TRK(&m.event[1]) == 1u)), "COMB of engine %u: %u of its four locks are left", ENG[k], m.count);
    }
}
/* DISTANCE (extension slot 28) is younger than every stored sound of a cut engine: none has one, so each converted sound stands near, at both ends. One that has it (a sound saved between
 * the two changes) keeps it, End B its own, and nothing else of the sound changes for it. The same through a multi, where it is in the part's flags byte (multi.c MU_NX) */
static void distance(void)
{
    static int16_t a[EXT_P_LEN], b[EXT_P_LEN], z[EXT_P_LEN];
    static uint8_t bv[MBV_MAX], rec[MU_REC_MAX];
    static int8_t e[EXT_P_LEN];
    static project_t q;
    const uint32_t far = XW_BASE + X_FAR;
    uint32_t c, i, k, n, ne, done = 0;
    uint8_t amt[NSHOWN], set[6];
    for (c = 0; c < NELEM(CC_CASES); c++) {
        const uint32_t was = CC_CASES[c].eng;
        if (!ENGI_CUT(was))
            continue;
        pt_wide(CC_REC + CC_CASES[c].at, a);
        CK(a[far] == 0, "%s: the stored sound reads DISTANCE %d", CC_CASES[c].tag, a[far]);
        memcpy(z, a, sizeof z);
        ec_sound(was, z, 0, 0);
        CK(z[far] == 0, "%s: converted it stands at DISTANCE %d", CC_CASES[c].tag, z[far]);
        if (done & (1u << was))
            continue;
        done |= 1u << was;                               /* (once an engine) */
        a[far] = 90;
        memcpy(b, a, sizeof b);
        b[far] = 40;
        memset(bv, 0, sizeof bv);
        bv[0] = MBV_W4;
        n = morph_bv_put(was, b, a, bv) / 8u;
        ne = ec_sound(was, a, bv, &n);
        CK(n && morph_bv_size(bv, n, ne) == n, "engine %u: End B's block with DISTANCE is not whole", was);
        for (i = 0, k = 0; i < EXT_P_LEN; i++) {
            e[i] = (int8_t)a[i];
            k += i != far && a[i] != z[i];
        }
        morph_bv_get(ne, bv, e);
        CK(a[far] == 90 && e[far] == 40 && !k, "engine %u: DISTANCE 90, End B 40 became %d and %d; %u other values changed", was, a[far], e[far], k);
    }
    for (c = 0; c < NELEM(CC_MULTIS); c++) {
        if (!ENGI_CUT(CC_MULTIS[c].eng))
            continue;
        for (k = 0; k < 2u; k++) {
            memcpy(rec, CC_REC + CC_MULTIS[c].at, CC_MULTIS[c].len);
            rec[MU_G_AT + 2u * MU_NG + 3u] |= (uint8_t)(k ? 50u << 1 : 0u);
            i = (uint32_t)mu_unpack(&q, amt, set, rec, CC_MULTIS[c].len);
            CK(i && kept(q.t[0].engine) && q.t[0].x[X_FAR] == (k ? 50 : 0) && q.t[1].x[X_FAR] == 0, "multi of %u with DISTANCE %u: read %u, engine %u, %d and %d", CC_MULTIS[c].eng, k * 50u, i, q.t[0].engine,
               q.t[0].x[X_FAR], q.t[1].x[X_FAR]);
        }
    }
}
static void table(void)                                  /* the table itself: a cut engine has rows, and none leads to an engine that is gone */
{
    uint32_t e, i, depth = 0;
    for (e = 0; e < NENGINES; e++)
        if (ENGI_CUT(e))
            CK(ec_start(e) < NELEM(EC) && EC[ec_start(e)].op == EC_ENG, "engine %u is cut and has no rows", e);
    for (i = 0; i < NELEM(EC); i++) {
        const ec_row_t *r = &EC[i];
        depth += r->op == EC_IF;
        CK(depth || r->op != EC_FI, "row %u closes nothing", i);
        depth -= r->op == EC_FI;
        CK(r->op != EC_OLD || !depth, "row %u: an IF is open", i);
        CK(r->op != EC_ENG || kept(r->to), "row %u leads to engine %u", i, r->to);
        CK(r->op < EC_AT || (r->to < EXT_P_LEN && mbv_wid(r->to)), "row %u writes id %u", i, r->to);
    }
    CK(!depth, "an IF is open at the end");
}
/* a starred factory sound of the engine keeps its star where the sound went */
static void stars(void)
{
    static persist_t p;
    uint32_t i;
    for (i = 0; i < DS_NMOVED; i++) {
        const uint8_t *m = DS_MOVED[i];
        CK(ENGI_CUT(m[0]) && kept(m[2]) && ds_get(m[2], m[3]), "factory sound %u of engine %u went to %u %u", m[1], m[0], m[2], m[3]);
        CK(ds_moved(m[0], m[1], m[2]) == m[3] && ds_moved(m[0], m[1], (m[2] + 1u) % NENGINES) == DS_NONE, "factory sound %u of engine %u is not found again", m[1], m[0]);
        memset(&favorites, 0, sizeof favorites);
        settings_export(&p);
        p.favorites.factory[m[0]][m[1] / 8u] |= (uint8_t)(1u << (m[1] % 8u));
        settings_import(&p, sizeof p);
        CK(favorite_has(m[2], m[3]) && !favorite_has(m[0], m[1]), "%s: the star is lost", ds_name(m[2], m[3]));
    }
    for (i = 0; i < NENGINES; i++)
        CK(!ENGI_CUT(i) || !ds_count(i), "engine %u is cut and has factory sounds", i);
    memset(&favorites, 0, sizeof favorites);
}
int main(void)
{
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;
    table();
    phase();
    lofi();
    sweep();
    trio();
    voice();
    comb();
    distance();
    stars();
    patches();
    multis();
    CK(cc_endbs >= 6u, "only %u sounds had an End B", cc_endbs);
    printf("cutconv: %u checks, %u failed\n", cc_checks, cc_bad);
    if (!ENGI_CUT_MASK)
        printf("FAIL no engine is cut: nothing was tested\n");
    return cc_bad || !ENGI_CUT_MASK;
}
