/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]); VPOOL (2 x NVOICE, each part its own) of all the parts' voices sound at once. With the two parts
 * of the unit the pool can never be full while a part has a voice to start (the part's own voices are at most NVOICE, so
 * the other part holds at most the rest): a part steals only within its own voices (a note over its number restarts the
 * oldest released voice, else the oldest held one, in place: voice_alloc). Only the host rig with NPART 4 (tests/regress.c)
 * can fill the pool, and keeps voice_victim: a part that starts a voice while the budget is full takes one from any
 * part: the oldest released voice, else the oldest extra UNISON voice, else the oldest held voice of a POLY part that is
 * not its lowest note. A voice taken from another part fades out over one block (stage 4: the envelope goes to 0, the
 * block's amplitude ramp declicks it); one of the part's own is restarted in place. Extra UNISON voices only start when
 * there is room. */
static uint32_t vage;                                   /* voice ages: one clock for every part */
/* an LFO's WAVE (N_LWAVE) at phase ph; rnd: its S&H value of the cycle */
static int32_t lfo_wave_of(int32_t wave, uint32_t rnd, uint32_t ph)
{
    switch (wave) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
    case 6:                                             /* (CHAOS STEP's picture: a held value a cycle, as S&H's; lfo_tick plays the curve's) */
        return (int32_t)(rnd >> 16) - 32768;
    case 5:                                             /* (CHAOS's picture on the LFO pages: two sines that never line up; lfo_tick plays the curve) */
        return (osc_sine(ph) * 5 + osc_sine(ph * 3u + (ph >> 1)) * 3) >> 3;
    default:
        return osc_sine(ph);
    }
}

/* CHAOS and CHAOS STEP (owner 2026-12-08: "the chaos lfo"): the LFO WAVEs 5 and 6 follow the Lorenz system (sigma 10, rho 28,
 * beta 8/3), x, y, z in Q16, one Euler step a block (two when the step would pass 0.01), the curve's time running at the LFO's
 * speed: a cycle of RATE or SYNC is one unit of the system's time, about one turn round a wing, so a slow RATE drifts and a fast
 * one churns, and the curve never repeats. CHAOS plays x (x = +-20 is full scale); CHAOS STEP holds x at each cycle's start, a
 * new value a cycle that never forms a loop. Each part and each LFO starts the system from its own point, so no two curves move
 * together. TRIG and PHS move the phase (the step's moment), not the curve, which runs free. Integer only, per block: no per-voice
 * cost. A part whose LFO plays another wave never ticks it, so every other sound renders as before */
static lchaos_t lchaos[NTRK][2];
/* GROUND (ground_run.c, included by seq.c): a note-on or note-off it takes (1: the voice code is done with it), all notes off, a sound load, what the other part plays */
static int ground_on(track_t *t, uint32_t note, uint32_t vel);
static int ground_off(track_t *t, uint32_t note);
static void ground_all_off(track_t *t);
static void ground_fresh(const track_t *t);
static void ground_part(const track_t *t, uint32_t note);
static void lchaos_reset(const track_t *t)              /* a sound load (audio IRQ off: a half-cleared state could sit on the z axis): both LFOs restart */
{                                                        /* from the part's own point (lchaos_tick), so a sound moves the same at every load */
    memset(lchaos[(uint32_t)(t - trk) % NTRK], 0, sizeof lchaos[0]);
    ground_fresh(t);
}
static int32_t lchaos_tick(track_t *t, uint32_t li, uint32_t inc, int wrap, int32_t wave)
{
    lchaos_t *c = &lchaos[(uint32_t)(t - trk) % NTRK][li & 1u];
    int32_t dt = (int32_t)(inc >> 16);
    if (!c->x && !c->y && !c->z) {                      /* (a start point a part and an LFO of its own, on the attractor's side) */
        c->x = (int32_t)(65536u + (uint32_t)(t - trk) * 47000u + li * 23000u);
        c->y = 65536;
        c->z = 20 << 16;
    }
    if (dt > 655) {                                     /* (Euler stays on the attractor up to about 0.01 a step) */
        lchaos_step(c, dt >> 1);
        dt -= dt >> 1;
    }
    lchaos_step(c, dt);
    if (wrap || !c->hold)
        c->hold = lchaos_out(c->x);
    return wave == 6 ? c->hold : lchaos_out(c->x);
}

/* the S&H value of a new LFO cycle (the previous value is a part's own state) */
static uint32_t lfo_rand(track_t *t)
{
    return part_rand(t, &t->lfo_rnd);
}

/* LFO 2 (params.c N_LSYNC): with SYNC on, one cycle lasts the note value of the tempo (fx.c div_samples:
 * BPM, or the external clock's measured tempo while it runs), whatever RATE says (the matrix's RATE too): the phase
 * advances 2^32 x CTL / cycle a block (two 32-bit divides; the 1-bit truncation of 0xFFFFFFFF drifts by less than a
 * millionth of a cycle a cycle). OFF: RATE's table */
static uint32_t div_samples(uint32_t div);         /* (fx.c) */
static __attribute__((noinline)) uint32_t lfo_sync_inc(uint32_t sync)   /* (not inlined: its divides stay out of
                                                                       * the audio ISR's loop over the tracks) */
{
    uint32_t cyc, q, r;
    cyc = div_samples(LSYNC_DIV[sync % NELEM(LSYNC_DIV)]);
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

/* LFO 2's S&H draws: its own xorshift on every part (the shared rng, and so the golden renders, never see LFO 2) */
static uint32_t lfo2_rand(uint32_t s)
{
    s = s ? s : 0x7F4A7C15u;
    return xs32(&s);
}

/* one control tick of an LFO l of track t (DUELL: LFO 1, t->lfo1, and LFO 2, t->lfo2, share it): r its RATE (WAVE PHS FADE
 * follow), s its SYNC (TRIG POL follow); lfo1: LFO 1's S&H generator (lfo_rand: the shared rng on parts 1..3), else LFO 2's.
 * LFO 1's numbers are the ones track_lfo_tick made before (the same operations in the same order) */
static void lfo_tick(track_t *t, lfo_t *l, uint32_t r, uint32_t s, int lfo1)
{
    const int16_t *p = t->p;
    uint32_t old = l->ph, inc = p[s] ? lfo_sync_inc((uint32_t)p[s]) : LFO_INC[p[r] & 127];
    int32_t ch = 0, wa = p[r + 1u], wb = MXF(t).on && MXF(t).w[lfo1 ? MX_LWAVE : MX_L2WAVE] ? MXF(t).b[lfo1 ? MX_LWAVE : MX_L2WAVE] : -1;
    l->ph += inc;
    if (l->ph < old) {
        l->prev = (int16_t)(l->rnd ? (int32_t)(l->rnd >> 16) - 32768 : 0);   /* (mod.c mod_sh: SLEW glides on from there) */
        l->rnd = lfo1 ? lfo_rand(t) : lfo2_rand(l->rnd);
    }
    if (wa >= 5 || wb >= 5)                             /* CHAOS / CHAOS STEP on either MORPH end: the curve moves (one tick, both ends read it) */
        ch = lchaos_tick(t, lfo1 ? 0u : 1u, inc, l->ph < old, wa >= 5 ? wa : wb);
    l->val = wa >= 5 ? ch : lfo_wave_of(wa, l->rnd, l->ph);
    if (wb >= 0) {                                      /* DUELL MORPH: the other end's WAVE runs too, cross-faded */
        uint32_t x = lfo1 ? MX_LWAVE : MX_L2WAVE;
        int32_t vb = wb == wa ? l->val : wb >= 5 ? (wb == 6 ? lchaos[(uint32_t)(t - trk) % NTRK][lfo1 ? 0u : 1u].hold
                                                                : lchaos_out(lchaos[(uint32_t)(t - trk) % NTRK][lfo1 ? 0u : 1u].x))
                                                    : lfo_wave_of(wb, l->rnd, l->ph);
        l->val += ((vb - l->val) * (int32_t)MXF(t).w[x]) >> 15;
    }
    if (p[s + 2u])                                      /* UNI: 0..+1 (the depths reach as far, one way only) */
        l->val = (l->val + 32768) >> 1;
    {                                                   /* LFO LEVEL (X_LFO1LVL / X_LFO2LVL, 0..127, 127 = full): the LFO's master depth, applied where the value is made so that every reader (the DEST depths, the matrix source, the TWIN depth, the meter) sees it; 127 skips this */
        int32_t lv = XV(t, lfo1 ? X_LFO1LVL : X_LFO2LVL);
        if (lv < 127)
            l->val = mulq15(l->val, lv < 0 ? 0 : Q15_FROM_127(lv));
    }
    if (BYP(t, lfo1 ? BY_LFO1 : BY_LFO2))               /* BYPASS: the LFO keeps running (in step when it comes back) but sends 0 */
        l->val = 0;
    if (l->fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[p[r + 3u] & 127] >> 9);
        l->fade = p[r + 3u] ? clamp(l->fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
static void track_lfo_tick(track_t *t) { lfo_tick(t, &t->lfo1, P_LRATE, P_LSYNC, 1); }

#if DUELL_VCAP                                          /* (core.h: bench builds and the tests that measure it; the unit has the NOTES budget instead, budget.c) */
/* VOICE CAP (SPEC 6.3): a heavy combination gets fewer voices per part, so the predicted
 * worst case of both parts stays under VC_BUDGET of the half (the loadcost scale of docs/CPU_ANALYSIS.md: model %, the device
 * reads ~10-25 % lower). The cost of a voice (0.1 % of the half): the engine's (its heaviest factory sound, 8 voices held, minus the
 * idle mix over the voices it holds, CPU_ANALYSIS 2a, measured: tests/cpu_scenarios_test.c P), + the multimode filter
 * 12 dB / 24 dB (2b: +14 / +28 % at 8 voices), and with the MORPH on that part:
 * + VC_MORPH (the hook), the filter as the heaviest of the sound and both ends (a bypassed filter that an end switches on counts,
 * SLOPE 12 / 24 dB that differ: 24, both stages run), + VC_FADE when an engine choice is cross-faded (both shapes made). The worst case: the
 * dearer part takes all the voices its cap allows, the other the rest of the 8-voice pool, + the idle mix (LAYER: every note on
 * both parts, 4 + 4: no cap of 4 or more changes it, so none is set). Over VC_BUDGET: the
 * dearer part's cap down by one (never below VC_MIN), again. Only the dearer part's cap can lower the worst case: the pool stays
 * 8 voices, so a cap moves voices to the cheaper part (a muted part costs 0, so a part played alone is capped to fit by itself).
 * When even VC_MIN cannot bring the pair under VC_BUDGET (two dear parts: 4 + 4 is over), the caps cannot help the pair, and
 * each part gets the cap that fits it alone (VC_BUDGET - VC_IDLE over its voice, VC_MIN at least) instead of 4. Computed
 * every UI frame (vcap_poll: main loop; a load, an engine, filter or SLOPE change, a roll are seen at once), deterministic.
 * It bites only for NEW notes: voice_alloc / UNISON take at most vcap voices (a note over the cap steals within the part, as
 * at an engine's own cap); notes that sound beyond the cap keep sounding until they end. (The unit has the NOTES budget instead and its TEST screen shows those numbers; this cap is for the bench with the budget held open.) */
#define VC_IDLE 150u                                    /* the idle mix with power-on FX: 15 % */
#define VC_BUDGET 850u                                  /* 85 % */
#define VC_F12 18u                                      /* the multimode filter a voice: 12 dB */
#define VC_F24 36u                                      /* .. 24 dB (24 dB HP, the dearest) */
#define VC_MORPH 5u                                     /* the morph a voice (the hook, its blends: +0.3..0.5 %, measured) */
#define VC_FADE 20u                                     /* .. an engine choice cross-faded (M04 WIRED SNAIL's ANALOG WAVE: +2..2.6 %) */
#define VC_MIN 4u
static uint8_t vcap[NTRK];                              /* the cap of each part, 0: none yet (all of the engine's) */
#endif
static uint8_t bnotes[NTRK];                            /* DUELL NOTES budget (budget.c budget_poll): the notes of each part, 0: none yet (the budget is not asked) */
static uint8_t bnotes1[NTRK];                           /* the one-core numbers, always (bnotes holds the two-core ones while that rule is in force) */
static volatile uint8_t bd_one_now;                     /* 1 = the audio plays both parts on core 0 right now (core 1 down, paused, or a flash park: twocore_run.c tcr_begin sets it
                                                         * every block): the note-on path and the counter use bnotes1. 0 in every one-core build */
#define VPOOL (NVOICE * 2u)                             /* the voices that may sound at once over both parts: each part its own NVOICE; the NOTES budget holds the CPU */
_Static_assert(NPART > 2 || NPART * NVOICE <= VPOOL, "voice.c: with two parts a part that has a voice to start must find the pool not full (the steal code is built only for NPART > 2)");
#if DUELL_VCAP
static const struct { const engine_t *e; uint8_t c; } VCOST[] = {   /* (tests/cpu_scenarios_test.c CPU_SCEN=P: the heaviest sound, its voices) */
    {&ENG_ANALOG, 51}, {&ENG_FM6, 61}, {&ENG_WHEEL, 59},
    {&ENG_PHYS, 144}, {&ENG_NOISE, 47}, {&ENG_WAVE, 52}, {&ENG_GROUND, 52}, {&ENG_ATMOS, 52},   /* (FM6: 6 voices, PHYS 3; WAVE: #60 DIGITAL PAD less its 12 dB filter) */
};
#endif
/* voices the engine may use (POLY and UNISON): its cap, else all of them; and the part's VOICE CAP; and the part's NOTES
 * (budget.c: the stricter of the two caps and the budget; a new note over it steals within the part, as at an engine's own cap) */
static uint32_t vc_eng_cap(const engine_t *e, const int16_t *p)   /* (of engine e with the values p: PHYS has a number for each MODEL) */
{
    uint32_t c = e == &ENG_PHYS ? phys_cap(p) : e->poly;
    return c && c < NVOICE ? c : NVOICE;
}
static uint32_t trk_nvoice_eng(const track_t *t) { return vc_eng_cap(ENGINES[t->engine], t->p); }
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t p = (uint32_t)(t - trk) % NTRK, c = trk_nvoice_eng(t), b = bd_one_now ? bnotes1[p] : bnotes[p];
    if (b)                                              /* (the NOTES budget supersedes the VOICE CAP, whose table and 8-voice pool are out of date) */
        return b < c ? b : c;
#if DUELL_VCAP
    {
        uint32_t v = vcap[p];
        return v && v < c ? v : c;                      /* (no budget numbers: a bench build holding the budget open, a test) */
    }
#else
    return c;
#endif
}
#if DUELL_VCAP
static uint32_t vcap_shown(uint32_t p)                  /* the voices part p may use (its sound's engine, the cap) */
{
    uint32_t c = vc_eng_cap(ENGINES[eng_idx(trk[p].eng_req)], trk[p].p);
    return vcap[p] && vcap[p] < c ? vcap[p] : c;
}
static uint32_t vc_filter(const engine_t *e, const int8_t *p)   /* the multimode filter's cost a voice in these values */
{
    if (!e->ufilt || (p[P_FREEA] >= UF_STEPS && p[P_FREEC] <= 0 && !p[P_KTRK]))
        return 0;                                       /* (the bypass: MODE LP, CUT open, no KEY TRK) */
    return p[P_FREED] == 2 ? VC_F24 : VC_F12;
}
static uint32_t vc_voice(const track_t *t)              /* a voice of part t, 0.1 % of the half (0: the part is muted) */
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];   /* (the sound's engine: a switch fades first, eng_req leads) */
    uint32_t i, c = 60u, f, pi = (uint32_t)(t - trk);   /* (an engine not in the table: as the dearest) */
    int8_t v[P_COUNT];
    if (t->p[P_MUTE])
        return 0;
    for (i = 0; i < NELEM(VCOST); i++)
        if (VCOST[i].e == e)
            c = VCOST[i].c;
    for (i = 0; i < P_COUNT; i++)
        v[i] = (int8_t)t->p[i];
    f = vc_filter(e, v);
    if (pi < NSHOWN && (mph[pi].nid || mph[pi].fnid) && !morph_stale(t, &mph[pi])) {
        const morph_part_t *mp = &mph[pi];
        uint32_t fa = vc_filter(e, morph_cur(mp, 0)), fb = vc_filter(e, morph_cur(mp, 1));
        f = fa > f ? fa : f;
        f = fb > f ? fb : f;
        if (fa && fb && morph_cur(mp, 0)[P_FREED] != morph_cur(mp, 1)[P_FREED])
            f = VC_F24;                                 /* (the slopes cross-fade: both stages run) */
        for (i = 0; i < mp->nid; i++)
            if ((mp->ent[i].kind & 0x7Fu) == MK_FADE && mp->ent[i].id >= P_E0 && mp->ent[i].id < P_E0 + 8u &&
                morph_cur(mp, 0)[mp->ent[i].id] != morph_cur(mp, 1)[mp->ent[i].id]) {
                c += VC_FADE;                           /* an engine choice cross-faded: both shapes */
                break;
            }
        c += VC_MORPH;
    }
    return c + f;
}
/* the predicted worst case (0.1 %) of the per-voice costs k[0..1] with the caps c[0..1] */
static uint32_t vc_worst(const uint32_t *k, const uint32_t *c)
{
    uint32_t h = k[1] > k[0], nh = c[h] < NVOICE ? c[h] : NVOICE, nl = c[!h] < NVOICE - nh ? c[!h] : NVOICE - nh;
    return VC_IDLE + nh * k[h] + nl * k[!h];
}
/* the caps for the per-voice costs k[0..1] and the engines' own caps e[0..1] into cap[0..1]; returns the predicted worst case with them */
static uint32_t vc_caps(const uint32_t *k, const uint32_t *e, uint32_t *cap, uint32_t layer)
{
    uint32_t w, h;
    cap[0] = e[0];
    cap[1] = e[1];
    if (layer)                                          /* LAYER: every note on both parts, the pool split evenly (4 + 4): a cap of 4 or */
        return VC_IDLE + (e[0] < NVOICE / 2u ? e[0] : NVOICE / 2u) * k[0] + (e[1] < NVOICE / 2u ? e[1] : NVOICE / 2u) * k[1];   /* more changes nothing */
    h = k[1] > k[0];
    while ((w = vc_worst(k, cap)) > VC_BUDGET && k[h] > k[!h] && cap[h] > VC_MIN)
        cap[h]--;                                       /* (one voice of the dearer part goes to the cheaper one: the pool stays 8) */
    if (w > VC_BUDGET) {                                /* the pair cannot get under it with caps of 4 or more: then each part as if it */
        for (h = 0; h < 2u; h++) {                      /* played alone (a part on its own fits), never below VC_MIN */
            uint32_t c = k[h] ? (VC_BUDGET - VC_IDLE) / k[h] : NVOICE;
            c = c < VC_MIN ? VC_MIN : c;
            cap[h] = c < e[h] ? c : e[h];
        }
        w = vc_worst(k, cap);
    }
    return w;
}
static uint32_t vcap_worst;                             /* the predicted worst case with the caps (0.1 %; the TEST screen) */
static void vcap_poll(void)                             /* main loop, every frame */
{
    uint32_t k[2], e[2], cap[2], p;
    for (p = 0; p < 2u; p++) {
        k[p] = vc_voice(&trk[p]);
        e[p] = vc_eng_cap(ENGINES[eng_idx(trk[p].eng_req)], trk[p].p);
    }
    vcap_worst = vc_caps(k, e, cap, duell_mode_req == DM_LAYER);
    for (p = 0; p < 2u; p++)
        vcap[p] = (uint8_t)cap[p];
}
#endif

