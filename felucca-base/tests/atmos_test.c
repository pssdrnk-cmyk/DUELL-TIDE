/* SPDX-License-Identifier: GPL-3.0-only */
/* ATMOS (eng_atmos.c) on the host: build and run by host_tests.sh (name: atmos).
 * 1. the four air sounds (CITY RAIN, NIGHT WIND, INSECT NIGHT, LEAVES) on one C2 for 96 s: air_sound.h.
 * 2. RAIN: each near drop has a pitch, all fall silent; KEY 127 puts them on the held note's root, fifth and octaves; BEAT 1/4 lets one fall on every line; more AMOUNT is more rain.
 * 3. INSECTS: a kick they do not expect silences them, they come back, and get used to a steady one.
 * 4. two parts are two places (3 dB, not 6), one key or four is the same place.
 * 5. every scene: it sounds; at the corners of its four knobs no DC, no sample at full scale; the way from any scene to the next makes no step.
 * 6. the matrix does not offer SCENE, KEY and BEAT, and each scene names its four knobs. */
#define NOISE_TEST_NO_MAIN 1
#include "noise_test.c"

static const air_t PLACES[] = {{"CITY RAIN", 200, .06, 11}, {"INSECT NIGHT", 700, .05, 14}, {"LEAVES", 100, .2, 12}, {"NIGHT WIND", 100, .1, 11}};

static atmos_t *at_part(uint32_t p) { return ENG_MEM(p); }
static void place(uint32_t p, int32_t sc, int32_t k1, int32_t k2, int32_t k3, int32_t k4, int32_t key, int32_t beat)
{
    const int32_t e[8] = {sc, k1, k2, k3, k4, key, beat, 0};
    uint32_t i;
    host_preset(&trk[p], ENGI_ATMOS, 0);
    for (i = 0; i < 8u; i++)
        trk[p].p[P_E0 + i] = (int16_t)e[i];
    trk[p].p[P_ATK] = 0;
    trk[p].p[P_SUS] = 127;
    trk[p].p[P_CHOR] = trk[p].p[P_DLY] = trk[p].p[P_REV] = 0;
}
static void clear(void)
{
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    memset(ENG_MEM(0), 0, sizeof(atmos_t));
    memset(ENG_MEM(1), 0, sizeof(atmos_t));
}

