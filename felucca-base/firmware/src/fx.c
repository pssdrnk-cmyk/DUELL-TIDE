/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST and INSERT (1.5), then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono buses, stereo dry mix.
 * DUELL step 5 (SPEC 5b.1): the buses come twice (fx_bus.c, a template), A and B. STEREO and LAYER: A is the shared
 * buses, as always (B idle: no cost). SPLIT: A takes part 1's sends and returns to the left only, B part 2's to the
 * right only (mix_block, split_buses): nothing of one part reaches the other side. The two delays share dly_buf (each half
 * of it); the chorus and reverb lines of B are its own (pool) */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 at 40 BPM does not fit (1.5 s); it halves to 1/8 (delay_samples) */
#define DLY_HALF (DLY_LEN / 2u)  /* SPLIT: each part's delay (0.74 s; a longer time halves until it fits: delay_split) */
#define CHO_LEN 2048u
/* A silent bus and a silent master are not run. The plain delay loop (fx_bus.c fx_buses_m) is left out of a block whose delay
 * input is 0 while the whole line has been written with zeros (dz) and its loop states are 0 (the chorus skipping too: cho_zs); the master's DC blocker, limiter
 * and knee (mix_master) are left out of a block whose mix is 0 while the DC blocker is at 0 and the limiter's envelope is back at its threshold. Each gives
 * then exactly the zeros the loop would have given and leaves its state as the loop would have left it (tests/silentskip_test.c, built with -DSIL_NOSKIP for the
 * firmware without the skip). */
#if !defined(SIL_NOSKIP)
#define SIL_SKIP 1
#else
#define SIL_SKIP 0
#endif
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
#define REV_COMB_N (1116 + 1188 + 1277 + 1356)
static int16_t rev_comb[REV_COMB_N] __attribute__((section(".pool")));
typedef union {                         /* ROOM's allpasses; SPRING's allpass chain (int32: no clamps) */
    int16_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
} revu_t;
static revu_t rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
typedef struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    int32_t dly_h[2];                    /* the delay loop's low cut (dly_wr): its low-pass (Q6) and the remainder of its step */
    uint32_t dm_pl, dm_pr;               /* the delay's modulation (fx_bus.c dly_mod): the two LFOs' phases (left, right tap) */
    int32_t dm_xl, dm_xr, dm_dev;        /* .. the two taps' offsets now (Q16 samples) and the depth reached (Q8 samples; glides, 0 = at rest) */
    int32_t cho_dq;                      /* the chorus's depth reached (Q8; fx_bus.c: it glides over a block, no jump of the read point) */
    uint8_t cho_on;                      /* .. cho_dq holds one (0: the first block takes its depth at once) */
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    int32_t lo_lp, lo_k, lo_g;           /* the reverb's LOW CUT (fx_bus.c rev_locut): the low-pass (Q12), its coefficient now (Q20) and the filter's share (Q12; 0 = off) */
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 2 HALL, 3 SHIM, 4 RESO, 5 PLATE) */
    uint16_t pl_w[10];                   /* PLATE: its ten lines' write indices (rev_plate), */
    int32_t pl_lp[2], pl_le[2];          /* .. the two loops' low-passes and their steps' remainders, */
    uint32_t pl_ph1, pl_ph2;             /* .. the two read points' sines (0.5 Hz, 0.3 Hz) */
    uint32_t sh_w, sh_ph;                /* SHIM (ported from JIANT): its line's write count, the grains' phase */
    int32_t sh_hp, sh_he;                /* .. its output's low cut (~14 Hz) and that step's remainder */
    uint32_t sh_pu, sh_pd;               /* .. PITCH / MOD (fx_bus.c rev_shimx): the up and the down grains' phase (Q16 of SH_LEN), */
    uint32_t sh_l1, sh_l2;               /* .. the MOD's two sines, */
    int32_t sh_z[4];                     /* SHIM's input low-pass (fx_bus.c sh_lp2): the two samples before of each of its two stages */
    int32_t sh_q[4];                     /* .. the return's low-pass (fx_bus.c sh_lp2), the same two stages */
    int32_t sh_g;                        /* .. the return's gain (Q15: it fades out and in over a change of PITCH), */
    uint8_t sh_x, sh_cfg;                /* .. sh_x 1: rev_shimx runs (0: the plain loop, the state above is from rest), sh_cfg the PITCH it plays (SHP_*) */
    int32_t rs_lp[4];                    /* RESO (ported from JIANT): the combs' loop low-passes */
    uint16_t rs_w;                       /* .. their write index (each its own line, RS_LEN) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
    uint16_t cho_z;                      /* (fx_bus.c cho_zrun): the chorus line's run of zero samples written (saturates at CHO_LEN: the whole line is 0) */
    uint32_t rq;                         /* the reverb has given exact silence for this many samples with no input (fx_bus.c rev_tail: past REV_IDLE it is not run) */
    uint8_t byp;                         /* BYPASS of the REVERB: 1 = skipped, its buffers cleared (fx_bus.c rev_byp) */
    uint8_t cho_zs;                      /* .. 1: this block's chorus input is all 0 and the whole line was 0 before it: cho_run leaves the chorus loop out, whatever the delay's MODE (its output is 0) */
    uint32_t dly_g;                      /* the plain delay's read offset now (Q15 samples; fx_bus.c fx_buses_m: a TIME or tempo change slides to it; 0 = not running, the next block takes the time at once) */
    uint32_t dz, dz_w;                   /* (fx.c sil_dly): the samples behind the delay's write head read back as 0 in a row (past the line's length: all of it is 0), and the write index at sil_dly's last call */
} fxs_t;
static fxs_t fx;
static int32_t lo_buf[CTL];             /* the reverb low cut's output block (fx_bus.c rev_locut; bus A and B run one after the other) */
/* PERFORM's SPACE (perform.c, the knob ui_perform.c): a macro on the shared buses, applied to the values they use (song.g,
 * the patch's and the multi's, is never written). While SPACE is off its middle (or gliding back to it: sv.on) the buses read these
 * instead of song.g's (fx_bus.c SV_*); in the middle (sv.on 0) every bus reads song.g as ever: bit for bit. space_step (below, after
 * perform.c) makes them a block at a time; s = SPACE / 100 (-1 .. 1), each value from the stored one:
 *   the sends into the chorus, the delay and the reverb (every part's, both buses in DUEL)   x (1 - 0.85 |s|) left .. x (1 + 0.13 s) right
 *   the reverb's SIZE (its decay; ROOM, SPRING, HALL, SHIM, RESO each read it as ever)       r - 0.75 r |s| left .. r + (150 - r) s right
 *   the delay's FDBK                                                                        x (1 - 0.75 |s|) left .. up to 0.92 right (OCTAVE UP 0.79)
 *   the chorus's DEPTH                                                                      x (1 - 0.8 |s|) left .. up to the knob's largest right
 * Not the delay's TIME (a moving delay time bends the echoes' pitch, weird and glitchy). RESO to the right: its
 * SIZE no higher than SV_RESO_TOP (or the stored SIZE if that is higher) and its send not above x 1 (space_sends): with SIZE 150 (0.9992) and
 * the send x 1.6 its four tuned combs rang into their int16 limit, a hard clip inside the loop, on a held chord (5 % of the comb cells at the
 * limit at any moment; now 0.3 %: tests/perform_test.c). */
static struct {
    uint8_t on;                          /* SPACE off its middle, or gliding back: the values below are the buses' */
    int32_t spc;                         /* SPACE now, Q8 (-25600 .. 25600: -100 .. 100), gliding to the knob's (0.29 s over the range) */
    int32_t spc0;                        /* .. the last block's (the stereo width's ramp: space_width) */
    int32_t rsize;                       /* the reverb's SIZE as the models read it (past 127 to the right: the models cap their gains) */
    int32_t dfb;                         /* the delay's feedback (Q15: DLY_FBQ of FDBK) */
    int32_t oct;                         /* .. how far OCTAVE UP lowers its ceiling to the right (Q15; glides over 0.19 s when the MODE changes) */
    int32_t cdep;                        /* the chorus's depth (CDEPTH x 6 as stored) */
    int32_t sg, sg0;                     /* the sends' gain (Q15), this block's and the last one's (a ramp between them) */
    int32_t ac, ad, ar;                  /* the send floors to the right: every part's chorus, delay and reverb send at least this
                                          * (Q15 of a send's range, 32766 = send 127; space_tap) */
} sv;
#define SV_ADD_C 5568                            /* SPACE +100's send floor (every send at least this): chorus 17 % of a send's range (send 22 of 127; 3 dB under the first values) */
#define SV_ADD_D 8352                            /* .. delay 25.5 % (send 32) */
#define SV_ADD_R 13922                           /* .. reverb 42.5 % (send 54) */
#define SV_RESO_ADD 43                           /* .. RESO's reverb floor: 43 / 256 of it (10 %, send 13): its tuned combs rang into their int16 limit */
#define SV_SHIM_ADD 128                          /* .. SHIM's: 128 / 256 (30 %, send 38): with the part's own send on top its ROOM combs did */
static int32_t sp_fc[CTL], sp_fd[CTL], sp_fr[CTL];   /* SPACE to the right: what the parts' send floors add to the chorus, delay, reverb */
static int32_t sp_fc_a[CTL], sp_fd_a[CTL], sp_fr_a[CTL];   /* .. DUEL's part 1's (bus A) */
static uint8_t sp_tap;                           /* this block the parts add their floors (space_tap: SPACE right of the middle) */
#define SV_KNEE 1638                             /* the floor's soft knee: 5 % of a send's range either side (Q15 of the range) */
#define SV_RSIZE (sv.on ? sv.rsize : song.g[G_RSIZE])
static uint8_t byp_blk;                          /* BYPASS of the shared effects as this block saw them (mix_sends copies byp_sh once; BYS_*) */
static int32_t byp_cg = 32768;                   /* .. the CHORUS's input gain (Q15), the same ramp */
static int32_t byp_dg = 32768;                   /* .. the DELAY's return and feedback gain (Q15): ramps down to 0 and back over 8 blocks (mix_sends) */
/* FDBK (0 .. 120) as the loop's gain (Q15): 230 a step as ever up to 100 (0.70), above it 570 a step to 34,400 at 120 (1.05: a controlled
 * dub runaway; dly_wr's soft clip holds the loop; FDBK 118 and up pass unity). OCTAVE UP gives more back than it takes (two voices at a time): with COLR and CHANCE at
 * their tops it runs away from FDBK 110, 112 or 114 up, by TIME. SPACE's own largest is below that: 0.92, in OCTAVE UP 0.79, FDBK 105 (space_vals) */
static inline int32_t DLY_FBQ(int32_t v)               /* (a stored value above the knob's 120 plays as 120) */
{
    v = v > 120 ? 120 : v;
    return v * 230 + (v > 100 ? (v - 100) * 340 : 0);
}
#define SV_DFB (sv.on ? sv.dfb : DLY_FBQ(song.g[G_DFDBK]))
#define SV_CDEP (sv.on ? sv.cdep : song.g[G_CDEPTH] * 6)
#define SV_CDEP_TOP (127 * 6)                    /* SPACE: the chorus's largest DEPTH to the right, the knob's own (2x it makes
                                                  * a +-0.8 semitone wobble on ACID ETHER's chorus, M06); a stored depth above it is kept */
#define RS_KNEE 20000                            /* RESO's soft limit inside its loop starts here (fx_bus.c rev_reso; the 16-bit end is 32767) */
#define SV_RESO_TOP 100                          /* SPACE: RESO's largest SIZE to the right (its combs' loop 0.952: fx_bus.c rev_reso) */
/* SHIM's own memory per bus (the one extra RAM of the JIANT models; RESO has none, it lives in ROOM's combs): its octave-up
 * line (4 KB) and the block of its output that returns into the next block's input (CTL int32) */
#define SH_LEN 2048u
typedef struct { int16_t buf[SH_LEN]; int32_t fb[CTL]; } shim_t;
static shim_t shim __attribute__((section(".pool")));
/* bus B (SPLIT, part 2): its own chorus line, reverb lines and states (pool: zero at boot, cleared at each switch to SPLIT) */
static int16_t cho_buf_b[CHO_LEN] __attribute__((section(".pool")));
static int16_t rev_comb_b[REV_COMB_N] __attribute__((section(".pool")));
static revu_t rev_u_b __attribute__((section(".pool")));
static fxs_t fx_b __attribute__((section(".pool")));
static shim_t shim_b __attribute__((section(".pool")));

/* SPRING (G_RTYPE 1): one spring of a spring tank, mono like the other buses, in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one's block out and clears both buffers. */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / 2u >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* SHIM (G_RTYPE 3) and RESO (G_RTYPE 4): ported from JIANT (https://github.com/juanjiant-bit/JIANT, v0.6.3, firmware/src/fx.c:
 * rev_shimmer, rev_reso; GPL-3.0, a fork of Felucca by juanjiant-bit), see LICENSING.md. Changed for DUELL: both buses (fx_bus.c),
 * no extra parameters (JIANT's MOD, RATE, WIDE do not exist here: SHIM's amount and RESO's voicing are fixed below, SIZE and
 * DAMP act as on the REVERB page), RESO reads the scale of the part its bus carries.
 *   SHIM  ROOM with its output an octave up fed back into its input (two crossfaded grains reading a 2048-sample line at twice
 *         the speed: a pitch shifter): each pass round the loop an octave higher, a halo of rising partials. SIZE DAMP as ROOM.
 *   RESO  four combs tuned to the part's scale (ROOT and SCALE: its I III V VII from C3), a sympathetic string each: whatever
 *         is sent rings in the key. SIZE their sustain (to 0.9992), DAMP their brightness. In ROOM's comb memory.
 * SHIM has a ~14 Hz low cut on its output and return: ROOM's loop holds a small constant offset after its tail (a few LSB, from
 * its floors; unchanged in ROOM), which SHIM would otherwise keep sounding for ever.
 * Both are mono like ROOM (the return is the same on both channels; in SPLIT it is folded to the part's own side).
 * (JIANT's CLOUD, a 32 KB granular wash, is not ported: see the report / LICENSING.md) */
#define SH_AMT 11000                     /* SHIM's feedback, Q15 (0.336): soft, with the low-pass of fx_bus.c sh_lp2, on the line and on the return, so the octave-up copy of ROOM's resonance near 7.7 kHz (15.3 kHz) does not whistle */
#define SH_GATE 4                        /* the return's soft gate (-79 dBFS, low enough not to cut the shimmer part of the tail off at an audible level): a halo under it dies instead of ringing on for ever */
#define SH_FADE 74                       /* PITCH changed: the return fades out and in, 32767 / 74 = 443 samples, 10 ms each way */
#define SH_L1 28243u                     /* MOD's two sines, the phase a sample: 0.29 Hz and 0.47 Hz at 44.1 kHz (they never line up: no steady vibrato) */
#define SH_L2 45774u
#define SH_OGATE 2                       /* the output's */
#define RS_LEN 1024u                     /* each comb's line, in rev_comb: down to ~43 Hz */
_Static_assert(sizeof rev_comb / 2u >= 4u * RS_LEN, "RESO in ROOM's buffers");
static inline uint32_t scale_set_mask(void);                   /* seq.c */

/* HALL (G_RTYPE 2, 1.2): a smooth, dense, stereo reverb, again in ROOM's buffers (its few states and one block
 * of work in the pool, no .bss). ROOM's 4 combs each ring on their own (the metallic tone); here every echo
 * goes round 8 lines that all feed each other, and they run at half the rate (22.05 kHz: the same memory holds
 * twice the time, so twice the resonances, at half the work; the tail stops near 10 kHz, as a hall's air
 * does). The send (every other sample of it, low-passed 1 2 1; ROOM's level) -> a low cut (~110 Hz: no boom
 * in a long tail) -> 2 allpass diffusers (rev_ap: a drum's click smeared into a burst) -> into the 8 lines
 * (rev_comb, mutually prime lengths, 21 .. 34 ms). Lines 1, 2, 4, 7 are read through slow sines (+-HL_MOD
 * samples, between samples; 0.37 or 0.74 Hz, each in its own phase): the resonances drift instead of ringing.
 * Lines 0, 3, 5, 6, read at their ends, go through a one-pole low-pass (DAMP: the mixing takes every echo
 * through them); every
 * line through its gain (from its length: all decay alike; RT60 measured at DAMP 60: 0.5 s at SIZE 0, 1.8 s at 64,
 * 3.2 s at 90, 5.6 s at 127; 6.4 s at DAMP 0); then the 8 x 8 mixing: a conference matrix (Paley,
 * order 8: every line feeds the 7 others, +-1 each, none itself: no flutter at a line's own length), with
 * the send added. Stereo: left lines 0 3 4 -7, right 1 2 5 6 (sums spread over the matrix's rows); the wet
 * bus (mono) gets left + right, rev_side left - right, which mix_block adds to the left and takes from the
 * right (rev_side_mix). Back to 44.1 kHz between samples. Rounding: the lines' gains round to the nearest (the
 * quiet lines too, hall_end: the tail decays as it should down to the lines' last LSB and then ends in exact silence),
 * and the low-passes keep their steps' remainders (no offset).
 * ROOM (G_RTYPE 0) runs this same code with a short decay (fx_bus.c hall_gains, room: RT60 0.25 s at SIZE 0, 0.6 s at 64, 1.6 s at 127): a short, diffuse, stereo room.
 * The 4-comb mono model (fx_bus.c rev_room) is SHIM's base now. */
#define HL_NL 8u                         /* lines */
#define HL_NAP 2u                        /* diffusers */
#define HL_NC (CTL / 2u)                 /* a block at half the rate */
#define HL_MOD 8                         /* the taps' swing, samples (read 2 .. 18 samples short of the end) */
#define HL_LPM 0x69u                     /* the lines with a low-pass */
#define HL_KD(d) (32767 - (d) * 180)     /* its coefficient (Q15) for DAMP d: none at 0 .. ~1 kHz at 127 */
#define HL_OUT 4                         /* the outputs' gain: the level of ROOM's tail */
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};   /* (+1 each: the mirror) */
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};               /* Q14: 0.7, 0.625 */
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / 2u &&
               131 + 307 <= sizeof rev_u.ap / 2u, "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
#define PD_N 1024u                       /* HALL / PLATE pre-delay: up to 890 samples at half the rate (40 ms) in a power of two */
typedef struct {                         /* HALL's state (in the pool: no .bss) */
    uint16_t i[HL_NL], d[HL_NAP];        /* the lines' write indices, the diffusers' */
    int32_t lp[HL_NL], le[HL_NL];        /* the low-passes and their steps' remainders */
    int32_t x, m, s, hp, he;             /* the send's last sample, its low cut and that step's remainder; the
                                          * last mid and side out (half rate) */
    int16_t g[HL_NL], sz;                /* the lines' gains / sqrt(7) (Q14), for SIZE sz - 1 (0: none yet) */
    uint32_t ph;                         /* the taps' drift */
    uint8_t side;                        /* sd holds this block's stereo difference (HALL running) */
    int32_t sd[CTL];                     /* the block's left minus right (mix_block: rev_side_mix) */
    int32_t bx[HL_NC], l[HL_NC], r[HL_NC];   /* the block at half the rate: the diffused send, left, right */
    int16_t y[HL_NL][HL_NC];             /* the lines' ends, then what goes back into them */
    int32_t pd[PD_N];                    /* HALL / PLATE's pre-delay ring buffer, at half the rate */
    uint32_t pw;                         /* .. its write count, */
    int32_t pdq;                         /* .. and the delay it reads now (samples; moves a sample a block towards SIZE's) */
} hall_t;
static hall_t hl __attribute__((section(".pool")));
static hall_t hl_b __attribute__((section(".pool")));   /* bus B's (SPLIT); its side is never mixed (folded: the mid only) */
#define rev_side (hl.sd)


