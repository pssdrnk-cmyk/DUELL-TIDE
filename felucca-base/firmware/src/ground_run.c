/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* GROUND's ears and its latch (b22; the sound is eng_ground.c). Included by seq.c. Everything here runs in the events stage (core 0, before the parts render) and only writes the part's ground_t,
 * which the render reads. A part whose engine is not GROUND costs one compare a hook.
 *
 *   PLAYS BY ITSELF  while the transport runs (own or external clock) a note starts it. A note of the unit's own (a key, a step of its sequencer) stays latched: it goes on after the key is
 *                    up, until the transport stops, all notes off / a panic / a sound load (trk_all_off), or that key pressed once more. A note that came by MIDI ENDS: after its
 *                    note-off it runs on to the end of the next beat, so a player who leaves a gap before the next note (or a rest of a beat) hears none, and a track muted there
 *                    falls silent here. Both at once: who still holds a note, else the latched one, has the root; the latched key again ends its latch under a MIDI note too. A chord
 *                    let go ends on its lowest note. With NOTES on BOX (core.h notes_box) a key ends like a MIDI note. Without a transport it sounds while the note is held and ends with the sound's RELEASE, as every sound
 *   MUTE             silences it and forgets nothing: the ears, the root and the notes go on unheard (a note played meanwhile is its start or its new root), and with the transport running it
 *                    comes back on the first beat after the unmute. What ends it, ends it muted too
 *   ROOT             the lowest note held on the part, folded into C1..B1 (32.7 .. 61.7 Hz). With none held: on a bar's first beat the pitch class played most below C4 in the bar before
 *                    (a tie: the one it is on, else the lower note); a bar with nothing keeps the root
 *   EARS             every MIDI note-on, whatever its channel (midi_control.c midi_event, beside the DUCK's), and the other part's keys, arp and steps (voice.c trk_note_on_1). The kick is the part's
 *                    SIDECHAIN channel and note; other notes on that channel are other drums, the part's own channel is its own. It only listens: what is played never changes */
static uint8_t gr_midi;                                 /* a MIDI note is on its way to the parts: midi_event has fed the ears already */
static uint16_t midi_owners[NTRK];                      /* (midi_control.c: the MIDI notes held on each part) */
#define GR_LETGO 70u                                    /* blocks (50 ms): notes let go this close together were one chord */
#define GR_LATE 1500u                                   /* samples (34 ms, under the kick's dip) a new MIDI note may come after the beat its forerunner ends on */

static ground_t *ground_of(const track_t *t)            /* the part's state, 0: its engine is not GROUND (or it is on its way in or out) */
{
    uint32_t p = (uint32_t)(t - trk);
    return p < NLIVE && t->engine == ENGI_GROUND && eng_mem_owner[p] == ENGI_GROUND + 1u ? (ground_t *)ENG_MEM(p) : 0;
}

static int ground_midi(const track_t *t)                /* the part holds a MIDI note (LAYER: part 1 holds both parts') */
{
    return midi_owners[t != trk] || (duell_mode == DM_LAYER && midi_owners[0]);
}

static __attribute__((noinline)) void ground_hush(track_t *t, ground_t *S)    /* silent in 40 ms whatever the RELEASE; it still runs (MUTE) */
{
    voice_t *v = &t->v[0];
    t->nmono = 0;
    t->mono_note = 0;
    if (v->active) {
        S->stop = 1;
        v->gate = 0;
        v->stage = v->stage == 4u ? 4u : 3u;
    }
}
static void ground_end(track_t *t, ground_t *S)         /* a stop */
{
    memset(S->held, 0, sizeof S->held);
    S->run = S->latch = S->off = 0;
    ground_hush(t, S);
}

/* the root to n (24..35): the sounding voice glides there (eng_ground.c, and GLIDE when the sound has it) */
static void ground_root(track_t *t, ground_t *S, uint32_t n)
{
    voice_t *v = &t->v[0];
    S->root = (uint8_t)n;
    if (v->active && v->note != n) {
        v->note = (uint8_t)n;
        v->pitch16 = (int32_t)n * 16;
        glide_set(t, v, t->p[P_GLIDE] != 0);
    }
}
static uint32_t ground_low(const ground_t *S)           /* the lowest note held, 128: none */
{
    uint32_t i;
    for (i = 0; i < 128u; i++)
        if (S->held[i >> 5] >> (i & 31u) & 1u)
            break;
    return i;
}

/* a note-on of part t (voice.c trk_note_on_1): 1 = GROUND took it */
static __attribute__((noinline)) int ground_on(track_t *t, uint32_t note, uint32_t vel)
{
    ground_t *S = ground_of(t);
    voice_t *v = &t->v[0];
    int mi;
    if (!S || t->xf_on || t->eng_req != t->engine)
        return 0;                                       /* (an engine switch: the note waits as every note does, trk_note_on_x) */
    mi = ground_midi(t);
    if (in_key) {                                       /* one of the unit's keys (seq.c key_on) */
        if (S->skey == in_key)
            return 1;                                   /* (the rest of the chord of the key that stopped it) */
        if (S->latch && S->run && note == S->last && (mi || ground_low(S) > 127u)) {
            if (mi)
                S->latch = 0;                           /* (the MIDI note goes on without it) */
            else
                ground_end(t, S);
            S->skey = in_key;
            return 1;
        }
    }
    /* whose note: MIDI's as it comes in, or later while a MIDI note is held (a STRUM's next tone, an arp's step, a note that waited for the engine switch) */
    if (gr_midi || (!in_key && mi)) {
        if (!S->mid)
            S->kroot = S->root;                         /* (a latched key's root comes back after it: ground_off) */
        S->mid = 1;
    } else {
        S->latch = !notes_box;                          /* (NOTES on BOX: nothing latches, a key ends as a MIDI note does) */
        S->last = (uint8_t)note;
        S->kroot = (uint8_t)(24u + note % 12u);
    }
    S->off = S->rel = 0;
    S->held[note >> 5] |= 1u << (note & 31u);
    S->vel = (uint8_t)vel;
    S->run = song.playing;
    ground_root(t, S, 24u + ground_low(S) % 12u);
    if (t->p[P_MUTE])
        return 1;                                       /* (heard after the unmute, ground_tick) */
    S->stop = 0;
    if (!v->active || !v->gate)
        trk_note_on_now(t, S->root, vel);
    return 1;
}

static __attribute__((noinline)) int ground_off(track_t *t, uint32_t note)     /* a note-off (voice.c trk_note_off_1): 1 = taken */
{
    ground_t *S = ground_of(t);
    uint32_t n, was;
    if (!S)
        return 0;
    if (note == S->last) {
        S->skey = 0;
        if (!S->run)                                    /* (no transport: a key latches nothing, also with a MIDI note still held) */
            S->latch = 0;
    }
    was = S->held[note >> 5] >> (note & 31u) & 1u;
    S->held[note >> 5] &= ~(1u << (note & 31u));
    n = ground_low(S);
    if (n > 127u && S->latch && S->mid && !ground_midi(t)) {   /* the last MIDI note over a latched one is gone, however (its note-off, the pedal, an arp between two steps): back to the latched root */
        S->mid = 0;
        ground_root(t, S, S->kroot);
    }
    if (!was)
        return 1;
    if (n < 128u) {
        if (!S->rel && !S->latch)
            S->kroot = S->root;
        S->rel = GR_LETGO;
        ground_root(t, S, 24u + n % 12u);
    } else if (!S->run) {
        t->v[0].gate = 0;
        t->v[0].stage = t->v[0].active ? 3 : 0;
        t->nmono = 0;
        t->mono_note = 0;
    } else if (!S->latch) {
        S->off = 3;                                     /* (two beats begin, then it ends: ground_tick) */
        if (S->rel)                                     /* (a chord let go one by one: its last beats stay on its root, not on the last finger's note) */
            ground_root(t, S, S->kroot);
    }
    return 1;
}

static void ground_all_off(track_t *t)                  /* voice.c trk_all_off_1 */
{
    ground_t *S = ground_of(t);
    if (S)
        ground_end(t, S);
}
static void ground_fresh(const track_t *t)              /* a sound load (voice.c lchaos_reset): the drift from its first point, so a sound renders the same at every load */
{
    ground_t *S = ground_of(t);
    if (S)
        memset(&S->ch, 0, sizeof S->ch), S->chacc = S->dx = S->dz = 0;
}

static void ground_band(ground_t *S, uint32_t note)     /* a note of the band: for the root only, it never changes the level or the tone (the owner, 2026-12-22: the kick is the one thing to react to) */
{
    if (note < 60u && S->cnt[note % 12u] < 255u)
        S->cnt[note % 12u]++;
}
static __attribute__((noinline)) void ground_part(const track_t *t, uint32_t note)   /* a note-on of part t that no MIDI note brought: the other part hears it */
{
    uint32_t p;
    for (p = 0; p < NSHOWN; p++) {
        ground_t *S = &trk[p] == t ? 0 : ground_of(&trk[p]);
        if (S && !gr_midi)
            ground_band(S, note);
    }
}
static __attribute__((noinline)) void ground_hear(uint32_t ch, uint32_t note, uint32_t vel)   /* a MIDI note-on, any channel */
{
    uint32_t p;
    for (p = 0; p < NSHOWN; p++) {
        ground_t *S = ground_of(&trk[p]);
        if (!S) {
            if (trk[p].engine == ENGI_ATMOS && eng_mem_owner[p] == ENGI_ATMOS + 1u && ch == sc_midi[2u * p] && (!sc_midi[2u * p + 1u] || note == sc_midi[2u * p + 1u]))
                ((atmos_t *)ENG_MEM(p))->kin = (uint8_t)vel;   /* (ATMOS hears the kick too: eng_atmos.c) */
            continue;
        }
        if (ch == sc_midi[2u * p]) {
            if (!sc_midi[2u * p + 1u] || note == sc_midi[2u * p + 1u]) {
                S->kick = (uint8_t)(vel > S->kick ? vel : S->kick);
                S->kseen |= 1u;
            }
        } else if (ch != midi_pch[p]) {
            ground_band(S, note);
        }
    }
}

static __attribute__((noinline)) void ground_bar(track_t *t, ground_t *S)    /* the bar's first beat: the root of the bar before (once a bar, so not in the fast memory) */
{
    uint32_t i, b = 12u;
    for (i = 0; i < 12u; i++)
        if (S->cnt[i] && (b > 11u || S->cnt[i] > S->cnt[b] || (S->cnt[i] == S->cnt[b] && i + 24u == S->root)))
            b = i;
    memset(S->cnt, 0, sizeof S->cnt);
    if (b < 12u && !S->off && ground_low(S) > 127u)     /* (a MIDI note's gap: the next one brings its own) */
        ground_root(t, S, 24u + b);
}

/* the end of the events stage: the transport's edges, the bar, the clock's beat when no kick is played */
static __attribute__((noinline)) void ground_tick(void)
{
    uint32_t p;
    for (p = 0; p < NSHOWN; p++) {
        track_t *t = &trk[p];
        voice_t *v = &t->v[0];
        ground_t *S;
        uint32_t on, beat;
        if (t->engine != ENGI_GROUND || !(S = ground_of(t)))
            continue;
        on = song.playing && clk_pos != CLK_START;
        if (S->was && !song.playing)
            ground_end(t, S);
        if (S->was != song.playing) {
            S->was = song.playing;
            S->kseen = S->kick != 0;
            S->clk = 255;
        }
        if (S->rel)
            S->rel--;
        if (notes_box && S->latch) {                    /* (NOTES turned to BOX: what was latched ends with the next beat) */
            S->latch = 0;
            if (S->run && ground_low(S) > 127u)
                S->off = 3;
        }
        if (t->p[P_MUTE] && v->active && !S->stop)
            ground_hush(t, S);
        if (song.playing && (v->gate || (S->held[0] | S->held[1] | S->held[2] | S->held[3])))
            S->run = 1;                                 /* (PLAY pressed over a held note: it goes on too) */
        beat = on && S->clk != clk_step && !(clk_step & 3u);
        if (beat && !clk_step)
            ground_bar(t, S);
        if (on)
            S->clk = (uint8_t)clk_step;
        if (beat && !S->kseen)
            S->kick = 100;
        if (beat && S->off > 1u)
            S->off--;
        if (S->off == 1u && clk_pos > GR_LATE)          /* no new MIDI note in time: over, as at a stop */
            ground_end(t, S);
        if (beat && S->run && S->off != 1u && !t->p[P_MUTE] && !t->xf_on && (!v->active || !v->gate)) {   /* unmuted, or its voice was taken (the CPU guard): it goes on at this beat, under the kick */
            S->stop = 0;
            trk_note_on_now(t, S->root, S->vel);
        }
    }
}
