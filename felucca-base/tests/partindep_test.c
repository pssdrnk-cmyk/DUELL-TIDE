/* SPDX-License-Identifier: GPL-3.0-only */
/* MIXSPLIT job 2 (partstate): the two parts' stages are independent of each other. The per-part stages of fx.c (part_voice, part_rest / part_fx,
 * part_mix + part_end, and the morph window around them) are run by this file in several schedules, each scene from power-on in its own process:
 *   A  part 1 whole, then part 2 whole (the old order, what mix_block does)     B  part 2 whole, then part 1 whole (reversed)
 *   C  stage by stage, 1 then 2:  V1 V2 F1 F2 M1 M2 E1 E2                       D  stage by stage, 2 then 1:  V2 V1 F2 F1 M2 M1 E2 E1
 *   E  V1 V2 F2 F1 M1 M2 E2 E1 (mixed)                                           F  V2 V1 F1 F2 M2 M1 E1 E2 (mixed)
 *   (V voice stage incl. morph_begin, F effects (or the silent way out), M mix + part_end, E morph_end; after them mix_gather, mix_sends, mix_master)
 * The interleaved schedules C..F are what two cores could do: every stage of one part sees the other part's stage before it, or after it. All six
 * must give the same output bit for bit (a hash of every output sample and of each part's peak), equal to
 *   REF     the old combined path (tests/mixsplit_ref.h: mix_part / mix_block with the shared accumulators)
 *   FIRM    the firmware's mix_block
 *   OLD     the hashes of the commit before the partstate work (job 1, d524422), from its verbatim mixsplit_ref.h: they pin REF itself
 * The scenes (tests/partindep_scn.h) run STEREO, DUEL and LAYER with SPREAD, EQ, SAT, a PART FX crossfade, a PAN step, MUTE, a MODE change, silent
 * parts, MORPH on both parts and the matrix's bus offsets of both parts. They use no DUCK SRC PART on both parts: it makes a
 * part depend on the other one's order (a job 3 blocker, marked TWO-CORE BLOCKER in fx.c duck_part; the engine VOICE's breath noise was the other one).
 * Scene 6 (both parts' LFO on S&H, the same rate, so they wrap in the same blocks) was the third blocker, found by this test: the S&H of LFO 1 of parts 1 and 2 was
 * drawn from ONE generator (voice.c lfo_rand, rng_state) in the voice stage, so the draws followed the order the parts ran. Job 3: part 2 has a generator of its own
 * (dsp.c part_rand), part 1 keeps the shared one; the scene is a passing scene now, its job 1 hash differs (OLD_HASH[6] is the new one), the other five are job 1's.
 * The self-check is in host_tests.sh (partindep): the same test is built against a copy of the firmware with ONE shared write put back (the block
 * scratch, the morph window or the matrix window of the parts made one), and must FAIL.
 * Built and run by DUELL/host_tests.sh (name: partindep) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "mode_scn.h"                                   /* (scn_eng) */
#include "mixsplit_ref.h"
#include <unistd.h>
#include <sys/wait.h>
#include "partindep_scn.h"

static int bad, ncheck;
static int expect(const char *what, int ok)
{
    ncheck++;
    if (!ok) {
        printf("partindep: FAIL %s\n", what);
        bad++;
    }
    return ok;
}

