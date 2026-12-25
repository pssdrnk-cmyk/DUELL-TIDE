/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Serial console on the CDC-ACM function (FELUCCA_CDC=1): read-only
 * diagnostics. Runs in the main loop (cdc_task); usb_poll moves the bytes.
 * The baud rate is ignored. Nothing here writes memory or flash; `uboot`
 * does what the SysEx soft key does. */
#define CON_LINE 64u

static struct {
    char line[CON_LINE];
    uint32_t len;
    uint8_t dtr_seen, stalled;   /* stalled: the host stopped reading, drop the rest of this reply */
} con;

static void con_putc(char c)
{
    uint32_t t0 = fm1_ms;
    while (co_w - co_r >= CO_N) {                      /* full: wait for usb_poll, briefly */
        if (!cdc.dtr || con.stalled || fm1_ms - t0 > 20u) {
            con.stalled = 1;
            return;
        }
        fm1_wdt_feed();
    }
    cdc_out[co_w % CO_N] = (uint8_t)c;
    RING_PUBLISH();
    co_w++;
}

static void con_puts(const char *s)
{
    while (*s)
        con_putc(*s++);
}

static void con_hex(uint32_t v, uint32_t digits)
{
    while (digits--)
        con_putc("0123456789ABCDEF"[(v >> (digits * 4u)) & 15u]);
}

static void con_dec(int32_t v)
{
    char b[12];
    uint32_t n = 0, u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0)
        con_putc('-');
    do
        b[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) != 0 && n < sizeof b);
    while (n)
        con_putc(b[--n]);
}

static void con_kv(const char *k, int32_t v)            /* "key value\r\n" */
{
    con_puts(k);
    con_putc(' ');
    con_dec(v);
    con_puts("\r\n");
}

static void con_kx(const char *k, uint32_t v)
{
    con_puts(k);
    con_puts(" 0x");
    con_hex(v, 8);
    con_puts("\r\n");
}

static uint32_t con_num(const char **p, int *ok)        /* decimal or 0x hex */
{
    const char *s = *p;
    uint32_t v = 0, base = 10, d, n = 0;
    while (*s == ' ')
        s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2, base = 16;
    for (;; s++, n++) {
        char c = *s;
        if (c >= '0' && c <= '9')
            d = (uint32_t)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f')
            d = (uint32_t)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F')
            d = (uint32_t)(c - 'A' + 10);
        else
            break;
        v = v * base + d;
    }
    *ok = n > 0;
    *p = s;
    return v;
}

static int con_word(const char **p, const char *w)       /* match a whole word */
{
    const char *s = *p;
    while (*s == ' ')
        s++;
    while (*w && *s == *w)
        s++, w++;
    if (*w || (*s && *s != ' '))
        return 0;
    *p = s;
    return 1;
}

static void con_memr(const char *p)
{
    int ok, ok2;
    uint32_t a = con_num(&p, &ok), n = con_num(&p, &ok2), i;
    if (!ok) {
        con_puts("usage: memr ADDR [LEN<=256]\r\n");
        return;
    }
    if (!ok2 || !n)
        n = 64;
    if (n > 256u)
        n = 256;
    if (!fm1_mem_readable(a, n)) {
        con_puts("only RAM 01C00000-01C80000 and XIP 02000000-02100000\r\n");
        return;
    }
    for (i = 0; i < n; i++) {
        if (i % 16u == 0) {
            con_hex(a + i, 8);
            con_putc(':');
        }
        con_putc(' ');
        con_hex(fm1_peek8(a + i), 2);
        if (i % 16u == 15u || i + 1u == n)
            con_puts("\r\n");
    }
}

