/* SPDX-License-Identifier: GPL-3.0-only */
/* B16 lane A (owner notes 2026-11-19 / 20, items 1, 1b, 2): the SEQ tools in every state. Host group "seqtools".
 * Since b21 (no TAKE + ANSWER, no SEQ lane) each SEQ tool - SWELL and RIPPLE on either part, KEEP, CLEAR, and the STEP page's one-step clear (EDIT) - is pressed
 * with REC armed or not and the transport playing or stopped. What must hold:
 *   - never silent: every press says what it did or why it did nothing, in the header;
 *   - SWELL / RIPPLE change the pressed part at once, the other part plays on as it is;
 *   - what lands says how many steps of the pressed part changed ("RIPPLE  3 STEPS"), and that count is the steps that differ; RIPPLE keeps the rhythm;
 *     the words stay readable (tide_ui.c tide_hold: 4 bars, 4 s at least);
 *   - one undo: OCT- held + a PRESETS turn gives the part back (SWELL, RIPPLE, CLEAR, the step clear);
 *   - KEEP's answer (NOTHING TO KEEP) stays readable (3 s);
 *   - SHIFT and REVERSE take the locks along, on the same parameters;
 *   - the same seed gives the same notes; QUICK SEQ's header names the part the tools act on. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static unsigned checks, failures;
#define CHECK(label, cond) do { checks++; if (!(cond)) { failures++; printf("seqtools: FAIL: %s\n", label); } } while (0)

static void run(uint32_t ms)
{
    static uint32_t acc;
    for (uint32_t i = 0; i < ms / 16u; i++) {
        int32_t out[2 * CTL];
        acc += (uint32_t)FS * 16u;
        while (acc >= 1000u * CTL) { acc -= 1000u * CTL; mix_block(out, CTL); }
        frame();
    }
}
static const uint8_t PAT[16] = {60,62,63,65,67,68,70,72,60,62,63,65,67,68,70,72};
static void setup(uint32_t part)                         /* part: 16 notes of C minor, 1/16 */
{
    track_t *t = &trk[part];
    uint32_t i;
    memset(t->step, 0, sizeof t->step);
    for (i = 0; i < 16u; i++) { t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = PAT[i]; t->step[i].vel = 100; }
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_AMODE] = 0; t->p[P_VOICE] = V_POLY; t->p[P_CHRD] = 0; t->p[P_TRANS] = 0; t->p[P_AHOLD] = 0;
}
static void boot(void)
{
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.g[G_BPM] = 120;
    song.rec = 0;
    setup(0); setup(1);
}
static void st_step_at(track_t *t, uint32_t idx) { uint32_t n = 0; while (t->seq_idx != idx && n++ < 1000u) run(16); }
static int said(const char *w) { return ui.msg_t && !strncmp(ui.msg, w, str_len(w)); }
static int said_steps(const char *tool, uint32_t n)      /* ("RIPPLE  3 STEPS", "SWELL  1 STEP") */
{
    char w[32];
    snprintf(w, sizeof w, "%s  %u STEP%s", tool, (unsigned)n, n == 1u ? "" : "S");
    return ui.msg_t && !strcmp(ui.msg, w);
}
static uint32_t osig(const step_t *st) { uint32_t i, m = 17; for (i = 0; i < 64u; i++) m = m * 31u + ((uint32_t)st[i].time << 3) + st[i].n; return m; }   /* the onsets: what is a note, a tie or a rest, and how big a chord */
static uint32_t steps_diff(const step_t *a, uint32_t p) { uint32_t i, c = 0; for (i = 0; i < 64u; i++) c += memcmp(&a[i], &trk[p].step[i], sizeof a[i]) != 0; return c; }   /* (what the header counts: any field of a step) */
static void sw_press(uint32_t part, uint32_t ripple) { (void)tl_do(&trk[part], ripple ? TL_COOK : TL_RANDOM); }
static void undo_gesture(void)                           /* OCT- held + a PRESETS turn left through the panel (ui.c undo_swap) */
{
    btn_down(B_OCTDN); frame();
    turn(EN_PRESET, -1); frame();
    btn_up(B_OCTDN); frame();
    run(400);
}

