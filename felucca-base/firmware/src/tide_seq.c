/* SPDX-License-Identifier: GPL-3.0-only */
/* TIDE's sequencer side (tide.h H2b, H3), included at the end of seq.c. Since b21 (owner, 8 December 2026: the Blipbrain box plays the
 * notes, the FM-1 is the sound) TIDE varies no notes: a part plays its stored pattern as stored. What stays here: the bar count, the step
 * a part plays now (the pages), the ARP SEQ stand-in, the ghost chord of a HOLD ALL part under AUTO TIDE, and ARC, the sound-only arc (seq_arc.c).
 * Contexts: the stand-in and what ends the ghost chord (tide_ghost_real, tide_ghost_stop) in the audio path; everything else in the main loop. */
static volatile uint8_t sqm_auto;                       /* the parts in automatic EVOLVE / TRAVEL, a bit each (morph_glide.c glide_poll, main loop): ARC follows them */
static volatile uint8_t sqm_arc;                         /* ARC: 0 OFF, 1 RISE, 2 DROP (tide_ui.c, TIDE SETTINGS; seq_arc.c) */
static uint32_t glide_tide_on(void);                     /* (morph_glide.c) */
#include "seq_arc.c"

/* the pages (main loop): the step part t plays now (the sequencer's seq_idx; an ARP SEQ part: the arp's step; 0xFFFFFFFF: none yet) */
static uint32_t tide_play_idx(const track_t *t)
{
    return arp_mode(t) != AM_SEQ_ID ? (uint32_t)t->seq_idx : t->arp_idx == 0xFFFFFFFFu ? 0xFFFFFFFFu : t->arp_idx % seq_len(t);
}
/* steps in a bar on the part's grid (16 at 1/16): the sequencer's division, or on an ARP SEQ part the arp's rate (seq.c arp_dur) */
static uint32_t tk_spb(const track_t *t)
{
    uint32_t period = div_samples((uint32_t)t->p[arp_mode(t) == AM_SEQ_ID ? P_ARATE : P_SDIV]), n = period ? (4u * click_beat_len() + period / 2u) / period : 16u;
    return n < 4u ? 4u : n > 64u ? 64u : n;
}

/* ARP SEQ on PLAY with no key held (the steps are offsets on held keys, so it would be silent): the arp plays from a
 * stand-in, the part's last chord held on the SEQ arp, else C4 as the part's CHRD builds it (always one note), the steps as written.
 * Also while recording (an ARP SEQ part's arp never records: seq.c rec_arp_on), not stopped. A key held plays as ever */
static uint8_t tide_chord[NSHOWN][4], tide_chord_n[NSHOWN];
/* One byte of state: bit p the ghost chord sounds on part p; bit 2 + p part p was played by hand since PLAY; bit 4 tide_ghost_poll's own
 * input_on is running; bit 5 AUTO TIDE plays (once a frame: glide_tide_on() with the transport running) */
static uint8_t tide_gh;
#define TIDE_GH_ON(p) ((tide_gh >> (p)) & 1u)
#define TIDE_GH_HAND(p) ((tide_gh >> (2u + (p))) & 1u)
#define TIDE_GH_IN 0x10u
#define TIDE_GH_AUTO 0x20u
/* while AUTO TIDE plays, a classic arp with nothing held gets the ghost chord too, and (tide_ghost_poll) a HOLD ALL part without steps
 * latches it: pad and arp multis then play with no key down. ARP SEQ parts get it on every PLAY */
static int tide_seq_ghost(const track_t *t)
{
    uint32_t m = (uint32_t)arp_mode(t);
    return song.playing && trk_index(t) < NSHOWN && m && (m == AM_SEQ_ID || (tide_gh & TIDE_GH_AUTO));
}
static int tide_arp_paused(const track_t *t)
{
    return !song.playing && !t->arp_phys && trk_index(t) < NSHOWN && arp_mode(t) == AM_SEQ_ID && !clock_src();
}
static uint32_t tide_seq_chord(const track_t *t, uint32_t *list, uint32_t n)
{
    uint32_t pi = trk_index(t), i;
    if (pi >= NSHOWN || !arp_mode(t))
        return n;
    if (n) {                                         /* keys held: remembered (4 at most, as arp_seq_notes plays) */
        for (i = 0; i < n && i < 4u; i++)
            tide_chord[pi][i] = (uint8_t)list[i];
        tide_chord_n[pi] = (uint8_t)i;
        return n;
    }
    if (!tide_seq_ghost(t))
        return 0;
    if (!tide_chord_n[pi]) {                         /* no chord yet: C4, as the part's CHRD builds it (one note with CHRD OFF) */
        uint8_t o[CHORD_MAX];
        int32_t r;
        uint16_t mk;
        n = chord_make(t, 60, o, &r, &mk);
        for (i = 0; i < n; i++)
            list[i] = o[i];
        return n;
    }
    for (i = 0; i < tide_chord_n[pi]; i++)
        list[i] = tide_chord[pi][i];
    return i;
}
/* PLAY: a stand-in arp starts with the sequencer, its first step on the first block */
static void tide_seq_ghost_start(void)
{
    uint32_t k;
    tide_gh &= ~0x0Cu;                                  /* (a part played by hand is the ghost chord's again at PLAY) */
    for (k = 0; k < NSHOWN; k++)
        if (!trk[k].arp_phys && (arp_mode(&trk[k]) == AM_SEQ_ID || (arp_mode(&trk[k]) && !trk[k].nheld))) {   /* (a classic arp with nothing latched too: AUTO TIDE's ghost chord) */
            trk[k].arp_pos = 0xFFFFFFF;
            trk[k].arp_idx = 0xFFFFFFFFu;
        }
}

