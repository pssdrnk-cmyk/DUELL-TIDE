/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Shared DSP building blocks for the Felucca engines (all fixed point).
 * Voice output convention: add sample * amp to out[], where a full-scale
 * oscillator at amp = 1.0 (Q15 32767) contributes VOICE_FS. */
#define VOICE_FS 24000           /* per-voice level: one voice peaks near -6 dBFS before the master */

#define Q15_FROM_127(v) ((v) * 258)   /* a 0..127 setting as Q15 (127 gives 32,766, not 32,768: the 28 sites keep their values; the exact map is ins_mixq, fx.c; audit U07) */
static inline int32_t mulq15(int32_t a, int32_t b) { return (a * b) >> 15; }
static inline int32_t mulq15r(int32_t a, int32_t b) { return (a * b + 16384) >> 15; }   /* rounded to the nearest (the delay feedback: the repeats do not lose a little at each pass) */
/* a * k / 65536 without 64-bit: a up to 2^31, k Q16 */
static inline int32_t mulq16(int32_t a, uint32_t k)
{
    return (int32_t)(((a >> 16) * (int32_t)k) + (int32_t)(((uint32_t)(a & 0xFFFF) * k) >> 16));
}
/* a * b >> sh exactly, for signals that can pass 16 bits (the 64-bit product: on the device one signed multiply and one shift of the register pair, as many instructions as the 32-bit form) */
static inline __attribute__((always_inline)) int32_t mulsh(int32_t a, int32_t b, uint32_t sh) { return (int32_t)(((int64_t)a * b) >> sh); }
static inline int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* sine, linearly interpolated between the 1024 table points (plain lookup: THD -55 dB) */
static inline int32_t sine_i(uint32_t ph)
{
    uint32_t i = ph >> 22;
    int32_t a = SINE[i], b = SINE[(i + 1u) & 1023u];
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
#define osc_sine sine_i          /* the oscillators' sine is this lookup: one copy in the hot code */

/* polyBLEP residual (Q15) around a wrap of a phase accumulator */
static inline int32_t blep(uint32_t ph, uint32_t inc)
{
    uint32_t d = inc >> 15;
    int32_t x;
    if (!d)
        return 0;
    if (ph < inc) {
        x = (int32_t)(ph / d);                       /* 0..32767 */
        return x + x - ((x * x) >> 15) - 32768;
    }
    if (ph > 0xFFFFFFFFu - inc) {
        x = -(int32_t)((0xFFFFFFFFu - ph) / d);       /* -32767..0 */
        return ((x * x) >> 15) + x + x + 32768;
    }
    return 0;
}

static inline int32_t osc_saw(uint32_t ph, uint32_t inc)
{
    return ((int32_t)(ph >> 16) - 32768) - blep(ph, inc);
}

static inline int32_t osc_pulse(uint32_t ph, uint32_t inc, uint32_t pw)
{
    return (osc_saw(ph, inc) - osc_saw(ph + pw, inc)) >> 1;
}

/* ANALOG PWM's width (audit P09): 50 % at rest, the TIMBRE routings (shape, Q8: 64 << 8 = rest) move it +-25 %, and the PW card (pwk 0..127) adds up to 40 % (to 90 % duty; 0 = the 50 %
 * every stored sound has). Saturates below 100 % where the two together would wrap */
static inline uint32_t pulse_pw(int32_t shape, int32_t pwk)
{
    uint32_t b = (uint32_t)pwk * 13631488u, a = 0x80000000u + (uint32_t)((shape - (64 << 8)) * 32768) + b;
    return a < b ? 0xFF000000u : a;
}

static inline int32_t osc_tri(uint32_t ph)
{
    int32_t s = (int32_t)(ph >> 15);                 /* 0..131071 */
    return s < 65536 ? s - 32768 : 98303 - s;
}

/* tanh(x / 32768) * 32767, linearly interpolated (a plain lookup gives
 * 256-unit steps, audible on quiet signals) */
static inline int32_t softclip(int32_t x)
{
    int32_t a = x < 0 ? -x : x, i = a >> 8, y;
    if (i >= 256)
        y = TANH_Q15[256];                           /* continuous with the table */
    else
        y = TANH_Q15[i] + (((TANH_Q15[i + 1] - TANH_Q15[i]) * (a & 255)) >> 8);
    return x < 0 ? -y : y;
}

/* xorshift32 on a signed state word */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line: range X may not call the flash */
#endif
static inline uint32_t noise32(int32_t *st)
{
    uint32_t s = (uint32_t)*st;
    xs32(&s);
    *st = (int32_t)s;
    return s;
}

/* Random draws of the VOICE stage. The first LFO_SHARED_RNG parts draw from the shared generator (libc.c rng(), the one the events, the arp and the
 * note-on seeds use); the other parts keep a generator of their own in *st (seeded on first use), so that no two parts' stages touch the same state */
#define LFO_SHARED_RNG 1u
static uint32_t part_rand(track_t *t, uint32_t *st)
{
    uint32_t s = *st ? *st : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    return *st = xs32(&s);
}

/* the CHAOS LFO's system (voice.c lchaos_tick says what it is); GROUND's slow drift steps one of its own (eng_ground.c) */
typedef struct { int32_t x, y, z, hold; } lchaos_t;
static void lchaos_step(lchaos_t *c, int32_t dt)        /* dt: Q16 units of the system's time */
{
    int32_t dx = 10 * (c->y - c->x);
    int32_t dy = (int32_t)(((int64_t)c->x * ((28 << 16) - c->z)) >> 16) - c->y;
    int32_t dz = (int32_t)(((int64_t)c->x * c->y) >> 16) - c->z * 8 / 3;
    c->x += (int32_t)(((int64_t)dx * dt) >> 16);
    c->y += (int32_t)(((int64_t)dy * dt) >> 16);
    c->z += (int32_t)(((int64_t)dz * dt) >> 16);
}
static int32_t lchaos_out(int32_t x) { return clamp((int32_t)(((int64_t)x * 51) >> 11), -32767, 32767); }   /* (x / 40.2: +-20 full scale) */

/* Trapezoidal SVF (A. Simper), unconditionally stable. Coefficients per block: the state update is
 * v1 = ic1 + ((b1 ic1 + a2 v3) >> sh), v2 = ic2 + ((a2 ic1 + a3 v3) >> sh), v3 = in - ic2 (b1 = a1 - 1, the damping term, small
 * at low cutoffs). Below ~1 kHz the coefficients are tiny (a3 = g^2 / den: 0 in Q13 under 100 Hz), so sh = 13 + s gives them s more bits,
 * s picked so that a2 stays under 3072 (signals stay within +-150000: the products fit in 32 bits). */
typedef struct { int32_t b1, a2, a3, sh; } tsvf_t;
static inline void tsvf_coef_k(tsvf_t *c, int32_t cut, int32_t k)   /* cut: 0..127 << 8, k: damping Q12 */
{
    uint32_t i, g, gk, den, s = 0;
    int32_t a2;
    cut = clamp(cut, 0, 127 << 8);
    i = (uint32_t)cut >> 8;
    g = SVF_G[i];                                      /* Q14 */
    if (i < 127)                                       /* between table points: sweeps without 128 steps */
        g += (uint32_t)(((int32_t)SVF_G[i + 1] - (int32_t)g) * (cut & 255) >> 8);
    gk = g + ((uint32_t)k << 2);                       /* g + k, Q14 */
    den = (1u << 14) + ((g * gk) >> 14);               /* 1 + g (g + k) */
    while (s < 8u && (g << s) < 3072u)
        s++;
    a2 = (int32_t)((g << (13 + s)) / den);             /* g / den, Q(13 + s) */
    c->a2 = a2;
    c->a3 = (int32_t)(((uint32_t)a2 * g) >> 14);
    c->b1 = -(int32_t)(((uint32_t)a2 * gk) >> 14);
    c->sh = (int32_t)(13 + s);
}

/* amplitude ramp over the block. Blocks are always CTL long, so x / CTL is a
 * shift (rounded towards zero, as a division); the compiler at -Os keeps
 * even constant divisions as a hardware divide, once per sample and voice */
#define CTL_LOG2 5
#if (1 << CTL_LOG2) != CTL
#error "CTL_LOG2 does not match CTL"
#endif
static inline int32_t amp_at(const vmod_t *m, uint32_t i)
{
    int32_t x = (m->amp1 - m->amp0) * (int32_t)i;
    return m->amp0 + ((x + ((x >> 31) & (CTL - 1))) >> CTL_LOG2);
}

/* a voice's sample s (Q15) at the amplitude ramp's sample i, scaled to the voice level (VOICE_FS);
 * engines whose signal peaks near half scale add it << 1 */
static inline int32_t voice_amp(int32_t s, const vmod_t *m, uint32_t i)
{
    return mulq15(mulq15(s, amp_at(m, i)), VOICE_FS);
}

/* The same ramp as one running sum in two locals, for a loop over the whole block: g at the block's start and the step d a sample. g >> CTL_LOG2 is amp_at(m, i) exactly
 * (that rounds towards zero, so a falling ramp starts CTL - 1 higher). voice_amp reads m and multiplies again for every sample, as out[] may alias m */
#define AMP_RUN(m, g, d) int32_t d = (m)->amp1 - (m)->amp0, g = (m)->amp0 * CTL + ((d >> 31) & (CTL - 1))
static inline int32_t voice_ampg(int32_t s, int32_t g) { return mulq15(mulq15(s, g >> CTL_LOG2), VOICE_FS); }

/* linear up to k, then a soft knee: only the peaks above k saturate (|y| - k must stay < 2^30) */
static inline int32_t soft_knee(int32_t y, int32_t k)
{
    int32_t a = y < 0 ? -y : y;
    if (a <= k)
        return y;
    a = k + (softclip((a - k) * 2) >> 1);
    return y < 0 ? -a : a;
}

/* phase increment of pitch16 (1/16 semitone) plus ct cents: whole 1/16 semitones from the table,
 * the rest (and fine, in 1/4096) as a factor (1 ct = 2.367 / 4096) */
static inline uint32_t cents_inc(int32_t pitch16, int32_t ct, int32_t fine)
{
    int32_t d16 = ct * 16 / 100, rem = ct * 16 - d16 * 100;          /* rem: 1/1600 semitone */
    uint32_t inc = pitch_inc(clamp(pitch16 + d16, 0, 2047));
    return inc + (uint32_t)((int32_t)(inc >> 12) * (rem * 2367 / 16000 + fine));
}

/* ARP TARGET (SPEC 2.3): a unit's pitch16 (bit b of m->amask: on the arp's pitch, else the root's) and the increment of
 * the arp's pitch (m->inc's, the same fine factor) */
static inline int32_t atg_pitch(const vmod_t *m, uint32_t b)
{
    return (m->amask >> b) & 1u ? clamp(m->pitch16 + m->adelta, 0, 2047) : m->pitch16;
}
static inline uint32_t atg_inc(const vmod_t *m)
{
    uint32_t inc = pitch_inc(clamp(m->pitch16 + m->adelta, 0, 2047));
    return m->fine ? inc + (uint32_t)((int32_t)(inc >> 12) * m->fine) : inc;
}
