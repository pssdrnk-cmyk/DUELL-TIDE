/* SPDX-License-Identifier: GPL-3.0-only */
/* Small engine fixes of lane P / Q / S of the 2026-11-04 audit that need no test of their own. build/host/engleft_test (host_tests.sh engleft):
 *   G07x ARP TARGET with ARP SEQ honours a TIE like the note arp does (seq.c atg_fire): the gate of a note followed by two TIEs is three steps and a bit, and the TIE steps
 *        leave it open (they used to close it: a rest)
 *   U06  the ARP pages' picture and the arp share one note order (seq.c arp_index): every MODE gives the same places from the first step as arp_pick, WALK and RANDOM stay in range
 *   S10  a motion lock (or any automation) on PATCH TRIM and the CHORUS / DELAY / REVERB sends is ramped across the block like a matrix route's move (mod.c motion_mix,
 *        fx.c mix_ramp): a lock that doubles TRIM on a held sine leaves no step at the block seam (the first difference at the seam under 10 x the steady maximum, a step gave 76 .. 124)
 *   P14  ANALOG's DRV 0 -> 1 is not a step (eng_analog.c an_drive): the level of a held saw changes by less than 0.4 dB (it was 0.9 dB), DRV 8 and up as before
 *   P13  the velocity accent in UNISON (core.h ACCENT_VEL): the accent reads the key's velocity; UNISON lowers the voice's own velocity (vel * 36 / 100), which never
 *        reached the accent's 111, so a hard key never opened the filter there
 *   b22  ANALOG's OSC 2 INTERVAL (E7, INT2, -24..24 semitones): OSC 2 at that interval on every WAVE (an octave under it on SUB; on SYNC the sweep starts there), DTN on top; 0 is the
 *        increment OSC 2 always had; on the 303 waves the value changes nothing, bit for bit; the pitch follows the arp's under ARP TARGET OSC B */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("engleft: %-110s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static uint32_t eng_by_name(const char *n)
{
    uint32_t e;
    for (e = 0; e < NENGINES; e++)
        if (str_eq(ENGINES[e]->name, n))
            return e;
    return 0;
}
static track_t *fresh(const char *eng)
{
    uint32_t k;
    track_t *t = &trk[0];
    memset(dly_buf, 0, sizeof dly_buf);
    memset(&fx, 0, sizeof fx);
    vage = 0;
    rng_state = 0x1234567u;
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    for (k = 0; k < NPART; k++)
        host_preset(&trk[k], k ? 0u : eng_by_name(eng), 0);
    for (k = 1; k < NPART; k++)
        trk[k].p[P_MUTE] = 1;
    song.sel = 0;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    return t;
}

/* P13: the velocity the accent reads (voice.c track_render, voice_chain.c, chain_f2.c all use ACCENT_VEL) for a key at vel */
static uint32_t accent_vel(uint32_t mode, uint32_t vel, uint32_t *own)
{
    track_t *t = fresh("ANALOG");
    t->p[P_VOICE] = (int16_t)mode;
    trk_note_on(t, 48, vel);
    *own = t->v[0].vel;
    return ACCENT_VEL(&t->v[0]);
}

/* P14: the RMS (dB) of a held ANALOG saw (OSC 2 off) at DRV drv */
static double drive_db(int drv)
{
    int32_t o[2 * CTL];
    track_t *t = fresh("ANALOG");
    double e = 0;
    uint32_t b, k;
    t->p[P_E0] = 0;
    t->p[P_E2] = 0;
    t->p[P_E3] = 0;
    t->p[P_E6] = (int16_t)drv;
    t->p[P_SUS] = 127;
    t->p[P_FREEA] = 82;
    trk_note_on(t, 48, 127);
    for (b = 0; b < 120u; b++) {
        mix_block(o, CTL);
        if (b >= 60u)
            for (k = 0; k < CTL; k++)
                e += (double)o[2u * k] * o[2u * k];
    }
    return 10 * log10(e / (60.0 * CTL) + 1e-9);
}

/* S10: a held low sine; TRIM (or a send) set to value v by a motion lock between two blocks; the biggest first difference across the seam against the biggest inside the blocks */
static double seam_ratio(uint32_t id, int v, int32_t base)
{
    int32_t o[2 * CTL], last = 0, dmax = 0, dseam = 0;
    track_t *t = fresh("ANALOG");
    uint32_t b, k;
    t->p[P_E0] = 3;                                      /* SIN */
    t->p[P_E2] = 0;
    t->p[P_E3] = 0;
    t->p[P_SUS] = 127;
    t->p[P_FREEA] = 82;
    t->p[id] = (int16_t)base;
    trk_note_on(t, 36, 100);
    for (b = 0; b < 120u; b++) {
        if (b == 100u)
            motion_setp(t, id, (int16_t)v);
        mix_block(o, CTL);
        for (k = 0; k < CTL; k++) {
            int32_t d = o[2u * k] - last;
            d = d < 0 ? -d : d;
            if (b >= 80u && b != 100u && d > dmax)
                dmax = d;
            if (b == 100u && k == 0u)
                dseam = d;
            last = o[2u * k];
        }
    }
    return dmax ? (double)dseam / dmax : 0;
}

/* ARP TARGET + ARP SEQ with a note, two TIEs and a rest: the gate the first step sets, and that the TIE steps keep it */
static void atg_tie(void)
{
    track_t *t = fresh("ANALOG");
    uint32_t period = 6000, i;
    int ok_gate, ok_hold = 1;
    t->p[P_AMODE] = AM_SEQ;
    t->p[P_ATGT] = 2;
    t->p[P_SLEN] = 4;
    t->p[P_AGATE] = 64;
    t->p[P_APROB] = 127;
    for (i = 0; i < 16u; i++)
        t->step[i] = (step_t){{0}, 0, ST_REST, 0, 100};
    t->step[0] = (step_t){{64}, 1, ST_NOTE, 0, 100};
    t->step[1] = (step_t){{0}, 0, ST_TIE, 0, 100};
    t->step[2] = (step_t){{0}, 0, ST_TIE, 0, 100};
    input_on(t, 60, 100);
    t->arp_idx = 0xFFFFFFFFu;
    arp_fire(t, period);                                 /* step 0: the note */
    ok_gate = t->atg_vel != 0 && t->atg_note == 64 && t->arp_off == 2u * period + period * 64u / 128u;
    arp_fire(t, period);                                 /* step 1: a TIE */
    ok_hold &= t->atg_vel != 0 && t->atg_note == 64;
    arp_fire(t, period);                                 /* step 2: a TIE */
    ok_hold &= t->atg_vel != 0 && t->atg_note == 64;
    arp_fire(t, period);                                 /* step 3: a rest closes the gate */
    check("G07x ARP TARGET + SEQ: a note with two TIEs after it holds the gate for 2 steps + GATE", ok_gate);
    check("G07x ARP TARGET + SEQ: the TIE steps leave the gate open (a rest closed it)", ok_hold);
    check("G07x ARP TARGET + SEQ: the rest after them closes it", t->atg_vel == 0);
}

/* U06: the places of every MODE from the first step (index 0) over a list of 3, and RANDOM / WALK in range over many steps; the picture (ui_graph.c graph_arp) calls the same arp_index with
 * step i for its column i, so its first column is the first note the arp plays (it used to start at step 1: the first column showed the second note) */
static uint32_t one_rnd(void) { return 0x5555u; }
static void arp_modes(void)
{
    static const struct { uint32_t m; uint32_t want[6]; } W[] = {
        {AM_UP, {0, 1, 2, 0, 1, 2}}, {AM_DN, {2, 1, 0, 2, 1, 0}}, {AM_UPDN, {0, 1, 2, 1, 0, 1}}, {AM_DNUP, {2, 1, 0, 1, 2, 1}},
    };
    uint32_t j, i, ok = 1, walk = 0, inr = 1;
    for (j = 0; j < NELEM(W); j++)
        for (i = 0, walk = 0; i < 6u; i++)
            ok &= arp_index(W[j].m, i, 3, &walk, one_rnd) == W[j].want[i];
    for (i = 0, walk = 0; i < 40u; i++)
        inr &= arp_index(AM_WALK, i, 4, &walk, one_rnd) < 4u && (i != 0 || walk == 0);
    for (i = 0; i < 40u; i++)
        inr &= arp_index(AM_RND, i, 4, &walk, one_rnd) < 4u;
    check("U06 ARP MODE places from step 0 (UP 0 1 2, DOWN 2 1 0, UP-DN 0 1 2 1, DN-UP 2 1 0 1); WALK starts at 0; RANDOM and WALK in range", ok && inr);
}

/* INT2: one held note on wave w; the samples' hash, *cents the pitch OSC 2 ran at above OSC 1's (from its phase over 100 blocks; SYNC restarts it: not measured there) */
static uint32_t int2_run(int w, int semi, int dtn, int mix, double *cents)
{
    int32_t o[2 * CTL];
    track_t *t = fresh("ANALOG");
    voice_t *v = &t->v[0];
    uint32_t h = 2166136261u, b, p0 = 0, p1 = 0;
    uint64_t a0 = 0, a1 = 0;
    mod_seed = 0x2545F491u;                              /* (the state fresh() leaves: the same note renders the same) */
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    t->p[P_E0] = (int16_t)w;
    t->p[P_E1] = (int16_t)dtn;
    t->p[P_E2] = (int16_t)mix;
    t->p[P_E3] = t->p[P_E6] = 0;
    t->p[P_E7] = (int16_t)semi;
    t->p[P_SUS] = 127;
    trk_note_on(t, 48, 100);
    for (b = 0; b < 120u; b++) {
        mix_block(o, CTL);
        for (uint32_t k = 0; k < 2u * CTL; k++)
            h = (h ^ (uint32_t)o[k]) * 16777619u;
        if (b >= 20u) {
            a0 += v->ph[0] - p0;
            a1 += v->ph[1] - p1;
        }
        p0 = v->ph[0];
        p1 = v->ph[1];
    }
    *cents = 1200.0 * log2((double)a1 / (double)a0);
    return h;
}
static void int2_test(void)
{
    static const int S[] = {-24, -12, -5, 0, 7, 12, 19, 24};
    double c, worst = 0;
    uint32_t i, h;
    int w, ok = 1;
    char s[200];
    for (w = 0; w <= 6; w++)
        for (i = 0; i < NELEM(S) && w != AW_SYNC; i++)
            for (int d = 0; d <= 10; d += 10) {
                (void)int2_run(w, S[i], d, 64, &c);
                c = fabs(c - (S[i] * 100.0 + d - (w == AW_SUB ? 1200.0 : 0.0)));
                worst = c > worst ? c : worst;
            }
    snprintf(s, sizeof s, "INT2 on WAVE 0..4 and SUB: OSC 2 is that many semitones (and DTN cents) from its place, worst %.2f cents off", worst);
    check(s, worst < 1.0);
    check("INT2 on WAVE SYNC: 3 semitones are 16 steps of SYNC, bit for bit", int2_run(AW_SYNC, 3, 0, 100, &c) == int2_run(AW_SYNC, 0, 16, 100, &c) &&
          int2_run(AW_SYNC, 3, 0, 100, &c) != int2_run(AW_SYNC, 0, 0, 100, &c));
    for (w = ACID_WAVE; w <= AW_ACSQ; w++) {
        h = int2_run(w, 0, 10, 64, &c);
        for (i = 0; i < NELEM(S); i++)
            ok &= int2_run(w, S[i], 10, 64, &c) == h;
    }
    check("INT2 on the 303 waves: nothing reads it, MIX up or not", ok);
    {
        track_t *t = fresh("ANALOG");
        t->p[P_E0] = 0;
        ok = str_eq(track_desc(t, P_E7)->label, "INT2") && track_desc(t, P_E7)->min == -24 && track_desc(t, P_E7)->max == 24 && !track_desc(t, P_E7)->def;
        t->p[P_E0] = ACID_WAVE;
        check("INT2: a card on every WAVE but the 303's, -24..24, 0 by default", ok && str_eq(track_desc(t, P_E7)->label, "-") && track_desc(t, P_E5)->label[0] == 'A');
    }
}

int main(void)
{
    uint32_t own, v;
    char s[200];
    v = accent_vel(V_MONO, 127, &own);
    snprintf(s, sizeof s, "P13 MONO, key 127: the voice's vel %u, the accent reads %u (above 110)", own, v);
    check(s, own == 127u && v == 127u);
    v = accent_vel(V_UNISON, 127, &own);
    snprintf(s, sizeof s, "P13 UNISON, key 127: the voice's vel %u (lowered for the level), the accent reads %u (above 110)", own, v);
    check(s, own < 111u && v == 127u);
    v = accent_vel(V_UNISON, 100, &own);
    snprintf(s, sizeof s, "P13 UNISON, key 100: the accent reads %u (no accent)", v);
    check(s, v == 100u);
    {
        static const struct { uint32_t id; int v, base; const char *n; } L[] = {{P_TRIM, 127, 50, "TRIM"}, {P_TRIM, 20, 100, "TRIM down"}};
        uint32_t i;
        for (i = 0; i < NELEM(L); i++) {
            double r = seam_ratio(L[i].id, L[i].v, L[i].base);
            snprintf(s, sizeof s, "S10 a lock on %s (%d -> %d) at a block seam: first difference %.1f x the steady maximum (a ramp: under 10; a step was 76 .. 124)", L[i].n, L[i].base, L[i].v, r);
            check(s, r < 10.0);
        }
    }
    {
        double d0 = drive_db(0), d1 = drive_db(1), d4 = drive_db(4), d8 = drive_db(8), d9 = drive_db(9);
        snprintf(s, sizeof s, "P14 ANALOG DRV 0 / 1 / 4 / 8 / 9: %.2f / %.2f / %.2f / %.2f / %.2f dB; the first notch moves the level by under 0.4 dB", d0, d1, d4, d8, d9);
        check(s, fabs(d1 - d0) < 0.4 && fabs(d8 - d4) > fabs(d1 - d0) && fabs(d9 - d8) < 1.5);
    }
    atg_tie();
    arp_modes();
    int2_test();
    printf("engleft: %s\n", bad ? "FAILED" : "all ok");
    return bad != 0;
}
