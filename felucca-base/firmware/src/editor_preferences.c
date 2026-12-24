/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Optional device preferences, advertised in INFO. No preset format changes. The font weight
 * (ED_UI_FONT) does not exist: one weight; UI_SET of it answers rc 2 (not supported), UI_STATE 127. */
enum { ED_UI_PALETTE = 1, ED_UI_FONT = 2, ED_UI_MONITOR = 4, ED_UI_FAVORITES = 8 };
static uint32_t ed_ui_caps(void)
{
    uint32_t caps = ED_UI_PALETTE;
#ifdef FELUCCA_MONITOR
    caps |= ED_UI_MONITOR;
#endif
#ifdef FELUCCA_FAVORITES
    caps |= ED_UI_FAVORITES;
#endif
    return caps;
}
static void ed_u28(uint32_t n)
{
    for (uint32_t i = 0; i < 4; i++) ed_b((n >> (i * 7)) & 127u);
}
static void ed_ui_state(void)
{
    uint32_t sig = 0;
    ed_b(ed_ui_caps());
    ed_b(settings.palette);
    ed_b(127);                                         /* font: not supported */
#ifdef FELUCCA_MONITOR
    ed_b(settings.monitor);
#else
    ed_b(127);
#endif
#ifdef FELUCCA_FAVORITES
    ed_b(favorites.filter);
    sig = 2166136261u;
    for (uint32_t i = 0; i < sizeof favorites; i++)
        sig = (sig ^ ((const uint8_t *)&favorites)[i]) * 16777619u;
#else
    ed_b(127);
#endif
    ed_u28(sig);
    ed_u28(up_gen);
}
/* Writes use the same flash path as the panel. rc 3 means applied in RAM,
 * but not saved (absent flash or a failed write); rc 4 means queued until STOP.
 * Repeated unchanged writes
 * do not wear flash. */
static uint32_t ed_ui_save(void)
{
    settings_save();
#if FELUCCA_FLASH
    if (!flash_ok || persist_pending == 2u) return 3;
    if (persist_pending == 1u) return 4;
    if (palette_from_stored(persist_saved.palette) != settings.palette) return 3;
#ifdef FELUCCA_MONITOR
    if (persist_saved.monitor != settings.monitor) return 3;
#endif
#ifdef FELUCCA_FAVORITES
    if (memcmp(&persist_saved.favorites, &favorites, sizeof favorites)) return 3;
#endif
    return 0;
#else
    return 3;
#endif
}
static uint32_t ed_ui_set(const uint8_t *a, uint32_t n)
{
    if (n != 2u || a[0] > 3u) return 1;
    if (!(ed_ui_caps() & (1u << a[0]))) return 2;
    if (a[1] >= (a[0] == 0 ? NPALETTES : a[0] == 2 ? 3u : 2u)) return 1;
    switch (a[0]) {
    case 0:
        settings.palette = a[1]; palette_set(a[1]); break;
#ifdef FELUCCA_MONITOR
    case 2:
        fm1_irq_off();
        settings.monitor = a[1]; monitor_mode = a[1]; monitor_event.valid = 0;
        fm1_irq_on();
        break;
#endif
#ifdef FELUCCA_FAVORITES
    case 3:
        favorites.filter = a[1]; break;
#endif
    }
    ui_redraw();
    return ed_ui_save();
}
#ifdef FELUCCA_FAVORITES
/* the flags the editor asks for by row and index -> how many the row has: an engine's factory sounds; NENGINES the saved sounds in the bank's 128 slots, FAV_OWN_HI those in the slots
 * past them (index = slot - UP_BANK) */
static uint32_t ed_fav_n(uint32_t row) { return row == NENGINES ? UP_BANK : row == FAV_OWN_HI ? UP_SLOTS - UP_BANK : row < NENGINES ? ds_count(row) : 0u; }
/* .. slot k of row NENGINES that holds no saved sound: the flag is its factory sound's (an editor from before the U numbers stars a slot) */
static void ed_fav_at(uint32_t *row, uint32_t *k)
{
    uint32_t e, fk;
    if (*row == NENGINES && !up_used(*k) && sl_fac(*k, &e, &fk)) {
        *row = e;
        *k = fk;
    }
}
#endif
static int ed_ui_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    switch (cmd) {
    case ED_UI_STATE:
        ed_ui_state(); return 1;
    case ED_UI_SET:
        ed_b(ed_ui_set(a, n));
        ed_b(n ? a[0] : 127u); ed_b(n > 1u ? a[1] : 127u);
        ed_ui_state(); return 1;
    case ED_UI_PALETTES:
        ed_b(NPALETTES);
        for (uint32_t i = 0; i < NPALETTES; i++) ed_str(UI_PALETTES[i].name, 12);
        return 1;
    case ED_FAV_GET:
#ifdef FELUCCA_FAVORITES
        if (n == 4u) {
            int32_t start = ed_rv(a + 1);
            if (start >= 0 && a[3] && a[3] <= 32u && (uint32_t)start + a[3] <= ed_fav_n(a[0])) {
                ed_b(0); ed_b(a[0]); ed_v(start); ed_b(a[3]);
                for (uint32_t i = 0; i < a[3]; i++) {
                    uint32_t row = a[0], k = (uint32_t)start + i;
                    ed_fav_at(&row, &k);
                    ed_b(favorite_has(row, k));
                }
                return 1;
            }
        }
        ed_b(1);
#else
        ed_b(2);
#endif
        return 1;
    case ED_FAV_SET:
#ifdef FELUCCA_FAVORITES
        if (n == 4u && a[3] <= 1u) {
            int32_t preset = ed_rv(a + 1);
            if (preset >= 0 && (uint32_t)preset < ed_fav_n(a[0])) {
                uint32_t row = a[0], k = (uint32_t)preset;
                ed_fav_at(&row, &k);
                favorite_set(row, k, a[3]);
                ui_redraw();
                ed_b(ed_ui_save()); ed_b(a[0]); ed_v(preset); ed_b(a[3]);
                return 1;
            }
        }
        ed_b(1);
#else
        ed_b(2);
#endif
        return 1;
    default: return 0;
    }
}
