/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The cloud plan's job A (the store), the parts the other tests cannot show:
 *   1. firmware/src/up_xb.h: the constants and the extension slots' stored defaults (XB_DEFS);
 *   2. the flash map (storage.c st_sector with the real FL_STORE_OK of hal/fm1_flash.h, cut out of the header by host_tests.sh): the 22 patch chunks' 44 sectors and
 *      OBJ_VELO's pair (0xC6000 / 0xC7000) are inside FL_STORE_OK, all different, no other object's; a velocity record of 128 bytes survives a cut at every byte of a save.
 *   build/host/xb_test            (DUELL/host_tests.sh "xb") */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)   /* (the sources' .pool sections: no Mach-O section names) */
#include "../firmware/src/ext.h"
#include "../firmware/src/up_xb.h"
#include "fl_macros.h"     /* (the FL_* range macros of hal/fm1_flash.h) */

static uint8_t nor[0x100000];
static int fail_bytes = -1;                  /* power loss after any programmed byte */
static uint32_t prog_off[128], prog_n[128], nprog;   /* the order of the programs of a save */
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (nprog < 128u) {
        prog_off[nprog] = off;
        prog_n[nprog++] = n;
    }
    for (i = 0; i < n; i++) {
        if (fail_bytes == 0)
            return -9;
        if (fail_bytes > 0)
            fail_bytes--;
        nor[off + i] &= s[i];
    }
    return 0;
}
#include "../firmware/src/storage.c"

