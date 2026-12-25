/* SPDX-License-Identifier: GPL-3.0-only */
/* DUELL 0.2.9: HOLD (P_AHOLD) has three values, OFF / ARP / ALL. ALL latches the keys (and MIDI IN) even with the arp off:
 * the chord keeps sounding after the keys are up, the next chord replaces it, HOLD off / ARP releases it, STOP ALL clears it.
 * 1 (ARP) is exactly the old ON. */
#include <assert.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static uint32_t gated(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].gate != 0;
    return n;
}
static int gated_note(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].gate && t->v[i].note == note)
            return 1;
    return 0;
}
static void reset(track_t *t, int arp, int hold)
{
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    kb_prev = 0;
    fm1_in.notes = 0;
    host_preset(t, 0, 0);                          /* ANALOG, POLY */
    t->engine = t->eng_req = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = (int16_t)arp;                  /* UP when on */
    t->p[P_AOCT] = 1;
    t->p[P_KTRK] = 0;
    t->p[P_TRANS] = 0;
    t->p[P_AHOLD] = (int16_t)hold;
    events_block(CTL);                             /* (the ISR sees both) */
}
static void keys(uint32_t mask)
{
    fm1_in.notes = mask;
    keyboard_block();
    vs_block();                                    /* (item 148: the start limit, 2 voices a block: the rest of a chord a block later) */
}

static int bad;
static void check(const char *what, int ok)
{
    printf("hold: %-120s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static int held_note(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return 1;
    return 0;
}
static void blocks(uint32_t n)
{
    static int32_t o[2 * CTL];
    while (n--)
        mix_block(o, CTL);
}

/* HOLD (ARP, ALL) goes off while some of the latched chord's keys are still down: the arp keeps those, the let-go ones leave it, and with the last key up it is silent */
static void hold_off_under_keys(void)
{
    track_t *t = &trk[0];
    uint32_t b, c, hold, tgt, hk;
    for (hold = 1; hold < 3u; hold++)
        for (tgt = 0; tgt < 2u; tgt++) {
            char w[160];
            reset(t, 1, (int)hold);
            t->p[P_ATGT] = (int16_t)tgt;           /* 1: ARP TARGET OSC A, the keys' own voices sound */
            b = kb_map(t, 4);
            c = kb_map(t, 7);
            keys((1u << 0) | (1u << 4) | (1u << 7));
            keys((1u << 4) | (1u << 7));
            blocks(200);
            hk = held_key[0][1];
            t->p[P_AHOLD] = 0;
            blocks(1);
            snprintf(w, sizeof w, "HOLD %s off%s, two of three keys down: the arp keeps those two, as their keys", hold == 1u ? "ARP" : "ALL", tgt ? ", ARP TARGET" : "");
            check(w, t->nheld == 2 && held_note(t, b) && held_note(t, c) && held_key[0][0] == hk && (!tgt || (gated(t) == 2 && gated_note(t, b) && gated_note(t, c))));
            keys(1u << 7);
            blocks(200);
            check("  .. one of them let go: the arp goes on with the last", t->nheld == 1 && held_note(t, c));
            keys(0);
            blocks(2000);
            check("  .. the last key up: the arp is empty and nothing sounds", t->nheld == 0 && t->arp_phys == 0 && gated(t) == 0);
        }
    /* the same with MIDI notes */
    reset(t, 1, 1);
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 0, 67, 100);
    midi_event(0x80, 0, 60, 0);
    blocks(200);
    t->p[P_AHOLD] = 0;
    blocks(1);
    check("HOLD off with one of two MIDI notes down: the arp keeps that one", t->nheld == 1 && held_note(t, 67));
    midi_event(0x80, 0, 67, 0);
    blocks(2000);
    check("  .. its note-off empties the arp", t->nheld == 0 && gated(t) == 0);
    /* ARP SEQ, recording: a latched note struck again goes straight to the voices; HOLD off while it is down must not leave it with the arp */
    reset(t, AM_SEQ_ID, 1);
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 0, 67, 100);
    song.rec = 1;
    transport_req = 1;
    blocks(20);
    midi_event(0x80, 0, 67, 0);
    midi_event(0x90, 0, 67, 100);
    blocks(20);
    t->p[P_AHOLD] = 0;
    blocks(1);
    midi_event(0x80, 0, 67, 0);
    midi_event(0x80, 0, 60, 0);
    blocks(2000);
    check("HOLD off while an ARP SEQ part records, a latched note struck again: every note up, the arp is empty", t->nheld == 0 && gated(t) == 0);
    transport_req = 2;
    blocks(4);
    /* a key the arp never counted (down before the arp was on) must not make a held one fall out of it */
    reset(t, 0, 0);
    keys(1u << 0);
    t->p[P_AMODE] = 1;
    blocks(10);
    keys((1u << 0) | (1u << 7));
    keys(1u << 7);
    blocks(200);
    check("HOLD off all the time, a key from before the arp let go: the arp plays the key still down", t->nheld == 1 && held_note(t, kb_map(t, 7)));
    keys(0);
}