/* ACID: an ANALOG sound with WAVE ACID / ACSQ plays its accents like a 303 (work/b8/acid/DESIGN.md): an accent shortens ENV 2's decay, bursts the level with it and pushes the cutoff through a capacitor that stacks.
 * The slide is the sequencer's (SLIDE steps, a LEGATO sound with GLIDE in TIME mode). Every other sound never reaches the ACID code */
static inline uint32_t acid_on(const track_t *t) { return !t->engine && t->p[P_E0] >= ACID_WAVE; }   /* (ENGINES[0] is ANALOG) */

/* the part's voice mode: P_VOICE */
static uint32_t trk_vmode(const track_t *t)
{
    return (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

#if NPART > 2                                           /* (the unit's two parts never fill the pool: see the top. Only the host rig with four parts) */
/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (soft && t == self)
            continue;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
    }
    return best;
}
#endif

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static void voice_kill(voice_t *v)                      /* fade out over the next block (env_tick stage 4) */
{
    v->gate = 0;
    v->stage = 4;
    voice_kills++;
}

/* DUELL NOTES budget (budget.c): a part whose number dropped while its notes sounded (an item was switched on) keeps them until its next note-on; then the
 * voices above its number fade out (voice_kill: the one-block fade, never a cut), so a part never sounds more than part_notes() voices past that note.
 * Only while the budget is on (bnotes set by budget_poll); a part within its number loses nothing */
static void voice_trim(track_t *t)
{
    uint32_t i, np;
    if (!bnotes[(t - trk) % NTRK])
        return;
    np = trk_nvoice(t);
    for (i = np; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u)
            voice_kill(&t->v[i]);
}

#if DUELL_TWOCORE
/* DUELL TWO-CORE stage 1 (twocore_run.c tc_trim_poll): the jobs paused or core 1 stopped, so the part plays alone. Voices above the part's number fade out AT ONCE
 * (voice_kill: the one-block fade), the released ones first (the oldest), then the oldest held: not at the next note-on as voice_trim does. Only while the budget is on
 * (bnotes set); called by the audio interrupt at a block's start for a part core 1 does not hold. Returns how many it faded. In stage 1 the numbers are the
 * one-core ones, so a part within its number loses nothing */
static uint32_t voice_trim_now(track_t *t)
{
    uint32_t i, np, n = 0, k = 0;
    if (!bnotes[(t - trk) % NTRK])
        return 0;
    np = trk_nvoice(t);
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != 4u;
    for (; n > np; n--, k++) {
        voice_t *best = 0;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            if (v->active && v->stage != 4u && (!best || (!v->gate && best->gate) || (!v->gate == !best->gate && v->age < best->age)))
                best = v;
        }
        if (!best)
            break;
        voice_kill(best);
    }
    return k;
}
#endif

#if NPART > 2
/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < VPOOL)
        return 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * NPART < NVOICE parts protects one voice at most) */
    voice_kill(&vp->v[k]);
    return 1;
}
#else
#define voice_room(t, soft) 1                           /* NPART 2: each part owns NVOICE of the VPOOL, so a part with a voice to start never finds the pool full */
#endif

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* K3 ease level 2 (core.h ease, audio.c ease_step): while the part sounds np - 1 voices or more, a new note takes over the part's oldest released voice (as a note
 * over the part's number does) instead of a free one, so the voices sounding do not grow while the audio is eased. No released voice: a free one as ever (no held
 * note is cut, nothing sounding fades). Returns that voice, or np: none */
static __attribute__((noinline)) uint32_t ease_tail(const track_t *t, uint32_t np)
{
    uint32_t i, n = 0, best = np;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != VSTAGE_FADE;
    if (n + 1u < np)
        return np;
    for (i = 0; i < np; i++)
        if (t->v[i].active && !t->v[i].gate && t->v[i].stage != VSTAGE_FADE && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    return best;
}

/* POLY allocation (within the engine's voice cap): the same note again reuses its voice.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). (NPART 4 host rig only: a free voice
 * needs room in the shared budget; when the voice to give up is one of this part's, it is
 * restarted in place instead.) */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np;
#if NPART > 2
    uint32_t nfree = 0;
#endif
    int32_t bd = 0x7FFFFFFF;
    voice_trim(t);
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return voice_reuse(t, &t->v[i]);
#if NPART > 2
        nfree += !t->v[i].active;
#endif
    }
    if (EASE >= EASE_ADMIT && (i = ease_tail(t, np)) < np)    /* (K3 ease level 2: no new voice while eased, if a released one can take the note) */
        return voice_reuse(t, &t->v[i]);
#if NPART > 2
    if (nfree && voices_busy() >= VPOOL) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k < NVOICE)
            voice_kill(&vp->v[k]);
    }