/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*).
 * DIST 1 .. 12 blends the dry signal and this wet one, out = dry + (wet - dry) * DIST / 12 (the wet alone cut the
 * bass and the level at the first detent: a jump from the bypass); from 13 up it is the wet alone. DIST 0 is
 * the bypass (the block untouched). Switching on from 0 starts the filters from this signal (the high-pass at the first sample,
 * the low-passes at the clip's rest, 0), not from what the last use left: no click */
#define DIST_OFF (-0x7FFFFFFF)                           /* dist_hp while DIST is 0 */
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0, xl;
    if (!d) {
        t->dist_hp = DIST_OFF;                           /* (states are restarted when it comes on) */
        return;
    }
    if (t->dist_hp == DIST_OFF && n) {
        t->dist_hp = b[0];
        t->dist_lp1 = t->dist_lp2 = 0;
    }
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = 32000 - d * 95;                                  /* tone: transparent at low drive .. ~3 kHz, Q15 */
    if (!t->engine && t->p[P_E0] >= ACID_WAVE) {         /* a 303 into a pedal (the acid scream: the resonant peak driven into the clipper): ~33x at the top, the tone kept open (~7 kHz) */
        g = 4096 + d * d * 8;
        k = 32000 - d * 40;
    }
    mk = 30000 - d * 120;                                /* make-up */
    b0 = softclip(bias);
    xl = g > 36354 ? 16000 : g > 9216 ? 57500 : 230000;                      /* the largest input whose product with the drive stays in 32 bits (the clip is flat well before; 57500 x 36354 and 230000 x 9216 are both under 2^31) */
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], dry = x, y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - t->dist_hp, -xl, xl);                 /* (x * g fits 32 bits; the clip is flat out there) */
        y = softclip(((x * g) >> 12) + bias) - b0;          /* (no pre-shift, the signal's two low bits are kept; the input is limited by the drive instead: xl) */
        t->dist_lp1 += mulq15(y - t->dist_lp1, k);         /* two poles: tames the fizz */
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k);
        y = mulq15(t->dist_lp2, mk);
        b[i] = d < 12 ? dry + (y - dry) * d / 12 : y;       /* (DIST 12 up: the wet alone) */
    }
}

/* master: peak limiter in front of the soft knee. Fast attack (~0.1 ms),
 * ~150 ms release, threshold well inside the knee's linear part, so chords
 * get quieter instead of crushed. */
#define LIM_T 18000
/* the master's soft knee: linear (exact) up to the limiter's threshold LIM_T (-5.2 dBFS), above it (only the limiter's attack overshoot gets there) a tanh into the
 * ceiling MK_TOP with the slope 1 at the knee; a tanh over the whole range would bend a loud chord at 1 .. 3 % THD even below the limiter's threshold. The ceiling is 21900 (-3.5 dBFS), so that audio.c's DAC stage, +2 dB, puts the loudest sample at -1.5 dBFS of the DAC.
 * MK_R = (MK_TOP - LIM_T) x 32768 / TANH_Q15[256] (31588: the table's end, tanh 2): the tanh's range, so the knee's output never passes MK_TOP; MK_S / 1024 = 32768 / MK_R: the tanh's scale (the
 * slope 1 at the knee). The input is held to 2^16 past the knee (the table is flat there) so the product fits 32 bits (65535 x 8293 < 2^31) */
#define MK_K LIM_T
#define MK_TOP 21900
#define MK_R 4046
#define MK_S 8293
static __attribute__((noinline)) int32_t master_knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a > MK_K) {
        a -= MK_K;
        if (a > 65535)
            a = 65535;
        a = MK_K + ((softclip((a * MK_S) >> 10) * MK_R) >> 15);
    }
    return x < 0 ? -a : a;
}
/* the knee's linear part (|x| <= MK_K: master_knee gives x itself) without the call, two a sample */
#define KNEE(x) ((uint32_t)((x) + MK_K) <= 2u * MK_K ? (x) : master_knee(x))
/* the limiter's gain g (Q15, < 32768) on x, which may be far above Q15, in two halves: every bit of x is kept (a 4-bit pre-shift would round to 16 LSB while it limits) */
static inline int32_t lim_mul(int32_t x, int32_t g) { return (x >> 15) * g + (((x & 32767) * g) >> 15); }
static int32_t lim_env = LIM_T;
/* The mix is always made at the reference level MASTER_USB_REF (the default knob position, song.master_q12 = 2048, gain 0.5), whatever the MASTER
 * knob says: the limiter and the soft clip see the same signal, and USB audio takes it (audio.c uac_tap) at that fixed level. MASTER is a volume on what
 * the DAC gets, after the USB tap: audio.c master_dac (a per-sample glide, 24-bit result). */
/* BIT DEPTH: the level stages do not cut the signal's two low bits before the multiplication. The cut is on the gain, whose low bits only
 * make a gain error of at most 0.05 %: (x * LV4(g)) >> 10 is the gain with every bit of the signal kept; the product is no larger than ((x >> 2) * g) >> 10, so nothing overflows */
#define LV4(g) (((g) + 2) >> 2)
#define LV4_TOP 0x1FFFFF                                /* the largest (x * LV4(g)) >> 10 of a 32-bit product. The voices alone reach a little over half of what it takes (the loudest random play: 493000 of 884000 at the top level); a part's EQ can lift them above: eq_hold */
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
#define MASTER_USB_REF 2048             /* the level master_out gets (Q12), the default master_q12 */
/* The level mix_block makes the mix at (Q12). The device: always MASTER_USB_REF. HOST TESTS ONLY (-DHOST_MIX_FOLLOWS_MASTER=1, host_tests.sh): the level is song.master_q12 unless
 * a test clears host_mix_follows_master, as every host test renders (hostsim.c sets master_q12 = 4096, the renders and their pinned fingerprints are at that level;
 * a few tests set another value on purpose). tests/audio_test.c, audio_ring_test.c, travel_sound_test.c and master_hunt.c clear it: they run the device's own path (audio_block). The device build
 * never defines the macro: no variable, no branch, the constant. */
#ifdef HOST_MIX_FOLLOWS_MASTER
int host_mix_follows_master = 1;
#define MIX_MG() (host_mix_follows_master ? (int32_t)song.master_q12 : (int32_t)MASTER_USB_REF)
#else
#define MIX_MG() ((int32_t)MASTER_USB_REF)
#endif
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 2048 (Q12). The TOP of the knob is unity (0 dB, 2048 = MASTER_USB_REF); there is no gain above it (no boost, so no push into the limiter and no clip after it). The law is k^2 >> 8 halved and lifted by 1/64 so the top reaches 2048 a hair below the pot's physical end (pot 1016 of 1023: a pot that does not quite reach 1023 still gets 0 dB),
 * and held there. The quiet end keeps the square law's fine steps (master_g16 below has 4 more bits) and the 11.6 ms glide of audio.c master_dac */
#define MASTER_TOP 2048u
static inline uint32_t master_of_pot(uint32_t k10)
{
    uint32_t g = (k10 * k10) >> 8;
    g = (g + (g >> 6)) >> 1;
    return g > MASTER_TOP ? MASTER_TOP : g;
}
/* the same law at 4 more bits, from the smoothed knob (main loop: master.c, the pot x16): the level in Q16 (0 .. 32,768). song.master_q12 is its upper 12 bits (the
 * whole-step value everything else reads); master_g16 is the whole value, which only audio.c master_dac uses: at the quiet end of the knob one whole Q12 step is 33 % (3 -> 4), a
 * step of 10 dB in the volume that no glide can make fine; with the fraction the volume moves in 1/16 steps of that. The main loop writes master_g16 first and song.master_q12
 * after it, one 32-bit store each; the ISR uses master_g16 only while its upper 12 bits equal song.master_q12 (otherwise the whole-step value alone: a torn pair, or a test
 * or another writer that set song.master_q12 only, is read as the whole step, never as a mix of the two) */
static inline uint32_t master_of_knob16(uint32_t k16)
{
    uint32_t g = (k16 * k16) >> 12;
    g = (g + (g >> 6)) >> 1;                            /* (the top of the knob is unity, see master_of_pot) */
    return g > MASTER_TOP * 16u ? MASTER_TOP * 16u : g;
}
static volatile uint32_t master_g16;
static int32_t dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

/* the limiter's envelope follower for a peak a (attack a quarter of the way, release 1 / 4096 of the way to LIM_T, at least 1): the gain (Q15, < 32768) the envelope asks, or 0
 * for none (master_out and the SPLIT limiter) */
static inline int32_t lim_gain(int32_t a, int32_t *env)
{
    if (a > *env)
        *env += (a - *env) >> 2;
    else if (*env > LIM_T)
        *env -= ((*env - LIM_T) >> 12) + 1;
    return *env > LIM_T ? (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)*env) : 0;
}

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, g;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    g = lim_gain(al > ar ? al : ar, &lim_env);
    if (g) {
        *l = lim_mul(*l, g);
        *r = lim_mul(*r, g);
    }
    *l = KNEE(*l);
    *r = KNEE(*r);
}

/* SPLIT (DUELL step 5): master_out with each channel its own limiter (a linked one would duck part 2 on part 1's peaks: part 1's
 * envelope on the right). The DC blocker and the soft clip are per channel already */
static int32_t lim_env_r = LIM_T;
static inline int32_t lim_one(int32_t x, int32_t *env)
{
    int32_t g = lim_gain(x < 0 ? -x : x, env);
    return g ? lim_mul(x, g) : x;
}
static inline void master_out_split(int32_t *l, int32_t *r)
{
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    *l = master_knee(lim_one(*l, &lim_env));
    *r = master_knee(lim_one(*r, &lim_env_r));
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static const uint8_t DIV48[7] = {32, 64, 4, 144, 72, 36, 18};   /* 4T 2T 32T 2D 4D 8D 16D in 1/48 quarter notes (div >= 10) */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    uint32_t bpm = song.g[G_BPM] >= 40 ? (uint32_t)song.g[G_BPM] : 120u;   /* (Felucca #282: a transient uninitialized tempo must not divide by zero) */
    return clock_src() && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / bpm;
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter * DIV48[(div - 10u) % 7u] / 48u;
}

/* what the per-part INSERT (FLANGER, PHASER below) shares: the PHASER's stage count and its coefficient table, the sweep's
 * triangle and the wet mix */
#define PH_ST 4u                                     /* PHASER: all-pass stages (two notches, the classic pedal's) */
/* the stages' coefficient a (Q14) for a break of 150 Hz * 2^(5 i / 32): a = (g - 1) / (g + 1), g = tan(pi f / fs) */
static const int16_t PH_A[33] = {
    -16038, -15998, -15955, -15906, -15853, -15793, -15727, -15653, -15572, -15481, -15381, -15270, -15147, -15012,
    -14862, -14696, -14514, -14313, -14092, -13849, -13582, -13290, -12970, -12621, -12240, -11825, -11375, -10886,
    -10356, -9784, -9166, -8500, -7783,
};
/* a triangle of the sweep's place q, 0 .. 65534 (Q16) */
static inline uint32_t pf_tri(uint32_t q)
{
    uint32_t t = q >> 16;
    return t < 32768u ? t << 1 : (65535u - t) << 1;
}
/* x towards y by w (Q15, 32768 = y) */
static inline int32_t pf_mix(int32_t x, int32_t y, int32_t w)
{
    return w == 32768 ? y : x + mulq16(y - x, (uint32_t)w << 1);
}
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* the TIME in samples; one that does not fit the line halves until it does (a note value of the tempo stays one, as delay_split) */
static uint32_t delay_samples(void)
{
    uint32_t s = div_samples((uint32_t)song.g[G_DTIME]);
    while (s >= DLY_LEN)
        s >>= 1;
    return s < 16u ? 16u : s;
}

/* HALL's helpers: m / 2^sh rounded towards zero (a product that feeds back must not floor: a loop of floors
 * holds an offset and a little noise for ever) */
static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
/* a * b (Q15) rounded to the nearest as mulq15r, but never a itself: where the rounding would give a back (|a| under 0.5 / (1 - b)) it takes one LSB off. The comb low-passes of ROOM and RESO
 * (a one-pole, o + mulq15d(lp - o, k)) then fall to exact zero (DAMP 124 up would hold 38 .. 64 LSB for ever); anywhere else it is mulq15r bit for bit, so the tunings do not move */
static inline int32_t mulq15d(int32_t a, int32_t b)
{
    int32_t r = mulq15r(a, b);
    return r == a && a ? r - (a > 0 ? 1 : -1) : r;
}
/* a * b (Q15) rounded towards zero (as HALL's sh_tz), for the delay loop's gain: rounded to the nearest, a loop gain of 0.84 holds 3 LSB for ever, towards zero it falls to exact zero.
 * mulq15u: the low-pass step towards a higher value, d x col floors to 0 for a small d; it moves at least one LSB */
static inline int32_t mulq15t(int32_t a, int32_t b) { return sh_tz(a * b, 15); }
static inline int32_t mulq15u(int32_t d, int32_t b)
{
    int32_t r = mulq15(d, b);
    return r == 0 && d > 0 ? 1 : r;
}
/* The delay loop's write: the feedback fbk (the low-passed repeat times FDBK) through a low cut of about 219 Hz (a one-pole high-pass, 4/128 of the gap a sample
 * to its low-pass h[0] (Q6), the product's remainder h[1] carried: the repeats thin out instead of piling up bass, and the tail still ends in exact silence), added to the input in,
 * then a soft knee at 16384 (the line is 16 bit; with FDBK above unity the loop settles where the knee's loss is the surplus gain, about -3 dBFS). Below the knee and below 219 Hz
 * the loop is linear. Returns the sample for the line */
static __attribute__((noinline)) int32_t dly_wr(int32_t *h, int32_t in, int32_t fbk)
{
    int32_t e = 4 * (fbk * 64 - h[0]) + h[1], d = e >> 7;
    h[1] = e - d * 128;
    h[0] += d;
    return soft_knee(clamp(in + fbk - ((h[0] + 32) >> 6), -65536, 65535), 16384);
}
/* the event modes' loop low-pass step, towards zero as before, but at least one LSB towards the tap */
static inline int32_t sh_tzl(int32_t d, int32_t col)
{
    int32_t r = sh_tz(d * col, 15);
    return r ? r : (d > 0) - (d < 0);
}
/* 2^-x, x Q16 (0 .. 16): Q15 (32768 at x = 0). 2^-x = 2^u / 2^(i + 1), u = 1 - frac(x); 2^u by a cubic (1e-4) */
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
/* the lines' gains (hall_gains): fx_bus.c */

/* an allpass diffuser over x[0 .. n) from q (its next samples, no wrap): its state rounded towards zero */
static inline void hall_ap(int16_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + sh_tz(y * g, 14);
        q[i] = (int16_t)clamp(v, -32768, 32767);
        x[i] = y - ((v * g + 8192) >> 14);
    }
}
/* a line's end over y[0 .. n) from b (no wrap; b[n] is still the line's: its mirror at the end): between b[i]
 * and b[i + 1], f / 256 of the way (rounded to the nearest: it stays between the two), times its gain g (Q14), rounded to the nearest.
 * A quiet line (two samples' sum under 32) is rounded to the nearest too, not towards zero: towards zero, at a line of a few LSB, is a
 * loss of up to 1 / 6 a pass (0.374 x 15 = 5.6 -> 5), and the tail would fall from its natural ~15..22 dB/s to ~200 dB/s once it was ~50 dB down
 * (tests/hall_tail_test.c). Rounded to the nearest everywhere, the tail
 * decays at its own rate to ~-75 dBFS and still ends in exact silence: the products of a line of 1 LSB round to 0 (0.374 < 0.5), the
 * diffusers' states and the low-passes' remainders go towards zero, and no limit cycle was found (tests/hall_tail_test.c, 288 renders: SIZE 0..150, DAMP 0..127,
 * noise / 100 Hz / 5 kHz / an impulse at 0 .. -60 dBFS: all silent within 12 s) */
static inline void hall_end(const int16_t *b, int32_t f, int16_t *y, uint32_t n, int32_t g)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        y[i] = (int16_t)(((b[i] + (((b[i + 1u] - b[i]) * f + 128) >> 8)) * g + 8192) >> 14);
}
/* a line's end over y[0 .. n) from b (no wrap), through the low-pass (kd, Q15; the state *lp and its step's
 * remainder *le), times its gain g (rounded as hall_end's) */
static inline void hall_end_lp(const int16_t *b, int16_t *y, uint32_t n, int32_t g, int32_t *lp, int32_t *le, int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le, e;
    for (i = 0; i < n; i++) {
        e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15;
        y[i] = (int16_t)((l * g + 8192) >> 14);
    }
    *lp = l;
    *le = r;
}
/* the block's HL_NC samples of a circular buffer of len from index d in at most two runs, no wrap inside them:
 * body with s (the run's start in the block) and k (its length); d moves on */
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))   /* the drift: 0.37 Hz (even lines), 0.74 Hz (odd) */

/* PLATE (G_RTYPE 5): a plate reverb, again in ROOM's two buffers (no RAM of its own but 48 bytes of state a bus), stereo like HALL
 * (the mid on the wet bus, the difference in hl.sd). Based on the reverb of the CHOMPI firmware (MIT; CHOMPI Club,
 * <https://github.com/CHOMPI-Club/CHOMPI>, firmware/chompi-tape/code/src/reverb.h and fx_engine.h), which is Emilie Gillet's plate reverb of
 * Mutable Instruments Rings / Clouds (MIT, Copyright 2014 Emilie Gillet; the Griesinger plate of Dattorro's paper): see LICENSING.md,
 * LICENSES/MIT-CHOMPI.txt and NOTICE.md. Rewritten here as integer code for DUELL (Q15 coefficients, 16-bit lines, no float).
 *   the send (mono) -> 4 allpass diffusers in series -> a figure-eight tank of two halves that feed each other: half 1 reads line 9 at a
 *   drifting point (+-14 samples, a sine of 0.3 Hz), times the loop gain, a one-pole low-pass (DAMP), two allpasses, and writes line 6; half 2
 *   reads line 6 at a point drifting at 0.5 Hz, the same, and writes line 9. The output: the signal each half has after its two allpasses, times 2:
 *   left from half 1, right from half 2 (two different points of the tank: decorrelated, wide).
 * It runs at half the rate (22.05 kHz: the send 1 2 1 low-passed every other sample, the outputs between samples, as HALL) with CHOMPI's line
 * lengths x 0.273 (x 0.546 x the half rate): the ten lines (5,911 samples with their mirror sample) fill the 4,937 + 997 samples of ROOM's two buffers
 * (rev_comb: lines 0 4 5 6 8 9, 4,929; rev_u.ap: lines 1 2 3 7, 982). The tank's two halves are 138 and 114 ms long.
 *   SIZE   the loop gain g = 2^(-2.08 * 2^(-SIZE / 37.6)) (0.24 at 0, 0.76 at 90, 0.87 at 127, 0.90 at most: SPACE's 150), the tail's length:
 *          RT60 about 0.5 s at 0, 3 s at 90, 6 s at 127 (as the host comparison fitted it to HALL's)
 *   DAMP   the loops' low-pass: 0.81 (Q15 26668, ~2.8 kHz a pass) at 60, the comparison's setting; open (1.0) at 0, 0.30 (~1 kHz) at 127
 *   The diffusion (0.41) is fixed. Rounding: the loop gain's product towards zero and the low-passes keep their steps' remainders (the tail
 *   ends in exact silence, no offset); the allpasses (coefficient under 0.5) round to the nearest. Every line value is clamped to 16 bits. */
