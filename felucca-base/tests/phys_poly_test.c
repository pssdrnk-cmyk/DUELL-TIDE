/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 OSCILL/R (DUELL). Part of DUELL, a modified version of Felucca. */
/* b27: PHYS plays as many notes as its MODEL has room for (eng_phys.c phys_cap): MODAL and MEMB 8, STRNG 5, SYMP 3, UNISON 3 on all.
 *   CAP     the note number of the voice allocator and of the NOTES budget is that number
 *   SOUND   ten keys at once: that many voices sound, each from a slot of its own
 *   SLOTS   the slots lie inside the part's memory and do not overlap: a voice's render writes its own slot only; the voice past the last has none
 *   SWITCH  MODEL turned under held notes, there and back: no voice goes on with a state another model wrote over, the output stays in range
 *   KNOBS   (b27) between two sounds of different MODEL a knob that means something else there (BOW, BEND, BUZZ; STRC, HARM, CHRD; POS, SYMP) turns with the MODEL, it never blends
 *   CROSS   (b27) a crossing between two sounds of different MODEL (MORPH TO, the fader jumps): a new note struck at any place of it sounds; a note-on that sees the other MODEL leaves
 *           the part's other voices alone; BOW turned to 0 under a bowed note brings no late strike; leaving for another engine from side B, the note fades with its own MODEL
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
static int32_t cw[2][300u * CTL];
static int32_t rec(int32_t *w, uint32_t blocks)          /* the left output into w; its peak */
{
    int32_t o[2 * CTL], pk = 0;
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            if (w)
                *w++ = o[2 * i];
            if (abs(o[2 * i]) > pk)
                pk = abs(o[2 * i]);
        }
    }
    return pk;
}
static track_t *sound(const char *name)                  /* a PHYS factory sound by name, dry */
{
    uint32_t k, e = 0;
    boot();
    while (ENGINES[e] != &ENG_PHYS)
        e++;
    for (k = 0; k < ds_count(e); k++)
        if (!strcmp(ds_get(e, k)->name, name))
            break;
    preset_load(&trk[0], k, e);
    run(60, 0);
    frame();
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = trk[0].p[P_DIST] = trk[0].p[P_ITYPE] = trk[0].p[P_AMODE] = 0;
    return &trk[0];
}
static uint8_t snap[ENG_MEM_PART];
int main(int argc, char **argv)
{
    static const char *const MN[PM_COUNT] = {"MODAL", "STRNG", "MEMB", "SYMP"};
    uint32_t md, i;
    char s[200];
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
    {
        static const struct { const char *a, *b; } C[2] = {{"KALIMBA", "NYLON GUT"}, {"NYLON GUT", "KALIMBA"}};
        uint32_t c, at, j, k, e = 0;
        while (ENGINES[e] != &ENG_PHYS)
            e++;
        for (c = 0; c < 2u; c++) {
            int32_t lo = 1 << 30;
            uint32_t n = 0, sides = 0;
            for (k = 0; strcmp(ds_get(e, k)->name, C[c].b); k++)
                ;
            for (at = 600; at < 960u; at += 9u) {         /* (the crossing's middle: the first note there takes the part to side B) */
                int32_t pk = 0;
                for (j = 0; j < 2u; j++) {
                    track_t *t = sound(C[c].a);
                    phys_head_t *h = (phys_head_t *)ENG_MEM(0);
                    uint32_t lay;
                    morph_to_sound(0, 1u, k);
                    morph_set_fader(0);
                    run(2000, 0);
                    frame();
                    trk_note_on(t, 45, 100);
                    run(150, 0);
                    morph_set_fader(127);
                    run(at, 0);
                    lay = h->lay;
                    trk_note_on(t, 64, j ? 120 : 1);
                    rec(cw[j], 200);
                    sides |= j && lay != h->lay;
                }
                for (i = 0; i < 200u * CTL; i++)
                    pk = abs(cw[1][i] - cw[0][i]) > pk ? abs(cw[1][i] - cw[0][i]) : pk;
                lo = c || at > 700u ? (pk < lo ? pk : lo) : lo;   /* (KALIMBA itself hardly follows the velocity: only the places on side B) */
                n++;
            }
            snprintf(s, sizeof s, "CROSS  %s to %s: a new note sounds at each of %u places in the middle, the quietest %d", C[c].a, C[c].b, n, lo);
            pcheck(s, lo > 500 && sides);
        }
        for (c = 0; c < 2u; c++) {
            track_t *t = sound(c ? "NYLON GUT" : "SINGING BOWL");
            int32_t bow, end;
            t->p[P_E6] = 120, t->p[P_E3] = 40, t->p[P_SUS] = 127;
            run(40, 0);
            trk_note_on(t, 52, 110);
            run(1000, 0);
            bow = rec(0, 400);
            t->p[P_E6] = 0;
            end = rec(0, 80);
            snprintf(s, sizeof s, "BOW    %s: bowed %d, BOW turned to 0 under it %d: no late strike", c ? "STRNG" : "MODAL", bow, end);
            pcheck(s, bow > 500 && end < bow + bow / 4);
        }
        {
            int32_t held[2];
            for (j = 0; j < 2u; j++) {
                track_t *t = sound("NYLON GUT");
                t->p[P_SUS] = 127, t->p[P_E3] = 110;
                run(20, 0);
                trk_note_on(t, 45, 110);
                run(200, 0);
                if (j) {
                    t->p[P_E0] = PM_MODAL;
                    trk_note_on(t, 100, 1);
                    t->p[P_E0] = PM_STRING;
                }
                run(100, 0);
                held[j] = rec(0, 200);
            }
            snprintf(s, sizeof s, "OTHERS a held string after a note-on that saw MODAL: %d, without one %d", held[1], held[0]);
            pcheck(s, held[0] > 500 && held[1] > held[0] / 2);
        }
        {
            track_t *t = sound("KALIMBA");
            phys_head_t *h = (phys_head_t *)ENG_MEM(0);
            uint32_t lay, same = 1;
            for (k = 0; strcmp(ds_get(e, k)->name, "NYLON GUT"); k++)
                ;
            morph_to_sound(0, 1u, k);
            morph_set_fader(127);
            run(3000, 0);
            frame();
            trk_note_on(t, 45, 120);
            run(40, 0);
            lay = h->lay;
            t->eng_req = (uint8_t)(e ? 0u : 1u);
            for (i = 0; i < XF_BLOCKS; i++) {
                run(1, 0);
                same &= h->lay == lay;
            }
            snprintf(s, sizeof s, "FADE   from side B to another engine: the note fades with the MODEL it had (%u), not side A's from rest", lay - 1u);
            pcheck(s, lay == PM_STRING + 1u && same);
        }
    }
    {                                                     /* KNOBS: every pair of the factory's PHYS sounds of different MODEL, the whole fader */
        uint32_t e = 0, x, y, f, n = 0, mixed = 0, turned = 0;
        while (ENGINES[e] != &ENG_PHYS)
            e++;
        for (x = 0; x < ds_count(e); x++) {
            track_t *t = sound(ds_get(e, x)->name);
            for (y = 0; y < ds_count(e); y++) {
                int16_t a[8], b[8], v[EXT_P_LEN];
                morph_to_sound(0, 1u, y);
                morph_set_fader(0), morph_view_all(0, v), memcpy(a, v + P_E0, sizeof a);
                morph_set_fader(127), morph_view_all(0, v), memcpy(b, v + P_E0, sizeof b);
                if (a[0] == b[0])
                    continue;
                n++;
                for (f = 0; f < 128u; f++) {
                    morph_set_fader(f), morph_view_all(0, v);
                    for (i = 1; i < 8u; i++)
                        if (PHYS_DESC[a[0]][i] != PHYS_DESC[b[0]][i]) {
                            mixed += v[P_E0 + i] != (v[P_E0] == a[0] ? a[i] : b[i]);
                            turned += a[i] != b[i];
                        }
                }
            }
            (void)t;
        }
        snprintf(s, sizeof s, "KNOBS  %u pairs of sounds: a knob with another meaning at the other MODEL turns with it (%u places, %u wrong)", n, turned, mixed);
        pcheck(s, n > 20u && turned && !mixed);
    }
    {                                                     /* FADE's values: a cross-faded WAVE near side B, and a switch no block was rendered after */
        uint32_t e = 0, x, y = 0, wa, wb, ok = 0;
        track_t *t = &trk[0];
        while (ENGINES[e] != &ENG_ANALOG)
            e++;
        for (x = 0; x < ds_count(e) * ds_count(e) && !ok; x++) {
            uint32_t p0 = x / ds_count(e), p1 = x % ds_count(e);
            int16_t v[EXT_P_LEN];
            memset(v, 0, sizeof v);
            ds_put(ds_get(e, p0), v, 0), wa = (uint32_t)v[P_E0];
            memset(v, 0, sizeof v);
            ds_put(ds_get(e, p1), v, 0), wb = (uint32_t)v[P_E0];
            if (wa == wb || wa > 4u || wb > 4u)           /* (the waves that cross-fade) */
                continue;
            boot();
            preset_load(t, p0, e);
            run(60, 0);
            frame();
            morph_to_sound(0, 1u, p1);
            morph_set_fader(112);
            run(3000, 0);
            y = (uint32_t)t->pe_old[0];
            ok = MXF(t).w[MX_E0] == 0u;                   /* (outside the part's block the morph has taken its values back) */
        }
        snprintf(s, sizeof s, "FADE   ANALOG, fader at 112 between WAVE %u and %u: the values kept for a fade hold WAVE %u", wa, wb, y);
        pcheck(s, ok && y == wb);
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = (int16_t)(i + 1u);
        t->eng_req = (uint8_t)(e ? 0u : 1u);
        for (i = 0; i < NVOICE; i++)
            t->v[i].active = 0;
        engine_block(t);
        for (i = 0, ok = t->engine == t->eng_req; i < 8u; i++)
            ok &= t->pe_old[i] == (int16_t)(i + 1u);
        pcheck("FADE   after an engine switch the values kept are the new engine's at once, before its first block", (int)ok);
    }
    printf("physpoly: %s\n", pbad ? "FAIL" : "all ok");
    return pbad != 0;
}
#else
int main(void) { hashes(); return 0; }
#endif