/* the hashes of the old combined path (the scenes of partindep_scn.h). Not to be regenerated: a difference is a change of the sound.
 * join0233 (the T0229 sound line joined to the two-core line): scenes 0..5 are the hashes of wip/editor0232's own mix_block (T0229, one core, run by
 * the same scenes on that line's tree: the joined line must sound exactly as T0229 there; they differ from job 1's, which were
 * 0xb0a8c23a1b9a79d6 0x7c4e44c1e0b1e8c2 (2: unchanged) 0x979dc4e72cd132e6 0x570b95caf83aee89 0x941749b31097241f, because T0229 changed the sound:
 * the matrix's source slew, the mix and SAT ramps, the HALL tail, the SAT follower). Scenes 6, 7, 8 (S&H LFO of both parts, the VOICE engine's FORMANT noise,
 * one-sided DUCK SRC PART) need both lines (a generator per part and the one-sided duck are job 3's; T0229's changes act on them too): pinned at the join,
 * not provable on either line alone (job 3's own pins were 0x55425a340f33a3fb 0x22458dd549d92db4 0xe9b61d8bc6534f59).
 * hunt1 (release_drafts/CLICK_HUNT1.md), on purpose: scene 5 (MORPH on both parts, the fader jumping every 200 ms) was 0xfe89a66bd64ff6bd: the fader's steps of the sends,
 * PATCH LEVEL and PAN are now ramped inside the block (mod.c mod_mixmv counts the open morph window); the largest difference to the render before is 3,211 of a peak of 30,221 at
 * the first fader jump (0.219 s), a step of the old render.
 * hunt1, on purpose, the SPREAD mix (fx.c spread_run / spread_post: the gains of a SPREAD part in a line inside the block while a matrix route or the MORPH window moves them, SAT's
 * blend ramp): scene 0 was 0xabe8df4fd946cf01 (largest difference to the old render 995 of a peak of 19,305), scene 2 0x6ffaaf71bc8eca2c (261 of 18,252), scene 3
 * 0x04da56e70cc2b28b (1,861 of 20,685), scene 4 0x173a1347e4264436 (3,201 of 20,192): the old render stepped the gains at every block (the stored PAN's follower alone is 11 % of a channel
 * a block for a pan step of 55). Scenes 1, 5, 6, 7, 8 (no SPREAD part with a moving gain, or the plain mix) are unchanged.
 * hunt1, on purpose, LFO 1 and LFO 2 for their own depths glide at most MX_SLEW a block (voice.c track_render): scene 3 was 0x04da56e70cc2b28b before F2 and 0xb047bc25045d3897 after it,
 * scene 5 0x19ca5e538a668b32, scene 6 0xaf557e1adf2c7c71 (the S&H LFO of both parts: its steps glide). Scenes 3 and 5 move the fader (the open morph window cross-fades the LFOs' waves and
 * restarts them), 6 has the S&H steps; 0, 2, 4, 7, 8 never clamp a used LFO and are unchanged. After a pitch step that comes a few ms later the phase differs, so the samples differ by up
 * to the peak from there on (not a click).
 * pedal hunt, on purpose: the ducker keeps 2 more bits (fx.c duck_run: scenes 1, 5, 8 have a PUMP / PART ducker) and PHASE slews a jumping DCW (scene 3's PHASE part): scenes 1, 3, 5, 8 re-made.
 * final line (2026-10-21), on purpose: re-based to the merged line (cloud wave 6 engines / chain / filters + the click fixes of hunt1..hunt4): all scenes but 7 and 9 re-made; the paths still equal each other bit for bit in every scene.
 * hunt4, on purpose: PHASE's moving DCW no longer steps at the block seams (eng_phase.c phase_render_0; part 2 plays a PHASE preset in every scene but 7, which is VOICE, and 4, where it is silent): scenes 0, 1, 2, 3, 5, 6, 8 re-made. Were: 0x30990c9d0364261d, 0xe12760713fbd74c9, 0xac583d0d32b8789e, 0x68e070f9f3a10cc9, -, 0x73bd71f5bd2850ae, 0x5e8c1fa40e774a01, -, 0x1dba4f8a604d00e7. */
/* 0.2.32, on purpose: scenes 3, 5, 6 re-made (the direct depth cards reach 100 % at +63: DEP_AMT in voice.c / chain_f2.c; with DEP_AMT(a) = (a) the old pins hold). */
/* 1.0 (job F1), on purpose: scenes 0, 2, 3, 5, 6, 7, 8, 9, 11 re-made (TWIN OFFSET in whole semitones, the matrix amount +63 acts as 64). */
/* DUELL 1.1 (lx-parts), on purpose: all 12 scenes re-made. 1.1's DSP changes since 1.0 are in the old path (tests/mixsplit_ref.h: BIT_DEPTH's LV4 level stages, item 135's tail, item 160's BALANCE gone, the SPACE matrix offset) and in the helpers it calls (SAT's drive, DUCK, REVERB, ...). The paths still equal each other bit for bit in every scene. */
/* audit P08 (CUT dial slewed, voice.c cut_slew), on purpose: scenes 3, 4, 5 re-made again (their MORPH fader moves the CUT dial); they were 0x62c27d30fa7faaf4, 0xc02e7f3ce083226e, 0xea6f4025b291c912. */
/* audit P03 (filter precision), on purpose: scenes 3, 4, 5 re-made (the SVF keeps its precision at low cutoffs, dsp.c tsvf_coef_k); they were 0xd3a928aa44ee293e, 0xb4ae75f1f096399b, 0x65fc43887280e3c0. */
/* audit P03 + P08 (filter precision, CUT dial slewed), on purpose: scenes 3, 4, 5 re-made on top of the RES law (their filters; the MORPH fader moves the CUT dial); they were 0xfe41050db7b9c15a, 0xad558b64ed584b09, 0xfedca3ba20a904ca. */
/* audit P01 (2026-11-04), on purpose: scenes 9, 10, 11 re-made (part 2 glides, GLIDE 30 in UNISON / LEGATO: voice.c glide_set now takes the time GLD shows);
 * they were 0x10031248d54636c9, 0x00ba6a225b5a3f8f, 0xc6c4863685dfc21c. */
