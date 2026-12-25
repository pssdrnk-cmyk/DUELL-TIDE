/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ATMOS (b22): places, not notes. One voice that plays a SCENE: rain, wind, insects, a city, a plane, the sea, whales, a submarine's sonar, space, a voice that is not one, a climb without an end. Every scene is made as it
 * sounds (no recording), has four knobs of its own (E2..E5, named by the scene: atmos_desc) and two that all share:
 *   KEY    the scene's pitches on the held note, its fifth and octaves: what sounds on (a whistle, an engine) bends there, of what happens (drops, calls, pings) that share is
 *          exactly on it (at_key, at_land). 0: as in nature, from 100 up all of it
 *   BEAT   when the scene's events come: FREE as in nature, or on every 1/16 .. 4 BAR line of the clock
 * A new note is an event too: the scene answers at once, in the new key.
 *
 * This file is the frame: knobs, key, clock, the fade between two scenes, the way to the voice. The scenes are in at_air.c (rain, wind, insects), at_city.c (city, plane), at_sea.c, at_deep.c (whale, sonar),
 * at_space.c and at_odd.c (uncanny, endless), one function each, their state in at_*_st.h:
 *     static void at_NAME(atmos_t *S, int32_t *b)      adds one block (CTL = 32 samples at FS) to b, full scale +-32767 (the frame clips softly above it)
 * It runs once a block from RAM range X: it may call only what is in RAM (the helpers here and in dsp.c that are inline, pitch_inc, div_samples, lchaos_step), no 64-bit division, no pointer to a function
 * or to flash code. Its own state is its member of S->u, all zero when the scene starts (S->n is 0 in that block, so a scene can set itself up). */
enum { AS_RAIN, AS_WIND, AS_BUGS, AS_CITY, AS_PLANE, AS_SEA, AS_WHALE, AS_SONAR, AS_SPACE, AS_ODD, AS_CLIMB, AS_N };
static const char *const N_ATMOS[AS_N] = {"RAIN", "WIND", "INSECTS", "CITY", "PLANE", "SEA", "WHALE", "SONAR", "SPACE", "UNCANNY", "ENDLESS"};
static const char *const N_ATBEAT[8] = {"FREE", "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BAR", "4 BAR"};
static const uint8_t AT_LINE[8] = {0, 1, 2, 4, 8, 16, 32, 64};   /* .. in 16ths */
static uint32_t div_samples(uint32_t div);              /* (fx.c) */
static uint32_t clk_pos, clk_step;                      /* (seq.c: the transport's place in the 16th, the 16th of the bar) */
static volatile uint32_t beat_n;                        /* (seq.c: the beat of the bar; tide.h's sqm_bar: the bars since PLAY) */
static void lchaos_step(lchaos_t *c, int32_t dt);

#define AT_BLK(ms) ((ms) * 1378 / 1000)                 /* milliseconds in blocks */
typedef struct {
    int16_t s, c;                                       /* a sine as a rotation (two multiplies a sample) */
    int16_t k;                                          /* its step, 2 sin(pi f / FS), Q15 */
    int16_t a;                                          /* its amplitude, Q15 */
} at_tone_t;

typedef struct atmos_s atmos_t;
#include "at_state.h"                                   /* each scene's own state: at_NAME_t */

struct atmos_s {
    /* what the frame gives a scene, new every block */
    int32_t k[4];                                       /* its four knobs, smoothed (20 ms), 0..32767 */
    int32_t key;                                        /* KEY, 0..32767 */
    int32_t root;                                       /* the held note, 1/16 semitone (note * 16; bends and glides are in it) */
    uint32_t n;                                         /* blocks since the scene started (0: its first) */
    uint8_t hit;                                        /* a new note was played (stays 1 until the scene takes it: at_due does) */
    uint8_t line;                                       /* a BEAT line falls in this block (never with BEAT FREE) */
    uint8_t beat;                                       /* BEAT as chosen, 0 FREE */
    uint8_t vel;                                        /* the note's velocity (its loudness is applied by the voice already) */
    uint8_t kick;                                       /* a kick in this block: its velocity, 0 none (the part's SIDECHAIN note, as GROUND hears it: ground_run.c ground_hear) */
    uint8_t kin;                                        /* (the frame's: the kick on its way) */
    int32_t togo, per;                                  /* blocks to the next BEAT line and between two (0 with FREE) */
    /* what a scene may set */
    int32_t pan;                                        /* where the scene's moving thing is: -16384 left .. 16384 right (the frame smooths it) */
    int32_t rng;                                        /* noise32(&S->rng) */
    /* the wind all outdoor scenes share: at_wind */
    int32_t g, gt;
    int16_t f, ft, gn, fn;
    /* the frame's own */
    int32_t ks[5], pans, fr;
    int16_t fade;
    uint8_t sc, st, want, clk;
    int32_t next;                                       /* at_due's */
    int32_t dc;                                         /* the output's mean, Q10 */
    int32_t shp;                                        /* TIMBRE of the part's LFOs and envelopes, in 1/256 of a knob's step */
    int16_t buf[CTL];
    union {
        at_rain_t rain;
        at_wind_t wind;
        at_bugs_t bugs;
        at_city_t city;
        at_plane_t plane;
        at_sea_t sea;
        at_whale_t whale;
        at_sonar_t sonar;
        at_space_t space;
        at_odd_t odd;
        at_climb_t climb;
    } u;
};
ENG_MEM_FITS("ATMOS", sizeof(atmos_t));

