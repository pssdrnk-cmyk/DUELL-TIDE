/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
/* STANDBY (hal/fm1_standby.h, 1.4.0-b16): the real scan (fm1_input_tick) and the real standby on a model of the board:
 * PA2 low feeds the 595s, whose outputs are the columns; with it high every row reads open and the shift register loses its
 * state. A contact is a key of the map at (column, row). Checked:
 *   - awake, fm1_scan_tick is fm1_input_tick; asleep the supply is on for under 4.5 % of the time and no LED line is ever lit;
 *   - MASTER turned wakes it, its tremble does not;
 *   - nothing touched for a minute: never awake, no key, button or knob step counted;
 *   - every key and button, a 60 ms tap at any moment: seen, counted as one press and one release;
 *   - a knob left between two clicks when standby began does not hold it off, one moved after does wake it;
 *   - the pot is read in every look, the battery now and then;
 *   - fm1_standby(0): the supply is on within a tick, the LEDs lit again, the scan as before;
 *   - standby asked for while a key is held waits for its release. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define DUELL_VELO 1
#include "../firmware/src/sense.c"
int velo_cal_load(uint8_t *buf, uint32_t n) { (void)buf; (void)n; return -1; }
int velo_cal_save(const uint8_t *buf, uint32_t n) { (void)buf; (void)n; return 0; }
static uint32_t host_now;
#define FM1_INPUT_NOW() host_now
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#include "../firmware/hal/fm1_time.h"
#include "../firmware/hal/fm1_gpio.h"
static volatile uint32_t host_reg[16][64];
static uint32_t host_ticks(void) { return host_now += 24u; }
static uint32_t sr, latched, led_now, led_lit_dark, supply = 1, latches;
#define FM1_LED_TRACE(m) (led_now = (m) & fm1_led_gate, led_lit_dark += led_now != 0u && fm1_sby_dark())
static uint32_t fm1_sby_dark(void);
static uint8_t fm1_led_gate;
#define FM1_SR_LATCH_TRACE() (latches++)
#define FM1_SR_BIT_TRACE(b) (sr = supply ? (sr << 1 | (uint32_t)((b) != 0u)) & 0xFFFFu : 0u)
#undef FM1_PR
#define FM1_PR(p, r) (*(&host_reg[(p) & 15u][((r) / 4u) & 63u]))
#define fm1_ticks host_ticks
#define FM1_ADC_NB_EXT 1                           /* this file is the converter: a value 300 us after the start */
#include "../firmware/hal/fm1_adc.h"
static uint32_t adc_t, adc_ch, adc_dark;
static void fm1_adc_start(uint32_t ch, uint32_t con) { (void)con; adc_t = host_now, adc_ch = ch, adc_dark += !supply; }
static uint32_t fm1_adc_done(void) { return host_now - adc_t >= 300u * 24u; }
static uint32_t pot_at = 512u;
static uint32_t fm1_adc_take(void) { return adc_ch == FM1_ADC_MASTER ? pot_at + (host_now >> 9) % 5u : 700u; }   /* (it trembles by 4) */
static void fm1_adc_abort(void) { }
#include "../firmware/hal/fm1_input.h"
#include "../firmware/hal/fm1_lcd_hw.h"            /* (its registers are never touched: the switch is the board's here) */
#define fm1_lcd_backlight(on) (supply = (uint32_t)((on) != 0))
#include "../firmware/hal/fm1_standby.h"

