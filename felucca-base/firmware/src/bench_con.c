/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* DUELL BENCH, stage 1 of the bench suite: the console words (bench ...) and the timeline player that plays a test. Included by bench.c. */
/* ================================================================== bench suite stage 1: the console words and the timeline player ===
 * The Mac's runner (tools/bench_run.py) drives the unit over the USB serial console, which bench builds present whatever MENU > USB SERIAL says
 * (menu_items.c usb_serial_apply). One console word, `bench ...` (console.c: three lines; the lines stay under the console's 64 characters). A
 * reply is one line, "OK ..." or "ERR ...". The words:
 *   bench info                    the INFO line (version, tag, RAM code check, restarts) and a STATE line
 *   bench reset                   begins a bench session (the owner's session is kept, to be put back) or restarts it: STOP ALL, every part and every
 *                                 global value from INIT (the bench's IDLE ST row), the timeline emptied; no run, the NOTES budget as the owner plays it
 *   bench end                     the session over: the owner's session put back, the keys sound again (also 3 minutes after the last word)
 *   bench load multi N            multi M01..M27 (MU_SHOWN; as MULTI LOAD / MIDI program change: ui.c pc_recall); the reply has its name
 *   bench load patch PART NN      patch slot #NN (1..192, UP_SLOTS) to part 1 or 2 (the sound only); the reply has its name
 *   bench mode DUEL|STEREO|LAYER
 *   bench set PART NAME VALUE     a part's value (PART 1 or 2; NAME is the label the unit shows, SRC8 DST8 AMT8 RATE2 WAVE2 CUT ..., or its id number;
 *   bench set g NAME VALUE        VALUE a number or an enum's name: LFO2, S&H, CUT ..) / a global value (BPM ..): clamped to the range, as the editor's
 *   bench scene NAME              a row of the bench's list as its setting (BENCH_SCN: "HVY DUEL 8+8"), the NOTES budget held open
 *   bench budget OPEN|ON
 *   bench ev T on CH NOTE VEL     the timeline: T is ms from the test's start; CH 1..16. Events must come in time order (ERR order otherwise).
 *            T off CH NOTE        The player puts each into the MIDI-in ring at the START OF THE HALF (128 frames) it falls in, so it plays at the
 *            T at CH VAL          same sample in every run: bench_half below, called from audio.c (bench builds only). Replies "OK n" (n: places free)
 *            T cc CH CC VAL       or "ERR full": the runner streams the events ahead of the clock. `flash`: a settings save with unchanged values
 *            T ramp CH CC|AT A B MS   (main loop, so within a frame of T). A ramp moves a controller (or the channel aftertouch) from A to B over MS
 *            T flash              ms, one value a half (at most 8 at once). MORPH is CC70 on the part's channel (it is worked off in the main
 *            clear                loop: not sample exact)
 *   bench measure T0 T1           the CPU window of the next run, ms from its start (default: the whole run)
 *   bench run NAME MS             starts a test of MS ms (the timeline's time 0 is the next half); at its end one BTH (header) and one BT line (the
 *                                 result: CSV, fields below); `bench stop` ends it early (STOPPED)
 *   bench save-test               the same settings save at once
 * The per-test reset (bench_reset_phases below) happens at the first half of a run, in the audio interrupt. */

#ifdef BENCH_HOST
static uint8_t bench_noreset;
#endif
#define TL_N 256u
#define TL_RAMPS 8u
enum { TK_NONE, TK_ON, TK_OFF, TK_AT, TK_CC, TK_RAMP, TK_FLASH };
enum { TS_IDLE, TS_ARMED, TS_RUN, TS_DONE, TS_STOP };
typedef struct {
    uint32_t h;                 /* the half (since the run's start) it is due at */
    uint16_t len;               /* RAMP: halves */
    uint8_t kind, ch, a, b, c, d;   /* ON/OFF: ch note vel; AT: ch val; CC: ch cc val; RAMP: ch cc(0x80 AT) from to */
} tl_ev_t;
typedef struct { uint32_t h0; uint16_t len; uint8_t ch, cc, from, to, last, on; } tl_ramp_t;
static struct {
    tl_ev_t ev[TL_N];
    volatile uint32_t w, r;     /* the ring: the main loop writes w, the audio interrupt r */
    tl_ramp_t rp[TL_RAMPS];
    uint32_t last_h;            /* the last event queued (they must come in order) */
    volatile uint8_t state;     /* TS_* */
    uint8_t sess, win, flash_req, reported, flashes, rsv;
    uint16_t lost;              /* events the MIDI-in ring or the ramp table refused */
    uint32_t h, dur, m0, m1;    /* the half now, the run's length, the CPU window (halves) */
    uint32_t n0, s0, c0, d0;    /* the meter's counters at the window's start: cpu_n, cpu_sum, cpu_miss, shed_count */
    uint32_t n1, s1, c1, d1, pk1, vsum, vn, lfn;   /* .. at its end; the peak; voices summed, halves, halves with LIGHT FX */
    uint32_t last_cmd;          /* fm1_ms of the last bench word */
    uint32_t ms0, ms1;          /* `bench measure`, ms (0, 0xFFFFFFFF: the whole run) */
    char name[20];
    bench_tcv_t tc0;            /* core 1's counters at the run's start (the result carries the differences) */
} btl BENCH_BSS;

static BENCH_FN uint32_t bench_ms_to_h(uint32_t ms) { return (ms * 441u * 2u + 1280u) / 2560u; }   /* 44,100 / 128 halves a second, rounded */

/* ---- the per-test reset: every random generator, LFO or modulation phase that runs without notes, back to its start value. Called from
 * bench_half at the first half of a run (the audio interrupt: nothing renders meanwhile). */
/* (a macro, not a function taking the buses' addresses: fx / hl are never passed around in the normal code, and an address given to a function of its own would let the
 * compiler assume less in the hot bus code, which then grows (the hot RAM block is full to its last 228 bytes)) */
#define BENCH_RESET_BUS(f, h)                                                                                  \
    do {                                                                                                       \
        uint32_t k_;                                                                                           \
        (f).dly_w = (f).cho_w = (f).cho_ph = 0;                                                                \
        (f).dm_pl = (f).dm_pr = 0, (f).dm_xl = (f).dm_xr = (f).dm_dev = 0;                                     \
        (f).pl_ph1 = (f).pl_ph2 = 0;                                                                           \
        (f).sh_ph = (f).sp_ph = 0;                                                                             \
        (h).ph = 0;                                                                                            \
        for (k_ = 0; k_ < 4u; k_++) /* the write points of the reverb lines (the lines are cleared by STOP ALL's flush: all 0) */ \
            (f).comb_i[k_] = 0;                                                                                \
        (f).ap_i[0] = (f).ap_i[1] = 0;                                                                         \
        for (k_ = 0; k_ < 10u; k_++)                                                                           \
            (f).pl_w[k_] = 0;                                                                                  \
        (f).sh_w = (f).sh_pu = (f).sh_pd = (f).sh_l1 = (f).sh_l2 = 0;                                          \
        (f).rs_w = (f).sp_w = 0;                                                                               \
        for (k_ = 0; k_ < HL_NL; k_++)                                                                         \
            (h).i[k_] = 0;                                                                                     \
        (h).d[0] = (h).d[1] = 0;                                                                               \
    } while (0)
