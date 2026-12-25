/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* NOISE: from analog-style noise to shift-register noise. No filter of its own: its FREQ / RES / TRK are filter 1, the MULTI FILTER
 * (voice.c uf_run; RES as MODE LP > BP and the damping). What stays here is the loudness make-up, which reads filter 1's effective cutoff WITHOUT the velocity accent (vmod_t.ucn, set by the voice path: the make-up must not fall as the accent opens the filter):
 * the source is made louder the lower the filter will close, BEFORE the filter (the amp ramp is applied to the signal scaled down by 2^sh, sh 0..4, and the shift put back, so the
 * x16 of a low cutoff cannot overflow mulq15). DRFT's wander of the cutoff is handed to filter 1 one block late (v->s[0], voice.c track_render adds it to the voice's cutoff routes while
 * filter 1 is on). CRSH is the last thing the engine does, so it runs before filter 1 and the filter smooths its steps.
 *
 * MODE picks the source:
 *   ANLG  xorshift white noise, plus random impulses (DENS: their density, 0 = none)
 *   DUST  the impulses only: crackle, drops (through a resonant filter)
 *   LFSR  a long shift register (LEN: 23 down to 7 bits) clocked CLK semitones above the key
 *   META  one cycle of a short register sequence per period of the key (LEN: which one): a metallic tone
 * COLR tilts the source from white (0) through pink (64, -3 dB/oct) to brown (127, -6 dB/oct).
 * DRFT: a slow random wander of filter 1's cutoff (and the clock), the level following it. CRSH (ANLG, DUST): sample-and-hold and fewer bits.
 * The track's SHP moves COLR, PIT the key (so the clock).
 *
 * State: s[0] the cutoff wander handed to filter 1 (Q8 dial steps), s[2] the random generator (seeded by the note and the unison detune: a
 * note from silence sounds the same each time), s[3] the drift target and its countdown, s[4..6] the pink
 * poles, s[7] the brown pole; ph[0] the clock phase (LFSR, META) or the hold count (CRSH), ph[1] the
 * register, the held sample or META's DC blocker, ph[2] the drift. */
static const char *const N_NOISE_MODE[] = {"ANALOG", "DUST", "DIGITAL", "METAL"};
enum { NZ_ANLG, NZ_DUST, NZ_LFSR, NZ_META };
static const char *const N_NOISE_LONG[] = {"23 BIT", "20 BIT", "17 BIT", "15 BIT", "13 BIT", "11 BIT", "9 BIT", "7 BIT", 0};
static const char *const N_NOISE_META[] = {"127 A", "127 B", "93", "63 A", "63 B", "31", "15", "7", 0};
static const param_desc_t NOISE_LONG = {"LENGTH", F_INT, 0, 0, 127, 0, N_NOISE_LONG};   /* = edit[5] but the names */
static const param_desc_t NOISE_META = {"LENGTH", F_INT, 0, 0, 127, 0, N_NOISE_META};
static const param_desc_t NOISE_CLK = {"PITCH", F_INT, U_ST, 0, 127, 0, 0};           /* = edit[7]: above the key */

/* Galois taps of the long registers (maximal length: 2^n - 1 clocks) */
static const uint32_t NOISE_TAPS[8] = {0x420000u, 0x90000u, 1u << 16 | 1u << 13, 0x6000u, 0x100Du, 0x500u, 0x110u, 0x60u};

/* META: one period of a register's output bit (bit i of the words, from the state 1), its length,
 * and the levels of a 1 and a 0 (no DC, the larger at 16384). 7-bit taps 0x60 and 0x78, the 15-bit
 * register with its feedback from bits 0 and 6 (period 93), 6-bit 0x30 and 0x2D, 5-bit, 4-bit, 3-bit.
 * mk: the make-up's extra for it, 1/256 octave (93 is mostly near zero, so quiet: +4 dB) */
