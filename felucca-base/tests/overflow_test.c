/* SPDX-License-Identifier: GPL-3.0-only */
/* Numbers too large for their 32 bits, on the firmware's sources (the DSP of hostsim.c and the UI of ui_test.c), against simulated NOR flash. Built with -fsanitize=undefined (host_tests.sh overflow), so an
 * overflow or a shift of a negative value anywhere below stops the run with its line; without the sanitizer the checks of 1 to 3 still tell a wrong value.
 *   build/host/overflow_test [SEED0 SEEDS STEPS]        (with arguments: only the random play)
 * 1. PART MIX  a part's block as loud as eight notes at velocity 127 with PATCH LEVEL and MIXER LEVEL 127 make it (and twice that): left and right are the block times the pan gains in every loop of the
 *              mix: the plain one, the moving PAN's, the ramp of LEVEL and PAN, SPREAD's and SPREAD's ramp.
 *              EQ: the same loud block through three EQ bands at +12 dB on top of each other (up to four times what the level's product takes): every loop keeps its sign and its size, also with
 *              the level on its way down.
 * 2. FILTER 2  the low-pass it starts from follows its first sample up to four voices' full scale and stays there above it.
 * 3. METER     LOW / MID / HIGH of the MIXER on a full-scale 100 Hz square: the split's two low-passes against the same filters in 64 bits.
 * 4. PLAY      random playing of the whole instrument from fixed seeds: keys, knobs, buttons, pages, MIDI, program changes, engines, modes, the clock, saving and loading. (The object-size check is off: it
 *              takes ui_scope.c's walk up the canvas for a store outside it.) */
#define UI_TEST_NO_MAIN 1
#define FELUCCA_FLASH 1
#define DUELL_VCAP 0                                       /* (as on the unit: the NOTES budget, not the bench builds' VOICE CAP) */
#define vcap_poll() ((void)0)
#include "ui_test.c"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if ((off & 0xFFu) + n > 256u)
        return -1;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int bad, ncheck;