#if FELUCCA_FLASH
static void con_flr(const char *p)                  /* flash read over SPI (no XIP decryption) */
{
    static uint8_t b[256];
    int ok, ok2;
    uint32_t a = con_num(&p, &ok), n = con_num(&p, &ok2), i;
    if (!ok || a < 0x93000u || a >= 0x100000u) {
        con_puts("usage: flr OFFSET [LEN<=256]   (0x93000..0xFFFFF)\r\n");
        return;
    }
    if (!ok2 || !n)
        n = 64;
    if (n > 256u)
        n = 256;
    if (a + n > 0x100000u)
        n = 0x100000u - a;
    if (!flash_ok || st_read(a, b, n)) {
        con_puts("flash not available\r\n");
        return;
    }
    for (i = 0; i < n; i++) {
        if (i % 16u == 0) {
            con_hex(a + i, 6);
            con_putc(':');
        }
        con_putc(' ');
        con_hex(b[i], 2);
        if (i % 16u == 15u || i + 1u == n)
            con_puts("\r\n");
    }
}
#endif

#if FELUCCA_UAC
static void con_uac(void)                              /* USB audio input: stream state and glitches */
{
    uint32_t p = uac.pkts, base = uac.r48 ? 48u : 44u;
    con_kv("uac_alt", uac.alt);
    con_kv("uac_hz", uac.r48 ? 48000 : 44100);      /* the rate the host set (SET_CUR; 44100 until it does) */
    con_kv("uac_rate_sets", (int32_t)uac.rate_sets);
    con_kv("uac_starts", (int32_t)uac.starts);
    con_kv("uac_pkts", (int32_t)p);
    con_kv("uac_rate_hz", p ? (int32_t)base * 1000 + (int32_t)(uac.frames - base * p) * 1000 / (int32_t)p : 0);   /* < 5 h */
    con_kv("uac_underruns", (int32_t)uac.underruns);
    con_kv("uac_overruns", (int32_t)uac.overruns);
    con_kv("uac_missed", (int32_t)uac.missed);
    con_kv("uac_stalls", (int32_t)uac.stalls);
    con_kv("uac_adj_up", (int32_t)uac.adj_up);
    con_kv("uac_adj_down", (int32_t)uac.adj_down);
    con_kv("uac_fill", (int32_t)uac.fill_min);
    con_kv("uac_fill_lo", uac.fill_lo == 0xFFFFFFFFu ? -1 : (int32_t)uac.fill_lo);
    con_kv("uac_fill_hi", (int32_t)uac.fill_hi);
}
#endif

static void con_status(void)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    con_puts(FELUCCA_VERSION);
    con_puts("\r\n");
    con_kv("uptime_ms", (int32_t)fm1_ms);
    con_kv("cpu_pct", (int32_t)(song.cpu_q8 * 100u / 256u));
    con_kv("audio_max_us", (int32_t)felucca_dbg.max_us);
    con_kv("audio_late", (int32_t)felucca_dbg.late);
    con_kv("voices_shed", (int32_t)shed_count);
    con_kv("fx_light", (int32_t)ovl_lite);             /* (the overload guard engaged now, and how often since power-on) */
    con_kv("fx_light_count", (int32_t)ovl_count);
    con_kv("voices_given_up", (int32_t)voice_kills);
    con_kv("track", (int32_t)song.sel + 1);
    con_kv("batt_raw", song.batt_raw);
    con_puts("engine ");
    con_puts(eng_shown(e->name));
    con_puts("\r\n");
    con_puts("preset ");
    con_puts(ds_name(TSEL->eng_req % NENGINES, TSEL->preset));   /* (DUELL: the factory sound, sounds.c) */
    con_puts("\r\n");
    con_kv("bpm", song.g[G_BPM]);
    con_kv("playing", song.playing);
    con_kv("boots", (int32_t)felucca_dbg.boots);
    con_kv("usb_resets", (int32_t)usb.resets);
    con_kv("usb_sof", (int32_t)usb.sof_seen);
    con_kv("usb_suspends", (int32_t)usb.suspends);
    con_kv("usb_retries", (int32_t)usb.retries);
    con_kv("usb_frame", (int32_t)usb.frame);
    con_kv("usb_frame_stalls", (int32_t)usb.frame_stalls);
    con_kv("usb_max_gap_polls", (int32_t)usb.max_gap);
    con_kv("midi_rx_pkts", (int32_t)usb.rx_pkts);
    con_kv("midi_tx_pkts", (int32_t)usb.tx_pkts);
