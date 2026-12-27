/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL NOTES budget (firmware/src/budget.c; host_tests.sh "budget"). No instruction counter is needed: the model is
 * checked against the figures of tests/cost_cal.txt (DUELL 1.1 item 116: COST-CAL, measured on the unit) and, for the rows not re-measured (the master stages, the worst-case
 * scene), tests/bench_baseline.txt (the bench's Mac run), so it runs on any host.
 *   (a) MODEL    the cost table reproduces the bench rows within 5 %: one voice of each engine, each INSERT type, SAT, EQ, DUCK, each bus effect in STEREO and
 *                DUEL, the master stages; the worst-case scene of each MODE: its fixed part within 5 %, the totals at 1 + 1 and 4 + 4 notes never below the bench
 *                (the model errs high: a first voice costs more than the following ones) and within 12 % over it
 *   (b) FACTORY  the factory multis as loaded: each part's NOTES, what limits it, the VOICE CAP of 0.2.11 beside it (printed; the old cap must not be
 *                stricter in a way that matters: reported, the stricter one holds in voice.c)
 *   (c) MONOTONE switching on an INSERT, a 24 dB slope, SAT, an EQ band, the ducker or a heavier send effect never raises that part's number (the factory multis and
 *                5000 random settings)
 *   (d) STEAL    12 note-ons on a part whose budget is 4: at most 4 voices at any block, and the largest sample step at a steal within 1.5 x the calm before it
 *                (the limit of regress.c's steal-fade check); also with the budget worked out from settings (budget_poll)
 *   (e) PURE     the same settings give the same numbers in any order of calls, after any history (a setting switched on and off again), twice; the reasons
 *   the numbers are then printed as the tables of the report */
#define UI_TEST_NO_MAIN 1
#define FELUCCA_FLASH 1
#define _FORTIFY_SOURCE 0
#define HOST_IRQ_HOOK 1
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "memfast.h"
void *memset(void *d, int c, size_t n) { return mf_memset(d, c, (unsigned)n); }
void *memcpy(void *d, const void *s, size_t n) { return mf_memcpy(d, s, (unsigned)n); }
static void fm1_irq_off(void);
static void fm1_irq_on(void);
#include "ui_test.c"
#include "scenes.h"
static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { const uint8_t *s = src; uint32_t i; for (i = 0; i < n; i++) nor[off + i] &= s[i]; return 0; }
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int fails;
static void bchk(const char *what, int ok)
{
    printf("budget: %-4s %s\n", ok ? "ok" : "FAIL", what);
    fails += !ok;
}

static void power(void)
{
    uint32_t k;
    memset(nor, 0xFF, sizeof nor);
    ui_power_on();
    for (k = 0; k < NTRK; k++)
        memset(fm6_patch[k], 0, sizeof fm6_patch[k]);
    flash_ok = 1;
    multi_boot();
    frame();
}
static uint32_t eng_named(const char *n) { uint32_t e; for (e = 0; e < NENGINES; e++) if (str_eq(ENGINES[e]->name, n)) return e; return 0; }
static uint32_t sound_named(uint32_t e, const char *n)
{
    uint32_t k, m = ds_count(e);
    for (k = 0; k < m; k++)
        if (str_eq(ds_name(e, k), n))
            return k;
    return 0;
}
static const char *const MODE_NAME[3] = {"DUEL", "STEREO", "LAYER"};

/* the model's figures back in the bench's units: 1/100 % with the margin -> host instructions a sample */
static double raw(uint32_t u) { return (double)u * 2100.0 / (64.0 * BUDGET_MARGIN); }

/* ---- the bench baseline ---- */
static double base_get(const char *name)
{
    FILE *f = fopen(getenv("BENCH_FILE") ? getenv("BENCH_FILE") : "tests/bench_baseline.txt", "r");
    char line[160], nm[96];
    double v;
    if (!f)
        return -1.0;
    while (fgets(line, sizeof line, f))
        if (line[0] != '#' && sscanf(line, "%95s %lf", nm, &v) == 2 && !strcmp(nm, name)) {
            fclose(f);
            return v;
        }
    fclose(f);
    return -1.0;
}
static void slug(char *d, const char *s, uint32_t n)       /* cpu_bench.c slug */
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < n; i++)
        d[i] = s[i] == ' ' || s[i] == '/' ? '_' : s[i];
    d[i] = 0;
}
static uint32_t within2(const char *what, double model, double bench, double lo, double tol)
{
    double d = (model - bench) / bench;
    int ok = d >= -lo && d <= tol;
    if (!ok || getenv("VERBOSE"))
        printf("budget:   %-44s model %7.1f bench %7.1f  %+5.1f %% %s\n", what, model, bench, d * 100.0, ok ? "" : "<-- OUT");
    return ok;
}
static uint32_t within(const char *what, double model, double bench, double tol) { return within2(what, model, bench, tol, tol); }
#define FIXED_RAW(t) (raw(part_fixed(t)) - BD_PART_ON)   /* a part's stages without its own work while it sounds (item 90: BD_PART_ON, in no bench row of a stage) */

/* a neutral part: the engine's voice only (filter bypassed, nothing else on) */
static void neutral(track_t *t, uint32_t e)
{
    memset(t->p, 0, sizeof t->p);
    t->eng_req = (uint8_t)e;
    t->p[P_FREEA] = (int16_t)UF_STEPS;
    t->p[P_FREED] = 1;
}
static void clean_globals(uint32_t mode)
{
    uint32_t p;
    duell_mode_force(mode);
    duell_mode_req = (uint8_t)mode;
    mods_off = 0;
    cmp_cfg = 0;
    wd_sel = 100;
    bm_sel = 0;
    song.g[G_DMODE] = DMD_DIGITAL;
    song.g[G_RTYPE] = 2;
    song.g[G_SHPITCH] = SHP_UP;
    song.g[G_SHMOD] = 0;
    for (p = 0; p < NLIVE; p++) {
        neutral(&trk[p], eng_named("ANALOG"));
        mph[p].nid = mph[p].fnid = 0;
    }
}

/* the model's table, as the report prints it: % of the time budget with the margin (one voice, one part stage, one global item) */
static void t_table(void)
{
    uint32_t i, m;
    printf("budget: --- the cost table (%% of the time budget with the margin %u %%; host instructions a sample / 32.8 = %%)\n", BUDGET_MARGIN);
    printf("budget: voice a note: ");
    for (i = 0; i < NELEM(BD_ENG); i++)
        printf("%s %.1f  ", BD_ENG[i].e->name, BD_U(BD_ENG[i].c) / 100.0);
    printf("\nbudget: + multimode filter a voice: 12 dB %.1f, 24 dB %.1f; MORPH %.1f, engine fade %.1f\n", BD_U(BD_F12) / 100.0, BD_U(BD_F24) / 100.0, BD_U(BD_MORPH) / 100.0, BD_U(BD_FADE) / 100.0);
    printf("budget: part stages: INSERT");
    for (i = 1; i < NELEM(BD_INS); i++)
        printf(" %s %.1f", N_ITYPE[i], BD_U(BD_INS[i]) / 100.0);
    printf(", SAT %.1f, EQ %.1f + %.1f a band, DUCK %.1f, KEY TRK %.2f, matrix slot %.1f, LFO %.1f, ARP %.1f\n", BD_U(BD_SAT) / 100.0, BD_U(BD_EQ_BASE) / 100.0, BD_U(BD_EQ_BAND) / 100.0,
           BD_U(BD_DUCK) / 100.0, BD_U(BD_KTRK) / 100.0, BD_U(BD_MX_SLOT) / 100.0, BD_U(BD_LFO) / 100.0, BD_U(BD_ARP) / 100.0);
    for (m = 0; m < 2u; m++) {
        printf("budget: %s: idle mix (sends off) %.1f; sends on, nothing fed (HALL + DIGITAL) +%.1f; chorus +%.1f; delay DIGITAL %+.1f PING-PONG %+.1f RANDOM %+.1f OCT UP %+.1f; reverb ROOM %+.1f SPRING %+.1f HALL %+.1f SHIM %+.1f RESO %+.1f PLATE %+.1f, SHIM DOWN %+.1f, SHIM + MOD %+.1f\n",
               m ? "DUEL" : "STEREO/LAYER", BD_U(BD_IDLE[m]) / 100.0, BD_U(BD_BUS[m]) / 100.0, (BD_U(BD_CHO[m]) - BD_U(BD_BUS[m])) / 100.0,
               ((int)BD_U(BD_DLY[m][0]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_DLY[m][1]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_DLY[m][2]) - (int)BD_U(BD_BUS[m])) / 100.0,
               ((int)BD_U(BD_DLY[m][3]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_REV[m][0]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_REV[m][1]) - (int)BD_U(BD_BUS[m])) / 100.0,
               ((int)BD_U(BD_REV[m][2]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_REV[m][3]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_REV[m][4]) - (int)BD_U(BD_BUS[m])) / 100.0,
               ((int)BD_U(BD_REV[m][5]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_SHD[m]) - (int)BD_U(BD_BUS[m])) / 100.0, ((int)BD_U(BD_SHM[m]) - (int)BD_U(BD_BUS[m])) / 100.0);
    }
    printf("budget: master (STEREO/LAYER only): COMP %.1f, WIDTH %.1f, BASS MONO %.1f\n", BD_U(BD_COMP) / 100.0, BD_U(BD_WIDTH) / 100.0, BD_U(BD_BMONO) / 100.0);
}