static void ck(const char *what, int ok)
{
    ncheck++;
    printf("overflow: %-130s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

/* ------------------------------------------------------------ 1. the part mix --- */
static int32_t mb[CTL];
/* the block: large values of both signs, pk the largest after the level lvl (Q12) */
static void mix_in(int32_t lvl, double pk)
{
    static const double W[8] = {1, -1, .97, -.93, .6, -.5, .01, -.003};
    for (uint32_t i = 0; i < CTL; i++)
        mb[i] = (int32_t)(W[i & 7u] * pk * 4096.0 / lvl * (1.0 - i / 200.0));
}
/* the samples of the accumulators outside [the block x the smaller gain, x the larger one] / 4096, +- tol */
static uint32_t mix_out(const int32_t *x, const int32_t *y, double g0, double g1, double tol)
{
    uint32_t i, n = 0;
    for (i = 0; i < CTL; i++) {
        double a = x[i] * g0 / 4096.0, b = x[i] * g1 / 4096.0, lo = a < b ? a : b, hi = a < b ? b : a;
        n += y[i] < lo - tol || y[i] > hi + tol;
    }
    return n;
}
static void t_mix(void)
{
    static const double PK[3] = {150000, 620000, 1200000};
    static const char *const LN[5] = {"plain", "PAN moving", "LEVEL and PAN in a ramp", "SPREAD", "SPREAD in a ramp"};
    static blockstate_t bs;
    static mixpart_t m;
    track_t *t = &trk[0];
    uint32_t loop, k, i;
    int32_t x[CTL];
    char what[200];
    ui_power_on();
    memset(&bs, 0, sizeof bs);
    bs.snd_st = SND_ON;
    m.t = t, m.b = mb, m.acc = &pacc[0], m.scr = &pscr[0], m.bs = &bs, m.n = CTL, m.pp = 0, m.fxm = PFX_SKIP;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    for (loop = 0; loop < 5u; loop++) {
        uint32_t wrong = 0;
        for (k = 0; k < 3u; k++) {
            int32_t lvl, gl = 4096 - 20 * 64, gr = 4096;       /* PAN 20 to the right */
            t->p[P_TRIM] = t->p[P_LEVEL] = 127;
            t->p[P_SPRD] = 0;
            lvl = part_lvl(t);
            mix_in(lvl, PK[k]);
            for (i = 0; i < CTL; i++)
                x[i] = (mb[i] * LV4(lvl)) >> 10;
            m.pq = 20 * 256, m.pan_mv = 0;
            mx_ok[0] = 0, pan_gv[0] = 0, sp_ok[0] = 0, sp_go[0] = 0;
            if (loop < 3u) {
                if (loop) {                                     /* the block before stood at PAN 0 */
                    pan_gv[0] = 1, pan_g[0][0] = pan_g[0][1] = 4096;
                    m.pan_mv = loop == 1u;
                    mx_ok[0] = loop == 2u;
                    mx_lv[0] = lvl, mx_sd[0][0] = mx_sd[0][1] = mx_sd[0][2] = 0;
                }
                part_mix(&m);
                wrong += mix_out(x, m.acc->l, loop ? 4096 : gl, gl, 1.001) + mix_out(x, m.acc->r, gr, gr, 1.001);
            } else {                                            /* SPREAD 127 round the middle: left hears the one half, right the other; both the same signal here */
                uint32_t r;
                for (r = 0; r < (loop == 4u ? 2u : 1u); r++) {
                    t->p[P_SPRD] = (int16_t)(r ? 100 : 127);
                    for (i = 0; i < CTL; i++)
                        pscr[0].buf[i] = mb[i], pscr[0].sbuf[i] = mb[i];   /* (the left half alone: left - right is the sum) */
                    m.b = pscr[0].buf;
                    spread_run(&m, PFX_SKIP, 0);
                    spread_post(0, CTL, &bs);
                }
                m.b = mb;
                /* the left half at full level left, right (its gain 4096 - 64 x half SPREAD) */
                wrong += mix_out(x, m.acc->l, 4096, 4096, 4) + mix_out(x, m.acc->r, 0, loop == 4u ? 4096 - 64 * 50 : 4096 - 64 * 64 + 1, 4);
            }
        }
        snprintf(what, sizeof what, "part mix, %s: peaks of 150000, 620000 and 1200000: samples that are not the block times the pan gain: %u", LN[loop], wrong);
        ck(what, wrong == 0);
    }
}

/* a loud square through the EQ at its loudest, then through each loop: left holds the EQ's block times the level up to the largest 32-bit product (LV4_TOP), no sample has the other sign */
static void t_eqlevel(void)
{
    static const char *const LN[5] = {"plain", "PAN moving", "PATCH LEVEL coming down", "SPREAD", "SPREAD, PATCH LEVEL coming down"};
    static blockstate_t bs;
    static mixpart_t m;
    track_t *t = &trk[0];
    uint32_t loop, b, i;
    char what[200];
    for (loop = 0; loop < 5u; loop++) {
        uint32_t wrong = 0, over = 0, w = 0;
        int32_t top = 0;
        ui_power_on();
        memset(eqs, 0, sizeof eqs);
        memset(&bs, 0, sizeof bs);
        bs.snd_st = SND_ON;
        m.t = t, m.acc = &pacc[0], m.scr = &pscr[0], m.bs = &bs, m.n = CTL, m.pp = 0, m.fxm = PFX_SKIP, m.pq = 0;
        mx_ok[0] = 0, pan_gv[0] = 0, sp_ok[0] = 0, sp_go[0] = 0;
        t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
        t->p[P_TRIM] = 127, t->p[P_LEVEL] = 112;
        t->p[P_SPRD] = loop >= 3u ? 127 : 0;
        t->p[P_EQLG] = t->p[P_EQMG] = t->p[P_EQHG] = 12;
        t->p[P_EQLF] = 24, t->p[P_EQMF] = -6, t->p[P_EQMQ] = -12, t->p[P_EQHF] = -24;
        for (b = 0; b < 40u; b++) {
            int32_t l0 = part_lvl(t), l1;
            if (loop == 2u || loop == 4u)
                t->p[P_TRIM] = b & 1u ? 60 : 127;
            l1 = part_lvl(t);
            for (i = 0; i < CTL; i++, w++)
                pscr[0].buf[i] = w / 40u & 1u ? 250000 : -250000, pscr[0].sbuf[i] = pscr[0].buf[i];
            m.b = pscr[0].buf;
            if (loop < 3u) {
                track_eq(t, m.b, CTL, 0u);
                m.pan_mv = loop == 1u;
                if (loop == 1u)                                 /* the block before stood a little to the left */
                    pan_gv[0] = 1, pan_g[0][0] = 4096, pan_g[0][1] = 4090;
                mx_ok[0] = loop == 2u && b;
                part_mix(&m);
            } else {                                            /* (all of it is the left half, so the side is the block again; its own stages run the EQ) */
                spread_run(&m, PFX_RUN, 0);
                spread_post(0, CTL, &bs);
            }
            memcpy(mb, m.b, sizeof mb);
            for (i = 0; i < CTL; i++) {
                double lo = mb[i] * (double)(l0 < l1 ? l0 : l1) / 4096.0, hi = mb[i] * (double)(l0 < l1 ? l1 : l0) / 4096.0, x = m.acc->l[i];
                int32_t a = abs(m.acc->l[i]) > abs(m.acc->r[i]) ? abs(m.acc->l[i]) : abs(m.acc->r[i]);
                if (mb[i] < 0) { double q = lo; lo = hi, hi = q; }
                lo = lo < -(double)LV4_TOP ? -(double)LV4_TOP : lo > LV4_TOP ? LV4_TOP : lo, hi = hi > LV4_TOP ? LV4_TOP : hi < -(double)LV4_TOP ? -(double)LV4_TOP : hi;
                wrong += x < lo - 1500 || x > hi + 1500;         /* (1500: the level's rounding to a quarter, 0.07 %; SPREAD: sum and side are the same block, so left holds all of it) */
                over += a > LV4_TOP + 1;
                top = a > top ? a : top;
            }
        }
        snprintf(what, sizeof what, "EQ at +12 dB three times under a loud chord, %s: %u samples with a wrong value, %u past the limit; peak %d (1000000 .. %d)", LN[loop], wrong, over, top, LV4_TOP);
        ck(what, !wrong && !over && top > 1000000);
    }
    memset(eqs, 0, sizeof eqs);                              /* (nothing of it rings on into the checks after) */
    {                                                        /* the other part's DUCK follows such a block: its key goes up at every level */
        uint32_t tr, lv, wrong = 0;
        ui_power_on();
        trk[1].p[P_DKSRC] = 1;
        for (tr = 100; tr < 128u; tr++)
            for (lv = 100; lv < 128u; lv++) {
                t->p[P_TRIM] = (int16_t)tr, t->p[P_LEVEL] = (int16_t)lv;
                for (i = 0; i < CTL; i++)
                    mb[i] = i & 1u ? 2000000 : -2000000;
                duck_st[0].key = 0;
                duck_part(t, mb, CTL, &bs);
                wrong += duck_st[0].key <= 0;
            }
        memset(&duck_st, 0, sizeof duck_st);
        snprintf(what, sizeof what, "the DUCK's key from a block of 2000000 out of the EQ, PATCH LEVEL and LEVEL 100 .. 127: %u of 784 do not rise", wrong);
        ck(what, wrong == 0);
    }
}

/* ------------------------------------------------------------ 2. filter 2's start --- */
static void t_f2start(void)
{
    static f2s_t s;
    static f2k_t k;
    track_t *t = &trk[0];
    uint32_t wrong = 0;
    int32_t x, first = 0;
    char what[200];
    ui_power_on();
    for (x = -262144; x <= 262144; x += 97) {
        int32_t want = soft_knee((int32_t)(((int64_t)x * 22369) >> 15), 16000) >> 1;
        f2_start(t, &t->v[0], &s, &k, TT_LP, x, 40);
        if (k.s[1] != want && !wrong++)
            first = x;
    }
    snprintf(what, sizeof what, "filter 2 starts at its first sample, -262144 .. 262144 in steps of 97: %u wrong starts (the first at %d)", wrong, first);
    ck(what, wrong == 0);
}

/* ------------------------------------------------------------ 3. the meter's split --- */
static void t_meter(void)
{
    int64_t z1 = 0, z2 = 0;
    uint32_t b, i, w = 0;
    int32_t worst = 0;
    char what[200];
    ui_power_on();
    memset(&lmh, 0, sizeof lmh);
    memset(wv_m, 0, sizeof wv_m);
    wv_cnt[0] = wv_cnt[1] = wv_gap[0] = wv_gap[1] = 0;
    lmh.on = 1;
    for (b = 0; b < 200u; b++) {                              /* 110 entries a frame, 22.05 kHz */
        for (i = 0; i < 110u; i++, w++) {
            int32_t x;
            wv_m[0][w & (WVR_N - 1u)] = (w / 110u) & 1u ? 127 : -127;
            x = wl_dec(wv_m[0][w & (WVR_N - 1u)]) * 16;
            z1 += ((x - z1) * LMH_A1) >> 15;
            z2 += ((x - z2) * LMH_A2) >> 15;
        }
        wv_cnt[0] = w;
        fm1_ms += 5;
        wv_want = wv_blk + 256u;
        lmh_step();
        worst = abs((int32_t)(lmh.z1[0] - z1)) > worst ? abs((int32_t)(lmh.z1[0] - z1)) : worst;
        worst = abs((int32_t)(lmh.z2[0] - z2)) > worst ? abs((int32_t)(lmh.z2[0] - z2)) : worst;
    }
    snprintf(what, sizeof what, "the LOW / MID / HIGH split of a full-scale 100 Hz square: its low-passes are off by %d of 64512 at the most (limit 8)", worst);
    ck(what, worst <= 8);
}

/* ------------------------------------------------------------ 4. random play --- */
static uint32_t rs;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs % n; }
static struct { uint32_t blocks, loud, eng[NENGINES], pages[NPAGES]; } *seen;   /* (shared by the processes: that the play plays) */
static void mixn(uint32_t n)
{
    static int32_t o[2u * CTL];
    while (n--) {
        mix_block(o, CTL);
        __sync_fetch_and_add(&seen->blocks, 1u);
        if (abs(o[0]) > 3000)
            __sync_fetch_and_add(&seen->loud, 1u);
    }
    seen->eng[trk[0].engine] = seen->eng[trk[1].engine] = 1;
    seen->pages[ui.page] = 1;
}
static void pass(void)                                       /* a main-loop pass as main.c's */
{
    frame();
    budget_poll();
    settings_poll();
    autosave_poll();
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2) { midi_enqueue((st >= 0xF8u ? 0xFu : st >> 4) | st << 8 | d1 << 16 | d2 << 24, 1); }
static void step(void)
{
    static const uint8_t CC[] = {0, 1, 7, 10, 11, 64, 71, 74, 91, 93, 120, 121, 123}, RT[] = {0xF8, 0xF8, 0xFA, 0xFB, 0xFC};
    uint32_t r = rnd(100), i, n;
    if (r < 18)
        press(rnd(NB));
    else if (r < 21) {
        n = rnd(NB);
        btn_down(n);
        for (i = 20 + rnd(60); i; i--) {
            pass();
            if (i % 8u == 0u)
                mixn(4);
        }
        btn_up(n);
        pass();
    } else if (r < 25)
        btn_down(rnd(NB)), pass();
    else if (r < 30)
        btn_up(rnd(NB)), pass();
    else if (r < 48)
        turn(rnd(NE), (int)(rnd(8) ? 1 + rnd(3) : 8 + rnd(120)) * (rnd(2) ? 1 : -1));
    else if (r < 62) {
        n = 1u << rnd(27);
        if (r < 55)
            fm1_in.notes |= n;
        else
            fm1_in.notes &= ~n;
        mixn(1);
        pass();
    } else if (r < 76) {
        uint32_t k = rnd(20), ch = rnd(5) ? rnd(3) : rnd(16);
        if (k < 9)
            midi((k < 6 ? 0x90u : 0x80u) | ch, rnd(128), rnd(4) ? rnd(128) : 127);
        else if (k < 14)
            midi(0xB0u | ch, rnd(2) ? CC[rnd(sizeof CC)] : rnd(120), rnd(3) ? rnd(128) : rnd(2) * 127);
        else if (k < 16)
            midi(0xC0u | ch, rnd(128), 0);
        else if (k < 18)
            midi(0xE0u | ch, rnd(128), rnd(128));
        else
            midi(RT[rnd(sizeof RT)], 0, 0);
        mixn(1);
    } else if (r < 82)
        mixn(1 + rnd(24));
    else if (r < 88)
        for (i = 1 + rnd(12); i; i--)
            pass(), mixn(rnd(12));
    else if (r < 90)
        pc_recall(rnd(2), rnd(128), 0), pass();
    else if (r < 91)
        pc_recall(PCQ_MULTI, rnd(24), 0), pass();
    else if (r < 95) {
        n = rnd(NPAGES);
        if (page_visible(n)) {
            ui.confirm = 0;
            ui.page = (uint8_t)n;
            page_entered();
        }
        pass();
    } else if (r < 97)
        song.sel = (uint8_t)rnd(2), select_engine(rnd(NENGINES)), pass();
    else if (r < 98)
        for (i = rnd(60); i; i--) {
            midi(0xF8, 0, 0);
            mixn(1 + rnd(20));
        }
    else if (r < 99)
        duell_mode_req = (uint8_t)rnd(3), mixn(2), pass();
    else if (rnd(2))
        song.sel = (uint8_t)rnd(2), up_store(rnd(8), "TEST"), up_load(rnd(8)), pass();
    else
        transport_req = 4, mixn(40), pass();
}
static void t_play(uint32_t s0, uint32_t seeds, uint32_t steps)
{
    enum { NP = 4 };
    uint32_t p, s, k, died = 0, ne = 0, np = 0;
    pid_t pid[NP];
    char what[200];
    seen = mmap(0, sizeof *seen, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    fflush(stdout);
    for (p = 0; p < NP; p++)                                 /* four processes side by side, each seed from power-on on empty flash */
        if ((pid[p] = fork()) == 0) {
            for (s = s0 + p; s < s0 + seeds; s += NP) {
                int st = 0;
                pid_t q = fork();
                if (q == 0) {
                    rs = s * 2654435761u + 12345u;
                    memset(nor, 0xFF, sizeof nor);
                    ui_power_on();
                    flash_ok = 1;
                    persist_boot();
                    autosave_boot(1);
                    song.master_q12 = 4096;                  /* (the MASTER pot) */
                    alarm(60);
                    for (k = 0; k < steps; k++)
                        step();
                    _exit(0);
                }
                waitpid(q, &st, 0);
                if (st) {
                    printf("overflow: random play, seed %u ended with status %d: the line above names the place  FAIL\n", s, WIFEXITED(st) ? WEXITSTATUS(st) : -WTERMSIG(st));
                    fflush(stdout);
                    _exit(1);
                }
            }
            _exit(0);
        }
    for (p = 0; p < NP; p++) {
        int st = 0;
        waitpid(pid[p], &st, 0);
        died += st != 0;
    }
    snprintf(what, sizeof what, "random play: seeds %u .. %u, %u steps each, run to the end", s0, s0 + seeds - 1u, steps);
    ck(what, !died);
    for (k = 0; k < NENGINES; k++)
        ne += seen->eng[k];
    for (k = 0; k < NPAGES; k++)
        np += seen->pages[k];
    printf("overflow: random play: %u blocks, %u of them loud, %u engines, %u of %u pages\n", seen->blocks, seen->loud, ne, np, (unsigned)NPAGES);
    if (seeds * steps >= 20000u)
        ck("random play: it sounds and gets round (a tenth of the blocks loud, 8 engines, 3 pages in 4)", seen->loud * 10u >= seen->blocks && ne >= 8u && np * 4u >= NPAGES * 3u);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        t_mix();
        t_eqlevel();
        t_f2start();
        t_meter();
    }
    t_play(argc > 1 ? (uint32_t)atoi(argv[1]) : 1u, argc > 2 ? (uint32_t)atoi(argv[2]) : 48u, argc > 3 ? (uint32_t)atoi(argv[3]) : 1200u);
    printf("overflow: %d checks, %d failed\n", ncheck, bad);
    return bad != 0;
}