#if FELUCCA_UAC
    con_uac();
#endif
    con_kv("uart_enabled", FELUCCA_UART);
#if FELUCCA_UART
    con_kv("uart_rx_bytes", (int32_t)um.bytes);
    con_kv("uart_rx_msgs", (int32_t)um.msgs);
    con_kv("uart_rx_drops", (int32_t)um.drops);
#endif
#if FELUCCA_FLASH
    con_kv("flash", flash_ok);
#endif
}

static void con_dbg(void)
{
    const uint32_t *w = (const uint32_t *)&felucca_dbg;
    static const char *const NAMES[] = {"magic", "halves", "max_us", "nested", "in_audio", "late",
                                        "timer_irqs", "ui_frames", "last_us", "cpu_q8", "boots",
                                        "stage", "page", "home", "prev_stage", "prev_page",
                                        "prev_home", "prev_rst", "prev_frames"};
    uint32_t i;
    for (i = 0; i < sizeof NAMES / sizeof NAMES[0] && i < sizeof felucca_dbg / 4u; i++)
        con_kx(NAMES[i], w[i]);
#if FELUCCA_UAC
    con_uac();
#endif
}

/* input scan (hal/fm1_input.h fm1_in_stat) since the last `inp`, then cleared: tick gaps (= LED
 * on-time of a column), per-column LED share in 1/1000, the tick cost, the dim pulse (its average width and the
 * bits of the 595 shift it spans), encoder transitions */
static void con_inp(void)
{
    static uint32_t t_last;
    uint32_t now = fm1_ticks(), win = now - t_last, i, k;
    uint32_t win_us = win / FM1_TICKS_PER_US;
    t_last = now;
    con_kv("window_ms", (int32_t)(win_us / 1000u));
    con_kv("ticks_per_s", (int32_t)(win_us >= 1000u ? fm1_in_stat.ticks * 1000u / (win_us / 1000u) : 0u));
    con_kv("gap_max_us", (int32_t)(fm1_in_stat.gap_max / FM1_TICKS_PER_US));
    con_puts("gap_hist <.15 .3 .6 1.2 2.4 4.8 9.6 more ms:");
    for (i = 0; i < FM1_GAP_BINS; i++) {
        con_putc(' ');
        con_dec((int32_t)fm1_in_stat.gap_hist[i]);
    }
    con_puts("\r\n");
    con_kv("tick_cost_avg_ns", (int32_t)(fm1_in_stat.ticks ? fm1_in_stat.cost_sum / fm1_in_stat.ticks * 1000u / FM1_TICKS_PER_US : 0u));
    con_kv("tick_cost_max_us", (int32_t)(fm1_in_stat.cost_max / FM1_TICKS_PER_US));
    con_kv("tick_cpu_permille", (int32_t)(win >= 1000u ? fm1_in_stat.cost_sum / (win / 1000u) : 0u));
    con_kv("dim_pulse_ns", (int32_t)(fm1_in_stat.dim_n ? fm1_in_stat.dim_sum / fm1_in_stat.dim_n * 1000u / FM1_TICKS_PER_US : 0u));
    con_kv("dim_bits", (int32_t)fm1__dim_k);
    con_puts("led_on_permille:");
    for (i = 0; i < FM1_NCOL; i++) {
        con_putc(' ');
        con_dec((int32_t)(win >= 1000u ? fm1_in_stat.on[i] / (win / 1000u) : 0u));
    }
    con_puts("\r\nled_on_max_us:");
    for (i = 0; i < FM1_NCOL; i++) {
        con_putc(' ');
        con_dec((int32_t)(fm1_in_stat.on_max[i] / FM1_TICKS_PER_US));
    }
    con_puts("\r\nenc moves/lost/detent state:");
    for (k = 0; k < FM1_NENC; k++) {
        con_putc(' ');
        con_dec((int32_t)fm1_in_stat.enc_moves[k]);
        con_putc('/');
        con_dec((int32_t)fm1_in_stat.enc_lost[k]);
        con_putc('/');
        con_dec(fm1_in.enc_rest[k]);
    }
    con_puts("\r\n");
    {   /* note keys, from the first scan that saw the contact (us): debounced press, note-on, DAC out */
        uint32_t n = fm1_in_stat.press_n, m = fm1_in_stat.kb_n;
        con_kv("key_presses", (int32_t)n);
        con_kv("key_press_avg_us", (int32_t)(n ? fm1_in_stat.press_sum / n / FM1_TICKS_PER_US : 0u));
        con_kv("key_press_max_us", (int32_t)(fm1_in_stat.press_max / FM1_TICKS_PER_US));
        con_kv("key_notes", (int32_t)m);
        con_kv("key_noteon_avg_us", (int32_t)(m ? fm1_in_stat.kb_sum / m / FM1_TICKS_PER_US : 0u));
        con_kv("key_noteon_max_us", (int32_t)(fm1_in_stat.kb_max / FM1_TICKS_PER_US));
        con_kv("key_dac_avg_us", (int32_t)(m ? fm1_in_stat.dac_sum / m / FM1_TICKS_PER_US : 0u));
        con_kv("key_dac_max_us", (int32_t)(fm1_in_stat.dac_max / FM1_TICKS_PER_US));
    }
    con_kv("timer_irqs", (int32_t)felucca_dbg.timer_irqs);
    con_kv("nested", (int32_t)felucca_dbg.nested);
    {
        uint32_t k2 = fm1__lock();
        memset((void *)&fm1_in_stat.gap_max, 0, sizeof fm1_in_stat - sizeof fm1_in_stat.last);
        fm1__unlock(k2);
    }
}

