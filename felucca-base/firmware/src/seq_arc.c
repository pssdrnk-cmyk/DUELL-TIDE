/* SPDX-License-Identifier: GPL-3.0-only */
/* ARC (TIDE SETTINGS; docs/design/TIDE_NEXT_PROPOSALS.md step 3), the sound-only arc since b21 (no thinning, no drop of notes, no breakdown voices:
 * the parts play their patterns as stored). Included by tide_seq.c. One shape over 40-64 bars, counted in 8-bar units of sqm_bar (every phase starts
 * on a bar = 0 mod 8), for the parts in automatic EVOLVE / TRAVEL (sqm_auto): RISE 2-4 units, PEAK 1-2, DROP (the breakdown's first unit), BREAK 1-2,
 * RECOVER 1. It leans the next sounds brighter in the late rise and the peak, softer in the breakdown (tarc_bright: morph_music.c, morph_complement.c),
 * and moves PERFORM's master filter while the player's K3 is at rest (tarc_flt_of). ARC RISE has no DROP of its own; ARC DROP drops on the first arc
 * after PLAY, then on about half; the hand (OCT- + K2 on AUTO TIDE, tarc_drop_hand) drops at the next unit in either. Nothing here is saved, a power
 * cycle starts at RISE. STOP and PLAY leave the arc where it was; a load or a K1 stop starts it again. ARC OFF: every lever neutral. Main loop only */
enum { AP_RISE, AP_PEAK, AP_DROP, AP_BREAK, AP_RECOVER };
static struct tarc_s { uint8_t last, phase, left, len, next, t, hand, cnt, run, phr, hleft, au; } tarc __attribute__((section(".pool")));   /* (main loop only: the pool, zeroed at boot; .bss is the tighter) hleft: the units left before a hand drop shortened the phase; au: the arc's units so far */

/* the dice: the roll's seed and the session's (morph.gen: S3, so the arcs differ from night to night) */
static uint32_t tarc_rnd(uint32_t salt)
{
    uint32_t h = (((uint32_t)morph.seed << 8) ^ tarc.cnt ^ morph.gen) * 0x9E3779B1u ^ ((uint32_t)tarc.phr * 16u + tarc.run) * 0x85EBCA77u ^ (0xA4C0u + salt) * 0xC2B2AE3Du;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    return h ^ (h >> 12);
}
static uint32_t tarc_next_of(uint32_t ph)
{
    switch (ph) {
    case AP_RISE: return AP_PEAK;
    case AP_PEAK: return sqm_arc == 2u && (tarc.cnt <= 2u || (tarc_rnd(1u) & 1u)) ? AP_DROP : AP_BREAK;   /* (DROP: the first arc after PLAY, then about half) */
    case AP_DROP: return AP_BREAK;
    case AP_BREAK: return AP_RECOVER;
    default: return AP_RISE;
    }
}
/* MR4: counted in 8-bar units, so every phase starts on a bar = 0 (mod 8): RISE 2-4, PEAK 1-2, BREAK 1-2 (a DROP is its first unit),
 * RECOVER 1; one arc 40-64 bars (a long rise leaves the peak and the breakdown one unit each) */
static void tarc_begin(uint32_t ph)
{
    uint32_t h = tarc_rnd(2u), len = ph == AP_RISE ? 2u + h % 3u : ph == AP_PEAK || ph == AP_BREAK ? 1u + h % 2u : 1u;
    if (ph == AP_RISE)
        tarc.au = 0;
    if (ph == AP_BREAK && tarc.phase == AP_DROP)
        len--;                                           /* (the drop's unit is the breakdown's first) */
    if (len && tarc.au + len + (ph == AP_PEAK ? 2u : 1u) > 8u)
        len--;                                           /* (room for what follows: the breakdown and RECOVER after a peak, RECOVER after a breakdown) */
    if (!len)
        ph = AP_RECOVER, len = 1u;
    tarc.au = (uint8_t)(tarc.au + len);
    tarc.phase = (uint8_t)ph;
    tarc.left = tarc.len = (uint8_t)len;
    tarc.cnt++;
    tarc.next = (uint8_t)tarc_next_of(ph);
    tarc.hand = 0;
}
static void tarc_clear(void)
{
    tarc_flt = 0;
    tarc.t = 0, tarc.hand = 0;
}
/* one 8-bar unit on: the phrase counted, the next phase begun when this one is done */
static void tarc_adv(void)
{
    tarc.phr++;
    if (tarc.left > 1u)
        tarc.left--;
    else
        tarc_begin(tarc.next);
}
static void tarc_tset(void)                              /* the phase's progress t (RISE: the brighter half from 128), from the units done */
{
    uint32_t el = (uint32_t)tarc.len - tarc.left, ph = tarc.phase;
    tarc.t = (uint8_t)(ph == AP_RISE ? (el + 1u) * 255u / tarc.len : ph == AP_PEAK ? 255u : ph == AP_RECOVER ? (el + 1u) * 100u / tarc.len : 0u);
}
/* The arc through the sound, on PERFORM's master filter (K3 FILTER, 24 dB,
 * +k a high-pass at about 20 Hz x 2^(k / 10), -k a low-pass at about 20 kHz x 2^(-k / 10)) while the player's K3 is at rest (perform.c PF_FILT).
 * RISE: a low-pass opening from about 400 Hz (the first arc after PLAY or a load from about 2.5 kHz: a multi does not start muffled) to open over its bars but the last 2, which pull the lows out (a high-pass rising to about 120 Hz,
 * a step a beat: the build's riser); PEAK: open, the full low end on its first beat; DROP and BREAK: the lows out (about 140 Hz: the bass keeps its
 * line, without its weight); RECOVER: open, the low end back. Sources: Attack Magazine, the breakdown recipe and Filter Fills (work/b9/research/arc.md) */