static BENCH_FN void bench_reset_phases(void)
{
    uint32_t p, i;
    dly_lfo_s = 0;                                     /* fx.c: the delay colour's LFO (CLFO) phase */
    rng_state = 0x1234567u;                            /* libc.c: the shared generator (events, the arp, note-on seeds, part 1's voice stage) */
    mod_seed = 0x2545F491u;                            /* mod.c: RAND of a note-on */
    bench_mono_seed = 0x1234567u;                      /* voice.c mono_play: the random start phases of a UNISON note */
    fm6_oks_seed = 0x2545F491u;                        /* fm6_core.c fm6_note_init: the free-running start phases of an OKS OFF patch */
    for (p = 0; p < NLIVE; p++) {
        track_t *t = &trk[p];
        memset(&t->lfo1, 0, sizeof t->lfo1);           /* LFO 1 and LFO 2: phase, value, fade, S&H, previous */
        memset(&t->lfo2, 0, sizeof t->lfo2);
        lchaos_reset(t);                               /* (CHAOS / CHAOS STEP: the attractor from the part's own point, voice.c) */
        t->rngs = 0;                                   /* the part's own voice-stage generator */
        t->rr = 0;                                     /* POLY ROTATE */
        t->sp_alt = 0;                                 /* SPREAD: the side of the next voice */
        t->m_rnd = 0;
        t->m_env = t->m_env2 = 0;
        t->mw = t->at = t->ex_off = 0;                 /* the controllers of the test before: CC1, channel aftertouch, CC11 (mod.c) */
        t->m_vel = t->m_key = 0;
        memset(&ins[p], 0, sizeof ins[p]);             /* the INSERT (phaser, flanger, chorus, tape, vinyl): a silent part keeps its line, phases and noise */
        t->ins_run = 0;
        t->dist_hp = DIST_OFF;                         /* SAT: its filters start from the first sample again */
        t->dist_lp1 = t->dist_lp2 = 0;
        for (i = 0; i < NVOICE; i++)                   /* the voices that are not sounding: their leftovers (an oscillator keeps its phase from the note before) */
            if (!t->v[i].active)
                memset(&t->v[i], 0, sizeof t->v[i]);
    }
    memset(f2s, 0, sizeof f2s);                        /* chain_f2.c: filter 2's state, the cutoff drift and its generator `nst` per voice: seeded once (`if (!s->nst)`) and kept from note to note, so a test started on a
                                                         * voice that had played another patch drifted differently (benchsim: 11 'does not repeat after reset'; WAVE_J item 2 guessed filter 1; it is the chain's filter 2) */
    memset(cy_lin, 0, sizeof cy_lin);                  /* cycle.c: the CYCLE envelope's progress, value and stage per voice: a new note starts the rise from where the generator stands, so a test after another patch's started elsewhere */
    memset(cy_y, 0, sizeof cy_y);
    memset(cy_st, 0, sizeof cy_st);
    memset(cy_memo, 0, sizeof cy_memo);
    memset(mx_sl, 0, sizeof mx_sl);                    /* mod.c (T0229): the matrix's source slew (the values of the block before, their sources, which slots hold one) */
    memset(mod_mixmv, 0, sizeof mod_mixmv);            /* .. and the mix ramp's state (fx.c): which parts' matrix moved PAN / LEVEL / a send, the values the last block ended at */
    memset(mx_was, 0, sizeof mx_was);
    memset(mx_ok, 0, sizeof mx_ok);
    memset(mx_lv, 0, sizeof mx_lv);
    memset(sp_cur, 0, sizeof sp_cur);
    memset(sp_prv, 0, sizeof sp_prv);
    memset(sp_go, 0, sizeof sp_go);
    memset(sp_ok, 0, sizeof sp_ok);
    memset(mx_sd, 0, sizeof mx_sd);
    memset(dist_x, 0, sizeof dist_x);                  /* SAT's follower (T0229: it follows the matrix-modulated SAT too, so it carries the test before's value) */
    memset(dist_live, 0, sizeof dist_live);
    for (p = 0; p < NLIVE; p++) {                      /* WHEEL: the rotary's phases, speeds and share (the rotor turns without a note), the voices' leftovers */
        drw_t[p].rph[0] = drw_t[p].rph[1] = 0;
        drw_t[p].rsp[0] = drw_t[p].rsp[1] = 0;
        drw_t[p].rwet = 0;
        for (i = 0; i < NVOICE; i++)
            if (!trk[p].v[i].active)
                memset(&drw_v[p][i], 0, sizeof drw_v[p][i]);
    }
    for (p = 0; p < NLIVE; p++) {                      /* FM6's LFO (running without a note) */
        fm6_lfo[p].phase = fm6_lfo[p].dstate = 0;
        fm6_lfo[p].rnd = 0;
    }
    BENCH_RESET_BUS(fx, hl);                           /* the effect buses: the chorus, the delay's modulation, the reverbs' drifts and write points */
    BENCH_RESET_BUS(fx_b, hl_b);
    fx.lo_lp = fx.lo_k = fx.lo_g = fx_b.lo_lp = fx_b.lo_k = fx_b.lo_g = 0;   /* the reverb's LOW CUT from rest (as snd_lines_clear): in the joined line M07 (LOW CUT 79) leaves its low-pass set and
                                                       * M08 after it would not repeat (benchsim) */
    dlyev_clear();                                     /* the delay's RANDOM / OCT UP voices and generator */
    for (p = 0; p < NLIVE; p++)
        memset(&eqs[p], 0, sizeof eqs[p]);             /* the EQ whole, not only its states: a band left 'running' made the next test's first design glide from the test before's coefficients (R15, benchsim) */
    lim_env = lim_env_r = LIM_T;                       /* the master: limiters, SPACE's width, BASS MONO, the compressor, WIDTH, the DC blockers, PERFORM's lines */
    sw_a = 4096, sw_b = 0, sw_em = sw_es = 0, sw_g = 4096;
    memset(&bm, 0, sizeof bm);
    memset(&cmp, 0, sizeof cmp);
    memset(&wdn, 0, sizeof wdn);
    dc_l = dc_r = dce_l = dce_r = 0;
    for (i = 0; i < 16u; i++) {                        /* MIDI: each channel's bend, wheel, pedal and RPN selection (what CC121 does), the MORPH triggers armed again */
        midi_channel_t *c = midi_channel(i);
        c->bend = 0, c->wheel = 0, c->pedal = 0;
        c->rpn_msb = c->rpn_lsb = 127;
        midi_morph_fired[i] = 0;
        midi_expression_channel(i);
    }
    memset(duck_st, 0, sizeof duck_st);                /* DUCK (PUMP): the beat counter, the envelope, the key followers */
    perf_lines_clear();
    vage = 0;                                          /* voice.c: the voices' age clock (the oldest-first steals compare ages) */
}

/* ---- the audio interrupt's half (audio.c, before the half's clock starts) ---- */
static BENCH_FN void bench_emit(uint32_t kind, uint32_t ch, uint32_t a, uint32_t b)
{
    uint32_t pkt;
    ch &= 15u;
    if (kind == TK_ON)
        pkt = 0x09u | (0x90u | ch) << 8 | (a & 127u) << 16 | (b & 127u) << 24;
    else if (kind == TK_OFF)
        pkt = 0x08u | (0x80u | ch) << 8 | (a & 127u) << 16;
    else if (kind == TK_AT)
        pkt = 0x0Du | (0xD0u | ch) << 8 | (a & 127u) << 16;
    else
        pkt = 0x0Bu | (0xB0u | ch) << 8 | (a & 127u) << 16 | (b & 127u) << 24;
    if (!midi_enqueue(pkt, 1u) && btl.lost < 65535u)
        btl.lost++;
}
static BENCH_FN void bench_half(void)
{
    uint32_t h, i;
    if (btl.state == TS_ARMED) {
#ifdef BENCH_HOST
        if (!bench_noreset)                            /* (host test: the reset switched off, to see that the repeat check can fail) */
#endif
            bench_reset_phases();
        btl.h = 0;
        btl.state = TS_RUN;
    } else
        btl.h++;
    h = btl.h;
    if (btl.win && cpu_el_last > btl.pk1)              /* (K2: the window's longest elapsed half is kept here from the last half's own time: the peaks belong to the snapshot's owner, which clears them; read inside the interrupt, so no window of its own) */
        btl.pk1 = cpu_el_last;
    if (h == btl.m0) {                                  /* the CPU window opens: the meter's counters as they are at the start of this half */
        btl.n0 = cpu_n, btl.s0 = cpu_sum, btl.c0 = cpu_miss, btl.d0 = shed_count;
        btl.pk1 = 0;
        btl.vsum = btl.vn = btl.lfn = 0;
        btl.win = 1;
    }
    fm1_irq_off();                                     /* the MIDI-in ring has other writers */
    while (btl.r != btl.w && btl.ev[btl.r % TL_N].h <= h) {
        const tl_ev_t *e = &btl.ev[btl.r % TL_N];
        if (e->kind == TK_RAMP) {
            for (i = 0; i < TL_RAMPS && btl.rp[i].on; i++)
                ;
            if (i == TL_RAMPS) {
                btl.lost++;
            } else {
                tl_ramp_t *q = &btl.rp[i];
                q->h0 = e->h, q->len = e->len ? e->len : 1u, q->ch = e->ch, q->cc = e->a, q->from = e->b, q->to = e->c, q->on = 1;
                q->last = 255;
            }
        } else if (e->kind == TK_FLASH)
            btl.flash_req = 1;
        else
            bench_emit(e->kind, e->ch, e->a, e->b);
        RING_PUBLISH();
        btl.r++;
    }
    for (i = 0; i < TL_RAMPS; i++) {                   /* the ramps: one value a half, when it changed */
        tl_ramp_t *q = &btl.rp[i];
        uint32_t k;
        int32_t v;
        if (!q->on)
            continue;
        k = h - q->h0;
        v = k >= q->len ? (int32_t)q->to : (int32_t)q->from + ((int32_t)q->to - (int32_t)q->from) * (int32_t)k / (int32_t)q->len;
        if ((uint8_t)v != q->last) {
            q->last = (uint8_t)v;
            if (q->cc & 0x80u)
                bench_emit(TK_AT, q->ch, (uint32_t)v, 0);
            else
                bench_emit(TK_CC, q->ch, q->cc, (uint32_t)v);
        }
        if (k >= q->len)
            q->on = 0;
    }
    fm1_irq_on();
    if (btl.win) {
        btl.vsum += bench_voices();
        btl.vn++;
        btl.lfn += ovl_lite != 0u;
    }
    if (btl.win && (h >= btl.m1 || h >= btl.dur)) {      /* the window closes: the counters as they are at the start of this half */
        btl.n1 = cpu_n, btl.s1 = cpu_sum, btl.c1 = cpu_miss, btl.d1 = shed_count;
        btl.win = 0;
    }
    if (h >= btl.dur) {
        btl.state = TS_DONE;
        bench_tl_on = 0;
    }
}

