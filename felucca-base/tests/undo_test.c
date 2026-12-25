/* SPDX-License-Identifier: GPL-3.0-only */
/* UNDO brings the whole sound back (ui.c load_begin, edit_undo_take, undo_swap; ui_tools.c tl_undo_take): the 127 ids and the extension slots past them (ext.h: SUB,
 * CYCLE, the TWIN filter's depths, SPECTRAL, STRUM, the LFO LEVELs, the DEST cards, DISTANCE), the engine, the number and the name, the FM6 patch and its SLOT, the steps.
 *   pairs    all factory sounds, each with the next one: load A, load B, undo = A, undo again = B, on both parts in SPLIT, STEREO and LAYER; once as loaded (End B too: as A's
 *            load made it), once with one slot of A turned before B is loaded: A comes back with the turn, with its arp and its chord keys (a load sets
 *            them). The mixer and the pattern settings stay as they are (param_kept)
 *   saved    a saved sound with every slot off its default: loaded, another one loaded, undo, redo
 *   paths    an ENGINE change, a sound and a pattern load in a row, KEEP, an FM6 operator edit, INIT, a patch the editor sends right after a load: a slot turned since
 *            comes back in each
 *   stay     what a load leaves alone the undo leaves alone: DISTANCE after a program change of a factory sound, the arp (its settings, the notes it plays) with MODULES
 *            ARP on KEEPS RUNNING; two program changes in a row on a part with a ducker of its own are one row
 *   play     undone while the sequencer plays parameter locks (REVERB, SUB LEVEL): the lock's step over, the value is the sound's that came back
 *   lent     a saved sound with a SEQ pattern of its own (the ARP on SEQ; upreset.c ds_seq_lend) and the part's own pattern: the undo of a sound load brings the sound's pattern back with
 *            it or takes it away with it, and never touches what the player put into the part's own, which the next sound gives back
 *   irq      undo_swap keeps the audio interrupt off for a short time however many locks the part has (host instructions, tests/loadcost_test.c's scale; counted on
 *            Linux only); an interrupt between its interrupts-off windows, more than a step long, leaves the right values; no room for the locks: nothing changes, and
 *            the undo works once there is room
 *   render   A played, B played, undo: A then sounds sample for sample as when it is loaded again there; the same for the redo; every factory sound (each render in its
 *            own process)
 *   build/host/undo_test            (DUELL/host_tests.sh "undo") */
#include <stdint.h>
static void fm1_irq_off(void);                          /* (ui_test.c: they call host_irq_hook) */
static void fm1_irq_on(void);
static uint32_t irq_is_off;                             /* (kept by t_irq's hooks) */
static uint32_t fm1_icfg(void) { return irq_is_off; }
static void fm1_icfg_set(uint32_t was_off) { if (was_off) fm1_irq_off(); else fm1_irq_on(); }
#define FM1_IRQ_TARGET 1                                /* motion.c's guard, MORPH's and WAVE's locks call the hook too */
#define PATCH_TEST_MAIN patch_main_unused
#include "patch_test.c"
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/ptrace.h>
#endif

static int nbad;
static void uk(const char *what, int ok)
{
    printf("undo: %-118s %s\n", what, ok ? "ok" : "FAIL");
    nbad += !ok;
}