/* ------------------------------------------------- the scenes' helpers --- */
static inline __attribute__((always_inline)) int32_t at_white(atmos_t *S) { return (int32_t)noise32(&S->rng) >> 16; }   /* +-32767 */
static __attribute__((noinline)) uint32_t at_rnd(atmos_t *S, uint32_t n) { return ((noise32(&S->rng) >> 16) * n) >> 16; }   /* 0 .. n - 1, n <= 65536 */

/* one block of a tone added to b, its amplitude in a line to a1 (Q15) */
static __attribute__((noinline)) void at_run(at_tone_t *v, int32_t a1, int32_t *b)
{
    int32_t s = v->s, c = v->c, k = v->k, a = v->a * 32, d = a1 - v->a;
    uint32_t i;
    for (i = 0; i < CTL; i++) {
        a += d;
        s += (k * c) >> 15;
        c -= (k * s) >> 15;
        b[i] += (s * (a >> 5)) >> 13;                   /* (s is half scale) */
    }
    v->s = (int16_t)s;
    v->c = (int16_t)c;
    v->a = (int16_t)a1;
}
/* the tone's pitch from a phase step (pitch_inc's), up to 7 kHz; zero 1: it starts at a zero crossing (only while it is silent) */
static __attribute__((noinline)) void at_tune(at_tone_t *v, uint32_t inc, int zero)
{
    v->k = (int16_t)(2 * sine_i(inc >> 1));
    if (zero) {
        v->s = 0;
        v->c = 16384;
    }
}
/* the held note's root, fifth or an octave of them next to p (1/16 semitone) */
static __attribute__((noinline)) int32_t at_near(const atmos_t *S, int32_t p)
{
    int32_t d = p - S->root, o = S->root;
    while (d < 0)
        d += 192, o -= 192;
    while (d >= 192)
        d -= 192, o += 192;
    return o + (d < 56 ? 0 : d < 152 ? 112 : 192);
}
/* a pitch that is held (a whistle, a hum, an engine): KEY bends p there, all the way from 100 up */
static inline __attribute__((always_inline)) int32_t at_key(const atmos_t *S, int32_t p) { return p + mulq15(at_near(S, p) - p, S->key + (S->key >> 14)); }
/* a pitch that happens (a drop, a call, a ping, where a glide ends): half way there would be out of tune, so KEY is how many of them are on the note, the others stay wild (the same p always the same way: it may be asked again while it sounds) */
static __attribute__((noinline)) int32_t at_land(const atmos_t *S, int32_t p) { return (int32_t)(((uint32_t)p * 0x9E3779B9u) >> 17) < S->key ? at_near(S, p) : p; }
static inline uint32_t at_inc(int32_t p) { return pitch_inc((uint32_t)clamp(p, 0, 2047)); }
static __attribute__((noinline)) int32_t at_step(int32_t p) { return (int32_t)pitch_inc((uint32_t)p & 2047u); }   /* the same, small, for a p that stays in 0 .. 2047 */
/* does an event start in this block? A new note: yes. BEAT: on its lines. FREE: about every `mean` blocks, no two waits alike (half to one and a half) */
static __attribute__((noinline)) int at_due(atmos_t *S, int32_t mean)
{
    int due;
    if (S->next > 2 * mean)                             /* (the knob was turned: not the old, long wait) */
        S->next = mean;
    due = S->hit || S->line || (!S->beat && --S->next <= 0);
    if (due) {
        S->hit = 0;
        S->next = (mean >> 1) + (int32_t)at_rnd(S, (uint32_t)clamp(mean, 1, 65535));
    }
    return due;
}
/* the wind now, Q15: slow turns (one in four a real gust, faster up than down) and a flutter ten times as fast; `calm` is its least */
static __attribute__((noinline)) int32_t at_wind(atmos_t *S, int32_t calm)
{
    uint32_t r;
    if (--S->gn <= 0) {
        r = noise32(&S->rng);
        S->gn = (int16_t)(1400 + (r & 4095u));
        S->gt = (int32_t)((r >> 22 & 3u ? 5000u : 24000u) + (r >> 24 & 31u) * 270u) << 9;
    }
    S->g += (S->gt - S->g) >> (S->gt > S->g ? 10 : 11);
    if (--S->fn <= 0) {
        r = noise32(&S->rng);
        S->fn = (int16_t)(50 + (r >> 12 & 255u));
        S->ft = (int16_t)(16000 + (r >> 8 & 0x3FFFu));
    }
    S->f += (int16_t)((S->ft - S->f) >> 6);
    return calm + mulq15(mulq15(S->g >> 9, S->f), 32767 - calm);
}
/* a block made at a half (sh 1) or a quarter (sh 2) of the rate (CTL >> sh samples in x) drawn in straight lines onto b; *y holds the last one */
static __attribute__((noinline)) void at_up(const int32_t *x, uint32_t sh, int32_t *y, int32_t *b)
{
    int32_t y0 = *y, d;
    uint32_t i, j;
    for (i = 0; i < CTL >> sh; i++) {
        d = x[i] - y0;
        for (j = 1; j <= 1u << sh; j++)
            *b++ += y0 + ((d * (int32_t)j) >> sh);
        y0 = x[i];
    }
    *y = y0;
}

