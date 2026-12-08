/* SPDX-License-Identifier: GPL-3.0-only */
/* TIDE's sound pairs (audit E12): a bound that decides how a generation sounds, as a statistical property over many seeds, not one trace.
 * firmware/src/morph_complement.c sound_complement_pick (the second part's sound leaves the first one room). (b21: the pattern ends of seq_morph.c
 * went with the generative sequencing; this file kept the sound half.)
 *   room      sound_complement_pick: with the peer muted, WILD, or the musical rolls off, it keeps the first sound; it only ever returns one
 *             of the two candidates, the one with the higher contrast score against the other part (and across many pairs it
 *             picks both); under ARC's peak or breakdown it returns the brighter or the softer of the two */
#define UI_TEST_NO_MAIN 1
#define FELUCCA_FLASH 1
#include "ui_test.c"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if ((off & 0xFFu) + n > 256u)
        return -1;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}

static int bad, checks;
#define CHECK(s, x) do { checks++; if (!(x)) { printf("tidebuild: FAIL %s\n", s); bad++; } } while (0)

static uint32_t rs = 12345u;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % n; }

static void t_room(void)
{
    uint32_t e, n, k, took_a = 0, took_b = 0, wrong = 0, neither = 0, peer_bad = 0, wild_bad = 0, off_bad = 0, seed4_bad = 0, bright_bad = 0, soft_bad = 0, arcn = 0;
    ui_power_on();
    frame();
    e = trk[0].eng_req;
    n = ds_count(e);
    CHECK("room: the engine has sounds to choose between", n >= 8u);
    morph_musical = 1;
    morph.cfg &= ~(uint32_t)MC_WILD;
    sqm_arc = 0;
    for (k = 0; k < 400u; k++) {
        uint32_t a = rnd(n), b = rnd(n), seed = 4u * (1u + rnd(1000u)) + 1u + rnd(3u), r;   /* seed & 3 != 0 */
        trk[1].p[P_MUTE] = 0;
        trk[1].p[P_LEVEL] = 100;
        r = sound_complement_pick(0, e, a, b, seed);
        neither += r != a && r != b;
        if (r == b && b != a) {
            took_b++;
            wrong += sound_candidate_score(0, e, b) < sound_candidate_score(0, e, a);
        } else {
            took_a++;
            wrong += sound_candidate_score(0, e, a) < sound_candidate_score(0, e, b);
        }
        seed4_bad += sound_complement_pick(0, e, a, b, seed & ~3u) != a;
        trk[1].p[P_MUTE] = 1;
        peer_bad += sound_complement_pick(0, e, a, b, seed) != a;
        trk[1].p[P_MUTE] = 0;
        morph.cfg |= MC_WILD;
        wild_bad += sound_complement_pick(0, e, a, b, seed) != a;
        morph.cfg &= ~(uint32_t)MC_WILD;
        morph_musical = 0;
        off_bad += sound_complement_pick(0, e, a, b, seed) != a;
        morph_musical = 1;
        /* ARC: the brighter at the peak, the softer in the breakdown (when the two differ) */
        sqm_arc = 1; sqm_auto = 3; tarc.run = 1;
        if (sound_cand_bright(e, a) != sound_cand_bright(e, b)) {
            uint32_t br = sound_cand_bright(e, a) > sound_cand_bright(e, b) ? a : b, so = br == a ? b : a;
            arcn++;
            tarc.phase = AP_PEAK;
            bright_bad += sound_complement_pick(0, e, a, b, seed) != br;
            tarc.phase = AP_BREAK;
            soft_bad += sound_complement_pick(0, e, a, b, seed) != so;
        }
        sqm_arc = 0; tarc.run = 0;
    }
    printf("room: %u picks, the second candidate %u, the first %u; %u pairs with ARC\n", k, took_b, took_a, arcn);
    CHECK("room: the pick is always one of the two candidates", !neither);
    CHECK("room: the pick never has the lower contrast score of the two", !wrong);
    CHECK("room: over many pairs both candidates are picked (a bias, not a constant)", took_a > 20u && took_b > 20u);
    CHECK("room: a seed with its low two bits 0 keeps the first sound", !seed4_bad);
    CHECK("room: with the peer muted the first sound stays", !peer_bad);
    CHECK("room: WILD keeps the first sound", !wild_bad);
    CHECK("room: with the musical rolls off the first sound stays", !off_bad);
    CHECK("room: ARC's peak picks the brighter of two different sounds", arcn > 20u && !bright_bad);
    CHECK("room: ARC's breakdown picks the softer", !soft_bad);
}

int main(void)
{
    t_room();
    printf("tidebuild: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