/* Main loop (tide_poll): while AUTO TIDE plays, a HOLD ALL part that would wait for keys (no arp, no steps) with no note sounding on it plays TIDE's
 * ghost chord (the part's CHRD from C4, as the ARP SEQ stand-in is built): the notes are started as keys would start them (input_on) and latched like a
 * chord let go. A part with HOLD off and no steps stays silent (an empty pattern is silence). A real key or MIDI note ends the ghost chord first (tide_ghost_real, from input_on: the old notes end before the new one starts,
 * so nothing doubles) and the part is the player's until the next PLAY; STOP, the end of AUTO TIDE, and a load or STOP ALL that took the voices end it here.
 * (A classic arp with nothing held gets the stand-in from tide_seq_ghost / tide_seq_chord, which also remember the player's last chord.) */

static int tide_gh_steps(const track_t *t)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN];
    for (i = 0; i < len && i < NSTEP; i++)
        if (t->step[i].time == ST_NOTE && t->step[i].n)
            return 1;
    return 0;
}
static uint32_t tide_gh_gated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate;
    return n;
}
static void tide_gh_end(track_t *t, uint32_t p)          /* the part's gated voices are the ghost chord's (a real note ends it first, tide_ghost_real) */
{
    ground_t *S = ground_of(t);
    uint32_t i;
    if (S)
        S->latch = 0;                                    /* (GROUND: the latch is the ghost chord's, no key's: left on, it plays on, and the key of that same note is taken for its second press, which stops it) */
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate)
            trk_note_off(t, t->v[i].note);
    if (hold_all_keys(t))                                /* (and those of its notes that still wait: for the start limit's next block, or an engine change's fade; voice.c vs_q, xp_note) */
        while (t->nheld)
            trk_note_off(t, t->held[--t->nheld]);
    tide_gh &= (uint8_t)~(1u << p);
}
static void tide_ghost_real(track_t *t)                  /* input_on: a real note is about to start on t */
{
    uint32_t p = trk_index(t);
    if (p >= NSHOWN || (tide_gh & TIDE_GH_IN))
        return;
    if (TIDE_GH_ON(p))
        tide_gh_end(t, p);
    tide_gh |= (uint8_t)(4u << p);
}
static void tide_ghost_stop(void)                        /* seq_stop: the transport stopped (the audio interrupt, or a project load with it off): the ghost chords end at once */
{
    uint32_t p;
    tide_gh &= (uint8_t)~TIDE_GH_AUTO;
    for (p = 0; p < NSHOWN; p++)
        if (TIDE_GH_ON(p))
            tide_gh_end(&trk[p], p);
}
/* tide_gh and the voices are the audio interrupt's too (input_on, seq_stop): it is locked out where they change, for one note at a time (a voice's start is long). In
 * between two notes it finds the chord as far as it is, latched: a key or STOP there ends it (tide_gh_end), and no more of its notes follow */
static void tide_ghost_poll(void)
{
    uint32_t p, i, n, f, on = song.playing && glide_tide_on();
    f = motion_guard();
    tide_gh = (uint8_t)(on ? tide_gh | TIDE_GH_AUTO : tide_gh & ~TIDE_GH_AUTO);
    motion_unguard(f);
    for (p = 0; p < NSHOWN; p++) {
        track_t *t = &trk[p];
        if (TIDE_GH_ON(p)) {
            f = motion_guard();
            if (TIDE_GH_ON(p) && (!on || !tide_gh_gated(t)))   /* STOP, AUTO TIDE ended, or a load took the voices */
                tide_gh_end(t, p);
            motion_unguard(f);
            continue;
        }
        if (!on || TIDE_GH_HAND(p) || !hold_all_keys(t) || t->nheld || t->arp_phys || tide_gh_steps(t) || tide_gh_gated(t))
            continue;
        {
            uint8_t o[CHORD_MAX];
            int32_t r;
            uint16_t mk;
            n = chord_make(t, 60, o, &r, &mk);
            if (n > 4u)
                n = 4u;
            for (i = 0; i < n; i++) {
                f = motion_guard();
                if (i ? !TIDE_GH_ON(p) : TIDE_GH_HAND(p) || !song.playing)
                    n = 0;                               /* (a key or STOP came in between) */
                else {
                    t->arp_phys = (uint8_t)i;            /* (the chord's notes before this one: it joins them) */
                    tide_gh |= TIDE_GH_IN;
                    if (duell_mode == DM_LAYER)
                        lay_input(t, o[i], 100u);        /* (the part's XFADE share rides with the voice) */
                    else
                        input_on(t, o[i], 100u);
                    tide_gh = (uint8_t)((tide_gh & ~TIDE_GH_IN) | 1u << p);
                    t->arp_phys = 0;                     /* (the notes are down no more: a latched chord, which the next key replaces) */
                }
                motion_unguard(f);
            }
        }
    }
}