/* ---- the result line (main loop) ---- */
static BENCH_FN uint32_t bench_uac(uint32_t k)         /* the USB audio counters (FELUCCA_UAC builds): 0 hz, 1 underruns, 2 overruns, 3 missed, 4 stalls */
{
#if defined(FELUCCA_UAC) && FELUCCA_UAC && !defined(BENCH_HOST)
    return k == 0u ? (uac.r48 ? 48000u : 44100u) : k == 1u ? uac.underruns : k == 2u ? uac.overruns : k == 3u ? uac.missed : uac.stalls;
#else
    return k == 0u ? 44100u : 0u;
#endif
}
static BENCH_FN void bench_result(void)
{
    char b[1024], *d;
    bench_tcv_t tv;
    bench_tmv_t tm;
    uint32_t n = btl.n1 - btl.n0, sum = btl.s1 - btl.s0, rp = bench_rp_now(), p;
    uint32_t avg = n ? (uint32_t)bench_clamp((int32_t)((uint64_t)sum * 1000u / ((uint64_t)n * CPU_BUDGET_US)), 0, 9999) : 0u;
    uint32_t pk = (uint32_t)bench_clamp((int32_t)((uint64_t)btl.pk1 * 1000u / CPU_BUDGET_US), 0, 9999);
    d = bench_put(b, "BTH,name,status,avg,peak,miss,shed,lfx,vox,halves,notes1,notes2,why1,why2,budget,ramcode,boots,lost,flashes,uac_hz,uac_under,uac_over,uac_missed,uac_stalls,erase_max_us,c1,c1pk,c1late,c1over,c1units,c1holds,tc,tcwhy,tcblocks,tcintime,tclate,tcvlate,tcsilent,tcwait,tcown,tcrefused,tcnoans,tcpauses,tcresumes,tctrims,tcparks,tcvlok,tcpfault,tcprun,tcpwin,tcplate,c1stack,tmjobs,tmposted,tmowndown,tmownpark,tmownpause,tmowndl,tmbadclk,tmsdmax,tmsdmean,tmrtmax,tmrtmean,tmmgmin,tmmgmean,tmvn,tmvrtmax,tmvrtmean,tmvsdmax,tmvblk0,tmvblk1,tmvblk2,tmvblk3,hsd0,hsd1,hsd2,hsd3,hsd4,hsd5,hsd6,hsd7,hrt0,hrt1,hrt2,hrt3,hrt4,hrt5,hrt6,hrt7,hmg0,hmg1,hmg2,hmg3,hmg4,hmg5,hmg6,hmg7,tmstmax,tmst0,tmst1,tmst2,tmst3,tmdl0,tmdl1,tmdl2,tmdl3,tmslack,tmcalm,tmlrun,tmvrun,tmownfl,tmvwink,tmvwinms,tmfloor\r\n");
    (void)d;
    BENCH_OUT(b);
    d = bench_put(b, "BT,");
    d = bench_put(d, btl.name);
    d = bench_put(d, btl.state == TS_STOP ? ",STOPPED," : ",DONE,");
    d = bench_x10(d, (int32_t)avg);
    d = bench_put(d, ",");
    d = bench_x10(d, (int32_t)pk);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)bench_clamp((int32_t)(btl.c1 - btl.c0), 0, 65535));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)bench_clamp((int32_t)(btl.d1 - btl.d0), 0, 65535));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)(btl.vn ? btl.lfn * 100u / btl.vn : 0u));
    d = bench_put(d, ",");
    d = bench_x10(d, (int32_t)(btl.vn ? btl.vsum * 10u / btl.vn : 0u));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)n);
    for (p = 0; p < 2u; p++) {                         /* the NOTES budget's numbers of the parts as they stand at the end, and what limits them */
        d = bench_put(d, ",");
        d = bench_num(d, part_notes_shown((int)p));
    }
    for (p = 0; p < 2u; p++) {
        d = bench_put(d, ",");
        d = bench_put(d, BENCH_NR[part_notes_reason((int)p) % NR_N]);
    }
    d = bench_put(d, bench_bopen ? ",OPEN," : ",ON,");
    d = bench_put(d, bench_rp_word(rp));
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)BENCH_BOOTS);
    d = bench_put(d, ",");
    d = bench_num(d, btl.lost);
    d = bench_put(d, ",");
    d = bench_num(d, btl.flashes);
    for (p = 0; p < 5u; p++) {
        d = bench_put(d, ",");
        d = bench_num(d, (int32_t)bench_uac(p));
    }
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)felucca_dbg.erase_max_us);
    memset(&tv, 0, sizeof tv);
    memset(&tm, 0, sizeof tm);
#if BENCH_TM
    bench_tm_get(&tm);
#endif
#if BENCH_TC
    bench_tc_get(&tv);
    for (p = 0; p < BTC_N; p++)                        /* the counters of this test: now less the start's */
        tv.c[p] -= btl.tc0.c[p];
    /* core 1: c1 = its busy share (the run times of its jobs over the test, x10 %), c1pk = its busiest half; c1units stays empty; c1late = late blocks, c1over = very late blocks, c1holds = flash parks */
    d = bench_put(d, ",");
    if (BENCH_TM)
        d = bench_x10(d, (int32_t)tm.c1x10);
    d = bench_put(d, ",");
    if (BENCH_TM)
        d = bench_x10(d, (int32_t)tm.c1pkx10);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)tv.c[BTC_LATE]);
    d = bench_put(d, ",");
    d = bench_num(d, (int32_t)tv.c[BTC_VLATE]);
    d = bench_put(d, ",,");
    d = bench_num(d, (int32_t)tv.c[BTC_PARKS]);
#else
    d = bench_put(d, ",,,,,,");                        /* (no core 1 in this build) */
#endif
    d = bench_put(d, ",");
    d = bench_tc_mode(d, &tv);
    d = bench_put(d, ",");
    d = bench_tc_why(d, &tv);
    for (p = 0; p < BTC_N; p++) {
        d = bench_put(d, ",");
        if (BENCH_TC)
            d = bench_num(d, (int32_t)tv.c[p]);
    }
    d = bench_put(d, ",");
    if (BENCH_TC)
        d = bench_num(d, (int32_t)tv.stack);
    {   /* BENCHT2: core 1's timing (fields after c1stack; all empty in a build without it) */
        int32_t f[17];
        uint32_t q;
        f[0] = (int32_t)tm.n, f[1] = (int32_t)tm.posted, f[2] = (int32_t)tm.own[0], f[3] = (int32_t)tm.own[1], f[4] = (int32_t)tm.own[2], f[5] = (int32_t)tm.own[3];
        f[6] = (int32_t)tm.badclk, f[7] = tm.sd_max, f[8] = tm.sd_mean, f[9] = tm.rt_max, f[10] = tm.rt_mean, f[11] = tm.mg_min, f[12] = tm.mg_mean;
        f[13] = (int32_t)tm.nv, f[14] = (int32_t)tm.vrt_max, f[15] = (int32_t)tm.vrt_mean, f[16] = (int32_t)tm.vsd_max;
        for (q = 0; q < 17u; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, f[q]);
        }
        for (q = 0; q < 4u + 3u * BTM_NB; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q < 4u ? tm.vblk[q] : q < 12u ? tm.hsd[q - 4u] : q < 20u ? tm.hrt[q - 12u] : tm.hmg[q - 20u]));
        }
        for (q = 0; q < 9u; q++) {
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q == 0 ? tm.st_max : q < 5u ? tm.st_mean[q - 1u] : tm.dl_mean[q - 5u]));
        }
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.slack);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.calm_ms);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.lrun);
        d = bench_put(d, ",");
        if (BENCH_TM)
            d = bench_num(d, (int32_t)tm.vrun);
        for (q = 0; q < 4u; q++) {                     /* BENCHT3: own because of the floor, the window rule, the floor switch */
            d = bench_put(d, ",");
            if (BENCH_TM)
                d = bench_num(d, (int32_t)(q == 0 ? tm.own[4] : q == 1 ? tm.vwin_k : q == 2 ? tm.vwin_ms : tm.floor));
        }
    }
    bench_put(d, "\r\n");
    BENCH_OUT(b);
}