/* near drops of s seconds: how many, how many off the note's root and fifth by more than 0.4 semitones, how many BEAT lines had none within two blocks */
static uint32_t drops(int32_t key, int32_t beat, uint32_t s, uint32_t *off, uint32_t *late, uint32_t *silent)
{
    static int32_t b[CTL];
    uint32_t i, k, n = 0, lines = 0, wait = 0;
    atmos_t *S = at_part(0);
    clear();
    place(0, AS_RAIN, 80, 80, 64, 0, key, beat);
    trk_note_on(&trk[0], 48, 100);
    *off = *late = *silent = 0;
    for (i = 0; i < s * FS / CTL; i++) {
        int16_t was[AT_DROPS];
        uint32_t got = 0;
        for (k = 0; k < AT_DROPS; k++) was[k] = S->u.rain.drop[k].a;
        track_render(&trk[0], b, CTL);
        for (k = 0; k < AT_DROPS; k++) {
            const at_tone_t *d = &S->u.rain.drop[k];
            if (!was[k] && d->a) {
                double p = 69 + 12 * log2(asin(d->k / 65536.0) * FS / M_PI / 440), r = fmod(p - 48 + 120, 12);
                r = fabs(r) < fabs(r - 7) ? fabs(r) : fabs(r - 7);
                r = r < fabs(12 - fmod(p - 48 + 120, 12)) ? r : fabs(12 - fmod(p - 48 + 120, 12));
                n++, got = 1, *off += r > .4;
            }
            *silent += was[k] && !d->a;
        }
        if (S->line)
            lines++, wait = 3;
        if (got)
            wait = 0;
        else if (wait && !--wait)
            ++*late;
    }
    if (beat && !lines)
        *late = 999;
    return n;
}
static void rain(void)
{
    char what[200];
    uint32_t n, off, late, dead, i, k;
    double lev[2] = {0, 0};
    static int32_t b[CTL];
    n = drops(0, 0, 20, &off, &late, &dead);
    snprintf(what, sizeof what, "RAIN: %.1f near drops a second, all fall silent; KEY 0: %u of %u are off the note", n / 20.0, off, n);
    check(what, n > 40u && dead + AT_DROPS >= n && off * 3u > n);
    n = drops(127, 0, 20, &off, &late, &dead);
    snprintf(what, sizeof what, "RAIN: KEY 127: %u of %u drops are off the note's root and fifth", off, n);
    check(what, n > 40u && !off);
    n = drops(64, 3, 20, &off, &late, &dead);
    snprintf(what, sizeof what, "RAIN: BEAT 1/4: %u lines without a near drop", late);
    check(what, late <= 1u);
    for (k = 0; k < 2u; k++) {
        uint32_t j;
        clear();
        place(0, AS_RAIN, k ? 127 : 20, 64, 64, 0, 0, 0);
        trk_note_on(&trk[0], 48, 100);
        for (i = 0; i < 8u * FS / CTL; i++) {
            memset(b, 0, sizeof b);
            track_render(&trk[0], b, CTL);
            for (j = 0; j < CTL; j++) lev[k] += (double)b[j] * b[j];
        }
    }
    snprintf(what, sizeof what, "RAIN: AMOUNT 127 is %.1f dB over AMOUNT 20", 10 * log10(lev[1] / (lev[0] + 1)));
    check(what, lev[1] > 3 * lev[0]);
}
static void insects(void)
{
    static int32_t b[CTL];
    double e[3] = {0, 0, 0};                            /* the 0.4 s after: no kick, the first, the twelfth of a steady row */
    uint32_t i, j, at = 6u * FS / CTL, step = FS / 2u / CTL;
    char what[160];
    clear();
    place(0, AS_BUGS, 127, 64, 0, 0, 0, 0);
    trk_note_on(&trk[0], 96, 100);
    for (i = 0; i < at + 13u * step; i++) {
        uint32_t s = i < at ? 0u : (i - at) / step, in = i < at ? 0u : (i - at) % step;
        if (i >= at && !in)
            at_part(0)->kin = 110;
        memset(b, 0, sizeof b);
        track_render(&trk[0], b, CTL);
        for (j = 0; j < CTL; j++) {
            if (i < at) e[0] += (double)b[j] * b[j] * .4 / 6;
            if (i >= at && in * CTL > FS / 10u && s == 0u) e[1] += (double)b[j] * b[j];
            if (i >= at && in * CTL > FS / 10u && s == 11u) e[2] += (double)b[j] * b[j];
        }
    }
    snprintf(what, sizeof what, "INSECTS: the first kick takes them down %.0f dB, the twelfth of a steady row %.0f dB", 10 * log10((e[0] + 1) / (e[1] + 1)), 10 * log10((e[0] + 1) / (e[2] + 1)));
    check(what, e[1] < e[0] / 8 && e[2] > e[0] / 4);
}
static void parts(void)
{
    static int32_t b[CTL], c[CTL];
    double e1 = 0, e2 = 0, e12 = 0;
    uint64_t h[2] = {1469598103934665603ull, 1469598103934665603ull};
    uint32_t i, j, k;
    char what[160];
    clear();
    place(0, AS_RAIN, 80, 64, 64, 30, 64, 0);
    place(1, AS_RAIN, 80, 64, 64, 30, 64, 0);
    trk_note_on(&trk[0], 48, 100);
    trk_note_on(&trk[1], 48, 100);
    for (i = 0; i < 20u * FS / CTL; i++) {
        memset(b, 0, sizeof b), memset(c, 0, sizeof c);
        track_render(&trk[0], b, CTL);
        track_render(&trk[1], c, CTL);
        for (j = 0; j < CTL; j++) e1 += (double)b[j] * b[j], e2 += (double)c[j] * c[j], e12 += (double)(b[j] + c[j]) * (b[j] + c[j]);
    }
    snprintf(what, sizeof what, "the same rain on both parts is %.1f dB over one of them (one rain twice would be 6)", 10 * log10(2 * e12 / (e1 + e2 + 1)));
    check(what, e1 > 0 && e2 > 0 && 2 * e12 / (e1 + e2) < 2.4);
    for (k = 0; k < 2u; k++) {
        clear();
        place(0, AS_WIND, 90, 64, 64, 64, 64, 0);
        for (i = 0; i < (k ? 4u : 1u); i++) trk_note_on(&trk[0], 60u - 4u * i, 100);
        if (k)
            trk_note_on(&trk[0], 60, 100);
        for (i = j = 0; i < NVOICE; i++) j += trk[0].v[i].active != 0;
        h[k] = j;
    }
    check("one key or four: one voice, one place", h[0] == 1u && h[1] == 1u);
}
static void scenes(void)
{
    static int32_t o[2 * CTL], b[CTL];
    uint32_t sc, k, i, j, quiet = 0;
    double worst = 0, dcs[AS_N] = {0};
    int32_t peak = 0, psc = 0, top[AS_N] = {0}, step[AS_N] = {0}, last = 0, jump = 0, jsc = 0, big = 0;
    char what[200], names[120] = "";
    for (sc = 0; sc < AS_N; sc++)
        for (k = 0; k < 16u; k++) {
            double dc = 0;
            clear();
            place(0, (int32_t)sc, k & 1 ? 127 : 0, k & 2 ? 127 : 0, k & 4 ? 127 : 0, k & 8 ? 127 : 0, k & 1 ? 127 : 0, k & 2 ? 2 : 0);
            trk[0].p[P_LEVEL] = 127;
            trk_note_on(&trk[0], k & 4 ? 72 : 36, 127);
            for (i = 0; i < 3u * FS / CTL; i++) {
                mix_block(o, CTL);
                for (j = 0; j < CTL; j++) {
                    int32_t s = at_part(0)->buf[j], a = abs(s);
                    top[sc] = a > top[sc] ? a : top[sc];
                    step[sc] = abs(s - last) > step[sc] ? abs(s - last) : step[sc];
                    last = s;
                    dc += s;
                    if (a > peak) peak = a, psc = (int32_t)sc;
                }
            }
            dc = fabs(dc) / (3.0 * FS) / 32768;
            if (dc > dcs[sc]) dcs[sc] = dc;
            if (dc > worst) worst = dc;
        }
    for (sc = 0; sc < AS_N; sc++)
        if (top[sc] < 300)
            quiet++, snprintf(names + strlen(names), sizeof names - strlen(names), " %s", N_ATMOS[sc]);
    snprintf(what, sizeof what, "every scene sounds%s%s", quiet ? ", but not:" : "", names);
    check(what, !quiet);
    snprintf(what, sizeof what, "no DC at the corners of the knobs: at most %.2f %% of full scale", worst * 100);
    for (sc = 0; sc < AS_N; sc++)                       /* (each one over 1 %, not the worst alone: it hid four others) */
        if (dcs[sc] >= .01)
            snprintf(what + strlen(what), sizeof what - strlen(what), ", %s %.2f", N_ATMOS[sc], dcs[sc] * 100);
    check(what, worst < .01);
    snprintf(what, sizeof what, "no sample at full scale at the corners: the loudest %.1f dB (%s)", 20 * log10((peak + 1) / 32768.0), N_ATMOS[psc]);
    check(what, peak < 32767);
    clear();
    place(0, 0, 64, 64, 64, 64, 100, 0);
    trk_note_on(&trk[0], 48, 100);
    for (i = 0, last = 0; i < 12u * FS / CTL; i++) {    /* through all of them, five a second */
        if (i % 276u == 0)
            trk[0].p[P_E0] = (int16_t)(i / 276u * 4u % AS_N);
        memset(b, 0, sizeof b);
        track_render(&trk[0], b, CTL);
        for (j = 0; j < CTL; j++) {
            int32_t s = at_part(0)->buf[j];
            if (at_part(0)->fade < 32767 && abs(s - last) > jump)
                jump = abs(s - last), jsc = at_part(0)->sc;
            last = s;
        }
    }
    for (sc = 0; sc < AS_N; sc++) big = step[sc] > big ? step[sc] : big;
    snprintf(what, sizeof what, "SCENE turned: the largest step while one goes and the next comes is %d (%s), %d inside a scene", jump, N_ATMOS[jsc], big);
    check(what, jump > 0 && jump <= big);
}
static void names(void)
{
    uint32_t sc, k, l, ok = 1;
    clear();
    place(0, 0, 64, 64, 64, 64, 64, 0);
    check("the matrix offers the scene's four knobs, not SCENE, KEY, BEAT",
          !mod_dst_offered(&trk[0], MD_E1) && !mod_dst_offered(&trk[0], MD_E1 + 5) && !mod_dst_offered(&trk[0], MD_E1 + 6) && !mod_dst_offered(&trk[0], MD_E1 + 7) &&
              mod_dst_offered(&trk[0], MD_E1 + 1) && mod_dst_offered(&trk[0], MD_E1 + 4));
    for (sc = 0; sc < AS_N; sc++) {
        trk[0].p[P_E0] = (int16_t)sc;
        for (k = 1; k < 5u; k++) {
            const param_desc_t *d = atmos_desc(&trk[0], k);
            ok &= d && d->label && d->label[0] && d->min == 0 && d->max == 127;
            for (l = 1; ok && l < k; l++) ok &= !str_eq(d->label, atmos_desc(&trk[0], l)->label);
        }
    }
    check("every scene names its four knobs, each another word", ok);
}

int main(void)
{
    uint32_t i;
    names();
    rain();
    insects();
    parts();
    scenes();
    for (i = 0; i < NELEM(PLACES); i++)
        air_sound(&PLACES[i]);
    printf("atmos_test: %s\n", bad ? "FAILED" : "all checks ok");
    return bad != 0;
}
