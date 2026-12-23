/* SPDX-License-Identifier: GPL-3.0-only */
/* b22 (the cut engines): what tests/cut_conv_gen.c (writes the fixture, on the firmware that still had the engine) and tests/cut_conv_test.c (loads it) share: one note of a loaded
 * part rendered through the whole mix, and its measure: the K-weighted loudness (ITU-R BS.1770 pre-filter and RLB high-pass, no gate) of the note and its tail, the peak,
 * and the peak of the first 6 ms (a click at the note's start would stand over the body). Include after patch_test.c */
#ifndef CUT_CONV_H
#define CUT_CONV_H
#define CC_NOTE 48u                                      /* C3, velocity 100, held 1.5 s, 0.75 s of tail */
#define CC_ON ((3u * FS / 2u) / CTL)
#define CC_ALL ((9u * FS / 4u) / CTL)
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } cc_bq_t;
static double cc_bq(cc_bq_t *f, double x)
{
    double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1, f->x1 = x, f->y2 = f->y1, f->y1 = y;
    return y;
}
static void cc_kw(cc_bq_t *sh, cc_bq_t *hp)
{
    double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = tan(M_PI * f0 / FS), Vh = pow(10, G / 20), Vb = pow(Vh, 0.4996667741545416);
    double a0 = 1 + K / Q + K * K;
    memset(sh, 0, sizeof *sh);
    memset(hp, 0, sizeof *hp);
    sh->b0 = (Vh + Vb * K / Q + K * K) / a0, sh->b1 = 2 * (K * K - Vh) / a0, sh->b2 = (Vh - Vb * K / Q + K * K) / a0;
    sh->a1 = 2 * (K * K - 1) / a0, sh->a2 = (1 - K / Q + K * K) / a0;
    f0 = 38.13547087602444, Q = 0.5003270373238773, K = tan(M_PI * f0 / FS), a0 = 1 + K / Q + K * K;
    hp->b0 = 1, hp->b1 = -2, hp->b2 = 1, hp->a1 = 2 * (K * K - 1) / a0, hp->a2 = (1 - K / Q + K * K) / a0;
}
typedef struct { double lufs, peak, start, tail; } cc_t;    /* LUFS, dBFS, dBFS (the first 6 ms), dBFS (the last 50 ms) */
static const char *cc_wav;                               /* set: the render as raw int16 stereo into this file (for looking at a mapping) */
/* part 1 as it is loaded, one note from a silent instrument (part 2 muted) */
static cc_t cc_render(void)
{
    int32_t out[2 * CTL];
    cc_bq_t sh[2], hp[2];
    double e = 0, pk = 0, ps = 0, pt = 0;
    cc_t r;
    uint32_t b, i, c;
    FILE *f = cc_wav ? fopen(cc_wav, "wb") : 0;
    memset(dly_buf, 0, sizeof dly_buf);
    memset(&fx, 0, sizeof fx);
    vage = 0;
    rng_state = 0x1234567u;
    mod_seed = 1u;
    memset(trk[0].v, 0, sizeof trk[0].v);
    trk[1].p[P_MUTE] = 1;
    song.sel = 0;
    for (c = 0; c < 2u; c++)
        cc_kw(&sh[c], &hp[c]);
    for (b = 0; b < 64u; b++) {                          /* (the engine change and the wavetable's build are done before the note) */
        mix_block(out, CTL);
        for (i = 0; i < 4u; i++)
            wave_service();
    }
    trk_note_on(&trk[0], CC_NOTE, 100);
    for (b = 0; b < CC_ALL; b++) {
        if (b == CC_ON)
            trk_note_off(&trk[0], CC_NOTE);
        mix_block(out, CTL);
        for (i = 0; i < CTL; i++)
            for (c = 0; c < 2u; c++) {
                double x = (double)((c ? mix_r[i] : mix_l[i]) + wet[i]) / 32768.0, y = cc_bq(&hp[c], cc_bq(&sh[c], x));
                e += y * y;
                pk = fabs(x) > pk ? fabs(x) : pk;
                if (b < 8u && fabs(x) > ps)
                    ps = fabs(x);
                if (b >= CC_ALL - FS / 20u / CTL && fabs(x) > pt)
                    pt = fabs(x);
                if (f) {
                    int16_t s = (int16_t)clamp((int32_t)(x * 32768.0), -32768, 32767);
                    fwrite(&s, 2, 1, f);
                }
            }
    }
    if (f)
        fclose(f);
    r.lufs = -0.691 + 10 * log10(e / ((double)CC_ALL * CTL) + 1e-12);
    r.peak = 20 * log10(pk + 1e-6);
    r.start = 20 * log10(ps + 1e-6);
    r.tail = 20 * log10(pt + 1e-6);
    return r;
}
#endif