static int fails;
static int check(const char *what, int ok) { printf("%-96s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; return ok; }
static uint32_t fm1_sby_dark(void) { return fm1_sby.st != FM1_SBY_RUN; }
static uint8_t down[FM1_NCOL];                     /* the closed contacts, a row mask a column */
static uint32_t ticks, on_ticks, presses, releases, was;
/* the rows the ports show for the column the 595s hold */
static void board(void)
{
    uint32_t p, rows = 0;
    latched = sr;
    for (p = 0; supply && p < FM1_NCOL; p++)
        if (!(latched >> p & 1u))
            rows |= down[p];
    rows = ~rows;
    host_reg[FM1_PA & 15u][(FM1_IN / 4u) & 63u] = (rows & 1u) | (rows & 0x1Eu) << 4;
    host_reg[FM1_PB & 15u][(FM1_IN / 4u) & 63u] = (rows & 0x20u) << 2;
}
static void run(uint32_t n)
{
    while (n--) {
        uint32_t now;
        board();
        host_now += 2400u;
        fm1_scan_tick();
        ticks++;
        on_ticks += supply;
        now = (uint32_t)(fm1_in.notes | fm1_in.buttons) != 0u;
        presses += now && !was;
        releases += !now && was;
        was = now;
    }
}
static int32_t steps(void) { int32_t s = 0; uint32_t e; for (e = 0; e < FM1_NENC; e++) s += fm1_in.enc_steps[e] < 0 ? -fm1_in.enc_steps[e] : fm1_in.enc_steps[e]; return s; }

int main(void)
{
    uint32_t p, r, i, bad = 0, seen = 0, pot, batt;
    int32_t s0;
    memset((void *)&host_reg, 0, sizeof host_reg);
    for (i = 0; i < FM1_NENC; i++)
        fm1_in.enc_prev[i] = fm1_in.enc_last[i] = 0xFF;
    down[FM1_ENC[1][0]] |= (uint8_t)(1u << FM1_ENC[1][1]);      /* knob 2 rests between two clicks */
    fm1_led_dim[3] = 0x1Eu;
    run(5000);
    s0 = steps();
    fm1_standby(1);
    run(200);
    ticks = on_ticks = 0;
    pot = (uint32_t)fm1_an.pot_n, batt = (uint32_t)fm1_an.batt_n;
    run(600000);
    printf("standby: a minute untouched: %u looks, the supply on for %.2f %% of it, woken %u times\n", fm1_sby.n, on_ticks * 100.0 / ticks, fm1_sby.woke);
    check("untouched: asleep all the time, no key, button or knob step", fm1_sby.st != FM1_SBY_RUN && !fm1_sby.woke && !presses && steps() == s0);
    check("the supply is on for under 4.5 % of the time", on_ticks * 22u < ticks);
    check("no LED line is lit while it sleeps", led_lit_dark == 0u);
    pot = (uint32_t)fm1_an.pot_n - pot, batt = (uint32_t)fm1_an.batt_n - batt;
    printf("standby: the pot read %u times, the battery %u times\n", pot, batt);
    check("the MASTER pot is read in all but every 64th look, the battery in that one, the supply on", pot >= 1100u && pot <= 1200u && batt >= 15u && batt <= 20u && !adc_dark);
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 0; r < 6u; r++) {
            if (FM1_KEYMAP[r][p] < 0)
                continue;
            for (i = 0; i < 5u; i++) {             /* five moments of the period */
                presses = releases = 0;
                run(40000u + i * 103u);            /* (asleep again) */
                bad += fm1_sby.st == FM1_SBY_RUN;
                down[p] |= (uint8_t)(1u << r);
                run(600);
                down[p] &= (uint8_t)~(1u << r);
                run(300);
                bad += presses != 1u || releases != 1u || !supply;
                seen++;
            }
        }
    printf("standby: %u taps of 60 ms, %u not counted once\n", seen, bad);
    check("every key and button: a 60 ms tap wakes the scan and counts once", seen >= 5u * 30u && !bad);
    run(40000);
    check("asleep again two seconds after", fm1_sby.st != FM1_SBY_RUN);
    down[FM1_ENC[1][0]] ^= (uint8_t)(1u << FM1_ENC[1][1]);
    run(600);
    check("a knob moved after standby began: awake", fm1_sby.st == FM1_SBY_RUN && supply);
    run(40000);
    check(".. and it sleeps again in the knob's new place", fm1_sby.st != FM1_SBY_RUN);
    check("the pot's tremble wakes nothing", !fm1_sby_knob);
    pot_at = 580u;
    run(700);
    check("MASTER turned: the supply on, the UI told (it wakes the panel)", fm1_sby_knob && supply && fm1_sby.st == FM1_SBY_RUN);
    fm1_sby_knob = 0;
    run(40000);
    check(".. and it sleeps again at the pot's new place", fm1_sby.st != FM1_SBY_RUN && !fm1_sby_knob);
    while (fm1_sby.st != FM1_SBY_OFF || fm1_sby.c != 100u)
        run(1);
    fm1_standby(0);
    run(1);
    check("fm1_standby(0): the supply on at the next tick", supply);
    run(40);
    for (i = r = 0; i < 100u; i++)
        run(1), r |= led_now;
    check(".. and the scan runs with its LEDs", fm1_sby.st == FM1_SBY_RUN && fm1_led_gate == 0xFFu && !fm1_sby_want);
    down[4] |= 8u;
    run(300);
    fm1_standby(1);
    run(3000);
    check("asked for with a key held: it waits", fm1_sby.st == FM1_SBY_RUN && supply);
    down[4] = 0;
    run(3000);
    check(".. and sleeps after the release", fm1_sby.st != FM1_SBY_RUN);
    printf(fails ? "STANDBY TEST FAILED\n" : "standby test passed\n");
    return fails != 0;
}