#endif
    if (t->p[P_GLIDE]) {                                /* (the stored VOICE ALLOCATION is ignored: ROTATE always; with GLIDE the free voice nearest in pitch) */
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* oldest released (not one fading out for another part) */
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* glide (P01): RATE = 64 semitones in the time GLD shows (TIME_MS_X10; ENV_LIN is 1 << 24 in that time), so a wider jump
 * takes longer; TIME = the whole interval in that time. Steps in 1/65536 of a 1/16 semitone (gfrac below pitch_cur) */
static void glide_set(track_t *t, voice_t *v, int glide)
{
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->gstep = v->gfrac = 0;
        return;
    }
    if (t->p[P_GLMODE]) {
        int32_t d = (v->pitch16 - v->pitch_cur) * 65536 - v->gfrac;
        uint32_t e = ENV_LIN[t->p[P_GLIDE] & 127];
        d = ((d < 0 ? -d : d) + 32768) >> 16;           /* whole 1/16 st (0: RATE ends the last bit) */
        v->gstep = (int32_t)((e >> 8) * (uint32_t)d + (((e & 255u) * (uint32_t)d) >> 8));   /* d * e >> 8, no overflow */
    } else {
        v->gstep = 0;
    }
}

/* hunt3: STEP CANCELLATION at a re-strike. A key struck again over a voice that still sounds (or a voice restarted in place) can make the voice's output jump:
 * an engine that resets a state at its note-on (a wrong-state reset) puts its new first sample somewhere else than where the old note was going. That step is an
 * artifact; voice_step() measures it (the new first sample against where the voice's last two output samples (v->lastc, v->lastd) were heading) and takes it off
 * again, decaying linearly over VOICE_STEP_LEN samples. Nothing else is touched: a voice that continues without a step is bit for bit as before, and a note that
 * starts from silence keeps the waveform's own first value (a saw's edge, a kick's first sample, a DX7's one-block attack): the engine's normal behaviour, not an artifact.
 * VOICE_OWN_START is the per-engine switch (bit = engine index, engines.c ENGINES[]): a 1 cancels the waveform's own first value of a fresh note too (the same decay).
 * All 0 by decision, engine by engine:
 *   ANALOG 0   the oscillators' start phase and the saw's edge are the model
 *   WHEEL 7    tonewheel / bar starts at its excitation
 *   PHYS 9     a struck string / membrane starts with its excitation: the hit is the sound
 *   NOISE 11   noise has no start phase
 *   FM6 12     msfa / Dexed (the DX7 reference): carrier phase 0, the operators' gains ramp across the first block (rate 99 = one block), so a loud low note starts with an edge
 *   WAVE 14    the table read starts at phase 0 of its frame
 * VOICE_STEP_LEN: 64 samples = 1.45 ms. A step counts when it is bigger than VOICE_STEP_K x the old note's last change per sample + VOICE_STEP_MIN (32768 = full scale). */
#ifndef VOICE_STEP_LEN
#define VOICE_STEP_LEN 64u
#define VOICE_STEP_K 2
#define VOICE_STEP_MIN 256
#endif
static const uint16_t VOICE_OWN_START = 0x0000u;
static __attribute__((noinline)) void voice_step(voice_t *v, int32_t *dst, int32_t b0, uint32_t n)
{
    uint32_t i;
    if (v->offp) {                                      /* the first block of a re-strike (or of a fresh note, VOICE_OWN_START) */
        int32_t err = dst[0] - b0 - (v->lastc + v->lastd), ad = v->lastd < 0 ? -v->lastd : v->lastd, ae = err < 0 ? -err : err;
        v->offp = 0;
        if (ae > VOICE_STEP_K * ad + VOICE_STEP_MIN) {  /* (not the wave's own slope: only a jump the old note's last two samples did not promise) */
            v->offc = err;
            v->offn = (uint8_t)VOICE_STEP_LEN;
        }
    }
    for (i = 0; i < n && v->offn; i++, v->offn--)
        dst[i] -= (v->offc * (int32_t)v->offn) / (int32_t)VOICE_STEP_LEN;
}

static void cycle_start(track_t *t, voice_t *v, int sounding);   /* (cycle.c) */
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->xg = t->lay_xg;                                  /* LAYER XFADE: this note's share (0: none) */
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, glide);
    v->apitch = (t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch16) * 65536;   /* ARP TARGET: at the arp's note now */
    v->again = Q15_FROM_127(t->atg_vel);
    v->stage2 = 1;                                      /* ENV 2 (DUELL): an attack, from where it is (as ENV) */
    v->offn = 0;                                        /* (a step still being cancelled ends with the old note) */
    v->offp = (uint8_t)(sounding || ((VOICE_OWN_START >> t->engine) & 1u));
    if (!sounding)
        v->lastc = v->lastd = 0;
    cycle_start(t, v, sounding);                        /* CYCLE: a rise, from where the generator stands (cycle.c) */
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->env2 = 0;
        v->uft = 0;                                     /* the multimode filter from rest */
        v->acx = 0;                                     /* (ACID: no rest of the accent before) */
        v->chn = VCH_FRESH;                              /* the voice chain: a note that has not rendered yet (voice_chain.h) */
        v->side = t->sp_alt;                            /* SPREAD: left, right, left .. (UNISON: mono_play); a */
        t->sp_alt ^= 1u;                                /* sounding voice keeps its side (no jump) */
    }                                                   /* sounding: the attack starts from the current level */
    if (TRK_HIDDEN(t)) {                                /* DUELL: tracks 3..4 never sound */
        v->active = v->gate = 0;
        v->stage = 0;
        return;
    }
    e->note_on(t, v);
    if (sounding && !e->sampled) {                     /* retrigger / steal: keep phases and filter */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
}

#include "unison_start.c"                                /* the extra UNISON voices' start offsets (fix C) */
/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    const engine_t *en = ENGINES[t->engine];
    uint32_t vt = en == &ENG_FM6 || en == &ENG_PHYS;    /* the velocity is timbre there (KVS, ACC): UNISON keeps it and lowers the amplitude instead (FM6: unison_gain.c; PHYS: xg below) */
    uint32_t vv = vt ? vel : nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel;   /* a voice's velocity: about the same sum for 8 or 4 voices at random phases */
    if (!vv && vel)
        vv = 1u;                                        /* (the softest notes: a voice at 0 plays nothing) */
    voice_trim(t);
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±24 cents: 56/4096 of the pitch at DTUNE 127 (D18: the range stays) */
        if (retrig || !v->active || !v->gate) {
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            int was_sounding = v->active && v->stage != 0;  /* (a sounding voice keeps its phase on a re-strike) */
            voice_start(t, v, note, vv, glide);
            v->side = (uint8_t)(i & 1u);                    /* SPREAD: the detuned voices alternate */
            if (nv > 1u && i && !was_sounding && !ENGINES[t->engine]->sampled) {   /* random start phases: */
#if DUELL_BENCH
#define MONO_SEED bench_mono_seed                           /* (bench builds: at file level, so the per-test reset can put it back: bench.c) */
#else
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
#define MONO_SEED seed
#endif
                MONO_SEED = MONO_SEED * 1664525u + 1013904223u;
                unison_spread(t, v, MONO_SEED);              /* (one time offset for the voice: its oscillators keep their relative timing) */
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            v->xg = t->lay_xg;
            if ((vel > v->vel || acid_on(t)) && nv == 1u)   /* (ACID: a legato note takes its own velocity: a plain note slid into after an accent is plain) */
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
        if (en == &ENG_PHYS && nv > 1u)                     /* (this note's share between the parts, times UNISON's amplitude) */
            v->xg = (uint16_t)mulq15(t->lay_xg ? t->lay_xg : 32767, unison_amp[nv] * 11u >> 3);   /* (VOICE_FS 24000 -> Q15, 32768 / 24000 = 1.365 ~ 11 / 8) */
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH); 0 when it is empty, which is a note as well: ask t->nmono */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

/* (measuring builds) a log of what the head of a block spent its time on, the pieces over 6 us: a tag and the ticks (editor_measure.c 7 reads it, 4 clears it) */
#if DUELL_PROBE_STAGES && DUELL_MEASURE
static struct { uint8_t tag, blk; uint16_t tk; } evl[96];
static volatile uint32_t evl_n, evl_b;
#define EVL_T0(z) uint32_t z = fm1_ticks()
#define EVL(tg, z) do { uint32_t d_ = fm1_ticks() - (z); if (d_ > 144u && evl_n < 96u) evl[evl_n].tag = (tg), evl[evl_n].blk = (uint8_t)evl_b, evl[evl_n].tk = (uint16_t)(d_ > 65535u ? 65535u : d_), evl_n++; (z) = fm1_ticks(); } while (0)
#else
#define EVL_T0(z)
#define EVL(tg, z)
#endif
static void trk_note_on_x(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = t->engine == ENGI_GROUND ? V_POLY : trk_vmode(t);   /* (GROUND: one voice whatever VOICE says, ground_run.c) */
    if (t->p[P_MUTE])
        return;
    if (t->xf_on || t->eng_req != t->engine) {          /* engine switch under way: after the fade */
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < 4u)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    mod_note(t, note, vel);                             /* the matrix's VEL / KEY / RAND */
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any && !t->arp_ph) {                       /* fresh phrase: the LFO restarts at PHS only with TRIG NOTE (FREE, the default, never restarts the phase), and its FADE starts over with either (an arp is one phrase: its steps after the first are not fresh) */
        if (!t->p[P_LTRIG])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = 0;
        if (!t->p[P_L2TRIG])                            /* DUELL: LFO 2 the same */
            t->lfo2.ph = (uint32_t)t->p[P_L2PHASE] << 25;
        t->lfo2.fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0);
        return;
    }
    {
        uint32_t sounding = (t->mono_note || t->nmono) && t->v[0].active && t->v[0].gate, want;   /* (mono_note 0 with a key in the stack: MIDI note 0) */
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

/* a note-on of part t: what the voice and the engine read as it starts (DTUNE, LFO PHASE, GLIDE, an engine's note-on
 * values) with the MORPH fader's values (morph.c), as its block will have them */
static void trk_note_on_now(track_t *t, uint32_t note, uint32_t vel)
{
    EVL_T0(z);
    int mo = morph_begin(t, 0);
    EVL(8u, z);
    trk_note_on_x(t, note, vel);
    EVL(7u, z);
    if (mo)
        morph_end(t);
}

/* NOTE-START STAGGER (internal, not a setting). A burst of new voices in ONE block (a chord, several keys or MIDI notes at once)
 * is what made core 1's job late on the unit (every POLY-MAX failure at 7..8 voices a part came 7..15 ms into the note-on burst; the
 * steady load at the same count was fine). So a POLY part starts at most VS_MAX voices in one block; the next note-ons of that block wait in the part's queue
 * (vs_q, in order) and start in the following blocks, VS_MAX a block (vs_block, at the head of events_block): 8 voices at once start 2 + 2 + 2 + 2, the last
 * 3 blocks (2.18 ms) late; a pair starts in its own block, a third tone (a triad's top) 1 block (0.73 ms) late; a single key is never held back unless a burst is still
 * waiting. VS_MAX = 2 (3 was not enough for WHEEL / FM6 on the unit): a measured voice start on the host (tests/cost_cal.txt's scale) costs ~940..2000 host instructions for the
 * note-on itself (0.15..0.35 of one voice's block) and its first blocks render within +-2 % of the steady ones, so the unit's burst is not the start code
 * but the fresh voices' first blocks (cache, inferred: +60..+360 us over steady at 8 voices = ~7..45 us a fresh voice); 2 fresh voices a block keeps a
 * part's burst well below what POLY-MAX showed clean at 6 voices starting together (a triad's third tone is one block late). A test build may set another.
 * Only POLY parts are held back (MONO / LEGATO / UNISON: one note-on is one gesture; UNISON's voices start together, they are counted), and only a
 * note that starts a voice from rest: a re-strike of a note the part sounds already (an arp or sequencer step on a held chord) restarts its voice in place
 * with its states kept, as cheap as any note-on, so it plays at once and is not counted.
 * The queue lives in events_block's context only: every note-on and note-off of a part comes from there (keys, MIDI, arp, sequencer, STRUM, an engine
 * switch's waiting notes), on core 0, before core 1's job for the block is posted, so it is the same whichever core renders part 2 (two cores, the take-over,
 * one core). A note-off of a waiting note cancels it (trk_note_off), a panic / STOP ALL / MODE change empties it (trk_all_off). Starting later through
 * trk_note_on_x, a waiting note meets the voice cap, stealing and the NOTES budget exactly as one played then would. */
#ifndef VS_MAX
#define VS_MAX 2u                                       /* new voices a part starts in one block */
#endif
#define VS_QN 16u                                       /* note-ons a part may hold back (full: the next one starts at once; nothing is ever dropped) */
typedef struct { uint8_t note, vel; uint16_t xg; } vs_ent_t;
static vs_ent_t vs_q[NTRK][VS_QN];
static uint8_t vs_qn[NTRK], vs_n[NTRK];                 /* waiting; started this block */
static uint32_t vs_held;                                /* note-ons held back since power-on (read by the host tests only) */
static uint8_t vs_busy;                                 /* (FELUCCA_GUARDS): a note-on was counted or is waiting since vs_block last found nothing to do: vs_block returns at once while it is 0 */
/* note sounds on part t already (a re-strike: voice_alloc restarts that voice in place, its states kept: no start from rest, nothing to stagger) */
static int vs_sounding(const track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t);
    for (i = 0; i < np; i++)
        if (t->v[i].active && t->v[i].stage != 4u && t->v[i].note == note)
            return 1;
    return 0;
}
static void trk_note_on_1(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t p = (uint32_t)(t - trk);
    ground_part(t, note);                               /* (GROUND on the other part hears it) */
    if (t->engine == ENGI_GROUND && ground_on(t, note, vel))
        return;
    if (p < NTRK && !t->p[P_MUTE] && !(trk_vmode(t) == V_POLY && vs_sounding(t, note))) {
        if (trk_vmode(t) == V_POLY && (vs_qn[p] || vs_n[p] >= VS_MAX) && vs_qn[p] < VS_QN) {
            vs_ent_t *e = &vs_q[p][vs_qn[p]++];         /* (in order behind the ones already waiting) */
            e->note = (uint8_t)note;
            e->vel = (uint8_t)vel;
            e->xg = t->lay_xg;                          /* (LAYER XFADE: the share it was played with) */
            vs_held++;
            vs_busy = 1;
            return;
        }
        vs_n[p] = (uint8_t)(vs_n[p] + (trk_vmode(t) == V_UNISON ? trk_nvoice(t) : 1u));
        vs_busy = 1;
    }
    trk_note_on_now(t, note, vel);
}
/* a block starts (seq.c events_block, before its keys, MIDI, arp and steps): the counts start again, the waiting note-ons start, VS_MAX a part, oldest first */
static __attribute__((noinline)) void vs_block(void)
{
    uint32_t p, i, k;
    GD_COUNT(gd_vs_call);
    if (FELUCCA_GUARDS && !vs_busy)
        return;
    GD_COUNT(gd_vs_run);                                         /* (nothing counted, nothing waiting: the loop below would only store 0 over 0) */
    vs_busy = 0;
    for (p = 0; p < NTRK; p++) {
        track_t *t = &trk[p];
        vs_n[p] = 0;
        for (k = 0; k < vs_qn[p] && vs_n[p] < VS_MAX; k++) {
            uint16_t xg = t->lay_xg;
            t->lay_xg = vs_q[p][k].xg;
            vs_n[p]++;
            trk_note_on_now(t, vs_q[p][k].note, vs_q[p][k].vel);
            t->lay_xg = xg;
        }
        for (i = 0; k + i < vs_qn[p]; i++)
            vs_q[p][i] = vs_q[p][k + i];
        vs_qn[p] = (uint8_t)i;
        vs_busy |= (i | vs_n[p]) != 0u;                 /* (still waiting, or started this block: the next block resets the count and starts the rest) */
    }
}
/* a note-off: the same note waiting in part t's queue never starts */
static void vs_cancel(track_t *t, uint32_t note)
{
    uint32_t p = (uint32_t)(t - trk), i, k = 0;
    if (p >= NTRK)
        return;
    for (i = 0; i < vs_qn[p]; i++)
        if (vs_q[p][i].note != note)
            vs_q[p][k++] = vs_q[p][i];
    vs_qn[p] = (uint8_t)k;
}