static const struct { uint32_t w[4]; uint8_t len, mk; int16_t hi, lo; } NOISE_SEQ[8] = {
    {{0xD13C50C1u, 0x91C2F95Cu, 0xA58DED6Cu, 0x01FD533Bu}, 127, 0, 16128, -16384},
    {{0xDBD165F1u, 0x9E46A1FDu, 0x84C15692u, 0x019B1CEBu}, 127, 0, 16128, -16384},
    {{0x41008001u, 0x00492402u, 0x00824824u, 0x00000000u}, 93, 170, 16384, -3404},
    {{0x27179461u, 0x03F566EDu, 0x00000000u, 0x00000000u}, 63, 0, 15872, -16384},
    {{0x75A6C487u, 0x02FCA8CFu, 0x00000000u, 0x00000000u}, 63, 0, 15872, -16384},
    {{0x05763E69u, 0x00000000u, 0x00000000u, 0x00000000u}, 31, 0, 15360, -16384},
    {{0x00000F59u, 0x00000000u, 0x00000000u, 0x00000000u}, 15, 0, 14336, -16384},
    {{0x0000001Du, 0x00000000u, 0x00000000u, 0x00000000u}, 7, 0, 12288, -16384},
};

static const param_desc_t *noise_desc(const track_t *t, uint32_t k)
{
    int32_t mode = t->p[P_E0];
    if (k == 5u && mode >= NZ_LFSR)
        return mode == NZ_LFSR ? &NOISE_LONG : &NOISE_META;
    if (k == 7u && mode >= NZ_LFSR)
        return &NOISE_CLK;
    return 0;
}

/* phase increment of pitch p (1/16 semitone) past the table's top, up to one step a sample */
static uint32_t noise_inc(int32_t p)
{
    uint32_t sh = 0, inc;
    while (p > 2047) {
        p -= 192;
        sh++;
    }
    inc = pitch_inc((uint32_t)clamp(p, 0, 2047));
    return sh && inc >= 0x80000000u >> (sh - 1u) ? 0xFFFFFFFFu : inc << sh;
}

static void noise_note_on(track_t *t, voice_t *v)
{
    uint32_t seed = (v->note + 1u) * 0x9E3779B9u ^ (uint32_t)v->fine * 0x85EBCA6Bu;   /* UNISON: each its own */
    (void)t;
    v->s[0] = v->s[1] = 0;                            /* (s[0]: the cutoff wander handed to filter 1; s[1] unused) */
    v->s[2] = (int32_t)(seed ? seed : 1u);
    v->s[3] = 0;                                      /* a new drift target at once */
    v->s[4] = v->s[5] = v->s[6] = v->s[7] = 0;
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->ph[2] = 0;
}

/* the make-up, 1/256 octave (noise_render), most of what the filter takes from white noise back (less for pink and brown), +12 dB for DUST; and (b22) the four modes level at the
 * same knobs: pink takes 6 dB from white noise but lifts a slow clock's steps by up to 12, so COLR (full from 64 on) gives the noise 4.7 dB back and takes from DIGITAL 1.3 dB for
 * each octave its clock is under the top. In range Z (tools/ram_fns_z.py): range X is full */
static __attribute__((noinline)) int32_t noise_mk(const int16_t *p, const vmod_t *m, uint32_t mode, uint32_t sel, int32_t colr, int32_t cut, int32_t d16)
{
    int32_t wf = 32767 - ((colr * 230) >> 8), mk = 214 + (((((127 << 8) - cut) >> 8) * 7) * wf >> 15), cq = colr < (64 << 8) ? colr : 64 << 8;
    if (mode <= NZ_DUST)
        mk += ((200 * cq) >> 14) + (mode == NZ_DUST ? 512 : 0);
    else if (mode == NZ_LFSR)
        mk -= (((clamp(2040 - (m->pitch16 + p[P_E7] * 16 + d16), 0, 1300) * 7) >> 5) * cq) >> 14;
    else
        mk += NOISE_SEQ[sel].mk;
    return mk > 1279 ? 1279 : mk;
}

