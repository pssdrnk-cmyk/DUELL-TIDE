/* SPDX-License-Identifier: GPL-3.0-only */
/* The part EQ when a band's gain moves a step (fx.c track_eq: MORPH and TIDE move P_EQLG / P_EQMG / P_EQHG in whole dB, morph.c T_W): the new
 * coefficients used to replace the old at once, a step in the filter's response on a loud low tone (audit R15: MID -43 dB, just audible on a quiet
 * passage). They now glide over the block (four steps). On hostsim.c as eqon_test.c: a full-level 60 Hz tone (20000) through each band, the gain
 * stepped +1 dB every 100 ms from +1 to +12. The click is the largest third difference of the output in the blocks of a step (a smooth gain
 * change adds almost nothing to it: the tone's own is under 1 LSB). Before the glide: LOW 28, MID 197, HIGH 8970 LSB; after, 6, 8 and 197 (the bounds below: 16, 32, 256).
 * Then a band that leaves 0 dB or goes back to it, through the whole mix: a held 220 Hz sine, one gain changed on 8 blocks in a row (the sine's phase decides how loud a
 * step is). The click is the largest second difference from the change on, over the time a band turned to 0 rings out (the sine's own is 7 to 9). A new band used to take its
 * coefficients at once, one turned to 0 the flat ones, and that one rested after 12 ms: HIGH 0 to +1 dB 646, 0 to +12 dB 14144; LOW at 30 Hz +12 to 0 162, MID at 250 Hz with Q 4 755.
 * An LFO on HIGH through the matrix crosses 0 the same way. A part that starts to sound with its EQ on takes it at once, also when the EQ had other values before the silence.
 *   build/host/eqglide_test   (host_tests.sh "eqglide") */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdio.h>
#include <math.h>