/* SPEC 5b.1 LAYER: nothing here. The notes reach both parts as INPUT (seq.c key_on / key_off, midi_control.c
 * midi_play / midi_release: each part's own input_on / input_off, chord and arp), so every part sounds what its own arp
 * (or its direct play) asks, one voice per note from the shared budget (NVOICE) */
#define trk_note_on trk_note_on_1
static void trk_note_off_1(track_t *t, uint32_t note);
#define trk_note_off trk_note_off_1

static void trk_note_off_1(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = trk_vmode(t);
    vs_cancel(t, note);                                 /* (held back by the start limit: it never starts) */
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
    if (t->engine == ENGI_GROUND && ground_off(t, note))
        return;
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (t->nmono) {                             /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (t->v[i].note == note && t->v[i].gate) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
}

static void trk_all_off_1(track_t *t)
{
    uint32_t i;
    ground_all_off(t);
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = !t->v[i].active ? 0 : t->v[i].stage == 4u ? 4 : 3;   /* (a voice already fading out (voice_kill: STOP ALL, CC120, a steal, the NOTES trim) keeps
                                                                             * its one-block fade; made a release it sounded on for its whole RELEASE, e.g. STOP ALL and a load in one block) */
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
    if ((uint32_t)(t - trk) < NTRK)
        vs_qn[t - trk] = 0;                             /* (nothing held back by the start limit starts after it) */
}
#define trk_all_off trk_all_off_1

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 4u                                    /* 4 x 32 samples: 2.9 ms */
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    if (t->xf_on || t->eng_req != t->engine) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
        }
        t->engine = eng_idx(t->eng_req);
        for (i = 0; i < 8u; i++)                        /* (its own values already, should the next fade come before a rendered block) */
            t->pe_old[i] = t->p[P_E0 + i];
        eng_mem_claim(t);                               /* its state region, before the waiting notes */
        t->xf_on = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on_1(t, t->xp_note[i], t->xp_vel[i]);   /*  */
        }
    }
    eng_mem_claim(t);                                   /* (an engine set directly: power-on, a test) */
}

/* ENV SYNC (P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as note values of the tempo (BPM, or the external
 * clock's measured tempo: fx.c beat_samples, as LFO 2 SYNC). The part's three steps, made once a block before its
 * voices (track_render; the parts render one at a time), as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms:
 * the attack's linear step 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way
 * after T), here as x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The
 * coefficient is Q16 as ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %).
 * Value 0 (and a time below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked
 * up once a block here instead of once a voice in env_tick: the same numbers) */
static uint32_t beat_samples(void);                /* (fx.c) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
/* t->esk[3]: ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick); t->esk2[3] .. ENV 2's (env2_tick; made only while the matrix reads it).
 * Fields of track_t */
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;   /* T: samples */
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;                        /* 4.6 CTL (CTL 32), Q16, rounded */
    if (x > 49152u)                                     /* (below ~200 samples: 0.75, the series 0.3 % low) */
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
/* the steps of the envelope whose ATK DEC REL are ids a, d, r of t into k (ENV 1: P_ATK..; DUELL's ENV 2: P_E2ATK..) */
static void esync_coefs(const track_t *t, uint32_t a, uint32_t d, uint32_t r, uint32_t *k)
{
    const int16_t *p = t->p;
    if (p[P_ESYNC]) {
        uint32_t q = beat_samples();
        k[0] = esync_one(q, p[a], 0);
        k[1] = esync_one(q, p[d], 1);
        k[2] = esync_one(q, p[r], 2);
    } else {                                            /* OFF: the tables, as always */
        k[0] = ENV_LIN[p[a] & 127];
        k[1] = ENV_EXP[p[d] & 127];
        k[2] = ENV_EXP[p[r] & 127];
    }
}
static __attribute__((noinline)) void esync_coef(const track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    esync_coefs(t, P_ATK, P_DEC, P_REL, ((track_t *)t)->esk);
}
static __attribute__((noinline)) void esync2_coef(const track_t *t)
{
    esync_coefs(t, P_E2ATK, P_E2DEC, P_E2REL, ((track_t *)t)->esk2);
}

#include "cycle.c"                                      /* the CYCLE envelope (cloud job F): cycle_start, cycle_tick, cycle_value */
/* the ADSR both envelopes run (ENV 1: env_tick; ENV 2: env2_tick): one control tick of stage 1 attack (a step k[0]), 2 decay to the
 * sustain, 3 release (a coefficient k[2]; a slow Q16 release can round its decrement to zero above the floor, so a zero decrement ends it too), anything else 0. Returns 1 when the release ended */
static inline __attribute__((always_inline)) uint32_t adsr_step(int32_t *env, uint8_t *stage, int32_t sus, const uint32_t *k)
{
    switch (*stage) {
    case 1:
        *env += (int32_t)k[0];                          /* ATK's step (esync_coef: the table's, or ENV SYNC's) */
        if (*env >= (1 << 24)) {
            *env = 1 << 24;
            *stage = 2;
        }
        break;
    case 2:
        *env += mulq16(sus - *env, k[1]);
        break;
    case 3: {
        int32_t d = mulq16(*env, k[2]);
        *env -= d;
        if (!d || *env < (1 << 12)) {
            *env = 0;
            *stage = 0;
            return 1;
        }
        break;
    }
    default:
        *env = 0;
        break;
    }
    return 0;
}
/* ENV 2 (DUELL, SPEC 2.4): a second ADSR per voice, ENV 1's stages and times (ENV SYNC too: esync2_coef): the filter
 * envelope of the classic arrangement (ENV 2 DEST: FLT, SHP, track_render) and a matrix source (mod.c MS_ENV2). It follows the gate: an attack as the voice starts (voice_start; a legato note keeps it), the
 * release from its level when the key is let go; at 0 it stays there. It never ends the voice (ENV 1 does). Ticked once
 * per control tick of a voice while an active matrix slot reads it (mod.e2) or an ENV 2 DEST depth is set: otherwise no
 * cost, no change to the sound */
static void env2_tick(const track_t *t, voice_t *v)
{
    if (!v->gate && v->stage2 && v->stage2 < 3u)
        v->stage2 = 3;
    adsr_step(&v->env2, &v->stage2, (int32_t)t->p[P_E2SUS] << 17, t->esk2);   /* (sustain Q24) */
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
static int32_t env_tick(track_t *t, voice_t *v)
{
    int32_t sus = (int32_t)t->p[P_SUS] << 17;           /* Q24 */
    if (v->stage == 4u) {                               /* given up for another part: this block fades it */
        v->env = 0;
        v->stage = 0;
        v->active = 0;
    } else if (adsr_step(&v->env, &v->stage, sus, t->esk))
        v->active = 0;
    return v->env >> 9;
}

/* SPREAD (#148, fx.c mix_spread): while the part's spread_on (fx.c part_voice sets it for the part it renders), track_render renders
 * the voices of side 0 into the part's sbuf and the others into out, then adds sbuf to out: out is every voice, as always
 * (the engines add into either the same way), sbuf the left ones. A cost per block, none per voice. The flag and the buffer are the
 * part's own (core.h pscr[]): two parts' blocks share nothing here */
static __attribute__((noinline)) void spread_clear(int32_t *sbuf)
{
    int32_t *e = sbuf + CTL;
    do {                                                /* (eight a turn: also every voice's scratch block in the chain, voice_chain.c chain_raw) */
        sbuf[0] = sbuf[1] = sbuf[2] = sbuf[3] = sbuf[4] = sbuf[5] = sbuf[6] = sbuf[7] = 0;
        sbuf += 8;
    } while (sbuf != e);
}
static __attribute__((noinline)) void spread_sum(int32_t *out, const int32_t *sbuf)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += sbuf[i];
}

/* ARP TARGET (SPEC 2.3, seq.c atg_fire): the voice's arp pitch towards the arp's note now (the root's while there is none),
 * with the part's GLIDE as a note's (RATE: GLD's speed, in 1/65536 of a 1/16 st; 0: a jump), as the offset adelta over the root's pitch16 (so
 * TUNE, bend, LFO, ENV and the matrix move both alike); its level towards the step's gate (velocity, 0 off) in ~3 ms */
static __attribute__((noinline)) void atg_voice(const track_t *t, voice_t *v, vmod_t *m)
{
    int32_t want = (t->atg_note ? (int32_t)t->atg_note * 16 : v->pitch_cur) * 65536, d = want - v->apitch, g;
    if (d && !t->p[P_GLIDE]) {
        v->apitch = want;
    } else if (d) {
        int32_t st = (int32_t)(ENV_LIN[t->p[P_GLIDE] & 127] << 2);
        v->apitch += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
    }
    m->adelta = (v->apitch >> 16) - v->pitch_cur;
    g = Q15_FROM_127(t->atg_vel) - v->again;
    v->again += g > -4 && g < 4 ? g : g / 4;
    m->again = v->again;
}