/* PLAY runs a pattern whose first step has the pitch a key or a MIDI note holds: the held note sounds on through the step's end, by its GATE, the next step or a SLIDE out
 * of it, and ends with its own release */
static void step_under_held_note(void)
{
    static const char *const VN[] = {"POLY", "MONO", "LEGATO"};
    static const uint8_t VM[] = {V_POLY, V_MONO, V_LEGATO};
    track_t *t = &trk[0];
    uint32_t v, how, src, i, on, a;
    for (v = 0; v < 3u; v++)
        for (src = 0; src < 2u; src++)
            for (how = 0; how < 3u; how++) {
                static const char *const HW[] = {"alone", "with a TIE after it", "with a SLIDE into another"};
                char w[160];
                reset(t, 0, 0);
                t->p[P_VOICE] = VM[v];
                a = kb_map(t, 4);
                memset(t->step, 0, sizeof t->step);
                t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)a; t->step[0].vel = 90;
                if (how == 1u)
                    t->step[1].time = ST_TIE;
                if (how == 2u) {
                    t->step[0].flags = SF_SLIDE;
                    t->step[1] = t->step[0];
                    t->step[1].note[0] = (uint8_t)(a + 5u);
                    t->step[1].flags = 0;
                }
                if (src)
                    midi_event(0x90, 0, a, 100);
                else
                    keys(1u << 4);
                transport_req = 1;
                blocks(700);                       /* (past the first steps, before the pattern's second pass) */
                on = gated_note(t, a);
                snprintf(w, sizeof w, "%s, %s held on a step's pitch (the step %s): it sounds on after the step", VN[v], src ? "a MIDI note" : "a key", HW[how]);
                check(w, (int)on);
                transport_req = 2;
                blocks(4);
                on = gated_note(t, a);
                if (src)
                    midi_event(0x80, 0, a, 0);
                else
                    keys(0);
                check("  .. after STOP too, and its release ends it", on && !gated(t) && !midi_owners[0]);
            }
    /* HOLD ALL's latched chord: as a held key, until HOLD goes off */
    reset(t, 0, 2);
    a = kb_map(t, 4);
    memset(t->step, 0, sizeof t->step);
    t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)a; t->step[0].vel = 90;
    keys((1u << 4) | (1u << 7));
    keys(0);
    transport_req = 1;
    blocks(700);
    check("HOLD ALL's chord with a step on one of its notes: the chord sounds on whole", gated(t) == 2 && gated_note(t, a) && gated_note(t, kb_map(t, 7)));
    transport_req = 2;
    blocks(4);
    t->p[P_AHOLD] = 0;
    blocks(4);
    check("  .. HOLD off ends it", !gated(t));
    /* LAYER: part 2's copy of a MIDI note is as held as part 1's; with SPLIT, a note part 1 plays alone holds nothing on part 2 */
    for (i = 0; i < 2u; i++) {
        track_t *t2 = &trk[1];
        reset(t2, 0, 0);
        duell_mode = duell_mode_req = DM_LAYER;
        song.both = 1;
        mix_split = i ? 61u : 0u;                  /* (the split at C4: 60 and up is part 2's) */
        memset(t2->step, 0, sizeof t2->step);
        t2->step[0].time = ST_NOTE; t2->step[0].n = 1; t2->step[0].note[0] = 48; t2->step[0].vel = 90;
        midi_event(0x90, 0, 48, 100);
        transport_req = 1;
        blocks(700);
        check(i ? "LAYER with SPLIT, a MIDI note part 1 plays alone: part 2's step on that pitch ends as written" : "LAYER, part 2's step on a held MIDI note's pitch: part 2's copy sounds on", gated_note(&trk[0], 48) && gated_note(t2, 48) == !i);
        transport_req = 2;
        blocks(4);
        midi_event(0x80, 0, 48, 0);
        check("  .. the note-off ends it on both parts", !gated(&trk[0]) && !gated(t2));
    }
    mix_split = 0;
    song.both = 0;
    duell_mode = duell_mode_req = DM_STEREO;
    /* let go inside the step, or tapped over it: nothing is left */
    for (i = 0; i < 2u; i++) {
        reset(t, 0, 0);
        a = kb_map(t, 4);
        memset(t->step, 0, sizeof t->step);
        t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)a; t->step[0].vel = 90;
        if (!i)
            keys(1u << 4);
        transport_req = 1;
        blocks(20);
        keys(1u << 4);
        blocks(4);
        keys(0);
        blocks(300);
        check(i ? "a key tapped over the sounding step: nothing is left" : "the held key let go inside the step: nothing is left", !gated(t));
        transport_req = 2;
        blocks(4);
    }
}