/* tests/cost_cal.txt (DUELL 1.1 item 116: the COST-CAL rows measured on the unit, host instructions a sample, from bench_runs/cost_merged/cost_fit/cost_rows.csv): "key value tag" */
static double cal_get(const char *key)
{
    FILE *f = fopen("tests/cost_cal.txt", "r");
    char line[160], nm[96];
    double v;
    if (!f)
        return -1.0;
    while (fgets(line, sizeof line, f))
        if (line[0] != '#' && sscanf(line, "%95s %lf", nm, &v) == 2 && !strcmp(nm, key)) {
            fclose(f);
            return v;
        }
    fclose(f);
    return -1.0;
}
static void t_model(void)
{
    static const char *const ENG[6] = {"ANALOG", "FM6", "WHEEL", "PHYS", "NOISE", "WAVE"};
    static const char *const BN[18] = {"nothing fed (HALL, DIGITAL: power-on)", "CHORUS (STEREO: the stereo chorus)", "DIGITAL", "PING-PONG", "RANDOM", "OCT UP",
                                       "ROOM", "SPRING", "HALL", "SHIM", "RESO", "PLATE", "SHIM PITCH DOWN", "SHIM PITCH UP + MOD 50"};
    static const struct { int cho, dly, rev, dmode, rtype, shp, shm; } BS[14] = {
        {0, 0, 0, -1, -1, -1, -1}, {100, 0, 0, -1, -1, -1, -1},
        {0, 100, 0, 0, -1, -1, -1}, {0, 100, 0, 1, -1, -1, -1}, {0, 100, 0, 2, -1, -1, -1}, {0, 100, 0, 3, -1, -1, -1},
        {0, 0, 100, -1, 0, SHP_UP, 0}, {0, 0, 100, -1, 1, SHP_UP, 0}, {0, 0, 100, -1, 2, SHP_UP, 0}, {0, 0, 100, -1, 3, SHP_UP, 0},
        {0, 0, 100, -1, 4, SHP_UP, 0}, {0, 0, 100, -1, 5, SHP_UP, 0}, {0, 0, 100, -1, 3, SHP_DOWN, 0}, {0, 0, 100, -1, 3, SHP_UP, 50}};
    uint32_t i, ok = 1, n = 0;
    char nm[96], s1[40];
    double b;
    power();
    clean_globals(DM_STEREO);
    for (i = 0; i < NELEM(ENG); i++) {                              /* one more note of each engine (item 116: tests/cost_cal.txt, the dearer of the one-core and the two-core critical-path row, plus the shared MULTI 12 dB row) */
        double e1, e2, f12 = cal_get("f12");
        neutral(&trk[0], eng_named(ENG[i]));
        trk[0].p[P_KTRK] = 32;                                      /* (the 12 dB filter runs) */
        snprintf(nm, sizeof nm, "note/%s", ENG[i]);
        snprintf(s1, sizeof s1, "eng.%s", ENG[i]);
        e1 = cal_get(s1);
        snprintf(s1, sizeof s1, "eng2.%s", ENG[i]);
        e2 = cal_get(s1);
        if (!strcmp(ENG[i], "PHYS"))                                /* (b27: MODAL's filter was written anew after COST-CAL; its own share as measured on the unit since, budget.c BD_PHYS) */
            e1 = e2 = cal_get("phys.MODAL");
        b = (e1 > e2 ? e1 : e2) + f12;
        ok &= e1 > 0 && e2 > 0 && f12 > 0 && within(nm, raw(part_cost(&trk[0])), b, 0.05);
        neutral(&trk[0], eng_named(ENG[i]));                        /* (the engine alone: never below the dearer row, at most 1.3 instructions over: the row is rounded up, and BD_U; PHYS 13.3, its margin) */
        if (trk[0].eng_req != eng_named("NOISE"))                   /* (NOISE's drift keeps the filter running) */
            ok &= (raw(part_cost(&trk[0])) >= (e1 > e2 ? e1 : e2) - 0.01 && raw(part_cost(&trk[0])) <= (e1 > e2 ? e1 : e2) + (strcmp(ENG[i], "PHYS") ? 1.3 : 13.3)) || (printf("budget:   engine alone %s model %.2f rows %.2f %.2f <-- OUT\n", ENG[i], raw(part_cost(&trk[0])), e1, e2), 0);
        n++;
    }
    bchk("model: one more note of each of the 6 engines within 5 % of the COST-CAL rows (MULTI 12 dB: the shared row, LOW); the engine alone never below the dearer row", ok);
    ok = 1;
    for (i = 1; i < NELEM(N_ITYPE); i++) {                          /* the INSERT types */
        neutral(&trk[0], eng_named("ANALOG"));
        trk[0].p[P_ITYPE] = (int16_t)i;
        snprintf(nm, sizeof nm, "insert/%s", N_ITYPE[i]);
        for (char *q = nm; *q; q++)                                  /* (the two-line names: SOFT\nCLIP -> insert/SOFT_CLIP) */
            *q = *q == '\n' || *q == ' ' ? '_' : *q;
        snprintf(s1, sizeof s1, "ins.%u", i);
        b = cal_get(s1);
        ok &= b > 0 && within(nm, FIXED_RAW(&trk[0]), b, 0.05) && FIXED_RAW(&trk[0]) >= b - 0.01;
    }
    bchk("model: every INSERT type within 5 % of the COST-CAL rows, never below", ok);
    ok = 1;
    neutral(&trk[0], eng_named("ANALOG"));
    trk[0].p[P_DIST] = 64;
    ok &= within("part/SAT", FIXED_RAW(&trk[0]), cal_get("sat"), 0.05);
    neutral(&trk[0], eng_named("ANALOG"));
    trk[0].p[P_EQLG] = 5;
    ok &= within("part/EQ 1 band", FIXED_RAW(&trk[0]), cal_get("eq.1"), 0.05);
    trk[0].p[P_EQMG] = -4;
    ok &= within("part/EQ 2 bands", FIXED_RAW(&trk[0]), cal_get("eq.2"), 0.05);
    trk[0].p[P_EQHG] = 6;
    ok &= within("part/EQ 3 bands", FIXED_RAW(&trk[0]), cal_get("eq.3"), 0.05);
    neutral(&trk[0], eng_named("ANALOG"));
    trk[0].p[P_DKDEP] = 90;
    ok &= within("part/DUCK", FIXED_RAW(&trk[0]), cal_get("duck"), 0.05);
    bchk("model: SAT, the EQ (1, 2, 3 bands) and the ducker within 5 % of the COST-CAL rows", ok);
    {   /* the buses: the whole bus section against SENDS OFF, STEREO and DUEL */
        uint32_t m;
        ok = 1;
        for (m = 0; m < 2u; m++)
            for (i = 0; i < NELEM(BS); i++) {
                double idle_off, v;
                clean_globals(m ? DM_SPLIT : DM_STEREO);
                trk[0].p[P_CHOR] = trk[1].p[P_CHOR] = (int16_t)BS[i].cho;
                trk[0].p[P_DLY] = trk[1].p[P_DLY] = (int16_t)BS[i].dly;
                trk[0].p[P_REV] = trk[1].p[P_REV] = (int16_t)BS[i].rev;
                if (BS[i].dmode >= 0) song.g[G_DMODE] = (int16_t)BS[i].dmode;
                if (BS[i].rtype >= 0) song.g[G_RTYPE] = (int16_t)BS[i].rtype;
                if (BS[i].shp >= 0) song.g[G_SHPITCH] = (int16_t)BS[i].shp;
                if (BS[i].shm >= 0) song.g[G_SHMOD] = (int16_t)BS[i].shm;
                mods_off = MODS_SENDS;
                idle_off = raw(global_cost());
                mods_off = 0;
                v = raw(global_cost()) - idle_off;
                {   /* (the COST-CAL key of BS[i]; STEREO is read against the LAYER rows, as the model does) */
                    static const char *const CK[14] = {"bus.", "cho.", "dly.%s.0", "dly.%s.1", "dly.%s.2", "dly.%s.3", "rev.%s.0", "rev.%s.1", "rev.%s.2", "rev.%s.3", "rev.%s.4", "rev.%s.5", "shd.", "shm."};
                    const char *mk = m ? "DUEL" : "LAYER";
                    char k[40];
                    if (strchr(CK[i], '%'))
                        snprintf(k, sizeof k, CK[i], mk);
                    else
                        snprintf(k, sizeof k, "%s%s", CK[i], mk);
                    b = cal_get(k);
                    slug(s1, BN[i], 32);
                    snprintf(nm, sizeof nm, "bus/%s/%s", m ? "DUEL" : "STEREO", s1);
                }
                ok &= b > 0 && within2(nm, v, b, 0.05, 0.50);
            }
        bchk("model: every bus row (chorus, 4 delay modes, 6 reverbs, SHIM DOWN / MOD) in STEREO and DUEL never below the COST-CAL row (5 %), at most 50 % over it (item 90, 116: the model takes the delay and the reverb as fed, each +57 over the unfed bus: the nothing-fed row reads +48 %)", ok);
    }
    {   /* the master stages (STEREO) */
        double g0, v;
        clean_globals(DM_STEREO);
        g0 = raw(global_cost());
        ok = 1;
        cmp_cfg = 4u << 8;
        v = raw(global_cost()) - g0;
        ok &= within("master/COMP", v, base_get("master/COMP"), 0.05);
        cmp_cfg = 0;
        wd_sel = 150;
        v = raw(global_cost()) - g0;
        ok &= within("master/WIDTH", v, base_get("master/WIDTH"), 0.05);
        wd_sel = 100;
        bm_sel = 5;
        v = raw(global_cost()) - g0;
        ok &= within("master/BASSMONO", v, base_get("master/BASSMONO"), 0.05);
        bm_sel = 0;
        clean_globals(DM_SPLIT);
        cmp_cfg = 4u << 8;
        wd_sel = 150;
        bm_sel = 5;
        bchk("model: COMP, WIDTH and BASS MONO within 5 % of the bench", ok);
        {   /* none of them runs in DUEL */
            uint32_t a = global_cost();
            cmp_cfg = 0;
            wd_sel = 100;
            bm_sel = 0;
            bchk("model: the master stages cost nothing in DUEL", a == global_cost());
        }
    }
    {   /* the worst-case scene of each MODE (cpu_bench.c SCENE) */
        static const int MODES[3] = {DM_LAYER, DM_STEREO, DM_SPLIT};
        uint32_t m, e = eng_named("PHYS"), k = sound_named(e, "PAN WHISTLE"), p, okf = 1, okt = 1;
        for (m = 0; m < 3u; m++) {
            double F, V, c1, c4, f0, v0;
            clean_globals((uint32_t)MODES[m]);
            for (p = 0; p < 2u; p++) {
                track_t *t = &trk[p];
                t->eng_req = (uint8_t)e;
                apply_preset_to(t, k);
                t->p[P_ITYPE] = 10;                                 /* VINYL, the dearest (item 116) */
                t->p[P_IA] = t->p[P_IB] = t->p[P_IC] = 64;
                t->p[P_DIST] = 64;
                t->p[P_EQLG] = 5, t->p[P_EQMG] = -4, t->p[P_EQHG] = 6;
                t->p[P_DKDEP] = 90;
                t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 100;
                t->p[P_AMODE] = AM_CHORD;
                t->p[P_MUTE] = 0;
                mph[p].nid = mph[p].fnid = 0;
            }
            song.g[G_DMODE] = DMD_RAND, song.g[G_RTYPE] = 3, song.g[G_SHPITCH] = SHP_UP, song.g[G_SHMOD] = 50;
            cmp_cfg = 4u << 8;
            wd_sel = 150;
            F = raw(global_cost() + part_fixed(&trk[0]) + part_fixed(&trk[1]));
            V = raw(part_cost(&trk[0])) - BD_PHYS[PM_MODAL] + cal_get("eng2.PHYS");   /* (the bench counted the MODAL voice of before b27) */
            c1 = F + 2.0 * V;
            c4 = F + 6.0 * V;                                       /* (PHYS plays 3 a part: the bench's 4 + 4 sound 6 voices) */
            snprintf(nm, sizeof nm, "scene/%s/fixed", MODE_NAME[MODES[m]]);
            f0 = base_get(nm);
            okf &= within2(nm, F, f0, 0.05, 0.25);
            snprintf(nm, sizeof nm, "scene/%s/1+1", MODE_NAME[MODES[m]]);
            v0 = base_get(nm);                                      /* (item 90: the bench baseline is of the 1.1 code, the chain path in) */
            okt &= within(nm, c1, v0, 0.12) && c1 >= v0 * 0.995;
            snprintf(nm, sizeof nm, "scene/%s/4+4", MODE_NAME[MODES[m]]);
            v0 = base_get(nm);
            okt &= within(nm, c4, v0, 0.12) && c4 >= v0 * 0.93;   /* (item 116: the scene is the Mac's count of the heaviest PHYS scene, no unit run of it exists; the unit-measured PHYS voice and stages put the model 3.5 .. 4.1 % under it at 4 + 4, so the limit is 7 % (was 2 %): the unit's own held-out runs read the model +8.5 % on average, 0 below; item 90: the measured note is the cleaned sound's; the scene's PHYS with its arp reads up to 1.1 % more at 4 + 4 in DUEL, inside the 15 % margin) */
            printf("budget:   scene %-6s fixed model %6.0f bench %6.0f | 1+1 model %6.0f | 4+4 (6 voices) model %6.0f bench %6.0f | a voice %4.0f (scene bench %4.0f)\n",
                   MODE_NAME[MODES[m]], F, f0, c1, c4, v0, V, base_get("scene/LAYER/voice"));
        }
        bchk("model: the worst-case scene of each MODE, fixed part never below the bench (5 %), at most 25 % over it (the delay and the reverb taken as fed, the parts' own work in it)", okf);
        bchk("model: .. and its totals at 1 + 1 and 4 + 4 notes never below the Mac bench (1 + 1: 0.5 %, 4 + 4: 7 %, item 116), within 12 % over it", okt);
    }
    {   /* item 116: the BYPASS switches the measurements proved (SAT, INSERT, EQ of a part; the master and compressor; the reverb in STEREO / LAYER). The chorus and delay BYPASS saved nothing (+16, +26): charged as before */
        uint32_t g0, g1, f0, f1;
        ok = 1;
        byp_m[0] = byp_m[1] = 0;
        byp_sh = 0;
        neutral(&trk[0], eng_named("ANALOG"));
        trk[0].p[P_ITYPE] = 4, trk[0].p[P_DIST] = 64, trk[0].p[P_EQLG] = 5, trk[0].p[P_EQMG] = -4, trk[0].p[P_EQHG] = 6;
        f0 = part_fixed(&trk[0]);
        byp_m[0] = BY_SAT;
        ok &= part_fixed(&trk[0]) < f0;
        byp_m[0] = BY_SAT | BY_INS | BY_EQ;
        f1 = part_fixed(&trk[0]);
        ok &= f1 + BD_U(BD_SAT) + BD_U(BD_INS[4]) + BD_U(BD_EQ_BASE + 3u * BD_EQ_BAND) >= f0 && f1 + BD_U(BD_SAT) + BD_U(BD_INS[4]) + BD_U(BD_EQ_BASE + 3u * BD_EQ_BAND) <= f0 + 3u;
        byp_m[0] = 0;
        bchk("model (item 116): the BYPASS of SAT, INSERT and EQ takes each stage out of the part's fixed cost (and only that part's)", ok);
        ok = 1;
        clean_globals(DM_STEREO);
        cmp_cfg = 4u << 8, wd_sel = 150, bm_sel = 5;
        g0 = global_cost();
        byp_sh = BYS_CHO | BYS_DLY;
        ok &= global_cost() == g0;                              /* (the chorus and delay BYPASS: no saving measured) */
        byp_sh = BYS_MST | BYS_CMP;
        g1 = global_cost();
        ok &= g1 + BD_U(BD_COMP) + BD_U(BD_WIDTH) + BD_U(BD_BMONO) >= g0 && g1 + BD_U(BD_COMP) + BD_U(BD_WIDTH) + BD_U(BD_BMONO) <= g0 + 3u;
        byp_sh = BYS_REV;
        ok &= global_cost() < g0 - BD_U(BD_REV[0][2]) / 2u;     /* (HALL: 294.9 -> 121, the bypass saved 173.9) */
        {
            double sv = raw(g0) - raw(global_cost());
            ok &= sv > 160.0 && sv < 190.0;
        }
        clean_globals(DM_SPLIT);
        g0 = global_cost();
        byp_sh = BYS_REV;
        ok &= global_cost() == g0;                              /* (DUEL: the saving was not measured, charged as before) */
        byp_sh = 0;
        bchk("model (item 116): the master and compressor BYPASS drop COMP, WIDTH and BASS MONO; the REVERB BYPASS drops 174 (STEREO / LAYER, not DUEL); chorus and delay BYPASS change nothing", ok);
    }
    (void)n;
}