#define PL_N 10u
#define PL_LEN_SUM (42 + 59 + 88 + 145 + 597 + 735 + 1230 + 690 + 601 + 1724)
static const uint16_t PL_LEN[PL_N] = {41, 58, 87, 144, 596, 734, 1229, 689, 600, 1723};   /* the lines (+1 sample each: the mirror) */
static const uint16_t PL_OFF[PL_N] = {0, 0, 59, 147, 42, 639, 1374, 292, 2604, 3205};     /* where each starts in its buffer */
#define PL_ONB 0x8Eu                     /* the lines in rev_u.ap (the others in rev_comb) */
#define PL_KAP 13562                     /* the diffusion, Q15 (0.414: CHOMPI's knob 0.7) */
#define PL_IN 1548                       /* the send's gain into the lines, Q12 (ROOM's send level x CHOMPI's input gain 0.6 x 8: the lines use their bits) */
#define PL_INC1 97397u                   /* the read points' sines a tick (22.05 kHz): 0.5 Hz, */
#define PL_INC2 58438u                   /* .. 0.3 Hz (2^32 a turn) */
#define PL_DEP1 2795                     /* their depth, Q8 samples (10.9 and 13.7), */
#define PL_DEP2 3494
#define PL_BASE1 ((1229 * 256) - PL_DEP1 - 256)   /* .. the reads' centre, Q8 (the longest read reaches the line's last sample) */
#define PL_BASE2 ((1723 * 256) - PL_DEP2 - 256)
_Static_assert(PL_LEN_SUM == 5911 && 42 + 597 + 735 + 1230 + 601 + 1724 <= sizeof rev_comb / 2u && 59 + 88 + 145 + 690 <= sizeof rev_u.ap / 2u,
               "PLATE in ROOM's buffers");
_Static_assert(CTL % 2u == 0u, "PLATE: half the rate");
#define PL_MQ(a, k) ((((a) * (k)) + 16384) >> 15)       /* (Q15 product, to the nearest: |a| < 2^16, k < 2^15) */
static inline __attribute__((always_inline)) int32_t pl_c16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static inline __attribute__((always_inline)) int32_t pl_rd(const int16_t *b, uint32_t w, uint32_t d, uint32_t len)
{
    return b[w >= d ? w - d : w + len + 1u - d];
}
static inline __attribute__((always_inline)) int32_t pl_ap(int16_t *b, uint32_t w, uint32_t len, int32_t acc, int32_t kr, int32_t kw)
{
    int32_t t = pl_rd(b, w, len - 1u, len);
    acc = pl_c16(acc + PL_MQ(t, kr));
    b[w] = (int16_t)acc;
    return PL_MQ(acc, kw) + t;
}
static inline __attribute__((always_inline)) int32_t pl_tap(const int16_t *b, uint32_t w, uint32_t q8, uint32_t len)
{
    uint32_t d = q8 >> 8;
    int32_t a = pl_rd(b, w, d, len), c = pl_rd(b, w, d + 1u, len);
    return a + sh_tz((c - a) * (int32_t)(q8 & 255u), 8);
}
/* the loop gain for SIZE s (Q15) */
static __attribute__((noinline)) int32_t plate_gain(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)clamp(s, 0, 160) * 1743u), g = exp2_neg((q * 8519u) >> 11);
    return (int32_t)(g > 29491u ? 29491u : g);
}
/* the low-pass coefficient for DAMP d (Q15) */
static int32_t plate_damp(int32_t d)
{
    d = clamp(d, 0, 127);
    return d <= 60 ? 32767 - d * 6099 / 60 : 26668 - (d - 60) * 16838 / 67;
}

/* the delay line b (index mask m) read at the position p (Q16: the sample index in the high half), linear between the two
 * neighbours; p = (k << 16) is b[k]. The delay's modulation reads with it (fx_bus.c dly_mod) */
static inline int32_t dly_tap(const int16_t *b, uint32_t m, uint32_t p)
{
    uint32_t i = p >> 16;
    int32_t c0 = b[i & m], c1 = b[(i + 1u) & m];
    return c0 + (((c1 - c0) * (int32_t)((p >> 8) & 255u)) >> 8);
}
/* Plain TIME glide: move g (Q15 samples) 1/4096 of the remaining distance per sample, capped at half a sample,
 * then interpolate at w - g and (PING-PONG) w - 2g. This bends the repeats without jumping or reversing the read head.
 * At least one Q15 step reaches the exact target. Q15 keeps the full line below INT32_MAX, so the difference is signed-safe.
 * Both bus instances share this helper; steady times keep the original integer read. */
static __attribute__((noinline)) uint32_t dly_slide(const int16_t *b, uint32_t m, uint32_t w, uint32_t g, uint32_t t, uint32_t pp, int32_t *x)
{
    int32_t d = (int32_t)t - (int32_t)g, st = (d >> 12) + (d > 0);
    uint32_t k;
    g += (uint32_t)clamp(st, -16384, 16384);
    for (k = 0; k <= pp; k++)
        x[k] = dly_tap(b, m, (w << 16) - (g * (k + 1u) << 1));
    return g;
}
/* The delay's EVENT modes (core.h G_DMODE RAND / OCT+; fx_bus.c dly_ev): the state of bus A (STEREO and LAYER; SPLIT keeps the plain delay). Two
 * voices read the delay line (dly_buf: no buffer of its own) at a read head each; one plays the plain delay (NONE), the other starts an event on a random
 * share of the clock edges (RETRIG, REVERSE, UP an octave, DOWN an octave), the two crossfading. 76 bytes. "on" 0: not running (the next block starts it from
 * the plain delay: voices NONE, the generator on its seed, a crossfade from the plain delay's return); x: the event share of the output (Q15), the crossfade
 * between the plain delay and the events when the mode changes, ~11.6 ms, either way */
typedef struct {
    uint8_t act, fin, fout, ev, nev;     /* playing, fading in, fading out, the event it plays, the event it starts with */
    int16_t npan;                        /* the pan it starts with (Q15) */
    uint16_t cnt;                        /* the fade's place (0 .. DE_FADE) */
    int32_t gl, gr;                      /* the pan gains (Q15, 32768 = 1 at the centre) */
    uint32_t rh;                         /* the read head (Q16 samples) */
} dlyev_v_t;
typedef struct {
    uint32_t rng, dl16, ecnt;            /* the xorshift32, the delay time smoothed (Q16 samples), samples since the clock edge */
    int32_t lp, x;                       /* the events' feedback low-pass, the events' share (Q15) */
    int32_t h[2];                        /* .. their loop's low cut (dly_wr) */
    uint8_t on, sync, cur, nxt, ev0, ev1, md, pend;   /* md: the event mode running (1 RAND, 2 OCT+; kept while the crossfade runs down); pend: a voice is yet to start for the last edge */
    dlyev_v_t v[2];
} dlyev_t;
static dlyev_t dlyev;
static dlyev_t dlyev_b __attribute__((section(".pool")));                  /* DUEL's bus B (part 2) has its own copy: the event modes run per part, mono (fx_bus.c; 76 bytes) */
/* OVERLOAD GUARD (SPEC 6.3; automatic, always on, nothing stored). When the audio is near its limit, by the voice shedding's own
 * measure (audio.c ease_step: its level 3, LIGHT FX, reached by the fourth half in a row over 85 % of its time, or at once by a missed
 * half), the delay's RANDOM / OCT UP runs as the plain delay it
 * cross-fades from (fx_buses, split_buses: the events' ~11.6 ms crossfade; a modulation that ran before the events glides to depth 0 there, dly_dep0). Back when the ease ladder falls below LIGHT FX again (audio.c ease_step),
 * the same way. Nothing changes while it is not engaged: the stored values are never touched, ovl_lite only steers the delay's switches below
 * (tests/ovl_test.c renders bit for bit with it compiled out, -DOVL_NOGUARD). Shown on ABOUT (LIGHT FX); flash code only */
static uint8_t ovl_lite;                 /* 1: the guard is engaged */
#define ovl_count ease_n[2]              /* (the guard is the ease ladder's level 3, audio.c ease_set; it counts the entries into that level) */
#ifdef OVL_NOGUARD
#define OVL_LITE 0u                      /* (the test's reference build: the guard compiled out) */
#else
#define OVL_LITE ovl_lite
#endif
#define OVL_CALM_Q8 179u                 /* 70 % in the meter's Q8 (256 = the whole half): the bar's amber */
#define OVL_CALM_HALVES ((3u * FS + HALF_FRAMES / 2u) / HALF_FRAMES)   /* ~3 s of halves (1034) */
static void dlyev_clear(void) { memset(&dlyev, 0, sizeof dlyev); memset(&dlyev_b, 0, sizeof dlyev_b); fx.dly_g = fx_b.dly_g = 0; }   /* the lines are cleared (SENDS OFF, STOP ALL, a mode change of the mix): from rest, both buses */
static void dlyev_start(void) { dlyev.sync = 1; dlyev_b.sync = 1; }  /* PLAY: the clock edges count from the top (seq.c seq_start, as the DUCK's PUMP) */
static struct { int32_t r[CTL], l[CTL]; } mixlr HOTG_BSS;   /* the pair in one pinned object (core.h HOTG_BSS): the hot PERFORM / delay code reaches the left as the right + 128 */
#define mix_r (mixlr.r)
#define mix_l (mixlr.l)   /* (the dry mix: defined here for the delay's modulation, which adds its side to it) */

#if SIL_SKIP
/* the plain delay loop's rest (fx_bus.c fx_buses_m, both buses; range Z; see also fx_bus.c cho_zrun, the chorus's own rest, which this one waits for: cho_zs).
 * The run of zeros dz grows by the block while the loop's low-pass and low cut are at 0, the block's input is 0 and the samples written into the line since the last
 * call (the window behind the write head, whoever wrote them: every writer writes at the head) read back 0; anything else (a state, an input, a sample not 0, a window
 * that is not one block long: another path ran, or none) sets it to 0. Cheap while it sounds: the states first (a ringing loop: two loads), then each scan stops at its
 * first sample not 0. Past the line's length the whole line is 0: every read and every write of the loop is then 0 (h[1], the low cut's remainder, is not moved by an
 * input of 0 while h[0] is 0), and 1 is returned. Called every block the plain loop runs; line: bus A dly_buf (STEREO / LAYER all of it, SPLIT its first half), bus B
 * the second half */
static __attribute__((noinline)) uint32_t sil_dly(fxs_t *f, const int16_t *line, const int32_t *in, uint32_t n, uint32_t dmask)
{
    uint32_t i, w = f->dly_w, j = f->dz_w;
    f->dz_w = w;
    if (w - j != n || (f->dly_lp | f->dly_h[0]))      /* (the window not one block: another path ran, none, or a block of another size; the loop rings) */
        goto busy;
    for (i = 0; i < n; i++)
        if (in[i] >> 1)                                 /* (what the loop writes in: 0 for an input of 0 or 1) */
            goto busy;
    for (; j != w; j++)
        if (line[j & dmask])
            goto busy;
    f->dz += n;
    return f->dz > dmask;                               /* (full: the whole line) */
busy:
    f->dz = 0;
    return 0;
}
#endif
/* The delay loop's colour filter coefficient (COLR): 2000 + COLR x 240. CLFO (G_DCLFO, page TAILS): a slow triangle on it, +-(8 x CLFO) COLR units around the set value at 0.25 Hz
 * (the period 4 s counted in the samples the delay stages have run, dly_lfo_s: both buses and every mode see the same phase; the bench's per-test reset puts it back to 0, bench_con.c), kept inside COLR 0..127. CLFO 0 (also every record from before CLFO): the plain colour, one load and a compare */
static int32_t dly_cv = 2000 + 70 * 240;     /* the colour this block runs at, set by mix_sends (the hot dly_mod reads it: a call into the flash grew the hot block past its reserve) */
static uint32_t dly_lfo_s;                   /* samples into the 4 s triangle (only counts while CLFO is on) */
static int32_t dly_col(uint32_t n)
{
    int32_t col = 2000 + song.g[G_DCOLOR] * 240, d = song.g[G_DCLFO];
    if (d > 0) {
        uint32_t t = dly_lfo_s * 1000u / 44100u;                     /* ms into the period */
        dly_lfo_s += n;
        if (dly_lfo_s >= 4u * 44100u)
            dly_lfo_s -= 4u * 44100u;
        int32_t tri = (int32_t)(t < 2000u ? t : 4000u - t) - 1000;   /* -1000 .. 1000 */
        col = clamp(col + ((tri * (d > 15 ? 15 : d) * 8 * 61) >> 8), 2000, 2000 + 127 * 240);   /* (240 / 1000 x 256 = 61: 8 COLR units a step at the triangle's ends) */
    }
    return col;
}
/* the buses (fx_bus.c): bus A on the globals they always had, bus B (SPLIT, part 2) on its own */
static uint8_t dm_split;                /* (below: the mix runs SPLIT; RESO reads the part its bus carries) */
/* each bus's delay return of this block (the repeats at MIX, the mid; neither the chorus nor the side): ECHO TO ROOM feeds the block before's to the reverb, KICK DUCK takes
 * it down with the reverb's (fx_room.c) */
static int32_t dly_ret[CTL], dly_ret_b[CTL];
static uint32_t kd_run;                 /* KICK DUCK's envelope is on its way (fx_room.c); 0: the buses and the mix as without it */
static void room_rev(const int32_t *rev_in, int32_t *wet, uint32_t n), room_rev_b(const int32_t *rev_in, int32_t *wet, uint32_t n);   /* the reverb at the end of the bus paths, with KICK DUCK round it */
static void room_kick(uint32_t ch, uint32_t note, uint32_t vel), room_side(const int32_t *sd, uint32_t n);
static uint32_t kick_share(uint32_t v);
#define BUS_FX fx
#define BUS_EV dlyev
#define BUS_SHIM shim
#define BUS_SPLITB 0u                   /* bus A: part 1 (all the parts when not SPLIT); B: part 2 */
#define BUS_HL hl
#define BUS_COMB rev_comb
#define BUS_U rev_u
#define BUS_CHO cho_buf
#define BUS_DLY dly_buf
#define BUS_RET dly_ret
#define BUS_FN(f) f
#if TCB_ON
/* (twocore_run.c tcb_*): bus A's reverb may run on core 1 beside the chorus and the delay. Its block scratch is its own (part 1's pscr[0].buf, which the one-core
 * path lends it, would be raced by core 0's next block if a late job still ran), and the reverb call at the end of the bus paths goes through tcb_rev: the job's block added
 * in, or the one-core rev_tail. Bit for bit: the scratch is written before every read, and every reverb model only adds into its output */
#define TCB_SECT __attribute__((section(".bss.tidek4")))   /* (these objects in a section of their own: the compiler leaves them out of its merged .bss block) */
static int32_t tcb_scr[CTL] TCB_SECT;
static void tcb_rev(const int32_t *rev_in, int32_t *wet, uint32_t n);
static void tcb_post(const int32_t *rev_in, uint32_t n);
static void tcb_c0(uint32_t t);
#define BUS_RSCR tcb_scr
#define BUS_REV room_rev                /* (tcb_rev, with KICK DUCK round it) */
#define TCB_SIDE_OK && !tcb.rsil              /* (the reverb silent this block: HALL's side is core 1's, twocore_run.c tcb_silent) */
#else
#define BUS_RSCR pscr[0].buf
#define BUS_REV room_rev
#define TCB_SIDE_OK                     /* (nothing: the plain source text) */
#endif
#include "fx_bus.c"
#undef BUS_RSCR
#undef BUS_REV
#undef BUS_FX
#undef BUS_EV
#undef BUS_SHIM
#undef BUS_SPLITB
#undef BUS_HL
#undef BUS_COMB
#undef BUS_U
#undef BUS_CHO
#undef BUS_DLY
#undef BUS_RET
#undef BUS_FN
#define BUS_FX fx_b
#define BUS_EV dlyev_b
#define BUS_SHIM shim_b
#define BUS_SPLITB 1u
#define BUS_HL hl_b
#define BUS_COMB rev_comb_b
#define BUS_U rev_u_b
#define BUS_CHO cho_buf_b
#define BUS_DLY (dly_buf + DLY_HALF)
#define BUS_RET dly_ret_b
#define BUS_FN(f) f##_b
#define BUS_RSCR pscr[0].buf
#define BUS_REV room_rev_b
#include "fx_bus.c"
#undef BUS_RSCR
#undef BUS_REV
#undef BUS_FX
#undef BUS_EV
#undef BUS_SHIM
#undef BUS_SPLITB
#undef BUS_HL
#undef BUS_COMB
#undef BUS_U
#undef BUS_CHO
#undef BUS_DLY
#undef BUS_RET
#undef BUS_FN

/* bus A over the whole delay line: STEREO and LAYER (and the tests' entry point), as the buses always ran */
static uint32_t delay_split(void);
static int32_t dly_sd[CTL];             /* PING-PONG: this block's left minus right of the delay's return, / 2 (fx_bus.c) */
static uint8_t dly_side;                /* dly_sd holds this block's (PING-PONG, RANDOM, OCT UP) */
static uint8_t dly_plain_pp;            /* 1: the plain delay that ran last was the PING-PONG (the events' crossfade starts from it, and goes back to the mode's own) */
/* before the plain delay runs; the caller puts the returned value back after it. An event mode's DEPTH is its CHANCE: under the overload guard the modulation goes to DEPTH 0, by its own
 * glide (at once, the read taps would jump by up to 203 samples). In song.g, for this bus only, as mod.c mod_bus does it */
static inline __attribute__((always_inline)) int16_t dly_dep0(uint32_t evm)
{
    int16_t d = song.g[G_DMDEP];
    if (evm)
        song.g[G_DMDEP] = 0;
    return d;
}
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    dly_cv = dly_col(n);                                /* (CLFO: once a block, the delay stages read it) */
    uint32_t dm = (uint32_t)song.g[G_DMODE];            /* (the delay's mode; DIGITAL, PING-PONG and a value past OCT UP: the paths below) */
    uint32_t evm = dm == DMD_RAND || dm == DMD_OCTUP;   /* (the mode is an event mode) */
    uint32_t ev = evm && !OVL_LITE;                     /* (the overload guard runs it as the plain delay it cross-fades from) */
    uint32_t pp = dm == DMD_PING;                       /* (DUELL, SPEC 5c.2: the repeats alternate left and right) */
#if TCB_ON
    tcb_post(rev_in, n);                                /* this block's reverb to core 1 when it fits (twocore_run.c); the chorus and the delay below run here meanwhile */
#endif
    cho_zrun(cho_in, n);                                /* (the chorus line's zero run, before any path writes it) */
    uint32_t sw = 0;
    if (!evm && pp != dly_plain_pp) {                   /* DIGITAL <-> PING-PONG: while the delay sounds the old one fades to the events' plain voice (no event starts in that time), then that to the new one */
        /* (it does: the loop's low-pass, or what one of the two reads, is not 0. They read at dly_g, which is not the TIME while that slides (0: the line is clear), and the modulation holds
         * the taps up to 203 samples off it) */
        uint32_t d = fx.dly_g >> 15, q = fx.dly_w - d, r = q - (uint32_t)(fx.dm_xr >> 16);
        q -= (uint32_t)(fx.dm_xl >> 16);
        sw = dlyev.x < 32768 && (fx.dly_lp | dly_buf[q & (DLY_LEN - 1u)] | dly_buf[r & (DLY_LEN - 1u)] | dly_buf[(r - d) & (DLY_LEN - 1u)]);
    }
    if (evm || sw)
        pp = dly_plain_pp;
    dly_plain_pp = (uint8_t)pp;                         /* (the plain delay the events cross-fade from: the last one that ran) */
    uint32_t dl = pp ? delay_split() : delay_samples();   /* (PING-PONG's loop is 2 x the time: a time that does not fit halves, as in SPLIT) */
    if (ev || sw || dlyev.x) {                          /* an event mode, or a crossfade between the plain delay and the events running */
        dly_side = 1;                                   /* (the events' side goes the PING-PONG's way: dly_sd, SPREAD) */
        fx_buses_ev(dl, delay_split(), cho_in, dly_in, rev_in, wet, n,
                    ev ? dm - DMD_RAND + 1u : sw, pp, dly_sd, DLY_LEN);   /* (dly_ev: 1 RANDOM, 2 OCT UP) */
        fx.cho_zs = 0;
        return;
    }
    dly_side = (uint8_t)pp;
    int16_t dep = dly_dep0(evm);
    if (song.g[G_DMDEP] > 0 || fx.dm_dev)               /* (the delay's modulation: fx_bus.c dly_mod) */
        fx_buses_mod(DLY_LEN - 1u, dl, cho_in, dly_in, rev_in, wet, n, pp, dly_sd);
    else
        fx_buses_m(DLY_LEN - 1u, dl, cho_in, dly_in, rev_in, wet, n, pp, dly_sd);
    song.g[G_DMDEP] = dep;
    fx.cho_zs = 0;                                      /* (fx_bus.c cho_zrun: the flag is for this block only) */
}

