/* SPDX-License-Identifier: GPL-3.0-only */
/* Every page of every family on every engine, and the QUICK layers, drawn once on the host's stub display (host_tests.sh pages). A run-only pass: it fails when a page does not build,
 * crashes or never returns; what the screens show is checked by the other UI tests (pages_test.c, ui_test.c, ui_render.c). */
#define UI_TEST_NO_MAIN 1
#include <stdlib.h>
#include "ui_test.c"

int main(void)
{
    uint32_t e, i, l, ne = 0, n = 0;
    static const uint8_t LY[] = {B_GLO, B_SCL, B_EDIT, B_LFO, B_ENV, B_ARP};
    for (e = 0; e < NENGINES; e++) {
        if (!eng_ok(e))
            continue;
        ne++;
        for (i = 0; i < NPAGES; i++) {
            ui_power_on();
            song.sel = 0;
            set_engine_of(TSEL, e);
            go_main_to(HP_MORPH);
            frames(64);
            if (!page_visible(i))
                continue;
            ui.page = (uint8_t)i;
            page_entered();
            frames(160);
            n++;
        }
        for (l = 0; l < NELEM(LY); l++) {
            ui_power_on();
            song.sel = 0;
            set_engine_of(TSEL, e);
            go_main_to(HP_MORPH);
            frames(64);
            btn_down(LY[l]);
            frames(480);
            btn_up(LY[l]);
            frames(64);
            n++;
        }
    }
    printf("pages: %u pages and QUICK layers drawn on %u engines\n", (unsigned)n, (unsigned)ne);
    return 0;
}