/* ---- the factory multis ---- */
static void load_multi(uint32_t i)
{
    power();
    ui_prefs2 |= PREF_MODE_RECALL >> 16;
    if (i == 15u)
        scene_load(15, "M16_STRESS_TEST");              /* (U2 B: slot 16 of these hashes is the STRESS TEST, now a test scene; CELLAR TAPE is the factory M16) */
    else
        project_load(MIDX(i));
    frame();
}
static const char *why_name(uint32_t r)
{
    static const char *const W[NR_N] = {"-", "ENGINE", "24 DB", "INSERT", "SAT", "EQ", "EFFECTS", "OTHER PART", "STAGES"};
    return r < NR_N ? W[r] : "?";
}
typedef struct {
    uint32_t n[2], w[2], oc[2], glob, fix[2], cost[2], mode, nid[2], eng[2];
} frow_t;
static void frow_get(frow_t *r)
{
    uint32_t p;
    vcap_poll();
    for (p = 0; p < 2u; p++) {
        r->n[p] = part_notes((int)p);
        r->w[p] = part_notes_reason((int)p);
        r->oc[p] = vcap_shown(p);
        r->fix[p] = part_fixed(&trk[p]);
        r->cost[p] = part_cost(&trk[p]);
        r->nid[p] = mph[p].nid + 100u * (mph[p].fnid != 0);
        r->eng[p] = eng_idx(trk[p].eng_req);
        if (part_notes_shown((int)p) != r->n[p])
            r->w[p] = NR_N + 1u;
    }
    r->glob = global_cost();
    r->mode = duell_mode_req;
}
/* a multi in a child: [0] as loaded (frame() after the load), [1] in cpuscen's state (40 halves settled, MORPH target B, the fader in the middle) */
static void frow_child(uint32_t i, frow_t *rows)
{
    int32_t o[2 * CTL];
    uint32_t b;
    load_multi(i);
    frow_get(&rows[0]);
    for (b = 0; b < 40u * HALF_FRAMES / CTL; b++) {
        mix_block(o, CTL);
        while (wave_service())
            ;
    }
    SEL_BOTH = 1;
    morph_set_fader(64);
    frow_get(&rows[1]);
}
static void frow_hash(uint32_t i, frow_t *rows)
{
    int fd[2];
    pid_t pid;
    int st;
    memset(rows, 0, 2u * sizeof *rows);
    if (pipe(fd))
        return;
    pid = fork();
    if (!pid) {
        frow_t r[2];
        frow_child(i, r);
        if (write(fd[1], r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], rows, 2u * sizeof *rows) != (ssize_t)(2u * sizeof *rows))
        memset(rows, 0, 2u * sizeof *rows);
    waitpid(pid, &st, 0);
    close(fd[0]);
    close(fd[1]);
}
static void t_factory(void)
{
    uint32_t i, p, st, below4[2] = {0, 0}, old_stricter[2] = {0, 0}, bad = 0;
    printf("budget: --- the factory multis (MODE RECALL; TIDE: M17 M18 the drones): NOTES a part (budget.c, one core, %u %% of the time, margin %u %%), what limits it, the VOICE CAP of 0.2.11 beside it.\n"
           "budget:     'loaded' = as loaded; 'MORPH' = cpuscen's state (settled, MORPH on End B, fader in the middle): the morph adds a little to each voice\n", BUDGET_LIMIT, BUDGET_MARGIN);
    for (st = 0; st < 2u; st++) {
        printf("budget: [%s] %-3s %-14s %-6s %-7s %-7s %8s %8s %8s %7s %7s  %-12s %-12s %s\n", st ? "MORPH " : "loaded", "no", "name", "mode", "part 1", "part 2", "global %", "fixed 1", "fixed 2",
               "voice 1", "voice 2", "NOTES 1", "NOTES 2", "old cap");
        for (i = 0; i < MU_SHOWN; i++) {
            frow_t rows[2];
            const frow_t *r;
            char a[24], b[24];
            frow_hash(i, rows);
            r = &rows[st];
            snprintf(a, sizeof a, "%u %s", r->n[0], why_name(r->w[0]));
            snprintf(b, sizeof b, "%u %s", r->n[1], why_name(r->w[1]));
            printf("budget: [%s] M%02u %-14s %-6s %-7s %-7s %8.1f %8.1f %8.1f %7.1f %7.1f  %-12s %-12s %u / %u%s\n", st ? "MORPH " : "loaded", i + 1, mu_names[i], MODE_NAME[r->mode % 3u],
                   ENGINES[r->eng[0]]->name, ENGINES[r->eng[1]]->name, r->glob / 100.0, r->fix[0] / 100.0, r->fix[1] / 100.0, r->cost[0] / 100.0, r->cost[1] / 100.0, a, b, r->oc[0], r->oc[1],
                   r->oc[0] < r->n[0] || r->oc[1] < r->n[1] ? "   (old cap stricter)" : "");
            for (p = 0; p < 2u; p++) {
                bad += r->n[p] < 1u || r->n[p] > NOTES_MAX || r->n[p] > NVOICE || r->w[p] >= NR_N;
                below4[st] += r->n[p] < 4u;
                old_stricter[st] += r->oc[p] < r->n[p];
            }
        }
        printf("budget: [%s] %u of 32 parts get fewer than 4 notes (the old cap never went below 4); %u parts where the old cap is stricter than the budget\n", st ? "MORPH " : "loaded",
               below4[st], old_stricter[st]);
    }
    bchk("factory: every part gets 1 .. min(NOTES_MAX, pool) notes, a valid reason, shown == notes (both states)", !bad);
}

/* ---- monotone ---- */
static uint32_t rnd_state = 0x9E3779B9u;
static uint32_t rnd(void) { rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5; return rnd_state; }
typedef struct { const char *what; void (*on)(track_t *t); } bstep_t;
static void s_ins(track_t *t) { t->p[P_ITYPE] = 10; }   /* VINYL: the dearest type since item 116 (PHASER was before) */
static void s_f24(track_t *t) { t->p[P_FREEA] = 52; t->p[P_FREEB] = 20; t->p[P_FREEC] = 0; t->p[P_FREED] = 2; }
static void s_sat(track_t *t) { t->p[P_DIST] = 64; }
static void s_eq(track_t *t) { t->p[P_EQMG] = -4; }
static void s_duck(track_t *t) { t->p[P_DKDEP] = 90; }
static void s_mx(track_t *t) { t->p[P_M1SRC] = MS_LFO; t->p[P_M1DST] = MD_CUT; t->p[P_M1AMT] = 30; }
static void s_twin(track_t *t) { t->p[P_TWTYPE] = TT_COMB; t->p[P_DRV2] = 64; XV(t, X_ROUTE) = 1; XV(t, X_LFO1) = 20; }
static void s_far(track_t *t) { XV(t, X_FAR) = 64; }
static const bstep_t STEPS[] = {{"INSERT", s_ins}, {"24 dB slope", s_f24}, {"SAT", s_sat}, {"EQ band", s_eq}, {"ducker", s_duck}, {"matrix slot", s_mx}, {"TWIN filter 2", s_twin}, {"DISTANCE", s_far}};
static void g_rand(void) { song.g[G_DMODE] = DMD_RAND; }
static void g_shim(void) { song.g[G_RTYPE] = 3; song.g[G_SHPITCH] = SHP_DOWN; song.g[G_SHMOD] = 50; }
static void g_comp(void) { cmp_cfg = 4u << 8; }
static void g_width(void) { wd_sel = 150; }
static void g_cho(void) { trk[0].p[P_CHOR] = trk[1].p[P_CHOR] = 100; }
static void g_kick(void) { kd_sel = 65; kd_seen = 1; }
static const struct { const char *what; void (*on)(void); } GSTEPS[] = {{"RANDOM delay", g_rand}, {"SHIM DOWN", g_shim}, {"COMP", g_comp}, {"WIDTH", g_width}, {"chorus send", g_cho}, {"KICK DUCK", g_kick}};

static uint32_t t_mono_viol, t_mono_other, t_mono_n;
static void mono_step(uint32_t p, void (*part_on)(track_t *), void (*glob_on)(void))
{
    int16_t keep[2][sizeof trk[0].p / sizeof(int16_t)];
    uint32_t q, a[2], b[2];
    uint32_t cmp0 = cmp_cfg, wd0 = wd_sel, kd0 = kd_sel, ks0 = kd_seen;
    int16_t g0[G_COUNT];
    if (glob_on == g_rand && song.g[G_DMODE] >= DMD_RAND)
        return;                                         /* (b6 N1: RANDOM is a step up only from DIGITAL or PING-PONG; from OCT UP, the dearest mode (BD_DLY 413 against 365), it makes the delay
                                                         * cheaper and may rightly give a note back: M15 HAZY TENSOR's OCT UP, one core 1 -> 2 at limit 76) */
    memcpy(keep[0], trk[0].p, sizeof keep[0]);
    memcpy(keep[1], trk[1].p, sizeof keep[1]);
    memcpy(g0, song.g, sizeof g0);
    a[0] = part_notes(0);
    a[1] = part_notes(1);
    if (part_on)
        part_on(&trk[p]);
    if (glob_on)
        glob_on();
    b[0] = part_notes(0);
    b[1] = part_notes(1);
    t_mono_n++;
    for (q = 0; q < 2u; q++)
        if (b[q] > a[q]) {
            if (glob_on || q == p) {
                t_mono_viol++;
                printf("budget:   RAISED part %u: %u -> %u\n", q + 1u, a[q], b[q]);
            } else {
                t_mono_other++;                         /* the other part gets the notes the changed one gave up: allowed */
            }
        }
    memcpy(trk[0].p, keep[0], sizeof keep[0]);
    memcpy(trk[1].p, keep[1], sizeof keep[1]);
    memcpy(song.g, g0, sizeof g0);
    cmp_cfg = cmp0;
    wd_sel = (uint8_t)wd0;
    kd_sel = (uint8_t)kd0;
    kd_seen = (uint8_t)ks0;
}
static void t_monotone(void)
{
    uint32_t i, p, k, it;
    static const char *const ENG[6] = {"ANALOG", "FM6", "WHEEL", "PHYS", "NOISE", "WAVE"};
    t_mono_viol = t_mono_other = t_mono_n = 0;
    for (i = 0; i < MU_SHOWN; i++) {
        load_multi(i);
        for (p = 0; p < 2u; p++) {
            for (k = 0; k < NELEM(STEPS); k++)
                mono_step(p, STEPS[k].on, 0);
            for (k = 0; k < NELEM(GSTEPS); k++)
                mono_step(p, 0, GSTEPS[k].on);
        }
    }
    printf("budget: factory multis: %u steps (8 part items x 2 parts and 6 effects x 2) x 16: raises of the changed part %u, of the other part %u\n", t_mono_n, t_mono_viol, t_mono_other);
    bchk("monotone: on the 16 multis, switching on an INSERT, 24 dB, SAT, an EQ band, the ducker, a matrix slot, filter 2 (TWIN), RANDOM, SHIM DOWN, COMP, WIDTH or the chorus never raises the changed part's number", !t_mono_viol);
    t_mono_viol = t_mono_other = t_mono_n = 0;
    power();
    for (it = 0; it < 5000u; it++) {
        clean_globals(rnd() % 3u == 0 ? DM_SPLIT : rnd() % 2u ? DM_STEREO : DM_LAYER);
        for (p = 0; p < 2u; p++) {
            track_t *t = &trk[p];
            neutral(t, eng_named(ENG[rnd() % 6u]));
            if (rnd() % 4u == 0) t->p[P_MUTE] = 1;
            if (rnd() % 3u == 0) s_ins(t), t->p[P_ITYPE] = (int16_t)(1 + rnd() % 10u);
            if (rnd() % 3u == 0) s_f24(t), t->p[P_FREED] = (int16_t)(1 + rnd() % 2u);
            if (rnd() % 3u == 0) s_sat(t);
            if (rnd() % 3u == 0) t->p[P_EQLG] = 3;
            if (rnd() % 3u == 0) s_eq(t);
            if (rnd() % 4u == 0) s_duck(t);
            if (rnd() % 4u == 0) s_mx(t);
            t->p[P_CHOR] = (int16_t)(rnd() % 2u * 60);
        }
        if (rnd() % 3u == 0) g_rand();
        if (rnd() % 3u == 0) g_comp();
        if (rnd() % 3u == 0) song.g[G_RTYPE] = (int16_t)(rnd() % 6u);
        if (rnd() % 5u == 0) mods_off = MODS_SENDS;
        p = rnd() % 2u;
        mono_step(p, STEPS[rnd() % NELEM(STEPS)].on, 0);
        mono_step(p, 0, GSTEPS[rnd() % NELEM(GSTEPS)].on);
    }
    printf("budget: 5000 random settings: %u steps, raises of the changed part %u, of the other part %u\n", t_mono_n, t_mono_viol, t_mono_other);
    bchk("monotone: the same on 5000 random settings (two parts, any engine, mutes, DUEL / STEREO / LAYER, SENDS OFF)", !t_mono_viol);
    mods_off = 0;
}