/* after the buses: HALL's stereo difference to the left and from the right of the dry mix (the wet bus adds the
 * same to both) */
static __attribute__((noinline)) void rev_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        l[i] += rev_side[i];
        r[i] -= rev_side[i];
    }
}

/* PING-PONG: the delay's stereo difference to the left and from the right of the dry mix (as HALL's, above) */
static __attribute__((noinline)) void dly_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    int32_t k = clamp(song.g[G_PINGSPREAD], 0, 100) * 32768 / 100;   /* SPREAD (Q15): 100 % the whole side, 0 % none (centred) */
    for (i = 0; i < n; i++) {
        int32_t sd = k >= 32768 ? dly_sd[i] : (((dly_sd[i] >> 4) * (k >> 3)) >> 8);
        l[i] += sd;
        r[i] -= sd;
    }
}

/* INSERT (1.5, Discussions #78 and #177): one effect per track, after DIST and before the EQ, with a dry / wet
 * MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C (P_IA .. P_IC, what they mean: params.c
 * ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale; a different, fractional depth at every detent, 16 only at the
 *                        last two, ins_bits.h), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing), LPF (two one-pole low-passes at F_CUTOFF after them, #177);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): four all-pass stages (PH_A above), mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (the FX
 *                        layer's squared triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH
 *                        127), feedback 0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 *   TAPE                WOW (A: the depth of a slow random wandering of the delay, 0.5 .. 2 Hz, 0 still .. +-33 samples), SAT (B: a soft
 *                        saturation, 1x .. 5x, the level kept by 1 / gain^0.75), TONE (C: one one-pole high-cut at F_CUTOFF). Fixed: a flutter of 6 .. 9 Hz
 *                        (+-1.5 samples, ~3 cents) and a faint hiss (~ -61 dBFS), both before the high-cut. The line of FLANG / CHOR;
 *   VINYL               DUST (A: crackle clicks a second, 0 = none, 1 .. 248, each of a random sign / size / 0.1 .. 0.7 ms decay),
 *                        NOISE (B: the quiet high-passed noise bed, 0 = none .. ~ -41 dBFS), WARP (C: the record's warp, a sine at 33 1/3 rpm,
 *                        0.556 Hz, 0 still .. +-35 samples). Fixed: the band narrowed (1-pole high-pass ~110 Hz, 1-pole low-pass 6 kHz) on the
 *                        signal only; clicks and noise are added after it. Both: a xorshift per track (seeded per part), nothing from the
 *                        shared rng; the hiss / dust / clicks exist while the part sounds (the INSERT does not run on a silent part).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter). With SPREAD (mix_spread) the insert
 * takes the mono sum b, as DIST does; the side passes it by.
 * Order: DIST -> INSERT -> EQ: the insert colours the sound as DIST does (DUELL: the SLICER that came after is
 * removed). State in the pool, per track (ins[], 580 B each); noinline, its own loops: the audio
 * ISR's inlined path gains one test per part (track_t ins_run) */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_TAPE, IT_VINYL, IT_N };
#define IL_LEN 256u                     /* FLANG / CHOR: the line, samples (a power of 2: masked) */
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one; FLANG / CHOR: samples of the line's input fade so far (128: done) */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint32_t ph;                        /* the sweep's phase */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    union {                             /* (one type runs at a time: the same words, 36 bytes) */
        struct { int32_t px[PH_ST], py[PH_ST], fb; } ph;   /* PHASR: each stage's last input and output, the fed back */
        struct { int32_t rng, tgt, nxt, wa, wb, dep, env, ep; } lo;   /* TAPE, VINYL: the xorshift, the wow's target and samples to the next, its
                                                         * two smoothers (Q23), the smoothed depth (Q8), a click's level and its high-pass */
    } u;
    int16_t line[IL_LEN];               /* FLANG / CHOR, at a quarter (headroom) */
} ins_t;
static ins_t ins[NLIVE] __attribute__((section(".pool")));

/* part p sounded in the block before, through its effects: mx_ok, by the plain mix (whose last values mx_lv, mx_sd then hold), sp_ok, by SPREAD's (sp_prv). Not in the block
 * where PART FX comes back (pfx_x all dry: pfx_mix fades the effects in from there) */
static uint8_t mx_ok[NLIVE] MXR_BSS, sp_ok[NLIVE] MXR_BSS;
static int32_t pfx_x[NLIVE];
#define PART_WAS(p) ((mx_ok[p] | sp_ok[p]) && pfx_x[p] != 32768)

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : Q15_FROM_127(m); }   /* MIX -> Q15 */
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)] >> 2;   /* (Q12) */
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE): the curve the INSERT
 * graph draws too */
static inline int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
        return softclip(v);
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;   /* a triangle of period 65536: +-16384 */
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);                            /* x 1.5 (no divide) */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000 : v) : softclip(v) >> 1;
    case IT_CRUSH: {                                    /* sh: the step, Q8 (ins_bits_step; 256 = 1: clean); to the nearest step */
        int32_t h, q;
        if (sh <= 256u)
            return v;
        h = v * 256 + (int32_t)(sh >> 1);               /* (|v| < 2^19: 32 bits; floor division, as the shift was) */
        q = h >= 0 ? h / (int32_t)sh : -((-h + (int32_t)sh - 1) / (int32_t)sh);
        h = q * (int32_t)sh;                            /* (a step off a whole number: odd rounding, -x gives minus what x gives) */
        return h >= 0 ? (h + 128) >> 8 : -((-h + 128) >> 8);
    }
    default:
        return v;
    }
}
/* CRUSH's BITS knob: INSERT A 0..127 -> the quantiser step, Q8, 2^(16 - bits) * 256 (ins_bits.h, tools/gen_ins_bits.py:
 * every detent a different, fractional depth; 1 bit at 0 .. 16 bits, clean, at 126 and 127). Whole bits sit on INS_BITS_KNOT */
static inline uint32_t ins_bits_step(int32_t a) { return INS_BITS_STEP[clamp(a, 0, 127)]; }

/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF */
static __attribute__((noinline)) void ins_drive(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, ty = s->type, crush = ty == IT_CRUSH, sh = ins_bits_step(t->p[P_IA]);
    uint32_t hold = INS_HOLD[clamp(t->p[P_IB], 0, 127) >> 3];
    int32_t a = t->p[P_IA], g1 = 4096 + a * a * 3;      /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t k = ins_lpk(crush ? t->p[P_IC] : t->p[P_IB]), l1 = crush ? 4096 : LEVEL_Q12[t->p[P_IC] & 127];
    int32_t g0 = s->u.lo.wa ? s->u.lo.wa : g1, l0 = s->u.lo.wa ? s->u.lo.wb : l1;   /* hunt3: DRIVE and LEVEL go from the block before's value to this block's in a line (a morph or a route that moved */
    int32_t gq = g0 * 2048, lq = l0 * 2048, dg = (g1 - g0) * 64, dl = (l1 - l0) * 64;   /* A or C by a step would click: #23 KICK BASS, #7 FM BASS 2); Q11, CTL = 32 samples */
    s->u.lo.wa = g1;
    s->u.lo.wb = l1;
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y, v, g, lvl;
        gq += dg;
        lq += dl;
        g = gq >> 11;
        lvl = lq >> 11;
        s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
        if (crush) {
            if (!s->cnt) {
                s->hold = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                s->cnt = (uint8_t)hold;
            }
            s->cnt--;
            y = s->hold;
        } else {
            s->hp += ((x * 256) - s->hp) >> 8;            /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (s->hp >> 8), -230000, 230000);
            y = ins_shape(ty, ((v >> 3) * g) >> 9, 0);    /* (>> 3 first: 32 bits) */
        }
        y *= 16;                                        /* (x16: the low cutoffs' rounding leaves no offset) */
        v = mulq16(y - s->lp1, (uint32_t)k);             /* TONE / LPF: two one-pole low-passes */
        y = v + s->lp1;
        s->lp1 = y + v;
        v = mulq16(y - s->lp2, (uint32_t)k);
        y = v + s->lp2;
        s->lp2 = y + v;
        y = (y + 8) >> 4;
        if (!crush) {
            y = (y * lvl) >> 12;                        /* LEVEL */
            s->dc += ((y * 256) - s->dc) >> 9;           /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            y -= s->dc >> 8;
        }
        b[i] = pf_mix(x, y, s->w);
    }
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per track), DEPTH, FDBK */
static __attribute__((noinline)) void ins_swept(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[clamp(t->p[P_IA], 0, 127)] / CTL, dep = (uint32_t)clamp(t->p[P_IB], 0, 127);
    int32_t c = clamp(t->p[P_IC], 0, 127);
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = pf_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fbk = c * 180;                          /* 0 .. 0.7, Q15 */
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp((x + 4) >> 3, -16383, 16383), u = xs + ((s->u.ph.fb * fbk + 16384) >> 15), y = u;
            uint32_t st;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (st = 0; st < PH_ST; st++) {            /* y = a (u - y1) + u1 */
                y = clamp(s->u.ph.px[st] + ((a * (u - s->u.ph.py[st]) + 8192) >> 14), -65535, 65535);
                s->u.ph.px[st] = u;
                s->u.ph.py[st] = y;
                u = y;
            }
            s->u.ph.fb = clamp(y, -32767, 32767);
            y *= 4;                                     /* (y: at an eighth) */
            s->dc += ((y * 256) - s->dc) >> 9;           /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
            b[i] = pf_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);   /* (dry + all-passed) / 2 */
        }
        s->ph += n * inc;
        return;
    }
    {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);   /* 0 .. 0.4 / 0 .. 0.85, Q15 */
        uint32_t dq = dep * 516u;                       /* DEPTH, Q16 */
        /* a start (w still 0: the first block) under a sounding part: the line's input fades in over 128 samples, or its first sample comes out of the delay as a step when the
         * wet share is up. f 128: x * f >> 9 is x >> 2 */
        int32_t f = s->w ? s->cnt : PART_WAS((uint32_t)(t - trk) % NLIVE) ? 0 : 128;
        for (i = 0; i < n; i++, s->ph += inc) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;                                 /* the delay, Q16 samples */
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            if (chorus) {
                d = (uint32_t)((140 << 16) + ((osc_sine(s->ph) * (int32_t)dep * 50) >> 5));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t tr = pf_tri(s->ph), sw = (tr * tr) >> 16;   /* longer near the short end */
                d = (11u << 16) + 209u * (((sw >> 1) * dq) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(s->wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
            s->line[s->wp] = (int16_t)clamp((x * f >> 9) + softclip(mulq15(v, fbk)), -32767, 32767);
            f += f < 128;
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            v *= 2;                                     /* (v: at a quarter) */
            s->dc += ((v * 256) - s->dc) >> 9;           /* DC blocker (the line's clip on a loud lopsided wave) */
            b[i] = pf_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);   /* (dry + delayed) / 2 */
        }
        s->cnt = (uint8_t)f;
    }
}

/* TAPE, VINYL: the 256-sample line of FLANG / CHOR at an eighth (a voice-sum's full range), read at a delay that moves.
 * TAPE: wow (random targets every 0.25 .. 1 s through two one-poles of ~1.7 Hz: a wandering of ~0.5 .. 2 Hz) + flutter (a sine 6 .. 9 Hz, its
 * rate moved by the wow) -> soft saturation (tanh, 2x the voice scale, the level kept by 1 / gain^0.75) -> faint hiss -> one-pole high-cut -> DC blocker.
 * VINYL: warp (a sine at 0.556 Hz) -> band (high-pass 110 Hz, low-pass 6 kHz) -> + clicks (Poisson, random size / sign / decay, high-passed
 * so each has no area) + dust (white noise through a ~880 Hz high-pass) -> DC blocker. The wet is the effect alone (the delay is 2 .. 6 samples when still).
 * The noise generator is the track's own and does not depend on MIX or the input. */
/* TAPE's saturation (also the INSERT graph's curve): v8 an eighth of the voice-sum, g = SAT's gain (Q12), comp = 1 / sqrt(gain) (Q12) */
static inline int32_t ins_tape_comp(int32_t g)   /* 4096 x gain^-0.75 (g = 4096 x gain): sqrt, then its root, a division in 32 bits */
{
    uint32_t q = isqrt32((uint32_t)g << 16), q4 = isqrt32(q << 8);   /* 256 x sqrt(g), 256 x g^0.25 */
    return (int32_t)(0x80000000u / ((q * q4) >> 6));
}
static inline int32_t ins_tape_sat(int32_t v8, int32_t g, int32_t comp) { return (softclip((v8 * g) >> 10) * 2 * comp) >> 12; }
#define IT_WOW_K 130u                   /* TAPE's WOW 127: 65 samples peak to peak (measured: see tests/insert_test.c test_lofi) */
#define IT_WARP_K 141u                  /* VINYL's WARP 127: 70 samples */
static __attribute__((noinline)) void ins_lofi(ins_t *s, const track_t *t, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, tape = s->type == IT_TAPE;
    int32_t pa = clamp(t->p[P_IA], 0, 127), pb = clamp(t->p[P_IB], 0, 127), pc = clamp(t->p[P_IC], 0, 127);
    int32_t dep_t = (tape ? pa : pc) << 8, k = (int32_t)ins_lpk(tape ? pc : 107);
    int32_t g = 4096 + pb * pb, comp = ins_tape_comp(g), namp = (pb * pb) >> 5;
    int32_t dd, dcur, ni = (int32_t)n;
    uint32_t thr = 0, prod, dt;
    if (!tape && pa) {                                  /* DUST: (16 + f) << e / 16 clicks a second (1 .. 248), as a threshold of the 32-bit draw */
        uint32_t q = (16u + ((uint32_t)pa & 15u)) << ((uint32_t)pa >> 4);
        thr = q * 6087u;
    }
    /* the delay is worked out once a block (n samples) and moves in a straight line to it: wow and flutter are slow */
    s->u.lo.dep += ((dep_t - s->u.lo.dep) * ni) >> 10;  /* the depth glides (23 ms): no step in the delay while the knob moves */
    if (tape) {
        int32_t walk, flut;
        s->u.lo.nxt -= ni;
        if (s->u.lo.nxt <= 0) {                         /* a new target, in 0.25 .. 1 s */
            uint32_t r = (uint32_t)noise32(&s->u.lo.rng);
            s->u.lo.tgt = (int32_t)(r >> 16) - 32768;
            s->u.lo.nxt = 11025 + (int32_t)((r >> 1) & 0x7FFFu);
        }
        s->u.lo.wa += ((s->u.lo.tgt * 256 - s->u.lo.wa) * ni) >> 12;   /* two one-poles of ~1.7 Hz (1 / 4096 a sample) */
        s->u.lo.wb += ((s->u.lo.wa - s->u.lo.wb) * ni) >> 12;
        walk = clamp(s->u.lo.wb >> 7, -32767, 32767);   /* Q15, x2 (the smoothing leaves ~half the target's range) */
        s->ph += (uint32_t)ni * (730454u + (uint32_t)((walk >> 5) * 146));   /* flutter 7.5 Hz +-20 % */
        flut = osc_sine(s->ph) * 3;                     /* +-1.5 samples, Q16 */
        prod = ((uint32_t)(32768 + walk) * (uint32_t)s->u.lo.dep) >> 8;
        dt = (4u << 16) + (uint32_t)((int32_t)((prod * IT_WOW_K) >> 8) + flut);
    } else {
        s->ph += (uint32_t)ni * 54106u;                 /* 33 1/3 rpm */
        prod = ((uint32_t)(32768 + osc_sine(s->ph)) * (uint32_t)s->u.lo.dep) >> 8;
        dt = (4u << 16) + ((prod * IT_WARP_K) >> 8);
    }
    dcur = s->hold ? s->hold : (int32_t)dt;             /* (the first block starts on its delay) */
    dd = ((int32_t)dt - dcur) / ni;
    s->hold = (int32_t)dt;
    for (i = 0; i < n; i++, dcur += dd) {
        int32_t x = b[i], v, y, r0, r1, fr;
        s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
        r0 = (int32_t)(s->wp - ((uint32_t)dcur >> 16)) & (int32_t)(IL_LEN - 1u);
        r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
        fr = (dcur >> 1) & 0x7FFF;
        v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
        s->line[s->wp] = (int16_t)clamp((x + 4) >> 3, -32767, 32767);
        s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
        if (tape) {
            y = ins_tape_sat(v, g, comp);               /* SAT: tanh of (voice-sum / 65536) x gain */
            y += (((int32_t)noise32(&s->u.lo.rng) >> 24) * 3) >> 3;   /* the hiss: +-48, flat */
            y *= 16;
            v = mulq16(y - s->lp1, (uint32_t)k);        /* TONE: one one-pole high-cut */
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (y + 8) >> 4;
        } else {
            uint32_t r = (uint32_t)noise32(&s->u.lo.rng);   /* (the top bits: a click; the low 16: the dust) */
            int32_t nz;
            y = v * 8;
            s->hp += ((y * 256) - s->hp) >> 6;           /* the band: ~110 Hz high-pass .. */
            y -= s->hp >> 8;
            y *= 16;
            v = mulq16(y - s->lp1, (uint32_t)k);        /* .. ~6 kHz low-pass */
            y = v + s->lp1;
            s->lp1 = y + v;
            y = (y + 8) >> 4;
            if (r < thr) {                              /* a click: size 100 .. 3500 (mostly small), sign, decay 4 .. 32 samples */
                uint32_t r2 = (uint32_t)noise32(&s->u.lo.rng), u = r2 >> 24;
                int32_t amp = 100 + (int32_t)(u * u / 20u);
                s->u.lo.env = r2 & 0x100u ? -amp : amp;
                s->cnt = (uint8_t)(2u + ((r2 >> 9) & 3u));
            }
            if (s->u.lo.env | s->u.lo.ep) {
                s->u.lo.ep += ((s->u.lo.env * 16) - s->u.lo.ep) >> 3;
                y += s->u.lo.env - (s->u.lo.ep >> 4);   /* (the click less its own low-pass: no area) */
                if (s->u.lo.env) {                      /* its tail: the level falls by 1 / 2^cnt, always to 0 */
                    int32_t m = s->u.lo.env < 0 ? -s->u.lo.env : s->u.lo.env;
                    m -= (m + (1 << s->cnt) - 1) >> s->cnt;
                    s->u.lo.env = s->u.lo.env < 0 ? -m : m;
                }
            }
            nz = (((int32_t)(int16_t)r) * namp) >> 15;
            s->lp2 += ((nz * 16) - s->lp2) >> 3;
            y += nz - (s->lp2 >> 4);                    /* dust: the noise through a ~880 Hz high-pass */
        }
        s->dc += ((y * 256) - s->dc) >> 9;               /* DC blocker, ~14 Hz */
        y -= s->dc >> 8;
        b[i] = pf_mix(x, y, s->w);
    }
}

