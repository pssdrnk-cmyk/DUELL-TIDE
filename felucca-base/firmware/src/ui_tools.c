/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca 1.2: the SEQ TOOLS layer's actions (ui_layer.c: SEQ held, on every page). Included by ui_layer.c. The white
 * keys from F3 (TL_*):
 *   F3 CLEAR  G3 REVERSE  A3 SHIFT <  B3 SHIFT >       the whole sequence
 *   C4 SWELL  D4 RIPPLE                                  a whole new wave / a few notes move (TIDE's rules: tl_swell)
 *   E4 TRANS + F4 TRANS -                                every note of the pattern one semitone up / down per press (clamped to 1..127)
 * Each works on the selected track's steps 1..LEN (the steps past LEN stay) and is one undo: OCT- held and a PRESETS turn swap back
 * the copy taken just before it (ui.c undo, UNDO_PAT; unlike a load the track's automation stays), so after a few
 * RIPPLEs that undo takes back the last one only; the layer's OCT- puts back the track as the layer opened (tl_open).
 * A step that held something and is empty after loses its locks (as EDIT's step clear); REVERSE and SHIFT move the
 * steps' automation and locks with them. SWELL and RIPPLE have a seed a press (tl_sd; same seed, same notes), the key of the multi when SCL is off
 * and no rubs against the other part. A sequence of ties reversed keeps its note first: N T T -> N T T at the mirrored place */
enum { TL_CLEAR, TL_REV, TL_LEFT, TL_RIGHT, TL_RANDOM, TL_COOK, TL_TUP, TL_TDN, TL_KEEP, TL_N };   /* TL_KEEP: TIDE hook (G4 KEEP, tide_ui.c tide_tl_keep) */

/* the track as the layer opened (OCT-): in the pool (RAM's .bss is tight), taken by layer_opened */
static struct { step_t step[NSTEP]; motion_store_t mo; } tl_open __attribute__((section(".pool")));

static uint32_t tl_len(const track_t *t) { return (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP); }
/* SWELL / RIPPLE (TIDE's rules): a press has a seed (tl_sd, never 0: the same seed, the same notes; 0 = libc rng(), the stock dice), the part's key (SCL, else the multi's key byte), and it keeps clear of semitone rubs
 * against the other part (tl_rub) */
static uint32_t tl_sd __attribute__((section(".pool"))), tl_ms __attribute__((section(".pool"))), tl_rt __attribute__((section(".pool")));
static int32_t tl_off __attribute__((section(".pool")));                                    /* with the multi's key: what the part's steps sound above their notes (TRN, an ARP SEQ part's stand-in) */
static step_t *tl_dst __attribute__((section(".pool")));                                     /* the steps SWELL / RIPPLE write: the track's, or a scratch copy (tl_sw_apply) */   /* (the pool: the RAM rule's .bss has no room; tl_rules sets the key before every press) */
static step_t tl_scr[NSTEP] __attribute__((section(".pool")));                               /* .. the scratch copy of a playing part (tl_sw_apply) */
static uint32_t tl_rr(void)
{
    if (!tl_sd)
        return rng();
    tl_sd = tl_sd * 1664525u + 1013904223u;
    return tl_sd >> 8;
}
static uint32_t tl_rnd(uint32_t n) { return n ? tl_rr() % n : 0u; }
static uint32_t project_key(void);
/* what a step note of the part sounds at: its TRN, and on an ARP SEQ part the steps are offsets from the stand-in's lowest note (seq.c rec_arp_note): + (that note - 60) */
static int32_t tl_poff(const track_t *t)
{
    uint32_t i, list[16], cnt = 0, root = 127;
    int32_t off = t->p[P_TRANS];
    if (arp_mode(t) == AM_SEQ_ID) {
        if (arp_list(t, list, &cnt) && cnt)
            for (i = 0; i < cnt && i < 16u; i++)
                root = list[i] < root ? list[i] : root;
        else
            root = 60;
        off += (int32_t)root - 60;
    }
    return off;
}
static uint32_t tl_genre(void)                           /* DUB HSE TECH ACID ELEC AMB: the multi's name, else STYLE */
{
    static const char *const G[6] = {"DUB", "HSE", "TECH", "ACID", "ELEC", "AMB"};
    char b[16];
    uint32_t g, k;
    project_cur_name(b);
    for (g = 0; g < 6u; g++) {
        for (k = 0; G[g][k] && b[k] == G[g][k]; k++)
            ;
        if (!G[g][k] && b[k] == ' ')
            return g;
    }
    return tide_style == STY_DUB ? 0u : tide_style == STY_DEEP ? 1u : tide_style == STY_PEAK ? 4u : tide_style == STY_AMBIENT || tide_style == STY_DRONE ? 5u : 2u;
}
static void tl_rules(const track_t *t)                  /* the key of this press: the part's SCL, else the multi's key byte (DF_KEY: root | minor << 4), else chromatic */
{
    uint32_t k = project_key();
    tl_ms = scale_mask(t);
    tl_rt = (uint32_t)root_of(t) % 12u;
    tl_off = 0;
    if (tl_ms == 0xFFFu && k != 0xFFu) {
        tl_rt = k & 15u;
        tl_ms = (k >> 4) ? 0x5ADu : 0xAB5u;
        tl_off = tl_poff(t);                            /* (the key is about what sounds) */
    }
}
/* a semitone, major seventh or minor ninth between note n at step i of t and what the other part sounds there (a NOTE step, or the NOTE a run of ties belongs to) */
static int tl_rub(const track_t *t, uint32_t i, int32_t n)
{
    uint32_t pi = trk_index(t), j, k, ol;
    const track_t *o;
    if (pi > 1u)
        return 0;
    o = &trk[pi ^ 1u];
    ol = tl_len(o);
    j = i % ol;
    while (j && o->step[j].time == ST_TIE)
        j--;
    if (o->step[j].time != ST_NOTE)
        return 0;
    for (k = 0; k < o->step[j].n && k < 4u; k++) {
        int32_t d = (n + tl_poff(t)) - ((int32_t)o->step[j].note[k] + tl_poff(o));          /* (what both parts sound: TRN, an ARP SEQ part's stand-in) */
        d = d < 0 ? -d : d;
        if (d < 24 && (d % 12 == 1 || d % 12 == 11))
            return 1;
    }
    return 0;
}
static int tl_gate(const step_t *s) { return s->time == ST_NOTE && s->n; }
/* place p's action is there */
static int tl_cell(uint32_t p) { return p < TL_N; }

/* the undo copy of t as it is now (ui.c load_begin, but the automation is copied and stays): one action */
static void tl_undo_take(track_t *t)
{
    uint32_t i = trk_index(t);
    TIDE_ROLL_STALE();                                  /* (the newest edit is not the roll: OCT- + PRESETS undoes this one) */
    undo.trk = (uint8_t)(i + 1u);
    undo.what = UNDO_PAT;
    undo.keep = 0;                                      /* (the next load or action takes its own copy) */
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    undo.fac = fac_from[i % NSHOWN];
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
    motion_snapshot_track(t, &undo.motion_backup);
}

/* steps 1..len of t that are not empty (a REST); after the action the ones emptied lose their locks */
static uint64_t tl_used(const track_t *t, uint32_t len)
{
    uint64_t m = 0;
    uint32_t i;
    for (i = 0; i < len; i++)
        if (t->step[i].time != ST_REST)
            m |= (uint64_t)1 << i;
    return m;
}
static void tl_unlock(track_t *t, uint64_t was, uint32_t len)
{
    uint32_t i;
    for (i = 0; i < len; i++)
        if (((was >> i) & 1u) && t->step[i].time == ST_REST)
            (void)motion_clear_locks(t, i);
}

/* step j of t becomes the undo copy's step src[j] (taken just before), its automation and locks with it */
static void tl_order(track_t *t, uint32_t len, const uint8_t *src)
{
    uint8_t to[NSTEP];
    uint32_t j, k = trk_index(t), f;
    for (j = 0; j < len; j++) {
        t->step[j] = undo.step[src[j]];
        to[src[j]] = (uint8_t)j;
    }
    f = motion_guard();
    for (j = 0; j < motion.count; j++) {
        motion_event_t *e = &motion.event[j];
        if (MOTION_TRK(e) == k && (e->place & 63u) < len)
            e->place = (uint8_t)(k << 6 | to[e->place & 63u]);
    }
    motion_unguard(f);
}

/* REVERSE: the mirror order; a note's ties (after it) would come before it, so the note goes first again */
static void tl_reverse(track_t *t, uint32_t len)
{
    uint8_t src[NSTEP], h;
    uint32_t j, e, x;
    for (j = 0; j < len; j++)
        src[j] = (uint8_t)(len - 1u - j);
    for (j = 0; j < len; j++) {
        for (e = j; e < len && undo.step[src[e]].time == ST_TIE; e++)
            ;
        if (e == j)
            continue;
        if (e < len && undo.step[src[e]].time == ST_NOTE) {   /* ties j .. e - 1, their note at e: the note to j */
            for (h = src[e], x = e; x > j; x--)
                src[x] = src[x - 1u];
            src[j] = h;
        }
        j = e;                                          /* (past the run and its note) */
    }
    tl_order(t, len, src);
}

/* SHIFT: rotated by one step inside LEN, d = 1 later (>), len - 1 earlier (<) */
static void tl_shift(track_t *t, uint32_t len, uint32_t d)
{
    uint8_t src[NSTEP];
    uint32_t j;
    for (j = 0; j < len; j++)
        src[j] = (uint8_t)((j + len - d) % len);
    tl_order(t, len, src);
}

/* ----------------------------------------------------------- melodic --- */
static int32_t tl_in_scale(const track_t *t, int32_t n) { (void)t; return (int32_t)((tl_ms >> (uint32_t)((n + tl_off - (int32_t)tl_rt + 240) % 12)) & 1u); }
/* the next note of the scale above (d 1) or below (d -1) n */
static int32_t tl_neigh(const track_t *t, int32_t n, int32_t d)
{
    uint32_t g = 12;
    do
        n += d;
    while (g-- && !tl_in_scale(t, n));
    return clamp(n, 0, 127);
}
/* RANDOM on a melodic track: the rhythm stays (the NOTE steps, their ties, accents and chance), the notes are new: a
 * walk through the track's scale (ROOT, SCL) 9 semitones either side of the pattern's middle (an empty pattern:
 * around the root near C4, on an 8th-note rhythm with some rests). A chord keeps its shape, each note snapped
 * down into the scale */
static void tl_random_notes(track_t *t, uint32_t len)
{
    uint8_t deg[20];
    int32_t c = 0, lo, d, x;
    uint32_t i, k, g = 0, nd = 0, at;
    for (i = 0; i < len; i++)
        if (tl_gate(&tl_dst[i])) {
            c += tl_dst[i].note[0];
            g++;
        }
    if (g) {
        c /= (int32_t)g;
    } else {                                            /* no rhythm: the genre's feel (DUB HSE TECH ACID ELEC AMB), sixteen steps repeated over LEN, always step 1 */
        static const char TL_RB[6][17] = {"x.....x...x.....", "x.x.x.x.x.x.x.x.", "x..x..x...x.x...", "x.xx.x.xx.xx.x.x", "x..x..x.x..x..x.", "x......x........"};
        uint32_t gn = tl_genre();
        c = 60 + (int32_t)tl_rt;
        c -= c > 66 ? 12 : 0;
        for (i = 0; i < len; i++) {
            step_clear(&tl_dst[i]);
            if (TL_RB[gn % 6u][i % 16u] == 'x' && (!i || tl_rnd(8))) {
                tl_dst[i].time = ST_NOTE;
                tl_dst[i].n = 1;
                tl_dst[i].vel = 96;
            }
        }
    }
    for (lo = clamp(c - 9, 12, 100), x = lo; x <= lo + 18 && nd < sizeof deg; x++)
        if (tl_in_scale(t, x))
            deg[nd++] = (uint8_t)x;
    if (!nd)
        return;
    at = nd / 2u + tl_rnd(5);
    at = at >= 2u ? at - 2u : 0u;
    for (i = 0; i < len; i++) {
        step_t *s = &tl_dst[i];
        if (!tl_gate(s))
            continue;
        at = at >= nd ? nd - 1u : at;
        if (tl_rub(t, i, deg[at])) {                    /* (a rub against the other part: the nearest degree that has none) */
            static const int8_t NB[4] = {1, -1, 2, -2};
            for (k = 0; k < 4u; k++) {
                int32_t a = (int32_t)at + NB[k];
                if (a >= 0 && a < (int32_t)nd && !tl_rub(t, i, deg[a])) {
                    at = (uint32_t)a;
                    break;
                }
            }
        }
        d = (int32_t)deg[at] - s->note[0];
        s->note[0] = deg[at];
        for (k = 1; k < s->n && k < 4u; k++) {
            x = clamp(s->note[k] + d, 1, 127);
            while (!tl_in_scale(t, x) && x > 1)
                x--;
            s->note[k] = (uint8_t)x;
        }
        if (!tl_rnd(6)) {                               /* a leap now and then, else a step or two */
            at = tl_rnd(nd);
        } else {
            x = (int32_t)at + (int32_t)tl_rnd(5) - 2;
            at = (uint32_t)(x < 0 ? -x : x >= (int32_t)nd ? 2 * ((int32_t)nd - 1) - x : x);
        }
    }
}

/* COOK on a melodic track: 15..25 % of the NOTE steps (at least one; more when they undid each other): a note to the
 * next scale note up or down (mostly) or an octave, an accent on / off, a chance of 50 / 75 % or back to 100 */
static uint32_t tl_ssig(void) { return fnv(2166136261u, tl_dst, NSTEP * sizeof(step_t)); }   /* (steps_sig of the steps being written) */
static void tl_cook_notes(track_t *t, uint32_t len, uint32_t g)
{
    uint32_t m = g * (15u + tl_rnd(11)) / 100u, i, k, r, n, sig = tl_ssig(), tries = 64;
    for (m = m ? m : 1u; tries-- && (m || tl_ssig() == sig); m -= m != 0u) {   /* (undone again: one more) */
        step_t *s;
        n = tl_rnd(g);
        for (i = 0; i < len && (!tl_gate(&tl_dst[i]) || n--); i++)
            ;
        s = &tl_dst[i % NSTEP];
        r = tl_rnd(8);
        if (r == 6u) {
            s->flags ^= SF_ACCENT;
        } else if (r == 7u) {
            step_set_chance(s, step_chance(s) < 100u ? 100u : tl_rnd(2) ? 75u : 50u);
        } else {
            int32_t d = tl_rnd(2) ? 1 : -1, o = r == 5u ? d * 12 : 0;
            uint8_t nn[4];
            for (k = 0; k < s->n && k < 4u; k++)       /* (an octave out of 24 .. 108: a scale step instead) */
                if (s->note[k] + o < 24 || s->note[k] + o > 108)
                    o = 0;
            for (k = 0; k < s->n && k < 4u; k++)
                nn[k] = (uint8_t)(o ? s->note[k] + o : tl_neigh(t, s->note[k], d));
            for (k = 0; k < s->n && k < 4u && !tl_rub(t, i, nn[k]); k++)
                ;
            if (k < s->n && k < 4u && !o) {             /* (a rub: the other way, else the step stays) */
                for (k = 0; k < s->n && k < 4u; k++)
                    nn[k] = (uint8_t)tl_neigh(t, s->note[k], -d);
                for (k = 0; k < s->n && k < 4u && !tl_rub(t, i, nn[k]); k++)
                    ;
            }
            if (!(k < s->n && k < 4u))
                for (k = 0; k < s->n && k < 4u; k++)
                    s->note[k] = nn[k];
        }
    }
}

/* TRANS + / TRANS -: every note of the NOTE steps 1..len d semitones (+1 / -1); refused as a whole (tl_trans_fits) when one note would leave 1..127 */
static int tl_trans_fits(const track_t *t, uint32_t len, int32_t d)
{
    uint32_t i, k;
    for (i = 0; i < len; i++)
        if (tl_gate(&t->step[i]))
            for (k = 0; k < t->step[i].n && k < 4u; k++)
                if ((int32_t)t->step[i].note[k] + d < 1 || (int32_t)t->step[i].note[k] + d > 127)
                    return 0;
    return 1;
}
static void tl_trans(track_t *t, uint32_t len, int32_t d)
{
    uint32_t i, k;
    for (i = 0; i < len; i++)
        if (tl_gate(&t->step[i]))
            for (k = 0; k < t->step[i].n && k < 4u; k++)
                t->step[i].note[k] = (uint8_t)((int32_t)t->step[i].note[k] + d);
}

/* SWELL (a whole new wave: C4) or RIPPLE (a few notes move: D4) of t with the press's seed: the steps it changed (the header says how many), 0 nothing (RIPPLE with no notes says so) */
static uint32_t tl_sw_apply(track_t *t, uint32_t ripple, uint32_t seed, uint32_t live)
{
    uint32_t len = tl_len(t), i, n = 0, h[NSTEP];
    uint64_t was = tl_used(t, len);
    for (i = 0; i < NSTEP; i++)
        h[i] = fnv(2166136261u, &t->step[i], sizeof t->step[i]);
    tl_rules(t);
    for (i = 0; i < len; i++)
        n += (uint32_t)tl_gate(&t->step[i]);
    if (ripple && !n) {
        ui_message("NOTHING TO RIPPLE");
        return 0;
    }
    if (live) {                                         /* a part that plays: built in a copy, written whole with the interrupt off */
        memcpy(tl_scr, t->step, sizeof tl_scr);
        tl_dst = tl_scr;
    } else {
        tl_dst = t->step;
    }
    tl_sd = seed | 1u;
    if (ripple)
        tl_cook_notes(t, len, n);
    else
        tl_random_notes(t, len);
    tl_sd = 0;
    if (live) {
        fm1_irq_off();
        memcpy(t->step, tl_scr, sizeof t->step);
        fm1_irq_on();
    }
    tl_dst = 0;
    tl_unlock(t, was, len);
    for (i = 0, n = 0; i < NSTEP; i++)
        n += fnv(2166136261u, &t->step[i], sizeof t->step[i]) != h[i];
    return n;
}

/* SEQ held + C4 SWELL / D4 RIPPLE: the pressed part at once with TIDE's rules and a fresh seed, one undo (OCT- + PRESETS). The header says how many
 * steps changed ("RIPPLE  3 STEPS") for 4 bars; "" said, 0 nothing happened (said why) */
static const char *tl_swell(track_t *t, uint32_t ripple)
{
    char b[24], d[8];
    uint32_t len = tl_len(t), i, n = 0, seed = (rng() & 0x7FFFu) | 1u;   /* (a press, a fresh seed) */
    for (i = 0; i < len; i++)
        n += (uint32_t)tl_gate(&t->step[i]);
    if (ripple && !n) {                                 /* (nothing there: nothing to ripple, no undo copy) */
        ui_message("NOTHING TO RIPPLE");
        return 0;
    }
    tl_undo_take(t);
    n = tl_sw_apply(t, ripple, seed, song.playing);
    if (!n) {
        ui_message("NOTHING CHANGED");
        return 0;
    }
    str_cpy(b, ripple ? "RIPPLE  " : "SWELL  ", sizeof b);
    fmt_int(d, (int32_t)n);
    str_cpy(b + str_len(b), d, sizeof b - str_len(b));
    str_cpy(b + str_len(b), n == 1u ? " STEP" : " STEPS", sizeof b - str_len(b));
    ui_say(b, "");
    tide_hold();
    return "";
}

/* ------------------------------------------------------------ actions --- */
/* the action of place p on track t: its message; 0 = nothing done (said why) */
static const char *tl_do(track_t *t, uint32_t p)
{
    uint32_t len = tl_len(t), i, n = 0;
    uint64_t was = tl_used(t, len);
    const char *msg = 0;
    if (p == TL_KEEP)                                    /* TIDE hook: KEEP (tide_ui.c) */
        return tide_tl_keep(t, was, len);
    if (p == TL_RANDOM || p == TL_COOK)                  /* TIDE: SWELL / RIPPLE with TIDE's rules */
        return tl_swell(t, p == TL_COOK);
    tl_rules(t);
    tl_dst = t->step;
    if (p == TL_TUP || p == TL_TDN) {                   /* (no note in 1..LEN: nothing to transpose, no undo copy) */
        for (i = 0; i < len; i++)
            n += (uint32_t)tl_gate(&t->step[i]);
        if (!n) {
            ui_message("NOTHING TO TRANSPOSE");
            return 0;
        }
        if (!tl_trans_fits(t, len, p == TL_TUP ? 1 : -1)) {   /* (end of the range: the press is refused, no note changes, no undo copy) */
            ui_message("END OF RANGE");
            return 0;
        }
    }
    tl_undo_take(t);
    switch (p) {
    case TL_CLEAR:
        for (i = 0; i < len; i++)
            step_clear(&t->step[i]);
        msg = "SEQUENCE CLEARED";
        break;
    case TL_REV: tl_reverse(t, len); msg = "REVERSED"; break;
    case TL_LEFT: tl_shift(t, len, len - 1u); msg = "SHIFTED LEFT"; break;
    case TL_RIGHT: tl_shift(t, len, 1u); msg = "SHIFTED RIGHT"; break;
    case TL_TUP: tl_trans(t, len, 1); msg = "TRANSPOSED +1"; break;
    case TL_TDN: tl_trans(t, len, -1); msg = "TRANSPOSED -1"; break;
    default:
        break;
    }
    tl_unlock(t, was, len);
    return msg;
}