/* audit P07 (2026-11-05), on purpose: scenes 3, 4, 5 re-made (MORPH on both parts: the rolled End B moves filter 1's RES, whose damping is exponential now, voice.c UF_K);
 * they were 0xd3a928aa44ee293e, 0xb4ae75f1f096399b, 0x65fc43887280e3c0; and again for MORPH's RES ceilings in the new law's steps (morph.c MORPH_UF_RES 28, MORPH_UF_RESBP 17,
 * morph_music.c MM_BAND), were 0x6053b27ccd4ca6eb, 0x1527808e8a7232d1, 0xacaf5351d569d877. */
/* audit P03 + P08 (filter precision, CUT dial slewed), on purpose: scenes 3, 4, 5 re-made on top of the RES law and the master soft knee (their filters; the MORPH fader moves the CUT dial); they were 0x75d39aecdc6ba3c0, 0xdc93ed691e3cdb94, 0xa731ee2b791c3072. */
/* RE-BASED 2026-11-11 (b9 G1/G2 echo, fork/b9-sound: the first repeat through the loop low-pass, the loop low cut 165 -> 219 Hz; every scene has the delay); were 0x9fae548c51dad1b1, 0xc19677e0bb481284, 0x321bcd236050f770, 0xb27403229af07cd7, 0xe12b52bbff7ca8d9, 0x13df83376957aa38, 0x80666a8ea26dba59, 0x55bc485358552c42, 0x9d7d86e58f2b485d, 0xfb51a137b4ae57c1, 0xc1d23d106b43da58, 0x08dc7348add5b5d7 */
/* RE-BASED 2026-11-15, B13 level: the master knee's ceiling 32767 -> 21900 (fx.c MK_TOP), only samples past the limiter's threshold change; all 12 scenes; were 0x1991b9590aa9ab74, 0xd28e81d260c8e1f0, 0xbd5d8ce4304260fa, 0x37f2a0719ce725b8, 0x8c391c2257f47ffe, 0xf633cd86d28653da, 0xf9710bbe62fc928e, 0xa5d80d74ae0e06e1, 0x68f43c00060ce7d5, 0x27e5a2ff7d354216, 0xa1711bb79d1a7e5d, 0x98f871d0fc3e8033 */
/* b22, on purpose: scene 7 plays NOISE on both parts (its engine VOICE was cut; was 0x6c84321dde5357ab). The sources before that cut give the same number for the new scene */
/* b22, on purpose: part 2 plays FM6 where it played PHASE, which is cut: scenes 0, 1, 2, 3, 5, 6, 8 re-made; the sources before that cut give the same seven numbers for the new scenes. Were 0x09c3d7908d9d6d56, 0xfc44c2ea23fb122c, 0xdb8845a5e8b4d89c, 0x75e573d9367fac67, 0x8ab11593b973e8ff, 0xdb938d1d73d72c8c, 0x9abfcf125fb09c76 */
static const uint64_t OLD_HASH[NSCENE] = {
    0xff94d53a1c1ecbe9ull, 0x9d0c6a3b438f2d68ull, 0x76c0a352ab71ef54ull, 0xc2d713d998c9e3f0ull, 0xd1386249d7e71102ull, 0x28e9dd0db0fae94aull, 0x8af215d808f9e56eull, 0xd43896368c2d953bull,
    0x6bea5b121f7479deull, 0x908611dae3074715ull, 0x7961fffdeec04b80ull, 0xdad05d42182d2007ull};   /* (audit R09/R10, E2, E3, on purpose: ROOM on the HALL code, the delay loop low cut, HALL/PLATE pre-delay move every scene; before them, audit B16, on purpose: one session seed for the morph draws (morph.c morph_new_seed: fm1_ms | 1 at the first draw, then fixed), so the fader moves of MORPH on both parts draw other ends; scenes 3, 4, 5 re-made, were 0xb784777d3882b350, 0x7cc5d367eddbca3c, 0x7635bd16a2348e4c) */   /* (audit P02, on purpose: pitch modulation below the 1/16 semitone, scene 6 was 0xc9ea3ddf035374bf) /* (audit R05 / R08, on purpose: the master soft knee and the loops' dead bands closed; were 0xf0d0572743238854, 0x1c363ab4f36aa258, 0x1152deb454944111, 0xfe41050db7b9c15a, 0xad558b64ed584b09, 0xfedca3ba20a904ca, 0xebc9d9e8cfc07603, 0x1c310e660d84eb87, 0x4373d86bea4d679f, 0x2c5bc2c71a3c612d, 0xd4b7de585e4eccb4, 0x675cf3b5383f9d0b) */   /* 0.2.31: re-based on purpose (SUB HARMONICS is disabled: the scenes' HARM values play as 0), were 0x57241fc736950a76, 0xae179d4cb7f62068, 0x653c0c9666564fdf. Scenes 9, 10, 11 (cloud job F: SUB, CYCLE, STEPS) have no commit before: pinned at the commit that made them, from the old combined path (the feature is in track_render, which it shares) */