#define TARC_LP 56
#define TARC_HPR 26
#define TARC_HPB 28
static int32_t tarc_flt_of(void)
{
    uint32_t ph = tarc.phase, tot = (uint32_t)tarc.len * 8u, pos = ((uint32_t)tarc.len - tarc.left) * 8u + (sqm_bar & 7u);
    int32_t lp;
    if (!sqm_arc || !sqm_auto || !tarc.run || !song.playing)
        return 0;
    if (ph == AP_DROP || ph == AP_BREAK)
        return TARC_HPB;
    if (ph != AP_RISE || tot < 8u)
        return 0;
    if (pos + 2u >= tot)                                 /* the last 2 bars: beat 0 .. 7 */
        return TARC_HPR * (int32_t)(((pos + 2u - tot) * 4u + (beat_n & 3u)) + 1u) / 8;
    lp = tarc.cnt <= 1u ? TARC_LP / 2 : TARC_LP;        /* (cnt 1: the first RISE since the arc began) */
    return -(lp - lp * (int32_t)pos / (int32_t)(tot - 2u));
}
static void tarc_poll(void)
{
    uint32_t cur = (uint32_t)(sqm_bar >> 3) & 63u, am = sqm_auto;   /* (the 8-bar unit now) */
    if (!sqm_arc || (!am && !glide_tide_on()))
        tarc.run = 0;                                    /* (no tide to follow: a K1 stop, a lane taken by hand; STOP / PLAY, REC and the launch wait only pause the arc) */
    if (!am || !sqm_arc) {                                /* (ARC OFF: every lever neutral at once) */
        tarc_clear();
        return;
    }
    if (!tarc.run) {                                     /* a session starts at RISE */
        tarc.run = 1, tarc.last = (uint8_t)cur, tarc.phr = 0, tarc.cnt = 0;   /* (cnt 0: under ARC DROP the first arc drops) */
        tarc_begin(AP_RISE);
    } else if (cur != tarc.last) {
        uint32_t adv = ((cur - tarc.last) & 63u) == 1u;  /* (PLAY took the bar count back to 0: resynchronise, no phrase) */
        tarc.last = (uint8_t)cur;
        if (adv)
            tarc_adv();
    }
    tarc_tset();
    tarc_flt = (int8_t)tarc_flt_of();
}
/* OCT- + K2 on AUTO TIDE: a drop at the next phrase; a second turn before it cancels (main loop) */
static const char *tarc_drop_hand(void)
{
    if (!sqm_arc || !sqm_auto)
        return sqm_arc ? "DROP NEEDS TIDE RUNNING" : "ARC OFF";   /* (started, and neither stopped nor recording: morph_glide.c sqm_auto) */
    if (tarc.hand && tarc.phase != AP_DROP) {
        tarc.hand = 0;
        tarc.next = (uint8_t)tarc_next_of(tarc.phase);
        tarc.left = tarc.hleft;                          /* (the phase gets its phrases back) */
        return "DROP CANCELLED";
    }
    if (tarc.phase == AP_DROP)
        return "DROPPING";
    tarc.hand = 1;
    tarc.next = AP_DROP;
    tarc.hleft = tarc.left;
    if (tarc.left > 1u)
        tarc.left = 1;                                   /* (the phase ends with this phrase) */
    return "DROP NEXT PHRASE";
}
/* the lean the next sounds take (main loop) */
static int32_t tarc_bright(void)                         /* +1 brighter, -1 softer, 0 neither */
{
    if (!sqm_arc || !sqm_auto || !tarc.run)
        return 0;
    return tarc.phase == AP_PEAK || (tarc.phase == AP_RISE && tarc.t >= 128u) ? 1 : tarc.phase == AP_BREAK || tarc.phase == AP_DROP ? -1 : 0;
}
static const char *tarc_name(void) { static const char *const N[5] = {"RISE", "PEAK", "DROP", "BREAK", "RECOVER"}; return N[tarc.phase % 5u]; }
/* TIDE hook H18: a multi, project or pattern load into the parts of mask: the arc starts again at RISE */
static void tide_loaded(uint32_t mask)
{
    for (uint32_t k = 0; k < NSHOWN; k++)
        if ((mask >> k) & 1u)
            tide_mu[k] = 0;                              /* (a factory multi's load sets tide_mu after this: multi.c project_load) */
    tarc.run = 0;
}
