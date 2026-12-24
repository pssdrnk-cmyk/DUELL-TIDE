/* SPDX-License-Identifier: GPL-3.0-only */
/* The editor's SOUNDS (cmd 92; INFO tag 44 01 bit 3; EDITOR_PROTOCOL.md "b24: the sound numbers"): the numbers the unit SHOWS, "#7" and "U7" (upreset.c THE NUMBERS). A patch slot,
 * which every other command takes, is not one of them: it is where a sound is kept. An op byte first; a number is a v14, from 0:
 *   0 FACTORY  first        -> 0, first, count (16 at most, 0 past the end), total, per sound: engine, index (PRESET loads it), slot v14, category, star, name     sound #first + 1 and on
 *   1 OWN                   -> 1, first, save v14, room low, room high, n v14, n x slot v14     the slots of U1, U2 .. The first `save` of them can hold a saved sound at once; a new sound
 *                              takes the first free one from `first` on, then those before it, and passes over a slot whose room is full (low: the slots below 128, high: the others)
 *   2 PARTS                 -> 2, per part: kind (0 no number, 1 "#", 2 "U"), number v14        what the part plays, as the unit's own screens name it
 *   3 VALUES   sound        -> 3, sound, P_COUNT x v14     a factory sound's values (UP_GET gives the saved sound when one has its slot)
 * Another op, or an argument missing: the op alone. Nothing here changes the unit */
enum { ED_SOUNDS = 92 };
static int ed_sounds_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t i, k, e, fk, op;
    if (cmd != ED_SOUNDS)
        return 0;
    op = n ? a[0] : 127u;
    ed_b(op);
    if (op == 1u) {
        ed_b(OWN_FIRST); ed_v((int32_t)OWN_SAVE);
        ed_b(TIDE_PT_NOLD * PT_K); ed_b((PT_NCH - TIDE_PT_NOLD) * PT_K);
        ed_v((int32_t)UP_SLOTS);
        for (i = 0; i < UP_SLOTS; i++)
            ed_v(OWN_SLOT[i]);
    } else if (op == 2u) {
        for (i = 0; i < NSHOWN; i++) {
            k = slot_place(&trk[i]);
            ed_b(k == PL_NONE ? 0u : k < UP_SLOTS ? 2u : 1u);
            ed_v(k == PL_NONE ? 0 : (int32_t)(k < UP_SLOTS ? tab_at(OWN_SLOT, UP_SLOTS, k) : tab_at(DS_SHOW, DS_N, k - PL_FAC)));
        }
    } else if (n == 3u && (op == 0u || op == 3u)) {
        k = (uint32_t)ed_rv(a + 1);
        ed_v((int32_t)k);
        if (op == 3u) {
            int16_t v[EXT_P_LEN];
            if (k < DS_N && pl_fac(PL_FAC + DS_SHOW[k], &e, &fk)) {
                ds_values(e, fk, v);
                for (i = 0; i < P_COUNT; i++)
                    ed_v(v[i]);
            }
            return 1;
        }
        i = k >= DS_N ? 0u : DS_N - k < 16u ? DS_N - k : 16u;
        ed_b(i); ed_v((int32_t)DS_N);
        for (; i--; k++) {
            const uint32_t p = PL_FAC + DS_SHOW[k];
            (void)pl_fac(p, &e, &fk);
            ed_b(e); ed_b(fk);
            ed_v((int32_t)sl_place_of(ds_list_rank(e, fk)));
            ed_b(pl_cat(p)); ed_b((uint32_t)list_fav(p));
            ed_str(ds_name(e, fk), 12);
        }
    }
    return 1;
}