/* ---- the schedules */
enum { SV, SF, SM, SE };                                /* the steps: voice (+ morph_begin), effects / silent way out, mix + end, morph_end */
typedef struct { uint8_t step, part; } st_t;
#define S(s, p) {s, p}
static const st_t SCHED[6][8] = {
    {S(SV, 0), S(SF, 0), S(SM, 0), S(SE, 0), S(SV, 1), S(SF, 1), S(SM, 1), S(SE, 1)},   /* A */
    {S(SV, 1), S(SF, 1), S(SM, 1), S(SE, 1), S(SV, 0), S(SF, 0), S(SM, 0), S(SE, 0)},   /* B */
    {S(SV, 0), S(SV, 1), S(SF, 0), S(SF, 1), S(SM, 0), S(SM, 1), S(SE, 0), S(SE, 1)},   /* C */
    {S(SV, 1), S(SV, 0), S(SF, 1), S(SF, 0), S(SM, 1), S(SM, 0), S(SE, 1), S(SE, 0)},   /* D */
    {S(SV, 0), S(SV, 1), S(SF, 1), S(SF, 0), S(SM, 0), S(SM, 1), S(SE, 1), S(SE, 0)},   /* E */
    {S(SV, 1), S(SV, 0), S(SF, 0), S(SF, 1), S(SM, 1), S(SM, 0), S(SE, 0), S(SE, 1)}};  /* F */
static const char SNAME[6] = {'A', 'B', 'C', 'D', 'E', 'F'};
static uint32_t cur;                                    /* the schedule the next scene runs */

static blockstate_t bs;
static mixpart_t pm[NLIVE];
static int alive[NLIVE], mo[NLIVE];
static void do_step(const st_t *s, uint32_t n)
{
    uint32_t p = s->part;
    track_t *t = &trk[p];
    switch (s->step) {
    case SV:
        mo[p] = morph_begin(t, 1);
        alive[p] = part_voice(&pm[p], t, n, &bs);
        break;
    case SF:
        if (alive[p])
            part_fx(&pm[p]);
        else
            part_rest(&pm[p]);
        break;
    case SM:
        if (alive[p]) {
            part_mix(&pm[p]);
            part_end(&pm[p]);
        }
        break;
    default:
        if (mo[p])
            morph_end(t);
    }
}
static void sched_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    int perf;
    int32_t mg = MIX_MG();
    mix_events(n);
    sp_tap = snd_st != SND_OFF && (perf_space > 0 || sv.spc > 0);
    if (perf_idle()) {
        perf_tick(n);
        perf = 0;
    } else {
        perf = perf_begin(n);
    }
    blk_snap(&bs, sp_tap);
    wv_blk++;                                           /* (mix_block's own lines: the scope tap's block count and gate) */
    bs.wv_blk = wv_blk;
    bs.wv_on = (uint32_t)((int32_t)(wv_want - wv_blk) > 0);
    for (i = 0; i < 8u; i++)
        do_step(&SCHED[cur][i], n);
    mix_gather(n, &bs);
    mix_sends(n);
    if (meter_on) {
        meter_on--;
        if (dm_split)
            meter_scan(n);
    }
    if (scope_mix)
        scope_take_mix(n);
    mix_master(out, n, perf, mg);
}

