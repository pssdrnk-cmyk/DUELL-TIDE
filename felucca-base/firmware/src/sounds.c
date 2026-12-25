/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL factory sounds: the sounds the browser lists, in place of Felucca's presets (engine_t.presets,
 * which stay compiled for the host tests' renders and nothing else of the product reads).
 *
 * Format (build/gen/duell_sounds.h, written by tools/gen_duell_sounds.py from tools/duell_sounds.py): a sound is a name
 * (<= 12 characters), its engine, category (category.c CAT_*), flags, and a sparse stream of signed value bytes plus
 * losslessly delta-coded parameter IDs, on top of INIT: every sound parameter at its default (params.c TP; the engine's
 * EDIT defaults for P_E0..P_E7).
 * Arp settings and the trim are pairs like any other (ui.c apply_preset_to: a factory sound sets its TRIM, its loudness
 * (the PATCH TRIM; the player's mixer LEVEL is not a sound's), and an arp sound lends the arp: ds_arp).
 *
 * Identity: sound k of engine e (k = its factory index, append-only per engine in duell_sounds.py) is DS_SOUNDS[DS_ENG_AT[e]
 * + k]; t->preset holds k (as it held the preset number), favourites (favorites.c), saved copies (upreset.c up_shadow) and
 * the End B seed (ds_seed) use (e, k). An engine with no sound: k is 0 and the sound is INIT (ui.c apply_preset_to).
 * The browse order is DS_LIST (category-major: BASS LEAD PAD PLUCK KEYS FX OTHER, then ENGINE_ORDER, then name), engines
 * this build hides (eng_ok) left out.
 *
 * End B of a factory sound (morph.c morph_rebase_part): a sound loaded with no End B of its own (not a stored sound) rolls
 * B from seed ds_seed(e, k) at AMOUNT ds_amount(e, k), SMART (never WILD), PITCH and ARP off, part 1's stream: the same B on
 * every load, on either part. Both are the sound's own (duell_sounds.py 'bseed', 'bamt': the AMOUNT by category, the seed
 * picked by tests/sound_audit.c SOUND_BSEED=1 so B sits within a few dB of A's loudness and its brightness in both SPLIT and
 * STEREO); a sound without a 'bseed' uses a hash of (e, k). A stored sound keeps its saved B (or a fresh roll, as before). */
typedef struct {
    uint8_t id;                  /* P_* */
    int8_t v;
} ds_pair_t;
typedef struct {
    uint32_t bit;                /* next encoded field in DS_PACKED */
    uint32_t i;
    uint8_t id;
} ds_iter_t;
typedef struct {                 /* 12 B a sound */
    uint32_t at:24, np:8;        /* first bit in its DS_PACKED stream; pairs */
    uint16_t name_at;            /* its name: offset in DS_NAMES (DS_NAME) */
    uint16_t bseed;              /* End B: the seed (0: the hash of (engine, index)) */
    uint8_t eng, cat:4, flags:4; /* engine index, CAT_*, DSF_* */
    uint8_t bamt;                /* End B: the AMOUNT (%) */
    uint8_t tamt;                /* TIDE: the factory End B's MUSICAL AMOUNT (0: MM_AMOUNT, tide.h TIDE_FACTORY_BAMT) */
} ds_sound_t;
_Static_assert(sizeof(ds_sound_t) == 12, "ds_sound_t");
#define DS_TAMT(x) , x              /* (the generator writes a sound's 'tamt' through this) */
#define DSF_MONO 1u              /* (informative: the generator wrote VOICE LEG) */
#define DSF_ARP 2u               /* sets the arp (a pair in P_AMODE .. P_AORDER) */
#define DSF_KEYS 4u              /* sets the chord keys (a pair in P_CHRD, P_VOIC; never a scale: it is the instrument's, core.h): lent like the arp (ui.c ds_keys) */
#define DSF_TEXT 8u              /* an FX sound that is a texture or a drone (duell_sounds.py text=True): TIDE's JOURNEY family TEXT (tide_ui.c fam_of_sound); an FX without it is a one-shot */
_Static_assert(DSF_TEXT < 16u, "ds_sound_t.flags holds four");
#include "duell_sounds.h"
#define DS_NAME(s) (DS_NAMES + (s)->name_at)
_Static_assert(sizeof DS_NAMES <= UINT16_MAX, "duell_sounds.h: the names fit ds_sound_t.name_at");
_Static_assert(DS_NENG >= NENGINES && DS_N <= 255u, "duell_sounds.h: DS_ENG_AT covers every engine, DS_LIST bytes");
_Static_assert(DS_PACKED_BITS <= 0xFFFFFFu, "duell_sounds.h: packed sound bit offsets fit ds_sound_t.at");