/* ---- the session ---- */
static BENCH_FN void bench_flash_write(void)           /* a settings save with unchanged values: the record as it is in the flash, written back (the other copy) */
{
#if FELUCCA_FLASH
    persist_t p;
    if (!flash_ok)
        return;
    if (st_load(OBJ_SETTINGS, &p, sizeof p) != (int)sizeof p) {   /* no settings record yet (a new unit): the settings as they stand, which the unit would save itself */
        persist_base(&p);
        settings_export(&p);
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0 && btl.flashes < 255u)
        btl.flashes++;
#endif
}
static BENCH_FN void bench_sess_begin(void)
{
    if (btl.sess)
        return;
    if (!bench.holds)
        bench_keep_session();
    bench.holds = 1;
    btl.sess = 1;
}
static BENCH_FN void bench_sess_end(void)
{
    if (!btl.sess)
        return;
    bench_tl_on = 0;
    btl.state = TS_IDLE;
    btl.r = btl.w;
    bench_restore_session();
    btl.sess = 0;
    bench.holds = 0;
    kb_boot_hold = 0;
    if (bench.persist) {
        persist_pending = 1;
        bench.persist = 0;
    }
}
static BENCH_FN void bench_tl_tick(void)  /* every ui_input pass (bench_main_tick), main loop */
{
    if (!btl.sess)
        return;
    if (bench_tg.pending && btl.state == TS_RUN && btl.h >= bench_tg.after_h) {
        bench_tg.pending = 0;
        gl.mode = GM_ONCE, gl.wait = 0, gl.time = bench_tg.time;
        glide_launch(1u, 3u, 0u);
    }
    kb_boot_hold = 1;                                  /* (as a row: the keys silent, the screen awake, nothing reaches the flash) */
    scrn.idle = fm1_ms;
    ui.mset_dirty = 0;
    as.t = fm1_ms;
    if (persist_pending == 1u) {
        bench.persist = 1;
        persist_pending = 0;
    }
    if ((btl.state == TS_DONE || btl.state == TS_STOP) && !btl.reported) {
        btl.reported = 1;
        bench_result();
    }
    if (btl.flash_req) {
        btl.flash_req = 0;
        bench_flash_write();
    }
    if (btl.state != TS_RUN && btl.state != TS_ARMED && fm1_ms - btl.last_cmd > 180000u)
        bench_sess_end();                              /* (the runner went away) */
}