static void con_crash(void)
{
    if (fm1_crash.magic != FM1_CRASH_MAGIC) {
        con_puts("no crash record\r\n");
        return;
    }
    con_kv("count", (int32_t)fm1_crash.count);
    con_kx("vec", fm1_crash.vec);
    con_kx("pc", fm1_crash.pc);
    con_kx("rets", fm1_crash.rets);
    con_kx("emu", fm1_crash.emu);
    con_kx("sp", fm1_crash.sp);
    con_kx("psr", fm1_crash.psr);
    con_kv("uptime_ms", (int32_t)fm1_crash.uptime_ms);
    con_kv("early", (int32_t)fm1_crash.early);
}

static void con_params(void)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        con_dec((int32_t)i);
        con_putc('=');
        con_dec(TSEL->p[i]);
        con_puts(i % 8u == 7u || i + 1u == P_COUNT ? "\r\n" : " ");
    }
}

#if DUELL_TEST_MODE
static void project_load(uint32_t slot);
static uint32_t project_cur_slot(void);
static void con_mload(const char *p)                   /* (probe) mload N: load factory multi N (1..16) as the MULTI page does */
{
    int32_t n = 0;
    while (*p == ' ')
        p++;
    while (*p >= '0' && *p <= '9')
        n = n * 10 + (*p++ - '0');
    if (n < 1 || n > (int32_t)MU_SHOWN) {
        con_puts(MU_SHOWN > 16u ? "mload 1..18\r\n" : "mload 1..16\r\n");
        return;
    }
    project_load((uint32_t)(n - 1));
    con_kv("multi", (int32_t)project_cur_slot() + 1);
}
static void con_pload(const char *p)                   /* (probe) pload N: part 1 loads sound #N (1..), as a PROGRAM CHANGE on its channel would outside LAYER (midi_control.c midi_pc's queue) */
{
    int32_t n = 0;
    uint32_t w = pcq_w, prog, bank;
    while (*p == ' ')
        p++;
    while (*p >= '0' && *p <= '9')
        n = n * 10 + (*p++ - '0');
    if (n < 1 || n > 256 || (uint8_t)(w - pcq_r) >= PCQ_N) {
        con_puts("pload 1..\r\n");
        return;
    }
    bank = n > 128 ? 2u : 0u;
    prog = n > 128 ? (uint32_t)n - 129u : (uint32_t)n - 1u;
    pcq_buf[w % PCQ_N] = 0u | prog << 8 | bank << 16;
    pcq_w = (uint8_t)(w + 1u);
    con_kv("pload", n);
}
static void con_ncap(const char *p)                    /* (probe) ncap N: N notes a part whatever the NOTES budget says (under the engine's own cap); ncap 0: the budget again. The reply comes before the main loop's next pass sets them */
{
    int32_t n = 0;
    while (*p == ' ')
        p++;
    while (*p >= '0' && *p <= '9')
        n = n * 10 + (*p++ - '0');
    nc_force = (uint8_t)(n > (int32_t)NOTES_MAX ? (int32_t)NOTES_MAX : n);
    con_kv("ncap", nc_force);
}
#if TCB_ON
/* TIDE K4 (twocore_run.c tcb_*): `k4` prints the reverb job's figures since the last `k4 clr` (or power-on); `k4 0` / `k4 1` keep the reverb on core 0 / let core 1
 * take it again (the A/B of the unit sweep: jam/measure/cpu_multis.py --k4); `k4 clr` asks the audio interrupt to clear the figures at its next block. Times in us:
 * core 1's reverb run, what core 0 waited for it, and core 0's whole bus stage (fx_buses, with that wait), each the mean and the longest */