/* MULTIMODE FILTER (SPEC 2.5): a per-voice state-variable filter on the engines with no filter of
 * their own (engine_t.ufilt 1: all of them; ANALOG's VCF and NOISE's filter ARE this filter). FILTER page: K1 CUT (P_FREEA, 0..UF_STEPS: 30 Hz .. 16 kHz, core.h),
 * K2 RES (P_FREEB: the damping from 2.0, Q 0.5, to 0.145, Q 6.9, exponential in RES: about equal dB of peak a step; the 24 dB second stage's the same way), K3 MODE (P_FREEC: 0 LP, 64 BP, 127 HP and every blend between:
 * the SVF's low-pass, band-pass and high-pass outputs summed with weights), K4 SLOPE (P_FREED: 12 dB, or 24 dB: a second stage of
 * the same MODE, the two dampings a 4th-order Butterworth's, 1.848 and 0.765, RES narrowing the second down to 0.10).
 * The EFFECTIVE cut = CUT + every cutoff route (ENV 1 / ENV 2 / LFO 1 / LFO 2 FLT, the matrix's CUT; 1/256 dial steps, 63 steps = the
 * whole of the dial), per voice and block, clamped to 0..UF_STEPS; the accent's opening does not apply.
 * KEY TRK (P_KTRK): the effective cut also follows the played note (core.h UF_KT: -100..+100 %, around C3, ANALOG's KTR centre), added per voice
 * and block before the clamp, so the coefficient of uf_run just takes another cut (it is worked out every block anyway: nothing new in the hot loop, no click
 * on a turn); 0 adds nothing. With CUT at the open end a positive KEY TRK closes the notes below C3, so the bypass test below is on the effective cut.
 * BYPASS: MODE LP with the effective cut at the open end (RES and SLOPE do not matter there): the voice renders straight into the
 * part's buffer (no work, bit for bit as without a filter): the defaults. (A store with the older bipolar CUT is not read.)
 * KILL ZONES: within the last 4 dial steps at an end the output's share that the end closes fades to 0 (the low-pass and band-pass
 * shares to 30 Hz, the high-pass and band-pass ones to 16 kHz), so a filter fully closed is silent. The weights are worked out per
 * block (Q10) and ramp over it from the last block's (a MODE turn, a route through a kill zone: no click).
 * The filter is the trapezoidal SVF of dsp.c (unconditionally stable at any cutoff and resonance; the integrators
 * clamp at +-150000, the second stage's input at +-65536, the output goes through a soft knee at the voice's full level, 48000), run on
 * the voice AFTER its amplitude, in a scratch block (the engine renders into a cleared buffer, the filtered block is added to the
 * part's). It starts from rest (the integrators charged with the block's first sample: no step) when a voice starts or after a
 * bypass; the second stage starts charged with the first's low-pass state, and a SLOPE turned while it sounds fades the second stage
 * in (out) over one block */
static int32_t ucut_sm[NLIVE];                          /* each part's CUT dial as filter 1 reads it (Q8 dial steps; track_render slews it to P_FREEA) */
/* a part's CUT dial u (Q8) as filter 1 reads it: a quarter of the way a block (3 ms), exact landing (the dial and CC74 stepped 1.32 semitones at a block edge);
 * a jump of 8 steps or more (a sound load) is not slewed */
static __attribute__((noinline)) int32_t cut_slew(uint32_t ti, int32_t u)
{
    int32_t d = u - ucut_sm[ti], a = d < 0 ? -d : d;
    return ucut_sm[ti] = a > 2048 ? u : ucut_sm[ti] + (d < 0 ? -((a + 3) >> 2) : (a + 3) >> 2);
}
#define UF_TOP (UF_STEPS << 8)                          /* the open end, Q8 dial steps */
/* the two engines that lost their own filter (cloud job J, TWIN_FILTER_DESIGN_2 1.2): the accent (velocity over 110 opens the filter with the envelope) lifts BOTH filters on them, filter 1
 * (in its effective cutoff) and filter 2 even with LINK off (chain_f2.c f2_cut); on the other engines the lift stays the engine's own tone control and filter 2's linked cutoff */
#define ACCENT_BOTH(e) ((e) == &ENG_ANALOG || (e) == &ENG_NOISE)
#define UF_KZ (4 << 8)                                  /* the kill zones: 4 dial steps (= 1.0 in Q10, the weights' unit) */
static uint32_t exp2_neg(uint32_t x);                 /* (fx.c: 2^-x, x Q16, Q15) */
/* RES: the damping falls exponentially, 2^-(RES x 3.79 / 127), so every step narrows it by the same ratio (about equal dB of peak a step;
 * a linear law, 8192 - res * 7600 / 127, would give no peak at all below RES 48 and spend its resonance in the top 30 steps). The ends: 2.0 down to
 * 0.145 (Q 0.5 .. 6.9); the factory sounds' RES are set to the step of the same damping (tools/duell_sounds.py) */
#define UF_ACID(t) (!(t)->engine && (t)->p[P_E0] >= ACID_WAVE)   /* (acid_on, written out: the pictures do not make the audio path's inline copy a call) */
#define UF_K(t, res) UF_KM(res, 1956u)                /* damping, Q12: 12 dB, 8192 (2.0) down to 592 (0.145) (t: a part on WAVE ACID / ACSQ is pictured as 24 dB, uf_pic) */
#define UF_KM(res, m) ((int32_t)(exp2_neg((uint32_t)(res) * (m)) >> 2))
/* The pictures of WAVE ACID / ACSQ (ui_graph.c, twin_graph.c, ui_live.c): the diode ladder (acid_lad) drawn as a 24 dB low-pass with this law, whatever MODE and SLOPE say
 * (a 303 has neither), its cutoff at most UF_PIC_TOP. The law takes RES on to the edge of self-oscillation, as a 303 does (Open303's TeeBee filter at full RES): the same
 * exponential law over a wider span, the 24 dB second stage 0.765 down to 0.0070 (UF_K24BA 3500: 2^-6.78): a peak of about +38 dB at RES 127. Every other sound
 * keeps its law bit for bit */
#define UF_K24BA 3500u
#define UF_K24A 7568                                    /* 24 dB: the first stage's (1.848), the second's from 0.765 down with RES */
#define UF_K24B(t, res) UF_K24BM(res, UF_ACID(t) ? UF_K24BA : 1486u)   /* (0.765 down to 0.104, 3135 .. 425, the same way: 2^-(RES x 2.88 / 127); ACID: UF_K24BA) */
#define UF_PIC_TOP 7000u                              /* ACID's pictures: its cutoff's top in Hz (acid_coef's cap) */
/* a picture's MULTI FILTER on WAVE ACID / ACSQ: the weights of a low-pass, the 24 dB first stage, the cutoff at most UF_PIC_TOP; 1 = ACID (the picture is 24 dB), 0 = left as it was */
static __attribute__((noinline, unused)) int uf_pic(const track_t *t, int32_t *wl, int32_t *wb, int32_t *wh, int32_t *k1, uint32_t *fc)
{
    if (!UF_ACID(t))
        return 0;
    *wl = 1024, *wb = *wh = 0, *k1 = UF_K24A;
    *fc = *fc > UF_PIC_TOP ? UF_PIC_TOP : *fc;
    return 1;
}
#define UF_K24BM(res, m) ((int32_t)((exp2_neg((uint32_t)(res) * (m)) * 3135u) >> 15))
#define UF_KNEE 48000
static __attribute__((noinline)) void uf_coef(tsvf_t *f, int32_t idx, int32_t k) { tsvf_coef_k(f, idx, k); }   /* (one copy: a divide) */
/* ACID's filter (WAVE ACID / ACSQ, voice.c acid_on): the TB-303's diode ladder as Open303 models it (Robin Schmidt, MIT: TeeBeeFilter in its TB_303 mode, the
 * coefficient fits by mystran and kunn; work/fm1-x0x-upstream bass303.c is the same path in float), in integers:
 *   x -> a 44.5 Hz high-pass -> minus k times the output fed back through a 150 Hz high-pass (the 303's coupling in the loop: low notes keep their weight at
 *   high RES and the resonance is weaker at low cutoffs) -> a guard clip far above a note's level -> four coupled one-pole stages
 *   (each stage's current depends on its neighbours, unlike a Moog ladder: the resonance builds steeply and its peak sits below the stages' cutoff) -> times g2
 *   (the level make-up that grows with RES) -> a 24 Hz high-pass (Open303's after the VCA). The cutoff tops out at 7 kHz (v->ufw[2] is the limit: g2 / 8 is 31321 there at RES 127 and 46248 with the accent's level, of 65535; tools/gen_tables.py ACID_B0 / ACID_K); at that top it still runs (b22: never
 *   bypassed by the cutoff, the resonance is what an open 303 sounds like; only the BYPASS switch takes it out); RES is skewed as the
 *   303's pot, 1 - e^(-3 r); ax (v->acx, core.h ACID_XRES): the upper half of ACCENT raises RES and the level. The coefficients are worked out once a block and ramped over it. State: v->uf[0..3] the stages, v->s[4..7] the two
 *   high-passes and v->s[0..1] the output's (Q8 of the signal), v->ufw[0..2] the last block's b0 (Q16), k (Q9) and g2 (Q9) */