/* ---- the words ---- */
static BENCH_FN int bench_tok(const char **pp, char *out, uint32_t max)   /* the next word of the line; 0 if none */
{
    const char *s = *pp;
    uint32_t n = 0;
    while (*s == ' ')
        s++;
    if (!*s)
        return 0;
    while (*s && *s != ' ') {
        if (n + 1u < max)
            out[n++] = *s;
        s++;
    }
    out[n] = 0;
    *pp = s;
    return 1;
}
static BENCH_FN int bench_int(const char *s, int32_t *v)               /* a decimal number, signed */
{
    uint32_t x = 0, lim = 0x7FFFFFFFu;                                  /* (checked: a token out of the int32 range is no number) */
    int32_t neg = 0;
    if (*s == '-')
        neg = 1, lim++, s++;
    if (*s < '0' || *s > '9')
        return 0;
    for (; *s >= '0' && *s <= '9'; s++) {
        uint32_t d = (uint32_t)(*s - '0');
        if (x > (lim - d) / 10u)
            return 0;
        x = x * 10u + d;
    }
    if (*s)
        return 0;
    *v = neg ? (int32_t)(0u - x) : (int32_t)x;
    return 1;
}
static BENCH_FN int bench_arg(const char **pp, int32_t *v)             /* the next word as a number */
{
    char w[16];
    return bench_tok(pp, w, sizeof w) && bench_int(w, v);
}
static BENCH_FN int bench_ieq(const char *a, const char *b)            /* equal, ignoring case */
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'a' && *a <= 'z' ? (char)(*a - 32) : *a, y = *b >= 'a' && *b <= 'z' ? (char)(*b - 32) : *b;
        if (x != y)
            return 0;
    }
    return !*a && !*b;
}
static BENCH_FN void bench_say(const char *a, const char *b, const char *c)   /* "a b c" and a line end */
{
    BENCH_REPLY(a);
    if (b) {
        BENCH_REPLY(" ");
        BENCH_REPLY(b);
    }
    if (c) {
        BENCH_REPLY(" ");
        BENCH_REPLY(c);
    }
    BENCH_REPLY("\r\n");
}
static BENCH_FN void bench_err(const char *why) { bench_say("ERR", why, 0); }
static BENCH_FN int bench_val(const param_desc_t *d, const char *w, int32_t *v)   /* a value: a number, or an enum's name */
{
    uint32_t i;
    if (bench_int(w, v))
        return 1;
    if (d->fmt == F_ENUM && d->names)
        for (i = 0; i <= (uint32_t)d->max; i++)
            if (bench_ieq(d->names[i], w)) {
                *v = (int32_t)i;
                return 1;
            }
    return 0;
}
static BENCH_FN void bench_con_set(const char *p)
{
    char w[24], x[24];
    int32_t id = -1, v = 0, part = 0;
    const param_desc_t *d = 0;
    uint32_t i;
    if (!bench_tok(&p, w, sizeof w) || !bench_tok(&p, x, sizeof x)) {
        bench_err("usage: set PART|g NAME VALUE");
        return;
    }
    if (w[0] == 'g' && !w[1]) {                        /* a global value */
        if (!bench_int(x, &id))
            for (i = 0; i < G_COUNT; i++)
                if (GP[i].label && bench_ieq(GP[i].label, x)) {
                    id = (int32_t)i;
                    break;
                }
        if (id < 0 || id >= (int32_t)G_COUNT) {
            bench_err("no such global value");
            return;
        }
        d = &GP[id];
    } else {
        if (!bench_int(w, &part) || part < 1 || part > 2) {
            bench_err("PART is 1 or 2, or g");
            return;
        }
        if (!bench_int(x, &id))
            for (i = 0; i < P_E0; i++)
                if (TP[i].label && TP[i].label[0] && bench_ieq(TP[i].label, x)) {
                    id = (int32_t)i;
                    break;
                }
        if (id < 0 || id >= (int32_t)EXT_P_LEN || (id >= (int32_t)P_COUNT && id < (int32_t)XW_BASE)) {   /* (item 105: 128 .. 156 are the extension slots, ext.h: TWIN ROUTE, SUB, CYCLE ..; by number only) */
            bench_err("no such value");
            return;
        }
        d = param_desc_of(trk[part - 1].eng_req % NENGINES, (uint32_t)id);
    }
    if (!bench_tok(&p, w, sizeof w) || !bench_val(d, w, &v)) {
        bench_err("no such value to set");
        return;
    }
    if (d->max > d->min)
        v = bench_clamp(v, d->min, d->max);
    if (part)
        trk[part - 1].p[id] = (int16_t)v;
    else
        song.g[id] = (int16_t)v;
    ui_redraw();
    bench_say("OK set", 0, 0);
}
static BENCH_FN void bench_con_ev(const char *p)
{
    char k[12], w[12];
    int32_t t, ch = 1, a = 0, b = 0, c = 0, ms = 0;
    tl_ev_t *e;
    uint32_t h;
    if (!bench_tok(&p, k, sizeof k)) {
        bench_err("usage: ev T KIND ..");
        return;
    }
    if (bench_ieq(k, "clear")) {
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_err("running");
            return;
        }
        btl.r = btl.w;
        btl.last_h = 0;
        bench_say("OK clear", 0, 0);
        return;
    }
    if (!bench_int(k, &t) || t < 0 || t > 3600000 || !bench_tok(&p, k, sizeof k)) {
        bench_err("usage: ev T KIND ..");
        return;
    }
    h = bench_ms_to_h((uint32_t)t);
    if (btl.w - btl.r >= TL_N) {
        bench_err("full");
        return;
    }
    if (h < btl.last_h) {
        bench_err("order");
        return;
    }
    e = &btl.ev[btl.w % TL_N];
    memset(e, 0, sizeof *e);
    e->h = h;
    if (bench_ieq(k, "flash"))
        e->kind = TK_FLASH;
    else {
        if (!bench_arg(&p, &ch) || ch < 1 || ch > 16) {
            bench_err("CH is 1..16");
            return;
        }
        if (bench_ieq(k, "on")) {
            if (!bench_arg(&p, &a) || !bench_arg(&p, &b) || a < 0 || a > 127 || b < 1 || b > 127) {
                bench_err("usage: ev T on CH NOTE VEL");
                return;
            }
            e->kind = TK_ON, e->a = (uint8_t)a, e->b = (uint8_t)b;
        } else if (bench_ieq(k, "off")) {
            if (!bench_arg(&p, &a) || a < 0 || a > 127) {
                bench_err("usage: ev T off CH NOTE");
                return;
            }
            e->kind = TK_OFF, e->a = (uint8_t)a;
        } else if (bench_ieq(k, "at")) {
            if (!bench_arg(&p, &a) || a < 0 || a > 127) {
                bench_err("usage: ev T at CH VAL");
                return;
            }
            e->kind = TK_AT, e->a = (uint8_t)a;
        } else if (bench_ieq(k, "cc")) {
            if (!bench_arg(&p, &a) || !bench_arg(&p, &b) || a < 0 || a > 127 || b < 0 || b > 127) {
                bench_err("usage: ev T cc CH CC VAL");
                return;
            }
            e->kind = TK_CC, e->a = (uint8_t)a, e->b = (uint8_t)b;
        } else if (bench_ieq(k, "ramp")) {
            if (!bench_tok(&p, w, sizeof w) || !bench_arg(&p, &b) || !bench_arg(&p, &c) || !bench_arg(&p, &ms) || b < 0 || b > 127 || c < 0 || c > 127 ||
                ms < 1 || ms > 180000 || (!bench_ieq(w, "AT") && (!bench_int(w, &a) || a < 0 || a > 127))) {
                bench_err("usage: ev T ramp CH CC|AT A B MS");
                return;
            }
            e->kind = TK_RAMP, e->a = bench_ieq(w, "AT") ? 0x80u : (uint8_t)a, e->b = (uint8_t)b, e->c = (uint8_t)c;
            e->len = (uint16_t)(bench_ms_to_h((uint32_t)ms) ? bench_ms_to_h((uint32_t)ms) : 1u);
        } else {
            bench_err("KIND: on off at cc ramp flash clear");
            return;
        }
        e->ch = (uint8_t)(ch - 1);
    }
    btl.last_h = h;
    RING_PUBLISH();
    btl.w++;
    {
        char n[12];
        fmt_int(n, (int32_t)(TL_N - (btl.w - btl.r)));
        bench_say("OK", n, 0);
    }
}
/* ---- the COST-CAL words (tools/gen_cost_suite.py; the kept values and the syncs: bench_extras_keep above) ---- */
static const char *const BC_MODS[4] BENCH_RO = {"ARP", "SEQ", "SENDS", "PFX"};
static const char *const BC_BYM[11] BENCH_RO = {"MULTI", "TWIN", "LFO1", "LFO2", "ENV2", "CYC", "SAT", "INS", "EQ", "DUCK", "SEND"};   /* core.h BY_* order */
static const char *const BC_BYS[5] BENCH_RO = {"CHO", "DLY", "REV", "MST", "CMP"};                                                  /* core.h BYS_* order */
static BENCH_FN uint32_t bench_word(const char *x, const char *const *names, uint32_t n)   /* the place of x in the list (case ignored), n: not in it */
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (bench_ieq(x, names[i]))
            return i;
    return n;
}
static BENCH_FN void bench_morph_flat(uint32_t pi)     /* the part's MORPH off: the Original is the sound as it stands now, End B the Original, so nothing differs and the fader moves nothing (budget.c, the audio path) */
{
    morph_part_t *mp;
    if (pi >= NSHOWN)
        return;
    morph_rebase_part(pi);                             /* (base = the live values; the factory End B it rolls is replaced below) */
    mp = &mph[pi];
    MORPH_LOCK();
    memcpy(mp->h[1][mp->top[1]], mp->base, P_COUNT);
    memcpy(mp->hx[1][mp->top[1] % XH], mp->base + XW_BASE, NX);
    memcpy(mp->fh[1][mp->top[1]], mp->fb, NFM);
    mp->seed[1][mp->top[1]] = 0;
    memset(mp->pin, 0, sizeof mp->pin);
    morph_build(mp);
    MORPH_UNLOCK();
}
static BENCH_FN void bench_con_sound(const char *p)    /* sound PART ENGINE DEAR|N: the engine's factory sound N (DEAR: the dearest, the budget table's rows) on the part, from INIT, then cleaned as
                                                        * tests/poly_calib.c clean() + setpart(): the multimode filter bypassed, no TWIN, SUB, matrix slot, MORPH, INSERT, SAT, EQ, DUCK, arp, sends; POLY */
{
    char w[16], x[16];
    int32_t part = 0, k = 0;
    uint32_t e, i, n;
    track_t *t;
    if (!bench_arg(&p, &part) || part < 1 || part > 2 || !bench_tok(&p, w, sizeof w) || !bench_tok(&p, x, sizeof x)) {
        bench_err("usage: sound PART ENGINE DEAR|N");
        return;
    }
    for (e = 0; e < NENGINES; e++)
        if (bench_ieq(ENGINES[e]->name, w))
            break;
    bench_resolve();                                   /* (fills bench_dear, the dearest sound of each engine) */
    if (e >= NENGINES || (!bench_ieq(x, "DEAR") && (!bench_int(x, &k) || k < 0))) {
        bench_err("no such engine or sound number");
        return;
    }
    n = ds_count(e);
    if (bench_ieq(x, "DEAR"))
        k = bench_dear[e];
    k = n ? (int32_t)((uint32_t)k % n) : 0;
    t = &trk[part - 1];
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    init_engine_of(t, e);
    apply_preset_to(t, (uint32_t)k);
    t->p[P_LEVEL] = TP[P_LEVEL].def, t->p[P_PAN] = TP[P_PAN].def, t->p[P_MUTE] = 0;
    for (i = 0; i < NMSLOT; i++)
        t->p[MSLOT_ID(i)] = t->p[MSLOT_ID(i) + 1] = t->p[MSLOT_ID(i) + 2] = 0;
    t->p[P_TWTYPE] = TT_OFF, t->p[P_DRV2] = 0, t->p[P_RES2] = 0;
    XV(t, X_SUBLVL) = 0, XV(t, X_SPEC) = 0;
    t->p[P_KTRK] = 0, t->p[P_FREEA] = UF_STEPS, t->p[P_FREEB] = 40, t->p[P_FREEC] = 0, t->p[P_FREED] = 1;   /* (the filter bypassed: the budget's "MULTI off") */
    t->p[P_LD_FLT] = t->p[P_E2FLT] = t->p[P_ED_FLT] = t->p[P_L2FLT] = 0;
    t->p[P_SUS] = 127, t->p[P_CHRD] = 0, t->p[P_VOICE] = V_POLY, t->p[P_AMODE] = 0;
    t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_ITYPE] = 0, t->p[P_DIST] = 0;
    t->p[P_EQLG] = t->p[P_EQMG] = t->p[P_EQHG] = 0;
    t->p[P_DKDEP] = 0;
    bench_morph_flat((uint32_t)part - 1u);
    ui_redraw();
    bench_say("OK sound", ENGINES[e]->name, ds_name(e, (uint32_t)k));
}
static BENCH_FN void bench_con_cal(const char *w, const char *p)   /* mods, bypass, master, morph, keysense */
{
    char x[16], y[16], z[16];
    int32_t n = 0, a = 0, part = 0;
    uint32_t b, on;
    x[0] = y[0] = z[0] = 0;
    if (bench_ieq(w, "mods")) {                        /* mods ARP|SEQ|SENDS|PFX|ALL ON|OFF: GLO > MODULES (OFF: the module is switched off) */
        if (!bench_tok(&p, x, sizeof x) || !bench_tok(&p, y, sizeof y) || !(bench_ieq(y, "ON") || bench_ieq(y, "OFF")) ||
            (bench_word(x, BC_MODS, 4) >= 4u && !bench_ieq(x, "ALL"))) {
            bench_err("usage: mods ARP|SEQ|SENDS|PFX|ALL ON|OFF");
            return;
        }
        on = (uint32_t)bench_ieq(y, "OFF");
        for (b = 0; b < 4u; b++)
            if (bench_ieq(x, "ALL") || bench_word(x, BC_MODS, 4) == b)
                mods_put(1u << b, on);
        bench_say("OK mods", x, y);
    } else if (bench_ieq(w, "bypass")) {               /* bypass 1|2|g NAME ON|OFF: the editor's BYPASS (ON: bypassed). Part: MULTI TWIN LFO1 LFO2 ENV2 CYC SAT INS EQ DUCK SEND. g: CHO DLY REV MST CMP. NAME ALL: every one */
        uint32_t all, bit = 0, g;
        if (!bench_tok(&p, x, sizeof x) || !bench_tok(&p, y, sizeof y) || !bench_tok(&p, z, sizeof z) || !(bench_ieq(z, "ON") || bench_ieq(z, "OFF"))) {
            bench_err("usage: bypass 1|2|g NAME ON|OFF");
            return;
        }
        g = x[0] == 'g' || x[0] == 'G';
        all = (uint32_t)bench_ieq(y, "ALL");
        if (!g && (!bench_int(x, &part) || part < 1 || part > 2)) {
            bench_err("PART is 1 or 2, or g");
            return;
        }
        b = g ? bench_word(y, BC_BYS, 5) : bench_word(y, BC_BYM, 11);
        if (!all && b >= (g ? 5u : 11u)) {
            bench_err("no such switch");
            return;
        }
        bit = all ? (g ? BYS_ALL : BY_ALL) : 1u << b;
        on = (uint32_t)bench_ieq(z, "ON");
        if (g)
            byp_sh = (uint8_t)(on ? byp_sh | bit : byp_sh & ~bit);
        else
            byp_m[part - 1] = (uint16_t)(on ? byp_m[part - 1] | bit : byp_m[part - 1] & ~bit);
        ui_redraw();
        bench_say("OK bypass", y, z);
    } else if (bench_ieq(w, "master")) {               /* master COMP 0..8 | WIDTH 0..200 | BM 0..BM_N: the master compressor's RATIO (0 off), WIDTH (100 off), BASS MONO (0 off) */
        if (!bench_tok(&p, x, sizeof x) || !bench_arg(&p, &n)) {
            bench_err("usage: master COMP 0..8 | WIDTH 0..200 | BM 0..11");
            return;
        }
        if (bench_ieq(x, "COMP") && n >= 0 && n <= 8)
            song.cp[1] = (int16_t)n;
        else if (bench_ieq(x, "WIDTH") && n >= 0 && n <= 200)
            song.ms[0] = (int16_t)n;
        else if (bench_ieq(x, "BM") && n >= 0 && n <= (int32_t)BM_N)
            song.bm = (int16_t)n;
        else {
            bench_err("usage: master COMP 0..8 | WIDTH 0..200 | BM 0..11");
            return;
        }
        bench_say("OK master", x, 0);
    } else if (bench_ieq(w, "morph")) {                /* morph PART OFF | ON | ROLL SEED AMOUNT | FADER 0..127: OFF = no morph; ON = the loaded factory sound's own End B again; ROLL = End B rolled from the sound */
        if (!bench_arg(&p, &part) || part < 1 || part > 2 || !bench_tok(&p, x, sizeof x)) {
            bench_err("usage: morph PART OFF | ON | ROLL SEED AMOUNT | FADER 0..127");
            return;
        }
        if (bench_ieq(x, "OFF"))
            bench_morph_flat((uint32_t)part - 1u);
        else if (bench_ieq(x, "ON"))
            morph_rebase_part((uint32_t)part - 1u);
        else if (bench_ieq(x, "ROLL") && bench_arg(&p, &n) && bench_arg(&p, &a) && n > 0 && a >= 0 && a <= 100) {
            morph_rebase_part((uint32_t)part - 1u);
            morph_roll_cfg((uint32_t)part - 1u, 1u, (uint32_t)n, (uint32_t)a, 0u);
        } else if (bench_ieq(x, "FADER") && bench_arg(&p, &n) && n >= 0 && n <= 127)
            morph_ready((uint32_t)part - 1u)->fader = (uint8_t)n;
        else {
            bench_err("usage: morph PART OFF | ON | ROLL SEED AMOUNT | FADER 0..127");
            return;
        }
        bench_say("OK morph", x, 0);
    } else {                                           /* keysense OFF | VEL | AT | BOTH: MENU > PANEL KEY VELOCITY and AFTERTOUCH (the saved setting's bits; sense_enable follows at the next frame) */
        if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "OFF") || bench_ieq(x, "VEL") || bench_ieq(x, "AT") || bench_ieq(x, "BOTH"))) {
            bench_err("usage: keysense OFF|VEL|AT|BOTH");
            return;
        }