static uint32_t con_us(uint64_t sum, uint32_t n) { return n ? (uint32_t)(sum / n) / TC_TICKS_PER_US : 0u; }
static void con_k4(const char *p)
{
    tcb_stat_t s;
    if (con_word(&p, "0")) {
        tcb.off = 1;
    } else if (con_word(&p, "1")) {
        tcb.off = 0;
    } else if (con_word(&p, "clr")) {
        tcb.sclr = 1;
        con_puts("k4 clr\r\n");
        return;
    }
    fm1_irq_off();
    s = tcbs;
    fm1_irq_on();
    con_kv("k4_on", (int32_t)!tcb.off);
    con_kv("k4_posted", (int32_t)s.posted);
    con_kv("k4_in_time", (int32_t)s.in_time);
    con_kv("k4_late", (int32_t)s.late);
    con_kv("k4_vlate", (int32_t)s.vlate);
    con_kv("k4_silent", (int32_t)s.silent);
    con_kv("k4_refused", (int32_t)s.refused);
    con_kv("k4_nofit", (int32_t)s.nofit);
    con_kv("k4_off_blocks", (int32_t)s.off);
    con_kv("k4_c1_rev_avg_us", (int32_t)con_us(s.rt_sum, s.nm));
    con_kv("k4_c1_rev_max_us", (int32_t)(s.rt_max / TC_TICKS_PER_US));
    con_kv("k4_c0_wait_avg_us", (int32_t)con_us(s.wt_sum, s.nm));
    con_kv("k4_c0_wait_max_us", (int32_t)(s.wt_max / TC_TICKS_PER_US));
    con_kv("k4_c0_bus_avg_us", (int32_t)con_us(s.c0_sum, s.c0_n));
    con_kv("k4_c0_bus_max_us", (int32_t)(s.c0_max / TC_TICKS_PER_US));
    con_kv("k4_c0_bus_blocks", (int32_t)s.c0_n);
}
#endif
static void con_cpu(void)                              /* (probe) cpu: the longest half since the last `cpu` (us: render, and elapsed = what the DMA deadline saw) and the DMA periods missed since power-on; reads the snapshot, clears nothing of anybody else's (K2) */
{
    uint32_t pk, el = cpu_win_take(CPU_W_CON);
    pk = cpu_wpk_con;
    cpu_wpk_con = 0;
    con_kv("cpu_pk_us", (int32_t)pk);
    con_kv("cpu_el_pk_us", (int32_t)el);               /* (the render time plus the nested TIMER5 / USB work: what the half's deadline saw) */
    con_kv("cpu_budget_us", (int32_t)CPU_BUDGET_US);
    con_kv("cpu_miss", (int32_t)cpu_snap.miss);
    con_kv("cpu_sum_us", (int32_t)cpu_snap.sum);
    con_kv("cpu_n", (int32_t)cpu_snap.n);
    con_kv("shed", (int32_t)shed_count);               /* (voices faded because a half ran late, since power-on: audio.c) */
#if AUDIO_RING
    con_kv("ring_debt_pk_us", (int32_t)(ring_debt_pk / FM1_TICKS_PER_US));   /* (the latest an interrupt entered since the last `cpu`: the ring's slack used; a whole half is a miss) */
    ring_debt_pk = 0;
#endif
    {                                                  /* (the ease ladder's level now, and how often each level was entered since power-on: ease_n1 .. ease_n5; audio.c ease_step) */
        char k[] = "ease_n1";
        uint32_t l;
        con_kv("ease", (int32_t)ease);
        for (l = 0; l < EASE_MAX; l++) {
            k[6] = (char)('1' + l);
            con_kv(k, (int32_t)ease_n[l]);
        }
    }
#if DUELL_PROBE_STAGES
    {
        extern volatile uint32_t prb_stage_pk[10];
        uint32_t st[6], k;
        fm1_irq_off();
        for (k = 0; k < 6u; k++) st[k] = prb_stage_pk[k], prb_stage_pk[k] = 0;
        fm1_irq_on();
        con_kv("st_morph_us", (int32_t)(st[0] / 24u));
        con_kv("st_part1_us", (int32_t)(st[1] / 24u));
        con_kv("st_part2wait_us", (int32_t)(st[2] / 24u));
        con_kv("st_xblock_us", (int32_t)(st[3] / 24u));
        con_kv("st_voices1_us", (int32_t)(st[4] / 24u));
        con_kv("st_budget_us", (int32_t)(st[5] / 24u));    /* the budget's figures the deadline works out at a half's block 0, longest in the interval */
    }
#endif
    {                                                  /* (what the glide is doing at this moment, to be sure the probe saw the stages it means to: voices sounding, the FM6 bridge on, the valley's depth, the wash/breath movement) */
        uint32_t k, i, nv;
        for (k = 0; k < 2u; k++) {
            for (i = 0, nv = 0; i < NVOICE; i++)
                nv += trk[k].v[i].active != 0;
            con_kv(k ? "voices1" : "voices0", (int32_t)nv);
            con_kv(k ? "notes1" : "notes0", (int32_t)bnotes[k]);
            con_kv(k ? "fm6_bridge1" : "fm6_bridge0", (int32_t)fm6_xt[k].on);
            con_kv(k ? "valley1" : "valley0", (int32_t)mxs[k].d);
            con_kv(k ? "motion1" : "motion0", (int32_t)mxs[k].motion);
#if DUELL_PROBE_STAGES
            con_kv(k ? "bnotes1" : "bnotes0", (int32_t)bnotes[k]);
            con_kv(k ? "bdmv1" : "bdmv0", (int32_t)bd_mv[k]);
            con_kv(k ? "need1" : "need0", (int32_t)mxs[k].need);
            con_kv(k ? "fader1" : "fader0", (int32_t)mph[k].fader);
#endif
        }
    }
}
#endif