static const char *const TOOL[2] = {"SWELL", "RIPPLE"};
static char sc[96];                                     /* the scenario's name, in front of every check */
#define SCHECK(what, cond) do { char w_[200]; snprintf(w_, sizeof w_, "%s: %s", sc, what); CHECK(w_, cond); } while (0)

static void state(uint32_t rec, uint32_t play)
{
    boot();
    if (play)
        transport_req = 1u, run(64);
    if (rec) {
        song.rec = 1;
        run(100);
    }
    ui.msg_t = 0;
    snprintf(sc, sizeof sc, "%s, %s", rec ? "REC armed" : "REC off", play ? "playing" : "stopped");
}
static void leave(uint32_t rec)
{
    if (rec)
        song.rec = 0, run(48);
    transport_req = 2u; run(100);
}

/* SWELL / RIPPLE pressed on part p */
static void sw_case(uint32_t rec, uint32_t play, uint32_t p, uint32_t ripple)
{
    static step_t pre[64], other[64];
    uint32_t n, o = 1u - p, w0, t0;
    char w[96];
    state(rec, play);
    snprintf(sc + str_len(sc), sizeof sc - str_len(sc), ", %s on part %u", TOOL[ripple], (unsigned)p + 1u);
    if (play)
        st_step_at(&trk[p], 4);
    memcpy(pre, trk[p].step, sizeof pre);
    memcpy(other, trk[o].step, sizeof other);
    w0 = osig(pre);
    sw_press(p, ripple);
    SCHECK("the press says something", ui.msg_t && ui.msg[0]);
    n = steps_diff(pre, p);
    SCHECK("it lands at once: the pressed part changed", n >= 1u);
    SCHECK("... the header says how many steps of the pressed part changed, exactly", said_steps(TOOL[ripple], n));
    if (ripple)
        SCHECK("... RIPPLE keeps the rhythm (the onsets and chord sizes)", osig(trk[p].step) == w0);
    SCHECK("... the other part plays on as it is", !memcmp(other, trk[o].step, sizeof other));
    t0 = fm1_ms;
    run(3000);
    snprintf(w, sizeof w, "%s  ", TOOL[ripple]);
    SCHECK("... the words still shown 3 s later", said(w) && fm1_ms - t0 >= 2900u);
    undo_gesture();
    SCHECK("OCT- + PRESETS gives the part back", !memcmp(pre, trk[p].step, sizeof pre));
    leave(rec);
}

/* CLEAR (SEQ held + F3) on part 2, and its undo */
static void clear_case(uint32_t rec, uint32_t play)
{
    static step_t pre[64];
    uint32_t i, empty = 1, len;
    state(rec, play);
    snprintf(sc + str_len(sc), sizeof sc - str_len(sc), ", CLEAR on part 2");
    song.sel = 1;                                        /* (the tools act on the selected part) */
    memcpy(pre, trk[1].step, sizeof pre);
    len = (uint32_t)trk[1].p[P_SLEN];
    tools_key(TL_CLEAR);
    for (i = 0; i < len; i++)
        empty &= trk[1].step[i].time == ST_REST && !trk[1].step[i].n;
    SCHECK("CLEAR empties the part's steps 1..LEN and says so", empty && msg_is("SEQUENCE CLEARED"));
    undo_gesture();
    SCHECK("... OCT- + PRESETS brings them back", !memcmp(pre, trk[1].step, sizeof pre));
    leave(rec);
}