static int bad;
static void check(const char *what, int ok)
{
    printf("eqglide: %-100s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
/* the output of one run (1.4 s) in y; the band's gain steps +1 dB at every 100 ms from the first, from +1 to +12 */
static int32_t y[2u * FS];
static void render(int band)
{
    static int32_t buf[CTL];
    uint32_t nb = (uint32_t)(1.4 * FS / CTL), k, i, t = 0, per = FS / 10u / CTL;
    track_t *tr = &trk[0];
    int pgain = band == 0 ? P_EQLG : band == 1 ? P_EQMG : P_EQHG;
    host_tracks_init();
    for (k = 0; k < nb; k++) {
        int g = 1 + (int)(k / per);
        tr->p[pgain] = (int16_t)(g > 12 ? 12 : g);
        if (band == 0)
            tr->p[P_EQLF] = 0;
        for (i = 0; i < CTL; i++, t++)
            buf[i] = (int32_t)(20000 * sin(2 * M_PI * 60.0 * t / FS));
        if (EQ_ON(tr))
            track_eq(tr, buf, CTL, 0);
        memcpy(y + k * CTL, buf, sizeof buf);
    }
}
static double d3(uint32_t i)
{
    return fabs((double)y[i] - 3.0 * y[i - 1] + 3.0 * y[i - 2] - y[i - 3]);
}
/* the click: the largest third difference in the 6 blocks from each step on (the steps at 100 ms, 200 ms ... 1.1 s), in LSB (the 60 Hz tone's own is
 * under 1; a step of the output of d gives up to 8 d) */
static double click(int band)
{
    uint32_t per = FS / 10u / CTL, k, i, nb = (uint32_t)(1.4 * FS / CTL);
    double ref = 1, worst = 0;
    render(band);
    for (i = per * CTL / 2u; i < per * CTL; i++)
        ref = d3(i) > ref ? d3(i) : ref;
    for (k = 1; k * per < nb - 6u; k++)
        for (i = k * per * CTL; i < (k * per + 6u) * CTL; i++)
            worst = d3(i) > worst ? d3(i) : worst;
    (void)ref;
    return worst;
}
/* ---- to and from 0 dB, through the whole mix */
#define Z_AT 700u                                       /* the change's block (ANALOG's two oscillators beat slowly: here they add up) */
#define Z_LONG 110u                                     /* blocks looked at from there (a band turned to 0 rings out for EQ_DRAIN) */
static int32_t zrec[2u * CTL * 6000u];
static uint32_t zn;
static void z_run(uint32_t nb)
{
    for (; nb--; zn++)
        mix_block(zrec + 2u * CTL * zn, CTL);
}
static void z_start(int spread)                         /* everything at rest, part 1 a sine (ANALOG), no send */
{
    track_t *t = &trk[0];
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(eqs, 0, sizeof eqs);
    lim_env = lim_env_r = LIM_T;
    dc_l = dc_r = dce_l = dce_r = 0;
    host_tracks_init();
    t->eng_req = t->engine = 0;
    eng_mem_claim(t);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = ENGINES[0]->edit[i].def;
    t->p[P_E0] = 3;                                     /* SINE */
    t->p[P_FREEA] = 70;
    t->p[P_AMODE] = 0;
    t->p[P_SUS] = 127;
    t->p[P_LEVEL] = 100;
    t->p[P_TRIM] = 90;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_SPRD] = (int16_t)spread;
    zn = 0;
    z_run(4);
    trk_note_on(t, 57, 100);
}
static int32_t z_d2(uint32_t b0, uint32_t b1)           /* the largest second difference, both channels, of the samples from two before block b0 to the end of block b1 - 1 */
{
    int32_t m = 0, d;
    uint32_t i;
    for (i = 2u * (b0 * CTL - 2u); i + 4u < 2u * b1 * CTL; i++) {
        d = abs(zrec[i] - 2 * zrec[i + 2u] + zrec[i + 4u]);
        m = d > m ? d : m;
    }
    return m;
}
/* the gain pid from v0 to v1 under the note, the other values of the band: fid = f (0: as they are), qid likewise; the worst of 8 blocks; *own: the sine's own before the change */
static int32_t z_click(int spread, int pid, int v0, int v1, int fid, int f, int qid, int q, int32_t *own)
{
    int32_t w = 0, d;
    uint32_t k;
    *own = 0;
    for (k = 0; k < 8u; k++) {
        z_start(spread);
        trk[0].p[pid] = (int16_t)v0;
        if (fid)
            trk[0].p[fid] = (int16_t)f;
        if (qid)
            trk[0].p[qid] = (int16_t)q;
        z_run(Z_AT + k - zn);
        trk[0].p[pid] = (int16_t)v1;
        z_run(Z_LONG);
        d = z_d2(Z_AT + k - 100u, Z_AT + k);
        *own = d > *own ? d : *own;
        d = z_d2(Z_AT + k, Z_AT + k + Z_LONG);
        w = d > w ? d : w;
    }
    return w;
}
static void test_zero(void)
{
    static const struct { const char *nm; int spread, pid, v0, v1, fid, f, qid, q, lim; } T[] = {
        {"HIGH 0 to +1 dB", 0, P_EQHG, 0, 1, 0, 0, 0, 0, 40},
        {"HIGH +1 to 0 dB", 0, P_EQHG, 1, 0, 0, 0, 0, 0, 40},
        {"HIGH 0 to -1 dB", 0, P_EQHG, 0, -1, 0, 0, 0, 0, 40},
        {"HIGH 0 to +12 dB", 0, P_EQHG, 0, 12, 0, 0, 0, 0, 450},
        {"HIGH +12 to 0 dB", 0, P_EQHG, 12, 0, 0, 0, 0, 0, 450},
        {"HIGH -12 to 0 dB", 0, P_EQHG, -12, 0, 0, 0, 0, 0, 200},
        {"MID 0 to +12 dB", 0, P_EQMG, 0, 12, 0, 0, 0, 0, 80},
        {"MID +12 to 0 dB", 0, P_EQMG, 12, 0, 0, 0, 0, 0, 80},
        {"MID +12 to 0 dB at 250 Hz, Q 4", 0, P_EQMG, 12, 0, P_EQMF, -24, P_EQMQ, 12, 40},
        {"LOW 0 to +12 dB", 0, P_EQLG, 0, 12, 0, 0, 0, 0, 20},
        {"LOW +12 to 0 dB", 0, P_EQLG, 12, 0, 0, 0, 0, 0, 20},
        {"LOW +12 to 0 dB at 30 Hz", 0, P_EQLG, 12, 0, P_EQLF, -24, 0, 0, 20},
        {"SPREAD 80, HIGH 0 to +1 dB", 80, P_EQHG, 0, 1, 0, 0, 0, 0, 40},
        {"SPREAD 80, HIGH +12 to 0 dB", 80, P_EQHG, 12, 0, 0, 0, 0, 0, 450},
        {"SPREAD 80, MID 0 to +12 dB", 80, P_EQMG, 0, 12, 0, 0, 0, 0, 80},
    };
    uint32_t k;
    char w[160];
    int32_t own, d;
    for (k = 0; k < sizeof T / sizeof T[0]; k++) {
        d = z_click(T[k].spread, T[k].pid, T[k].v0, T[k].v1, T[k].fid, T[k].f, T[k].qid, T[k].q, &own);
        snprintf(w, sizeof w, "%s under a held sine: second difference %d (its own %d), at most %d", T[k].nm, (int)d, (int)own, T[k].lim);
        check(w, d <= T[k].lim && own < 50);
    }
    /* a gain that went to 0 while the part was silent: the band is a new one when it comes back under the next note, at the same value */
    z_start(0);
    trk[0].p[P_EQHG] = 12;
    z_run(300);
    trk_note_off(&trk[0], 57);
    z_run(1500);
    trk[0].p[P_EQHG] = 0;
    trk_note_on(&trk[0], 57, 100);
    z_run(500);
    trk[0].p[P_EQHG] = 12;
    z_run(Z_LONG);
    d = z_d2(zn - Z_LONG, zn);
    snprintf(w, sizeof w, "HIGH +12, 0 in the silence between two notes, +12 under the second: second difference %d, at most 450", (int)d);
    check(w, d <= 450);
    /* LFO 1 on HIGH */
    z_start(0);
    trk[0].p[P_LRATE] = 90;
    trk[0].p[P_M1SRC] = MS_LFO;
    trk[0].p[P_M1DST] = MD_EQHI;
    trk[0].p[P_M1AMT] = 63;
    z_run(5000);
    d = z_d2(300, zn);
    snprintf(w, sizeof w, "LFO 1 on EQ HIGH across 0 for 3.4 s: second difference %d, at most 250", (int)d);
    check(w, d <= 250);
    /* who glides: a band that is new in a part that sounded in the block before; a part that starts to sound, or whose PART FX come back (their own fade), takes the coefficients at
     * once, as a filter that ran on silence before */
    for (k = 0; k < 6u; k++) {
        static const char *const nm[6] = {"a part starts with its EQ on: the coefficients at once", "PART FX come back with the EQ on: the same",
                                          "a band is new in a part that sounds: it glides", "a band is new in a part that sounds through SPREAD: it glides",
                                          "a note with other EQ values before the silence: the next one starts at its own at once",
                                          "bands set under a note without SPREAD: after the silence SPREAD's side starts at them at once"};
        static int32_t x[CTL], ref[2][CTL], got[2][CTL];
        uint32_t i, side, same = 1, rest = 1;
        for (i = 0; i < CTL; i++)
            x[i] = (int32_t)(8000 * sin(2 * M_PI * 1000.0 * (i + 9u) / FS));
        z_start(0);
        memset(mx_ok, 0, sizeof mx_ok);
        memset(sp_ok, 0, sizeof sp_ok);
        trk[0].p[P_EQHG] = 6;
        trk[0].p[P_EQLG] = -6;
        for (i = 0; i < 2u; i++) {
            memset(ref, 0, sizeof ref);
            track_eq(&trk[0], ref[0], CTL, 0);
            track_eq(&trk[0], ref[1], CTL, 1);
        }
        for (side = 0; side < 2u; side++)
            memcpy(ref[side], x, sizeof x), track_eq(&trk[0], ref[side], CTL, side);
        memset(eqs, 0, sizeof eqs);
        trk[0].eqlv = 0;
        mx_ok[0] = k == 1u || k == 2u;
        sp_ok[0] = k == 3u;
        pfx_x[0] = k == 1u ? 32768 : 0;
        if (k >= 4u) {                                  /* (through the mix: the first note, its tail, the silence) */
            trk[0].p[P_EQHG] = k == 4u ? -12 : 0;
            trk[0].p[P_EQLG] = k == 4u ? 9 : 0;
            z_run(300);
            if (k == 5u) {
                trk[0].p[P_EQHG] = 6;
                trk[0].p[P_EQLG] = -6;
                z_run(100);
            }
            trk_note_off(&trk[0], 57);
            z_run(1500);
            rest = !trk[0].eqlv && !mx_ok[0] && eqs[0].on;
            trk[0].p[P_EQHG] = 6;
            trk[0].p[P_EQLG] = -6;
        }
        for (side = 0; side < 2u; side++) {
            memcpy(got[side], x, sizeof x), track_eq(&trk[0], got[side], CTL, side);
            same &= !memcmp(got[side], ref[side], sizeof x) == (k < 2u || k >= 4u);
        }
        pfx_x[0] = 0;
        check(nm[k], same && rest);
    }
}
int main(void)
{
    static const char *const nm[3] = {"LOW", "MID", "HIGH"};
    static const int lim[3] = {16, 32, 256};
    int b;
    for (b = 0; b < 3; b++) {
        double c = click(b);
        char w[128];
        snprintf(w, sizeof w, "%s: a 1 dB step's click, third difference %.1f LSB (before the glide 28 / 197 / 8970), at most %d", nm[b], c, lim[b]);
        check(w, c <= lim[b]);
    }
    test_zero();
    printf(bad ? "eqglide: FAIL\n" : "eqglide: ok\n");
    return bad != 0;
}