#if DUELL_TEST_MODE
static void con_glide(const char *p)                   /* (probe) glide M [T]: M 1 = the TIDE page's K1 twist with MODE BACK AND FORTH (LOOP): launch towards B on the selected part's morph target, PLAY starts
                                                        * with it (glide_launch); M 0 = stop it where it is; T (0..6) = the trip's TIME index (1 .. 64 bars, default: as set). No reply but the state: glide running to */
{
    int32_t m = -1, t = -1;
    while (*p == ' ')
        p++;
    if (*p >= '0' && *p <= '9')
        m = *p++ - '0';
    while (*p == ' ')
        p++;
    if (*p >= '0' && *p <= '9')
        t = *p - '0';
    if (m == 1) {
        if (t >= 0 && t < (int32_t)GLIDE_TIMES)
            gl.time = (uint8_t)t;
        gl.mode = GM_LOOP;
        if (!glide_running())
            glide_launch(1u, morph_mask(song.sel), song.sel);
    } else if (m == 0) {
        glide_stop();
    } else {
        con_puts("glide 0|1 [TIME 0..6]\r\n");
        return;
    }
    con_kv("glide", glide_running() ? 1 : 0);
    con_kv("glide_mode", (int32_t)gl.mode);
    con_kv("glide_time", (int32_t)gl.time);
    con_kv("playing", song.playing ? 1 : 0);
}
/* wroll (test mode, TIDE): a WILD roll of End B of the selected part at AMOUNT 100, so a following `glide 1` moves the part EQ's gains (the EQ is a WILD-only
 * morph target) and eq_design runs from the flash during the glide: the sweep's EQ scene. SMART is set back on after the roll */
