/* SPDX-License-Identifier: GPL-3.0-only */
/* b22: writes tests/cut_conv_fixture.h: patches and multis of the engines PHASE (2), LOFI (3), VOICE (5) and TRIO (6) as the firmware that still had them stores them (1.4.0-b8's format),
 * each patch with the loudness of its own render. Not part of any test run: the engines are gone, or going. It was built against commit 74081489 (all four still there):
 *   cc -O1 -DFELUCCA_VERSION='"x"' -Itests -Ifirmware/src -Ibuild/gen -o gen tests/cut_conv_gen.c -lm && ./gen > tests/cut_conv_fixture.h
 * Per engine: its factory sounds with their End B; an INIT sound with every value of each of its list knobs, and each number knob at a third and at its top; two factory sounds with filter 2 on
 * COMB, LINK off (tag COMB, the FEEDBACK); LOFI: five factory sounds with SWEEP on (tag SWP, its value); one multi (part 1 a factory
 * sound with parameter locks on the engine's own knobs and a common one, part 2 ANALOG). */
#define PATCH_TEST_MAIN patch_main_unused
#include "patch_test.c"
#include "cut_conv.h"

static const uint8_t CUT[4] = {2, 3, 5, 6};
static uint8_t blob[200000];
static uint32_t bn, cases;
static char rows[60000];
static uint32_t rn;

static void init_part(uint32_t e)
{
    uint32_t i;
    set_engine_of(&trk[0], e);
    for (i = 0; i < P_COUNT; i++)
        trk[0].p[i] = (int16_t)(i < P_E0 ? TP[i].def : ENGINES[e]->edit[i - P_E0].def);
    ext_defaults(&trk[0]);
}
static void add(uint32_t e, const char *tag, int endb)
{
    uint8_t rec[800];
    char nm[13];
    uint32_t n;
    cc_t r;
    int rc;
    memset(nm, 0, sizeof nm);
    strncpy(nm, tag, 12);
    if (endb) {                                          /* (the audio takes the engine first: a morph of another engine's sound is stale) */
        int32_t out[2 * CTL];
        for (rc = 0; rc < 16; rc++)
            mix_block(out, CTL);
        (void)morph_ready(0);
    }
    rc = endb ? store_endb_cat(&trk[0], 5u, nm, 0) : up_store_trk(&trk[0], 5u, nm, 0);
    if (rc != 0 && rc != 3) {
        fprintf(stderr, "%s: save %d\n", tag, rc);
        exit(1);
    }
    n = up_raw_get(5u, rec);
    power_cycle();
    song.sel = 0;
    if (up_load(5u) != 0)
        exit(2);
    for (rc = 0; rc < 8; rc++)
        frame();
    if (getenv("CUT_WAV")) {
        static char fn[300];
        snprintf(fn, sizeof fn, "%s/%u_%03u.raw", getenv("CUT_WAV"), e, cases);
        cc_wav = fn;
    }
    r = cc_render();
    rn += (uint32_t)snprintf(rows + rn, sizeof rows - rn, "    {%u, %u, %u, %d, %d, %d, \"%s\"},\n", e, bn, n, (int)lrint(r.lufs * 10), (int)lrint(r.peak * 10), (int)lrint(r.start * 10), tag);
    memcpy(blob + bn, rec, n);
    bn += n;
    cases++;
}