/* a part's whole sound, its steps and what the footer calls it */
typedef struct {
    int16_t p[EXT_P_LEN], b[EXT_P_LEN];                 /* (b: MORPH's End B as it sounds) */
    uint8_t eng, preset, user, slot, fm6[FP_SIZE];
    step_t step[NSTEP];
    char name[24];
} snd_t;
static void take(const track_t *t, snd_t *s)
{
    uint32_t k = trk_index(t);
    memset(s, 0, sizeof *s);
    memcpy(s->p, t->p, sizeof s->p);
    morph_effective_x(k, 1u, s->b);
    s->eng = t->eng_req;
    s->preset = t->preset;
    s->user = t->user;
    s->slot = fm6_slot[k];
    memcpy(s->fm6, fm6_patch[k], FP_SIZE);
    memcpy(s->step, t->step, sizeof s->step);
    sound_label(t, s->name);
}
static uint32_t miss[EXT_P_LEN], miss_other, miss_b, kept_n;   /* how often a value was not back, by id; anything but a value; End B; pairs whose track settings (param_kept) are not A's */
static int own_ak(uint32_t i) { return (i >= P_AMODE && i <= P_AORDER) || i == P_CHRD || i == P_VOIC; }   /* param_kept, but a load sets them: the arp, the chord keys */
/* the part is `want` again; was: the part just before the undo (its track settings stay). endb: End B too */
static int back(const track_t *t, const snd_t *want, const snd_t *was, int endb)
{
    snd_t now;
    uint32_t i, n = 0, kept = 0, o;
    take(t, &now);
    for (i = 0; i < EXT_P_LEN; i++) {
        int32_t w = i < P_COUNT && param_kept(i) && !own_ak(i) ? was->p[i] : want->p[i];
        kept += w != want->p[i];
        if (now.p[i] != w) {
            miss[i]++;
            n++;
        }
    }
    kept_n += kept != 0u;
    o = now.eng != want->eng || now.preset != want->preset || now.user != want->user || now.slot != want->slot || memcmp(now.fm6, want->fm6, FP_SIZE) ||
        memcmp(now.step, want->step, sizeof now.step) || strcmp(now.name, want->name);
    miss_other += o;
    if (endb)
        for (i = 0; i < EXT_P_LEN; i++)
            if (!(i < P_COUNT && param_kept(i)) && now.b[i] != want->b[i]) {
                miss_b++;
                n++;
                break;
            }
    return !n && !o;
}
static void miss_say(void)                              /* the ids that did not come back, with how often; and forget them */
{
    uint32_t i, any = 0;
    for (i = 0; i < EXT_P_LEN; i++)
        if (miss[i])
            printf("%s %s%u x%u", any++ ? "," : "undo:   not back:", i >= XW_BASE ? "X" : "P", i >= XW_BASE ? i - XW_BASE : i, miss[i]);
    if (miss_b)
        printf("%s End B x%u", any++ ? "," : "undo:   not back:", miss_b);
    if (miss_other)
        printf("%s engine / number / name / FM6 patch / steps x%u", any++ ? "," : "undo:   not back:", miss_other);
    if (any)
        printf("\n");
    memset(miss, 0, sizeof miss);
    miss_other = miss_b = 0;
}
static int back_say(const track_t *t, const snd_t *want, const snd_t *was)
{
    int ok = back(t, want, was, 0);
    miss_say();
    return ok;
}
static void mode_to(uint32_t m)
{
    duell_mode_force(m);
    ui_mode_set = (uint8_t)m;
    frame();
}
/* slot k of t to another legal value */
static void slot_turn(track_t *t, uint32_t k)
{
    const param_desc_t *d = xdesc(0, k);
    XV(t, k) = (int16_t)(XV(t, k) == d->max ? d->min : d->max);
}
/* the part's sound loaded as the first of a row: the next load copies it */
static void load_new(uint32_t place)
{
    pl_load(place);
    undo.keep = 0;
}
static void my_part(track_t *t)                         /* steps of its own, so a swap that took them would show */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        t->step[i * 3u] = (step_t){{(uint8_t)(40u + i)}, 1, ST_NOTE, 0, (uint8_t)(70u + i), 0};
}

static void ablocks(uint32_t n)
{
    static int32_t o[2 * CTL];
    while (n--) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        while (wave_service()) ;
    }
}
static void t_pairs(void)
{
    static const char *const MN[3] = {"SPLIT", "STEREO", "LAYER"};
    static snd_t a, b, was;
    char w[160];
    uint32_t m, p, i, turned;
    for (m = 0; m < DM_N; m++)
        for (p = 0; p < NSHOWN; p++)
            for (turned = 0; turned < 2u; turned++) {
                uint32_t bad_u = 0, bad_r = 0;
                track_t *t = &trk[p];
                power_cycle();
                mode_to(m);
                song.sel = (uint8_t)p;
                pl_load(pl_of_fac(ENGI_FM6, 0));        /* (an FM6 patch on the part: at power-on its bytes are 0) */
                my_part(t);
                kept_n = 0;
                for (i = 0; i < DS_N; i++) {
                    if (turned) {
                        pl_load(PL_FAC + DS_SHOW[i]);
                        slot_turn(t, i % NX);           /* (the only edit since the load: the next load must see it) */
                    } else {
                        load_new(PL_FAC + DS_SHOW[i]);
                    }
                    take(t, &a);
                    pl_load(PL_FAC + DS_SHOW[(i + 1u) % DS_N]);
                    take(t, &b);
                    was = b;
                    undo_swap();
                    bad_u += !back(t, &a, &was, !turned);
                    take(t, &was);
                    undo_swap();
                    bad_r += !back(t, &b, &was, !turned);
                }
                snprintf(w, sizeof w, "%s part %u, %u factory sounds%s: undo is the sound before, undo again the one after", MN[m], p + 1u, (unsigned)DS_N,
                         turned ? ", one slot of each turned" : "");
                if (bad_u || bad_r)
                    printf("undo:   %s part %u%s: %u undos and %u redos of %u wrong\n", MN[m], p + 1u, turned ? " (a slot turned)" : "", bad_u, bad_r, (unsigned)DS_N);
                miss_say();
                uk(w, DS_N == 188u && !bad_u && !bad_r);
                if (!m && !p && !turned)
                    printf("undo:   (%u of the undos and redos: mixer or pattern settings are not the sound's; they stay, as for every load undo)\n", kept_n);
            }
}