static void con_wroll(void)
{
    uint32_t m = 1u << song.sel, smart = !(morph.cfg & MC_WILD);
    morph_do(MQ_SMART, m, 0u);
    morph_do(MQ_AMOUNT, m, 100u);
    morph_do(MQ_ROLL, m, 1u);
    morph_do(MQ_SMART, m, smart);
    con_kv("wroll", (int32_t)song.sel);
}
#endif

static void con_exec(const char *p)
{
    if (con_word(&p, "help") || con_word(&p, "?"))
        con_puts("status  dbg  inp  crash  params  memr ADDR [LEN]  flr OFF [LEN]  uboot yes\r\n");
    else if (con_word(&p, "status"))
        con_status();
    else if (con_word(&p, "dbg"))
        con_dbg();
    else if (con_word(&p, "crash"))
        con_crash();
    else if (con_word(&p, "inp"))
        con_inp();
    else if (con_word(&p, "params"))
        con_params();
    else if (con_word(&p, "memr"))
        con_memr(p);
#if FELUCCA_FLASH
    else if (con_word(&p, "flr"))
        con_flr(p);
#endif
#if DUELL_VELO_CAPTURE
    else if (con_word(&p, "velocap"))
        velocap_con(p);                                /* (the velocity capture build: velocap.c; default OFF) */
#endif
#if DUELL_BENCH
    else if (con_word(&p, "bench"))
        bench_con(p);                                  /* (bench builds only: src/bench_con.c, the bench suite's words) */
#endif
#if DUELL_TEST_MODE
    else if (con_word(&p, "mload"))
        con_mload(p);
    else if (con_word(&p, "pload"))
        con_pload(p);
    else if (con_word(&p, "ncap"))
        con_ncap(p);
    else if (con_word(&p, "cpu"))
        con_cpu();
#if TCB_ON
    else if (con_word(&p, "k4"))
        con_k4(p);
#endif
    else if (con_word(&p, "glide"))
        con_glide(p);
    else if (con_word(&p, "wroll"))
        con_wroll();
#endif
    else if (con_word(&p, "uboot")) {
        if (con_word(&p, "yes")) {
            con_puts("entering UBOOT\r\n");
            usb.uboot_req = 1;                         /* main loop: same path as the SysEx key */
        } else {
            con_puts("type 'uboot yes'\r\n");
        }
    } else if (*p)
        con_puts("? (help)\r\n");
}

static void cdc_task(void)                              /* main loop */
{
    if (cdc.dtr && !con.dtr_seen) {
        con_puts("\r\n");
        con_puts(FELUCCA_VERSION);
        con_puts(" console - 'help'\r\n> ");
    }
    con.dtr_seen = cdc.dtr;
    while (ci_r != ci_w) {
        char c;
        RING_PUBLISH();                                /* usb_poll (producer) can preempt us */
        c = (char)cdc_in[ci_r % CI_N];
        RING_PUBLISH();
        ci_r++;
        if (c == '\r' || c == '\n') {
            if (c == '\n' && con.len == 0)
                continue;                              /* the LF of a CR LF */
            con_puts("\r\n");
            con.line[con.len] = 0;
            con.stalled = 0;
            con_exec(con.line);
            con.len = 0;
            con_puts("> ");
        } else if (c == 0x7F || c == 0x08) {
            if (con.len) {
                con.len--;
                con_puts("\b \b");
            }
        } else if (c >= ' ' && c < 0x7F && con.len + 1u < CON_LINE) {
            con.line[con.len++] = c;
            con_putc(c);
        }
    }
}