/* one voice (MONO, LEGATO, UNISON), several notes held, the pattern's first step on one of them: the step sounds, then the note PRIO asks for is back, and the held notes keep the
 * order they were pressed in (each one let go gives the one before it) */
static uint32_t one_note(const track_t *t)          /* the pitch of the gated voices, 0 none, 255 more than one pitch */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate)
            n = !n || n == t->v[i].note ? t->v[i].note : 255u;
    return n;
}
static void held_add(uint32_t src, uint32_t *mask, uint32_t k)
{
    if (src)
        midi_event(0x90, 0, kb_map(&trk[0], k), 100);
    else
        keys(*mask |= 1u << k);
    blocks(20);
}
static void held_del(uint32_t src, uint32_t *mask, uint32_t k)
{
    if (src)
        midi_event(0x80, 0, kb_map(&trk[0], k), 0);
    else
        keys(*mask &= ~(1u << k));
    blocks(4);
}
static void step_under_held_notes_one_voice(void)
{
    static const char *const VN[] = {"MONO", "LEGATO", "UNISON"};
    static const uint8_t VM[] = {V_MONO, V_LEGATO, V_UNISON};
    static const char *const HW[] = {"alone", "with a TIE after it", "with a SLIDE into another", "in four RATCH parts"};
    static const uint8_t K[3] = {4, 9, 7};          /* pressed in this order; the step has the pitch of K[on] */
    track_t *t = &trk[0];
    uint32_t v, src, how, on, i, mask, ok, n[3];
    char w[200];
    for (v = 0; v < 3u; v++)
        for (src = 0; src < 2u; src++)
            for (how = 0; how < 4u; how++)
                for (on = 0; on < 3u; on++) {
                    reset(t, 0, 0);
                    t->p[P_VOICE] = VM[v];
                    t->p[P_PRIO] = 0;
                    for (i = 0; i < 3u; i++)
                        n[i] = kb_map(t, K[i]);
                    memset(t->step, 0, sizeof t->step);
                    t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)n[on]; t->step[0].vel = 90;
                    if (how == 1u)
                        t->step[1].time = ST_TIE;
                    if (how == 2u) {
                        t->step[0].flags = SF_SLIDE;
                        t->step[1] = t->step[0];
                        t->step[1].note[0] = (uint8_t)(n[1] + 5u);
                        t->step[1].flags = 0;
                    }
                    if (how == 3u)
                        step_set_ratchet(&t->step[0], 4);
                    mask = 0;
                    for (i = 0; i < 3u; i++)
                        held_add(src, &mask, K[i]);
                    ok = one_note(t) == n[2];
                    transport_req = 1;
                    blocks(20);
                    ok &= one_note(t) == n[on];
                    blocks(680);
                    ok &= one_note(t) == n[2];
                    transport_req = 2;
                    blocks(4);
                    ok &= one_note(t) == n[2];
                    snprintf(w, sizeof w, "%s, three %s held, a step on the %s (%s): it sounds, then the one pressed last again", VN[v], src ? "MIDI notes" : "keys", on == 0u ? "first" : on == 1u ? "second" : "last", HW[how]);
                    check(w, (int)ok);
                    held_del(src, &mask, K[2]);
                    ok = one_note(t) == n[1];
                    held_del(src, &mask, K[1]);
                    ok &= one_note(t) == n[0];
                    held_del(src, &mask, K[0]);
                    check("  .. let go one by one: each time the one pressed before it, then silence", (int)ok && !gated(t) && !t->nmono);
                }
    /* PRIO LOW / HIGH: the order does not count, the lowest / highest held note sounds before, through and after the step */
    for (v = 1; v < 3u; v++)
        for (on = 0; on < 3u; on++) {
            uint32_t want = v == 1u ? 0u : 1u;      /* (K[0] is the lowest, K[1] the highest) */
            reset(t, 0, 0);
            t->p[P_VOICE] = V_MONO;
            t->p[P_PRIO] = (int16_t)v;
            for (i = 0; i < 3u; i++)
                n[i] = kb_map(t, K[i]);
            memset(t->step, 0, sizeof t->step);
            t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)n[on]; t->step[0].vel = 90;
            mask = 0;
            for (i = 0; i < 3u; i++)
                held_add(0, &mask, K[i]);
            ok = one_note(t) == n[want];
            transport_req = 1;
            blocks(20);
            ok &= one_note(t) == n[want];
            blocks(680);
            ok &= one_note(t) == n[want];
            transport_req = 2;
            blocks(4);
            snprintf(w, sizeof w, "MONO, PRIO %s, three keys held, a step on the %s: the %s sounds on", v == 1u ? "LOW" : "HIGH", on == 0u ? "first" : on == 1u ? "second" : "last", v == 1u ? "lowest" : "highest");
            check(w, (int)ok && one_note(t) == n[want]);
            for (i = 0; i < 3u; i++)
                held_del(0, &mask, K[i]);
            check("  .. all up: silence", !gated(t) && !t->nmono);
        }
    /* the keys change while the step sounds: what was pressed last when it ends */
    for (i = 0; i < 3u; i++) {
        uint32_t a, b, c;
        reset(t, 0, 0);
        t->p[P_VOICE] = V_MONO;
        t->p[P_PRIO] = 0;
        t->p[P_SGATE] = 120;
        a = kb_map(t, 4); b = kb_map(t, 9); c = kb_map(t, 7);
        memset(t->step, 0, sizeof t->step);
        t->step[0].time = ST_NOTE; t->step[0].n = 1; t->step[0].note[0] = (uint8_t)a; t->step[0].vel = 90;
        mask = 0;
        held_add(0, &mask, 4);
        held_add(0, &mask, 9);
        transport_req = 1;
        blocks(20);
        ok = one_note(t) == a;
        if (i == 0u) {                              /* the step's own key let go and pressed again: it is the last one now */
            held_del(0, &mask, 4);
            held_add(0, &mask, 4);
        } else if (i == 1u)                         /* a third key */
            held_add(0, &mask, 7);
        else                                        /* the other key let go */
            held_del(0, &mask, 9);
        blocks(600);
        ok &= one_note(t) == (i == 1u ? c : a);
        check(i == 0u ? "MONO, two keys held, the step's own key struck again while the step sounds: it is the last one and sounds on" :
              i == 1u ? "MONO, two keys held, a third one struck while the step sounds: the third sounds on" : "MONO, two keys held, the last one let go while the step sounds: the step's key sounds on", (int)ok);
        transport_req = 2;
        blocks(4);
        if (i == 0u) {
            held_del(0, &mask, 4);
            ok = one_note(t) == b;
            held_del(0, &mask, 9);
        } else if (i == 1u) {
            held_del(0, &mask, 7);
            ok = one_note(t) == b;
            held_del(0, &mask, 9);
            ok &= one_note(t) == a;
            held_del(0, &mask, 4);
        } else {
            ok = 1;
            held_del(0, &mask, 4);
        }
        check("  .. let go one by one: each time the one pressed before it, then silence", (int)ok && !gated(t) && !t->nmono);
    }
}