static void t_saved(void)
{
    static snd_t a, b, was;
    track_t *t = &trk[0];
    uint32_t k, n, sl = OWN_SLOT[2], ok;
    power_cycle();
    song.sel = 0;
    pl_load(PL_FAC + DS_SHOW[20]);
    ablocks(40);                                        /* (the engine) */
    (void)morph_ready(0);
    for (k = 0; k < NX; k++)
        slot_turn(t, k);
    ok = up_patch_save_part(0, sl) == 0 && (pt_raw(sl)[4] & PTF_MB);   /* (End B with it) */
    pl_load(PL_FAC + DS_SHOW[70]);
    load_new(sl);
    take(t, &a);
    for (k = 0, n = 0; k < NX; k++)
        n += XV(t, k) != XTP[k].def;
    ok &= n >= NX - 3u;                                 /* (a slot the sound itself has off its default may have been turned to it) */
    pl_load(PL_FAC + DS_SHOW[71]);
    take(t, &b);
    undo_swap();
    was = b;
    ok &= back(t, &a, &was, 1);
    take(t, &was);
    undo_swap();
    ok &= back(t, &b, &was, 1);
    miss_say();
    uk("a saved sound with its slots turned, another one loaded: undo and redo, End B as saved", ok);
}

static void t_paths(void)
{
    static snd_t a, b, was;
    track_t *t = &trk[0];
    uint32_t i, k, ok, n;
    /* ENGINE: the slots stay through the change; one turned under the new engine goes with the undo */
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[30]);
    XV(t, X_SUBLVL) = 50;
    XV(t, X_STRUM) = 33;
    take(t, &a);
    set_engine_of(t, a.eng == ENGI_WAVE ? ENGI_PHYS : ENGI_WAVE);
    ok = XV(t, X_SUBLVL) == 50 && XV(t, X_STRUM) == 33;
    XV(t, X_SUBLVL) = 90;
    XV(t, X_LFO2LVL) = 11;
    take(t, &b);
    was = b;
    undo_swap();
    ok &= back_say(t, &a, &was);
    take(t, &was);
    undo_swap();
    ok &= back_say(t, &b, &was);
    bd_dl_ok = 1;
    undo_swap();
    uk("the undo asks for the two-core deadline's cost items anew, as a load does (budget.h bd_dl_ok)", !bd_dl_ok);
    undo_swap();
    uk("ENGINE changed, SUB LEVEL and LFO 2 LEVEL turned: undo is the sound before, undo again the one after", ok);

    /* a sound and a pattern in a row: one undo for both */
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[40]);
    my_part(t);
    XV(t, X_CYPIT) = 21;
    take(t, &a);
    pl_load(PL_FAC + DS_SHOW[41]);
    pat_load(t, 5u);
    take(t, &b);
    ok = (undo.what & (UNDO_SOUND | UNDO_PAT)) == (UNDO_SOUND | UNDO_PAT) && memcmp(a.step, b.step, sizeof a.step);
    undo_swap();
    was = b;
    for (i = P_SLEN; i <= P_SGATE; i++)
        was.p[i] = a.p[i];                              /* (the pattern's LEN DIV SWING GATE go with its undo) */
    ok &= back_say(t, &a, &was);
    undo_swap();
    ok &= back_say(t, &b, &b);
    uk("a sound and a pattern loaded in a row: one undo brings back both", ok);

    /* KEEP at the B end: the slots End B moved become the sound's, the undo takes them back */
    n = 0;
    ok = 1;
    for (i = 0; i < DS_N; i += 9u) {
        power_cycle();
        song.sel = 0;
        pl_load(PL_FAC + DS_SHOW[i]);
        ablocks(40);                                    /* (the engine) */
        (void)morph_ready(0);
        ok &= !morph_b_set(0, XWID(X_SUBLVL), XV(t, X_SUBLVL) > 60 ? 9 : 99) && !morph_b_set(0, XWID(X_CYPAN), 40);
        (void)morph_b_set(0, P_AGATE, t->p[P_AGATE] > 60 ? 20 : 110);   /* (a value of the arp too, where the morph has one) */
        morph_do(MQ_FADER, 1u, 127u);
        take(t, &a);
        ok &= tl_do(t, TL_KEEP) != 0;
        take(t, &b);
        for (k = 0; k < NX; k++)
            n += a.p[XW_BASE + k] != b.p[XW_BASE + k];
        was = b;
        for (k = P_SLEN; k <= P_SGATE; k++)
            was.p[k] = a.p[k];
        undo_swap();
        ok &= back(t, &a, &was, 0);
        undo_swap();
        ok &= back(t, &b, &b, 0);
    }
    miss_say();
    uk("KEEP at the B end, 21 sounds: undo is the sound before it, undo again the kept one", ok && n);

    /* an FM6 operator turned, then a slot */
    power_cycle();
    song.sel = 0;
    for (i = 0; i < DS_N && DS_SOUNDS[DS_SHOW[i]].eng != ENGI_FM6; i++) ;
    load_new(PL_FAC + DS_SHOW[i]);
    XV(t, X_CYRISE) = 77;
    take(t, &a);
    fop_write(FP_OL, fm6_patch[0][FP_OL] ? 0u : 50u);
    XV(t, X_CYRISE) = 5;
    XV(t, X_ENV2) = -20;
    take(t, &b);
    was = b;
    undo_swap();
    ok = back_say(t, &a, &was);
    take(t, &was);
    undo_swap();
    ok &= back_say(t, &b, &was);
    uk("an FM6 operator turned, then CYCLE RISE and TWIN ENV 2: undo is the sound before, undo again the one after", ok);

    /* TOOLS > INIT */
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[50]);
    for (k = 0; k < NX; k++)
        slot_turn(t, k);
    take(t, &a);
    init_sound();
    take(t, &was);
    undo_swap();
    ok = back_say(t, &a, &was);
    uk("INIT: undo is the sound before, every slot turned", ok);

    /* the editor sends a patch's values right after a load: they are that load's, the copy from before it stays */
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[60]);
    XV(t, X_SUBLVL) = 64;
    take(t, &a);
    pl_load(PL_FAC + DS_SHOW[61]);
    XV(t, X_SUBLVL) = 101;
    load_extend(t);
    pl_load(PL_FAC + DS_SHOW[62]);
    take(t, &was);
    undo_swap();
    ok = back_say(t, &a, &was);
    uk("the editor's patch (a load, then its values), then another load: the undo goes back past both", ok);
    /* a sound of the editor's library put into the part: the engine, then every value, the arp and the chord keys among them (web/editor/librarian.js) */
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[60]);
    t->p[P_AMODE] = 2;
    t->p[P_CHRD] = CH_MIN7;
    take(t, &a);
    set_engine_of(t, a.eng == ENGI_WAVE ? ENGI_PHYS : ENGI_WAVE);
    t->p[P_AMODE] = 0;
    load_extend(t);
    t->p[P_CHRD] = 0;
    load_extend(t);
    t->p[P_ATK] = 99;
    load_extend(t);
    take(t, &was);
    undo_swap();
    ok = back_say(t, &a, &was);
    uk("a library sound put into the part from the editor: undo is the sound before it, with its arp and its chord", ok);
}