#define AL_HP1_B 65329                                  /* the input high-pass, 44.486 Hz: b0 = (1 + a1) / 2 and a1, Q16 */
#define AL_HP1_A 65122
#define AL_FB_B 64843                                   /* the feedback high-pass, 150 Hz */
#define AL_FB_A 64150
#define AL_OUT_B 65423                                  /* the output high-pass, 24.2 Hz (Open303's after the VCA) */
#define AL_OUT_A 65310
#define AL_GAIN 22                                      /* x 5.5: the ladder's level (g2 passes RES 0 at unity) up to the part's, as the filter before it */
static inline int64_t al_mul(int64_t a, int64_t b, int sh) { return (a * b) >> sh; }
static inline int32_t al_sat(int32_t t)                 /* a guard on the ladder's input, Q8 of the signal: tanh at 8 x 32768, far above a note's level (Open303 has none: it would
                                                         * add a low thump of its own); the bits below a unit added back */
{
    int32_t h = t >> 11;
    if (h <= -65536 || h >= 65536)
        return softclip(h < 0 ? -65536 : 65536) * 2048;
    return softclip(h) * 2048 + (t - h * 2048);   /* (x 2048, not << 11: h is signed) */
}
/* the block's coefficients (once a block, out of line in the flash: the per-sample loop below is what runs in RAM): cf[0] b0 (Q16), cf[1] k r (Q12), cf[2] g2 (Q12) */
static __attribute__((noinline)) void acid_coef(int32_t uc, const int16_t *p, int32_t ax, int32_t *cf)
{
    int32_t idx = clamp(40 + ((clamp(uc, 0, UF_TOP) * 99) >> 6), 0, 127 * 256), j = idx >> 9, f = (idx >> 1) & 255;
    int32_t res = clamp(p[P_FREEB], 0, 127);
    int32_t r = (int32_t)(((32768 - (int32_t)exp2_neg((uint32_t)(res * 2233 + (((127 - res) * res * ax) >> ACID_XRES)))) * 34485) >> 15);   /* the skewed RES, Q15 */
    int32_t b0 = ACID_B0[j] + (((ACID_B0[j + 1] - ACID_B0[j]) * f) >> 8);   /* (tools/gen_tables.py: Open303's fits at the cut index, Q16 and Q10) */
    int32_t kq = (ACID_K[j] + (((ACID_K[j + 1] - ACID_K[j]) * f) >> 8)) << 2;   /* Q12 */
    int32_t a = (int32_t)(((((int64_t)kq * 3855 >> 16) - 4096) * r) >> 15) + 4096;   /* g2 = 2 ((k / 17 - 1) r + 1) (1 + r), Q12 (3855 / 65536: 1 / 17) */
    int32_t g2 = (int32_t)(((int64_t)2 * a * (32768 + r)) >> 15);
    int32_t kr = (int32_t)(((int64_t)kq * r) >> 15);   /* k r, Q12 */
    g2 = (((g2 * AL_GAIN) >> 2) * (256 + ax)) >> 8;     /* .. and the voice's level into the part (AL_GAIN / 4), the accent's */
    cf[0] = b0; cf[1] = kr; cf[2] = g2;
}
#define UF_LAD 4u                                       /* v->uft: last ran the diode ladder */
static __attribute__((noinline)) void acid_lad(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const int16_t *p)
{
    int32_t cf[3], b0, kr, g2, i;
    int32_t y1 = v->uf[0], y2 = v->uf[1], y3 = v->uf[2], y4 = v->uf[3], hx = v->s[4], hy = v->s[5], fx1 = v->s[6], fy = v->s[7], ox = v->s[0], oy = v->s[1];
    int32_t b0a, ka, g2a, db0, dk, dg2;
    acid_coef(uc, p, v->acx, cf);
    b0 = cf[0]; kr = cf[1]; g2 = cf[2];
    if (v->uft != UF_LAD) {                             /* from rest (or from the multimode filter, whose state is not the ladder's) */
        y1 = y2 = y3 = y4 = hy = fx1 = fy = ox = oy = 0;
        hx = buf[0] * 256;                              /* (the high-pass starts at the first sample: no step) */
        v->ufw[0] = (int16_t)b0; v->ufw[1] = (int16_t)(kr >> 3); v->ufw[2] = (int16_t)(g2 >> 3);
    }
    v->uft = UF_LAD;
    b0a = v->ufw[0] << 16; ka = (v->ufw[1] << 3) << 12; g2a = ((uint16_t)v->ufw[2] << 3) << 12;   /* (the ramps: 16, 12, 12 more bits; g2 / 8 is up to 46250 with the accent's level: unsigned) */
    db0 = ((b0 << 16) - b0a) / (int32_t)n; dk = ((kr << 12) - ka) / (int32_t)n; dg2 = ((g2 << 12) - g2a) / (int32_t)n;
    for (i = 0; i < (int32_t)n; i++) {
        int32_t xin = buf[i] * 256, u, fbt, bq, kk, t;
        b0a += db0; ka += dk; g2a += dg2;
        bq = b0a >> 16; kk = ka >> 12;
        u = (int32_t)al_mul(AL_HP1_B, xin - hx, 16) + (int32_t)al_mul(AL_HP1_A, hy, 16);
        hx = xin; hy = u;
        fbt = (int32_t)al_mul(kk, y4, 12);
        fy = (int32_t)al_mul(AL_FB_B, fbt - fx1, 16) + (int32_t)al_mul(AL_FB_A, fy, 16);
        fx1 = fbt;
        t = al_sat(u - fy);
        y1 += (int32_t)al_mul(2 * bq, t - y1 + y2, 16);
        y2 += (int32_t)al_mul(bq, y1 - 2 * y2 + y3, 16);
        y3 += (int32_t)al_mul(bq, y2 - 2 * y3 + y4, 16);
        y4 += (int32_t)al_mul(bq, y3 - 2 * y4, 16);
        y1 = clamp(y1, -(1 << 29), 1 << 29); y4 = clamp(y4, -(1 << 29), 1 << 29);
        t = (int32_t)(al_mul(y4, g2a >> 12, 12) >> 1);  /* (x g2 / 2, Q8) */
        u = (int32_t)al_mul(AL_OUT_B, t - ox, 16) + (int32_t)al_mul(AL_OUT_A, oy, 16);
        ox = t; oy = u;
        buf[i] = soft_knee(u >> 8, UF_KNEE);
    }
    v->uf[0] = y1; v->uf[1] = y2; v->uf[2] = y3; v->uf[3] = y4;
    v->s[4] = hx; v->s[5] = hy; v->s[6] = fx1; v->s[7] = fy; v->s[0] = ox; v->s[1] = oy;
    v->ufw[0] = (int16_t)b0; v->ufw[1] = (int16_t)(kr >> 3); v->ufw[2] = (int16_t)(g2 >> 3);
}
/* Filter 1's loops (b24; the numbers of the one general loop they replace, bit for bit: tests/uf_test.c LOOPS keeps that loop as the reference). One call is ONE 12 dB stage over the block, in
 * place: b holds twice the stage's output, so b / 2 is the next stage's input as it was. 24 dB is the same stage run twice: one stage fits the unit's registers, the two in one loop did not.
 * A loop returns the block's peak; the soft knee is a pass of its own after the last stage, run only when the peak is above it. The block is always CTL samples */
#ifdef FM1_KEEP                                         /* (hal/fm1_sys.h, the unit; the host has no hal: there the same code without it) */
#define UF_KEEP(x) FM1_KEEP(x)
#else
#define UF_KEEP(x) (void)0
#endif
#define UF_LIM 150000                                   /* the integrators' clamp */
static inline int32_t uf_lim(int32_t v, int32_t lo, int32_t hi) { v = v > hi ? hi : v; return v < lo ? lo : v; }   /* (clamp() as two instructions on the unit) */
/* a steady low-pass: the output is the low-pass itself */
static __attribute__((noinline)) int32_t uf_lp(int32_t *b, int32_t *s, const tsvf_t *f)
{
    int32_t s1 = s[0], s2 = s[1], b1 = f->b1, a2 = f->a2, a3 = f->a3, sh = f->sh, r = 1 << (sh - 1), hi = UF_LIM, lo = -UF_LIM, pk = 0, *e = b + CTL;
    UF_KEEP(hi);
    UF_KEEP(lo);
    do {
        int32_t v3 = (*b >> 1) - s2, d1 = (b1 * s1 + a2 * v3 + r) >> sh, d2 = (a2 * s1 + a3 * v3 + r) >> sh, y;
        s1 = uf_lim(s1 + 2 * d1, lo, hi);
        d2 = 2 * d2 + s2;                               /* 2 v2 - s2 */
        y = d2 + s2;                                    /* 2 v2 */
        s2 = uf_lim(d2, lo, hi);
        *b++ = y;
        UF_KEEP(b);
        y = y < 0 ? -y : y;
        pk = y > pk ? y : pk;
    } while (b != e);
    s[0] = s1;
    s[1] = s2;
    return pk;
}
/* MODE between LP and BP, not moving: cb the band-pass's weight, cl the low-pass's (Q10), k the stage's damping */
static __attribute__((noinline)) int32_t uf_lb(int32_t *b, int32_t *s, const tsvf_t *f, int32_t k, int32_t cb, int32_t cl)
{
    int32_t s1 = s[0], s2 = s[1], b1 = f->b1, a2 = f->a2, a3 = f->a3, sh = f->sh, r = 1 << (sh - 1), hi = UF_LIM, lo = -UF_LIM, pk = 0, *e = b + CTL;
    UF_KEEP(hi);
    UF_KEEP(lo);
    do {
        int32_t v3 = (*b >> 1) - s2, d1 = (b1 * s1 + a2 * v3 + r) >> sh, v2 = (a2 * s1 + a3 * v3 + r) >> sh, v1 = s1 + d1, y;
        s1 = uf_lim(v1 + d1, lo, hi);
        d1 = v2;
        v2 += s2;
        s2 = uf_lim(v2 + d1, lo, hi);
        y = ((cb * ((k * v1) >> 12) + cl * v2) >> 9) & ~1;   /* twice the Q10 sum */
        *b++ = y;
        UF_KEEP(b);
        y = y < 0 ? -y : y;
        pk = y > pk ? y : pk;
    } while (b != e);
    s[0] = s1;
    s[1] = s2;
    return pk;
}
/* any MODE, and while the weights move: w their ramp (input, band-pass, low-pass: Q15, and their steps a sample), k the stage's damping */
static __attribute__((noinline)) int32_t uf_mix(int32_t *b, int32_t *s, const tsvf_t *f, int32_t k, const int32_t *w)
{
    int32_t s1 = s[0], s2 = s[1], b1 = f->b1, a2 = f->a2, a3 = f->a3, sh = f->sh, r = 1 << (sh - 1), hi = UF_LIM, lo = -UF_LIM, pk = 0, *e = b + CTL;
    int32_t ax = w[0], ab = w[1], al = w[2], dx = w[3], db = w[4], dl = w[5];
    UF_KEEP(hi);
    UF_KEEP(lo);
    do {
        int32_t x = *b >> 1, v3 = x - s2, d1 = (b1 * s1 + a2 * v3 + r) >> sh, v2 = (a2 * s1 + a3 * v3 + r) >> sh, v1 = s1 + d1, y;
        s1 = uf_lim(v1 + d1, lo, hi);
        d1 = v2;
        v2 += s2;
        s2 = uf_lim(v2 + d1, lo, hi);
        ax += dx;
        ab += db;
        al += dl;
        y = (((ax >> 5) * x + (ab >> 5) * ((k * v1) >> 12) + (al >> 5) * v2) >> 9) & ~1;
        *b++ = y;
        UF_KEEP(b);
        y = y < 0 ? -y : y;
        pk = y > pk ? y : pk;
    } while (b != e);
    s[0] = s1;
    s[1] = s2;
    return pk;
}
static inline __attribute__((always_inline)) void uf_copy(int32_t *o, const int32_t *b)
{
    int32_t *e = o + CTL;
    do {
        *o++ = *b++;
        UF_KEEP(o);
        UF_KEEP(b);
    } while (o != e);
}
/* the second stage's output b slid towards the first's, y: w the second's share (of 32), dw its step a sample; the peak, as the loops */
static inline __attribute__((always_inline)) int32_t uf_share(int32_t *b, const int32_t *y, int32_t w, int32_t dw)
{
    int32_t pk = 0, *e = b + CTL;
    do {
        int32_t a = *y++ >> 1, c = *b >> 1;
        w += dw;
        c = (a + (((c - a) * w) >> 5)) * 2;
        *b++ = c;
        UF_KEEP(b);
        UF_KEEP(y);
        c = c < 0 ? -c : c;
        pk = c > pk ? c : pk;
    } while (b != e);
    return pk;
}
/* one stage by the loop that fits: kind 2 a steady low-pass, 1 a steady LP .. BP, 0 any */
static __attribute__((noinline)) int32_t uf_stage(int32_t *b, int32_t *s, const tsvf_t *f, int32_t k, const int32_t *w, uint32_t kind)
{
    return kind == 2u ? uf_lp(b, s, f) : kind ? uf_lb(b, s, f, k, w[1] >> 5, w[2] >> 5) : uf_mix(b, s, f, k, w);
}
/* the soft knee over the block (range X, tools/ram_fns_x.py) */
static __attribute__((noinline)) void uf_knee(int32_t *b)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        b[i] = soft_knee(b[i], UF_KNEE);
}
/* one voice's block through the filter, in place: uc the effective cut (Q8 dial steps), p the part's values (RES MODE SLOPE); WAVE ACID / ACSQ take acid_lad instead (uf_filt). n is always CTL (the loops do not read it) */
static __attribute__((noinline)) void uf_run(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const int16_t *p)
{
    tsvf_t f;
    uint32_t i, s24 = p[P_FREED] == 2, two, kind, was = v->uft;
    int32_t md = clamp(p[P_FREEC], 0, UF_HP), res = clamp(p[P_FREEB], 0, 127), k = s24 ? UF_K24A : UF_KM(res, 1956u);
    int32_t bl = 0, blend = 0;                           /* MORPH: the two ends' SLOPEs cross-faded, 0 (12 dB) .. 32 (24 dB) */
    int32_t wb = md <= 64 ? md << 4 : ((UF_HP - md) * 65) >> 2, wl = md < 64 ? 1024 - wb : 0, wh = md > 64 ? 1024 - wb : 0;   /* MODE: LP .. BP
                                                         * .. HP (Q10; 1024 / 63 a step above BP, no divide) */
    int32_t gl = uc < UF_KZ ? uc : UF_KZ, gt = UF_TOP - uc < UF_KZ ? UF_TOP - uc : UF_KZ, idx = 40 + ((uc * 99) >> 6);
    int32_t cx = (wh * gt) >> 10, cb = ((((wb * gl) >> 10) * gt) >> 10) - cx, cl = ((wl * gl) >> 10) - cx;   /* the output: cx x + cb band-pass
                                                         * + cl low-pass (Q10; the kill zones in them), this block's */
    int32_t w[6], y1[CTL], fd = 0, pk;
    if (v->msl) {                                        /* (v->msl: the part's MXF slope weight, bit 15 set when the other end is 24 dB; track_render sets it) */
        int32_t b24 = v->msl & 0x8000u ? 32 : 0;
        bl = s24 ? 32 : 0;
        bl += ((b24 - bl) * (int32_t)(v->msl & 0x7FFFu)) >> 15;
        s24 = bl >= 32;
        blend = bl > 0 && bl < 32;
        if (blend)
            k = UF_KM(res, 1956u) + (((UF_K24A - UF_KM(res, 1956u)) * bl) >> 5);   /* (the first stage's damping between the two) */
    }
    if (!was) {                                         /* from rest: no ramp */
        v->uf[0] = v->uf[1] = 0;
        v->ufw[0] = (int16_t)cx; v->ufw[1] = (int16_t)cb; v->ufw[2] = (int16_t)cl;
    } else if (!blend && !v->msl && was != 1u + s24) {   /* (a morph that already faded the second stage out: no second fade at its rounded end) */
        fd = s24 ? 1 : -1;                              /* SLOPE turned while sounding: the second stage fades in (out) over the block */
    }
    if (!cx && !v->uf[0] && !v->uf[1] && (!was || (uint32_t)(buf[0] + 32) <= 64u))
        v->uf[1] = buf[0] >> 1;                         /* (no high-pass share: the low-pass charged with the signal, no step at the start. At the start only, or while there is next to no signal (a slow
                                                         * attack): nearly shut, both states can pass 0 under a sounding note, and the charge was then a click, b22) */
    two = s24 || blend;
    v->uft = (uint8_t)(1u + two);
    if (two && was != 2u) {                             /* the second stage starts: charged with the first's low-pass */
        v->uf[2] = 0;
        v->uf[3] = v->uf[1];
    }
    w[0] = v->ufw[0] * 32; w[1] = v->ufw[1] * 32; w[2] = v->ufw[2] * 32;   /* (CTL 32: the weights ramp, Q15, exactly onto this block's) */
    w[3] = cx - v->ufw[0]; w[4] = cb - v->ufw[1]; w[5] = cl - v->ufw[2];
    v->ufw[0] = (int16_t)cx; v->ufw[1] = (int16_t)cb; v->ufw[2] = (int16_t)cl;
    kind = w[3] | w[4] | w[5] | cx ? 0 : cb || cl != 1024 ? 1 : 2;   /* (uf_stage) */
    uf_coef(&f, idx, k);
    pk = uf_stage(buf, v->uf, &f, k, w, kind);
    if (two || fd) {                                    /* 24 dB: the same MODE again */
        if (blend | fd)                                 /* (the first stage alone, for the mix below) */
            uf_copy(y1, buf);
        if (pk > 131072)                                /* (the second stage's input at +-65536) */
            for (i = 0; i < CTL; i++)
                buf[i] = clamp(buf[i], -131072, 131072);
        k = UF_K24BM(res, 1486u);
        uf_coef(&f, idx, k);
        pk = uf_stage(buf, v->uf + 2, &f, k, w, kind);
        if (blend | fd)                                 /* the second stage's share, of 32: the MORPH's, or a line over the block (in, out) */
            pk = uf_share(buf, y1, blend ? bl : fd > 0 ? 0 : 32, fd);
    }
    if (pk > UF_KNEE)
        uf_knee(buf);
}
/* filter 1 on a voice's block: ACID's diode ladder on WAVE ACID / ACSQ, else the multimode filter */
static inline __attribute__((always_inline)) void uf_filt(voice_t *v, int32_t *buf, uint32_t n, int32_t uc, const int16_t *p, uint32_t acid)
{
    if (acid)
        acid_lad(v, buf, n, uc, p);
    else {
        if (v->uft == UF_LAD)                           /* (off the ladder: its state is not the multimode filter's, so from rest) */
            v->uft = 0;
        uf_run(v, buf, n, uc, p);
    }
}
/* one voice of a ufilt engine with the filter on: the engine into a cleared scratch block, filtered, added to dst */
static __attribute__((noinline)) void uf_voice(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n,
                                               const vmod_t *m, int32_t uc)
{
    int32_t tmp[CTL];
    uint32_t i;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        tmp[i] = 0;
    e->render(t, v, tmp, n, m);
    uf_filt(v, tmp, n, uc, t->p, acid_on(t));
    for (i = 0; i < n; i++)
        dst[i] += tmp[i];
}
/* The bypass edge without a click (CUTOFF turned between 81 and the open end 82 would crackle, #83 TINE ROOM sits at 82). The
 * bypass (MODE LP, the effective cut at the open end) is dry; the filter one step below is a low-pass near 16 kHz with its own phase and
 * soft knee, and it starts from rest: the step between the two would be ~4 x the music's sharpest. A voice that crosses the edge while it
 * sounds has one block cross-faded: in = the filter starts (from rest) and the block goes from the dry signal to the filter's;
 * out = the filter runs one more block at the open end and the block goes from it to the dry signal. Out of line, in the flash, as
 * uf_voice: with CHAIN_ALL a voice's filter and its bypass edge run in the voice chain (voice_chain.c chain_f1), and these two only in the fade of an engine switch (at most 4 blocks) from an
 * ANALOG sound with the filter bypassed to a sound whose P_E0 is ACID_WAVE or more: track_render's `acid` is read before the fade puts the old values back, chain_f1_on asks after.
 * A voice that never crosses, and a note's start, play bit for bit as without it. v->uft 3: bypassed while sounding (the next filtered block fades in); 0: from rest (a new note) */