/* MONO strikes every step (voice.c trk_note_on_x), as POLY does: also a step on the pitch a held note sounds. LEGATO strikes only from silence, so under a held note no step,
 * whatever its pitch */
static uint32_t strikes(track_t *t, uint32_t n)     /* how many attacks start in n blocks */
{
    uint32_t i, k = 0, was[NVOICE] = {0};
    while (n--) {
        blocks(1);
        for (i = 0; i < NVOICE; i++) {
            uint32_t st = t->v[i].active && t->v[i].gate ? t->v[i].stage : 0u;
            k += st == 1u && was[i] != 1u;
            was[i] = st;
        }
    }
    return k;
}
static void step_strikes_under_held_note(void)
{
    static const char *const VN[] = {"POLY", "MONO", "LEGATO"};
    static const uint8_t VM[] = {V_POLY, V_MONO, V_LEGATO};
    static const char *const SN[] = {"no key", "a key on the steps' pitch", "a MIDI note on the steps' pitch", "HOLD ALL's chord with the steps' pitch", "a key on another pitch"};
    track_t *t = &trk[0];
    uint32_t v, src, rat, i, a, n, want;
    char w[200];
    for (v = 0; v < 3u; v++)
        for (rat = 1; rat < 3u; rat++)
            for (src = 0; src < 5u; src++) {
                reset(t, 0, src == 3u ? 2 : 0);
                t->p[P_VOICE] = VM[v];
                t->p[P_PRIO] = 0;
                t->p[P_ATK] = 0; t->p[P_DEC] = 40; t->p[P_SUS] = 0; t->p[P_REL] = 20;
                t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 64;
                a = kb_map(t, 4);
                memset(t->step, 0, sizeof t->step);
                for (i = 0; i < 16u; i += 2u) {
                    t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = (uint8_t)a; t->step[i].vel = 90;
                    step_set_ratchet(&t->step[i], rat);
                }
                if (src == 2u)
                    midi_event(0x90, 0, a, 100);
                else if (src)
                    keys(src == 4u ? 1u << 9 : 1u << 4);
                if (src == 3u)
                    keys(0);
                blocks(400);
                transport_req = 1;
                n = strikes(t, 2720);              /* (the 16 steps of a bar, short of the next one) */
                want = v == 2u && src ? 0u : 8u * rat;
                snprintf(w, sizeof w, "%s, 8 steps on one pitch%s under %s: %u attacks", VN[v], rat > 1u ? ", RATCH x2," : "", SN[src], (unsigned)want);
                if (n != want)
                    printf("hold: (%u attacks)\n", (unsigned)n);
                check(w, n == want);
                transport_req = 2;
                blocks(4);
                check("  .. after STOP the held note is there, or silence", src ? gated(t) == 1 && gated_note(t, src == 4u ? kb_map(t, 9) : a) : !gated(t));
                if (src == 2u)
                    midi_event(0x80, 0, a, 0);
                keys(0);
                t->p[P_AHOLD] = 0;
                blocks(4);
                check("  .. let go: silence", !gated(t) && !t->nmono);
            }
    /* the arp's own note is no held one: a step on its pitch strikes nothing while it sounds */
    reset(t, 1, 0);
    t->p[P_VOICE] = V_MONO;
    t->p[P_ATK] = 0; t->p[P_DEC] = 40; t->p[P_SUS] = 0;
    t->p[P_ARATE] = 0; t->p[P_AGATE] = 127; t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 64;
    memset(t->step, 0, sizeof t->step);
    t->step[5].time = ST_NOTE; t->step[5].n = 1; t->step[5].note[0] = (uint8_t)kb_map(t, 4); t->step[5].vel = 90;
    transport_req = 1;
    blocks(4);
    keys(1u << 4);
    n = strikes(t, 900);                           /* (the arp's first note, a quarter long from the second beat on, and the sixth step in it) */
    check("MONO, the arp on, a step on the pitch its note sounds: the arp's attack alone", n == 1u && t->arp_note == kb_map(t, 4));
    transport_req = 2;
    keys(0);
    blocks(400);
    /* PRIO HIGH: the held note that wins sounds on, a step below it stays unheard and strikes nothing; a chord step with the held pitch strikes it once */
    for (i = 0; i < 2u; i++) {
        reset(t, 0, 0);
        t->p[P_VOICE] = V_MONO;
        t->p[P_PRIO] = 2;
        t->p[P_ATK] = 0; t->p[P_DEC] = 40; t->p[P_SUS] = 0;
        t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 64;
        a = kb_map(t, 9);
        memset(t->step, 0, sizeof t->step);
        t->step[0].time = ST_NOTE; t->step[0].n = (uint8_t)(1u + i); t->step[0].note[0] = (uint8_t)(a - 5u); t->step[0].note[1] = (uint8_t)a; t->step[0].vel = 90;
        keys(1u << 9);
        blocks(400);
        transport_req = 1;
        n = strikes(t, 700);
        check(i ? "MONO, PRIO HIGH, a step of the held note and a lower one: one attack" : "MONO, PRIO HIGH, a step below the held note: no attack", n == i && one_note(t) == a);
        transport_req = 2;
        keys(0);
        blocks(4);
    }
}