/* a pattern of 16 steps from note n on, LEN len */
static void pat_of(track_t *t, uint32_t n, uint32_t len)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        memset(&t->step[i], 0, sizeof t->step[i]);
        t->step[i].time = i < 16u ? ST_NOTE : ST_REST;
        t->step[i].n = i < 16u;
        t->step[i].note[0] = (uint8_t)(i < 16u ? n + i : 0);
        t->step[i].vel = 96;
    }
    t->p[P_SLEN] = (int16_t)len;
    t->p[P_SGATE] = (int16_t)(20 + len);
}
static int pat_is(const track_t *t, uint32_t n, uint32_t len)
{
    return t->step[0].note[0] == n && t->step[15].note[0] == n + 15u && t->p[P_SLEN] == (int16_t)len && t->p[P_SGATE] == (int16_t)(20 + len);
}
static void t_lent(void)
{
    track_t *t = &trk[0];
    const uint32_t S1 = UP_BANK + 1u, S2 = UP_BANK + 2u, OWN = 40u, P1 = 60u, P2 = 80u, EDIT = 30u;
    uint32_t plain, i, ok;
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[2]);
    for (plain = 0; plain < DS_N && ds_has_arp(&DS_SOUNDS[DS_SHOW[plain]], 0); plain++) ;
    plain += PL_FAC;
    for (i = 0; i < 2u; i++) {                          /* two saved sounds with a pattern of their own */
        t->p[P_AMODE] = AM_SEQ;
        pat_of(t, i ? P2 : P1, i ? 7u : 5u);
        if (up_patch_save_part(0, i ? S2 : S1))
            printf("undo:   not saved\n");
    }