/* the STEP page: EDIT clears the step at the cursor (its locks with it), one undo; an empty step is left alone and keeps the last edit's undo */
static void step_case(uint32_t rec, uint32_t play)
{
    static step_t pre[64], ustep[64];
    uint32_t c = 3, before_trk;
    state(rec, play);
    snprintf(sc + str_len(sc), sizeof sc - str_len(sc), ", STEP page EDIT clear on part 2");
    song.sel = 1;
    go_page(GR_ROLL); frame();
    SCHECK("the STEP page is shown", cur_page()->graph == GR_ROLL && song.seq_mode);
    trk[1].step[c].flags |= SF_ACCENT;
    memcpy(pre, trk[1].step, sizeof pre);
    ui.cursor = (uint8_t)c;
    SCHECK("EDIT on the STEP page acts there", page_tap(B_EDIT) == 1);
    SCHECK("... the step is cleared, the others stay", trk[1].step[c].time == ST_REST && !trk[1].step[c].n && !trk[1].step[c].flags &&
                                                         !memcmp(pre, trk[1].step, c * sizeof pre[0]) && !memcmp(pre + c + 1, trk[1].step + c + 1, (63u - c) * sizeof pre[0]));
    SCHECK("... the header says which step, then how to undo", msg_is("STEP 4 CLEARED") && str_eq(ui.msg2, "[OCT-] + PRESETS: UNDO") && ui.cursor == c + 1u);
    undo_gesture();
    SCHECK("... OCT- + PRESETS brings the step back", !memcmp(pre, trk[1].step, sizeof pre) && msg_is("UNDO/REDO PART 2"));
    undo_gesture();
    SCHECK("... again: cleared again (the undo swaps)", trk[1].step[c].time == ST_REST && !trk[1].step[c].n);
    undo_gesture();
    SCHECK("... and back", !memcmp(pre, trk[1].step, sizeof pre));
    /* an empty step: nothing to clear, the undo copy stays the last edit's */
    memset(&trk[1].step[12], 0, sizeof trk[1].step[12]);
    memcpy(ustep, undo.step, sizeof ustep);
    before_trk = undo.trk;
    ui.cursor = 12;
    SCHECK("an empty step: EDIT says STEP EMPTY, the undo copy is not touched", page_tap(B_EDIT) == 1 && msg_is("STEP EMPTY") && undo.trk == before_trk && !memcmp(ustep, undo.step, sizeof ustep) && ui.cursor == 13u);
    go_title("MORPH"); frame();
    leave(rec);
}

/* KEEP with nothing moved: it says so and the words stay readable */
static void keep_case(uint32_t rec, uint32_t play)
{
    uint32_t t0;
    state(rec, play);
    snprintf(sc + str_len(sc), sizeof sc - str_len(sc), ", KEEP on part 1");
    song.sel = 0;
    tools_key(TL_KEEP);
    t0 = fm1_ms;
    SCHECK("KEEP with nothing moved says NOTHING TO KEEP", msg_is("NOTHING TO KEEP"));
    run(2500);
    SCHECK("... still there 2.5 s later (it was gone in a second)", msg_is("NOTHING TO KEEP") && fm1_ms - t0 >= 2400u);
    leave(rec);
}

/* SHIFT and REVERSE take the locks along, each on its own parameter and value: ordinary ones, SUB LEVEL (an extension slot), PITCH and SPACE (targets without a knob).
 * The project can still be stored (the autosave, a multi), and undo and redo bring them back and again */
static void lock_case(void)
{
    static const uint8_t TOOLS[3] = {TL_LEFT, TL_RIGHT, TL_REV};
    static const char *const W[3] = {"SHIFT <", "SHIFT >", "REVERSE"};
    static const uint32_t ID[4] = {P_REV, XWID(X_SUBLVL), MOTION_VBASE + MD_PITCH, MOTION_VBASE + MD_SPACE};
    static const int16_t V[4] = {90, 60, 12, 20};
    static project_t q;
    static project_store_t st;
    uint32_t p, a, r, i, j, n, s;
    for (p = 0; p < 2u; p++)
        for (a = 0; a < 3u; a++) {
            track_t *t = &trk[p];
            boot();
            song.sel = (uint8_t)p;
            motion_clear(&trk[0]);
            motion_clear(&trk[1]);
            for (i = 0; i < 4u; i++)
                (void)motion_set_lock(t, 1u + i, ID[i], V[i]);
            (void)motion_set_lock(&trk[1u - p], 1, XWID(X_SUBLVL), 77);   /* (the other part's stay where they are) */
            tools_key(TOOLS[a]);
            for (r = 0; r < 3u; r++) {                  /* (the action, its undo, its redo) */
                snprintf(sc, sizeof sc, "locks, part %u, %s%s", (unsigned)p + 1u, W[a], r == 1u ? ", undone" : r ? ", and again" : "");
                for (n = i = 0; i < 4u; i++) {
                    s = r == 1u ? 1u + i : a == 0u ? i : a == 1u ? 2u + i : 14u - i;
                    for (j = 0; j < motion.count; j++)
                        n += MOTION_TRK(&motion.event[j]) == p && MOTION_STEP(&motion.event[j]) == s && MOTION_TID(&motion.event[j]) == ID[i] && motion.event[j].value == V[i];
                }
                SCHECK("each lock is on its step, on its parameter, with its value", n == 4u && motion_lock_count(t) == 4u);
                for (j = n = 0; j < motion.count; j++)
                    n += MOTION_TRK(&motion.event[j]) == 1u - p && MOTION_STEP(&motion.event[j]) == 1u && MOTION_TID(&motion.event[j]) == XWID(X_SUBLVL) && motion.event[j].value == 77;
                SCHECK("... the other part's lock stays", n == 1u && motion.count == 5u);
                project_capture(&q);
                SCHECK("... and the project can be stored", proj_pack(&st, &q));
                if (r < 2u)
                    undo_gesture();
            }
            motion_clear(&trk[0]);
            motion_clear(&trk[1]);
        }
    song.sel = 0;
}