/* one voice, held keys on pitches the pattern never plays: chord steps that SLIDE into each other and share pitches must not push the held notes out of the 8 places */
static void slid_chords_over_held_keys(void)
{
    static const char *const VN[] = {"POLY", "MONO", "LEGATO", "UNISON"};
    track_t *t = &trk[0];
    uint32_t v, i, j, many;
    char w[160];
    for (v = V_MONO; v <= V_UNISON; v++)
        for (many = 0; many < 2u; many++) {        /* one key under 4-note steps, three keys under 3-note steps */
            uint32_t m = many ? 3u : 4u;
            reset(t, 0, 0);
            t->p[P_VOICE] = (int16_t)v;
            t->p[P_PRIO] = 0;
            t->p[P_SUS] = 60; t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 64;
            memset(t->step, 0, sizeof t->step);
            for (i = 0; i < 2u; i++) {
                t->step[i].time = ST_NOTE; t->step[i].n = (uint8_t)m; t->step[i].vel = 90; t->step[i].flags = i ? 0 : SF_SLIDE;
                for (j = 0; j < m; j++)
                    t->step[i].note[j] = (uint8_t)(70u + 2u * j + (i && j == m - 1u ? 1u : 0u));   /* (the last tone alone differs) */
            }
            keys(1u << 2);
            if (many) {
                keys(1u << 2 | 1u << 4);
                keys(1u << 2 | 1u << 4 | 1u << 6);
            }
            blocks(100);
            transport_req = 1;
            blocks(700);
            snprintf(w, sizeof w, "%s, %s: after the steps the key pressed last sounds", VN[v], many ? "three keys held, 3-note steps slid" : "a key held, 4-note steps slid");
            check(w, gated(t) && one_note(t) == kb_map(t, many ? 6u : 2u));
            transport_req = 2;
            blocks(4);
            if (many) {
                keys(1u << 2);
                blocks(10);
                check("  .. the two later keys let go: the first one sounds", gated(t) && one_note(t) == kb_map(t, 2));
            }
            keys(0);
            blocks(4);
            check("  .. let go: silence", !gated(t) && !t->nmono);
        }
}