/* a scene's own functions are made for size. (minsize also calls what is `inline`, in flash: only the frame's helpers in these) */
#ifdef __clang__
#define AT_FN static __attribute__((noinline, minsize))
#else
#define AT_FN static __attribute__((noinline))
#endif
#include "at_air.c"
#include "at_city.c"
#include "at_sea.c"
#include "at_deep.c"
#include "at_space.c"
#include "at_odd.c"

/* ------------------------------------------------------------ the frame --- */
static __attribute__((noinline)) void atmos_clock(atmos_t *S, uint32_t line)      /* the BEAT lines: the transport's own 16ths while it runs, else counted at its tempo */
{
    uint32_t q = div_samples(2), on = song.playing && clk_pos != 0xFFFFFFFFu, was = S->st, left;
    if (on) {
        S->st = (uint8_t)(sqm_bar * 16u + clk_step + ((beat_n * 4u + 8u - clk_step) & ~15u));   /* (the song's own bars; the beat's count turns over a moment before or after the 16ths': the bar next to it) */
        S->fr = (int32_t)clk_pos;
    } else if ((S->fr += CTL) >= (int32_t)q) {
        S->fr = S->fr - (int32_t)q < (int32_t)q ? S->fr - (int32_t)q : 0;
        S->st++;
    }
    S->st &= 63u;
    left = line - (S->st & (line - 1u));
    S->line = line && !(S->st & (line - 1u)) && (was != S->st || on > S->clk);   /* (PLAY is a line, STOP is none) */
    S->clk = (uint8_t)on;
    S->per = (int32_t)(line * q / CTL);
    S->togo = line ? ((int32_t)(left * q) - S->fr) >> 5 : 0;
}
static void atmos_note_on(track_t *t, voice_t *v)
{
    atmos_t *S = ENG_MEM((uint32_t)(t - trk));
    if (!S)
        return;
    S->hit = 1;
    S->vel = (uint8_t)v->vel;
    S->root = v->pitch16;
}
static void atmos_block(track_t *t)                     /* once a block, before the voice (engine_t.block) */
{
    uint32_t p = (uint32_t)(t - trk), i, sc = (uint32_t)clamp(t->p[P_E0], 0, AS_N - 1);
    atmos_t *S;
    int32_t b[CTL], a, d;
    if (p >= NLIVE)
        return;
    S = ENG_MEM(p);
    if (!S->want) {                                     /* (no voice played the last one: the place stands still, and does not hear) */
        S->kin = 0;
        return;
    }
    S->want = 0;
    if (!S->rng) {                                      /* a new part: each its own, so the same rain on both is two rains */
        S->rng = (int32_t)(0x5EED0A17u + p * 0x9E3779B9u);
        S->g = 8 << 20;
        S->f = 24000;
        S->sc = 255;
    }
    if (S->sc != sc) {                                  /* another scene: out in 45 ms, in in 90 */
        S->fade = (int16_t)(S->sc == 255u || S->fade < 512 ? 0 : S->fade - 512);
        if (!S->fade) {
            memset(&S->u, 0, sizeof S->u);
            S->sc = (uint8_t)sc;
            S->n = 0;
            S->next = 0;
            S->pan = 0;
        }
    } else
        S->fade = (int16_t)(S->fade > 32767 - 256 ? 32767 : S->fade + 256);
    for (i = 0; i < 5u; i++) {
        a = t->p[P_E1 + i] << 8;
        if (!i)                                         /* (TIMBRE of an LFO or an envelope: the scene's first knob) */
            a = clamp(a + S->shp, 0, 127 << 8);
        S->ks[i] = S->n ? S->ks[i] + ((a - S->ks[i]) >> 4) : a;
        a = (S->ks[i] * 258) >> 8;
        if (i == 4u)                                    /* (KEY: everything on the note from 100 up) */
            a += (a * 9) >> 5;
        *(i < 4u ? &S->k[i] : &S->key) = a > 32767 ? 32767 : a;
    }
    S->beat = (uint8_t)(t->p[P_E6] & 7);
    S->kick = S->kin;
    S->kin = 0;
    atmos_clock(S, AT_LINE[S->beat]);
    for (i = 0; i < CTL; i++)
        b[i] = 0;
    switch (S->sc) {
    case AS_RAIN: at_rain(S, b); break;
    case AS_WIND: at_windy(S, b); break;
    case AS_BUGS: at_bugs(S, b); break;
    case AS_CITY: at_city(S, b); break;
    case AS_PLANE: at_plane(S, b); break;
    case AS_SEA: at_sea(S, b); break;
    case AS_WHALE: at_whale(S, b); break;
    case AS_SONAR: at_sonar(S, b); break;
    case AS_SPACE: at_space(S, b); break;
    case AS_ODD: at_odd(S, b); break;
    default: at_climb(S, b); break;
    }
    S->n++;
    d = clamp(S->pan, -16384, 16384) - S->pans;
    S->pans += d >> 5;
    for (i = 0; i < CTL; i++) {                         /* (a voice that bends itself leans to one side: what stands still is taken out) */
        a = clamp(b[i], -65536, 65535) - (S->dc >> 10);
        S->dc += a;
        S->buf[i] = (int16_t)(mulq15(softclip(a), S->fade));
    }
}
static void atmos_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    atmos_t *S = ENG_MEM((uint32_t)(t - trk));
    uint32_t i;
    (void)v;
    if (!S)
        return;
    S->want = 1;
    S->root = m->pitch16;
    S->shp = m->shape - (64 << 8);
    AMP_RUN(m, ag, ad);
    for (i = 0; i < n; i++, ag += ad)
        out[i] += voice_ampg(S->buf[i], ag);
}
/* what the scene's moving thing adds to the part's pan this block (fx_mix.c part_fx), Q8 of PAN's steps */
static inline int32_t atmos_pan(const track_t *t)
{
    uint32_t p = (uint32_t)(t - trk);
    return p < NLIVE && t->engine == ENGI_ATMOS && eng_mem_owner[p] == ENGI_ATMOS + 1u ? ((const atmos_t *)ENG_MEM(p))->pans : 0;
}