#define START() do { pl_load(plain); t->p[P_AMODE] = 0; pat_of(t, OWN, 16u); undo.keep = 0; } while (0)   /* (not in a row with the check before) */
    START();
    sl_load(S1);
    ok = pat_is(t, P1, 5u) && t->p[P_AMODE] == AM_SEQ;
    pl_load(plain);
    ok &= pat_is(t, OWN, 16u) && t->p[P_AMODE] == 0;
    undo.keep = 0;                                      /* (a value was looked at: no row of loads) */
    sl_load(S1);
    ok &= pat_is(t, P1, 5u);
    uk("a saved sound brings its pattern, the next one gives the part's own back (the lend rule)", ok);
    undo.keep = 0;
    pl_load(plain);
    undo_swap();
    ok = pat_is(t, P1, 5u) && t->p[P_AMODE] == AM_SEQ;
    uk("a plain sound after it, undo: the saved sound plays its own pattern again (it was silent, or played the part's)", ok);
    pl_load(plain);
    uk("  the next sound gives the part's own back", pat_is(t, OWN, 16u) && t->p[P_AMODE] == 0);
    START();
    sl_load(S1);
    undo_swap();
    ok = pat_is(t, OWN, 16u) && t->p[P_AMODE] == 0;
    uk("the saved sound's load undone: the part's own pattern at once", ok);
    undo_swap();
    ok = pat_is(t, P1, 5u) && t->p[P_AMODE] == AM_SEQ;
    pl_load(plain);
    uk("  .. redone: the sound's; the next sound gives the own back", ok && pat_is(t, OWN, 16u));
    START();
    sl_load(S1);
    undo.keep = 0;
    sl_load(S2);
    ok = pat_is(t, P2, 7u);
    undo_swap();
    ok &= pat_is(t, P1, 5u);
    undo_swap();
    ok &= pat_is(t, P2, 7u);
    undo_swap();
    ok &= pat_is(t, P1, 5u);
    pl_load(plain);
    uk("two saved sounds with a pattern each: undo and redo bring each its own, the part's own is kept", ok && pat_is(t, OWN, 16u));
    START();
    sl_load(S1);
    undo.keep = 0;
    pl_load(plain);
    pat_of(t, EDIT, 12u);                               /* the player plays another one in */
    undo_swap();
    ok = pat_is(t, P1, 5u);
    pl_load(plain);
    uk("the part's own changed after the load, undo: the sound's pattern; what the player changed comes back with the next sound", ok && pat_is(t, EDIT, 12u));
    START();
    sl_load(S1);
    pat_of(t, EDIT, 12u);                               /* the sound's pattern changed by hand: the player's from here on */
    undo_swap();
    ok = pat_is(t, EDIT, 12u) && t->p[P_AMODE] == 0;
    uk("the sound's pattern changed by hand, undo: the change stays on the part", ok);
    START();
    sl_load(S1);
    ok = tl_do(t, TL_RIGHT) != 0 && !pat_is(t, P1, 5u);
    undo_swap();
    ok &= pat_is(t, P1, 5u);
    pl_load(plain);
    uk("a SEQ tool on the sound's pattern, undone: the pattern as it was, still the sound's", ok && pat_is(t, OWN, 16u));
    START();
    t->p[P_SQNT] = 1;
    sl_load(S1);
    undo.keep = 0;
    pat_load(t, 5u);
    ok = !pat_is(t, P1, 5u);
    undo_swap();
    ok &= pat_is(t, P1, 5u);
    pl_load(plain);
    uk("a pattern loaded over the sound's, undone: the same, QUANTIZE too", ok && pat_is(t, OWN, 16u) && t->p[P_SQNT] == 1);
    t->p[P_SQNT] = 0;
    START();
    sl_load(S1);
    undo.keep = 0;
    pl_load(plain);
    pat_load(t, 5u);                                    /* (a row of two loads) */
    undo_swap();
    ok = pat_is(t, P1, 5u) && t->p[P_AMODE] == AM_SEQ;
    pl_load(plain);
    uk("a sound and a pattern in a row, undone: the saved sound with its pattern; the part's own after it", ok && pat_is(t, OWN, 16u));
    START();
    sl_load(S1);
    project_save(MIDX(5u));
    t->step[3].note[0] = 99;                            /* (played on, then the MULTI again) */
    project_load(MIDX(5u));
    song.playing = 0;
    song.sel = 0;
    ok = pat_is(t, P1, 5u);
    pl_load(plain);
    uk("a MULTI saved with such a sound and loaded again: its pattern is the part's own, the next sound leaves it", ok && pat_is(t, P1, 5u));
#undef START
}