/* LAYER: a MIDI note holds a step's pitch on a part when that part sounds it, whatever SPLIT and REC say of the pitch: the tones of a chord on the other side of the split, a note
 * the scale moved there, a note played while a part records */
static void layer_reset(uint32_t split)
{
    uint32_t p;
    reset(&trk[0], 0, 0);
    for (p = 0; p < 2u; p++) {
        track_t *t = &trk[p];
        t->p[P_VOICE] = V_POLY; t->p[P_AMODE] = 0; t->p[P_AHOLD] = 0; t->p[P_CHRD] = 0; t->p[P_TRANS] = 0; t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SGATE] = 64; XV(t, X_STRUM) = 0;
        memset(t->step, 0, sizeof t->step);
    }
    duell_mode = duell_mode_req = DM_LAYER;
    song.both = 1;
    mix_split = (uint8_t)split;
    mix_xf = 0;
}
static void step_at(track_t *t, uint32_t i, uint32_t note)
{
    t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = (uint8_t)note; t->step[i].vel = 90;
}
static void step_under_layer_notes(void)
{
    track_t *t = &trk[0], *t2 = &trk[1];
    uint32_t i, ok, g;
    /* a chord across the split */
    for (i = 0; i < 2u; i++) {
        layer_reset(61);
        t->p[P_CHRD] = CH_MIN7;
        step_at(t, 0, 67);
        if (i)
            midi_event(0x90, 0, 57, 100);
        else
            keys(1u << 4);
        blocks(20);
        ok = gated_note(t, 57) && gated_note(t, 67) && !gated(t2);
        transport_req = 1;
        blocks(700);
        check(i ? "LAYER with SPLIT, a MIDI chord of part 1 past the split, part 1's step on such a tone: the tone sounds on" : "LAYER with SPLIT, a key's chord of part 1 past the split, part 1's step on such a tone: the tone sounds on",
              (int)ok && gated_note(t, 67) && gated(t) == 4u);
        transport_req = 2;
        blocks(4);
        if (i)
            midi_event(0x80, 0, 57, 0);
        else
            keys(0);
        check("  .. its release ends the chord", !gated(t) && !gated(t2));
    }
    /* a note the scale moves across the split: 61 is part 2's, it plays 60 */
    layer_reset(62);
    scale_g = 1; root_g = 0; offscale_g = OS_SNAP;
    step_at(t2, 0, 60);
    midi_event(0x90, 0, 61, 100);
    ok = gated_note(t2, 60) && !gated(t);
    transport_req = 1;
    blocks(700);
    check("LAYER with SPLIT, a MIDI note of part 2 the scale moves below the split, part 2's step there: the note sounds on", (int)ok && gated_note(t2, 60));
    transport_req = 2;
    blocks(4);
    midi_event(0x80, 0, 61, 0);
    check("  .. the note-off ends it", !gated(t) && !gated(t2));
    scale_g = 0;
    /* REC on part 1 alone: part 2 does not get the note, also when REC goes off under it */
    layer_reset(0);
    step_at(t2, 8, 60);
    song.rec = 1;
    transport_req = 1;
    blocks(100);
    midi_event(0x90, 0, 60, 100);
    blocks(100);
    ok = gated_note(t, 60) && !gated(t2);
    song.rec = 0;
    for (i = g = 0; i < 2600u; i++) {
        blocks(1);
        g += (uint32_t)gated_note(t2, 60);
    }
    printf("hold: part 2 gated in %u of 2600 blocks\n", g);
    check("LAYER, a MIDI note recorded into part 1 alone, still held when REC goes off: part 2's step on it ends as written", ok && gated_note(t, 60) && g > 40u && g < 200u);
    transport_req = 2;
    blocks(4);
    midi_event(0x80, 0, 60, 0);
    check("  .. the note-off ends it on part 1", !gated(t) && !gated(t2));
    /* .. and part 2's copy stays its own when part 1 is armed under it */
    layer_reset(0);
    step_at(t2, 0, 60);
    midi_event(0x90, 0, 60, 100);
    ok = gated_note(t, 60) && gated_note(t2, 60);
    song.rec = 1;
    transport_req = 1;
    blocks(700);
    check("LAYER, part 1 armed for REC under a held MIDI note, part 2's step on it: part 2's copy sounds on", ok && gated_note(t2, 60));
    song.rec = 0;
    transport_req = 2;
    blocks(4);
    midi_event(0x80, 0, 60, 0);
    check("  .. the note-off ends it on both parts", !gated(t) && !gated(t2));
    /* a new sound on part 2 ends its copy: the note holds nothing there any more */
    layer_reset(0);
    step_at(t2, 0, 60);
    midi_event(0x90, 0, 60, 100);
    panic_req |= 2u;
    blocks(4);
    ok = gated_note(t, 60) && !gated(t2);
    transport_req = 1;
    blocks(20);
    ok &= gated_note(t2, 60);
    blocks(680);
    check("LAYER, a new sound on part 2 under a held MIDI note, part 2's step on it: the step ends as written", ok && gated_note(t, 60) && !gated(t2));
    transport_req = 2;
    blocks(4);
    midi_event(0x80, 0, 60, 0);
    check("  .. the note-off ends it on part 1", !gated(t) && !gated(t2) && !midi_owners[0] && !midi_owners[1]);
    mix_split = 0;
    song.both = 0;
    duell_mode = duell_mode_req = DM_STEREO;
}