int main(void)
{
    uint32_t c, k, i, mrow[4][2];
    char tag[32];
    memset(nor, 0xFF, sizeof nor);
    power_cycle();
    song.playing = 0;
    for (c = 0; c < 4u; c++) {
        const uint32_t e = CUT[c];
        for (k = 0; k < ds_count(e); k++) {
            power_cycle();
            set_engine_of(&trk[0], e);
            apply_preset_to(&trk[0], k);
            add(e, ds_name(e, k), 1);
        }
        for (k = 0; k < 8u; k++) {
            const param_desc_t *d = &ENGINES[e]->edit[k];
            if (d->label[0] == '-')
                continue;
            for (i = 0; i < (d->names ? (uint32_t)(d->max - d->min) + 1u : 2u); i++) {
                int32_t v = d->names ? d->min + (int32_t)i : i ? d->max : d->min + (d->max - d->min) / 3;
                if (v == d->def && !(k == 0u && d->names))
                    continue;
                power_cycle();
                init_part(e);
                trk[0].p[P_E0 + k] = (int16_t)v;
                snprintf(tag, sizeof tag, "E%u %d", k + 1u, (int)v);
                add(e, tag, 0);
            }
        }
        for (i = 0; i < 2u; i++) {                       /* filter 2 on COMB: TUNE 0 with FEEDBACK 40, -12 with -30 */
            power_cycle();
            set_engine_of(&trk[0], e);
            apply_preset_to(&trk[0], e == 3u ? 4u + 5u * i : 1u + 2u * i);    /* (LOFI: the two of its sounds that play a stored wave) */
            twin_type_set(&trk[0], TT_COMB);
            XV(&trk[0], X_LINK) = 0;
            trk[0].p[P_CUT2] = i ? -12 : 0;
            trk[0].p[P_RES2] = i ? -30 : 40;
            snprintf(tag, sizeof tag, "COMB %d", trk[0].p[P_RES2]);
            add(e, tag, 1);
        }
        if (e == 3u) {                                   /* LOFI: SWEEP on a slow sine, a triangle, a slow saw, a pulse and an AH */
            static const uint8_t sw[5][2] = {{2, 40}, {3, 24}, {7, 16}, {5, 64}, {4, 100}};
            for (i = 0; i < 5; i++) {
                power_cycle();
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], sw[i][0]);
                trk[0].p[P_E4] = sw[i][1];
                snprintf(tag, sizeof tag, "SWP %d", sw[i][1]);
                add(e, tag, 1);
            }
        }
        if (e == 3u) {                                   /* LOFI: BITS STEP's envelope (CRSH 4..67 a decay, 68.. a loop), each wave at 1 bit is a square */
            static const int16_t st[4] = {12, 34, 66, 100};
            for (i = 0; i < 4u; i++) {
                power_cycle();
                init_part(e);
                trk[0].p[P_E0] = 4;
                trk[0].p[P_E3] = st[i];
                snprintf(tag, sizeof tag, "STEP %d", st[i]);
                add(e, tag, 0);
            }
        }
    }
    printf("/* cut_conv_fixture.h: written by tests/cut_conv_gen.c on the firmware that still had PHASE, LOFI, VOICE and TRIO: do not edit */\n");
    printf("typedef struct { uint8_t eng; uint32_t at; uint16_t len; int16_t lufs, peak, start; const char *tag; } cc_case_t;   /* the record in CC_REC; its render's K-loudness, peak, first 6 ms (x 10) */\n");
    printf("static const cc_case_t CC_CASES[] = {\n%s};\n", rows);
    k = bn;
    for (c = 0; c < 4u; c++) {                           /* the multis */
        const uint32_t e = CUT[c];
        uint32_t len, j;
        const uint8_t *r;
        power_cycle();
        set_engine_of(&trk[0], e);
        apply_preset_to(&trk[0], 1u);
        set_engine_of(&trk[1], 0u);
        apply_preset_to(&trk[1], 3u);
        trk[0].step[0].n = 1, trk[0].step[0].time = ST_NOTE, trk[0].step[0].note[0] = 48, trk[0].step[0].vel = 100;
        for (j = 0; j < 8u; j++) {
            const param_desc_t *d = &ENGINES[e]->edit[j];
            if (motion_param(P_E0 + j) && d->label[0] != '-')
                motion_set_lock(&trk[0], j, P_E0 + j, (int16_t)(d->min + (d->max - d->min) / 2));
        }
        motion_set_lock(&trk[0], 9u, P_REL, 33);
        motion_set_lock(&trk[1], 4u, P_E3, 21);
        for (j = 0; j < 16u; j++) {
            int32_t out[2 * CTL];
            mix_block(out, CTL);
        }
        snprintf(tag, sizeof tag, "CUT %u", e);
        if ((i = (uint32_t)project_save_as(4u + 2u * c, tag)) != 0u) {
            fprintf(stderr, "multi %u: %u\n", e, i);
            return 1;
        }
        mu_obj_read((4u + 2u * c) / 2u);
        r = mu_rec(0u, &len);
        memcpy(blob + bn, r, len);
        mrow[c][0] = bn, mrow[c][1] = len;
        bn += len;
    }
    printf("static const struct { uint8_t eng; uint32_t at; uint16_t len; } CC_MULTIS[] = {");
    for (c = 0; c < 4u; c++)
        printf("%s{%u, %u, %u}", c ? ", " : "", CUT[c], mrow[c][0], mrow[c][1]);
    printf("};\nstatic const uint8_t CC_REC[] = {");
    for (i = 0; i < bn; i++)
        printf("%s%u,", i % 40u ? "" : "\n", blob[i]);
    printf("\n};\n");
    fprintf(stderr, "%u patches (%u B), 4 multis (%u B)\n", cases, k, bn - k);
    return 0;
}