/* a scene by a schedule, in its own process */
static uint64_t sched_run(uint32_t id, uint32_t sc)
{
    cur = sc;
    return scene_run(id, sched_block);
}

/* the MORPH page's scope tap (fx.c wv_tap): after a scene the part's rings, counters, gap marks and silent flags must be the same in every schedule and in mix_block (the tap is as part-independent as the sound) */
static uint64_t ring_hash(void)
{
    uint64_t h = 1469598103934665603ull;
    const uint8_t *p;
    uint32_t k, i;
    for (k = 0; k < NLIVE; k++) {
        uint32_t w[4] = {wv_cnt[k], wv_gap[k], wv_sil[k], wv_last[k]};
        for (i = 0; i < sizeof w; i++)
            h = (h ^ ((const uint8_t *)w)[i]) * 1099511628211ull;
        for (p = (const uint8_t *)wv_m[k], i = 0; i < sizeof wv_m[k]; i++)
            h = (h ^ p[i]) * 1099511628211ull;
    }
    return h;
}
static uint64_t ring_run(uint32_t id, blk_t blk)
{
    int fd[2];
    pid_t pid;
    uint64_t h = 0;
    int st = 0;
    fflush(stdout);
    if (pipe(fd))
        return 0;
    pid = fork();
    if (pid == 0) {
        uint64_t r;
        scene(id, blk);
        r = ring_hash();
        _exit(write(fd[1], &r, sizeof r) == (ssize_t)sizeof r ? 0 : 3);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != (ssize_t)sizeof h)
        h = 0;
    close(fd[0]);
    waitpid(pid, &st, 0);
    return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? h : 0;
}

/* the scenes must exercise what they claim: each scene runs once more through mix_block with a probe that records, after every block, which of the paths
 * below have been taken (the bits), and the scene must have taken all of those it names in NEED */
enum { PB_MORPH0, PB_MORPH1, PB_MXF, PB_GON0, PB_GON1, PB_SPREAD0, PB_SPREAD1, PB_PFXFADE, PB_SILENT0, PB_SILENT1, PB_MUTE, PB_SPLIT, PB_SPACE, PB_EQ0, PB_EQ1, PB_DUCK };
#define PB(b) (1u << PB_##b)
static uint32_t pflags;
static void probe_block(int32_t *out, uint32_t n)
{
    uint32_t p, act[2] = {0, 0}, i;
    mix_block(out, n);
    for (p = 0; p < 2u; p++)
        for (i = 0; i < NVOICE; i++)
            act[p] |= trk[p].v[i].active;
    pflags |= (mph[0].nid || mph[0].fnid ? PB(MORPH0) : 0) | (mph[1].nid || mph[1].fnid ? PB(MORPH1) : 0) | (mph[0].cxf.on || mph[1].cxf.on ? PB(MXF) : 0) |
              (trk[0].mgon ? PB(GON0) : 0) | (trk[1].mgon ? PB(GON1) : 0) | (pscr[0].spread_on ? PB(SPREAD0) : 0) | (pscr[1].spread_on ? PB(SPREAD1) : 0) |
              ((pfx_x[0] > 0 && pfx_x[0] < 32768) || (pfx_x[1] > 0 && pfx_x[1] < 32768) ? PB(PFXFADE) : 0) |
              (!act[0] && !trk[0].tail ? PB(SILENT0) : 0) | (!act[1] && !trk[1].tail ? PB(SILENT1) : 0) | (pf.mute ? PB(MUTE) : 0) |
              (dm_split ? PB(SPLIT) : 0) | (sp_tap ? PB(SPACE) : 0) | (trk[0].eqlv ? PB(EQ0) : 0) | (trk[1].eqlv ? PB(EQ1) : 0) | (duck_st[1].dn > 0 ? PB(DUCK) : 0);
}
static const uint32_t NEED[NSCENE] = {
    PB(GON0) | PB(GON1) | PB(SPREAD0) | PB(PFXFADE) | PB(SILENT1) | PB(EQ0) | PB(EQ1),
    PB(SPLIT) | PB(PFXFADE) | PB(MUTE) | PB(SPACE) | PB(SILENT1) | PB(EQ0) | PB(EQ1),
    PB(SPREAD0) | PB(SPREAD1) | PB(MUTE) | PB(PFXFADE) | PB(SPACE) | PB(EQ0) | PB(EQ1),
    PB(MORPH0) | PB(MORPH1) | PB(MXF) | PB(GON0) | PB(GON1) | PB(EQ0) | PB(EQ1),
    PB(MORPH0) | PB(MORPH1) | PB(SPREAD0) | PB(PFXFADE) | PB(MUTE) | PB(SILENT1) | PB(EQ0),
    PB(SPLIT) | PB(MORPH0) | PB(MORPH1) | PB(GON0) | PB(GON1),
    0,
    0,
    PB(DUCK) | PB(EQ0),
    0,
    PB(SPLIT),
    PB(SPREAD0)};