static void t_stay(void)
{
    static snd_t a, was;
    track_t *t = &trk[0];
    uint32_t i, k = UP_SLOTS, e, fk, ok, o = UP_SLOTS;
    int16_t arp[8];
    for (i = 0; i < UP_BANK; i++)                       /* (a factory sound of the part's engine, and one of another) */
        if (sl_fac(i, &e, &fk)) {
            if (e == ENGI_WAVE && k == UP_SLOTS) k = i;
            if (e == ENGI_FM6 && o == UP_SLOTS) o = i;
        }
    for (i = 0; i < 4u; i++) {
        static const char *const W[4] = {"a factory sound by program change leaves DISTANCE alone: so does the undo; the other slots come back",
                                         "  .. a sound of another engine: the same", "  .. a pattern loaded after it: the same", "  .. a pattern loaded before it: the same"};
        uint32_t j;
        power_cycle();
        song.sel = 0;
        load_new(pl_of_fac(ENGI_WAVE, 3u));
        XV(t, X_FAR) = 40;
        XV(t, X_SUBLVL) = 70;
        take(t, &a);
        if (i == 3u)
            pat_load(t, 5u);
        pc_recall(0, i == 1u ? o : k, 0);
        if (i == 2u)
            pat_load(t, 5u);
        ok = XV(t, X_FAR) == 40 && XV(t, X_SUBLVL) != 70;
        XV(t, X_FAR) = 90;                              /* (the player puts the part further back) */
        a.p[XWID(X_FAR)] = 90;
        take(t, &was);
        for (j = P_SLEN; j <= P_SGATE; j++)
            was.p[j] = a.p[j];
        undo_swap();
        ok &= back_say(t, &a, &was);
        uk(W[i], ok);
    }
    power_cycle();
    song.sel = 0;
    load_new(pl_of_fac(ENGI_WAVE, 3u));
    XV(t, X_FAR) = 40;
    take(t, &a);
    pc_recall(0, k, 0);
    pl_load(PL_FAC + DS_SHOW[9]);                       /* (in a row, loaded on the unit: this one sets DISTANCE) */
    ok = XV(t, X_FAR) == 0;
    take(t, &was);
    undo_swap();
    ok &= back_say(t, &a, &was);
    uk("a sound loaded on the unit right after it sets DISTANCE: the undo brings it back", ok);

    power_cycle();
    song.sel = 0;
    load_new(pl_of_fac(ENGI_WAVE, 3u));
    t->p[P_DKSRC] = 2;                                  /* (the box's kick ducks the part: a program change keeps that) */
    t->p[P_DKDEP] = 60;
    take(t, &a);
    pc_recall(0, k, 0);
    pc_recall(0, o, 0);
    ok = t->p[P_DKSRC] == 2 && t->p[P_DKDEP] == 60;
    take(t, &was);
    undo_swap();
    ok &= back_say(t, &a, &was);
    uk("two program changes in a row on a part with its own ducker: the undo goes back past both", ok);

    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[80]);
    t->p[P_AMODE] = 2;
    t->p[P_AOCT] = 3;
    mods_keep |= MODK_ARP;
    memcpy(arp, &t->p[P_AMODE], sizeof arp);
    arp_add(t, 60);
    arp_add(t, 67);
    for (i = 0; i < DS_N && ds_has_arp(&DS_SOUNDS[DS_SHOW[i]], 0); i++) ;
    pl_load(PL_FAC + DS_SHOW[i]);
    ablocks(4);
    ok = !memcmp(arp, &t->p[P_AMODE], sizeof arp);
    uk("MODULES ARP on KEEPS RUNNING: a load leaves the arp and the notes it plays alone", ok && t->nheld == 2u);
    undo_swap();
    ablocks(4);
    ok = !memcmp(arp, &t->p[P_AMODE], sizeof arp) && t->nheld == 2u;
    undo_swap();
    ablocks(4);
    ok &= !memcmp(arp, &t->p[P_AMODE], sizeof arp) && t->nheld == 2u;
    mods_keep = 0;
    uk("  .. the undo and the redo too", ok);
}

static void t_play(void)
{
    track_t *t = &trk[0];
    uint32_t i, ok = 1, seen = 0, wrong = 0;
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[2]);
    for (i = 0; i < 16u; i++)
        t->step[i] = (step_t){{(uint8_t)(48u + i)}, 1, ST_NOTE, 0, 100, 0};
    t->p[P_SLEN] = 16;
    t->p[P_REV] = 21;
    XV(t, X_SUBLVL) = 37;
    motion_set_lock(t, 2, P_REV, 100);
    motion_set_lock(t, 2, XWID(X_SUBLVL), 120);
    motion_set_lock(t, 9, P_REV, 101);
    pl_load(PL_FAC + DS_SHOW[3]);
    t->p[P_REV] = 60;
    XV(t, X_SUBLVL) = 90;
    transport_req = 1;
    ablocks(200);
    ok &= song.playing;
    undo_swap();
    for (i = 0; i < 40000u && (t->seq_idx % 16u != 6u || i < 2000u); i++) {   /* (a lock's step has passed; the next is step 10) */
        ablocks(1);
        if (t->p[P_REV] >= 100 || XV(t, X_SUBLVL) == 120)
            seen = 1;
        else if (seen)
            wrong += t->p[P_REV] != 21 || XV(t, X_SUBLVL) != 37;
    }
    if (t->p[P_REV] != 21 || XV(t, X_SUBLVL) != 37)
        printf("undo:   playing, after the locks' step: REVERB SEND %d (the sound's 21), SUB LEVEL %d (37)\n", t->p[P_REV], XV(t, X_SUBLVL));
    uk("undone while parameter locks play: their step over, REVERB and SUB LEVEL are the sound's that came back", ok && seen && !wrong && t->p[P_REV] == 21 && XV(t, X_SUBLVL) == 37);
    transport_req = 2;
    ablocks(4);
    uk("  .. and after STOP", t->p[P_REV] == 21 && XV(t, X_SUBLVL) == 37);
}