/* the INSERT at rest at once (mix_part: TYPE turned OFF while the part was silent, its fade never ran) */
static __attribute__((noinline)) void ins_rest(track_t *t)
{
    if (!TRK_HIDDEN(t))                                 /* (DUELL: a hidden part has no INSERT state) */
        memset(&ins[(uint32_t)(t - trk)], 0, sizeof(ins_t));
    t->ins_run = 0;
}

/* the track's INSERT on its block b (mix_part, mix_spread): nothing while TYPE is OFF or MIX is 0 and faded */
static __attribute__((noinline)) void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    ins_t *s = &ins[(uint32_t)(t - trk) % NLIVE];
    int32_t ty = clamp(t->p[P_ITYPE], 0, IT_N - 1), tw;
    if (TRK_HIDDEN(t)) {
        t->ins_run = 0;
        return;
    }
    if (s->type != ty && !s->w)                         /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(t->p[P_IMIX]) : 0;
    if (!s->w) {
        if (!tw) {
            t->ins_run = 0;
            return;                                     /* dry: bit for bit */
        }
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
        s->type = (uint8_t)ty;
        if (ty >= IT_TAPE)                              /* (TAPE, VINYL: the track's own noise, the same at every start; PHASR's words are the same words) */
            s->u.lo.rng = (int32_t)(0x2545F491u ^ ((uint32_t)(t - trk) * 0x9E3779B9u)) | 1;
    }
    if (s->type >= IT_TAPE)
        ins_lofi(s, t, b, n, tw);
    else if (s->type >= IT_PHASER)
        ins_swept(s, t, b, n, tw);
    else
        ins_drive(s, t, b, n, tw);
    t->ins_run = s->w != 0;                             /* (mix_part calls again while it fades) */
}

/* EQ (DUELL, SPEC 5c.3): one per part, after its INSERT (and DIST) and before the DUCK, the level, the pan and the sends: mono
 * per part like them (SPLIT's isolation holds; SPREAD's side signal gets the same filter, its own state). Three RBJ biquads in
 * a row: LOW shelf, MID peaking (a bell), HIGH shelf; GAIN -12..+12 dB in whole dB, FREQ a semitone step around the band's centre
 * (core.h eq_hz_q8), MID's Q 0.25 .. 4. A band at 0 dB is not run; all three at 0 (the default): the call is not made, the
 * block is not touched (bit for bit, no cost). The coefficients (Q28; made in 64 bit, a division each, then stored in 32 bit) are made
 * when one of the part's seven values changed; the filter is a transposed direct form II with 64-bit states and the output carried
 * with 8 more bits into the feedback. The loop multiplies in 32 bit only (eq_run: the chip has a 32 x 32 -> 64
 * multiply-accumulate, no 64 x 64 multiply) and carries the output's rounding remainder into the next sample, so a quiet tail
 * comes back to exactly 0 (no stuck DC, no limit cycle). A band switched on starts from rest; all switched off, or the part silent and its
 * tail run out (eq_rest), the states are cleared. Changing a value of a running band glides the coefficients from the old to the new over
 * the block (eq_band: at once, a loud low tone would click). So does a band that leaves 0 dB while the part sounds (from
 * the flat filter with its new poles: eq_flat), or goes back to it. A part that starts to sound takes its coefficients at once. */
typedef struct {
    int32_t b0, b1, b2, a1, a2;          /* Q28, divided by a0 (32 bit; every setting fits, the largest is |b1| 5.94: tests/eq32_test.c) */
} eqc_t;
typedef struct {
    int8_t key[7];                       /* LOW gain, freq, MID gain, freq, Q, HIGH gain, freq: the values the coefficients are of */
    uint8_t on;                          /* bit k: band k runs (gain not 0) */
    uint8_t dr[3];                       /* per band: blocks run flat since its gain read 0 (the switch OFF, or the gain turned to 0) while its states held a signal: they ring out through the band's own poles, then the band rests */
    eqc_t c[3];
    eqc_t pc[3];                         /* the coefficients before the last redesign, the glide's start */
    uint8_t gl[3];                       /* .. bit 0: the part's signal (side 0), bit 1: SPREAD's side still glides from pc (a redesign of a running band) */
    int64_t s[2][3][2];                  /* the states (Q36): [0] the part's signal, [1] SPREAD's side; band; s1 s2 */
} eq_t;
static eq_t eqs[NLIVE];
#define EQ_DRAIN 64u                             /* blocks the bands ring out flat before they rest (46 ms: LOW at 30 Hz and MID at 250 Hz with Q 4 still hold a step after 12 ms) */
/* eq_live: t->eqlv (0 / 1), the part's EQ states may hold a signal (eq_rest clears them) */
#define EQ_ONE (1ll << 28)
static const uint32_t EQ_A[25] = {      /* 10^(dB / 40), dB -12 .. 12, Q28: the shelf / bell amplitude A */
    134536424, 142508208, 150952350, 159896839, 169371322, 179407204, 190037749, 201298194, 213225862, 225860289,
    239243352, 253419412, 268435456, 284341257, 301189535, 319036137, 337940217, 357964434, 379175160, 401642701,
    425441527, 450650522, 477353244, 505638202, 535599149};
static const uint32_t EQ_SA[25] = {     /* 10^(dB / 80): sqrt(A) */
    190037749, 195586952, 201298194, 207176207, 213225862, 219452169, 225860289, 232455528, 239243352, 246229384,
    253419412, 260819392, 268435456, 276273913, 284341257, 292644171, 301189535, 309984429, 319036137, 328352161,
    337940217, 347808249, 357964434, 368417184, 379175160};
static const uint32_t EQ_K[25] = {      /* 2^(-r / 6), r -12 .. 12: 1 / Q */
    1073741824, 956595215, 852229450, 759250125, 676414963, 602617224, 536870912, 478297607, 426114725, 379625062,
    338207482, 301308612, 268435456, 239148804, 213057363, 189812531, 169103741, 150654306, 134217728, 119574402,
    106528681, 94906266, 84551870, 75327153, 67108864};
#define EQ_HK ((int64_t)(3.14159265358979 * 1073741824.0 / FS))   /* pi / FS, Q30: the half angle of a frequency in Hz */

/* a coefficient b / a0 in Q28, saturated to 32 bit (never reached: every setting's fits, tests/eq32_test.c) */
static __attribute__((noinline)) int32_t eq_q28(int64_t b, int64_t a0)
{
    int64_t v = (b * ((int64_t)1 << 28)) / a0;
    return v > 2147483647ll ? 2147483647 : v < -2147483648ll ? (int32_t)-2147483648ll : (int32_t)v;
}
/* sin h / h and cos h by the Taylor sum to h^9, Horner's way: t = 1 - h2 t / d for the divisors d (sin: 72 42 20 6, cos: 56 30 12 2), the first step on t = 1
 * (h2 * 1 >> 28 is h2 itself). One loop, not eight inlined 64-bit constant divisions (range Z, 418 B) */
static const uint8_t EQ_TS[4] = {72, 42, 20, 6}, EQ_TC[4] = {56, 30, 12, 2};
static __attribute__((noinline)) int64_t eq_taylor(int64_t h2, const uint8_t *dv)
{
    int64_t t = EQ_ONE;
    uint32_t k;
    for (k = 0; k < 4u; k++)
        t = EQ_ONE - (h2 * t >> 28) / dv[k];
    return t;
}
/* band bd (0 LOW shelf, 1 MID bell, 2 HIGH shelf) at gain g dB, semitone step fr, MID's Q step q -> c */
static __attribute__((noinline)) void eq_design(eqc_t *c, uint32_t bd, int32_t g, int32_t fr, int32_t q)
{
    int64_t h = ((int64_t)eq_hz_q8(bd, fr) * EQ_HK) >> 10;              /* pi f / FS, Q28 (at most 1.15) */
    int64_t h2 = (h * h) >> 28, sn, cs, sw, cw, a0, b0, b1, b2, a1, a2;
    int64_t A = EQ_A[g + 12], SA = EQ_SA[g + 12], AM = A - EQ_ONE, AP = A + EQ_ONE, T, P1, P2;
    sn = h * eq_taylor(h2, EQ_TS) >> 28;
    cs = eq_taylor(h2, EQ_TC);
    sw = 2 * sn * cs >> 28;                                             /* sin w, w = 2 pi f / FS */
    cw = EQ_ONE - (2 * sn * sn >> 28);                                  /* cos w (1 - cos w kept to its own bits) */
    if (bd == 1u) {                                                     /* peaking: alpha = sin w / (2 Q) */
        int64_t al = sw * EQ_K[q + 12] >> 29, aA = al * A >> 28, aI = al * EQ_A[12 - g] >> 28;
        b0 = EQ_ONE + aA, b1 = -2 * cw, b2 = EQ_ONE - aA;
        a0 = EQ_ONE + aI, a1 = -2 * cw, a2 = EQ_ONE - aI;
    } else {                                                            /* shelf, slope 1: 2 sqrt(A) alpha = sqrt(2) sqrt(A) sin w */
        T = (SA * sw >> 28) * 379625062 >> 28;
        P1 = AM * cw >> 28;
        P2 = AP * cw >> 28;
        if (bd == 0u) {
            b0 = A * (AP - P1 + T) >> 28, b1 = 2 * A * (AM - P2) >> 28, b2 = A * (AP - P1 - T) >> 28;
            a0 = AP + P1 + T, a1 = -2 * (AM + P2), a2 = AP + P1 - T;
        } else {
            b0 = A * (AP + P1 + T) >> 28, b1 = -2 * A * (AM + P2) >> 28, b2 = A * (AP + P1 - T) >> 28;
            a0 = AP - P1 + T, a1 = 2 * (AM - P2), a2 = AP - P1 - T;
        }
    }
    c->b0 = eq_q28(b0, a0);
    c->b1 = eq_q28(b1, a0);
    c->b2 = eq_q28(b2, a0);
    c->a1 = eq_q28(a1, a0);
    c->a2 = eq_q28(a2, a0);
}

/* one band over a block, state s (s1 s2). 32 x 32 -> 64 multiplies only (~32 device instructions a sample
 * a band; 64 x 64 would be ~85). The sample in Q8 (x 256: 32 bit), the coefficients Q28, the sums and states Q36 (the five coefficients' sizes sum to under 16
 * at every setting and |x|, |y| <= 2^31: the 64-bit sums cannot wrap at full scale). y, the output with 8 more bits (Q8), is the sum's bits 28..59:
 * its high word clamped (24-bit full scale, as before), and the 28 bits below it, the rounding remainder, go into the next sample's sum
 * (first-order error feedback: the rounding error is not left to circulate through the poles, so a quiet tail ends at exactly 0). The
 * output rounded to 24 bit. Within 1 LSB of the ideal filter at -20 dBFS; tests/eq32_test.c */
static __attribute__((noinline)) void eq_run(const eqc_t *c, int64_t *s, int32_t *b, uint32_t n)
{
    uint32_t i;
    int64_t s1 = s[0], s2 = s[1];
    const int32_t b0 = c->b0, b1 = c->b1, b2 = c->b2, a1 = c->a1, a2 = c->a2;
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -8388608, 8388607) * 256, y, hi;   /* Q8 */
        int64_t a = s1 + (int64_t)b0 * x;                           /* Q36 */
        hi = clamp((int32_t)(a >> 32), -(1 << 27), (1 << 27) - 1);
        y = (int32_t)(((uint32_t)hi << 4) | ((uint32_t)a >> 28));  /* Q8: a >> 28, clamped */
        s1 = s2 + ((uint32_t)a & 0x0FFFFFFFu) + (int64_t)b1 * x - (int64_t)a1 * y;
        s2 = (int64_t)b2 * x - (int64_t)a2 * y;
        b[i] = (y >> 8) + ((y >> 7) & 1);                           /* (y + 128) >> 8 without the overflow */
    }
    s[0] = s1, s[1] = s2;
}

/* band k of part e over a block: eq_run, or after a redesign of a running band (MORPH and TIDE step a gain in whole dB; the new coefficients at once
 * put a step into the filter, MID -43 dB under a loud 60 Hz tone) the coefficients move a sample's share of the way, from the old to the new over the block (a block of CTL samples; any other length takes them at once) */
static void eq_band(eq_t *e, uint32_t k, uint32_t side, int32_t *b, uint32_t n)
{
    if (n != CTL || !((e->gl[k] >> side) & 1u)) {
        eq_run(&e->c[k], e->s[side][k], b, n);
        return;
    }
    e->gl[k] &= (uint8_t)~(1u << side);
    {
        uint32_t j, i;
        const int32_t *o = (const int32_t *)&e->pc[k], *c = (const int32_t *)&e->c[k];
        for (j = 1; j <= CTL; j++) {
            eqc_t m;
            for (i = 0; i < 5u; i++)
                ((int32_t *)&m)[i] = o[i] + (int32_t)(((int64_t)c[i] - o[i]) * (int32_t)j >> CTL_LOG2);
            eq_run(&m, e->s[side][k], b + (j - 1u), 1u);
        }
    }
}

/* part t's EQ on its block b (side 0: the part's signal; 1: SPREAD's side signal); not called while all three gains are 0
 * and no state is live. Each band on its own: a band whose gain is 0 is not run (it costs nothing; one band set: that band only),
 * a band turned to 0 rings out flat (EQ_DRAIN blocks) and then rests, a band whose values moved is designed again (the others are not). */
static const uint8_t EQ_GK[3] = {0u, 2u, 5u};           /* band k's gain in key[]; its values: EQ_GK[k] .. EQ_GK[k] + EQ_KN[k] - 1 */
static const uint8_t EQ_KN[3] = {2u, 3u, 2u};
/* the flat filter (0 dB) with c's poles: from rest its output is the input, and between it and c only the zeros move */
static inline __attribute__((always_inline)) void eq_flat(eqc_t *f, const eqc_t *c)
{
    f->b0 = (int32_t)EQ_ONE;
    f->b1 = f->a1 = c->a1;
    f->b2 = f->a2 = c->a2;
}
static __attribute__((noinline)) void track_eq(track_t *t, int32_t *b, uint32_t n, uint32_t side)
{
    uint32_t p = (uint32_t)(t - trk) % NLIVE, k, on = 0, gl = t->eqlv;
    eq_t *e = &eqs[p];
    int8_t key[7];
    if (TRK_HIDDEN(t))
        return;
    if (!gl && PART_WAS(p))                             /* (the part sounds and no band ran in the block before: all of them are new, whatever they were last) */
        gl = 1, e->on = 0;                              /* (gl 0: the part starts to sound, nothing glides) */
    key[0] = (int8_t)clamp(t->p[P_EQLG], -12, 12), key[1] = (int8_t)clamp(t->p[P_EQLF], -24, 24);
    key[2] = (int8_t)clamp(t->p[P_EQMG], -12, 12), key[3] = (int8_t)clamp(t->p[P_EQMF], -24, 24);
    key[4] = (int8_t)clamp(t->p[P_EQMQ], -12, 12);
    key[5] = (int8_t)clamp(t->p[P_EQHG], -12, 12), key[6] = (int8_t)clamp(t->p[P_EQHF], -24, 12);
    for (k = 0; k < 3u; k++) {
        uint32_t gk = EQ_GK[k], was = (e->on >> k) & 1u;
        if (key[gk]) {                                  /* the band is in use */
            if (!was)                                   /* (newly on: from rest) */
                memset(e->s[0][k], 0, sizeof e->s[0][k]), memset(e->s[1][k], 0, sizeof e->s[1][k]);
            if (!was || e->dr[k] || memcmp(key + gk, e->key + gk, EQ_KN[k])) {
                e->pc[k] = e->c[k], e->gl[k] = (uint8_t)(gl * 3u);   /* (a running band glides from the old coefficients over this block, each side once) */
                eq_design(&e->c[k], k, key[gk], key[gk + 1u], k == 1u ? key[4] : 0);
                if (!was)                               /* (a new one in a part that sounded before: from flat) */
                    eq_flat(&e->pc[k], &e->c[k]);
                memcpy(e->key + gk, key + gk, EQ_KN[k]);
            }
            e->dr[k] = 0;
            on |= 1u << k;
        } else if (was && t->eqlv && e->dr[k] < EQ_DRAIN) {   /* turned to 0: ring out flat, then rest */
            if (!e->dr[k]) {
                e->pc[k] = e->c[k], e->gl[k] = 3u;
                eq_design(&e->c[k], k, 0, e->key[gk + 1u], k == 1u ? e->key[4] : 0);
                e->key[gk] = 0;
            }
            if (!side)
                e->dr[k]++;
            on |= 1u << k;
        } else if (was) {                               /* rung out (or the part's tail ended): the band rests */
            memset(e->s[0][k], 0, sizeof e->s[0][k]), memset(e->s[1][k], 0, sizeof e->s[1][k]);
            e->key[gk] = 0;
            e->dr[k] = 0;
        }
    }
    e->on = (uint8_t)on;
    if (!on) {                                          /* every band at rest: nothing runs, the part's EQ is not called again until a gain is set */
        t->eqlv = 0;
        return;
    }
    t->eqlv = 1;
    for (k = 0; k < 3u; k++)
        if ((on >> k) & 1u)
            eq_band(e, k, side, b, n);
}

/* the part is silent and its tail has run out: the states to rest (nothing sounds; a note after starts clean) */
static __attribute__((noinline)) void eq_rest(track_t *t)
{
    uint32_t p = (uint32_t)(t - trk) % NLIVE;
    memset(eqs[p].s, 0, sizeof eqs[p].s);
    memset(eqs[p].gl, 0, sizeof eqs[p].gl);             /* (nor does SPREAD's side glide in the next note, if it did not run in this one) */
    t->eqlv = 0;
}
/* does part t's EQ do anything now (a gain not 0) or hold a signal still */
#define EQ_ON(t) (((t)->p[P_DKNOTE] == 0 && ((t)->p[P_EQLG] | (t)->p[P_EQMG] | (t)->p[P_EQHG])) | (t)->eqlv)   /* (there is no EQ switch: its id 106 is free and always reads 0 (params.c PFREE); the test stays only so the hot RAM code (mix_spread) is unchanged) */

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> INSERT -> EQ -> mute -> DUCK -> level / pan / sends -> buses -> master; out: stereo Q15 */
/* MIXSPLIT job 2: the block's shared control state, read ONCE per block (blk_snap, in mix_block after the event stage and PERFORM's begin) into
 * this struct. The parts' stages (part_voice .. part_mix, mix_spread, pfx_*, perf_mute*) and mix_gather receive it by pointer and only read it:
 * the two parts then see the same values whatever order, or on whichever core, they run, and a value the UI or the key scan writes (mods_off,
 * perf_held: volatile) cannot change between the parts. Nothing in it is written by a part. mix_sends and mix_master (after the parts) read
 * the live variables (the mode's dip, PERFORM's knobs and effects): nothing writes them between the parts and those stages.
 *   dm_split          the mix runs SPLIT    snd_st  MODULES SENDS state    mods_off  MODULES switches    sp_tap  SPACE's tap
 *   pf_mute, mute_tg  PERFORM: the parts whose mute is on and the mute's goal gain Q15 (0 held, 32768 free)
 *   (PERFORM's SELECT = BALANCE moves the parts' MIXER LEVELs, P_LEVEL, ui_knob.c perf_balance)
 *   (the voice budget, voice.c voices_busy / voice_room, is not in it: only the event stage uses it, live, a note-on changes it inside the block; counting it
 *   every block costs 10 host instructions a sample for a value no part stage reads) */