static void noise_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t mode = (uint32_t)p[P_E0] & 3u, sel = ((uint32_t)p[P_E5] >> 4) & 7u, i;
    int32_t drft = p[P_E6], crsh = mode < NZ_LFSR ? p[P_E7] : 0;
    int32_t rng = v->s[2], b0 = v->s[4], b1 = v->s[5], b2 = v->s[6], br = v->s[7];
    uint32_t ph = v->ph[0], reg = v->ph[1];         /* state in locals: out[] may alias v->s[] */
    int32_t drift = (int32_t)v->ph[2], d16 = 0, gain = 32767, gq, colr, cut, cf, thr = 0, sh = 0, wand = 0;
    uint32_t inc = 0, taps = NOISE_TAPS[sel];
    /* drift: a new random target every 0.7..3 s, followed with a 0.7 s lag */
    if (drft) {
        int32_t tg = v->s[3] >> 16, cnt = v->s[3] & 0xFFFF;
        if (--cnt <= 0) {
            uint32_t r = noise32(&rng);
            tg = (int32_t)(r >> 16) - 32768;
            cnt = 1024 + (int32_t)(r & 3071u);
        }
        v->s[3] = (int32_t)((uint32_t)tg << 16 | (uint32_t)cnt);
        drift += (tg * 16 - drift) >> 10;             /* Q19 */
        d16 = ((drift >> 11) * drft * drft) >> 14;    /* up to about +-16 semitones */
        gain = 32767 - ((((32767 - (drift >> 4)) >> 1) * drft) >> 8);   /* down to -6 dB as it falls */
    }
    /* COLR (+ SHP), 0..127 << 8: white -> pink -> brown */
    colr = clamp((p[P_E1] << 8) + m->shape - (64 << 8), 0, 127 << 8);
    cf = colr <= (64 << 8) ? colr << 1 : ((colr - (64 << 8)) * 520) >> 8;   /* the crossfade, Q15 */
    /* filter 1's effective cutoff (voice.c: the dial, its routes, KEY TRK, the wander of the block before) as the SVF table's index, Q8 (uf_run's idx: 40 + 396 a dial step; 127 << 8 at the open end) */
    cut = BYP(t, BY_MULTI) ? 127 << 8 : clamp(40 + ((m->ucn * 99) >> 6), 0, 127 << 8);   /* (the BYPASS switch: no filter runs, nothing to make up) */
    if (d16 && (p[P_FREEA] < (int16_t)UF_STEPS || p[P_FREEC] > 0))   /* DRFT's wander of the cutoff, for the next block: 3093 / 256 dial steps a 1/16 semitone (the 0.86 semitone a table index and the 1.547 table indices a dial step); not while filter 1 is open (it would switch it on) */
        wand = (d16 * 3093) >> 8;
    {   /* level: make up most of what the filter takes from white noise (less for pink and brown), +12 dB for
         * the sparse DUST, the drift's level; Q12, mk in 1/256 octave: 2^(mk / 256), at most x 16 */
        int32_t mk = noise_mk(p, m, mode, sel, colr, cut, d16);
        gq = ((4096 + ((mk & 255) << 4)) << ((mk >> 8) + 1)) >> 1;   /* (DIGITAL's low clocks: mk down to -64) */
        gq = (gq * (gain >> 3)) >> 12;
        if (gq > 65535)
            gq = 65535;
        while ((gq >> sh) > 4096)                     /* the make-up is applied scaled down by 2^sh, gq 4096 at the most: the scaled signal is no larger than the signal, and the knee bounds it for voice_amp */
            sh++;
        gq >>= sh;
    }
    if (mode <= NZ_DUST && p[P_E5]) {                 /* impulses: 1 .. 2000 a second */
        uint32_t e = (uint32_t)p[P_E5] * 22u, r = 1u << (e >> 8);   /* 2^(DENS * 11 / 127), Q8 fraction */
        r += (r * (e & 255u)) >> 8;
        thr = (int32_t)((r * 97391u) >> 16);          /* per 2^16 of a sample: rate * 65536 / FS, Q16 */
    }
    if (mode == NZ_LFSR) {
        uint32_t mask = taps;                         /* the register's own bits (MODE / LEN changes) */
        inc = noise_inc(m->pitch16 + p[P_E7] * 16 + d16);
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        mask |= mask >> 8;
        mask |= mask >> 16;
        if (!(reg & mask))                            /* a new note: the register from the note's seed */
            reg = (uint32_t)rng | 1u;
        reg &= mask;
    } else if (mode == NZ_META) {
        int32_t pp = m->pitch16 + p[P_E7] * 16 + d16;
        while (pp > 2047)                             /* above the table's top an octave down at a time: a period a sample or more would stand still (silence) */
            pp -= 192;
        inc = p[P_E7] || d16 ? noise_inc(pp) : m->inc;
    }
    AMP_RUN(m, ag, ad);
    for (i = 0; i < n; i++) {
        int32_t w, x, y;
        switch (mode) {
        case NZ_DUST:
        case NZ_ANLG: {
            uint32_t r = noise32(&rng);
            w = mode == NZ_ANLG ? (int32_t)(r >> 17) - 16384 : 0;
            if ((int32_t)(r & 0xFFFFu) < thr) {       /* an impulse, random size and sign */
                int32_t a = 8192 + (int32_t)((r >> 18) & 0x7FFFu);
                w += (r & 0x20000u) ? a : -a;
            }
            break;
        }
        case NZ_LFSR: {
            uint32_t o = ph;
            ph += inc;
            if (ph < o)
                reg = (reg >> 1) ^ (-(reg & 1u) & taps);
            w = (reg & 1u) ? 12000 : -12000;
            break;
        }
        default: {
            uint32_t j = ((ph >> 16) * NOISE_SEQ[sel].len) >> 16;
            ph += inc;
            w = (NOISE_SEQ[sel].w[j >> 5] >> (j & 31u)) & 1u ? NOISE_SEQ[sel].hi : NOISE_SEQ[sel].lo;
            break;
        }
        }
        x = w;
        if (colr) {                                   /* pink: three leaky poles (Kellet), brown: a leaky integrator */
            int32_t pk;
            b0 = b0 + ((-b0 * 78) >> 15) + ((w * 3245) >> 15);      /* b * k >> 15 written as b + (-b * (32768 - k) >> 15): the same value, */
            b1 = b1 + ((-b1 * 1213) >> 15) + ((w * 9716) >> 15);    /* but b * k overflowed 32 bits once a loud, lopsided input drove b0 */
            b2 = b2 + ((-b2 * 14090) >> 15) + ((w * 17247) >> 14);  /* past ~65700 (br past ~65900): the pole wrapped to the other sign */
            pk = (b0 + b1 + b2 + ((w * 6055) >> 15)) >> 2;
            if (colr <= (64 << 8)) {
                x = w + mulsh(pk - w, cf, 15);        /* (the difference passes 65536 on a loud, slow clock: the product needs 64 bits) */
            } else {
                br = br + ((-br * 188) >> 15) + ((w * 3480) >> 15);
                x = pk + mulsh(br - pk, cf, 15);
            }
        }
        y = soft_knee(((x >> 4) * gq) >> 8, 48000);   /* the make-up (the knee: 64383 at the most, which voice_amp's 32-bit product takes) */
        if (mode == NZ_META) {                        /* the knee bends a lopsided tone: a DC blocker, ~14 Hz */
            reg += (uint32_t)((y * 256 - (int32_t)reg) >> 9);
            y = clamp(y - ((int32_t)reg >> 8), -65535, 65535);   /* (less the DC it can pass the knee's bound: voice_amp's again) */
        }
        if (crsh) {                                   /* hold 1..16 samples, 16 .. 4 bits */
            if ((int32_t)--ph <= 0 || ph > 16u) {
                ph = 1u + (uint32_t)crsh / 8u;
                reg = (uint32_t)((y >> (crsh / 11)) * (1 << (crsh / 11)));
            }
            y = (int32_t)reg;
        }
        out[i] += voice_ampg(y, ag) * (1 << sh);
        ag += ad;
    }
    v->s[0] = wand;
    v->s[2] = rng;
    v->s[4] = b0;
    v->s[5] = b1;
    v->s[6] = b2;
    v->s[7] = br;
    v->ph[0] = ph;
    v->ph[1] = reg;
    v->ph[2] = (uint32_t)drift;
}