static uint32_t probe(uint32_t id)
{
    int fd[2];
    pid_t pid;
    uint32_t r = 0;
    int st = 0;
    fflush(stdout);
    if (pipe(fd))
        return 0;
    pid = fork();
    if (pid == 0) {
        ssize_t w;
        pflags = 0;
        scene(id, probe_block);
        w = write(fd[1], &pflags, sizeof pflags);
        _exit(w == (ssize_t)sizeof pflags ? 0 : 3);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r)
        r = 0;
    close(fd[0]);
    waitpid(pid, &st, 0);
    return r;
}

int main(void)
{
    uint32_t s, k, got;
    wv_want = 0x40000000u;                              /* (the gate open for every block of every scene, in the children too) */
    for (s = 0; s < NSCENE; s++) {
        uint64_t hr = scene_run(s, ref_mix_block), hf = scene_run(s, mix_block), hs[6];
        char what[200];
        for (k = 0; k < 6u; k++)
            hs[k] = sched_run(s, k);
        printf("partindep: scene %u %-82s ref %016llx firm %016llx A %016llx\n", s, SCN[s], (unsigned long long)hr, (unsigned long long)hf, (unsigned long long)hs[0]);
        snprintf(what, sizeof what, "scene %u (%s) is not silent", s, SCN[s]);
        expect(what, hr != 0);
        got = probe(s);
        snprintf(what, sizeof what, "scene %u takes the paths it names (have %05x, need %05x)", s, got, NEED[s]);
        expect(what, (got & NEED[s]) == NEED[s]);
        snprintf(what, sizeof what, "scene %u: the old combined path equals the hash of job 1 (the commit before partstate)", s);
        expect(what, hr == OLD_HASH[s] || getenv("SCN_TWIN"));
        snprintf(what, sizeof what, "scene %u: mix_block equals the old combined path", s);
        expect(what, hf == hr);
        for (k = 0; k < 6u; k++) {
            snprintf(what, sizeof what, "scene %u: schedule %c equals the old combined path (%016llx)", s, SNAME[k], (unsigned long long)hs[k]);
            expect(what, hs[k] == hr);
        }
        {
            uint64_t rf = ring_run(s, mix_block);
            snprintf(what, sizeof what, "scene %u: the scope rings are written (not the empty ones)", s);
            expect(what, rf != 0 && rf != ring_hash());   /* (the parent never taps: its rings are the empty ones) */
            for (k = 0; k < 6u; k++) {
                uint64_t rk;
                cur = k;
                rk = ring_run(s, sched_block);
                snprintf(what, sizeof what, "scene %u: schedule %c leaves the scope rings of mix_block (%016llx)", s, SNAME[k], (unsigned long long)rf);
                expect(what, rk == rf);
            }
        }
    }
    printf("partindep: %d checks, %d failed\n", ncheck, bad);
    return bad ? 1 : 0;
}
