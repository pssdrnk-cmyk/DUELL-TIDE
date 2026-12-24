/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* b27: PHYS plays as many notes as its MODEL has room for (eng_phys.c phys_cap): MODAL and MEMB 8, STRNG 5, SYMP 3, UNISON 3 on all.
 *   CAP     the note number of the voice allocator and of the NOTES budget is that number
 *   SOUND   ten keys at once: that many voices sound, each from a slot of its own
 *   SLOTS   the slots lie inside the part's memory and do not overlap: a voice's render writes its own slot only; the voice past the last has none
 *   SWITCH  MODEL turned under held notes, there and back: no voice goes on with a state another model wrote over, the output stays in range
 *   phys_poly_test hash prints a hash of every PHYS factory sound, one key and three keys held for 2 s and let go (to compare two builds: up to three notes nothing changes)
 * Build: host_tests.sh, name physpoly */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
#include "ui_test.c"

static int pbad;
static void pcheck(const char *what, int ok)
{
    printf("physpoly: %-120s %s\n", what, ok ? "ok" : "FAIL");
    pbad += !ok;
}
static void boot(void) { ui_power_on(); multi_boot(); frame(); song.master_q12 = 2048; }
static uint32_t run(uint32_t blocks, int32_t *peak)
{
    uint32_t h = 2166136261u, b, i;
    int32_t o[2 * CTL];
    for (b = 0; b < blocks; b++) {
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            h = (h ^ (uint32_t)o[i]) * 16777619u;
            if (peak && abs(o[i]) > *peak)
                *peak = abs(o[i]);
        }
    }
    return h;
}
#define BLK(ms) ((ms) * 44100u / 1000u / CTL)
static void hashes(void)
{
    static const uint8_t K[3] = {60, 64, 67};
    uint32_t i, n, k;
    for (i = 0; i < UP_BANK; i++) {
        if (i >= UP_USER0 && i < UP_USER0 + 4u)
            continue;
        for (n = 1; n <= 3u; n += 2u) {
            boot();
            pc_recall(0, i, 0);
            if (ENGINES[eng_idx(trk[0].eng_req)] != &ENG_PHYS)
                break;
            run(40, 0);
            frame();
            for (k = 0; k < n; k++)
                trk_note_on(&trk[0], K[k], 100);
            printf("sound %3u model %d keys %u: %08x", i, trk[0].p[P_E0], n, run(BLK(2000u), 0));
            for (k = 0; k < n; k++)
                trk_note_off(&trk[0], K[k]);
            printf(" %08x\n", run(BLK(1000u), 0));
        }
    }
}
#ifdef PHYS_UNI
static const uint32_t WANT[PM_COUNT] = {8, 5, 8, 3};
static track_t *setup(uint32_t md)
{
    track_t *t = &trk[0];
    uint32_t i;
    boot();
    for (i = 0; i < UP_BANK; i++) {
        pc_recall(0, i, 0);
        if (ENGINES[eng_idx(t->eng_req)] == &ENG_PHYS && t->p[P_VOICE] == V_POLY)
            break;
    }
    run(40, 0);
    t->p[P_E0] = (int16_t)md;
    t->p[P_AMODE] = 0;
    t->p[P_SUS] = 127, t->p[P_E3] = 100, t->p[P_REL] = 90;
    frame();
    bnotes[0] = bnotes1[0] = NVOICE;                      /* (the budget held open: this is about the engine's own number) */
    return t;
}
static uint32_t sounding(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].stage != 4u;
    return n;
}
static void keys(track_t *t, uint32_t n)
{
    uint32_t k;
    for (k = 0; k < n; k++) {
        trk_note_on(t, 48u + 3u * k, 100);
        run(4, 0);                                        /* (the note starts are spread over blocks: vs_block) */
    }
}
static uint8_t snap[ENG_MEM_PART];
int main(int argc, char **argv)
{
    static const char *const MN[PM_COUNT] = {"MODAL", "STRNG", "MEMB", "SYMP"};
    uint32_t md, i;
    char s[160];
    if (argc > 1 && !strcmp(argv[1], "hash")) {
        hashes();
        return 0;
    }
    for (md = 0; md < PM_COUNT; md++) {
        track_t *t = setup(md);
        phys_head_t *h = (phys_head_t *)ENG_MEM(0);
        bd_part_t r;
        uint32_t cap, uni, live = 0, inside = 1, out = 0, silent = 0;
        uint8_t *l;
        int32_t pk = 0;
        cap = trk_nvoice(t);
        bd_part(t, &r);
        t->p[P_VOICE] = V_UNISON;
        uni = trk_nvoice(t);
        t->p[P_VOICE] = V_POLY;
        snprintf(s, sizeof s, "CAP    %s: %u notes, the budget's number the same, UNISON 3", MN[md], WANT[md]);
        pcheck(s, cap == WANT[md] && r.cap == WANT[md] && uni == 3u);
        keys(t, 10u);
        run(BLK(60u), &pk);
        for (i = 0; i < NVOICE; i++)
            live += h->live[i];
        snprintf(s, sizeof s, "SOUND  %s: ten keys, %u voices sound (peak %d)", MN[md], sounding(t), pk);
        pcheck(s, sounding(t) == WANT[md] && live == WANT[md] && h->lay == md + 1u && pk > 200 && pk < 32768);
        for (i = 0; i < WANT[md]; i++) {
            uint8_t *a = (uint8_t *)phys_slot_of(t, &t->v[i], md, &l), *m = (uint8_t *)ENG_MEM(0);
            uint32_t o = (uint32_t)(a - m), k, z = PHYS_SZ[md];
            int32_t y[CTL];
            vmod_t vm;
            inside &= o >= sizeof(phys_head_t) && o + z <= ENG_MEM_PART && !(o & 3u) && z >= (md == PM_SYMP ? sizeof(px_symp_t) : md == PM_STRING ? sizeof(px_string_t) : sizeof(px_modal_t));
            memset(&vm, 0, sizeof vm);
            vm.inc = pitch_inc((48 + 3 * (int32_t)i) * 16);
            vm.pitch16 = (48 + 3 * (int32_t)i) * 16;
            vm.shape = 64 << 8;
            memcpy(snap, m, ENG_MEM_PART);
            memset(y, 0, sizeof y);
            phys_render(t, &t->v[i], y, CTL, &vm);
            silent += !memcmp(snap + o, a, z);            /* (its own slot moves on) */
            for (k = 0; k < ENG_MEM_PART; k++)
                out += (k < o || k >= o + z) && snap[k] != m[k];
            phys_reset(phys_slot_of(t, &t->v[i], md, &l), l, md, 1u);
            for (k = 0; k < ENG_MEM_PART; k++)
                out += (k < o || k >= o + z) && snap[k] != m[k];
        }
        snprintf(s, sizeof s, "SLOTS  %s: inside the part's memory, a render or a restart writes its own slot only, voice %u has none", MN[md], WANT[md] + 1u);
        pcheck(s, inside && !out && !silent && (WANT[md] == NVOICE || !phys_slot_of(t, &t->v[WANT[md]], md, &l)));
    }
    for (md = 0; md < PM_COUNT; md++) {                   /* SWITCH: from md to every other model and back under held keys */
        uint32_t o, stale = 0, n = 0;
        int32_t pk = 0;
        for (o = 0; o < PM_COUNT; o++) {
            phys_head_t *h = (phys_head_t *)ENG_MEM(0);
            track_t *t;
            if (o == md)
                continue;
            t = setup(md);
            keys(t, 8u);
            run(BLK(30u), &pk);
            t->p[P_E0] = (int16_t)o;
            run(1, &pk);
            stale += h->lay != o + 1u;
            for (i = WANT[o]; i < NVOICE; i++)
                stale += h->live[i];                      /* (a voice the model has no slot for keeps no state) */
            run(BLK(30u), &pk);
            t->p[P_E0] = (int16_t)md;
            phys_slot_of(t, &t->v[0], md, &(uint8_t *){0});
            for (i = 0; i < NVOICE; i++)
                stale += h->live[i];                      /* back: everything starts from rest */
            run(BLK(30u), &pk);
            trk_note_on(t, 80, 100);
            run(BLK(30u), &pk);
            n++;
        }
        snprintf(s, sizeof s, "SWITCH %s to each other model and back under eight keys: no stale state (%u), peak %d", MN[md], stale, pk);
        pcheck(s, !stale && n == 3u && pk > 200 && pk < 32768);
    }
    printf("physpoly: %s\n", pbad ? "FAIL" : "all ok");
    return pbad != 0;
}
#else
int main(void) { hashes(); return 0; }
#endif