#define DS_NONE 255u             /* t->preset: the part's sound came from no factory sound (its name reads INIT) */
static uint32_t ds_count(uint32_t e) { return e < NENGINES ? (uint32_t)(DS_ENG_AT[e + 1u] - DS_ENG_AT[e]) : 0u; }
static const ds_sound_t *ds_get(uint32_t e, uint32_t k) { return k < ds_count(e) ? &DS_SOUNDS[DS_ENG_AT[e] + k] : 0; }
static const char *ds_name(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s ? DS_NAME(s) : "INIT";
}
static uint32_t ds_cat_of(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s ? s->cat : 0u;      /* (none: the caller's default) */
}
static int ds_arp_id(uint32_t id) { return id >= P_AMODE && id <= P_AORDER; }
static int ds_key_id(uint32_t id) { return id == P_CHRD || id == P_VOIC; }
/* Read an MSB-first field. The generated index and pair count ensure no read starts past DS_PACKED_BITS. */
static uint32_t ds_bits(uint32_t *at, uint32_t n)
{
    uint32_t v = 0;
    while (n--) {
        v = (v << 1) | ((DS_PACKED[*at >> 3] >> (7u - (*at & 7u))) & 1u);
        ++*at;
    }
    return v;
}
static void ds_iter_start(const ds_sound_t *s, ds_iter_t *it)
{
    it->bit = s->at;
    it->i = 0;
    it->id = s->np ? (uint8_t)ds_bits(&it->bit, 8u) : 0u;
}
static int ds_iter_next(const ds_sound_t *s, ds_iter_t *it, ds_pair_t *q)
{
    uint32_t raw;
    if (it->i >= s->np)
        return 0;
    if (it->i) {
        raw = ds_bits(&it->bit, 4u);
        if (raw == 15u)
            it->id = (uint8_t)ds_bits(&it->bit, 8u);
        else
            it->id = (uint8_t)(it->id + raw + 1u);
    }
    raw = ds_bits(&it->bit, 8u);
    q->id = it->id;
    q->v = (int8_t)(raw < 128u ? (int32_t)raw : (int32_t)raw - 256);
    ++it->i;
    return 1;
}
/* sound s's pairs into p (kind: 1 the arp's pairs only, 2 the scale / chord keys' only, 0 every other one) */
static void ds_put(const ds_sound_t *s, int16_t *p, int kind)
{
    ds_iter_t it;
    ds_pair_t q;
    ds_iter_start(s, &it);
    while (ds_iter_next(s, &it, &q)) {
        if (q.id < P_COUNT && (ds_arp_id(q.id) ? 1 : ds_key_id(q.id) ? 2 : 0) == kind)
            p[q.id] = q.v;
        else if (q.id >= XW_BASE && q.id < XW_BASE + NX && !kind)   /* an extension slot (ext.h XV): a pair of wide id 128 + k (cloud job B) */
            p[q.id] = q.v;
    }
}
static int32_t ds_value(const ds_sound_t *s, uint32_t id, int32_t def)   /* sound s's value of id, def if it has none */
{
    ds_iter_t it;
    ds_pair_t q;
    if (!s)
        return def;
    ds_iter_start(s, &it);
    while (ds_iter_next(s, &it, &q))
        if (q.id == id)
            return q.v;
    return def;
}

/* factory sound k of an engine that was cut (engconv.c): its index on engine ne, where it was moved to; DS_NONE: it is not there (the sound was turned into another kind) */
static uint32_t ds_moved(uint32_t e, uint32_t k, uint32_t ne)
{
    uint32_t i;
    for (i = 0; i < DS_NMOVED; i++)
        if (DS_MOVED[i][0] == e && DS_MOVED[i][1] == k)
            return DS_MOVED[i][2] == ne ? DS_MOVED[i][3] : DS_NONE;
    return DS_NONE;
}

/* the browse list: DS_LIST without the engines this build hides */
static uint32_t ds_list_n(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < DS_N; i++)
        n += (uint32_t)eng_ok(DS_SOUNDS[DS_LIST[i]].eng);
    return n;
}
static uint32_t ds_list_at(uint32_t n, uint32_t *k)    /* entry n -> its engine, *k its factory index */
{
    uint32_t i;
    for (i = 0; i < DS_N; i++) {
        const ds_sound_t *s = &DS_SOUNDS[DS_LIST[i]];
        if (eng_ok(s->eng) && !n--) {
            *k = DS_LIST[i] - DS_ENG_AT[s->eng];
            return s->eng;
        }
    }
    *k = 0;
    return 0;
}
static uint32_t ds_list_rank(uint32_t e, uint32_t k)   /* (e, k)'s entry, 0xFFFFFFFF none */
{
    uint32_t i, n = 0;
    if (k >= ds_count(e) || !eng_ok(e))
        return 0xFFFFFFFFu;
    for (i = 0; i < DS_N; i++) {
        if (DS_LIST[i] == DS_ENG_AT[e] + k)
            return n;
        n += (uint32_t)eng_ok(DS_SOUNDS[DS_LIST[i]].eng);
    }
    return 0xFFFFFFFFu;
}

/* where v stands in a table of n (n: nowhere): the number, from 0, of a factory sound in DS_SHOW and of a slot in OWN_SLOT (upreset.c num_label) */
static uint32_t tab_at(const uint8_t *t, uint32_t n, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < n && t[i] != v; i++)
        ;
    return i;
}
/* the hash seed of (e, k): 1..65535 (so neighbours roll unalike) */
static uint32_t ds_hash(uint32_t e, uint32_t k)
{
    uint32_t x = (e + 1u) * 0x9E3779B1u ^ (k + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return 1u + x % 65535u;
}
/* the End B seed of factory sound (e, k): 1..65535, fixed: its 'bseed', else the hash */
static uint32_t ds_seed(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bseed ? s->bseed : ds_hash(e, k);
}
#if !DUELL_BENCH
/* the End B of factory sound (e, k) as exact values: its block (build/gen/duell_sounds.h DS_ENDB, the format of a patch record's End B, morph.c morph_bv_load), 0 = none (rolled from the seed).
 * The bench builds keep the seed roll (flash) */
static const uint8_t *ds_endb(uint32_t e, uint32_t k)
{
    uint32_t g;
    if (!ds_get(e, k))
        return 0;
    g = DS_ENG_AT[e] + k;
    return DS_ENDB_AT[g + 1u] > DS_ENDB_AT[g] ? DS_ENDB + DS_ENDB_AT[g] : 0;
}
#endif
/* the End B AMOUNT of factory sound (e, k) (%) */
static uint32_t ds_amount(uint32_t e, uint32_t k)
{
    const ds_sound_t *s = ds_get(e, k);
    return s && s->bamt ? s->bamt : 12u;
}