/* n locks on part 1 (CUTOFF 2, SUB LEVEL), the next sound loaded */
static void locks_load(uint32_t n)
{
    uint32_t i;
    power_cycle();
    song.sel = 0;
    load_new(PL_FAC + DS_SHOW[2]);
    for (i = 0; i < n; i++)
        motion_set_lock(&trk[0], i / 2u, i & 1u ? XWID(X_SUBLVL) : P_CUT2, 10);
    pl_load(PL_FAC + DS_SHOW[3]);
}
static void irq_mark(int on)
{
    if (irq_is_off == !on)
        return;
    irq_is_off = !on;
    raise(SIGUSR1);
}
/* undo_swap's interrupts-off windows with n locks on the part, in host instructions: the longest, all of them in *all. A process of its own, single-stepped from mark to
 * mark. 0 = not counted */
static uint32_t undo_window(uint32_t n, uint32_t *all)
{
    uint32_t most = 0;
    *all = 0;
#ifdef __linux__
    uint32_t c = 0;
    int st = 0, in = 0;
    pid_t pid;
    fflush(stdout);
    pid = fork();
    if (!pid) {
        locks_load(n);
        if (motion_count(&trk[0]) != n || ptrace(PTRACE_TRACEME, 0, 0, 0))
            _exit(1);
        host_irq_hook = irq_mark;
        undo_swap();
        host_irq_hook = 0;
        _exit(motion_count(&trk[0]) != n);
    }
    while (waitpid(pid, &st, 0) == pid && WIFSTOPPED(st)) {
        int sig = WSTOPSIG(st);
        if (sig == SIGUSR1) {
            in = !in;
            if (c > most)
                most = c;
            *all += c;
            c = 0;
        } else {
            c++;
        }
        ptrace(in ? PTRACE_SINGLESTEP : PTRACE_CONT, pid, 0, sig == SIGUSR1 || sig == SIGTRAP ? 0 : sig);
    }
    if (!WIFEXITED(st) || WEXITSTATUS(st))
        most = 0;
#else
    (void)n;
#endif
    return most;
}
static uint32_t irq_at, irq_n;                          /* the interrupt comes before window irq_at; the windows so far */
static void irq_play(int on)
{
    if (!on && !irq_is_off && irq_n++ == irq_at) {
        host_irq_hook = 0;
        ablocks(200);                                   /* (more than a step) */
        host_irq_hook = irq_play;
    }
    irq_is_off = !on;
}
static void t_irq(void)
{
    track_t *t = &trk[0];
    uint32_t a0, am, w0 = undo_window(0, &a0), wm = undo_window(MOTION_MAX, &am), i, k, ok, n, bad = 0;
    if (w0 && wm)
        printf("undo:   the audio interrupt off, instructions (an audio half: 420000): at most %u, in all %u; with %u locks %u, %u\n", w0, a0, (unsigned)MOTION_MAX, wm, am);
    else
        printf("undo:   the audio interrupt off: NOT COUNTED here\n");
#ifdef __linux__
    uk("the undo keeps the audio interrupt off for less than 10 % of an audio half at a time; 128 locks add less than 5 % to all of it",
       w0 && wm && w0 < 42000u && wm < 42000u && am < a0 + 21000u);
#endif
    for (i = 0; i < 2u; i++)                            /* a load's undo, a lock's undo */
        for (k = 0, n = 1; k < n; k++) {
            uint32_t s, b, seen = 0;
            int16_t v = 0;
            power_cycle();
            song.sel = 0;
            load_new(PL_FAC + DS_SHOW[2]);
            my_part(t);
            t->p[P_SLEN] = 16;
            t->p[P_REV] = 21;
            XV(t, X_SUBLVL) = 37;
            for (s = 0; s < 16u; s++) {                 /* (a lock sounds at any time) */
                motion_set_lock(t, s, P_REV, 100);
                motion_set_lock(t, s, XWID(X_SUBLVL), 120);
            }
            if (i) {
                motion_undo_take(t, 0);
                motion_set_lock(t, 5, P_REV, 99);
                motion_undo_done(t);
            } else {
                pl_load(PL_FAC + DS_SHOW[3]);
                t->p[P_REV] = 60;
                XV(t, X_SUBLVL) = 90;
            }
            transport_req = 1;
            ablocks(100);
            irq_at = k;
            irq_n = irq_is_off = 0;
            host_irq_hook = irq_play;
            undo_swap();
            host_irq_hook = 0;
            n = irq_n;
            ok = song.playing && !irq_is_off && motion_count(t) == 32u && motion_enabled(t) && motion_lock_get(t, 5, P_REV, &v) && v == 100 &&
                 (i || (undo.p[P_REV] == 60 && undo.p[XWID(X_SUBLVL)] == 90));
            for (b = 0; b < 600u; b++) {
                ablocks(1);
                seen |= t->p[P_REV] == 100 && XV(t, X_SUBLVL) == 120;
            }
            transport_req = 2;
            ablocks(4);
            ok &= seen && t->p[P_REV] == 21 && XV(t, X_SUBLVL) == 37;
            if (!ok)
                printf("undo:   %s undo, the interrupt before window %u of %u: after STOP REVERB SEND %d (the sound's 21), SUB LEVEL %d (37); for the redo %d %d\n",
                       i ? "a lock's" : "a load's", k + 1u, n, t->p[P_REV], XV(t, X_SUBLVL), undo.p[P_REV], undo.p[XWID(X_SUBLVL)]);
            bad += !ok;
        }
    uk("an audio interrupt anywhere in the undo while locks play: the values are the sound's, the locks play on", !bad);

    locks_load(40);
    for (i = 1; i < 40u; i++)
        motion_delete_event(t, i / 2u, i & 1u ? XWID(X_SUBLVL) : P_CUT2);
    for (i = 0; motion.count < MOTION_MAX; i++)
        motion_set_lock(&trk[1], i / 2u, i & 1u ? XWID(X_SUBLVL) : P_CUT2, 10);
    k = t->preset;
    undo_swap();
    ok = msg_is("PARAMETER LOCKS FULL") && t->preset == k && motion_count(t) == 1u && motion_enabled(t);
    motion_clear(&trk[1]);
    undo_swap();
    ok &= t->preset != k && motion_count(t) == 40u && motion_enabled(t);
    undo_swap();
    ok &= t->preset == k && motion_count(t) == 1u && motion_enabled(t);
    uk("no room for the locks that come back: nothing changes; with room again the undo and the redo work", ok);
}