#define UF_BYP 3u
static __attribute__((noinline)) void uf_edge(const engine_t *e, track_t *t, voice_t *v, int32_t *dst, uint32_t n, const vmod_t *m, int32_t uc, int in)
{
    int32_t tmp[CTL], dry[CTL];
    uint32_t i;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        tmp[i] = 0;
    e->render(t, v, tmp, n, m);
    for (i = 0; i < n; i++)
        dry[i] = tmp[i];
    uf_filt(v, tmp, n, uc, t->p, acid_on(t));
    for (i = 0; i < n; i++) {
        int32_t w = (int32_t)(in ? i + 1u : n - 1u - i);  /* (the filter's share, of n) */
        dst[i] += dry[i] + (tmp[i] - dry[i]) * w / (int32_t)n;   /* (32-bit: |a difference| < 2^18, x 32) */
    }
}
#include "voice_chain.c"                                /* the voice chain (voice_chain.h), its stage hooks chain_f2.c / chain_sub.c and its sequence; uf_run, uf_voice, uf_edge as they are */
/* MASTER TUNE: G_TUNE is the frequency of A4 in 0.1 Hz (TUNE_MIN 4153 .. TUNE_MAX 4662, TUNE_DEF 4400 = 440.0 Hz); a value outside the range (an older
 * project's cents, a stray write) reads as 440.0. The offset 1200 log2(f / 440) is worked out ONCE, when the value changes (tune_get: the last value is kept), in the form
 * the voice already adds: whole 1/16 semitones (*u) and a rest in 1/4096 of the increment (*f; 1 ct = 2.367), both towards zero. log2 by repeated squaring
 * (Q30, 24 bits), integers only. The rest is on the 1/4096 grid, so the pitch is within 0.21 ct of the exact one (440.0 is exactly 0 / 0: the sound of TUNE 0). */
static int16_t tune_key = TUNE_DEF;
static int16_t tune_u, tune_f;
static void tune_get(int32_t *u, int32_t *f)
{
    int32_t g = song.g[G_TUNE];
    if (g != tune_key) {
        int32_t su = 0, sf = 0;
        if (g >= TUNE_MIN && g <= TUNE_MAX && g != TUNE_DEF) {
            uint64_t x = ((uint64_t)(g > TUNE_DEF ? g : TUNE_DEF) << 30) / (uint64_t)(g > TUNE_DEF ? TUNE_DEF : g);   /* the ratio >= 1, Q30 */
            uint32_t l = 0, i, w, r;
            for (i = 0; i < 24u; i++) {
                x = (x * x) >> 30;
                l <<= 1;
                if (x >= (2ull << 30)) {
                    x >>= 1;
                    l |= 1u;
                }
            }
            w = l * 192u;                              /* 1/16 semitones, Q24 (a 1/16 semitone = 6.25 ct) */
            r = (uint32_t)((((uint64_t)(w & 0xFFFFFFu)) * 14794u / 1000u + (1u << 23)) >> 24);   /* the rest: 6.25 ct x 2.367 = 14.794 per 1/16 semitone */
            su = (int32_t)(w >> 24);
            sf = (int32_t)r;
            if (g < TUNE_DEF)
                su = -su, sf = -sf;
        }
        tune_key = (int16_t)g;
        tune_u = (int16_t)su;
        tune_f = (int16_t)sf;
    }
    *u = tune_u;
    *f = tune_f;
}
/* ACID's level for the block (Q15): fixed (ACID_BASE), and ENV 2 adds a bump: 0.45 of it on a plain note, up to unity on an accent (Open303's VCA). acg: the ACCENT knob, 64 the middle: the accent's part of
 * the bump x acg / 64, held at unity (above it the amp ramp's multiplies overflow), so above the middle the accent stays loud longer; and there v->acx: RES, the ladder's level and DRV (core.h ACID_XRES) */
static __attribute__((noinline)) int32_t acid_level(voice_t *v, int32_t acg)
{
    int32_t b = ACID_BASE * 45 / 100, e2 = v->env2 >> 9, ax = 0;
    if (v->vel > ACCENT_V0) {
        b += ((32767 - ACID_BASE - ACID_BASE * 45 / 100) * acg) >> 6;
        if (acg > 64)
            ax = ((acg - 64) * e2) >> 14;
    }
    v->acx = (uint8_t)((v->acx * 3 + ax) >> 2);         /* (in and out within 3 ms; exactly 0 again) */
    b = ACID_BASE + mulq15(b, e2);
    return b < 32767 ? b : 32767;
}
/* ACID, once a block (after the envelopes' steps are made: it changes this block's): the 303's accent sweep capacitor y (Q15), charged from the accented note's ENV 2 and run down
 * again; it keeps its charge across notes, so accents in a row climb (track_render blends it with the direct pulse by RES). An accented note's ENV 2 decays in ACID's own short time, or in the
 * sound's Decay when that is shorter.
 * With ENV 2's ATK under ACID_SNAP (1.4.0-b16, the factory 303s) the accent snaps: a decay of 89 ms, the capacitor's 60 / 115 ms, so that the push is at its highest ~70 ms into the note, inside a
 * short sixteenth at 125 BPM (it was 138 ms), and an accented note rings on for ~17 ms after the key instead of 2. From ACID_SNAP up (every 303 saved before b16: ATK was 15) it is the accent of
 * before, bit for bit: one knob is the comparison */