/* the scenes' four knobs: only their names change with the scene */
#define AT_K(l) {l, F_PCT, 0, 0, 127, 64, 0}
static const param_desc_t AT_DESC[AS_N][4] = {
#include "at_knobs.h"
};
static const param_desc_t *atmos_desc(const track_t *t, uint32_t k)
{
    return k - 1u < 4u ? &AT_DESC[clamp(t->p[P_E0], 0, AS_N - 1)][k - 1u] : 0;
}
_Static_assert(AS_N == 11, "SCENE's range below");
static const engine_t ENG_ATMOS = {
    .name = "ATMOS",
    .page_title = {"SCENE", "PLACE"},
    .edit = {
        {"SCENE", F_ENUM, 0, 0, 10, 0, N_ATMOS},
        {"ONE", F_PCT, 0, 0, 127, 64, 0},            /* (these four are named by the scene: atmos_desc) */
        {"TWO", F_PCT, 0, 0, 127, 64, 0},
        {"THREE", F_PCT, 0, 0, 127, 64, 0},
        {"FOUR", F_PCT, 0, 0, 127, 64, 0},
        {"KEY", F_PCT, 0, 0, 127, 100, 0},
        {"BEAT", F_ENUM, 0, 0, 7, 0, N_ATBEAT},
        {"-", F_INT, 0, 0, 0, 0, 0},                 /* unused */
    },
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .poly = 1,
    .note_on = atmos_note_on,
    .render = atmos_render,
    .desc = atmos_desc,
    .block = atmos_block,
    .mem = sizeof(atmos_t),
    .ufilt = 1,
};