#if DUELL_VELO
        ui_idle = (uint8_t)((ui_idle & ~(KEYVEL_ON_BIT | AFTERT_OFF_BIT)) | (bench_ieq(x, "VEL") || bench_ieq(x, "BOTH") ? KEYVEL_ON_BIT : 0u) |
                            (bench_ieq(x, "AT") || bench_ieq(x, "BOTH") ? 0u : AFTERT_OFF_BIT));
        bench_say("OK keysense", x, 0);
#else
        bench_err("this build has no key sense");
#endif
    }
}
/* tide wash 0..3 | glide on [TIME 0..6 [AFTER_MS]] | glide off | force PART VALLEY MOTION | force off | reset | state     (TIDE's audio DSP: tools/tide_measure.py, tools/bench_suites/TIDE-DSP.txt)
 *   wash        TIDE LIST's WASH (0 OFF, 1 LOW, 2 MID, 3 HIGH): the session's value is put back by `bench reset` and `bench end`
 *   glide on    GLIDE once from End A to End B on both parts, the sound lane (TIME: 0 = 1 bar .. 6 = 64 bars; the transport starts with it); with AFTER_MS it starts that long after the
 *               next run's start, from the main loop; glide off stops it
 *   force       holds part PART's valley depth (VALLEY %) and GLIDE's movement (MOTION %) at those values, whatever the plan says, and lets the wash learn a high level at rest so it
 *               makes its noise (the stages' cost at a fixed load: a real crossing needs two sounds that differ in the right values); `force off` ends it
 *   reset       the stage timers cleared (the run's start does it through `bench reset`)
 *   state       BENCH,TIDE,... one line, then BENCH,TIDEP,... a line a part: calls, calls that did the work, the work's ticks (sum, longest) of the valley (with the wash in it), the wash and FM6's bridge
 *               block (fm6_xblock), and the plan (need, valley depth, movement, place) */
