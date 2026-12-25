/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Engine switches on a part (1.5: the engines' per-part state shares one region, engines.c eng_mem).
 *   build/host/union_test        (host_tests.sh inherited)
 *
 * Every pair (and A -> B -> A) of the engines that keep state per part, with ANALOG and WHEEL (state outside the region)
 * among them, on part 1 while part 2 plays other engines alongside, at three presets: a chord and a low note held,
 * released, still ringing at the next switch (the fade on the old engine), and once more with the next notes inside the
 * fade (they wait for the switch). Each sequence runs in its own fork()ed child from boot state. It fails when the child
 * does not run to its end (a signal, an exit status, no answer), or when a part stays silent through a step whose engine
 * and preset sound when played alone. No hashes are compared: how a switch sounds is pinned elsewhere (regress). */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/wait.h>

static void urun(uint32_t ms)
{
    uint32_t n = ms * (FS / 1000u) / CTL;
    int32_t o[2 * CTL];
    while (n--)
        mix_block(o, CTL);
}

/* engine e (preset pi) on t: notes base + a chord and base - 24; wait_ms before them (0: inside the fade). -> the part
 * sounded while they were held (t->peak, the part's own output; counted from 100 ms on: the old engine's fade is over) */
static int uplay(track_t *t, uint32_t e, uint32_t pi, uint32_t base, uint32_t wait_ms)
{
    static const uint8_t CH[4] = {0, 4, 7, 12};
    uint32_t i;
    int heard;
    host_preset_req(t, e, pi);                   /* eng_req: the audio side switches (voice.c engine_block) */
    urun(wait_ms);
    for (i = 0; i < 4u; i++)
        input_on(t, base + CH[i], 100);
    urun(100);
    t->peak = 0;
    urun(300);
    input_on(t, base - 24u, 110);
    urun(300);
    heard = t->peak > 0;
    for (i = 0; i < 4u; i++)
        input_off(t, base + CH[i]);
    input_off(t, base - 24u);
    urun(250);                                   /* still ringing at the next switch */
    return heard;
}

static const uint32_t UE[] = {0 /* ANALOG */, 7 /* WHEEL */, ENGI_PHYS, ENGI_WAVE, ENGI_FM6};
#define UNE (sizeof UE / sizeof UE[0])

/* a sequence in its own child. -> 1: it ran to its end, *silent has a bit for every step that stayed silent (bit k: part
 * 1's step k, bit 8 + k: part 2's); 0: the child died or answered nothing */
static int useq(const uint32_t *e, uint32_t n, uint32_t pi, uint32_t wait_ms, int alongside, uint32_t *silent)
{
    pid_t pid;
    int fd[2], st = 0, got;
    if (pipe(fd))
        return 0;
    fflush(stdout);
    if (!(pid = fork())) {
        uint32_t k, m = 0;
        host_tracks_init();
        for (k = 0; k < n; k++) {
            if (!uplay(&trk[0], e[k], pi + k, 60, wait_ms))
                m |= 1u << k;
            if (alongside && !uplay(&trk[1], UE[(k + 3u) % UNE], pi, 55, 10))   /* another part busy alongside */
                m |= 0x100u << k;
        }
        urun(1000);
        _exit(write(fd[1], &m, sizeof m) == (ssize_t)sizeof m ? 0 : 1);
    }
    close(fd[1]);
    got = read(fd[0], silent, sizeof *silent) == (ssize_t)sizeof *silent;
    close(fd[0]);
    return pid > 0 && waitpid(pid, &st, 0) == pid && WIFEXITED(st) && !WEXITSTATUS(st) && got;
}

/* engine e at preset pi alone, from boot: does it sound at all? (1 too when that child dies: the sequences then report
 * their silence, and the death itself shows in them) */
static int sounds_alone(uint32_t e, uint32_t pi)
{
    uint32_t silent = 0;
    return !useq(&e, 1, pi, 10, 0, &silent) || !silent;
}

static uint32_t nseq, nbad;
static void check(const uint32_t *s, uint32_t n, uint32_t pi, uint32_t wait)
{
    uint32_t silent = 0, k;
    nseq++;
    if (!useq(s, n, pi, wait, 1, &silent)) {
        if (nbad++ < 20u)
            printf("union_test: FAIL engines %u-%u-%u p%u w%u (%u steps): the sequence did not run to its end\n", s[0], s[1], n > 2u ? s[2] : 0, pi, wait, n);
        return;
    }
    for (k = 0; k < n; k++) {
        if (((silent >> k) & 1u) && sounds_alone(s[k], pi + k)) {
            if (nbad++ < 20u)
                printf("union_test: FAIL engines %u-%u-%u p%u w%u: part 1 silent in step %u (engine %u)\n", s[0], s[1], n > 2u ? s[2] : 0, pi, wait, k, s[k]);
            return;
        }
        if (((silent >> (8u + k)) & 1u) && sounds_alone(UE[(k + 3u) % UNE], pi)) {
            if (nbad++ < 20u)
                printf("union_test: FAIL engines %u-%u-%u p%u w%u: part 2 silent in step %u (engine %u)\n", s[0], s[1], n > 2u ? s[2] : 0, pi, wait, k, UE[(k + 3u) % UNE]);
            return;
        }
    }
}

int main(void)
{
    uint32_t a, b, pi, w;
    for (w = 0; w < 2u; w++)
        for (pi = 0; pi < 3u; pi++)
            for (a = 0; a < UNE; a++)
                for (b = 0; b < UNE; b++) {
                    uint32_t s2[2] = {UE[a], UE[b]}, s3[3] = {UE[b], UE[a], UE[b]};
                    uint32_t wait = w ? 0u : 10u;
                    check(s2, 2, pi, wait);
                    if (a != b)
                        check(s3, 3, pi, wait);
                }
    printf("union_test: %u engine switch sequences, %u failed: %s\n", nseq, nbad, nbad || !nseq ? "FAIL" : "ok");
    return nbad || !nseq;
}