static int bad;
static void ck(const char *what, int ok)
{
    printf("xb: %-130s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

int main(void)
{
    uint32_t i;

    /* ---- 1a: the constants */
    ck("constants: XB_MAX 32, NX 29, an edit is a u8 id and an i16 value",   /* (item 138: NX 16 -> 28 in DUELL 1.1, ext.h; b22: 29, X28 DISTANCE) */
       XB_MAX == 32u && NX == 29u && sizeof(xb_edit_t) == 4u && XW_BASE == 128u && XWID(X_CYSYNC) == 142u);
    ck("defaults: slot 1 (TWIN LINK) is ON and slot 7 (SUB OCTAVE) is stored 1 (-1), CYCLE RISE 10 / FALL 70 (job B's descriptors; 74 / 134), LFO 1 / 2 LEVEL 127 (191; DUELL 1.1), the others 0", xb_def(X_LINK) == 65u && xb_def(X_SUBOCT) == 65u && ({ uint32_t d = 1; for (i = 0; i < NX; i++) d &= i == X_LINK || i == X_SUBOCT || (i == X_CYRISE && xb_def(i) == 74u) || (i == X_CYFALL && xb_def(i) == 134u) || ((i == X_LFO1LVL || i == X_LFO2LVL) && xb_def(i) == 191u) || xb_def(i) == 64u; d; }));

    /* ---- 2: the flash map */
    {
        uint32_t o, o2, c, sec_ok = 1, distinct = 1, other = 0, patch_ok = 1, nobj = 0;
        for (o = 0; o < OBJ_COUNT; o++) {
            if (OBJ_RETIRED(o))
                continue;
            nobj++;
            for (c = 0; c < 2u; c++) {
                sec_ok &= FL_STORE_OK(st_sector(o, c), 4096u) != 0;
                for (o2 = o; o2 < OBJ_COUNT; o2++) {
                    uint32_t c2;
                    if (OBJ_RETIRED(o2))
                        continue;
                    for (c2 = 0; c2 < 2u; c2++)
                        if ((o2 != o || c2 != c) && st_sector(o2, c2) == st_sector(o, c)) {
                            distinct = 0;
                        }
                }
            }
        }
        ck("OBJ_COUNT is 59 (ids 43..48 the patch chunks 16..21, 49 OBJ_VELO, 50..54 the multis M17..M26, b12: 55..58 the patch chunks at 0xF4000..0xFBFFF), and every non-retired object's two sectors are inside FL_STORE_OK and all different", OBJ_COUNT == 59u && OBJ_VELO == 49u && OBJ_MULTIX0 == 50u &&
           OBJ_PATCHY0 == 55u && st_sector(OBJ_PATCHY0, 0) == 0xF4000u && st_sector(OBJ_PATCHY0 + 3u, 1) == 0xFB000u && !FL_STORE_OK(0xE8000u, 4096u) &&
           OBJ_PATCHX0 + 16 == OBJ_VELO && sec_ok && distinct);
        for (c = 16; c < 22u; c++) {
            uint32_t ob = OBJ_PATCHX0 + (c - 6u);
            patch_ok &= st_sector(ob, 0) == 0xBA000u + (c - 16u) * 0x2000u && st_sector(ob, 1) == st_sector(ob, 0) + 0x1000u && ob == 43u + (c - 16u);
        }
        ck("  chunks 16..21 = objects 43..48 at 0xBA000 .. 0xC5FFF (the formula continues in the same stride), OBJ_VELO 0xC6000 / 0xC7000", patch_ok && st_sector(OBJ_VELO, 0) == 0xC6000u && st_sector(OBJ_VELO, 1) == 0xC7000u);
        ck("  chunk 21's B sector ends at 0xC6000, OBJ_VELO's pair at 0xC8000 where OBJ_PATCH0 starts: the whole 0xA6000 .. 0xC7FFF is used, and all of it is inside FL_STORE_OK",
           st_sector(OBJ_PATCHX0 + 15, 1) + 4096u == 0xC6000u && st_sector(OBJ_VELO, 1) + 4096u == st_sector(OBJ_PATCH0, 0) && FL_STORE_OK(0xA6000u, 0x22000u));
        ck("  b10 U4: the multi objects 50..54 (M17..M26) are the A/B pairs 0xEA000..0xF3FFF in order, inside FL_STORE_OK, and the loader's sector-tail rule holds (a payload of 3,840 bytes at most)", ({ uint32_t q, okm = 1;
            for (q = 0; q < 5u; q++) okm &= st_sector(OBJ_MULTIX0 + q, 0) == 0xEA000u + q * 0x2000u && st_sector(OBJ_MULTIX0 + q, 1) == st_sector(OBJ_MULTIX0 + q, 0) + 0x1000u;
            okm; }) && FL_STORE_OK(0xEA000u, 0xA000u) && !FL_STORE_OK(0xE8000u, 0x2000u) && 3840u <= ST_PAYLOAD_MAX);
        ck("  outside every object and outside FL_STORE_OK (what erase_test plants a pattern in): 0xE8000 and 0xE9000, the stock VM backup (b12: 0xF4000.. is the patch store now)", !FL_STORE_OK(0xE8000u, 4096u) && !FL_STORE_OK(0xE9000u, 4096u) && FL_STORE_OK(0xF4000u, 0x8000u) && ({ uint32_t hit = 0;
            for (o = 0; o < OBJ_COUNT; o++) for (c = 0; c < 2u; c++) if (!OBJ_RETIRED(o) && (st_sector(o, c) == 0xE8000u || st_sector(o, c) == 0xE9000u)) hit++; !hit; }));
        printf("xb: %u objects in the map (retired ones left out)\n", nobj);
        /* a velocity record of 128 bytes: saved, loaded, torn at every byte */
        {
            uint8_t a[128], b2[128], got[160];
            uint32_t cut, torn_ok = 1, tried = 0;
            memset(nor, 0xFF, sizeof nor);
            for (i = 0; i < 128u; i++) { a[i] = (uint8_t)(i * 7u + 3u); b2[i] = (uint8_t)(255u - i); }
            ck("OBJ_VELO: 128 bytes saved and loaded (128 returned, the same bytes)", st_save(OBJ_VELO, a, 128) == 0 && st_load(OBJ_VELO, got, sizeof got) == 128 && !memcmp(got, a, 128));
            for (cut = 0; cut < 128u + 32u + 4u; cut++) {
                memset(nor, 0xFF, sizeof nor);
                st_save(OBJ_VELO, a, 128);
                fail_bytes = (int)cut;
                st_save(OBJ_VELO, b2, 128);
                fail_bytes = -1;
                tried++;
                if (st_load(OBJ_VELO, got, sizeof got) != 128 || (memcmp(got, a, 128) && memcmp(got, b2, 128)))
                    torn_ok = 0;
                if (cut + 8u < 128u + 32u && memcmp(got, a, 128))
                    torn_ok = 0;                                      /* (before the commit record is written the old record is in charge) */
            }
            {   /* the commit record is the LAST thing a save programs, whatever is in the payload (the safety rule behind every store: patch chunks, multis, velocity) */
                uint8_t big[3000];
                uint32_t obs[3] = {OBJ_VELO, OBJ_PATCHX0 + 15, OBJ_PATCH0}, lens[3] = {128u, 3000u, 3584u - 4u}, q, last_ok = 1;
                memset(big, 0x5A, sizeof big);
                for (q = 0; q < 3u; q++) {
                    uint32_t base = st_sector(obs[q], 0), p;
                    memset(nor, 0xFF, sizeof nor);
                    nprog = 0;
                    st_save_to(obs[q], big, lens[q] > sizeof big ? sizeof big : lens[q], 0);
                    last_ok &= nprog >= 2u && prog_off[nprog - 1u] == base && prog_n[nprog - 1u] == 32u;      /* the 32-byte header at the sector's start, last */
                    for (p = 0; p + 1u < nprog; p++)
                        last_ok &= prog_off[p] >= base + ST_PAYLOAD_OFF && prog_off[p] < base + 4096u;          /* everything before it is payload */
                }
                nprog = 0;
                ck("a save programs the payload first and the 32-byte commit record LAST (velocity record, a patch chunk, a full sector): the order that makes a cut harmless", last_ok);
            }
            ck("  a power cut at every byte of a save: the old record or the new one, never anything else (the old one until the commit record is written)", torn_ok && tried > 100u);
            fail_bytes = -1;
        }
    }

    printf(bad ? "xb: FAILED (%d)\n" : "xb: all ok\n", bad);
    return bad ? 1 : 0;
}