/* {MODE, COLR, -, -, -, DENS, DRFT, CRSH / CLK} (FREQ RES TRK are filter 1's) */
#if DUELL_PRESETS                                     /* (Felucca's engine presets: no firmware code reads them since the factory sounds of sounds.c; the host tests do: core.h) */
static const preset_t NOISE_PRESETS[] = {
    {"WIND", {NZ_ANLG, 64, 0, 0, 0, 0, 70, 0}, {90, 90, 110, 90}, 0, 0, FX(0, 30, 20, 80), PAT(5)},
    {"RAIN", {NZ_DUST, 30, 0, 0, 0, 105, 40, 0}, {10, 90, 127, 70}, 0, 0, FX(0, 0, 20, 70), PAT(5)},
    /* a 7-bit register (127 steps) clocked 84 semitones (7 octaves) above the key: one period per key period,
     * a pitched chip-style buzz */
    {"ARCADE", {NZ_LFSR, 0, 0, 0, 0, 112, 0, 84}, {0, 80, 0, 50}, 0, 0, FX(0, 0, 10, 20), PAT(3)},
    {"METAL", {NZ_META, 0, 0, 0, 0, 32, 0, 0}, {0, 75, 40, 60}, 10, 0, FX(0, 20, 30, 45), PAT(7)},
};
#endif