typedef struct {
    int32_t mute_tg[NLIVE];
    int32_t duck_key[NLIVE];     /* each part's DUCK key follower at the snapshot (the block before's final): the ducked part's input (duck_part) */
    uint8_t dm_split, snd_st, mods_off, sp_tap, pf_mute;
    uint32_t wv_blk, wv_on;      /* the MORPH card's scope tap (wv_tap below): this block's number and the tap's gate, stamped in mix_block and carried to core 1 with the rest, so a late job taps the block it was made for */
} blockstate_t;
#include "perform.c"                                 /* PERFORM: the white keys' master effects and mutes */

/* SPACE a block (sv above): SPACE glides, its values from the stored ones; in the middle and at rest: off (the buses read song.g) */
static __attribute__((noinline)) void space_vals(void)   /* SPACE's values from song.g's (space_step; DUEL's bus B again, split_buses) */
{
    int32_t s = sv.spc, a = s < 0 ? -s : s, r0 = song.g[G_RSIZE], f0 = DLY_FBQ(song.g[G_DFDBK]), c0 = song.g[G_CDEPTH] * 6;
    if (s < 0) {                                        /* shrink */
        sv.rsize = r0 - (r0 * 3 * a) / (4 * 25600);
        sv.dfb = f0 - (int32_t)(((int64_t)f0 * 3 * a) / (4 * 25600));
        sv.cdep = c0 - (c0 * 4 * a) / (5 * 25600);
        sv.sg = 32768 - (int32_t)((27853LL * a) / 25600);   /* x 0.15 at the end */
        sv.ac = sv.ad = sv.ar = 0;                      /* (to the left a pure shrink: a send at 0 stays 0) */
    } else {                                            /* expand */
        int32_t top = song.g[G_RTYPE] == 4 ? (r0 > SV_RESO_TOP ? r0 : SV_RESO_TOP) : 150;   /* (RESO: SV_RESO_TOP, above) */
        sv.rsize = r0 + ((top - r0) * a) / 25600;
        int32_t fe = 30150 - sv.oct;                    /* 0.92; OCTAVE UP does not die out there, nor with every TIME at 0.84: 0.79 (DLY_FBQ) */
        sv.dfb = f0 + (int32_t)(((int64_t)(f0 > fe ? 0 : fe - f0) * a) / 25600);
        sv.cdep = c0 + (((c0 > SV_CDEP_TOP ? c0 : SV_CDEP_TOP) - c0) * a) / 25600;   /* (the knob's largest: SV_CDEP_TOP) */
        sv.sg = 32768 + (int32_t)((4260LL * a) / 25600);    /* x 1.13 at the end */
        sv.ac = SV_ADD_C * a / 25600;                   /* the send floor: 0 in the middle .. SV_ADD_* at +100 */
        sv.ad = SV_ADD_D * a / 25600;
        sv.ar = SV_ADD_R * a / 25600;
    }
    if (!sv.on)
        sv.sg = 32768, sv.ac = sv.ad = sv.ar = 0;
}
/* GLO > MODULES, SENDS (core.h MODS_SENDS): the state of the shared buses (mix_block, snd_step below). SND_ON: as ever, bit for bit.
 * SND_FADE: the returns (the buses' whole contribution: wet, HALL's and PING-PONG's sides, the delay modulation's side, DUEL's two sides)
 * glide out over 993 samples (22.5 ms, the MODE dip's slope) against the dry mix, or back in when ON comes again before the end. SND_OFF:
 * the parts send nothing, the buses, the side mixes and SPACE are skipped, the output is the dry mix; its first blocks clear the lines (the
 * delay line a DM_CHUNK a block, then the chorus and reverb lines) so an ON starts the buses from silence, no stale tail. SPACE glides to
 * its middle while OFF (space_goal: its width ends exactly at 1 and 0, so the output is the dry mix bit for bit once it is there) */
enum { SND_ON, SND_FADE, SND_OFF };
static uint8_t snd_st;                   /* SND_* */
static uint8_t snd_clr;                  /* SND_OFF: the delay line's chunks cleared so far; DLY_LEN / DM_CHUNK + 1: all the lines clear */
static int32_t snd_x;                    /* SND_FADE: the returns' share taken away, Q15 (0 the whole return, 32768 none) */
static int32_t snd_dl[CTL], snd_dr[CTL]; /* SND_FADE: this block's dry mix (before the buses) */
static uint8_t snd_panic;                /* STOP ALL (seq.c stop_all): a one-shot SENDS OFF, FADE then the lines cleared, then back to the user's own state */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static uint32_t snd_off(void) { return ((mods_off & MODS_SENDS) != 0u) || snd_panic; }   /* the buses to be off: the user's switch or the panic */
static int32_t space_goal(void) { return snd_st == SND_OFF && (mods_off & MODS_SENDS) ? 0 : clamp(perf_space + mod_space_off(), -100, 100); }   /* (the matrix's SPACE routes add their offset (mod.c mod_space_off) to PERFORM's value; space_step's glide, at most 64 of 25600 a block, is what keeps the moving goal smooth) */   /* (SENDS OFF: SPACE to its middle; STOP ALL's flush leaves it) */
static __attribute__((noinline)) void space_step(void)
{
    sv.spc += clamp(space_goal() * 256 - sv.spc, -64, 64);   /* Q8, -25600 .. 25600 */
    sv.on = sv.spc != 0;
    sv.oct += clamp((song.g[G_DMODE] == DMD_OCTUP ? 30150 - 26000 : 0) - sv.oct, -16, 16);   /* (a jump of the feedback is a click one delay time later) */
    sv.sg0 = sv.sg;
    space_vals();
}
/* SPACE's send gain on a block of sends (a ramp from the last block's gain: no step), and to the right the parts' send floors (space_tap: fc,
 * fd, fr, what they add to each send, added after the gain). RESO's send is not raised above x 1 to the right: x 1.6 into its four
 * tuned combs drove them into their int16 limit (SV_RESO_TOP above); to the left it falls as the others */
static __attribute__((noinline)) void space_sends(int32_t *c, int32_t *d, int32_t *r, const int32_t *fc, const int32_t *fd, const int32_t *fr,
                                                  uint32_t n)
{
    uint32_t i;
    int32_t g = sv.sg0, st = (sv.sg - sv.sg0) / (int32_t)n, rg = g, rst = st;
    if (song.g[G_RTYPE] == 4 && (sv.sg > 32768 || sv.sg0 > 32768)) {
        rg = sv.sg0 > 32768 ? 32768 : sv.sg0;
        rst = ((sv.sg > 32768 ? 32768 : sv.sg) - rg) / (int32_t)n;
    }
    if (sp_tap) {                                       /* (the floors) */
        for (i = 0; i < n; i++) {
            g += st;
            rg += rst;
            c[i] = (((c[i] >> 2) * g) >> 13) + fc[i];
            d[i] = (((d[i] >> 2) * g) >> 13) + fd[i];
            r[i] = (((r[i] >> 2) * rg) >> 13) + fr[i];
        }
        return;
    }
    for (i = 0; i < n; i++) {
        g += st;
        rg += rst;
        c[i] = ((c[i] >> 2) * g) >> 13;
        d[i] = ((d[i] >> 2) * g) >> 13;
        r[i] = ((r[i] >> 2) * rg) >> 13;
    }
}

static __attribute__((noinline)) void events_block(uint32_t n);   /* seq.c (a function of its own: mix_events) */
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL];
/* MIXSPLIT job 2: each part adds its block into ITS OWN accumulators (pacc[pp]: the dry mix l / r, the three sends sc / sd / sr, SPACE's
 * floors fc / fd / fr). A part ASSIGNS its block into them (no clear, no read-modify-write; a send at 0 is left alone and flagged off in pacc_on[pp]);
 * a silent part writes nothing. mix_gather then sums the parts' that are on into the globals above (mix_l,
 * mix_r, send_*, sp_f*) in a fixed order, after both parts and before mix_sends: plain 32-bit integer adds, so the sum is the same in
 * whatever order the parts ran. In SPLIT (DUEL) part 1's sends and floors go to bus A's arrays (sa_*, sp_f*_a), the others' to bus B's */
typedef struct {
    int32_t l[CTL], r[CTL];
    int32_t sc[CTL], sd[CTL], sr[CTL];
    int32_t fc[CTL], fd[CTL], fr[CTL];
} part_acc_t;
_Static_assert(sizeof(part_acc_t) == 8u * CTL * sizeof(int32_t), "part_acc_t is eight arrays of CTL (mix_gather indexes them as one)");
static uint8_t far_v[NLIVE];                            /* DISTANCE (fx_room.c room_far): each part's value as its block played it (acc_prep: the MORPH's, inside the block) */
static int32_t far_d[NLIVE];                            /* .. where its fade is, Q8; under 0: the part was silent, it starts at its value */
static void room_far(uint32_t p, uint32_t n);
static part_acc_t pacc[NLIVE];
static uint8_t pacc_on[NLIVE];                          /* the part wrote its accumulators this block: bit 0 l / r, bits 1..3 the sends sc / sd / sr that are not 0, bit 4 the floors fc / fd / fr (a silent part writes none: mix_gather skips it) */

/* The MORPH card's scope tap (reduced to the RAM there is: 512 entries, mono). Each part's finished block, as the meters see it (after PATCH LEVEL, DIST, INSERT, EQ, DUCK and PAN; before the sends
 * and the master), as ONE mono entry per two frames: the average of the pair of L and the pair of R, at half scale (a loud chord passes full scale before the master). In 8 bits, companded (wvr_code):
 * 12 bits of that half scale (4,096 steps, -72 dB) in a sign and 7 bits, 8 segments of 16 as A-law, so a quiet note or a decay keeps its shape (plain 1/128 steps
 * would turn a held chord into a flat line within half a second; the steps are 16 x finer at the bottom, 4 x coarser at the very top, under a pixel of the picture): 512 bytes a part, 23 ms at 22.05 kHz.
 * One writer a word: the core that plays the part. The UI (core 0, main loop; ui_scope.c) only reads the rings and writes wv_want, "wanted until block N": off the card (or with ANIM OFF) the gate is shut and the tap is one load and one test.
 * A block the part did not tap (silent, the gate shut, part 2 skipped by tcr_part2) leaves a hole: the next tap sees that wv_last[pp] + 1 is not its block number (bs->wv_blk) and moves wv_gap[pp] up; the reader draws only what lies after it */
#define WVR_N 512u
static int8_t wv_m[NLIVE][WVR_N];                       /* wvr_code's 8 bits (ui_scope.c wl_dec reads them back) */
static volatile uint32_t wv_cnt[NLIVE];                 /* free-running entries written (the ring index is wv_cnt & (WVR_N - 1)), published after the block's entries */
static volatile uint32_t wv_gap[NLIVE];                 /* wv_cnt where the part's entries last became continuous: older entries are no part of this sound */
static volatile uint8_t wv_sil[NLIVE];                  /* 1: the part was silent in its last block with the gate open (it wrote no zeros) */
static uint32_t wv_last[NLIVE];                         /* the number of the part's last tapped block (written by the part's own writer, like wv_cnt) */
static volatile uint32_t wv_blk;                        /* blocks since power-on (mix_block, core 0) */
static volatile uint32_t wv_want;                       /* the UI: "wanted until block N" (signed difference with wv_blk); the only word the UI writes */

/* SPACE's STEREO WIDTH (SPACE decreases the stereo space to completely mono, and widens it on the plus side), STEREO and
 * LAYER only, on the mix before the master (mix_l / mix_r with the buses' return, wet folded in): mid M = (L + R) / 2, side S = (L - R) / 2,
 * out L = g (M + gs S), R = g (M - gs S). gs = 1 + s to the left (0 at -100: L = R, mono), 1 + SW_SIDE s to the right (x 1.9 at +100). The
 * guard g (0.0 .. 1, never a boost): the wider mix keeps the loudness it had, g = sqrt((Em + Es) / (Em + gs^2 Es)) from the mid's and the
 * side's energies (smoothed over ~23 ms), so a mix with much side (HALL's return) is not pushed into the limiter; a mono source has no side,
 * stays mono and as loud. a = g (1 + gs) / 2, b = g (1 - gs) / 2 (Q12): L' = a L + b R, R' = b L + a R, two multiplies a channel; they glide a
 * sample at a time from the last block's (no seam); at SPACE 0 they end at 1 and 0 exactly and the stage stops (mix_block: bit for bit). In
 * DUEL the two sides are part 1 and part 2 (dual mono): no width there (mix_block never calls it; the page says so, ui_perform.c) */
#define SW_SIDE 29491                           /* the side's gain to the right: 1 + 0.9 s (Q15 of s) */
static int32_t sw_a = 4096, sw_b;                /* the gains reached (Q12) */
static int32_t sw_em, sw_es;                     /* the mid's and the side's energy, smoothed */
static int32_t sw_g = 4096;                      /* the guard (Q12), worked out every 4th block (sw_n) */
static uint8_t sw_n;
static __attribute__((noinline)) void space_width(uint32_t n)
{
    uint32_t i;
    int32_t gs, g, a1, b1, da, db, a, b, em = 0, es = 0;
    int32_t sp = sv.spc;
    gs = sp <= 0 ? 4096 + sp * 4096 / 25600 : 4096 + (int32_t)((int64_t)sp * SW_SIDE / 25600 >> 3);   /* (Q12) */
    if (sp <= 0 || sw_es <= 0)
        sw_g = 4096;
    else if (!(sw_n++ & 3u)) {                          /* the guard (the energies of the blocks before: ~23 ms), every 4th block */
        int64_t num = (int64_t)sw_em + sw_es, den = (int64_t)sw_em + (((int64_t)sw_es * gs * gs) >> 24);
        uint32_t r = den > 0 ? (uint32_t)(num * 16777216 / den) : 16777216u;   /* (Q24, at most 1) */
        sw_g = (int32_t)isqrt32(r > 16777216u ? 16777216u : r);   /* (Q12) */
    }
    g = sw_g;
    a1 = sp ? (g * (4096 + gs)) >> 13 : 4096;
    b1 = sp ? (g * (4096 - gs)) >> 13 : 0;
    a = sw_a * 256, b = sw_b * 256;                     /* (Q20 while they glide; multiplied, not shifted: a negative value shifted left is undefined in C) */
    da = ((a1 - sw_a) * 256) / (int32_t)n, db = ((b1 - sw_b) * 256) / (int32_t)n;
    for (i = 0; i < n; i += 8u) {                       /* the energies: every 8th sample (enough for a ~23 ms average) */
        int32_t l = clamp(mix_l[i] + wet[i], -524287, 524287), r = clamp(mix_r[i] + wet[i], -524287, 524287);
        int32_t m = (l + r) >> 8, d = (l - r) >> 8;     /* (4096 at most: 4 of them fit) */
        em += m * m >> 2, es += d * d >> 2;
    }
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i] + wet[i], r = mix_r[i] + wet[i], ai, bi;
        a += da, b += db;
        ai = a >> 8, bi = b >> 8;
        l = clamp(l, -1048575, 1048575) >> 3;           /* (l a + r b in 32 bits: |a| + |b| <= 7782) */
        r = clamp(r, -1048575, 1048575) >> 3;
        mix_l[i] = (l * ai + r * bi) >> 9;              /* (x 8: the >> 3 above) */
        mix_r[i] = (l * bi + r * ai) >> 9;
    }
    memset(wet, 0, n * sizeof wet[0]);
    sw_a = a1, sw_b = b1;                               /* (exactly the targets: what the glide did not reach, under a step of 1/n) */
    sw_em += (em - sw_em) >> 3;
    sw_es += (es - sw_es) >> 3;
}
static inline int sw_on(void) { return (sv.spc | sv.spc0) || sw_a != 4096 || sw_b; }

/* BASS MONO (the page MASTER; for clubs and vinyl): the master below a chosen frequency in mono, stereo above it,
 * so the wide effects (SPACE, chorus, SPREAD, PING-PONG, the reverbs) do not smear the low end. The side (L - R) goes through a 2-pole
 * Butterworth high-pass (12 dB/oct, -3.01 dB at the printed Hz); the part of the side it takes out is moved from the two channels, L - d / 2
 * and R + d / 2, so L + R is not touched (below the corner L = R = the mid). The wet bus (mono: the same on both) is no side, so it is not read.
 * Where: the end of mix_block's mix (after the sends, SPACE's width, PERFORM and the MODE's dip), before master_out (MASTER's gain is linear: the order with it does not
 * matter; then the DC blocker, the limiter, the soft clip). USB audio and the
 * DAC are the one output (uac_tap reads it): both get it. Not in DUEL (SPLIT: part 1 hard left, part 2 hard right for an external mixer: the
 * stage would mix them): it does not run there, and its state is cleared where the mix switches (dm_lines_clear).
 * OFF: not a bit of code run (bm_sel and bm.a both 0: mix_block's one test), the mix bit for bit as before. ON from OFF the share a (Q15)
 * fades in over 1024 samples (23 ms, 32 a sample) with the filter running from rest; OFF fades it out, then the state is dropped. A change of the
 * corner moves the coefficients 1/16 of the way a block (11.6 ms) and in straight lines inside it (as perform.c pf_chan: the same trapezoidal
 * state-variable filter, coefficients Q30, states x 1024, products 32 x 32 -> 64 bits). The table: g = tan(pi f / 44100), a1 = 1 / (1 + g (g + sqrt 2)),
 * a2 = g a1, a3 = g a2 (33 constants, kept here and checked by tests/bassmono_test.c) */
/* BM_N (core.h): the corners 40 .. 400 Hz in 1/3-octave steps (R10 series), value 1..BM_N; 0 = OFF */
#define BM_SH 10                                     /* the states carry 10 more bits than the signal */
#define BM_XMAX (1 << 18)                            /* the side's clamp (8 x full scale: x 1024 within 2^28) */
#define BM_K 1518500250                              /* the damping sqrt 2, Q30 */
#define BM_FADE 32                                   /* the share's ramp a sample, Q15 */
static const int32_t BM_C[BM_N][3] = {
    {1069423538, 3047349, 8683},      {1068346683, 3805356, 13554},     {1066948392, 4788485, 21491},
    {1065122619, 6070236, 34595},     {1062978650, 7572568, 53946},     {1060304755, 9441989, 84081},
    {1056572595, 12043408, 137278},   {1052323346, 14994082, 213644},   {1047035795, 18649137, 332167},
    {1040201639, 23345989, 523971},   {1031331827, 29395934, 837869},
};
static volatile uint8_t bm_sel;                      /* the setting now (ui_input copies it every frame): 0 OFF, 1..BM_N the corner */
static struct { int32_t c[3], z0, z1, a; } bm;       /* the coefficients now (Q30), the states, the share (Q15; 0 = at rest) */
#define BM_STEP v3 = x - z1;                                                                    \
                v1 = (int32_t)(((int64_t)a1 * z0 + (int64_t)a2 * v3 + (1 << 29)) >> 30);        \
                v2 = z1 + (int32_t)(((int64_t)a2 * z0 + (int64_t)a3 * v3 + (1 << 29)) >> 30);   \
                z0 = 2 * v1 - z0;                                                               \
                z1 = 2 * v2 - z1;                                                               \
                low = (int32_t)(((int64_t)BM_K * v1) >> 30) + v2;                               \
                low = (low + (1 << (BM_SH - 1))) >> BM_SH