static __attribute__((noinline)) void acid_accent(track_t *t)
{
    const voice_t *v0 = &t->v[0];
    uint32_t acc = v0->vel > ACCENT_V0, snap = t->p[P_E2ATK] < ACID_SNAP, dec = ENV_EXP[snap ? ACID_ACCDEC_S : ACID_ACCDEC];
    int32_t x = v0->gate && acc ? v0->env2 >> 9 : 0, y = t->acid_y;
    if (x > y)
        y += ((x - y) * (snap ? ACID_CHG_S : ACID_CHG)) >> 15;
    else
        y -= ((y * (snap ? ACID_DRN_S : ACID_DRN)) >> 15) + (y > 0);
    t->acid_y = (int16_t)y;
    if (!acc)
        return;
    if (dec > t->esk2[1])
        t->esk2[1] = dec;
    if (snap && !v0->gate && t->esk[2] > ENV_EXP[ACID_RING_S])
        t->esk[2] = ENV_EXP[ACID_RING_S];
}
/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    const mod_win_t *mod = &MODW(t);
    uint32_t msl = MXF(t).on && MXF(t).w[MX_SLOPE] ? MXF(t).w[MX_SLOPE] | (MXF(t).b[MX_SLOPE] == 2u ? 0x8000u : 0u) : 0u;   /* the filter's SLOPE cross-fade (uf_run) */
    const part_scr_t *scr = &pscr[PART_OF(t)];          /* (SPREAD: this part's scratch and flag, set by fx.c part_voice) */
    int32_t *spread_buf = (int32_t *)scr->sbuf;
    uint32_t spread_on = scr->spread_on;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* DUELL (SPEC 2.4, the classic arrangement): ENV 2 DEST / LFO 2 DEST, their own depths: either set, that one runs
     * (as when the matrix reads it); all 0, neither costs anything (every sound of before) */
    uint32_t acid = acid_on(t);                         /* ACID */
    int32_t acg = acid ? 64 + (t->xf_on ? t->pe_old[5] : p[P_E5]) : 0;              /* .. its ACCENT knob, 0..127, 64 the middle (stored 0; an engine switch's fade: the old sound's): the push and the level burst x acg / 64 (the burst's full at 64); above it v->acx too */
    uint32_t e2on = acid || (mod->on && mod->e2) || p[P_E2FLT] || (p[P_TWTYPE] && XV(t, X_ENV2));   /* (TWIN FILTER: filter 2's ENV 2 amount; ACID: its ENV 2 is the accent's sweep) */
    uint32_t l2on = (mod->on && mod->l2) || (p[P_TWTYPE] && XV(t, X_LFO2));   /* (LFO 2 DEST's PITCH / MULTI CUTOFF / TIMBRE cards do not act: they reach the engine through the matrix) */   /* (.. and its LFO 2 amount) */
    int32_t tune, tune_fine;                           /* MASTER TUNE (tune_get above): whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
    tune_get(&tune, &tune_fine);
    if (ti >= NLIVE)                                   /* DUELL: a hidden part never renders (no engine memory) */
        return 0;
    {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    uint32_t nr = 0, fade = t->xf_on && t->xf, abits = atgt_bits(t), uf = e->ufilt;
    int32_t ucut0 = uf ? cut_slew(ti, clamp(p[P_FREEA], 0, UF_STEPS) << 8) : 0;   /* the multimode filter's dial (Q8), slewed */
    int16_t pe_new[8];
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (mod->on && mod->ldep < 32767)                     /* the matrix's DEPTH (mod.c) */
        lfo = mulq15(lfo, mod->ldep);
    lfo = mx_slew(t, NMSLOT, lfo);                      /* (hunt1: LFO 1's value for its own depths (VIB, CUT, SHP, AMP) moves at most MX_SLEW a block like a matrix source's: a saw's or a square's edge, an S&H step or
                                                         * a restart of the LFO glides over 5 to 10 blocks (3.6 to 7.3 ms) instead of stepping the pitch / cutoff / shape at one block boundary; an LFO that moves less passes unchanged) */
    if (spread_on)
        spread_clear(spread_buf);
    if (fade)                                           /* engine switch: the old engine, its own values */
        for (i = 0; i < 8u; i++) {
            pe_new[i] = t->p[P_E0 + i];
            t->p[P_E0 + i] = t->pe_old[i];
        }
    else if (!t->xf_on && t->eng_req == t->engine)      /* the engine's own values, for a later fade: the ones that sound, the MORPH's and the matrix's in them (b27: they were the */
        for (i = 0; i < 8u; i++)                        /* stored ones, so a part on side B faded with side A's MODEL or TABLE) */
            t->pe_old[i] = MXF(t).on && MXF(t).w[MX_E0 + i] >= 16384u ? MXF(t).b[MX_E0 + i] : t->p[P_E0 + i];   /* (a cross-faded choice: the louder end) */
    track_lfo_tick(t);
    if (l2on)                                           /* DUELL: LFO 2, read by the matrix or LFO 2 DEST */
        lfo_tick(t, &t->lfo2, P_L2RATE, P_L2SYNC, 0);
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
    if (e2on)                                           /* DUELL: ENV 2, read by the matrix or ENV 2 DEST */
        esync2_coef(t);
    if (acid)
        acid_accent(t);                                 /* the accent's sweep, its decay and its ring */
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
        e->block(t);
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch, vf;
        if (!v->active)
            continue;
        {
            env = env_tick(t, v);
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                int d = e->done(t, v);
                if (d == 1) {
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->env = v->env_out = 0;
                    continue;
                }
                if (d) {                                /* 2: the cull of an inaudible tail (fm6_core.c): fade it over this block and end it, as the one-block fade of a voice_kill */
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->env = env = 0;
                } else {
                    v->env = 1 << 24;                   /* (the ADSR's release never ends it) */
                    env = 32767;
                }
            }
            if (e2on)                                   /* DUELL: ENV 2 (read by the matrix or ENV 2 DEST) */
                env2_tick(t, v);
            if (t->cy)                                  /* CYCLE (cycle.c), read by an active matrix slot: ticked here, not in mod_voice (hot RAM) */
                cycle_tick(t, v);
            if (e->amp)                                 /* the engine's own amplitude curve */
                env = e->amp(t, v, env);
            m.envq15 = e->ownenv ? 0 : env;
            m.amp1 = e->ownenv ? env : mulq15(env, Q15_FROM_127(v->vel));
            if (acid)
                m.amp1 = mulq15(env, acid_level(v, acg));
            if (v->xg)                                  /* LAYER XFADE (core.h mix_xf): the note's share between the parts */
                m.amp1 = mulq15(m.amp1, v->xg);
            if (p[P_LD_AMP] && !BYP(t, BY_LFO1))
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, Q15_FROM_127(p[P_LD_AMP])));
            if (fade)                                   /* linear to 0 over the fade */
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16 || v->gfrac) {   /* glide (glide_set), in 1/65536 of a 1/16 st */
            int32_t q = v->pitch_cur * 65536 + v->gfrac, d = v->pitch16 * 65536 - q;
            int32_t st = v->gstep ? v->gstep : (int32_t)(ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 40) & 127] << 2);   /* RATE (slide: GLD 40's) */
            if (acid) {                             /* ACID: the 303's RC lag, the same time for a semitone or an octave. GLIDE TIME sets it (b22): d / 32 a tick at 61, the 303 sounds' value, and at 0 (tau 23 ms: 90 % in
                                                     * 53 ms, 99 % in 106 ms), the others by the time table. The last bit in one step */
                uint32_t k = (uint32_t)(((uint64_t)ENV_LIN[(p[P_GLIDE] ? p[P_GLIDE] : 61) & 127] * 920u) >> 17);
                st = (int32_t)(((uint64_t)(uint32_t)(d < 0 ? -d : d) * (k < 32768u ? k : 32768u)) >> 15);
                if (!st)
                    st = d < 0 ? -d : d;
            }
            q += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
            v->pitch_cur = q >> 16;
            v->gfrac = (uint16_t)q;
        }
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled) {
            v->lastc = v->lastd = 0;
            continue;
        }                                   /* held at a silent sustain (SUS 0): nothing to render */
        pitch = (lfo * DEP_AMT(p[P_LD_PIT]) * 3 >> 11) + (m.envq15 * DEP_AMT(p[P_ED_PIT]) * 3 >> 11);   /* LFO and ENV PIT in 1/256 st: the 1/16 st below it goes to the fine factor, not lost */
        m.pitch16 = clamp(v->pitch_cur + tune + bend16 + (pitch >> 4), 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        vf = v->fine + tune_fine + bend_fine + ((v->gfrac * 947) >> 22) + ((pitch & 15) * 947 >> 10);   /* (gfrac: 1/65536 of 1/16 st = 14.8 fine) */
        m.fine = vf;
        if (vf)                                         /* residual below 1/16 semitone */
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * vf);
        m.cutoff = ((lfo * DEP_AMT(p[P_LD_FLT])) >> 7) +
                   (((E2Q(t, v)) * DEP_AMT(p[P_E2FLT])) >> 7); /* (AMP ENV's and LFO 2's cutoff depths do not act; FILTER ENV's MULTI CUTOFF and LFO 1's stay) */
        if (e == &ENG_NOISE)                            /* NOISE's DRFT wander of the cutoff, worked out by the block before (eng_noise.c): filter 1's, one block late */
            m.cutoff += v->s[0];
        m.acc1 = 0;
        if (acid) {                                     /* ACID: the accent sweep, the 303's RES pot gang: the accented note's own ENV 2 (a sharp pulse) at RES 0, the capacitor (rounder,
                                                         * later, stacking) at RES 127, mixed between (a 303 is a low-pass: it opens upward) */
            int32_t res = clamp(p[P_FREEB], 0, 127), dir = v->vel > ACCENT_V0 ? v->env2 >> 9 : 0;
            m.cutoff += m.acc1 = ((((127 - res) * dir + res * t->acid_y) / 127) * (acg * (ACID_PUSH / 64))) >> 15;
            if (p[P_E2FLT] > 0)                         /* .. and the 303's ENV MOD: more of it lowers where the sweep rests as it raises the peak (0.3 of the sweep below the knob, Open303) */
                m.cutoff -= (DEP_AMT(p[P_E2FLT]) * 9830) >> 7;
        } else if (ACCENT_VEL(v) > 110 && (uf != 1u || ACCENT_BOTH(e)))   /* accent opens the filter with the env: filter 1 on the three engines whose own filter went (ACCENT_BOTH), the engine's own tone control on the others (below) */
        {
            int32_t al = accent_lift(ACCENT_VEL(v), m.envq15);
            if (ACCENT_BOTH(e))
                al = m.acc1 = accent_dir(al, accent_dir_mode(p[P_FREEC]));   /* filter 1 opens the way its MODE opens (LP up, HP down, BP none) */
            m.cutoff += al;
        }
        m.shape = (64 << 8) + ((lfo * DEP_AMT(p[P_LD_SHP])) >> 7) + ((m.envq15 * DEP_AMT(p[P_ED_SHP])) >> 7);   /* (FILTER ENV's and LFO 2's TIMBRE depths do not act) */
        m.amask = abits;                                /* ARP TARGET (SPEC 2.3): 0, every unit on the root */
        if (abits)
            atg_voice(t, v, &m);
        if (mod->on) {                                   /* the modulation matrix (mod.c) */
            mod_voice(t, v, &m);
            if (t->cy)                                   /* its second list (cloud job B, mod.c): CYCLE's per-note routes, after mod_voice .. */
                mod_cycle_voice(t, v, &m);
            t->venv = m.envq15;                          /* .. and this voice's ENV for filter 2's sum (mod_f2_voice, called by the chain) */
        }
        if (e == &ENG_WAVE && p[P_E6])                  /* WAVE STEPS (eng_wave.c): POS lands on one of STEPS places; the block ramp is the cross-fade between two steps */
            wave_steps(t, v, &m);
        m.ucn = UF_TOP;                                         /* filter 1's effective cutoff without the accent (core.h vmod_t): set below / by chain_uc where the engine has the multimode filter */
        int32_t *dst = spread_on > v->side ? spread_buf : out, b0 = dst[0], bn = dst[n - 1], bm = dst[n - 2];   /* (the voice's own contribution is what it adds to dst) */
#define VSTEP() do { if (v->offp | v->offn) voice_step(v, dst, b0, n); v->lastc = dst[n - 1] - bn; v->lastd = v->lastc - (dst[n - 2] - bm); } while (0)
        {
            uint32_t on = chain_on(t, v) | chain_f1_on(e, t, v, &m, ucut0);   /* the voice chain: TWIN / SUB on, or (CHAIN_ALL, voice_chain.h) filter 1 runs */
            if (on | (v->chn == VCH_RUN)) {      /* the voice chain (cloud job B, voice_chain.c): engine, SUB, filter 1, filter 2, then the amp; a voice entering or leaving it is cross-faded over a block */
                chain_block(e, t, v, dst, n, &m, ucut0, msl, on);
                VSTEP();                                /* (hunt3 + cloud: the re-strike step cancellation sees the chain's output too) */
                nr++;
                continue;
            }
        }
        v->chn = VCH_OFF;
        if (uf) {                                       /* the multimode filter: the cutoff routes are its own */
            v->msl = (uint16_t)msl;
            int32_t ucn, uc = uc_eff(t, v, &m, ucut0, &ucn);   /* the effective cut: the dial plus every route (and the key), TIDE's crossing dip included; ucn the same without the accent (filter 2 LINK, NOISE's make-up) */
            m.cutoff = accent_lift(ACCENT_VEL(v), m.envq15);   /* the routes are the filter's, whatever CUT is; the accent's lift stays the engine's own (its tone control, as ever) */
            m.ucn = ucn;
            if (v == &t->v[t->m_vi % NVOICE])
                t->lvc = (uint8_t)(uc >> 7);            /* TIDE live graphs: the FILTER page's tick (ui_live.c); written only */
            if ((uc < UF_TOP || p[P_FREEC] > 0 || acid) && !BYP(t, BY_MULTI)) {   /* (the bypass: MODE LP, the effective cut at the open end; or the BYPASS switch. ACID's ladder has no open end: only the switch) */
                if (v->uft == UF_BYP) {                 /* (out of the bypass while sounding: from rest, faded in over the block) */
                    v->uft = 0;
                    uf_edge(e, t, v, dst, n, &m, uc, 1);
                } else {
                    uf_voice(e, t, v, dst, n, &m, uc);
                }
                VSTEP();
                nr++;
                continue;
            }
            if (v->uft && v->uft != UF_BYP) {           /* (into the bypass while sounding: the filter's last block fades to dry) */
                uf_edge(e, t, v, dst, n, &m, UF_TOP, 0);
                v->uft = UF_BYP;
                VSTEP();
                nr++;
                continue;
            }
            v->uft = UF_BYP;                            /* bypassed while it sounds (the filter from rest, faded in, if it comes back) */
        }
        e->render(t, v, dst, n, &m);                    /* (SPREAD: the left ones) */
        VSTEP();
        nr++;
    }
    if (spread_on)
        spread_sum(out, spread_buf);                                /* out: every voice; spread_buf: the left ones */
    if (fade) {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = pe_new[i];
        t->xf--;
    }
    return nr;
}