static const uint8_t NOISE_UIORD[8] = {0, 1, 5, 6, 7, 2, 3, 4};   /* card position -> E index: ENGINE MODE COLR DENS; EDIT 1 DRFT CRSH (FREQ RES TRK are unused slots, hidden); the stored ids never move */

static const engine_t ENG_NOISE = {
    .name = "NOISE",
    .page_title = {"SRC", "MOVE"},
    .edit = {
        {"MODE", F_ENUM, 0, 0, 3, 0, N_NOISE_MODE},
        {"COLR", F_PCT, 0, 0, 127, 64, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},                 /* unused: filter 1's CUT */
        {"-", F_INT, 0, 0, 0, 0, 0},                 /* unused: filter 1's RES and MODE */
        {"-", F_INT, 0, 0, 0, 0, 0},                 /* unused: filter 1's KEY TRK */
        {"DENS", F_PCT, 0, 0, 127, 0, 0},           /* LFSR, META: the register (noise_desc) */
        {"DRFT", F_PCT, 0, 0, 127, 0, 0},
        {"CRSH", F_PCT, 0, 0, 127, 0, 0},           /* LFSR, META: the clock above the key */
    },
#if DUELL_PRESETS
    .presets = NOISE_PRESETS,
    .npresets = NELEM(NOISE_PRESETS),
#endif
    .note_on = noise_note_on,
    .render = noise_render,
    .knob = {P_FREEA, P_FREEB, P_E1, P_REL},   /* filter 1's CUT and RES */
    .keep = 0xF1,                /* the wander handed to filter 1, the colour poles */
    .desc = noise_desc,
    .uiord = NOISE_UIORD,
    .ufilt = 1,                  /* no filter of its own: the multimode filter (voice.c uf_run) */
};