/* a chord on the part as a number: A played, B played, then how: 0 A loaded again, 1 the undo, 2 the undo and B loaded again, 3 the undo and the redo */
static uint64_t render(uint32_t i, uint32_t how)
{
    static const uint8_t CH[3] = {48, 55, 64};
    static int32_t o[2 * CTL];
    uint32_t a = PL_FAC + DS_SHOW[i], b = PL_FAC + DS_SHOW[(i + 1u) % DS_N], n, k;
    uint64_t h = 1469598103934665603ull;
    track_t *t = &trk[0];
    load_new(a);
    ablocks(300);
    pl_load(b);
    ablocks(300);
    if (how)
        undo_swap();
    if (how > 1u)
        ablocks(300);
    if (how == 3u)
        undo_swap();
    else if (how != 1u)
        load_new(how ? b : a);
    for (k = P_AMODE; k <= P_AORDER; k++)               /* (no arp, no chord keys: the sound alone is compared) */
        t->p[k] = TP[k].def;
    t->p[P_CHRD] = TP[P_CHRD].def;
    t->p[P_VOIC] = TP[P_VOIC].def;
    ablocks(40);
    for (k = 0; k < 3u; k++) trk_note_on(t, CH[k], 100);
    for (n = 0; n < (uint32_t)(0.6 * FS) / CTL; n++) {
        if (n == (uint32_t)(0.4 * FS) / CTL)
            for (k = 0; k < 3u; k++) trk_note_off(t, CH[k]);
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        while (wave_service()) ;
        for (k = 0; k < 2u * CTL; k++) { h ^= (uint32_t)o[k]; h *= 1099511628211ull; }
    }
    return h;
}
static void t_render(void)
{
    uint32_t i, j, bad_u = 0, bad_r = 0, silent = 0;
    power_cycle();
    song.sel = 0;
    mode_to(DM_LAYER);
    song.master_q12 = 4096;
    trk[1].p[P_MUTE] = 1;
    fflush(stdout);
    for (i = 0; i < DS_N; i++) {
        uint64_t h[4] = {0, 0, 0, 0};
        int pf[4][2];
        for (j = 0; j < 4u; j++) {
            if (pipe(pf[j])) { uk("render: a pipe", 0); return; }
            if (!fork()) {
                uint64_t x = render(i, j);
                _exit(write(pf[j][1], &x, 8) != 8);
            }
        }
        for (j = 0; j < 4u; j++) {
            if (read(pf[j][0], &h[j], 8) != 8) h[j] = j;
            close(pf[j][0]);
            close(pf[j][1]);
        }
        while (wait(0) > 0) ;
        bad_u += h[0] != h[1];
        bad_r += h[2] != h[3];
        silent += h[0] == h[2];
    }
    if (bad_u || bad_r)
        printf("undo:   render: %u of %u sounds differ after the undo, %u after the redo\n", bad_u, (unsigned)DS_N, bad_r);
    uk("render: every factory sound after the undo, and after the redo, plays as loaded again, sample for sample", !bad_u && !bad_r && !silent);
}

int main(void)
{
    memset(nor, 0xFF, sizeof nor);
    t_pairs();
    t_saved();
    t_paths();
    t_lent();
    t_stay();
    t_play();
    t_irq();
    t_render();
    printf(nbad ? "undo: %d checks FAILED\n" : "undo: ALL CHECKS PASSED\n", nbad);
    return nbad != 0;
}