int main(void)
{
    track_t *t = &trk[0];
    uint32_t a, b, c, d, i;
    host_tracks_init();
    hold_off_under_keys();
    step_under_held_note();
    step_under_held_notes_one_voice();
    step_strikes_under_held_note();
    slid_chords_over_held_keys();
    step_under_layer_notes();

    /* the parameter: three words, 0 / 1 as before */
    assert(TP[P_AHOLD].max == 2 && TP[P_AHOLD].def == 0);
    assert(!strcmp(TP[P_AHOLD].names[0], "OFF") && !strcmp(TP[P_AHOLD].names[1], "ARP") && !strcmp(TP[P_AHOLD].names[2], "ALL"));

    /* ALL, arp off: a chord latches and sounds after the keys are up */
    reset(t, 0, 2);
    a = kb_map(t, 0); b = kb_map(t, 4); c = kb_map(t, 7); d = kb_map(t, 9);
    keys((1u << 0) | (1u << 4) | (1u << 7));
    assert(gated(t) == 3 && gated_note(t, a) && gated_note(t, b) && gated_note(t, c));
    keys(0);
    for (i = 0; i < 4; i++)
        events_block(CTL);
    assert(gated(t) == 3 && gated_note(t, a) && gated_note(t, b) && gated_note(t, c));   /* held, not retriggered, not released */
    assert(t->nheld == 3 && t->arp_phys == 0);
    /* the next chord (first key down with none held) replaces it */
    keys(1u << 9);
    assert(gated(t) == 1 && gated_note(t, d) && !gated_note(t, a));
    keys((1u << 9) | (1u << 0));                   /* a second key while one is down adds to the chord */
    assert(gated(t) == 2 && gated_note(t, d) && gated_note(t, a));
    keys(0);
    assert(gated(t) == 2 && t->nheld == 2);
    /* MIDI IN is the same path */
    input_on(t, 72, 100);
    assert(gated(t) == 1 && gated_note(t, 72));
    input_off(t, 72);
    assert(gated(t) == 1 && gated_note(t, 72));
    /* HOLD OFF releases (normal release: the gate goes) */
    t->p[P_AHOLD] = 0;
    events_block(CTL);
    assert(gated(t) == 0 && t->nheld == 0);
    /* ... and so does ARP with the arp off */
    t->p[P_AHOLD] = 2;
    events_block(CTL);
    keys(1u << 0);
    keys(0);
    assert(gated(t) == 1);
    t->p[P_AHOLD] = 1;
    events_block(CTL);
    assert(gated(t) == 0 && t->nheld == 0);

    /* ALL turned on with a key already down: its release still ends it (nothing sticks) */
    reset(t, 0, 0);
    keys(1u << 0);
    t->p[P_AHOLD] = 2;
    events_block(CTL);
    keys(0);
    assert(gated(t) == 0);

    /* arp ON + ALL: the chord is held as with ARP, turning the arp off keeps it as sounding voices, on again hands it back */
    reset(t, 1, 2);
    keys((1u << 0) | (1u << 4));
    keys(0);
    assert(t->nheld == 2 && t->arp_phys == 0);
    arp_tick(t, div_samples((uint32_t)t->p[P_ARATE]));
    assert(t->arp_note == a && gated(t) == 1);
    keys(1u << 7);                                 /* a new chord replaces it */
    assert(t->nheld == 1 && t->held[0] == c);
    t->p[P_AMODE] = 0;                             /* arp off: ALL must not drop the latch */
    events_block(CTL);
    assert(t->nheld == 1 && gated(t) == 1 && gated_note(t, c));
    t->p[P_AMODE] = 1;                             /* arp on: the arp plays it, the plain voice ends */
    events_block(CTL);
    assert(t->nheld == 1);
    arp_tick(t, div_samples((uint32_t)t->p[P_ARATE]) + 1u);   /* (b8 DRIFT: the step is the exact 5512.5 samples, a sample more than div_samples) */
    assert(gated(t) == 1 && t->arp_note == c);

    /* ARP (1) with the arp off: no latch, as before; with the arp on: the old latch, dropped when the arp goes off */
    reset(t, 0, 1);
    keys(1u << 0);
    assert(gated(t) == 1);
    keys(0);
    assert(gated(t) == 0 && t->nheld == 0);
    reset(t, 1, 1);
    keys((1u << 0) | (1u << 4));
    keys(0);
    assert(t->nheld == 2);
    t->p[P_AMODE] = 0;
    events_block(CTL);
    assert(t->nheld == 0 && gated(t) == 0);

    /* two parts: one drones, the other is played (DUEL) */
    reset(t, 0, 2);
    trk[1].p[P_AHOLD] = 0;
    input_on(t, 60, 100);
    input_off(t, 60);
    input_on(&trk[1], 64, 100);
    input_off(&trk[1], 64);
    assert(gated(t) == 1 && gated(&trk[1]) == 0);

    /* STOP ALL clears the latch and the voices */
    reset(t, 0, 2);
    keys((1u << 0) | (1u << 4));
    keys(0);
    assert(gated(t) == 2);
    transport_req = 4;
    events_block(CTL);
    assert(t->nheld == 0 && t->arp_phys == 0);
    for (i = 0; i < 8; i++)
        events_block(CTL);
    assert(gated(t) == 0);
    keys(1u << 7);                                 /* and the next chord starts clean */
    assert(gated(t) == 1);

    puts("hold: OFF / ARP / ALL: latch with the arp off, replace, release, arp on + ALL, two parts, STOP ALL, old ARP as before ok");
    return bad != 0;
}