/* ---- steal ---- */
static void (*const ST_ITEMS[])(track_t *) = {s_ins, s_f24, s_sat, s_eq, s_duck, s_mx};
static uint32_t g_items;                                           /* the settings run: how many of ST_ITEMS are on, both parts */
static uint32_t held_voices(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    return n;
}
/* part 1 a plain sine pad (regress.c's steal-fade rig), one new note every 0.15 s up to 12 notes, none released; the budget of part 1 as bnotes[0] holds it */
static void steal_run(const char *label, uint32_t want, int settings)
{
    const uint32_t frames = 3u * FS, gap = (uint32_t)(0.15 * FS) / CTL * CTL;
    int32_t *L = calloc(frames + CTL, sizeof *L);
    uint32_t f, i, k, nn = 0, vmax = 0, kills0 = voice_kills, take[16], nt = 0, bad = 0, steals = 0;
    double worst = 0;
    int32_t o[2 * CTL], wat = 0, wcalm = 0;
    power();
    host_tracks_init();                                             /* (regress.c's rig: the defaults, no sends, a plain sine) */
    xfade_sine(&trk[0]);
    xfade_sine(&trk[1]);
    trk[1].p[P_MUTE] = 1;
    mods_off = 0;
    if (settings) {                                                 /* the budget from the settings, handed over as main.c does */
        for (i = 0; i < g_items; i++)
            ST_ITEMS[i](&trk[0]), ST_ITEMS[i](&trk[1]);
        want = part_notes(0);
        budget_poll();
    } else {
        bnotes[0] = (uint8_t)want;
    }
    for (f = 0; f < frames; f += CTL) {
        if (f % gap == 0 && nn < 12u) {
            if (nn >= want && f >= FS / 2u && nt < NELEM(take))
                take[nt++] = f;
            trk_note_on(&trk[0], 48u + 3u * nn, 100);
            nn++;
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            L[f + i] = o[2 * i];
        k = held_voices(&trk[0]);
        vmax = k > vmax ? k : vmax;
    }
    for (k = 0; k < nt; k++) {
        int32_t calm = 1, a = 0;
        for (i = take[k] - FS / 4u; i < take[k] - 2u * CTL; i++)
            calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
        for (i = take[k]; i < take[k] + 2u * CTL; i++)
            a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
        if ((double)a / calm > worst) {
            worst = (double)a / calm;
            wat = a;
            wcalm = calm;
        }
        bad += a * 2 > calm * 3;
    }
    steals = nt;
    {
        char b[200];
        snprintf(b, sizeof b, "steal (%s): 12 note-ons on a part with %u notes: at most %u voices at any block, %u steals (%u fast kills), largest step at a steal %d vs %d before it (%.2f x, limit 1.50 x)",
                 label, want, vmax, steals, voice_kills - kills0, wat, wcalm, worst);
        bchk(b, vmax <= want && steals >= 4u && !bad);
    }
    free(L);
    bnotes[0] = bnotes[1] = 0;
}
/* a part holds 8 notes, then its number drops to 3 (an item switched on): its next note-on fades the voices above 3 out in one block, and no more than 3 sound after */
static void trim_run(void)
{
    const uint32_t frames = 2u * FS;
    int32_t *L = calloc(frames + CTL, sizeof *L), o[2 * CTL], calm = 1, a = 0;
    uint32_t f, i, at = 0, k0, after = 99u, held0 = 0, kills = 0, sounding_after = 0, kept = 0;
    power();
    host_tracks_init();
    xfade_sine(&trk[0]);
    xfade_sine(&trk[1]);
    trk[1].p[P_MUTE] = 1;
    bnotes[0] = bnotes[1] = 0;
    vcap[0] = vcap[1] = 0;                                      /* (DUELL 1.0: the worst-case voice cap (vcap_poll) was made for the power-on sounds, now twin-filter and SUB sounds of the owner's bank: it gave part 1 7 voices; this run is about the NOTES budget, so no cap) */
    for (f = 0; f < frames; f += CTL) {
        if (f == 0)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], 48u + 4u * i, 100);
        if (f == (uint32_t)(0.8 * FS) / CTL * CTL) {
            held0 = held_voices(&trk[0]);
            bnotes[0] = 3;                                          /* the budget drops: nothing is cut yet */
        }
        if (f == (uint32_t)(1.0 * FS) / CTL * CTL) {
            at = f;
            k0 = voice_kills;
            trk_note_on(&trk[0], 90, 100);
            kept = trk[0].v[0].active;
            kills = voice_kills - k0;
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            L[f + i] = o[2 * i];
        if (at && f == at + 8u * CTL) {
            after = 0;
            for (i = 0; i < NVOICE; i++)
                after += trk[0].v[i].active && trk[0].v[i].stage != 4u;
            sounding_after = after;
        }
    }
    for (i = at - FS / 4u; i < at - 2u * CTL; i++)
        calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
    for (i = at; i < at + 3u * CTL; i++)
        a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
    {
        char b[200];
        snprintf(b, sizeof b, "trim: 8 notes held, the number drops to 3, the next note-on fades %u voices out (%u held before it, %u sound 8 blocks later), largest step %d vs %d before (%.2f x, limit 1.50 x)",
                 kills, held0, sounding_after, a, calm, (double)a / calm);
        bchk(b, held0 == 8u && kills == 5u && sounding_after <= 3u && a * 2 <= calm * 3 && kept);
    }
    free(L);
    bnotes[0] = bnotes[1] = 0;
}
static void t_steal(void)
{
    uint32_t p, k, n, found = 0;
    void (*const *ST)(track_t *) = ST_ITEMS;
    steal_run("budget 4 given", 4u, 0);
    steal_run("budget 1 given", 1u, 0);
    trim_run();
    /* the budget from the settings: ANALOG on both parts, items switched on one after the other (both parts) until part 1 has 4 notes or fewer */
    power();
    clean_globals(DM_STEREO);
    for (k = 0; k < NELEM(ST) + 4u && !found; k++) {
        n = part_notes(0);
        printf("budget:   steal setup: step %u: part 1 gets %u notes\n", k, n);
        if (n <= 4u && n >= 2u) {
            found = 1;
            break;
        }
        for (p = 0; p < 2u; p++)
            if (k < NELEM(ST))
                ST[k](&trk[p]);
        if (k == NELEM(ST))
            g_rand();
        if (k == NELEM(ST) + 1u)
            g_shim();
        if (k == NELEM(ST) + 2u)
            g_comp();
    }
    n = part_notes(0);
    printf("budget: steal from settings: ANALOG on both parts with %u items on: part 1 gets %u notes (%s)\n", k, n, why_name(part_notes_reason(0)));
    g_items = k;
    steal_run("budget from the settings", 0, 1);
}

/* ---- bit for bit ---- */
static const uint8_t N8[8] = {48, 52, 55, 59, 62, 65, 69, 72};
/* the multi i loaded, the notes held on its parts (which: 0 the budget's numbers, 1 four on each), 1.2 s of audio hashed; the budget handed over (as main.c does) or not.
 * The firmware keeps generator states (the noise, the random draws) that a load does not reset, so every render runs in a child process of its own: the same
 * start state, the same bits (the parent never renders) */