/* the dice: the same seed the same notes, another seed another wave; RIPPLE of an empty part says so */
static void seed_case(void)
{
    static step_t keep[64];
    uint32_t a0;
    boot();
    snprintf(sc, sizeof sc, "seeds");
    memcpy(keep, trk[1].step, sizeof keep);
    (void)tl_sw_apply(&trk[1], 0, 1234, 0);
    a0 = steps_sig(&trk[1]);
    memcpy(trk[1].step, keep, sizeof keep);
    (void)tl_sw_apply(&trk[1], 0, 1234, 0);
    SCHECK("the same seed gives the same notes", steps_sig(&trk[1]) == a0);
    memcpy(trk[1].step, keep, sizeof keep);
    (void)tl_sw_apply(&trk[1], 0, 4321, 0);
    SCHECK("... another seed another wave", steps_sig(&trk[1]) != a0);
    memset(trk[0].step, 0, sizeof trk[0].step);
    memcpy(keep, trk[0].step, sizeof keep);
    sw_press(0, 1);
    SCHECK("RIPPLE of an empty part: NOTHING TO RIPPLE, nothing written", msg_is("NOTHING TO RIPPLE") && !memcmp(keep, trk[0].step, sizeof keep));
    sw_press(0, 0);
    SCHECK("SWELL of an empty part: a pattern at once, the header counts it", steps_diff(keep, 0) >= 1u && said_steps("SWELL", steps_diff(keep, 0)));
}

/* QUICK SEQ's header names the part its tools act on (the selected part; ALGORITHM's middle keeps the last single part) */
static void head_case(void)
{
    uint8_t l = ui.layer, b = song.both, s = song.sel;
    snprintf(sc, sizeof sc, "QUICK SEQ header");
    ui.layer = LAYER_SEQ;
    song.both = 0; song.sel = 0;
    SCHECK("part 1 selected: QUICK SEQ  PART 1", str_eq(layer_head(), "QUICK SEQ  PART 1"));
    song.sel = 1;
    SCHECK("part 2 selected: QUICK SEQ  PART 2", str_eq(layer_head(), "QUICK SEQ  PART 2"));
    song.both = 1;
    SCHECK("ALGORITHM in the middle after part 2: the tools act on part 2 and the header says so", str_eq(layer_head(), "QUICK SEQ  PART 2") && TSEL == &trk[1]);
    song.sel = 0;
    SCHECK("ALGORITHM in the middle after part 1: PART 1", str_eq(layer_head(), "QUICK SEQ  PART 1") && TSEL == &trk[0]);
    ui.layer = LAYER_GLO;
    SCHECK("another layer keeps its own header", str_eq(layer_head(), "QUICK GLO"));
    ui.layer = l; song.both = b; song.sel = s;
}

int main(void)
{
    uint32_t rec, play, p, r, n = 0;
    head_case();
    seed_case();
    lock_case();
    for (rec = 0; rec < 2u; rec++)
        for (play = 0; play < 2u; play++) {
            for (p = 0; p < 2u; p++)
                for (r = 0; r < 2u; r++, n++)
                    sw_case(rec, play, p, r);
            clear_case(rec, play);
            step_case(rec, play);
            keep_case(rec, play);
            n += 3u;
        }
    printf("seqtools: %u presses in 4 states\n", (unsigned)n);
    printf("seqtools: %u checks, %u FAIL\n", checks, failures);
    return failures ? 1 : 0;
}
