/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 DUELL contributors */
/* STANDBY (MENU > SCREEN OFF): the panel asleep, its backlight and every LED dark, the sound and MIDI going on.
 *
 * PA2 (hal/fm1_lcd_hw.h, active low) switches one supply for the backlight, the LEDs and the two 595s that select the key matrix's
 * columns: with it off no key, button or knob reads (Quixotic7's ChoralRoot found that on the unit, docs/BOOT-SAFETY.md there), so a
 * screen off that only switched it off could not be woken. Here it is off, and every FM1_SBY_PERIOD ticks it comes on for one look at
 * the whole matrix, the LEDs kept dark: settle, one frame, off. Anything that reads otherwise than when standby began (a key, a button,
 * a knob between two clicks) leaves the supply on and the ordinary scan running for FM1_SBY_HOLD, whose debounce then decides what it
 * was; the UI wakes the panel as before (ui.c scr_input) or, if it was nothing, standby goes on after the hold.
 * The MASTER pot is read once in every look (its converter slot is in the scan), the battery in every 64th. Turned, it wakes the panel (fm1_sby_knob, ui.c scr_input):
 * it does not hang on the supply, so there is always one control that brings the screen back.
 *
 *   fm1_standby(want)     main loop: the panel sleeps (1), or must show (0: the supply is on again within one tick, the keys read
 *                         after the settle time)
 *   fm1_scan_tick()       TIMER5, in the place of fm1_input_tick()
 */
#pragma once
#include <stdint.h>
#include "fm1_input.h"
#include "fm1_lcd_hw.h"

#ifndef FM1_SBY_SETTLE
#define FM1_SBY_SETTLE 10u               /* ticks of 100 us from the supply on to the first column (the pink unit, 24 December: no false contact from 100 us up, none in 765 looks at this;
                                          * a key that is down could not be tried by wire, so ten times that, and the MASTER pot below, which reads without the supply) */
#endif
#define FM1_SBY_PERIOD 500u              /* off for 50 ms: a tap is longer; the backlight then has ~4 % of its light, behind a black panel */
#define FM1_SBY_LOOK (FM1_NCOL + 1u)     /* one frame, and the tick that selects its first column */
#define FM1_SBY_HOLD 20000u              /* 2 s */
#define FM1_SBY_POT 40                   /* MASTER turned this far (of 1023; at rest it moves by 2 or 3) wakes the panel too */

enum { FM1_SBY_RUN, FM1_SBY_OFF, FM1_SBY_UP, FM1_SBY_SCAN };
static volatile uint8_t fm1_sby_want, fm1_sby_knob;   /* knob: MASTER was turned in standby (the UI clears it) */
static struct {
    uint8_t st, looks, base[FM1_NCOL];
    uint16_t c, hold;
    int16_t pot;
    uint32_t n, woke;                    /* looks taken, looks that saw something */
} fm1_sby;
static uint32_t fm1_sby_settle = FM1_SBY_SETTLE;

static void fm1_standby(uint32_t want) { fm1_sby_want = (uint8_t)want; }

static void fm1__sby_off(void)           /* the supply off, nothing of the scan left half way */
{
#if DUELL_VELO
    if (fm1_an.busy) {
        fm1_adc_abort();
        fm1_an.busy = 0;
        if (fm1_an.pin)
            fm1__an_undrive(fm1_an.pin);
        fm1_an.pin = 0;
    }
#endif
    fm1__led_lines(0);
    fm1_lcd_backlight(0);
    fm1_sby.st = FM1_SBY_OFF;
    fm1_sby.c = 0;
}

static __attribute__((noinline)) void fm1__sby_tick(void)
{
    uint32_t i, moved = 0;
    if (fm1_sby.st == FM1_SBY_RUN) {
        fm1_input_tick();
        if (fm1_sby.hold) {
            fm1_sby.hold--;
            return;
        }
        if (!fm1_sby_want || fm1__tick_col || fm1_in.notes || fm1_in.buttons)   /* (a whole frame read, nothing held) */
            return;
        for (i = 0; i < FM1_NCOL; i++)
            fm1_sby.base[i] = fm1_in.raw[i];
#if DUELL_VELO
        fm1_sby.pot = fm1_an.pot;
#endif
        fm1_led_gate = 0;
        fm1__sby_off();
        return;
    }
    if (fm1_sby.st == FM1_SBY_OFF) {
        if (fm1_sby_want && ++fm1_sby.c < FM1_SBY_PERIOD)
            return;
        fm1_lcd_backlight(1);
        fm1_sby.st = FM1_SBY_UP;
        fm1_sby.c = 0;
        return;
    }
    if (fm1_sby.st == FM1_SBY_UP) {
        if (++fm1_sby.c < fm1_sby_settle)
            return;
        fm1__sr_word(0xFFFFu ^ (1u << (FM1_NCOL - 1u)));   /* the last column, as the tick before a frame leaves it (the 595s come up with anything) */
        fm1__tick_col = (uint8_t)(FM1_NCOL - 1u);
#if DUELL_VELO
        fm1_an.par = 0;                                  /* the frame that starts next has the pot in its first slot, or the battery */
        fm1_an.fc = (fm1_an.fc | (SC_POT_EVERY - 1u)) + ((++fm1_sby.looks & 63u) ? 1u : 3u);
        fm1_an.batt_due = !(fm1_sby.looks & 63u);
#endif
        fm1_sby.st = FM1_SBY_SCAN;
        fm1_sby.c = 0;
        return;
    }
    fm1_input_tick();
    if (++fm1_sby.c < FM1_SBY_LOOK)
        return;
    fm1_sby.n++;
    for (i = 0; i < FM1_NCOL; i++)
        moved |= (uint32_t)(fm1_in.raw[i] ^ fm1_sby.base[i]);
#if DUELL_VELO
    if (fm1_an.pot - fm1_sby.pot > FM1_SBY_POT || fm1_sby.pot - fm1_an.pot > FM1_SBY_POT)
        moved = fm1_sby_knob = 1;
#endif
    if (!moved && fm1_sby_want) {
        fm1__sby_off();
        return;
    }
    fm1_sby.woke += moved != 0u;
    fm1_sby.hold = moved ? FM1_SBY_HOLD : 0u;
    fm1_led_gate = 0xFFu;
    fm1_sby.st = FM1_SBY_RUN;
}
static inline void fm1_scan_tick(void)
{
    if (fm1_sby_want | fm1_sby.st)
        fm1__sby_tick();
    else
        fm1_input_tick();
}