static BENCH_FN void bench_con_tide(const char *p)
{
    char x[16], b[320], *d;
    int32_t n = 0, v = 0, m = 0;
    uint32_t i;
    if (!bench_tok(&p, x, sizeof x)) {
        bench_err("usage: tide wash 0..3 | glide on [0..6] | glide off | force PART VALLEY% MOTION% | force off | reset | state");
        return;
    }
    if (bench_ieq(x, "wash")) {
        if (!bench_arg(&p, &n) || n < 0 || n > 3) {
            bench_err("usage: tide wash 0..3");
            return;
        }
        morph_wlvl = (uint8_t)n;
        bench_say("OK tide wash", 0, 0);
    } else if (bench_ieq(x, "glide")) {
        char y[8];
        if (!bench_tok(&p, y, sizeof y) || !(bench_ieq(y, "on") || bench_ieq(y, "off"))) {
            bench_err("usage: tide glide on [0..6] | off");
            return;
        }
        if (bench_ieq(y, "off")) {
            glide_stop();
            bench_tg.pending = 0;
            bench_say("OK tide glide off", 0, 0);
            return;
        }
        n = 0;
        if (bench_arg(&p, &n) && (n < 0 || n > 6)) {
            bench_err("tide glide on: TIME 0..6 [AFTER_MS]");
            return;
        }
        if (bench_arg(&p, &m) && m > 0) {              /* (AFTER_MS: from the next run's start) */
            bench_tg.pending = 1, bench_tg.time = (uint8_t)n, bench_tg.after_h = bench_ms_to_h((uint32_t)m);
            bench_say("OK tide glide armed", 0, 0);
            return;
        }
        gl.mode = GM_ONCE, gl.wait = 0, gl.time = (uint8_t)n;
        glide_launch(1u, 3u, 0u);
        bench_say("OK tide glide on", 0, 0);
    } else if (bench_ieq(x, "force")) {
        char y[8];
        if (bench_tok(&p, y, sizeof y) && bench_ieq(y, "off")) {
            memset(mxf, 0, sizeof mxf);
            bench_say("OK tide force off", 0, 0);
            return;
        }
        if (!bench_int(y, &n) || !bench_arg(&p, &v) || !bench_arg(&p, &m) || n < 1 || n > 2 || v < 0 || v > 100 || m < 0 || m > 100) {
            bench_err("usage: tide force PART VALLEY% MOTION% | force off");
            return;
        }
        i = (uint32_t)n - 1u;
        mxf[i].d = (uint16_t)(v * 32767 / 100), mxf[i].motion = (uint16_t)(m * 32767 / 100), mxf[i].on = 1;
        mxv[i].wref = (int64_t)1 << 40;                /* (a high level at rest: the wash has something to fill, so its whole path runs) */
        bench_say("OK tide force", 0, 0);
    } else if (bench_ieq(x, "reset")) {
        memset(mxt, 0, sizeof mxt);
        bench_say("OK tide reset", 0, 0);
    } else if (bench_ieq(x, "state")) {
        d = bench_put(b, "BENCH,TIDE,ticks_per_us ");
        d = bench_num(d, 24);
        d = bench_put(d, ",wash ");
        d = bench_num(d, morph_wlvl & 3u);
        d = bench_put(d, ",glide ");
        d = bench_num(d, gl.on);
        d = bench_put(d, ",two ");
        d = bench_num(d, bd_two_now());
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
        for (i = 0; i < NSHOWN; i++) {
            const mxt_stage_t *s[3] = {&mxt[i].valley, &mxt[i].wash, &mxt[i].fm6};
            uint32_t k;
            d = bench_put(b, "BENCH,TIDEP,");
            d = bench_num(d, (int32_t)i + 1);
            for (k = 0; k < 3u; k++) {
                d = bench_put(d, ",");
                d = bench_num(d, (int32_t)s[k]->n);
                d = bench_put(d, ",");
                d = bench_num(d, (int32_t)s[k]->act);
                d = bench_put(d, ",");
                d = bench_num(d, (int32_t)s[k]->sum);
                d = bench_put(d, ",");
                d = bench_num(d, (int32_t)s[k]->max);
            }
            d = bench_put(d, ",");
            d = bench_num(d, mxs[i].need);
            d = bench_put(d, ",");
            d = bench_num(d, mxs[i].d);
            d = bench_put(d, ",");
            d = bench_num(d, mxs[i].motion);
            d = bench_put(d, ",");
            d = bench_num(d, mxs[i].tp);
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
        bench_say("OK tide state", 0, 0);
    } else
        bench_err("tide: wash glide force reset state");
}
/* updl CRC16 yes     the way back (bench_updl.c): the update loader the normal firmware staged at 0xE0000 (the bench build has no updater of its own, and never erases it) is checked against CRC16, the data
 *                    CRC of the package's loader (tools/tide_measure.py sends it; the unit needs the loader of the package that was just installed), the same UPDATA_PARM record ota.c writes goes
 *                    to the flash (when its place is blank) and the RAM, and the core resets into the loader: fm1_install.py then finishes the install of the normal package ("in update mode: the write
 *                    will be finished"). Refused (ERR, nothing changed) when the loader is not whole. This is the ONLY word that leaves the bench build, and unlike `uboot yes` (the chip's mask ROM,
 *                    which only fm1_unbrick.py, an Administrator PowerShell and the unit's USB disk can talk to) it ends in the update loader */
#if FELUCCA_FLASH && FELUCCA_CDC && !defined(BENCH_HOST)
static BENCH_FN int bench_updl_read(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
static BENCH_FN void bench_con_updl(const char *p)
{
    int32_t crc = 0;
    char y[8];
    uint8_t parm[BU_PARM_LEN], back[BU_PARM_LEN];
    uint32_t i, blank = 1;
    int rc;
    if (!bench_arg(&p, &crc) || crc < 0 || crc > 0xFFFF || !bench_tok(&p, y, sizeof y) || !bench_ieq(y, "yes")) {
        bench_err("usage: updl CRC16 yes   (decimal: the data CRC16 of the package's update loader; this leaves the bench build for the update loader)");
        return;
    }
    rc = bu_check(bench_updl_read, (uint32_t)crc);
    if (rc) {
        bench_err(rc == BU_E_READ ? "updl: the flash did not read; nothing changed" : rc == BU_E_HEAD ? "updl: no LOADER.BIN head at 0xE0000 (the loader is not staged); nothing changed" :
                  rc == BU_E_LEN ? "updl: the staged loader's length is wrong; nothing changed" : rc == BU_E_CRC ? "updl: the staged loader is not the package's (CRC16 differs); nothing changed" :
                  "updl: the staged loader is not Felucca's own; nothing changed");
        return;
    }
    bu_parm(parm);
    bench_say("OK updl the loader is whole, entering it (USB goes away; the install finishes the write)", 0, 0);
    fm1_delay_ms(300);                                 /* (the reply leaves) */
#if DUELL_TWOCORE
    tc_hold_clean();                                   /* (core 1 held before an update, as main.c does) */
#endif
    if (!bench_updl_read(BU_RES, back, BU_PARM_LEN))   /* the flash copy of the record (the loader resumes from it after a power loss), as ota_session writes it: only into a blank place */
        for (i = 0; i < BU_PARM_LEN; i++)
            blank &= back[i] == 0xFFu;
    else
        blank = 0;
    if (blank) {
        audio_silence();
        if (!fl_write(BU_RES, parm, BU_PARM_LEN) && !bench_updl_read(BU_RES, back, BU_PARM_LEN))
            for (i = 0; i < BU_PARM_LEN; i++)
                if (back[i] != parm[i])
                    blank = 0;                         /* (a record that did not verify has a bad CRC: the SPL ignores it, the RAM record starts the loader) */
    }
    bootguard.pending = 0;                             /* intentional reset */
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);                            /* the record into RAM, core reset (never returns) */
}
#endif
static BENCH_FN void bench_con(const char *p)
{
    char w[16], x[24];
    int32_t n = 0, m = 0;
    btl.last_cmd = fm1_ms;
    if (!bench_tok(&p, w, sizeof w)) {
        bench_say("ERR", "bench info reset end load mode set sound mods bypass master morph keysense tide scene budget ev measure run stop save-test slack calm pause lrun vrun vwin floor tcm updl", 0);
        return;
    }
    if (bench_ieq(w, "info") || bench_ieq(w, "state")) {
        char b[256], *d;
        if (bench_ieq(w, "info")) {
            bench_resolve();
            bench_line_info(b);
            BENCH_REPLY(b);
        }
        d = bench_put(b, "BENCH,STATE,sess ");
        d = bench_num(d, btl.sess);
        d = bench_put(d, ",run ");
        d = bench_num(d, btl.state);
        d = bench_put(d, ",evfree ");
        d = bench_num(d, (int32_t)(TL_N - (btl.w - btl.r)));
        d = bench_put(d, ",lost ");
        d = bench_num(d, btl.lost);
        d = bench_put(d, ",halves ");
        d = bench_num(d, (int32_t)btl.h);
        d = bench_put(d, ",uptime_ms ");
        d = bench_num(d, (int32_t)fm1_ms);
        d = bench_put(d, ",scn ");
        d = bench_num(d, (int32_t)BENCH_NSCN);
        bench_put(d, "\r\n");
        BENCH_REPLY(b);
        return;
    }
    if (bench.on) {
        bench_err("a BENCH run is going (OCT - stops it)");
        return;
    }
    if (bench_ieq(w, "updl")) {
#if FELUCCA_FLASH && FELUCCA_CDC && !defined(BENCH_HOST)
        bench_con_updl(p);
#else
        bench_err("this build has no way into the update loader");
#endif
        return;
    }
    if (bench_ieq(w, "reset")) {
        bench_tl_on = 0;
        btl.state = TS_IDLE;
        btl.r = btl.w;
        btl.last_h = 0;
        memset(btl.rp, 0, sizeof btl.rp);
        btl.ms0 = 0, btl.ms1 = 0xFFFFFFFFu;
        bench_sess_begin();
        if (ui.menu == 5u)                             /* (the BENCH screen left, as OCT- does: it takes the UI's frame, so MORPH, program changes and the syncs would not run) */
            ui.menu = 1, ui_redraw();
        transport_req = 4;                             /* STOP ALL; then every value from INIT (IDLE ST: STEREO, both parts' power-on sounds) */
        bench_set(&BENCH_SCN[0]);
        bench_bopen = 0;                               /* (the NOTES budget as the owner plays it; `scene` and `budget` hold it open) */
        bench_extras_back();                           /* (item 105: MODULES, COMP, WIDTH, BASS MONO, KEY SENSE as the session began, the BYPASS switches off) */
        bench_midi_std();                              /* (.. and the parts on MIDI channels 1 and 2, MIDI IN on PARTS: what the tests play on) */
#if BENCH_TM
        for (n = 0; n < 8; n++)                        /* (the margin settings back to the build's: slack, calm, late run, very late run, window K and ms, floor, core 1 on) */
            bench_tm_set((uint32_t)n, 0xFFFFFFFFu);
        bench_tm_clear();
#endif
        bench_say("OK reset", 0, 0);
        return;
    }
    if (bench_ieq(w, "end")) {
        bench_sess_end();
#if BENCH_TM
        for (n = 0; n < 8; n++)
            bench_tm_set((uint32_t)n, 0xFFFFFFFFu);
#endif
        bench_say("OK end", 0, 0);
        return;
    }
#if BENCH_TM
    if (bench_ieq(w, "slack") || bench_ieq(w, "calm") || bench_ieq(w, "pause") || bench_ieq(w, "lrun") || bench_ieq(w, "vrun")) {   /* BENCHT2: the margin settings, until bench reset / end */
        char kind = w[0];
        uint32_t what = kind == 's' ? 0u : kind == 'c' ? 1u : kind == 'l' ? 2u : 3u;
        x[0] = 0;
        if (kind == 'p') {
            if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "on") || bench_ieq(x, "off"))) {
                bench_err("usage: pause on | off (off: no pause after late or very late blocks; real faults still pause)");
                return;
            }
            bench_tm_set(2, bench_ieq(x, "off") ? 1000u : 0xFFFFFFFFu);
            bench_tm_set(3, bench_ieq(x, "off") ? 0u : 0xFFFFFFFFu);      /* (vrun 0: the very late run rule is off, as it is by default since BENCHT4) */
            bench_tm_set(4, bench_ieq(x, "off") ? 0u : 0xFFFFFFFFu);   /* (the window rule too; real faults still pause) */
            bench_say("OK pause", bench_ieq(x, "off") ? "off" : "on", 0);
            return;
        }
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "default") || bench_ieq(x, "def")))
            n = -1;
        else if (!x[0] || !bench_int(x, &n) || n < 0 || n > (what == 0u ? 400000 : what == 1u ? 80000 : 1000) || (what == 2u && n < 1)) {
            bench_err(what == 0u ? "usage: slack TICKS 0..400000 | default (24 ticks = 1 us)" : what == 1u ? "usage: calm MS 0..80000 | default" :
                      what == 2u ? "usage: lrun N 1..1000 | default (late blocks in a row that pause the jobs)" : "usage: vrun N 0..1000 | default (very late blocks in a row that pause the jobs; 0: off, the default since BENCHT4)");
            return;
        }
        bench_tm_set(what, n < 0 ? 0xFFFFFFFFu : (uint32_t)n);
        bench_say("OK", w, x);
        return;
    }
    if (bench_ieq(w, "core1")) {                       /* item 112: core1 off | on. OFF treats core 1 as down (twocore_run.c TCR_NOCORE1_NOW): core 0 plays part 2 and the budget has the one-core numbers, exactly as with core 1 down, no power-cycle; bench reset / end put it on */
        x[0] = 0;
        if (!bench_tok(&p, x, sizeof x) || !(bench_ieq(x, "on") || bench_ieq(x, "off"))) {
            bench_err("usage: core1 off | on (off: core 0 plays part 2 itself and the budget has the one-core numbers; until bench reset / end)");
            return;
        }
        bench_tm_set(7u, bench_ieq(x, "off") ? 1u : 0u);
        bench_say("OK core1", x, 0);
        return;
    }
    if (bench_ieq(w, "vwin") || bench_ieq(w, "floor")) {   /* BENCHT3: vwin K [MS] (K very late blocks within MS pause the jobs; K 0: off), floor 0|1 (the deadline's floor) */
        char x2[16];
        int32_t k = -1, ms = -1;
        uint32_t isf = w[0] == 'f' || w[0] == 'F';
        x[0] = 0, x2[0] = 0;
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "default") || bench_ieq(x, "def"))) {
            bench_tm_set(isf ? 6u : 4u, 0xFFFFFFFFu);
            if (!isf)
                bench_tm_set(5u, 0xFFFFFFFFu);
            bench_say("OK", w, x);
            return;
        }
        if (!x[0] || !bench_int(x, &k) || k < 0 || k > (isf ? 1 : 16)) {
            bench_err(isf ? "usage: floor 0 | 1 | default (the deadline's floor)" : "usage: vwin K [MS] K 0..16 MS 1..60000 | default");
            return;
        }
        if (!isf && bench_tok(&p, x2, sizeof x2) && (!bench_int(x2, &ms) || ms < 1 || ms > 60000)) {
            bench_err("usage: vwin K [MS] K 0..16 MS 1..60000 | default");
            return;
        }
        bench_tm_set(isf ? 6u : 4u, (uint32_t)k);
        if (!isf && ms > 0)
            bench_tm_set(5u, (uint32_t)ms);
        bench_say("OK", w, x);
        return;
    }
    if (bench_ieq(w, "tcm")) {                         /* the newest very late jobs, oldest first */
        bench_tmv_t m;
        char b[200], *d;
        uint32_t i;
        bench_tm_get(&m);
        d = bench_put(b, "BENCH,TCM,very late jobs ");
        d = bench_num(d, (int32_t)m.ev_n);
        d = bench_put(d, ",shown ");
        d = bench_num(d, (int32_t)m.ev_k);
        bench_put(d, " (ms since the test's start, block in the half, voices part 1 + part 2, delay, run, margin in us)\r\n");
        BENCH_REPLY(b);
        for (i = 0; i < m.ev_k; i++) {
            d = bench_put(b, "BENCH,TCM,");
            d = bench_num(d, (int32_t)m.ev[i].at_ms);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].blk);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].a1);
            d = bench_put(d, ",");
            d = bench_num(d, (int32_t)m.ev[i].a2);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].sd);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].rt);
            d = bench_put(d, ",");
            d = bench_num(d, m.ev[i].mg);
            bench_put(d, "\r\n");
            BENCH_REPLY(b);
        }
        return;
    }