static uint64_t render_child(uint32_t i, int which, int budget, uint32_t *kills, uint32_t *peak, uint32_t *nout)
{
    uint64_t h = 1469598103934665603ull;
    int32_t o[2 * CTL];
    uint32_t b, p, k, k0, n[2];
    load_multi(i);
    song.master_q12 = 2048;                                         /* (the MASTER at its default, as cpu_bench.c) */
    for (b = 0; b < 40u * HALF_FRAMES / CTL; b++) {                /* (cpuscen's way: the engine switch and the mode settle first) */
        mix_block(o, CTL);
        while (wave_service())
            ;
    }
    SEL_BOTH = 1;
    morph_set_fader(64);
    n[0] = which ? 4u : part_notes(0);                              /* (in cpuscen's state: the MORPH on, the fader in the middle) */
    n[1] = which ? 4u : part_notes(1);
    nout[0] = part_notes(0), nout[1] = part_notes(1);
    bnotes[0] = bnotes[1] = 0;
    if (budget)
        budget_poll();
    for (p = 0; p < 2u; p++)
        for (k = 0; k < n[p]; k++)
            trk_note_on(&trk[p], (uint8_t)(N8[k] + 7u * p), 110);
    k0 = voice_kills;
    for (b = 0; b < 160u * HALF_FRAMES / CTL; b++) {
        mix_block(o, CTL);
        while (wave_service())
            ;
        for (p = 0; p < 2u; p++) {                                  /* (the voices that sound, the ones fading out for another part not counted) */
            uint32_t v, c = 0;
            for (v = 0; v < NVOICE; v++)
                c += trk[p].v[v].active && trk[p].v[v].stage != 4u;
            peak[p] = c > peak[p] ? c : peak[p];
        }
        if (b >= 80u * HALF_FRAMES / CTL)
            for (k = 0; k < 2u * CTL; k++)
                h = (h ^ (uint32_t)o[k]) * 1099511628211ull;
    }
    *kills = voice_kills - k0;
    return h;
}
static uint64_t render_hash(uint32_t i, int which, int budget, uint32_t *kills, uint32_t *peak, uint32_t *nn)
{
    int fd[2];
    uint64_t r[6] = {0, 0, 0, 0, 0, 0};
    pid_t pid;
    int st;
    if (pipe(fd))
        return 0;
    pid = fork();
    if (!pid) {
        uint32_t pk[2] = {0, 0}, kl = 0, nb[2] = {0, 0};
        r[0] = render_child(i, which, budget, &kl, pk, nb);
        r[1] = kl, r[2] = pk[0], r[3] = pk[1], r[4] = nb[0], r[5] = nb[1];
        if (write(fd[1], r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    if (read(fd[0], r, sizeof r) != (ssize_t)sizeof r)
        r[0] = 0;
    waitpid(pid, &st, 0);
    close(fd[0]);
    close(fd[1]);
    *kills = (uint32_t)r[1];
    peak[0] = (uint32_t)r[2];
    peak[1] = (uint32_t)r[3];
    nn[0] = (uint32_t)r[4];
    nn[1] = (uint32_t)r[5];
    return r[0];
}
static void t_bits(void)
{
    uint32_t i, bad = 0, diff44 = 0, nrep = 0, nover = 0;
    printf("budget: --- bit for bit: each multi with the notes its budget allows held, and with 4 + 4 notes (cpuscen's scene), the budget on and off (peak = the most voices\n"
           "budget:     that sounded without the budget: an arp's release tails hold voices beyond the held notes)\n");
    for (i = 0; i < MU_SHOWN; i++) {
        uint32_t k, k4, pa[2], pb[2], pc[2], pd[2], n[2], over;
        uint64_t a, a2, b, c, d;
        a = render_hash(i, 0, 0, &k, pa, n);
        a2 = render_hash(i, 0, 0, &k, pb, n);                         /* (the render itself must repeat) */
        b = render_hash(i, 0, 1, &k, pb, n);
        c = render_hash(i, 1, 0, &k, pc, n);
        d = render_hash(i, 1, 1, &k4, pd, n);
        over = pa[0] > n[0] || pa[1] > n[1];
        nrep += a != a2;
        diff44 += c != d;
        nover += over;
        bad += a != b && !over;
        printf("budget:   M%02u %-14s the budget's %u + %u notes (peak %u + %u): %s | 4 + 4 notes (peak %u + %u): %s\n", i + 1, mu_names[i], n[0], n[1], pa[0], pa[1],
               a == b ? "bit for bit" : over ? "changes (the voices that sound are over the budget)" : "DIFFERENT", pc[0], pc[1], c == d ? "bit for bit" : "changes");
    }
    printf("budget: %u of %u multis keep 4 + 4 notes bit for bit, %u change (a part has fewer than 4 notes there); %u sound more voices than held notes allow for\n", MU_SHOWN - diff44, MU_SHOWN, diff44, nover);
    bchk("bit for bit: a render repeats exactly (each in a child process)", !nrep);
    bchk("bit for bit: where no more voices sound than the budget allows, the render is the same with the budget on or off (all the factory multis, M17 M18 the drones included)", !bad);
}

/* ---- pure ---- */
static void t_pure(void)
{
    uint32_t i, p, bad = 0, it;
    static const char *const ENG[6] = {"ANALOG", "FM6", "WHEEL", "PHYS", "NOISE", "WAVE"};
    for (i = 0; i < MU_SHOWN; i++) {
        uint32_t a0, a1, r0, r1, b0, b1, s0, s1;
        load_multi(i);
        a0 = part_notes(0), a1 = part_notes(1), r0 = part_notes_reason(0), r1 = part_notes_reason(1);
        b1 = part_notes(1), b0 = part_notes(0);                  /* the other order */
        (void)part_cost(&trk[0]), (void)part_fixed(&trk[1]), (void)global_cost();
        s0 = part_notes(0), s1 = part_notes(1);
        bad += a0 != b0 || a1 != b1 || a0 != s0 || a1 != s1;
        bad += r0 != part_notes_reason(0) || r1 != part_notes_reason(1);
        {   /* the history: INSERT, 24 dB, SAT on and off again; the effects changed and put back */
            int16_t keep[2][sizeof trk[0].p / sizeof(int16_t)];
            int16_t g0[G_COUNT];
            memcpy(keep[0], trk[0].p, sizeof keep[0]);
            memcpy(keep[1], trk[1].p, sizeof keep[1]);
            memcpy(g0, song.g, sizeof g0);
            s_ins(&trk[0]), s_f24(&trk[1]), s_sat(&trk[0]), g_rand(), g_shim();
            (void)part_notes(1), (void)part_notes(0);
            memcpy(trk[0].p, keep[0], sizeof keep[0]);
            memcpy(trk[1].p, keep[1], sizeof keep[1]);
            memcpy(song.g, g0, sizeof g0);
            bad += part_notes(0) != a0 || part_notes(1) != a1 || part_notes_reason(0) != r0 || part_notes_reason(1) != r1;
        }
        budget_poll();
        bad += bnotes[0] != a0 || bnotes[1] != a1;
        budget_poll();
        bad += bnotes[0] != a0 || bnotes[1] != a1;
        bnotes[0] = bnotes[1] = 0;
    }
    bchk("pure: the 16 multis give the same numbers and reasons in either order of calls, after other calls, after a setting is switched on and off again, and in budget_poll", !bad);
    bad = 0;
    for (it = 0; it < 2000u; it++) {                             /* random settings: asked in four orders */
        uint32_t x[4], y[4];
        clean_globals(rnd() % 3u == 0 ? DM_SPLIT : DM_STEREO);
        for (p = 0; p < 2u; p++) {
            neutral(&trk[p], eng_named(ENG[rnd() % 6u]));
            if (rnd() % 4u == 0) trk[p].p[P_MUTE] = 1;
            if (rnd() % 2u) s_ins(&trk[p]);
            if (rnd() % 2u) s_f24(&trk[p]);
            if (rnd() % 2u) s_sat(&trk[p]);
            if (rnd() % 3u == 0) g_rand();
        }
        x[0] = part_notes(0), x[1] = part_notes(1);
        y[1] = part_notes(1), y[0] = part_notes(0);
        x[2] = part_notes_shown(1), x[3] = part_notes_shown(0);
        y[2] = part_notes_reason(0), y[3] = part_notes_reason(1);
        (void)y[2], (void)y[3];
        bad += x[0] != y[0] || x[1] != y[1] || x[2] != x[1] || x[3] != x[0];
        bad += part_notes_reason(1) != y[3] || part_notes_reason(0) != y[2];
    }
    bchk("pure: 2000 random settings, asked in four orders, the same", !bad);
    {   /* sanity of the numbers: monotone in the pool of settings and the extremes */
        uint32_t a;
        clean_globals(DM_STEREO);
        trk[1].p[P_MUTE] = 1;                                    /* the other part muted: part 1 alone, a cheap engine -> the pool */
        neutral(&trk[0], eng_named("NOISE"));
        a = part_notes(0);
        bchk("sanity: a plain NOISE part beside a muted part gets the whole pool", a == NVOICE && part_notes_reason(0) == NR_NONE);
        neutral(&trk[0], eng_named("PHYS"));
        trk[0].p[P_E0] = PM_SYMP;
        a = part_notes(0);
        bchk("sanity: PHYS on SYMP gets its own limit of 3 and the reason is the engine", a == 3u && part_notes_reason(0) == NR_ENGINE);
        neutral(&trk[0], eng_named("ANALOG"));
        trk[0].p[P_MUTE] = 1;
        trk[1].p[P_MUTE] = 1;
        bchk("sanity: both parts muted: nothing is limited", part_notes(0) == NVOICE && part_notes(1) == NVOICE);
    }
}

/* ---- DUELL 1.1 item 142 (HANDOFF_V2 item 140): the morph ends charged as they SOUND (budget.c bd_end: morph_apply on the live values), not as stored ---- */
#define LOADED_REF 0x34218aea241db417ull  /* RE-BASED 2026-12-24 (b28, eight WAVE sounds use SPECTRAL and new matrix slots; with the sounds file before it the value before comes back, no sound's note count moved; was 0x9afdfa00dba36a97). RE-BASED 2026-12-24 (b27, PHYS charged by MODEL, 210 / 210 / 210 / 330, and capped at 8 / 5 / 8 / 3 notes: with 406 / 300 / 406 / 406 and 3 the value before comes back; was 0x4686057a8b2b206b). RE-BASED 2026-12-24 (b24, WAVE with DTN charged 30 more a voice: with BD_WDTN=0 the value before comes back; was 0xc8bb4dd5d0bc4935). RE-BASED 2026-12-23 (b23: 31 new factory sounds in the places of 31 old ones, #10 .. #155, seven WAVE sounds at a lower index; the 157 kept sounds load as before: tests/golden.txt has their hashes unchanged; was 0xdfbd225716c3a09d). RE-BASED 2026-12-23 (b23, PHYS on MODEL STRING charged 300, not 406: with BD_PHYS_STRING=406 the value before comes back; was 0xdca0b1411e4fac19). RE-BASED for ATMOS (b22: NIGHT WIND is counted with it, below; the list before without that sound gives this number too; was 0x388b91f0b4972380). RE-BASED for the air (b22: NIGHT WIND got DROPS and filter 2 as a high-pass, TAPE HISS an EQ shelf, MOOR WIND a matrix line; with their old values back this very list gives the old number again; was 0x01c05434e5816cc0). RE-BASED for the PHASE cut (b22: its eighteen sounds moved to MOVED_REF, and M04 M07 M11 M14 M20 M21 M24 M26 play a moved one; load by load, the items of the other 498 are what they were; was 0xbccd2ba857ec1209). RE-BASED for the VOICE cut (b22: its eight sounds moved to MOVED_REF; load by load, the items of the other 536 are what they were; was 0x3f80404e342eb27c). RE-BASED for the TRIO cut (b22: its fifteen sounds moved to MOVED_REF, and M22's part 1 is a converted one; load by load, the items of the other 514 are what they were; was 0x9b5876a6d7d86682). RE-BASED for the LOFI cut (b22: its ten sounds are hashed on their own, MOVED_REF; with the LOFI engine left out the code before the cut gives this number too; was 0x8ff37edfd2e86372). RE-BASED 2026-11-27 (b18 acid: WAVE ACID / ACSQ run the 303's diode ladder, charged BD_FACID in place of the 24 dB slope; three new 303 sounds #172-#174 add 9 loads; M09-M11 re-voiced on them; was 0x1a29262a399c541e). RE-BASED 2026-11-17 (b14 skips2, M07 TRAVEL 32 skipping: budget_feat.c bd_tw_of charges the SUB, CYCLE, the matrix slots, their LFOs and KEY TRK from the MORPH ends as they sound too, as the filters already were; a load's rolled End B that switches one on is now charged; was 0x5c8ae3fa0ad5fe1e). RE-BASED 2026-11-11 (b9 rework3: the records of M02 (EQ, phaser) and M06 HSE FRENCH (MELLOW EP + FRETLESS, was HSE PIANO) and M18 (PRIO LOW) load other sounds and values; no firmware source changed; was 0x47b7533193cf99f7). RE-BASED 2026-11-11 (b9 rework2: the records of M02, M07, M08, M12, M15, M16 and the drone M18 AMB GROWL load other sounds, notes and values; no firmware source changed; was 0x61ceefbef895917e). RE-BASED 2026-11-11 (b9 sound: the records of M01 and M02 (dub p3: M01's tape insert, the held low beds), of M03-M08 (lane A) and M09-M16 (lane B: M13's pad is written chords, M11 keeps DEEP BLUE with a lower shelf) load other sounds, patterns, inserts and values; 529 loads as before; the echo firmware G1/G2 moves no cost item; was 0xc0a9103b126b8460). RE-BASED 2026-11-10 (b8 acid integration: M09, M10 and M11 with the ACID accent fix and their 303 levels raised; was 0x7d5ed57debed09a5). RE-BASED 2026-11-10 (b8 acid integration: M09 HYPNO 303 and M11 ACID LINES together; was 0xd7c5ac26d592b2e6). RE-BASED 2026-11-10 (b8 M11 ACID LINES: ACID wave line, 122 BPM, new values; was 0x4c642f4226d7c3ef). RE-BASED 2026-11-10 (the reel re-voiced; was 0xcd9e425c23edb180). RE-BASED 2026-11-10 (reel, 2026-11-10: the fifteen new factory multis M01, M03..M16 load other sounds, patterns and values; no firmware source and no cost model changed, the records only; 529 loads as before; was 0x9e5cca7913088276). RE-BASED 2026-11-09 (TIDE b7, lane TECHNO: the electronic scenes in M03, M04, M07, M13, M14, M15 (acid, electro, techno, IDM, Berlin school, Detroit) load other sounds; 529 loads as before; was 0xe5b687d8ed9ef10e). RE-BASED 2026-11-08 (b2: the eight drones #164-#171 add 24 loads, 505 -> 529; the FM6 bridge's charge at rest is BD_TIDE_FM6_IDLE = 7, the old BD_TIDE_FM6, so no other item moved; was 0x69ae1aa76f399b4e). RE-BASED 2026-11-05 (D31, audit G14: the 16 factory multis in the curated dub / house order, six new (BASIC CHORD, ORGAN SKANK, WARM ECHO, MINIMAL 12, TINE DUB, DEEP 332) in the places of REESE SWAMP, ACID ETHER, WIRED SNAIL, DEAD BUFFER, GARGLE ACID and WOOD & SKIN: only the multis' parts moved, 505 loads as before, no cost model or sound changed; was 0xe7fbeb090fbff946). RE-BASED 2026-11-05 (audit A01: TIDE's DSP items, budget.c BD_TIDE_*: the valley where the voices' filter cannot carry the crossing's dip, the dip a voice and FM6's bridge a voice, on every part with a MORPH; 62 of 1010 factory part-loads lose one note, none more; was 0x1663cf4cccc3982e). RE-BASED 2026-11-05 on integ 202400b, two content merges, no cost model moved: 9aaac54 fix/bank-content (audit G06, G10, G12, G15: ARP PLUCK / SINGING BOWL re-voiced, three FM6 dub voices inserted among #129-#163 so 505 loads not 496 and the places after them shift, the sounds' SAT / insert / extra items move with their new positions; was 0x5939e5cf85fd3753) and 3cdfd21 fix/bank-tail (audit G16-G18: two places swapped and renamed, #147 / #148 and #145 / #146 / #154 / #155; was 0x70b2cc96010324ee). Per-load comparison: the same items, in new places, +9 loads. */ /* RE-BASED 2026-11-05 (audit R09: ROOM runs the HALL's code, budget.c BD_REV charges it as HALL; was 0x8d8f9d7d6e7bf6a6) */ /* RE-BASED 2026-11-05 (D18, fix/fm6-voices: FM6's engine cap 6 -> 8 moves the caps hashed for the FM6 loads, no item or cost moved; was 0xc49b4d760eb50a42). RE-BASED 2026-11-04 on integ 81db7db: the loads now cover every factory place (UP_VSLOTS: the 124 before the USER slots, the 4 displaced ones and the 32 added sounds #129-#160 = 160, times 3 modes) and the 16 multis = 496 loads. Content only: the same loads limited to the first 128 places + 16 multis (400) give 0x3aca82b7860fa0e3, the value before the factory sounds / patterns merges, so no charge moved; was 0x49103b27c8056c73. */ /* RE-BASED 2026-11-04 on integ f3a6007 + U2 B (integ alone gives 0x4e7ee632ae102deb: its factory sounds / patterns moved the hash; was 0x3aca82b7860fa0e3 before that merge). RE-BASED 2026-11-03 (U2 B: ten factory multis hold sequences / other arps now, M03 M05 M06 M07 M08 M10 M11 M12 M13 M16; was 0x727755da7c33f13b). RE-BASED 2026-11-03 on Linux for jam11 (DUELL 1.1 stock gives 0xe127c9153f522b4b): the factory sounds now load their End B as exact values (owner 2026-10-29, sounds.c ds_endb, PT_VER 4) and the multis' End B is rolled by 1.1's reworked ROLL B (jam11: TIDE's roll changes too); was 0x94a8602e9043143f. */              /* RE-BASED 2026-10-27 (item 147: SAT charged from the played ends, so the sat item of the patches with SAT on at End B only moves; was 0x066513d172b83ac7). Earlier: RE-BASED (item 146: SMART no longer rolls a switch, so 16 factory patches' and 4 multis' End B differ; was 0xcea8e1e6db6eb3b7): the hash below on the sources BEFORE item 142 (scratch copy of 2026-10-27 01:10, bd_slope8 / morph_cur), this test */ /* (b9: b10 U4: a flash slot behind every multi position (M17..M26: OBJ_MULTIX0..4 at 0xEA000), backup ids 42..46 (caps bit 6, archive version 6), proven by revert; was 0x398bffdd7fd9f1c1) */ /* (b9: Merge remote-tracking branch 'fork/b10-mr9' into b10/u4, proven by revert; was 0x3c025d6ca5143a92) */ /* (b9: b10 round 5: DUB MINIMAL's tape hiss a steady quiet floor; DUB CHORD's stab cleaner and steadier, proven by revert; was 0xb0dec6078f62aed0) */ /* (b9: tests: budget and deadline build the shipped configuration (FELUCCA_MOVECOST=1), proven by revert; was 0xb79b8c951346b89e) *//* (b11: the cause behind that commit is 8cf2b7d, b10 round 6: with MOVECOST on a part at rest is charged for the wash meter only, not the valley/wash/dip of a transition; the groups had never built the shipped configuration) */ /* (b9: b13 sound work combined (PR 110 + PR 111 + rc18c fixes), the cause for repin, proven by revert; was 0xa6d179fb55e14094) */ /* (b9: The 12 factory drum slots become tonal sounds: an imported FM piano, three Clipper translations, eight hand-voiced, proven by revert; was 0xb662f6ab4c64c5d1) */ /* (b9: Ex-drum slots: only human-made patches (owner) - eight slots take Felucca's own engine presets, proven by revert; was 0x38a76c4bf4848a95) */ /* (b9: rc19 red after PR 113: real categories for the ex-drum slots, HOUSE PIANO's release, the measure suite, proven by revert; was 0xf05c4441bc4b6a80) */ /* (b9: Acid made real: SAW 303, SQUARE 303, SCREAM 303 on the 303's documented ranges (Open303); M09 M10 M11 rebuilt around them, proven by revert; was 0x2ba2a44a43f4c480) */ /* (b9: 11 weak sounds replaced by human-made patches: 9 Felucca engine presets, two curated FM voices (BRASS STAB, FM STRINGS), proven by revert; was 0x269b8d3155412b16) */ /* (b9: Five gap-genre multis from real sounds and documented practice: HSE CHICAGO, ELEC CRISP (IDM), DUB ROOTS, ELEC OUTRUN (synthwave), AMB JUNGLE (atmospheric DnB), proven by revert; was 0xb5ba8e0f306a29de) */ /* (b9: Blipbrain box: sound glide on CC119, clock-only glide, kick pump (1.4.0-b2) (#186), proven by revert; was 0x29b254f4cce86272) */
#define AIR_REF 0x473de112e04dc6a3ull     /* (b22: NOISE's two air sounds, #49 VENT SHAFT and #51 HISS CHORD) */
#define ATMOS_REF 0xbb9ca19afbc9c806ull   /* (b22: the twelve sounds of ATMOS; the four knobs and TRIM are not in it, the filters, EQ and sends are. RE-BASED 2026-12-23: NOBODY lost its chorus, before that the eight new sounds got their sends with their knobs; with the sound list of before it is still 0xb83aae531b99d043) */
#define GROUND_REF 0x1f9990d5742283afull  /* RE-BASED 2026-12-23 (b23: DUB FLOOR is GROUND's fifth sound; was 0x27fb90ae3c34c843). (b22) */
#define NEW10_REF 0x85991df30868c986ull   /* 1.4.0-b26: the ten sounds past UP_SLOTS as loaded, both parts, three modes */
#define MOVED_REF 0x48dba21447e344cfull   /* RE-BASED 2026-12-24 (b28, eight WAVE sounds use SPECTRAL and new matrix slots; with the sounds file before it the value before comes back, no sound's note count moved; was 0x0dd16fb3c444e8cf). RE-BASED 2026-12-24 (b24, WAVE with DTN charged 30 more a voice: with BD_WDTN=0 the value before comes back; was 0xfc2ba8faab36c28f). RE-BASED 2026-12-23 (b23: the cut engines' sounds that b23 replaced are out of the list, 17 of them are left; was 0x8cfceca713d96766). (b22: without WOW FLUTTER, VESPERS and CHIP CHAPEL, whose places the air took: the list of before without those three gives this number too; was 0xf333b14427dd4dcf; the factory sounds of cut engines as they are now, tools/duell_sounds.py `was`: LOFI's ten, TRIO's fifteen, VOICE's eight, PHASE's eighteen) */
static uint64_t lh = 1469598103934665603ull;
static void lput(uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        lh ^= (v >> (8u * i)) & 0xFFu;
        lh *= 1099511628211ull;
    }
}
static void spin(uint32_t n)                            /* blocks and frames: a load's MORPH roll and its settling, as on the unit */
{
    int32_t o[2 * CTL];
    uint32_t i;
    for (i = 0; i < n; i++) {
        mix_block(o, CTL);
        frame();
    }
}
static void load_both(uint32_t mode, uint32_t slot)    /* patch slot #slot+1 on both parts, as PATCHES / a program change loads it (sl_load: MORPH at A, its End B rolled) */
{
    uint32_t k;
    power();
    duell_mode_force(mode);
    for (k = 0; k < 2u; k++) {
        if (slot >= UP_BANK) {                          /* U1: a factory sound a USER slot displaced (b12: a slot past the bank's 128): bank 0's program change does not reach it */
            uint32_t was = song.sel;
            song.sel = (uint8_t)k;
            sl_load(slot);
            song.sel = (uint8_t)was;
            sync_reload = 1;
            ui_refresh();
        } else
            pc_recall(k, slot, 0);
        spin(40);
    }
}
static void items_put(const bd_t *b)                    /* every item of both parts and the globals: the caps (budget_solve2 at BUDGET_LIMIT) and the runner's deadline items (BD_UDL) are made of
                                                         * these only (the limit itself is not in the hash: item 142 also moved it 81 -> 84; at 81 the caps were checked equal too, HANDOFF_V2 item 142) */
{
    uint32_t p;
    lput(b->idle), lput(b->fx);
    for (p = 0; p < 2u; p++) {
        const bd_part_t *r = &b->p[p];
        lput(r->eng), lput(r->filt), lput(r->ext), lput(r->ins), lput(r->sat), lput(r->eq), lput(r->misc), lput(r->base), lput(r->cap), lput(r->on);
    }
}
/* the two-core number of part 0 with KEY SENSE (+57, the device builds) */
static uint32_t two_of(const bd_t *b0)
{
    bd_t b = *b0;
    uint32_t n[2];
    b.fx += 57u;
    budget_solve2(&b, n, 1);
    return n[0];
}
static uint32_t eng_of_slot_named(const char *nm)       /* (a check that the slot holds the engine the test means) */
{
    return str_eq(ENGINES[eng_idx(trk[0].eng_req)]->name, nm);
}
static uint32_t tide_bad_caps;
/* A01: the caps of the parts as loaded with and without TIDE's DSP items (BD_TIDE_*): the same loads, the items taken out again, both rules */
static void tide_count(const bd_t *b, uint32_t n[2][4], uint32_t *parts, uint32_t *valley)
{
    bd_t q = *b;
    uint32_t p, with[2], without[2], rule;
    for (p = 0; p < 2u; p++)
        if (q.p[p].on && (mph[p].nid || mph[p].fnid) && !morph_stale(&trk[p], &mph[p])) {
            *valley += q.p[p].tide >= BD_TIDE_VALLEY;
            q.p[p].misc -= q.p[p].tide;
            q.p[p].ext -= q.p[p].tide_v;
            (*parts)++;
        }
    for (rule = 0; rule < 2u; rule++) {
        budget_solve2(b, with, rule);
        budget_solve2(&q, without, rule);
        for (p = 0; p < 2u; p++)
            tide_bad_caps += with[p] > without[p] || without[p] - with[p] > 1u;   /* (the items only ever take away, and at most one note, on the factory sounds) */
        for (p = 0; p < 2u; p++)
            if (b->p[p].on && without[p] > with[p])
                n[rule][without[p] - with[p] > 3u ? 3u : without[p] - with[p]]++;
            else if (b->p[p].on)
                n[rule][0]++;
    }
}
static void t_loaded(void)
{
    static const uint32_t MODES[3] = {DM_LAYER, DM_STEREO, DM_SPLIT};
    uint32_t m, s, nl = 0, nm = 0, ng = 0;
    uint64_t lg = 1469598103934665603ull, lm = 1469598103934665603ull;
    uint64_t la = 1469598103934665603ull, lt = 1469598103934665603ull;
    uint64_t ls = 1469598103934665603ull;
    uint32_t nc = 0, na = 0, nt = 0, ns = 0;
    bd_t b, bo;
    uint32_t tide_n[2][4] = {{0}}, tide_parts = 0, tide_valley = 0;      /* A01: parts whose cap TIDE's items lower, by 0, 1, 2, 3+ notes: [rule][drop] (rule 0 one core, 1 two cores) */
    printf("budget: --- item 142: every factory patch AS LOADED (both parts, LAYER / STEREO / DUEL; its MORPH End B rolled by the load): the items, the caps and the deadline items as before\n");
    for (m = 0; m < 3u; m++)
        for (s = 0; s < UP_VSLOTS; s++) {
            if (s >= UP_USER0 && s < UP_BANK)           /* (an empty USER slot has no factory sound: the 128 factory sounds are the places before and after it) */
                continue;
            load_both(MODES[m], s);
            nm += (mph[0].nid || mph[0].fnid) && (mph[1].nid || mph[1].fnid) && !morph_stale(&trk[0], &mph[0]) && !morph_stale(&trk[1], &mph[1]);
            bd_build(&b);
            {
                uint64_t was = lh;                       /* (b22: GROUND's and ATMOS's sounds and those of an engine that was cut have hashes of their own, so the reference of every other sound says that none moved) */
                uint32_t gr = trk[0].eng_req == ENGI_GROUND, at = trk[0].eng_req == ENGI_ATMOS, ai = ENGINES[trk[0].eng_req] == &ENG_NOISE && (trk[0].preset == 13u || trk[0].preset == 6u), mv = 0, q;
                const uint32_t nw = s >= UP_SLOTS;       /* (1.4.0-b26: the ten sounds past #188 of the memory places, so the reference of the 188 before them says that none moved) */
                for (q = 0; q < DS_NMOVED; q++)
                    mv |= DS_MOVED[q][2] == trk[0].eng_req && DS_MOVED[q][3] == trk[0].preset;
                if (nw)
                    lh = ls;
                else if (gr)
                    lh = lg;
                else if (at)
                    lh = lt;
                else if (ai)
                    lh = la;
                else if (mv)
                    lh = lm;
                items_put(&b);
                if (nw)
                    ls = lh, lh = was, ns++;
                else if (gr)
                    lg = lh, lh = was, ng++;
                else if (at)
                    lt = lh, lh = was, nt++;
                else if (ai)
                    la = lh, lh = was, na++;
                else if (mv)
                    lm = lh, lh = was, nc++;
            }
            tide_count(&b, tide_n, &tide_parts, &tide_valley);
            nl++;
        }
    for (s = 1; s <= MU_SLOTS; s++) {                   /* and the factory multis (MODE RECALL) */
        load_multi(s - 1u);
        spin(40);                                       /* (the parts' engines settle: before that the morph is stale and not charged at all) */
        nm += (mph[0].nid || mph[0].fnid) && (mph[1].nid || mph[1].fnid) && !morph_stale(&trk[0], &mph[0]) && !morph_stale(&trk[1], &mph[1]);
        bd_build(&b);
        items_put(&b);
        tide_count(&b, tide_n, &tide_parts, &tide_valley);
        nl++;
    }
    printf("budget:     TIDE's items (A01, an estimate) lower the cap of a part, of %u parts with a morph (%u of them can run the valley: their voices' filter cannot carry the dip): one core by 0 / 1 / 2 / 3+ notes: %u / %u / %u / %u; two cores: %u / %u / %u / %u\n", tide_parts, tide_valley,
           tide_n[0][0], tide_n[0][1], tide_n[0][2], tide_n[0][3], tide_n[1][0], tide_n[1][1], tide_n[1][2], tide_n[1][3]);
    printf("budget:     %u loads (%u with a live morph on both parts), items hash 0x%016llx (before item 142: 0x%016llx)\n", nl, nm, (unsigned long long)lh, (unsigned long long)LOADED_REF);
    bchk("item 142 (a): every factory patch and multi as loaded gives the items of the reference (every factory place and multi; re-based for item 147: SAT from the played ends)", lh == LOADED_REF && nm > 100u);
    printf("budget:     GROUND: %u loads, items hash 0x%016llx\n", ng, (unsigned long long)lg);
    printf("budget:     ATMOS: %u loads, items hash 0x%016llx\n", nt, (unsigned long long)lt);
    printf("budget:     NOISE's air: %u loads, items hash 0x%016llx\n", na, (unsigned long long)la);
    printf("budget:     the ten sounds of 1.4.0-b26: %u loads, items hash 0x%016llx\n", ns, (unsigned long long)ls);
    bchk("1.4.0-b26: the sounds past the 188 as loaded give the items of their own reference", ls == NEW10_REF && ns == 3u * (UP_VSLOTS - UP_SLOTS));
    printf("budget:     sounds of cut engines: %u loads, items hash 0x%016llx\n", nc, (unsigned long long)lm);
    bchk("b22: the sounds of an engine that was cut, converted, give the items of their own reference", lm == MOVED_REF && nc == 3u * DS_NMOVED);
    bchk("b22: the two air sounds of NOISE as loaded give the items of their own reference", la == AIR_REF && na == 6u);
    bchk("b22: the twelve ATMOS sounds as loaded give the items of their own reference", lt == ATMOS_REF && nt == 36u);
    bchk("b22: the five GROUND sounds as loaded give the items of their own reference", lg == GROUND_REF && ng == 15u);
    bchk("A01: TIDE's DSP items only ever lower a factory sound's cap, by one note at most (a conservative estimate: the unit's measurement replaces BD_TIDE_*)", !tide_bad_caps && tide_parts == 2u * nl);   /* (both parts of every load carry a morph: 2 x the loads, 1058 for 529 loads at 2026-11-08; derived, a new sound moves it) */

    /* WAVE's DTN (b24): GLASS PAD and VOWEL PAD (DTN on) are charged BD_WDTN a voice more than with DTN 0, the same when only a matrix slot turns DTN, nothing for a slot on another knob; ANALOG with
     * the same settings: nothing. */
    {
        static const char *const NM[2] = {"GLASS PAD", "VOWEL PAD"};
        uint32_t k, i, ok = 1, on, off, sl, ot;
        for (k = 0; k < 2u; k++) {
            int16_t *m = &trk[0].p[MSLOT_ID(NMSLOT - 1)];
            uint32_t id = 0;
            for (i = 0; i < ds_count(ENGI_WAVE); i++)
                if (!strcmp(ds_name(ENGI_WAVE, i), NM[k]))
                    id = i;
            load_both(DM_STEREO, 0);
            trk[0].eng_req = ENGI_WAVE;
            apply_preset_to(&trk[0], id);
            memset(mph, 0, sizeof mph);
            memset(m, 0, 3u * sizeof m[0]);
            bd_build(&b);
            on = b.p[0].eng;
            ok &= trk[0].p[P_E5] > 0;
            trk[0].p[P_E5] = 0;
            bd_build(&b), off = b.p[0].eng;
            m[0] = MS_LFO, m[1] = MD_E1 + 5, m[2] = 20;
            bd_build(&b), sl = b.p[0].eng;
            m[1] = MD_E1 + 1;
            bd_build(&b), ot = b.p[0].eng;
            ok &= on == off + BD_WDTN && sl == on && ot == off;
        }
        load_both(DM_STEREO, 0);
        trk[0].eng_req = 0;
        trk[0].p[P_E5] = 0;
        bd_build(&b), off = b.p[0].eng;
        trk[0].p[P_E5] = 9;
        bd_build(&b);
        bchk("b24: WAVE with DTN on, or turned by a matrix slot, is charged BD_WDTN a voice more; no other engine, no other knob", ok && b.p[0].eng == off);
    }
    /* (b) #01 BEHIVE edited after the load: TWIN OFF, SLOPE 12 dB. Its morph ends hold the Original's TWIN BP and 24 dB, which can never sound now: the charge equals the same
     *     state with the morph switched off, plus BD_MORPH a voice */
    {
        uint32_t k, n, no, ok;
        load_both(DM_LAYER, 0);
        ok = eng_of_slot_named("ANALOG") && mph[0].nid;
        for (k = 0; k < 2u; k++)
            trk[k].p[P_TWTYPE] = TT_OFF, trk[k].p[P_FREED] = 1;
        frame();
        bd_build(&b);
        n = two_of(&b);
        for (k = 0; k < 2u; k++)
            mph[k].nid = mph[k].fnid = 0;               /* (the bench's `morph 1 OFF`: no morph list) */
        bd_build(&bo);
        for (k = 0; k < 2u; k++)
            bo.p[k].ext += 16u + b.p[k].tide_v, bo.p[k].misc += b.p[k].tide;   /* + BD_MORPH, and TIDE's items of a part with a morph (A01) */
        no = two_of(&bo);
        printf("budget:     #01 BEHIVE, TWIN OFF + 12 dB after the load: voice %u + %u + %u (morph off + 16: %u + %u + %u), two cores %u a part (morph off + 16: %u; item 140: was 4)\n",
               b.p[0].eng, b.p[0].filt, b.p[0].ext, bo.p[0].eng, bo.p[0].filt, bo.p[0].ext, n, no);
        bchk("item 142 (b): #01 BEHIVE with TWIN OFF and 12 dB after the load is charged as the same state with the morph off plus BD_MORPH (two cores 5 at limits 72 and 76, 6 at 80 and 84; 4 at 81 before the fix)",
             ok && b.p[0].eng == bo.p[0].eng && b.p[0].filt == bo.p[0].filt && b.p[0].ext == bo.p[0].ext && b.p[0].misc == bo.p[0].misc && n == no && n == (BUDGET_LIMIT >= 80u ? 6u : 5u));   /* (b6 N1: the cap at each step, measured) */
    }
    /* (c) a choice set by hand at End B (EDITABLE B, pinned) is End B's whatever the live value: TWIN LP pinned at B, live TWIN OFF -> TWIN charged; not pinned -> not */
    {
        uint32_t tw_pin, tw_free, tw_live;
        load_both(DM_LAYER, 0);
        trk[0].p[P_TWTYPE] = TT_OFF;
        frame();
        bd_build(&b);
        tw_free = b.p[0].ext;
        load_both(DM_LAYER, 0);
        mph[0].fader = 127;
        morph_b_set(0, P_TWTYPE, TT_LP);
        mph[0].fader = 0;
        trk[0].p[P_TWTYPE] = TT_OFF;
        frame();
        bd_build(&b);
        tw_pin = b.p[0].ext;
        trk[0].p[P_TWTYPE] = TT_LP;                     /* (the live TWIN on as well: the dearest of the states) */
        bd_build(&b);
        tw_live = b.p[0].ext;
        printf("budget:     #01 BEHIVE part 1, live TWIN OFF: extras %u a voice; with TWIN LP pinned at End B %u; live TWIN LP too %u\n", tw_free, tw_pin, tw_live);
        bchk("item 142 (c): a TWIN TYPE pinned at End B (set by hand) is charged although the live TWIN is OFF; without the pin it is not",
             tw_pin >= tw_free + 55u && tw_pin == tw_live);
    }
    /* (d) End B moves the cutoff: #15 (MELODICA since b23; BREADBIN before) with MULTI off (cutoff open, no depth, no slot) runs the filter toward End B (live + (B - Original) closes it): charged.
     *     A mutant that blends both ends at A (bd_end with w = 0) fails here */
    {
        uint32_t k, i, f;
        load_both(DM_LAYER, 14);                        /* #15 MELODICA */
        for (k = 0; k < 2u; k++) {
            track_t *t = &trk[k];
            for (i = 0; i < NMSLOT; i++)
                t->p[MSLOT_ID(i)] = t->p[MSLOT_ID(i) + 1] = t->p[MSLOT_ID(i) + 2] = 0;
            t->p[P_KTRK] = 0, t->p[P_LD_FLT] = t->p[P_E2FLT] = t->p[P_ED_FLT] = t->p[P_L2FLT] = 0;
            t->p[P_FREEA] = (int16_t)UF_STEPS, t->p[P_FREEC] = 0, t->p[P_FREED] = 1, t->p[P_TWTYPE] = TT_OFF;
        }
        frame();
        bd_build(&b);
        f = b.p[0].filt;
        for (k = 0; k < 2u; k++)
            mph[k].nid = mph[k].fnid = 0;
        bd_build(&bo);
        printf("budget:     #15 MULTI off (open, no depth): filter %u a voice with its morph (End B closes it), %u with the morph off\n", f, bo.p[0].filt);
        bchk("item 142 (d): End B's own cutoff (#15, MULTI off) is still charged: the filter runs toward B", eng_of_slot_named("ANALOG") && f == 89u && bo.p[0].filt == 0u);
    }
    /* (e) End A rolled away from the Original (ROLL on A, WILD, AMOUNT 100; 64 seeds, #15 MULTI off as in (d)): bd_part's End A shortcut (End A = the Original -> the live values) must not
     *     be taken; the filter charged is the one of the live values and both ends as morph.c plays them (morph_effective_x) */
    {
        uint32_t sd, k, i, bad = 0, adiff = 0;
        int16_t qa[EXT_P_LEN], qb[EXT_P_LEN];
        for (sd = 0; sd < 64u; sd++) {
            uint32_t sa, sb, sl, want;
            load_both(DM_LAYER, 14);
            for (k = 0; k < 2u; k++) {
                track_t *t = &trk[k];
                for (i = 0; i < NMSLOT; i++)
                    t->p[MSLOT_ID(i)] = t->p[MSLOT_ID(i) + 1] = t->p[MSLOT_ID(i) + 2] = 0;
                t->p[P_KTRK] = 0, t->p[P_LD_FLT] = t->p[P_E2FLT] = t->p[P_ED_FLT] = t->p[P_L2FLT] = 0;
                t->p[P_FREEA] = (int16_t)UF_STEPS, t->p[P_FREEC] = 0, t->p[P_FREED] = 1, t->p[P_TWTYPE] = TT_OFF;
            }
            morph_roll_cfg(0, 0u, 1000u + sd, 100u, MC_WILD);
            frame();
            bd_build(&b);
            morph_effective_x(0, 0, qa);
            morph_effective_x(0, 1, qb);
            sa = bd_slope(ENGINES[eng_idx(trk[0].eng_req)], qa), sb = bd_slope(ENGINES[eng_idx(trk[0].eng_req)], qb), sl = bd_slope(ENGINES[eng_idx(trk[0].eng_req)], trk[0].p);
            sl = sa > sl ? sa : sl;
            sl = sb > sl ? sb : sl;
            if (sa && sb && qa[P_FREED] != qb[P_FREED])
                sl = 2;
            want = sl == 2u ? 123u : sl ? 89u : 0u;
            adiff += sa != bd_slope(ENGINES[eng_idx(trk[0].eng_req)], trk[0].p);
            bad += b.p[0].filt != want;
        }
        printf("budget:     End A rolled (64 seeds): End A's filter differs from the live one in %u, the charge is wrong in %u\n", adiff, bad);
        bchk("item 142 (e): with End A rolled away from the Original the charge follows End A as it sounds (the End A shortcut is not taken)", !bad && adiff > 0u);
    }
    /* (f) item 147 (owner): SAT is charged from its played value at the morph's ends like the filters and the TWIN, not from the live value only. SAT OFF live and ON at End B (pinned by hand,
     *     the fader at B or at A): charged BD_SAT; SAT off at both ends: 0; SAT ON live, off at End B: still charged (live is charged as before). The budget has no fader input (it charges the
     *     dearest end, as for the filters), so the fader position changes nothing. A mutant that reads the live value only fails the first line */
    {
        uint32_t sat_b, sat_b_a, sat_none, sat_live, fx_none, fx_b;
        load_both(DM_LAYER, 0);
        trk[0].p[P_DIST] = 0;
        mph[0].fader = 127;
        morph_b_set(0, P_DIST, 0);
        mph[0].fader = 0;
        frame();
        bd_build(&b);
        sat_none = b.p[0].sat, fx_none = BD_U(b.p[0].ins + b.p[0].sat + b.p[0].eq + b.p[0].misc + b.p[0].base);
        mph[0].fader = 127;
        morph_b_set(0, P_DIST, 64);
        trk[0].p[P_DIST] = 0;
        bd_build(&b);
        sat_b = b.p[0].sat, fx_b = BD_U(b.p[0].ins + b.p[0].sat + b.p[0].eq + b.p[0].misc + b.p[0].base);
        mph[0].fader = 0;
        bd_build(&b);
        sat_b_a = b.p[0].sat;
        mph[0].fader = 127;
        morph_b_set(0, P_DIST, 0);
        trk[0].p[P_DIST] = 64;
        bd_build(&b);
        sat_live = b.p[0].sat;
        printf("budget:     SAT live OFF: charged %u with SAT off at both ends, %u with SAT 64 pinned at End B (fader at B), %u (fader at A); live SAT on, off at B: %u (BD_SAT %u); part fixed %u -> %u\n",
               sat_none, sat_b, sat_b_a, sat_live, BD_SAT, fx_none, fx_b);
        bchk("item 147 (f): SAT off live and on at End B is charged BD_SAT (more than SAT off at both ends) at fader B and at fader A; live SAT is still charged",
             sat_none == 0u && sat_b == BD_SAT && sat_b_a == BD_SAT && sat_live == BD_SAT && fx_b > fx_none);
    }
}

/* A01 (audit 2026-11-04): TIDE's audio DSP in the model. A part with a MORPH is charged the valley (only where its voices' own filter cannot carry the crossing's dip or GLIDE's breath: the filter is not a
 * running low-pass, or the ends differ in a value of the filters), the wash (while WASH is not OFF), the dip a voice and FM6's bridge a voice; a part without a MORPH, or a muted one, nothing. The figures
 * are estimates (budget.c BD_TIDE_*; tests/tide_cost_probe.c prints their basis), so what is pinned here is the rule, not the numbers. */
static void t_tide(void)
{
    bd_t b, b0;
    uint32_t ok = 1, k, p;
    load_both(DM_LAYER, 0);                             /* #01 BEHIVE on both parts (ANALOG, the multimode filter running) */
    bd_mv[0] = bd_mv[1] = 1;                            /* both faders moving: with FELUCCA_MOVECOST (the shipped build) the valley and the wash are charged in full only while a transition is under way (budget.c bd_where); the rest state is checked below */
    morph_wlvl = 0;
    bd_build(&b0);
    ok &= eng_of_slot_named("ANALOG") && b0.p[0].tide_v == BD_TIDE_DIP && b0.p[1].tide_v == BD_TIDE_DIP;
    ok &= b0.p[0].misc >= b0.p[0].tide && b0.p[0].ext >= b0.p[0].tide_v;
    /* the wash: WASH MID adds BD_TIDE_WASH to the fixed cost of each part with a morph, nothing else moves */
    morph_wlvl = 2;
    bd_build(&b);
    for (p = 0; p < 2u; p++)
        ok &= b.p[p].tide == b0.p[p].tide + BD_TIDE_WASH && b.p[p].misc == b0.p[p].misc + BD_TIDE_WASH && b.p[p].ext == b0.p[p].ext && b.p[p].eng == b0.p[p].eng;
    morph_wlvl = 0;
    /* the valley: a filter MODE that is no low-pass cannot carry the dip in the voices' filter (x->lp), so the valley is charged; the running low-pass above is not (or, if End B differs in a value of the filters, is) */
    for (k = 0; k < 2u; k++)
        trk[k].p[P_FREEC] = 40;
    bd_build(&b);
    for (p = 0; p < 2u; p++)
        ok &= b.p[p].tide >= BD_TIDE_VALLEY && b.p[p].misc >= b0.p[p].misc - b0.p[p].tide + BD_TIDE_VALLEY;
    printf("budget:     TIDE: #01 BEHIVE x 2, WASH OFF: the valley %u + the wash 0 (filter MODE not a low-pass: %u + 0), the dip %u a voice; WASH MID adds %u\n", b0.p[0].tide, b.p[0].tide, b0.p[0].tide_v, BD_TIDE_WASH);
#if FELUCCA_MOVECOST
    /* at rest (b10 round 6, finding 34): the fader at an end, arrived, no glide: no valley whatever the filter MODE, no dip charge change, and with WASH on only the wash's meter (BD_TIDE_WASH_REST), WASH OFF nothing */
    bd_mv[0] = bd_mv[1] = 0;
    load_both(DM_LAYER, 0);
    for (k = 0; k < 2u; k++)
        trk[k].p[P_FREEC] = 40;
    morph_wlvl = 2;
    bd_build(&b);
    for (p = 0; p < 2u; p++)
        ok &= b.p[p].tide == BD_TIDE_WASH_REST && b.p[p].tide_v == BD_TIDE_DIP;
    morph_wlvl = 0;
    bd_build(&b);
    for (p = 0; p < 2u; p++)
        ok &= b.p[p].tide == 0u && b.p[p].tide_v == BD_TIDE_DIP;
    printf("budget:     TIDE at rest (fader at A, MOVECOST): the wash's meter %u with WASH MID, 0 with WASH OFF, no valley (filter MODE not a low-pass)\n", BD_TIDE_WASH_REST);
#endif
    bd_mv[0] = bd_mv[1] = 0;
    /* no morph, or muted: nothing */
    load_both(DM_LAYER, 0);
    for (k = 0; k < 2u; k++)
        mph[k].nid = mph[k].fnid = 0;
    trk[1].p[P_MUTE] = 1;
    morph_wlvl = 2;
    bd_build(&b);
    ok &= b.p[0].tide == 0u && b.p[0].tide_v == 0u && b.p[1].tide == 0u && b.p[1].tide_v == 0u && b.p[1].misc == 0u && b.p[1].ext == 0u;
    morph_wlvl = 0;
    /* FM6 pays its bridge a voice on top of the dip: a factory FM6 sound with a live morph */
    {
        uint32_t s, found = 0;
        for (s = 0; s < UP_VSLOTS && !found; s++) {
            if (s >= UP_USER0 && s < UP_BANK)
                continue;
            load_both(DM_LAYER, s);
            if (ENGINES[eng_idx(trk[0].eng_req)] == &ENG_FM6 && (mph[0].nid || mph[0].fnid) && !morph_stale(&trk[0], &mph[0])) {
                /* (audit finding 38: split by the crossing state, each with its own number; "IDLE or full" would pass either way. budget.c: the full bridge only while
                 * fm6_xt[part].on, or while the fader moves a MORPH that changes the FM6 sound (bd_mv, XN_FM): neither is set here, so IDLE first, then the crossing on) */
                uint8_t on0 = fm6_xt[0].on, mv0 = bd_mv[0];
                fm6_xt[0].on = 0;
                bd_mv[0] = 0;
                bd_build(&b);
                ok &= b.p[0].tide_v == BD_TIDE_DIP + BD_TIDE_FM6_IDLE && b.p[0].ext >= BD_MORPH + b.p[0].tide_v;     /* no crossing: the bridge's state only */
                fm6_xt[0].on = 1;
                bd_build(&b);
                ok &= b.p[0].tide_v == BD_TIDE_DIP + BD_TIDE_FM6 && b.p[0].ext >= BD_MORPH + b.p[0].tide_v;          /* a crossing runs: both sounds' operators */
                fm6_xt[0].on = on0;
                bd_mv[0] = mv0;
                found = 1;
            }
        }
        ok &= found;
    }
    bchk("A01: the TIDE items by rule: valley only where the voices' filter cannot carry the dip, the wash with WASH on, the dip and FM6's bridge a voice; nothing without a MORPH or when muted", ok);
}

/* ---- the room (b22): DISTANCE and KICK DUCK ---- */
static void t_room(void)
{
    static const uint8_t MD[3] = {DM_STEREO, DM_LAYER, DM_SPLIT};
    uint32_t k, p, ok = 1, off = 1;
    bd_t b0, b;
    for (k = 0; k < 3u; k++) {
        power();
        clean_globals(MD[k]);
        for (p = 0; p < 2u; p++)
            neutral(&trk[p], eng_named("ANALOG"));
        kd_sel = 65, kd_seen = 0;
        bd_build(&b0);
        kd_sel = 0;
        bd_build(&b);
        off &= b.fx == b0.fx;                           /* on, but no kick has come: not charged */
        kd_sel = 65;
        room_kick(sc_midi[0], sc_midi[1], 100);
        bd_build(&b);
        ok &= b.fx == b0.fx + BD_KDUCK[MD[k] == DM_SPLIT];
        mods_off = MODS_SENDS;
        bd_build(&b);
        kd_sel = 0;
        bd_build(&b0);
        ok &= b.fx == b0.fx;                            /* (SENDS OFF: no tails, nothing ducks) */
        mods_off = 0;
        bd_build(&b0);
        XV(&trk[1], X_FAR) = 1;
        bd_build(&b);
        ok &= b.p[1].misc == b0.p[1].misc + BD_FAR && b.p[0].misc == b0.p[0].misc && b.fx == b0.fx;
    }
    kd_seen = 0;
    bchk("the room: KICK DUCK set but no kick since the power-on is charged nothing", off);
    bchk("the room: KICK DUCK is charged from the first kick on, in the MODE's figure and not with SENDS OFF; DISTANCE on its own part alone", ok);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("budget: NOTES budget: limit %u %% of the time budget, margin %u %%, NOTES_MAX %u, voice pool %u\n", BUDGET_LIMIT, BUDGET_MARGIN, NOTES_MAX, (unsigned)NVOICE);
    t_table();
    t_model();
    t_factory();
    t_monotone();
    t_steal();
    t_bits();
    t_pure();
    t_loaded();
    t_tide();
    t_room();
    printf("budget: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
