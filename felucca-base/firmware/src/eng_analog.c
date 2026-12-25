/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* ANALOG: two band-limited oscillators (saw / square / tri / sine / PWM),
 * noise and drive. No filter of its own (TWIN_FILTER_DESIGN_2): its VCF is filter 1, the MULTI FILTER of the voice chain (voice.c uf_run;
 * ANALOG's softer RES floor became filter 1's). DRV stays here: it drives the oscillator mix before any filter (the Minimoog's overdriven mixer).
 * WAVE SYNC and SUB (#104, appended: WAVE 0..4 play as they always did) are two more oscillator pairs (analog_osc_x):
 *   SYNC  OSC 2 a saw hard-synced to OSC 1 (a saw): it restarts with OSC 1's every cycle, band-limited at the restart
 *         (polyBLEP scaled by the step the restart makes). DTN (shown SYNC) sets OSC 2 above OSC 1, 3/16 semitone a
 *         step (127: +23.8 semitones), and the SHP routings sweep it (ENV DEST / LFO DEST SHP, the matrix's SHP: 3/16
 *         semitone a step of shape, as PWM takes them for its width): the sync sweep. MIX between the two as for
 *         every pair (OSC 2 alone at 127)
 *   SUB   OSC 1 a saw, OSC 2 a square an octave below it (detuned by DTN in cents as before): MIX (shown SUB) is the
 *         sub oscillator's level
 * INT2 (E7, b22): OSC 2 this many whole semitones above or below where the WAVE puts it (-24..24; 0, what every sound without it
 * stores: bit for bit as before). Not on the 303 waves: a 303 has one oscillator (no card there, and nothing reads the value) */
static const char *const N_ANALOG_WAVE[] = {"SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB", "ACID", "ACSQ"};
enum { AW_SYNC = 5, AW_SUB = 6, AW_ACSQ = 8 };   /* WAVE 7 ACID / 8 ACSQ: a saw / the 303 square (osc_acsq) that play as a 303 (voice.c acid_on) */
static const param_desc_t ANALOG_SYNC = {"SYNC", F_INT, 0, 0, 127, 10, 0};   /* DTN's range and default */
static const param_desc_t ANALOG_SUB = {"SUB", F_PCT, 0, 0, 127, 64, 0};      /* MIX's */
static const param_desc_t ANALOG_NOACC = {"-", F_BIPCT, 0, -64, 63, 0, 0};    /* ACC's: only a 303 has one */
static const param_desc_t ANALOG_NOINT = {"-", F_SEMI, 0, -24, 24, 0, 0};     /* INT2's: every WAVE but a 303's has one */

static const param_desc_t *analog_desc(const track_t *t, uint32_t k)
{
    if (k == 1u && t->p[P_E0] == AW_SYNC)
        return &ANALOG_SYNC;
    if (k == 2u && t->p[P_E0] == AW_SUB)
        return &ANALOG_SUB;
    if (k == 5u && t->p[P_E0] < (int16_t)ACID_WAVE)
        return &ANALOG_NOACC;
    if (k == 7u && t->p[P_E0] >= (int16_t)ACID_WAVE)
        return &ANALOG_NOINT;
    return 0;
}

static void analog_note_on(track_t *t, voice_t *v)
{
    if (!v->uft && t->p[P_E0] >= (int16_t)ACID_WAVE)   /* ACID from silence: the wave starts where it crosses zero (a 303's oscillator runs on and its VCA comes after the
                                                         * filter; a start mid-ramp is a step the diode ladder's full bass under 150 Hz turns into a thump) */
        v->ph[0] = t->p[P_E0] == AW_ACSQ ? 0x87AE0000u : 0x80000000u;
    v->ph[1] = v->ph[0] + 0x40000000u;
    if (!v->s[2])
        v->s[2] = 0x1234567 + (int32_t)v->age;        /* noise state */
    v->s[3] = 0;                                      /* SYNC: no restart pending */
}

/* OSC B's increment: its pitch, INT2 semitones on (not on a 303 wave) and DTN cents up. It carries the voice's fine factor (unison detune, TUNE, bend) as OSC A
 * does (SPEC 2.3: it dropped it before DUELL). Both 0: inc1, OSC A's own increment of that pitch (the two run locked). (One copy, in range Z) */
static __attribute__((noinline)) uint32_t an_inc2(const int16_t *p, int32_t pitch16, int32_t fine, uint32_t inc1)
{
    int32_t semi = p[P_E0] < (int16_t)ACID_WAVE ? p[P_E7] : 0;
    return semi | p[P_E1] ? cents_inc(pitch16 + semi * 16, p[P_E1], fine) : inc1;
}

/* ARP TARGET (SPEC 2.3): OSC A (bit 0) and OSC B (bit 1) on the arp's pitch or the root's; the arp's gate on their mix
 * level. Not inlined: only with units masked */
static uint32_t atg_osc_b(const vmod_t *m)            /* OSC B at DTN 0: on OSC A's increment of its own pitch */
{
    return (m->amask & 2u) ? atg_inc(m) : m->inc;
}
static __attribute__((noinline)) void atg_analog(const vmod_t *m, const int16_t *p, uint32_t *inc1, uint32_t *inc2,
                                                 int32_t *m1, int32_t *m2)
{
    if (m->amask & 1u) {
        *inc1 = atg_inc(m);
        *m1 = mulq15(*m1, m->again);
    }
    *inc2 = an_inc2(p, atg_pitch(m, 1), m->fine, atg_osc_b(m));
    if (m->amask & 2u)
        *m2 = mulq15(*m2, m->again);
}

/* DRV (E6): the saturation fades in over DRV 1..8 (DRV 1 does not switch the full tanh on: that would lose about 0.9 dB at once, a step in the knob's first notch).
 * (drive is 32768 + DRV x 512, up to 3x; the pre-shifts keep the product inside 32 bits; w - s is under 2^17 and the weight 4096 a step: no overflow) */
static __attribute__((noinline)) int32_t an_drive(int32_t s, int32_t drive, int32_t drv)
{
    int32_t w = softclip(((s >> 2) * (drive >> 2)) >> 11);
    return drv >= 8 ? w : s + (((w - s) * (drv * 4096)) >> 15);
}

/* WAVE SYNC / SUB: OSC 1 a saw, OSC 2 the synced saw / the sub square; then noise and drive as
 * analog_render. Its own function: analog_render's loop stays what it was */
static __attribute__((noinline)) void analog_render_x(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                      const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t sub = p[P_E0] == AW_SUB, i;
    int32_t mix = p[P_E2], noise = p[P_E3];
    int32_t drive = 32768 + p[P_E6] * 512;
    int32_t m2 = Q15_FROM_127(mix), m1 = 32767 - m2;
    int32_t nz = noise * 200, drv = p[P_E6];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1 = m->inc, inc2;
    int32_t nst = v->s[2];
    AMP_RUN(m, ag, ad);
    int32_t jl = v->s[3];                             /* SYNC: 1 + the step of a restart a sample ago (16 bits), 0 none */
    int32_t pb = m->pitch16;                          /* OSC B's pitch (ARP TARGET: the arp's, SPEC 2.3) */
    if (m->amask) {
        pb = atg_pitch(m, 1);
        atg_analog(m, p, &inc1, &inc2, &m1, &m2);     /* (inc2: below) */
    }
    if (sub) {                                        /* an octave below OSC 1, INT2 and DTN as on every WAVE */
        inc2 = an_inc2(p, pb, m->fine, atg_osc_b(m)) >> 1;
    } else {                                          /* INT2, then DTN and the shape above OSC 1, 3/16 semitone a step */
        inc2 = pitch_inc(clamp(pb + p[P_E7] * 16 + p[P_E1] * 3 + (((m->shape - (64 << 8)) * 3) >> 8), 0, 2047));
        if (m->fine)
            inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
    }
    for (i = 0; i < n; i++) {
        int32_t a = osc_saw(ph0, inc1), b, s;
        if (sub) {
            b = osc_pulse(ph1, inc2, 0x80000000u);
        } else {
            int32_t bl = blep(ph1, inc2);
            if (jl) {                                 /* just restarted: the step was jl - 1, not a whole cycle */
                bl = (bl * ((jl - 1) >> 1)) >> 15;
                jl = 0;
            }
            b = (int32_t)(ph1 >> 16) - 32768 - bl;
            if (ph0 > 0xFFFFFFFFu - inc1)             /* OSC 1 restarts it before the next sample: round that step */
                b -= (blep(ph0, inc1) * (int32_t)(ph1 >> 17)) >> 15;
        }
        ph0 += inc1;
        ph1 += inc2;
        if (!sub && ph0 < inc1) {                     /* OSC 1 wrapped: OSC 2 restarts at the same point */
            uint32_t f = ph0 / ((inc1 >> 16) | 1u);   /* the part of a sample since, 0..65535 */
            uint32_t at = ph1 - f * (inc2 >> 16);     /* OSC 2 at the wrap */
            jl = (int32_t)(at >> 16) + 1;
            ph1 = f * (inc2 >> 16);
        }
        s = mulq15(a, m1) + mulq15(b, m2);
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
        if (drv)
            s = an_drive(s, drive, drv);
        out[i] += voice_ampg(s, ag) * 2;
        ag += ad;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[2] = nst;
    v->s[3] = jl;
}

/* WAVE ACSQ: the 303's square, made from its saw as the 303 makes it (a transistor shaper): the falling saw driven hard (x 40) into tanh about a small offset
 * gives a pulse a little over half high (53 %) with one sharp edge and one quick soft one; a sixteenth of the saw left in makes its tops droop. The plain saw is shaped and the
 * finished edge band-limited (b22): it is again one whole step, -32767 to 32767, so blep() is its correction as it stands. (Shaping the band-limited saw made the edge hard again: grit.) */
static inline int32_t osc_acsq(uint32_t ph, uint32_t inc)
{
    int32_t r = 32767 - (int32_t)(ph >> 16);
    return ((softclip(r * 40 + 78643) * 15) >> 4) + (r >> 4) + blep(ph, inc);
}
static __attribute__((noinline)) int32_t osc_acsq_n(uint32_t ph, uint32_t inc) { return osc_acsq(ph, inc); }   /* (one copy, in range Z: analog_osc's loop keeps its size) */

static __attribute__((noinline)) int32_t acid_edge(uint32_t ph, uint32_t inc, int32_t jh) { return mulq15(blep(ph, inc), jh); }   /* (in range Z too) */

/* WAVE 0..4, ACID and ACSQ (the loop as it always was, less its filter) */
static inline __attribute__((always_inline)) void analog_osc(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                             const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wave = (uint32_t)p[P_E0], i;
    int32_t mix = p[P_E2], noise = p[P_E3];
    int32_t drv = p[P_E6] + (wave >= ACID_WAVE ? v->acx >> 3 : 0);   /* (ACID: the upper half of ACCENT drives the accented note, DRV + 0..15) */
    int32_t drive = 32768 + drv * 512;                           /* 1x .. 3x */
    uint32_t inc1 = m->inc;
    uint32_t inc2 = an_inc2(p, m->pitch16, m->fine, inc1);       /* INT2 semitones, DTN cents */
    uint32_t pw = pulse_pw(m->shape, p[P_E4]);
    int32_t m2 = Q15_FROM_127(mix), m1 = 32767 - m2;                    /* osc mix Q15 */
    if (m->amask)                                               /* ARP TARGET: the units on the arp (SPEC 2.3) */
        atg_analog(m, p, &inc1, &inc2, &m1, &m2);
    int32_t nz = noise * 200;
    AMP_RUN(m, ag, ad);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];                  /* state in locals: out[] may alias v->s[] */
    int32_t nst = v->s[2];
    /* DRV on a 303 wave alone (OSC 2 and the noise silent): the plain wave is driven and the finished edge band-limited (b22), jh its half height (the saw falls, the square rises); driving the band-limited wave made the edge hard again */
    int32_t jh = wave >= ACID_WAVE && drv && !m2 && !nz ? an_drive(wave == AW_ACSQ ? m1 : -m1, drive, drv) : 0;
    for (i = 0; i < n; i++) {
        int32_t a, b, s;
        switch (wave) {
        case 1:
            a = osc_pulse(ph0, inc1, 0x80000000u);
            b = osc_pulse(ph1, inc2, 0x80000000u);
            break;
        case 2:
            a = osc_tri(ph0);
            b = osc_tri(ph1);
            break;
        case 3:
            a = osc_sine(ph0);
            b = osc_sine(ph1);
            break;
        case 4:
            a = osc_pulse(ph0, inc1, pw);
            b = osc_pulse(ph1, inc2, pw);
            break;
        case AW_ACSQ:
            a = osc_acsq_n(ph0, jh ? 0 : inc1);
            b = m2 ? osc_acsq_n(ph1, inc2) : 0;              /* (a 303 sound's OSC 2 is silent, MIX 0: not worked out) */
            break;
        default:
            a = osc_saw(ph0, jh ? 0 : inc1);
            b = osc_saw(ph1, inc2);
            break;
        }
        s = mulq15(a, m1) + mulq15(b, m2);
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
        if (drv)
            s = an_drive(s, drive, drv);
        if (jh)
            s += acid_edge(ph0, inc1, jh);
        ph0 += inc1;
        ph1 += inc2;
        out[i] += voice_ampg(s, ag) * 2;
        ag += ad;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[2] = nst;
}
/* DUELL MORPH (morph.c, core.h mxf): WAVE 0..4 between the two ends (the filter TYPE fade went with the TYPE switch: MX_FTYPE stays a reserved index, nothing sets it). Both waves of each oscillator are
 * made and their sums cross-faded before the drive. Only while a fade is under way (MXF(t).w): its own copy of the loop, so
 * analog_osc stays what it was. (SYNC / SUB never fade: the morph never rolls to or from them) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line: range X may not call the flash */
#endif
static inline int32_t analog_wave(uint32_t wave, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (wave) {
    case 1:
        return osc_pulse(ph, inc, 0x80000000u);
    case 2:
        return osc_tri(ph);
    case 3:
        return osc_sine(ph);
    case 4:
        return osc_pulse(ph, inc, pw);
    default:                                                     /* (ACID; ACSQ's 303 square is analog_osc's: during a fade, the saw) */
        return osc_saw(ph, inc);
    }
}
static __attribute__((noinline)) void analog_render_m(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[P_E0], wb = MXF(t).w[MX_E0] ? MXF(t).b[MX_E0] : wa, i;
    int32_t ww = MXF(t).w[MX_E0];
    int32_t mix = p[P_E2], noise = p[P_E3];
    int32_t drive = 32768 + p[P_E6] * 512;
    uint32_t inc1 = m->inc;
    uint32_t inc2 = an_inc2(p, m->pitch16, m->fine, inc1);
    uint32_t pw = pulse_pw(m->shape, p[P_E4]);
    int32_t m2 = Q15_FROM_127(mix), m1 = 32767 - m2;
    if (m->amask)
        atg_analog(m, p, &inc1, &inc2, &m1, &m2);
    int32_t nz = noise * 200, drv = p[P_E6];
    AMP_RUN(m, ag, ad);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];
    int32_t nst = v->s[2];
    for (i = 0; i < n; i++) {
        int32_t s;
        s = mulq15(analog_wave(wa, ph0, inc1, pw), m1) + mulq15(analog_wave(wa, ph1, inc2, pw), m2);
        if (ww) {
            int32_t sb = mulq15(analog_wave(wb, ph0, inc1, pw), m1) + mulq15(analog_wave(wb, ph1, inc2, pw), m2);
            s += ((sb - s) * ww) >> 15;
        }
        ph0 += inc1;
        ph1 += inc2;
        if (nz)
            s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
        if (drv)
            s = an_drive(s, drive, drv);
        out[i] += voice_ampg(s, ag) * 2;
        ag += ad;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[2] = nst;
}

static void analog_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if (MXF(t).on && MXF(t).w[MX_E0] && t->p[P_E0] < AW_SYNC)
        analog_render_m(t, v, out, n, m);               /* DUELL MORPH: a WAVE cross-fade */
    else if (t->p[P_E0] == AW_SYNC || t->p[P_E0] == AW_SUB)
        analog_render_x(t, v, out, n, m);
    else
        analog_osc(t, v, out, n, m);
}

/* {WAVE, DTN, MIX, NOIS, PW, ACC, DRV, INT2}: CUT RES KTR are filter 1's */
#if DUELL_PRESETS                                     /* (Felucca's engine presets: no firmware code reads them since the factory sounds of sounds.c; the host tests do: core.h) */
static const preset_t ANALOG_PRESETS[] = {
    {"SAW LEAD", {0, 12, 64, 0, 0, 0, 10, 0}, {4, 70, 100, 50}, 20, 1, FX(0, 10, 45, 30), PAT(4)},
    {"SOFT PAD", {0, 20, 64, 4, 0, 0, 0, 0}, {80, 90, 110, 95}, 10, 0, FX(0, 60, 20, 70), PAT(5)},
    {"SQR BASS", {1, 0, 0, 0, 0, 0, 40, 0}, {0, 60, 40, 30}, 30, 1, FX(5, 0, 10, 10), PAT(2)},
    {"PWM STR", {4, 8, 40, 0, 0, 0, 0, 0}, {60, 80, 110, 85}, 8, 0, FX(0, 50, 20, 60), PAT(5)},
    {"ACID", {0, 0, 0, 0, 0, 0, 25, 0}, {0, 55, 20, 30}, 48, 1, FX(20, 0, 45, 15), PAT(1)},
    {"SINE KEY", {3, 6, 50, 0, 0, 0, 0, 0}, {2, 80, 30, 70}, 0, 0, FX(0, 30, 25, 40), PAT(6)},
    {"RAVE", {4, 30, 64, 0, 0, 0, 30, 0}, {20, 80, 110, 60}, 10, 1, FX(30, 40, 30, 30), PAT(13)},
    {"SUB BASS", {3, 0, 0, 0, 0, 0, 20, 0}, {0, 60, 100, 20}, 0, 1, FX(0, 0, 0, 10), PAT(8)},
    {"PLUCK", {0, 8, 50, 0, 0, 0, 0, 0}, {0, 88, 0, 60}, 55, 0, FX(0, 20, 50, 30), PAT(3)},
    {"BRASS", {0, 10, 64, 0, 0, 0, 10, 0}, {35, 70, 90, 45}, 40, 0, FX(0, 20, 20, 40), PAT(6)},
    {"WIND", {0, 0, 0, 90, 0, 0, 0, 0}, {60, 90, 60, 80}, 50, 0, FX(0, 30, 30, 70), PAT(5)},
    {"STRINGS", {0, 25, 64, 0, 0, 0, 0, 0}, {70, 90, 115, 90}, 5, 0, FX(0, 60, 20, 70), PAT(5)},
};
#endif

static const uint8_t ANALOG_UIORD[8] = {0, 1, 2, 3, 6, 4, 5, 7};   /* card position -> E index: ENGINE WAVE DTN MIX; EDIT 1 NOIS DRV PW and, on the last card, ACC on the 303 waves or INT2 on every other (params.c pg_id; PW only where the WAVE has it); the stored ids never move */

static const engine_t ENG_ANALOG = {
    .name = "ANALOG",
    .page_title = {"OSC", "FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 0, 8, 0, N_ANALOG_WAVE},
        {"DTN", F_INT, U_CT, 0, 127, 10, 0},
        {"MIX", F_PCT, 0, 0, 127, 64, 0},
        {"NOIS", F_PCT, 0, 0, 127, 0, 0},
        {"PW", F_PCT, 0, 0, 127, 0, 0},              /* PWM's static width (filter 1 is voice.c uf_run): 0 = 50 %, 127 = 90 % duty (dsp.c pulse_pw) */
        {"ACC", F_BIPCT, 0, -64, 63, 0, 0},          /* the 303's ACCENT knob, WAVE ACID / ACSQ only (voice.c acg): 0, what every sound without it stores, is the accent of before b22; above 0 louder, more resonant, more driven (v->acx) */
        {"DRV", F_PCT, 0, 0, 127, 0, 0},
        {"INT2", F_SEMI, 0, -24, 24, 0, 0},          /* b22: OSC 2 in whole semitones from OSC 1 (every WAVE but the 303's): 0, what every sound without it stores, is as before */
    },
#if DUELL_PRESETS
    .presets = ANALOG_PRESETS,
    .npresets = NELEM(ANALOG_PRESETS),
#endif
    .note_on = analog_note_on,
    .render = analog_render,
    .desc = analog_desc,
    .knob = {P_FREEA, P_FREEB, P_ATK, P_REL},   /* filter 1's CUT and RES */
    .uiord = ANALOG_UIORD,
    .atgt = ATG_ANALOG,          /* ARP TARGET: OSC A, OSC B (SPEC 2.3) */
    .ufilt = 1,                  /* no filter of its own: the multimode filter (voice.c uf_run: CUT RES MODE SLOPE, P_FREEA..D) */
};