#endif
    if (!btl.sess) {
        bench_err("no session: bench reset first");
        return;
    }
    if (bench_ieq(w, "load")) {
        char nm[16];
        if (!bench_tok(&p, w, sizeof w)) {
            bench_err("usage: load multi N | patch PART NN");
            return;
        }
        if (bench_ieq(w, "multi")) {
            if (!bench_arg(&p, &n) || n < 1 || n > (int32_t)MU_SHOWN || !project_used((uint32_t)n - 1u)) {
                bench_err("no such multi");
                return;
            }
            pc_recall(PCQ_MULTI, (uint32_t)n - 1u, 0);
            project_name((uint32_t)n - 1u, nm);
            fmt_int(x, n);
            bench_say("OK multi", x, nm);
        } else if (bench_ieq(w, "patch")) {
            if (!bench_arg(&p, &n) || !bench_arg(&p, &m) || n < 1 || n > 2 || m < 1 || m > (int32_t)UP_SLOTS) {
                bench_err("usage: load patch PART(1,2) NN(1..128)");
                return;
            }
            pc_recall((uint32_t)n - 1u, (uint32_t)m - 1u, 0);
            sl_name((uint32_t)m - 1u, nm);
            fmt_int(x, m);
            bench_say("OK patch", x, nm);
        } else
            bench_err("usage: load multi N | patch PART NN");
        return;
    }
    if (bench_ieq(w, "mode")) {
        static const char *const MN[3] BENCH_RO = {"DUEL", "STEREO", "LAYER"};
        uint32_t i;
        if (bench_tok(&p, x, sizeof x))
            for (i = 0; i < 3u; i++)
                if (bench_ieq(MN[i], x)) {
                    duell_mode_req = (uint8_t)i;       /* (DM_SPLIT 0, DM_STEREO 1, DM_LAYER 2: the order of the log's MN) */
                    song.both = i == DM_LAYER;         /* (LAYER plays with both parts selected, seq.c MODE_WANT) */
                    bench_say("OK mode", MN[i], 0);
                    return;
                }
        bench_err("mode: DUEL STEREO LAYER");
        return;
    }
    if (bench_ieq(w, "sound")) {                       /* (item 105) */
        bench_con_sound(p);
        return;
    }
    if (bench_ieq(w, "mods") || bench_ieq(w, "bypass") || bench_ieq(w, "master") || bench_ieq(w, "morph") || bench_ieq(w, "keysense")) {
        bench_con_cal(w, p);
        return;
    }
    if (bench_ieq(w, "tide")) {
        bench_con_tide(p);
        return;
    }
    if (bench_ieq(w, "set")) {
        bench_con_set(p);
        return;
    }
    if (bench_ieq(w, "scene")) {
        uint32_t i;
        while (*p == ' ')
            p++;
        i = bench_find(p);
        if (i == BR_NONE) {
            bench_err("no such row");
            return;
        }
        bench_set(&BENCH_SCN[i]);                      /* (a cost row: the budget open) */
        bench_say("OK scene", p, 0);
        return;
    }
    if (bench_ieq(w, "budget")) {
        if (bench_tok(&p, x, sizeof x) && (bench_ieq(x, "OPEN") || bench_ieq(x, "ON"))) {
            bench_bopen = (uint8_t)bench_ieq(x, "OPEN");
            bench_say("OK budget", bench_bopen ? "OPEN" : "ON", 0);
        } else
            bench_err("budget: OPEN or ON");
        return;
    }
    if (bench_ieq(w, "ev")) {
        bench_con_ev(p);
        return;
    }
    if (bench_ieq(w, "measure")) {
        if (bench_arg(&p, &n) && bench_arg(&p, &m) && n >= 0 && m > n) {
            btl.ms0 = (uint32_t)n, btl.ms1 = (uint32_t)m;
            bench_say("OK measure", 0, 0);
        } else
            bench_err("usage: measure T0 T1 (ms)");
        return;
    }
    if (bench_ieq(w, "run")) {
        uint32_t i;
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_err("a test is running");
            return;
        }
        if (!bench_tok(&p, x, sizeof x) || !bench_arg(&p, &n) || n < 100 || n > 3600000) {
            bench_err("usage: run NAME MS");
            return;
        }
        for (i = 0; x[i] && i < sizeof btl.name - 1u; i++)
            btl.name[i] = x[i];
        btl.name[i] = 0;
        btl.dur = bench_ms_to_h((uint32_t)n);
        btl.m0 = bench_ms_to_h(btl.ms0);
        btl.m1 = btl.ms1 == 0xFFFFFFFFu ? btl.dur : bench_ms_to_h(btl.ms1);
        btl.lost = 0, btl.flashes = 0, btl.win = 0, btl.flash_req = 0, btl.reported = 0;
        btl.n1 = btl.n0 = btl.s1 = btl.s0 = btl.c1 = btl.c0 = btl.d1 = btl.d0 = btl.pk1 = 0;
        btl.vsum = btl.vn = btl.lfn = 0;
#if BENCH_TC
        bench_tc_get(&btl.tc0);
#endif
#if BENCH_TM
        bench_tm_clear();                              /* (the audio interrupt clears the timing figures at its next block) */
#endif
        memset(btl.rp, 0, sizeof btl.rp);
        btl.h = 0;
        btl.state = TS_ARMED;
        RING_PUBLISH();
        bench_tl_on = 1;
        bench_say("OK run", btl.name, 0);
        return;
    }
    if (bench_ieq(w, "stop")) {
        if (btl.state == TS_RUN || btl.state == TS_ARMED) {
            bench_tl_on = 0;
            btl.state = TS_STOP;
        }
        bench_say("OK stop", 0, 0);
        return;
    }
    if (bench_ieq(w, "save-test")) {
        bench_flash_write();
        bench_say(btl.flashes ? "OK save-test" : "ERR save-test: nothing written", 0, 0);
        return;
    }
    bench_err("unknown word");
}