static __attribute__((noinline)) void bass_mono(uint32_t n)
{
    uint32_t i, sel = bm_sel;
    int32_t a = bm.a, at = sel ? 32768 : 0, a1 = bm.c[0], a2 = bm.c[1], a3 = bm.c[2], z0 = bm.z0, z1 = bm.z1;
    int32_t d1 = 0, d2 = 0, d3 = 0, x, v1, v2, v3, low;
    if (sel) {                                           /* the corner: from rest at once, else 1/16 of the way a block and a line inside it */
        const int32_t *ct = BM_C[(sel - 1u) % BM_N];
        int32_t df[3], j;
        if (!a)
            a1 = ct[0], a2 = ct[1], a3 = ct[2], z0 = z1 = 0;
        df[0] = ct[0] - a1, df[1] = ct[1] - a2, df[2] = ct[2] - a3;
        for (j = 0; j < 3; j++)
            df[j] = df[j] > -16 && df[j] < 16 ? df[j] : df[j] >> 4;
        if (df[0] > -32 && df[0] < 32 && df[1] > -32 && df[1] < 32 && df[2] > -32 && df[2] < 32) {
            a1 += df[0], a2 += df[1], a3 += df[2];       /* (a step too small for a line: taken at once, 3e-8 of a coefficient) */
        } else {
            d1 = n == CTL ? df[0] >> CTL_LOG2 : df[0] / (int32_t)n;
            d2 = n == CTL ? df[1] >> CTL_LOG2 : df[1] / (int32_t)n;
            d3 = n == CTL ? df[2] >> CTL_LOG2 : df[2] / (int32_t)n;
        }
    }
    if (a == 32768 && at == 32768 && !(d1 | d2 | d3)) {  /* steady: the one loop */
        for (i = 0; i < n; i++) {
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) * (1 << BM_SH);
            BM_STEP;
            low >>= 1;
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    } else {                                             /* the corner or the share moving */
        for (i = 0; i < n; i++) {
            a1 += d1, a2 += d2, a3 += d3;
            a += clamp(at - a, -BM_FADE, BM_FADE);
            x = mix_l[i] - mix_r[i];
            x = clamp(x, -BM_XMAX, BM_XMAX) * (1 << BM_SH);
            BM_STEP;
            low = mulq16(low, (uint32_t)a);              /* (half of low x a / 32768) */
            mix_l[i] -= low;
            mix_r[i] += low;
        }
    }
    bm.c[0] = a1, bm.c[1] = a2, bm.c[2] = a3;
    bm.a = a;
    bm.z0 = a || sel ? z0 : 0;                           /* (faded out: at rest, the state dropped) */
    bm.z1 = a || sel ? z1 : 0;
}
/* MASTER STEREO WIDTH (the page WIDTH). A mid / side width on the mix, STEREO and LAYER: WIDTH 0..200 %, 100 = as it is (the stage
 * is not run: bit for bit), 0 = mono, 200 = the side twice as loud. The mid (L + R) is never touched, so the mono sum stays exactly what it was at every setting; only the side
 * (L - R) moves, by k = (WIDTH - 100) / 100 of itself: L + d, R - d with d = k x side / 2.
 *   wider (k > 0): only the side above the crossover, 125 Hz (a 2-pole Butterworth high-pass of the side: BASS MONO's filter and its 125 Hz coefficients, BM_C[WD_XO]),
 *                  so the bass is never made wider;
 *   narrower (k < 0): the whole side (no filter): toward mono it narrows the bass too, which is always safe.
 * Where: after the MODE's dip and before BASS MONO, so BASS MONO, when it is on, still has the last word below its corner (a wide mix stays mono there), then COMP sees the
 * mix as it will be heard. The wet bus (mono: the same on both sides) has no side, so it is not read. Not in DUEL (its sides are part 1 and part 2, dual mono: mix_block never
 * calls it there and dm_lines_clear drops its state). k glides WD_GLIDE a sample (0 -> +-100 % in 23 ms): no click; back at 100 % k ends at 0 exactly, the crossover's
 * states are dropped and the gate shuts */
#define WD_XO 5u                                        /* the crossover: BM_HZ[5] = 125 Hz */
#define WD_GLIDE 32                                     /* k's step a sample, Q15 */
static volatile uint8_t wd_sel = 100;                   /* the setting (ui_input copies it every frame): 0..200 %, 100 = neutral */
static struct { int32_t k, z0, z1; } wdn;               /* k now (Q15: -32768 .. 32768), the crossover's states */
static __attribute__((noinline)) void width_stage(uint32_t n)
{
    uint32_t i, w = wd_sel <= 200u ? wd_sel : 100u;
    int32_t kt = ((int32_t)w - 100) * 32768 / 100, k = wdn.k, z0 = wdn.z0, z1 = wdn.z1, s, x, v1, v2, v3, low, d;
    const int32_t a1 = BM_C[WD_XO][0], a2 = BM_C[WD_XO][1], a3 = BM_C[WD_XO][2];
    if (k == kt && k < 0) {                              /* steady, narrower: the whole side */
        for (i = 0; i < n; i++) {
            d = (int32_t)(((int64_t)(mix_l[i] - mix_r[i]) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
        z0 = z1 = 0;
    } else if (k == kt) {                                /* steady, wider: the side above the crossover */
        for (i = 0; i < n; i++) {
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) * (1 << BM_SH);
            BM_STEP;
            d = (int32_t)(((int64_t)(s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    } else {                                             /* k gliding (the filter runs on both sides of 100 %: no seam where k changes sign) */
        for (i = 0; i < n; i++) {
            k += clamp(kt - k, -WD_GLIDE, WD_GLIDE);
            s = mix_l[i] - mix_r[i];
            x = clamp(s, -BM_XMAX, BM_XMAX) * (1 << BM_SH);
            BM_STEP;
            d = (int32_t)(((int64_t)(k < 0 ? s : s - low) * k) >> 16);
            mix_l[i] += d;
            mix_r[i] -= d;
        }
    }
    wdn.k = k;
    wdn.z0 = k ? z0 : 0;                                 /* (back at 100 %: at rest, the states dropped) */
    wdn.z1 = k ? z1 : 0;
}
#undef BM_STEP

/* MASTER COMPRESSOR (the page COMP). A stereo-linked feed-forward compressor at the end of the master chain: after PERFORM, SPACE's width and BASS MONO, before the MASTER gain,
 * the DC blocker, the limiter and the soft clip. It works on the mix as it is before MASTER, and its dB are those of the OUTPUT at the default MASTER (gain 0.5: 0 dB = a pre-MASTER amplitude of 65536); turning MASTER is a volume after it and never changes what is compressed; the wet bus's mono return is folded
 * into the mix when the stage runs.
 *   detector   every 8th sample (a hop, 0.18 ms): the peak of the hop's L and R (max(|L|, |R|): the link, both channels get one gain), held: the peak of the last 8 blocks of 64 samples and the one running
 *              (the hold, 11.6 .. 13 ms: a bass does not ripple the gain). pk (Q12 of the level in Q8 octaves, i.e. in dB: since the release is in the log domain) moves toward the hold's level with the ATTACK's coefficient up and the RELEASE's down: pk += d x m >> sh, a product of the
 *              step and a coefficient of 8 bits shifted down (m / 2^sh, nearest to the printed time: core.h CMP_ATK_US / CMP_REL_MS; tools/comp_tables.py), a state with 12 fractional bits, so it does not
 *              stall short of its target (a Q16 coefficient on a small state does: about 2 dB). RELEASE is the time to cover 63 % of a fall, the hold included (so the 20 ms setting is a 12 ms hold and a pole of 8), and ATTACK 63 % of a rise: both of the dB step, as printed (smoothed in amplitude, the printed 200 ms took 370 ms to cover 63 % of a 20 dB recovery).
 *   gain       at each hop: the level in Q8 octaves of amplitude (256 = 6.02 dB; the detector's own state pk >> 12; cmp_lg, a leading-zero count and a 128-entry table, makes it from the hold); over = level - threshold;
 *              gain reduction gr = slope x over above the knee, slope x (over + knee / 2)^2 / (2 knee) inside it (the knee fixed at 6.02 dB), slope = 1 - 1 / ratio; the gain 2^((makeup - gr) / 256)
 *              (a table, a half step of interpolation), a straight line over the hop's 8 samples. An upward branch for an OTT mode would go in cmp_gr (a second, lower threshold): not built.
 *   makeup     fixed, from the threshold and the ratio: half the gain reduction the same curve gives a level of -8 dB (CMP_REF: the whole of it would lift every tail and noise under the threshold by up to +12 dB), at most +6 dB.
 *              A level of -8 dB comes out a little quieter than it came in, quieter signals are raised by the makeup, louder ones are brought down by what the curve takes less the makeup.
 *   knobs      threshold and slope glide to a new setting (8 and 1024 a hop: a 40 dB threshold sweep in 38 ms; the makeup is made from the gliding pair, so it is always one setting's curve); the effect's share `a`
 *              (Q15) fades in or out over 15 ms (CMP_A_STEP a hop): RATIO 1:1 is no code at all (cmp_cfg's ratio 0 with the share at 0 is mix_block's whole gate: the mix is bit for bit what it was)
 *              and 1:1 <-> a ratio is no click.
 *   not in DUEL (mix_block's gate; dm_lines_clear drops the state): its sides are the two parts, a linked gain would pump part 2 from part 1. */
#define CMP_RATIOS 9u                                   /* 1:1 (off), 1.5, 2, 3, 4, 6, 8, 12, INF */
#define CMP_KNEE 256                                    /* the knee, Q8 octaves (6.02 dB) */
#define CMP_AMAX 262144                                 /* the detector's ceiling (8 x full scale: pk <= 2^30) */
#define CMP_REF 3756                                    /* -8 dB in Q8 octaves (4096 - 8 x 42.52): the level the makeup keeps at unity */
#define CMP_MKMAX 510                                   /* the curve's reduction at CMP_REF is held to this (+12 dB) before it is halved: the makeup's ceiling is +6 dB */
#define CMP_A_STEP 384                                  /* the share's step a hop: 85 hops, 15.5 ms */
static const uint32_t CMP_SLOPE[CMP_RATIOS] = {0, 21845, 32768, 43691, 49152, 54613, 57344, 60075, 65536};   /* 1 - 1 / ratio, Q16 */
static const uint8_t CMP_LG[128] = {   /* 256 log2(1 + (i + 1/2) / 128): the fraction of an octave of an amplitude, i = the top 7 bits after the leading 1 */
    1, 4, 7, 10, 13, 16, 18, 21, 24, 26, 29, 32, 34, 37, 40, 42,
    45, 47, 50, 52, 55, 57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81,
    84, 86, 88, 90, 93, 95, 97, 99, 102, 104, 106, 108, 110, 112, 114, 117,
    119, 121, 123, 125, 127, 129, 131, 133, 135, 137, 139, 141, 143, 145, 147, 149,
    151, 153, 155, 156, 158, 160, 162, 164, 166, 168, 169, 171, 173, 175, 177, 178,
    180, 182, 184, 185, 187, 189, 191, 192, 194, 196, 198, 199, 201, 203, 204, 206,
    208, 209, 211, 212, 214, 216, 217, 219, 220, 222, 224, 225, 227, 228, 230, 231,
    233, 234, 236, 238, 239, 241, 242, 244, 245, 247, 248, 249, 251, 252, 254, 255,
};
static const uint16_t CMP_EX[129] = {   /* 32768 2^(-i / 128): the gain of i / 128 octave of reduction, Q15 */
    32768, 32591, 32415, 32240, 32066, 31893, 31720, 31549, 31379, 31209, 31041, 30873,
    30706, 30541, 30376, 30212, 30048, 29886, 29725, 29564, 29405, 29246, 29088, 28931,
    28774, 28619, 28464, 28311, 28158, 28006, 27855, 27704, 27554, 27406, 27258, 27110,
    26964, 26818, 26674, 26530, 26386, 26244, 26102, 25961, 25821, 25681, 25543, 25405,
    25268, 25131, 24995, 24860, 24726, 24593, 24460, 24328, 24196, 24066, 23936, 23806,
    23678, 23550, 23423, 23296, 23170, 23045, 22921, 22797, 22674, 22552, 22430, 22309,
    22188, 22068, 21949, 21831, 21713, 21595, 21479, 21363, 21247, 21133, 21019, 20905,
    20792, 20680, 20568, 20457, 20347, 20237, 20127, 20019, 19911, 19803, 19696, 19590,
    19484, 19379, 19274, 19170, 19066, 18963, 18861, 18759, 18658, 18557, 18457, 18357,
    18258, 18160, 18061, 17964, 17867, 17770, 17674, 17579, 17484, 17390, 17296, 17202,
    17109, 17017, 16925, 16834, 16743, 16652, 16562, 16473, 16384,
};
/* the time of a setting as the detector's coefficient (ATTACK and RELEASE are fine, 40 steps a decade (core.h CMP_ATK_US / CMP_REL_MS), so the coefficient is computed
 * when the setting changes, not looked up): k = 1 - exp(-1 / tau), tau the time in hops of 8 samples (the release less the hold's 544 samples: the printed release is the time
 * to cover 63 % of a fall, the hold included), as Q24 (pk += d x k >> 24, the same product as the old m >> sh). tau >= 4 hops: the series 1/tau - 1/(2 tau^2) + 1/(6 tau^3)
 * (under 0.1 % off); shorter (attacks under 0.73 ms): 2^(-x log2 e) from CMP_EX with a straight line between its entries. tests/comp_test.c measures the times that come out */
static uint32_t cmp_coef(uint32_t samples)
{
    uint64_t tau32 = (uint64_t)(samples < 1u ? 1u : samples) * 4u;   /* tau in hops, Q5 (samples / 8 x 32) */
    uint64_t inv = ((uint64_t)1 << 29) / tau32;         /* 1 / tau, Q24 */
    if (tau32 >= 4u * 32u) {
        uint64_t i2 = (inv * inv) >> 24, i3 = (i2 * inv) >> 24;
        return (uint32_t)(inv - i2 / 2u + i3 / 6u);
    } else {                                            /* exp(-x) = 2^(-x log2 e): y Q24 */
        uint64_t y = (inv * 24204406u) >> 24;           /* log2 e in Q24 = 24204406 */
        uint32_t n = (uint32_t)(y >> 24), i = (uint32_t)((y >> 17) & 127u), r = (uint32_t)(y & 0x1FFFFu);
        uint32_t e = (uint32_t)(((uint64_t)CMP_EX[i] * (0x20000u - r) + (uint64_t)CMP_EX[i + 1u] * r) >> 17);   /* Q15 */
        e = n < 15u ? e >> n : 0u;
        return (32768u - e) << 9;
    }
}
#define CMP_HOLD_SAMPLES 544u                           /* the hold's mean delay (a window of 8 blocks of 64 and the one running) */
static uint32_t cmp_atk_coef(uint32_t i) { return cmp_coef((uint32_t)(((uint64_t)CMP_ATK_US(i % CMP_ATK_N) * FS + 500000u) / 1000000u)); }
static uint32_t cmp_rel_coef(uint32_t i)
{
    uint32_t smp = (uint32_t)(((uint64_t)CMP_REL_MS(i % CMP_REL_N) * FS + 500u) / 1000u);
    return cmp_coef(smp > CMP_HOLD_SAMPLES + 8u ? smp - CMP_HOLD_SAMPLES : 8u);
}
static volatile uint32_t cmp_cfg;                       /* the setting (ui_input copies it every frame): threshold index 0..40 | ratio << 8 | attack << 16 | release << 24 */
static struct {
    int32_t pk;                                         /* the smoothed level: Q8 octaves of amplitude (6.02 dB = 256) with 12 more fraction bits */
    int32_t sm, hr, ring[8];                            /* the peak of this block of 64 samples so far, of the last 8 whole ones, and each of those */
    int32_t g, st;                                      /* the gain now and its step a sample, Q16 */
    int32_t a;                                          /* the effect's share, Q15 (0: at rest, the stage is not run) */
    int32_t thr, slope, mk;                             /* the threshold (Q8 octaves), the slope (Q16) and the makeup (Q8 octaves) now: they glide to the setting's */
    uint32_t cfg;                                       /* the setting the targets below were made from (0: none yet) */
    int32_t tthr, tslope;                               /* the setting's threshold and slope */
    uint32_t am, as, rm, rs;                            /* the attack's and the release's coefficients m, sh */
    uint32_t hc;                                        /* hops counted: a block of 64 samples ends every 8th */
} cmp;
/* 256 x log2 of an amplitude >= 1: the leading one by clz, the next 7 bits into the table (+-0.03 dB) */
static inline int32_t cmp_lg(uint32_t a)
{
    uint32_t n = 31u - (uint32_t)__builtin_clz(a);
    uint32_t f = n >= 7u ? (a >> (n - 7u)) & 127u : (a << (7u - n)) & 127u;
    return (int32_t)(n << 8) + CMP_LG[f];
}
/* 65536 x 2^(-e / 256), e in Q8 octaves of reduction (negative: a boost, down to -510); a half step of interpolation */
static inline int32_t cmp_exp2(int32_t e)
{
    int32_t n = e >> 8, f = e & 255, i = f >> 1, y = CMP_EX[i];
    y -= ((y - (int32_t)CMP_EX[i + 1]) * (f & 1)) >> 1;
    return n >= 0 ? (n > 16 ? 0 : (y << 1) >> n) : (y << 1) << -n;
}
/* the gain reduction (Q8 octaves) of a level `over` the threshold, the soft knee and the slope (Q16) */
static inline int32_t cmp_gr(int32_t over, int32_t slope)
{
    if (over <= -CMP_KNEE / 2)
        return 0;
    if (over >= CMP_KNEE / 2)
        return (over * slope) >> 16;
    over += CMP_KNEE / 2;
    return (((over * over) >> 9) * slope) >> 16;
}
/* the makeup of a threshold and a slope: half the reduction at CMP_REF, that held to CMP_MKMAX first */
static inline int32_t cmp_mk(int32_t thr, int32_t slope)
{
    int32_t m = cmp_gr(CMP_REF - thr, slope);
    return (m > CMP_MKMAX ? CMP_MKMAX : m) >> 1;
}
/* the threshold index 0..40 = -40 .. 0 dB in Q8 octaves (10886 / 256 = 42.52 per dB; 4096 = 0 dB: a pre-MASTER amplitude of 65536, the output's full scale at the default MASTER) */
static inline int32_t cmp_thr_q8(uint32_t ti) { return 4096 - (int32_t)((40u - (ti > 40u ? 40u : ti)) * 10886u >> 8); }
static __attribute__((noinline)) void cmp_big(int32_t *l, int32_t *r)   /* (apart, so the loop keeps a branch it never takes) */
{
    *l = clamp(*l, -524287, 524287);
    *r = clamp(*r, -524287, 524287);
}
/* PERFORM's master stage (perf_master) has put MASTER's gain into the mix already (mg / 1024: x 2 at the default knob, x 4 at the top), so then the stage sees the level the idle path
 * would, times that: poff is the correction in Q8 octaves, log2(1024 / mg) x 256 (0 when PERFORM is idle: the mix is pre-MASTER). Without it THRESH would move with the MASTER knob and
 * with PERFORM. mg is the Q12 level mix_block uses (the reference MASTER_USB_REF) */
static inline int32_t cmp_poff(int32_t mg) { return 2560 - cmp_lg((uint32_t)(mg > 1 ? mg : 1)); }
static __attribute__((noinline)) void comp_stage(uint32_t n, int32_t poff)
{
    uint32_t cfg = cmp_cfg, rat = (cfg >> 8) & 15u, i, hop, j, hc;
    int32_t at = 0, a = cmp.a, pk = cmp.pk, g = cmp.g, st, sm = cmp.sm, hr = cmp.hr, thr, slope, mk, tthr, tslope;
    uint32_t am, as, rm, rs;
    if (rat - 1u < CMP_RATIOS - 1u) {                    /* ON: the setting's targets (OFF: the ones now, the share on its way out) */
        if (cfg != cmp.cfg) {
            cmp.cfg = cfg;
            cmp.tthr = cmp_thr_q8(cfg & 255u);
            cmp.tslope = (int32_t)CMP_SLOPE[rat];
            cmp.am = cmp_atk_coef((cfg >> 16) & 255u), cmp.as = 24u, cmp.rm = cmp_rel_coef((cfg >> 24) & 255u), cmp.rs = 24u;   /* (fine times, computed) */
        }
        at = 32768;
    }
    tthr = cmp.tthr, tslope = cmp.tslope;
    if (!a) {                                           /* from rest: the detector starts at this block's peak (no boost on the first sound), the gain at unity */
        int32_t m = 0;
        for (i = 0; i < n; i++) {
            int32_t x = mix_l[i] + wet[i], y = mix_r[i] + wet[i];
            x = x < 0 ? -x : x;
            y = y < 0 ? -y : y;
            m = x > m ? x : m;
            m = y > m ? y : m;
        }
        m = m > CMP_AMAX ? CMP_AMAX : m;
        cmp.thr = tthr, cmp.slope = tslope, cmp.mk = cmp_mk(tthr, tslope);
        pk = cmp_lg((uint32_t)m + 1u) << 12, sm = 0, hr = m, g = 65536;
        for (j = 0; j < 8u; j++)
            cmp.ring[j] = m;
    }
    thr = cmp.thr, slope = cmp.slope, mk = cmp.mk, hc = cmp.hc;
    am = cmp.am, as = cmp.as, rm = cmp.rm, rs = cmp.rs;
    for (hop = 0; hop < n; hop += 8u) {
        int32_t gt = cmp_exp2(cmp_gr((pk >> 12) + poff - thr, slope) - mk), hm = 0, d;   /* the gain computer */
        a += clamp(at - a, -CMP_A_STEP, CMP_A_STEP);
        if (a != 32768)
            gt = 65536 + ((((gt - 65536) >> 3) * a) >> 12);
        st = (gt - g) >> 3;
        if (thr != tthr || slope != tslope) {           /* gliding to a new setting */
            thr += clamp(tthr - thr, -8, 8);
            slope += clamp(tslope - slope, -1024, 1024);
            mk = cmp_mk(thr, slope);
        }
        for (j = 0; j < 8u; j++) {
            int32_t w = wet[hop + j], l = mix_l[hop + j] + w, r = mix_r[hop + j] + w, x = l < 0 ? -l : l, y = r < 0 ? -r : r;   /* (the wet bus into the mix here: this stage is after the sends, MASTER after it) */
            x = x > y ? x : y;
            if (__builtin_expect(x > CMP_AMAX, 0)) {    /* (8 x full scale: the detector's ceiling; the audio's is space_width's, 16 x) */
                cmp_big(&l, &r);
                x = CMP_AMAX;
            }
            hm = x > hm ? x : hm;
            g += st;
            mix_l[hop + j] = ((l >> 2) * (g >> 4)) >> 10;
            mix_r[hop + j] = ((r >> 2) * (g >> 4)) >> 10;
            wet[hop + j] = 0;
        }
        sm = hm > sm ? hm : sm;                         /* the hold and the detector, once a hop */
        if (!(++hc & 7u)) {                             /* a block of 64 samples ends: its peak into the ring, the hold is the ring's */
            cmp.ring[(hc >> 3) & 7u] = sm;
            sm = 0;
            hr = cmp.ring[0];
            for (j = 1; j < 8u; j++)
                hr = cmp.ring[j] > hr ? cmp.ring[j] : hr;
        }
        d = (cmp_lg((uint32_t)(sm > hr ? sm : hr) + 1u) << 12) - pk;   /* (the hold's level in Q8 octaves, Q12 again: the one-pole runs in dB) */
        if (d > 0)
            pk += (int32_t)(((int64_t)d * am) >> as);
        else
            pk -= (int32_t)(((int64_t)(-d) * rm) >> rs);
    }
    if (!at && !a) {
        memset(&cmp, 0, sizeof cmp);                    /* faded out: at rest, the state dropped (the next ON starts from the peak) */
        return;
    }
    cmp.pk = pk, cmp.sm = sm, cmp.hr = hr, cmp.g = g, cmp.a = a, cmp.thr = thr, cmp.slope = slope, cmp.mk = mk, cmp.hc = hc;
}

/* DUELL step 5 (SPEC 5b.1): the mix's MODE. dm_cur follows duell_mode (core.h; seq.c mode_apply) and dm_split is this
 * block's: SPLIT mixes part 1 (trk[0]) to the left only and every other part to the right only, with
 *   - its PAN and SPREAD (and the matrix's and the morph's PAN) not heard: the dry part at full on its side, as a centred
 *     part has it on each side in STEREO (mix_part; mix_spread never runs: spread_on 0, the voices all into b);
 *   - its sends into its own bus (A: part 1, B: part 2; split_buses), each bus's return to its own side only, folded to
 *     mono (HALL's stereo difference left out: the return's mid, as a side of STEREO gets it);
 *   - the master without anything shared between the channels (master_out_split: the limiter per channel).
 * The DIST, the INSERT and the EQ are mono per part / per channel already.
 * A change between SPLIT and STEREO / LAYER: the output fades out (DM_STEP a sample, ~22 ms), the delay line is cleared
 * in DM_CHUNK pieces over the next blocks (silent: ~6 ms), then the chorus and reverb lines, the limiters, the
 * the master's lines (dm_lines_clear), the old notes' tails stop (silent: seq.c mode_apply let every note go at the request), the mix switches and
 * fades in (~22 ms): ~50 ms in all, no click, no stale echo or tail of the old mode on a new side. STEREO <-> LAYER mix
 * alike: no fade, the tails ring on. Steady state: STEREO and LAYER run exactly the code they ran before (bit for bit:
 * regress, the goldens), SPLIT its own; the switch costs one compare a block */
#define DM_ONE 32768                    /* the dip's gain, Q15 */
#define DM_STEP 33                      /* .. its step a sample: 993 samples (22.5 ms) each way */
#define DM_CHUNK 8192u                  /* the delay line's samples cleared a silent block (8 blocks: 5.8 ms) */
static uint8_t dm_cur = DM_STEREO;      /* the mode the mix runs (DM_*) */
static uint8_t dm_split;                /* dm_cur == DM_SPLIT (declared above, before fx_bus.c) */
static uint8_t dm_hold;                 /* this block is silent (clearing): the buses do not run */
static int8_t dm_dir;                   /* this block's ramp: -1 down, +1 up, 0 none */
static uint8_t dm_clr;                  /* the delay line's chunks cleared so far (0: not clearing yet) */
static int32_t dm_g = DM_ONE;
static int32_t sa_c[CTL], sa_d[CTL], sa_r[CTL];   /* SPLIT: part 1's sends (bus A), the others' stay in send_* (bus B) */

/* the buses' lines and states from silence (both instances), the master's per-channel states as one: a change between
 * SPLIT and STEREO / LAYER (dm_switch, after the delay line's chunks; duell_mode_force, all of it) */
static __attribute__((noinline)) void dm_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    memset(cho_buf_b, 0, sizeof cho_buf_b);
    memset(dly_ret, 0, sizeof dly_ret);                 /* (ECHO TO ROOM: no echo of before goes into the reverb) */
    memset(dly_ret_b, 0, sizeof dly_ret_b);
    rev_clear();
    rev_clear_b();
    fx.dly_lp = fx_b.dly_lp = fx.dly_h[0] = fx.dly_h[1] = fx_b.dly_h[0] = fx_b.dly_h[1] = 0;
    dlyev_clear();                                      /* (the delay's event modes from rest) */
    fx.lo_lp = fx.lo_k = fx.lo_g = fx_b.lo_lp = fx_b.lo_k = fx_b.lo_g = 0;   /* (the low cut from rest: no stale low-pass) */
    fx_b.rtype = fx.rtype;                              /* (B's lines are clear: no model fade to run) */
    fx_b.sp_size = fx.sp_size;
    hl_b.sz = 0;
    sw_a = 4096, sw_b = 0, sw_em = sw_es = 0, sw_g = 4096;   /* (SPACE's width from rest: DUEL has none) */
    lim_env = lim_env_r = LIM_T;                        /* the limiters from rest (they held the old mix's levels; at the silent point nothing to glide from) */
    memset(&bm, 0, sizeof bm);                          /* (BASS MONO from rest: it does not run in DUEL, the share fades in again) */
    memset(&cmp, 0, sizeof cmp);                        /* (the compressor too: from rest, its detector starts at the first block's peak) */
    memset(&wdn, 0, sizeof wdn);                        /* (WIDTH too: it does not run in DUEL, it starts from rest again) */
    perf_lines_clear();                                 /* PERFORM's lines and states (they hold the old mix: a part on the other side) */
}

/* the mode now, at once (no fade, no note let go): power-on, the tests. A change between SPLIT and the others clears the
 * buses (no line holds what the other mix put there) */
static void duell_mode_force(uint32_t m)
{
    m = m < DM_N ? m : DM_SPLIT;
    if ((m == DM_SPLIT) != (dm_cur == DM_SPLIT) || dm_clr) {
        memset(dly_buf, 0, sizeof dly_buf);
        dm_lines_clear();
    }
    duell_mode_req = duell_mode = dm_cur = (uint8_t)m;
    if (m == DM_LAYER)                                  /* (LAYER plays in ALGORITHM's middle only, both parts selected; seq.c MODE_WANT) */
        song.both = 1;
    dm_split = m == DM_SPLIT;
    dm_g = DM_ONE;
    dm_dir = 0;
    dm_clr = 0;
    dm_hold = 0;
}

/* at the silent point of a SPLIT <-> STEREO switch (the delay line cleared already): the other lines and states, the
 * old notes' tails stopped (every voice let go: seq.c mode_apply let them all go at the request; a voice held now is a
 * note played since, in the new mode: it fades in with the mix); then the new mode */
static __attribute__((noinline)) void dm_switch(void)
{
    uint32_t i, k;
    dm_lines_clear();
    for (k = 0; k < NPART; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active && !trk[k].v[i].gate)
                voice_kill(&trk[k].v[i]);
    dm_cur = duell_mode;
    dm_split = dm_cur == DM_SPLIT;
}

/* once a block, before the parts, while the mix and duell_mode differ or the dip is under way */
static __attribute__((noinline)) void dm_step(void)
{
    uint32_t want = duell_mode;
    dm_hold = 0;
    dm_dir = 0;
    if (!dm_clr && (want == DM_SPLIT) == dm_split) {    /* STEREO <-> LAYER (the same mix), or back before the silence */
        dm_cur = (uint8_t)want;
        dm_dir = dm_g < DM_ONE ? 1 : 0;
        return;
    }
    if (dm_g > 0 && !dm_clr) {                          /* fading out */
        dm_dir = -1;
        return;
    }
    dm_hold = 1;                                        /* silent: the delay line cleared a chunk a block */
    memset(dly_buf + (uint32_t)dm_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
    if (++dm_clr < DLY_LEN / DM_CHUNK)
        return;
    dm_clr = 0;
    dm_switch();
}

/* the dip's ramp over the block (mix_l, mix_r and the returns, before the master) */
static __attribute__((noinline)) void dm_ramp(uint32_t n)
{
    uint32_t i;
    int32_t g = dm_g;
    for (i = 0; i < n; i++) {
        g = clamp(g + dm_dir * DM_STEP, 0, DM_ONE);
        mix_l[i] = mulq16(mix_l[i], (uint32_t)g << 1);
        mix_r[i] = mulq16(mix_r[i], (uint32_t)g << 1);
        wet[i] = mulq16(wet[i], (uint32_t)g << 1);
    }
    dm_g = g;
    if (g == DM_ONE)
        dm_dir = 0;                                     /* (faded in: the next blocks skip all of this) */
}

/* SPLIT: the delay time halved until it fits a half of the line (a note value of the tempo stays one: 1/4 -> 1/8 ..) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static uint32_t delay_split(void)
{
    uint32_t s = delay_samples();
    while (s >= DLY_HALF)
        s >>= 1;
    return s;
}

/* the TIME the delay plays as a division (the DELAY card): the stored one when it fits, else the one nearest the halved time */
static uint32_t delay_div_shown(void)
{
    uint32_t d, t = (uint32_t)song.g[G_DTIME], best = t, bd = 0xFFFFFFFFu;
    uint32_t s = dm_split || song.g[G_DMODE] == DMD_PING ? delay_split() : delay_samples();
    if (div_samples(t) == s)
        return t;
    for (d = 0; d < sizeof N_DIV / sizeof *N_DIV; d++) {
        uint32_t e = div_samples(d), x = e > s ? e - s : s - e;
        if (x < bd) {
            bd = x;
            best = d;
        }
    }
    return best;
}

/* MODULES (SENDS: snd_* above; PART FX: pfx_* below): the fades' step a sample, Q15: 993 samples, 22.5 ms (as DM_STEP) */
#define MF_STEP 33
/* STOP ALL's flush: the same machinery as SENDS OFF, asked once by seq.c stop_all: the returns fade out (22.5 ms), the delay line (dly_buf),
 * the chorus and both reverb buses are cleared (~6.5 ms), the sends fade back in over silent lines (22.5 ms); SPACE is not touched. The user's
 * SENDS OFF is not changed (snd_step ends the panic and goes on with the user's switch). A second press during it starts it again */
/* SENDS OFF: the lines to silence (snd_step, after the delay line's chunks). The buses' part of dm_lines_clear: the limiters, SPACE's
 * width and PERFORM's lines are not the sends' and keep their state */
static __attribute__((noinline)) void snd_lines_clear(void)
{
    memset(cho_buf, 0, sizeof cho_buf);
    memset(cho_buf_b, 0, sizeof cho_buf_b);
    memset(dly_ret, 0, sizeof dly_ret);                 /* (ECHO TO ROOM: no echo of before goes into the reverb) */
    memset(dly_ret_b, 0, sizeof dly_ret_b);
    rev_clear();
    rev_clear_b();
    fx.dly_lp = fx_b.dly_lp = fx.dly_h[0] = fx.dly_h[1] = fx_b.dly_h[0] = fx_b.dly_h[1] = 0;
    dlyev_clear();                                      /* (the delay's event modes from rest: voices, generator, clock, crossfade) */
    fx.lo_lp = fx.lo_k = fx.lo_g = fx_b.lo_lp = fx_b.lo_k = fx_b.lo_g = 0;   /* (SENDS ON again: the low cut from rest) */
    fx_b.rtype = fx.rtype;                              /* (B's lines are clear: no model fade to run) */
    fx_b.sp_size = fx.sp_size;
    hl_b.sz = 0;
}
/* once a block, before the parts, while SENDS is OFF or not at rest (mix_block): ON -> FADE when OFF is asked; FADE -> OFF at its end (or
 * back to ON, faded in again); OFF: the lines cleared, a DM_CHUNK of the delay line a block, then the rest (9 blocks, ~6.5 ms); ON asked
 * after that: FADE from silent lines (the chorus's and the delay's first return glides in, no step) */
static __attribute__((noinline)) void snd_step(void)
{
    uint32_t off = snd_off();
    if (snd_st == SND_ON) {
        if (off) {
            snd_st = SND_FADE;
            snd_x = 0;
        }
        return;
    }
    if (snd_st == SND_FADE) {
        if (!off && !snd_x)
            snd_st = SND_ON;                            /* (faded back in) */
        else if (off && snd_x >= 32768) {
            snd_st = SND_OFF;                           /* (faded out: from now on skipped) */
            snd_clr = 0;
        }
        return;
    }
    if (snd_clr <= DLY_LEN / DM_CHUNK) {                /* OFF: the lines to silence first (and stays OFF until they are) */
        if (snd_clr < DLY_LEN / DM_CHUNK)
            memset(dly_buf + (uint32_t)snd_clr * DM_CHUNK, 0, DM_CHUNK * sizeof dly_buf[0]);
        else
            snd_lines_clear();
        snd_clr++;
        return;
    }
    snd_panic = 0;                                      /* (STOP ALL's flush is done: the user's own state from here, OFF stays OFF) */
    off = (mods_off & MODS_SENDS) != 0u;
    if (!off) {
        snd_st = SND_FADE;                              /* ON again: the buses from silence, their return faded in */
        snd_x = 32768;
    }
}
/* SND_FADE, after the buses: the mix = the dry mix (snd_dl, snd_dr) + the buses' contribution (all they added to mix_l / mix_r and wet) x the
 * return's share, a sample at a time toward OFF (none) or ON (all); wet folded in (mix_block adds it to both channels) */
static __attribute__((noinline)) void snd_fade(uint32_t n)
{
    uint32_t i;
    int32_t x = snd_x, st = snd_off() ? MF_STEP : -MF_STEP;
    for (i = 0; i < n; i++) {
        uint32_t g;
        x = clamp(x + st, 0, 32768);
        g = (uint32_t)(32768 - x) << 1;                 /* (Q16: 65536 the whole return, exactly) */
        mix_l[i] = snd_dl[i] + mulq16(mix_l[i] + wet[i] - snd_dl[i], g);
        mix_r[i] = snd_dr[i] + mulq16(mix_r[i] + wet[i] - snd_dr[i], g);
        wet[i] = 0;
    }
    snd_x = x;
}

/* SPLIT: bus A on part 1's sends, its return (the mid) to the left; bus B on part 2's, to the right; wet stays 0 */
static __attribute__((noinline)) void split_buses(uint32_t n)
{
    dly_cv = dly_col(n);
    uint32_t i, dl = delay_split();
    uint32_t dm = (uint32_t)song.g[G_DMODE];            /* (the delay's mode in DUEL, all mono per part: DIGI and PING the plain delay (a ping-pong needs two sides), RAND and OCT+ the events, centred) */
    uint32_t evm = dm == DMD_RAND || dm == DMD_OCTUP, ev = evm && !OVL_LITE;   /* (the overload guard, as in fx_buses) */
    uint32_t emode = ev ? dm - DMD_RAND + 1u : 0u;
    cho_zrun(sa_c, n);
    if (ev || dlyev.x) {                                /* an event mode, or the crossfade back to the plain delay still running */
        fx_buses_ev(dl, dl, sa_c, sa_d, sa_r, wet, n, emode, 0u, 0, DLY_HALF);
    } else {
        int16_t dep = dly_dep0(evm);
        if (song.g[G_DMDEP] > 0 || fx.dm_dev)
            fx_buses_mod(DLY_HALF - 1u, dl, sa_c, sa_d, sa_r, wet, n, 0u, 0);
        else
            fx_buses_m(DLY_HALF - 1u, dl, sa_c, sa_d, sa_r, wet, n, 0u, 0);
        song.g[G_DMDEP] = dep;
    }
    fx.cho_zs = 0;
    for (i = 0; i < n; i++)
        mix_l[i] += wet[i];
    if (mod_gon_any()) {                                /* (the matrix's bus values: bus B takes part 2's, mod.c mod_bus) */
        mod_bus(~1u);
        if (sv.on)
            space_vals();                               /* (SPACE's values from bus B's own) */
    }
    cho_zrun_b(send_c, n);
    if (ev || dlyev_b.x)
        fx_buses_ev_b(dl, dl, send_c, send_d, send_r, wet, n, emode, 0u, 0, DLY_HALF);
    else {
        int16_t dep = dly_dep0(evm);
        if (song.g[G_DMDEP] > 0 || fx_b.dm_dev)
            fx_buses_mod_b(DLY_HALF - 1u, dl, send_c, send_d, send_r, wet, n, 0u, 0);
        else
            fx_buses_m_b(DLY_HALF - 1u, dl, send_c, send_d, send_r, wet, n, 0u, 0);
        song.g[G_DMDEP] = dep;
    }
    fx_b.cho_zs = 0;
    for (i = 0; i < n; i++) {
        mix_r[i] += wet[i];
        wet[i] = 0;
    }
}

/* the end of a SPLIT block: the master level, then master_out_split */
static __attribute__((noinline)) void split_master(int32_t *out, uint32_t n, int32_t mg)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t l = (mix_l[i] * LV4(mg)) >> 10;
        int32_t r = (mix_r[i] * LV4(mg)) >> 10;
        master_out_split(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

#include "fx_mix.c"                                  /* one block's mix: each part's chain, the gathering, the sends, the master, mix_block */
