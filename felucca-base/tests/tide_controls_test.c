/* SPDX-License-Identifier: GPL-3.0-only */
/* Exercise assignable CCs through the actual map and queued main-loop dispatch. */
#define UI_TEST_NO_MAIN 1
#include <stdint.h>
/* The audio interrupt let in at one place of the main loop's code: glide_progress() and motion_guard() run a hook first (glide_progress: between glide_poll's
 * read of the beat count and its own of the place in the beat; motion_guard: the last place before the lock). The macros give the definitions, f(void),
 * another name and send the calls, f(), through the hooks below */
#define GLP_void glide_progress_fw(void)
#define GLP_ glide_progress_at()
#define glide_progress(x) GLP_##x
#define MOG_void motion_guard_fw(void)
#define MOG_ motion_guard_at()
#define motion_guard(x) MOG_##x
static uint32_t glide_progress_at(void);
static uint32_t motion_guard_at(void);
#include "ui_test.c"
static void (*at_progress)(void), (*at_guard)(void);    /* (each one off while it runs) */
static uint32_t glide_progress_at(void)
{
    void (*h)(void) = at_progress;
    if (h) at_progress = 0, h();
    return glide_progress_fw();
}
static uint32_t motion_guard_at(void)
{
    void (*h)(void) = at_guard;
    if (h) at_guard = 0, h(), at_guard = h;
    return motion_guard_fw();
}

static unsigned checks, failures;
#define CHECK(label, cond) do { checks++; if (!(cond)) { failures++; printf("FAIL: %s\n", label); } } while (0)

static void screen(const char *path)
{
    FILE *f=fopen(path,"wb");
    if (!f) return;
    fprintf(f,"P6\n240 240\n255\n");
    for (uint32_t i=0;i<240u*240u;i++) {
        uint16_t v=swap16(host_screen[i]);
        uint8_t rgb[3]={(uint8_t)(((v>>11)&31u)*255u/31u),(uint8_t)(((v>>5)&63u)*255u/63u),(uint8_t)((v&31u)*255u/31u)};
        fwrite(rgb,1,3,f);
    }
    fclose(f);
}

/* the main loop and the audio together: 16 ms frames with the audio blocks that fall in them (the transport and the beats run in mix_block) */
static void run(uint32_t ms)
{
    static uint32_t acc;
    for (uint32_t i = 0; i < ms / 16u; i++) {
        int32_t out[2 * CTL];
        acc += (uint32_t)FS * 16u;
        while (acc >= 1000u * CTL) {
            acc -= 1000u * CTL;
            mix_block(out, CTL);
        }
        frame();
    }
}
/* owner 2026-11-01: GLIDE moves with PLAY, never on its own clock */
static void test_glide_transport(void)
{
    uint32_t f2, p2, p3;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.time = 0; gl.wait = 0; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;                                 /* (1 bar: 2 s) */
    glide_launch(1u, morph_mask(0), 0);
    CHECK("glide/PLAY: a panel launch while stopped asks for PLAY, whatever it moves (SOUND)", transport_req == 1u && gl.armed == 2u);
    run(96);
    CHECK("glide/PLAY:   PLAY started, the trip with its first bar", song.playing && gl.on && !gl.armed);
    run(640);
    CHECK("glide/PLAY:   it moves while playing", morph_fader_of(0) > 0u && morph_fader_of(0) < 127u);
    transport_req = 2u; run(48);
    f2 = morph_fader_of(0); p2 = gl.prog;
    run(1200);
    CHECK("glide/PLAY: STOP pauses it where it is (no real-time clock)", !song.playing && gl.on && morph_fader_of(0) == f2 && gl.prog == p2);
    transport_req = 1u; run(32);
    p3 = gl.prog;
    CHECK("glide/PLAY: PLAY goes on from there, no jump", song.playing && p3 >= p2 && p3 - p2 < (1u << GLIDE_Q) / 20u);
    run(3000);
    CHECK("glide/PLAY:   and arrives at B with the music", !gl.on && morph_fader_of(0) == 127u);
    transport_req = 2u; run(48);
    glide_start(0u, morph_mask(0), 0);                   /* (a MIDI launch: the gear runs the transport) */
    run(800);
    CHECK("glide/PLAY: a MIDI launch while stopped waits for PLAY", !song.playing && gl.on && gl.armed && morph_fader_of(0) == 127u);
    transport_req = 1u; run(640);
    CHECK("glide/PLAY:   and moves with it", song.playing && gl.on && !gl.armed && morph_fader_of(0) < 127u);
    gl.on = gl.armed = 0;
    transport_req = 2u; run(48);
}

/* WAIT turned OFF while an arrival is held: the hold ends (it divided by a zero-bar hold) and the trip goes on */
static void test_wait_off_in_hold(void)
{
    uint32_t i;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_LOOP; gl.time = 0; gl.wait = 1; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;
    glide_launch(1u, morph_mask(0), 0);
    for (i = 0; i < 400u && !gl.hold; i++) run(16);
    CHECK("wait off: the LOOP reaches a held arrival", gl.on && gl.hold);
    gl.wait = 0;
    run(160);
    CHECK("wait off:   the hold ends, the trip back runs", gl.on && !gl.hold && gl.to == 0u);
    gl.on = gl.armed = 0;
    transport_req = 2u; run(48);
}

/* audit C3: TIME changed mid-trip (the knob, a STYLE) lands at the next turn: the running trip keeps its length, the fader no jump,
 * the status' bar count goes on with the trip that runs while the page's TIME reads the new setting */
static void test_time_mid_trip(void)
{
    uint32_t i, p0, p1, p2, f0, f1;
    char st[40];
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_LOOP; gl.time = 2; gl.wait = 0; gl.on = gl.armed = 0;   /* (4 bars) */
    song.g[G_BPM] = 120;
    glide_launch(1u, morph_mask(0), 0);
    run(4000);                                           /* (about 2 bars of 4) */
    p0 = glide_progress(); f0 = morph_fader_of(0);
    CHECK("TIME mid-trip: the 4-bar trip is under way", gl.on && !gl.armed && p0 > (1u << GLIDE_Q) / 4u && p0 < (3u << GLIDE_Q) / 4u);
    tide_knob(2u, -1); tide_knob(2u, -1);                /* (TIME 1 bar) */
    p1 = glide_progress();
    gl.time = 6u;                                        /* (64 bars: MIDI, a STYLE) */
    p2 = glide_progress();
    gl.time = 0u;
    CHECK("TIME mid-trip: the progress stays where it was (no jump to the end, no slide back)", p0 == p1 && p1 == p2);
    tide_status(st);
    CHECK("TIME mid-trip:   the status counts the trip that runs (x/4), the page's TIME is the new 1 BAR", strlen(st) > 2u && !strcmp(st + strlen(st) - 2u, "/4") && glide_bars() == 1u);
    run(32);
    f1 = morph_fader_of(0);
    CHECK("TIME mid-trip:   the fader goes on smoothly, the trip not arrived", gl.on && gl.to == 1u && f1 + 3u >= f0 && f1 <= f0 + 6u && f1 < 127u);
    tide_style_apply(STY_PEAK); gl.mode = GM_LOOP; gl.time = 0u;   /* (a STYLE pick sets TIME directly) */
    run(32);
    CHECK("TIME mid-trip: a STYLE pick leaves the running trip's length too", gl.on && gl.to == 1u && morph_fader_of(0) < 127u);
    for (i = 0; i < 400u && gl.to == 1u; i++) run(16);
    CHECK("TIME mid-trip:   the trip arrives at B at its own 4 bars (about 2 more)", gl.to == 0u && i > 180u && i < 300u);
    tide_status(st);
    CHECK("TIME mid-trip:   the next trip runs the new TIME (x/1)", strlen(st) > 2u && !strcmp(st + strlen(st) - 2u, "/1"));
    for (i = 0; i < 400u && gl.to == 0u; i++) run(16);
    CHECK("TIME mid-trip:   and takes 1 bar", gl.to == 1u && i > 100u && i < 150u);
    sqm_arc = 0; morph_wlvl = 0;
    glide_stop(); transport_req = 2u; run(48);
}

/* the beat turns over while a pass runs (the audio interrupt between its two looks at the beat): the fader never falls back */
static void beat_over(void)
{
    static int32_t out[2 * CTL];
    uint8_t b = perf_beat;
    while (perf_beat == b)
        mix_block(out, CTL);
}
static void test_glide_beat_crossed(void)
{
    static int32_t out[2 * CTL];
    uint32_t i, f0, p0, f1, p1;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.time = 2; gl.wait = 0; gl.on = gl.armed = 0;   /* (4 bars) */
    song.g[G_BPM] = 120;
    glide_launch(1u, morph_mask(0), 0);
    run(4000);
    for (i = 0; i < 2000u && beat_pos + 2u * CTL < beat_samples(); i++)
        mix_block(out, CTL);
    glide_poll();
    f0 = morph_fader_of(0); p0 = gl.prog;
    at_progress = beat_over;
    glide_poll();
    f1 = morph_fader_of(0); p1 = gl.prog;
    CHECK("glide, a beat inside the pass: the trip is under way, the beat came", gl.on && !at_progress && f0 > 10u && f0 < 117u);
    if (f1 < f0 || p1 < p0)
        printf("  the fader %u -> %u, the progress %u -> %u\n", f0, f1, p0, p1);
    CHECK("glide, a beat inside the pass: the fader does not fall back", f1 >= f0 && p1 >= p0);
    glide_poll();
    CHECK("glide, a beat inside the pass:   the next pass goes on from there", gl.prog > p0 && gl.prog < p0 + (1u << GLIDE_Q) / 64u && morph_fader_of(0) <= f0 + 2u);
    glide_stop(); transport_req = 2u; run(48);
}

/* Both panel routes must also release a paused hold without moving the endpoint. */
static void test_wait_off_paused(void)
{
    for (uint32_t reset = 0; reset < 2u; reset++) {
        uint32_t i;
        ui_power_on(); frame();
        transport_req = 2u; run(48);
        song.sel = 0; SEL_BOTH = 0;
        gl.mode = GM_LOOP; gl.time = 0; gl.wait = 1; gl.on = gl.armed = 0;
        song.g[G_BPM] = 120;
        glide_launch(1u, 1u, 0);
        for (i = 0; i < 400u && !gl.hold; i++) run(16);
        CHECK("paused WAIT: reaches endpoint hold", gl.on && gl.hold && morph_fader_of(0) == 127u);
        transport_req = 2u; run(48);
        tide_style = STY_MINIMAL;                        /* (WAIT OFF: what OCT- + K4 goes back to) */
        if (reset) tide_reset(3u); else tide_knob(3u, -1);
        run(48);
        CHECK("paused WAIT: OFF removes hold at the endpoint", !gl.hold && gl.on && gl.to == 0u && !song.playing && morph_fader_of(0) == 127u);
        run(640);
        CHECK("paused WAIT: return remains paused", gl.prog == 0u && morph_fader_of(0) == 127u);
        transport_req = 1u; run(32);
        CHECK("paused WAIT: PLAY resumes from endpoint", gl.on && !gl.hold && gl.prog < (1u << GLIDE_Q) / 20u && morph_fader_of(0) >= 126u);
        run(640);
        CHECK("paused WAIT: return moves after PLAY", morph_fader_of(0) < 126u);
        glide_stop(); transport_req = 2u; run(48);
    }
}

/* a BOTH-parts glide launched from part 1: a hand on part 2's fader takes part 2 over; part 1 goes on (MR7) */
static void test_both_takeover(void)
{
    uint32_t f0;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.time = 2; gl.wait = 0; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;
    morph_do(MQ_FADER, 3u, 35u); frame();
    glide_launch(1u, 3u, 0);
    run(2000);
    CHECK("both: the glide moves both parts", gl.on && morph_fader_of(0) > 35u && morph_fader_of(1) == morph_fader_of(0));
    morph_do(MQ_FADER, 2u, 100u);                        /* (part 2 selected, its fader moved) */
    run(32);
    f0 = morph_fader_of(0);
    run(2000);
    CHECK("both:   part 2's hand holds part 2 only", gl.on && gl.hw[0] == 2u);
    CHECK("both:   part 2 stays where the hand left it", morph_fader_of(1) == 100u);
    CHECK("both:   part 1 goes on", morph_fader_of(0) > f0);
    gl.on = gl.armed = 0;
    transport_req = 2u; run(48);
}

/* FR4: a BOTH glide with the faders apart moves each part from where its own fader is (part 2 at 100 never drops back) */
static void test_both_apart(void)
{
    uint32_t lo1 = 255u, lo2 = 255u, i;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.time = 0; gl.wait = 0; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;
    morph_do(MQ_FADER, 1u, 0u); morph_do(MQ_FADER, 2u, 100u); frame();
    glide_launch(1u, 3u, 0);
    for (i = 0; i < 400u && (gl.on || i < 4u); i++) {
        run(16);
        if (morph_fader_of(0) < lo1) lo1 = morph_fader_of(0);
        if (morph_fader_of(1) < lo2) lo2 = morph_fader_of(1);
        if (i < 40u) CHECK("both apart: part 1 never leads part 2 past it", morph_fader_of(0) <= morph_fader_of(1));
    }
    CHECK("both apart: part 2 never drops below its own 100", lo2 >= 100u);
    CHECK("both apart: part 1 starts from its own 0", lo1 == 0u);
    CHECK("both apart: both arrive at B together", !gl.on && morph_fader_of(0) == 127u && morph_fader_of(1) == 127u);
    gl.on = gl.armed = 0;
    transport_req = 2u; run(48);
}

/* FR5: a factory multi leaves ROLL ARP / ROLL PITCH / ROLL TYPE as the player set them (a saved one restores its own byte) */
static void test_multi_keeps_roll_rows(void)
{
    ui_power_on(); frame();
    morph.cfg = (uint8_t)((morph.cfg & ~MC_ARP) | MC_PIT | MC_WILD);
    project_load(MIDX(1));                                     /* M02, factory */
    CHECK("factory multi: ROLL PITCH stays ON", (morph.cfg & MC_PIT) != 0u);
    CHECK("factory multi: ROLL TYPE stays WILD", roll_type_get() == 2u);
    CHECK("factory multi: ROLL ARP stays OFF", !(morph.cfg & MC_ARP));
    morph.cfg = (uint8_t)(morph.cfg | MC_ARP);
    project_load(MIDX(1));
    CHECK("factory multi: ROLL ARP stays ON", (morph.cfg & MC_ARP) != 0u);
    morph.cfg = 0;
}

/* a glide of mode / WAIT on the parts of mask, read from part pi, 1-bar trips at 120 BPM, playing */
static void r0_launch(uint32_t pi, uint32_t mask, uint32_t mode, uint32_t wait)
{
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = (uint8_t)pi; SEL_BOTH = 0;
    gl.mode = (uint8_t)mode; gl.time = 0; gl.wait = (uint8_t)wait; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;
    glide_launch(1u, mask, pi);
    run(96);
}
static void r0_hold(void)
{
    for (uint32_t i = 0; i < 400u && !gl.hold; i++) run(16);
}

/* R0a: WAIT edited while playing during a hold: up keeps the hold (no new destination), OFF ends it once, the knob or OCT- reset */
static void test_wait_edit_running(void)
{
    for (uint32_t reset = 0; reset < 2u; reset++) {
        uint32_t n0, n1, s0, s1;
        r0_launch(0, 1u, GM_DRIFT, 1u);
        r0_hold();
        CHECK("running WAIT: a DRIFT reaches a held arrival at B", gl.on && gl.hold && gl.to == 0u && morph_fader_of(0) == 127u);
        n0 = mph[0].n[0]; s0 = mph[0].seed[0][mph[0].top[0]];
        tide_knob(3u, 1); run(48);
        CHECK("running WAIT: WAIT up keeps the hold", gl.on && gl.hold && gl.to == 0u && morph_fader_of(0) == 127u);
        tide_style = STY_MINIMAL;
        if (reset) tide_reset(3u); else { tide_knob(3u, -1); tide_knob(3u, -1); }
        run(32);
        n1 = mph[0].n[0]; s1 = mph[0].seed[0][mph[0].top[0]];
        CHECK("running WAIT: OFF ends the hold, the return starts at the endpoint", gl.on && !gl.hold && gl.to == 0u && gl.prog < (1u << GLIDE_Q) / 20u && morph_fader_of(0) >= 126u);
        CHECK("running WAIT:   no second destination (End A not rolled again)", n1 == n0 && s1 == s0);
        for (uint32_t i = 0; i < 400u && gl.to == 0u; i++) run(16);
        CHECK("running WAIT:   the return arrives at A, then turns", gl.on && gl.to == 1u && morph_fader_of(0) <= 1u);        glide_stop(); transport_req = 2u; run(48);
    }
}

/* R0b: a BOTH-parts glide taken over on either part, from either launching part, moving or held (b21: one lane, the sound) */
static void test_takeover_symmetric(void)
{
    static const char *const NAME[2] = {"takeover: part 1 launches, part 2 SOUND", "takeover: part 2 launches, part 1 SOUND"};
    for (uint32_t pi = 0; pi < 2u; pi++)
        for (uint32_t held = 0; held < 2u; held++) {
            uint32_t other = pi ^ 1u, still;
            char label[96];
            r0_launch(pi, 3u, GM_LOOP, held ? 1u : 0u);
            if (held) r0_hold(); else run(800);
            CHECK(NAME[pi], gl.on && (!held || gl.hold));
            morph_do(MQ_FADER, 1u << other, 100u);
            run(32);
            still = morph_fader_of(pi);
            snprintf(label, sizeof label, "%s%s: the touched part waits, the launcher's not", NAME[pi], held ? " (held)" : "");
            CHECK(label, gl.on && gl.hw[0] == (1u << other));
            run(2400);
            snprintf(label, sizeof label, "%s%s:   the hand's value stays, the launcher moves", NAME[pi], held ? " (held)" : "");
            CHECK(label, morph_fader_of(other) == 100u && morph_fader_of(pi) != still);
            glide_stop(); transport_req = 2u; run(48);
        }
}

/* R0b: MIDI on the other part, selecting the other part, and a patch load on it (also one that leaves the fader where it was) */
static void test_takeover_routes(void)
{
    uint32_t f;
    r0_launch(0, 3u, GM_LOOP, 0u);
    run(800);
    song.sel = 1; run(320);
    CHECK("takeover: selecting part 2 alone cancels nothing", gl.on);
    song.sel = 0;
    glide_stop(); transport_req = 2u; run(48);

    r0_launch(0, 3u, GM_LOOP, 0u);
    run(800);
    morph_push(MQ_FADER, 1u, 90u); run(32);
    f = morph_fader_of(0);
    run(800);
    CHECK("takeover: a MIDI MORPH on part 2 holds part 2 of a SOUND glide, part 1 goes on", gl.on && gl.hw[0] == 2u && morph_fader_of(1) == 90u && morph_fader_of(0) != f);
    glide_stop(); transport_req = 2u; run(48);


    r0_launch(0, 3u, GM_LOOP, 0u);
    run(800);
    apply_preset_to(&trk[1], 3u); run(64);
    CHECK("takeover: a patch load on part 2 stops the SOUND lane", !gl.on && morph_fader_of(1) == 0u);
    f = morph_fader_of(0);
    run(800);
    CHECK("takeover:   part 1 stays where it stopped", morph_fader_of(0) == f);
    glide_stop(); transport_req = 2u; run(48);

    r0_launch(0, 3u, GM_JOURNEY, 0u);           /* (the glide's own arrivals and targets are no load) */
    run(12000);
    CHECK("takeover: a JOURNEY's own arrivals never take it over (6 trips)", gl.on);
    glide_stop(); transport_req = 2u; run(48);

    for (uint32_t p = 0; p < 2u; p++) {                  /* a held arrival at A: the load leaves the fader at 0 */
        char label[80];
        r0_launch(p, 3u, GM_LOOP, 1u);
        r0_hold();                                       /* (at B) */
        gl.wait = 0; run(96);
        gl.wait = 1;
        r0_hold();                                       /* (at A now) */
        CHECK("takeover: a LOOP holds at A", gl.on && gl.hold && gl.to == 1u && morph_fader_of(0) == 0u && morph_fader_of(1) == 0u);
        apply_preset_to(&trk[p ^ 1u], 3u); run(64);
        snprintf(label, sizeof label, "takeover: a same-value load on part %u during a hold at A stops the lane", (unsigned)(p ^ 1u) + 1u);
        CHECK(label, !gl.on);
        run(4000);
        CHECK("takeover:   neither fader leaves A", morph_fader_of(0) == 0u && morph_fader_of(1) == 0u);
        glide_stop(); transport_req = 2u; run(48);
    }
}

/* AUTO TIDE's knob 1 as it starts the glide (right to B, left to A): with OCT+ held where HOME is the sound (b22: the knob alone is MORPH by hand), else the plain twist */
static void k1_launch(int32_t s)
{
#if TIDE_HOME
    ui.page = 0; while (PAGES[ui.page].graph != GR_TIDE) ui.page++;
    ui.cursor = ui.bank = 0; page_entered(); frame();
    btn_down(B_OCTUP); frame(); turn(EN_K1, s); btn_up(B_OCTUP); frame();
#else
    tide_knob(0, s);
#endif
}
/* owner 2026-11-01: on the TIDE page a K1 twist while gliding stops the glide where it is; PLAY goes on, the next launch starts it again. b22: the launch is OCT+ + K1; the rest of the twist that
 * stopped it is MORPH by hand, from where it stopped */
static void test_twist_stop(void)
{
    uint32_t pg = 0, pages = sizeof PAGES / sizeof PAGES[0], f;
    ui_power_on(); frame();
    while (pg < pages && PAGES[pg].graph != GR_TIDE) pg++;
    CHECK("twist: the TIDE page exists", pg < pages);
    ui.page = pg; ui.cursor = ui.bank = 0; page_entered();
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.time = 0; gl.wait = 0; gl.on = gl.armed = 0;
    song.g[G_BPM] = 120;
    run(480);
    k1_launch(1);
    run(32);
    CHECK("twist: OCT+ + knob 1 launches (and starts PLAY)", gl.on && gl.to == 1u && song.playing && song.octave == 0);
    run(1200);
    f = morph_fader_of(0);
    CHECK("twist:   it is moving", song.playing && gl.on && f > 0u && f < 127u);
    run(480);
    tide_knob(0, 1);                                     /* (audit C4, D9: one detent is a nudge, two stop a running tide) */
    CHECK("twist: one detent while gliding does not stop it", glide_running() && song.playing);
    tide_knob(0, 1);
    f = morph_fader_of(0);
    CHECK("twist: two detents while gliding stop it, PLAY goes on", !glide_running() && song.playing);
    tide_knob(0, 1); tide_knob(0, 1);
#if TIDE_HOME
    CHECK("twist:   the rest of the same twist starts nothing: it moves MORPH by hand from where it stopped", !glide_running() && morph_fader_of(0) > f && morph_fader_of(0) < 127u);
    f = morph_fader_of(0);
#else
    CHECK("twist:   the rest of the same twist does nothing", !glide_running());
#endif
    run(1200);
    CHECK("twist:   the sound stays where it stopped", song.playing && morph_fader_of(0) == f && f > 0u && f < 127u);
    k1_launch(-1);
    CHECK("twist: OCT+ + knob 1 again, left: it launches to A", gl.on && gl.to == 0u);
    gl.on = gl.armed = 0;
    transport_req = 2u; run(48);
}

/* audit C17: MODE, TIME and WAIT move one step an event however fast the knob turns (a turn of 5 used to skip 16 bars -> 64) */
static void test_knob_steps(void)
{
    uint32_t pg = 0, pages = sizeof PAGES / sizeof PAGES[0];
    ui_power_on(); frame();
    while (pg < pages && PAGES[pg].graph != GR_TIDE) pg++;
    ui.page = pg; ui.cursor = ui.bank = 0; page_entered();
    gl.mode = GM_WANDER; gl.time = 1; gl.wait = 1;
    tide_knob(1u, 5); tide_knob(2u, 3); tide_knob(3u, 4);
    CHECK("knob steps: a fast turn moves MODE (EVOLVE to TRAVEL), TIME and WAIT by one", gl.mode == GM_JOURNEY && gl.time == 2u && gl.wait == 2u);
    tide_knob(1u, -4); tide_knob(2u, -6); tide_knob(3u, -9);
    CHECK("knob steps:   and back by one (TRAVEL to EVOLVE)", gl.mode == GM_WANDER && gl.time == 1u && gl.wait == 1u);
}

/* audit C9 (D9): on AUTO TIDE OCT- + K3 / K4 go back to the STYLE's TIME and WAIT (the style a hand edit left), K1 says BACK TO ORIGINAL; the TIDE SETTINGS list has no reset */
static void test_oct_reset_style(void)
{
    uint32_t pg = 0, pages = sizeof PAGES / sizeof PAGES[0];
    ui_power_on(); frame();
    while (pg < pages && PAGES[pg].graph != GR_TIDE) pg++;
    ui.page = pg; ui.cursor = ui.bank = 0; page_entered();
    jl_put(JL_STYLE, STY_AMBIENT); tide_settings();
    gl.time = 0; gl.wait = 0;
    CHECK("OCT- reset: K3 goes to the style's TIME (AMBIENT: 64 bars)", tide_reset(2u) == 1 && gl.time == 6u);
    CHECK("OCT- reset: K4 goes to the style's WAIT (AMBIENT: 8 bars)", tide_reset(3u) == 1 && gl.wait == 4u);
    gl.time = 1; tide_settings();                        /* (a hand edit: CUSTOM, the style it came from is kept) */
    CHECK("OCT- reset: the edit made it CUSTOM", tide_style == STY_CUSTOM);
    tide_reset(2u);
    CHECK("OCT- reset:   from CUSTOM, K3 still goes back to AMBIENT's TIME", gl.time == 6u);
    jl_put(JL_STYLE, STY_PEAK); tide_settings();
    gl.time = 0; gl.wait = 5;
    tide_reset(2u); tide_reset(3u);
    CHECK("OCT- reset: PEAK's TIME and WAIT (8 bars, OFF)", gl.time == 3u && gl.wait == 0u);
    tide_reset(2u);
    CHECK("OCT- reset: K3 says the TIME it set (PEAK: TIME 8)", !strcmp(ui.msg, "TIME 8"));
    tide_reset(3u);
    CHECK("OCT- reset: K4 says the WAIT it set (PEAK: WAIT OFF)", !strcmp(ui.msg, "WAIT OFF"));
    jl_put(JL_STYLE, STY_DUB); tide_settings();
    gl.time = 0; gl.wait = 5;
    tide_reset(2u);
    CHECK("OCT- reset: K3 says TIME 16 for DUB", !strcmp(ui.msg, "TIME 16") && ui.msg_t > 0u);
    tide_reset(3u);
    CHECK("OCT- reset: K4 says WAIT 2 for DUB", !strcmp(ui.msg, "WAIT 2") && gl.wait == 2u);
    tide_reset(0u);
    CHECK("OCT- reset: K1 says BACK TO ORIGINAL", !strcmp(ui.msg, "BACK TO ORIGINAL"));
}

/* FR7 D2 (b7): OCT- held as a modifier (a PRESETS turn, a knob on TIDE SETTINGS) does nothing more on its release */
static void oct_page(uint32_t graph)
{
    uint32_t pg = 0, pages = sizeof PAGES / sizeof PAGES[0];
    while (pg < pages && PAGES[pg].graph != graph) pg++;
    ui.page = pg; ui.cursor = ui.bank = 0; page_entered(); frames(400);
}
static void test_oct_used(void)
{
    uint32_t pg, v;
    ui_power_on(); frame();
    oct_page(GR_TIDE); song.octave = 0;
    btn_down(B_OCTDN); frame(); turn(EN_PRESET, 1); frames(400); btn_up(B_OCTDN); frames(64);
    CHECK("OCT- held + PRESETS on AUTO TIDE: no octave down on its release", song.octave == 0);
    oct_page(GR_SLOTS); pg = ui.page;
    btn_down(B_OCTDN); frame(); turn(EN_PRESET, 1); frames(400); btn_up(B_OCTDN); frames(64);
    CHECK("OCT- held + PRESETS on MULTIS: the page stays (no HOME on its release)", ui.page == pg);
    oct_page(GR_TIDELIST); jl_sel = JL_AMOUNT; jl_put(JL_AMOUNT, 50);
    btn_down(B_OCTDN); frame(); turn(EN_K2, 1); v = jl_get(JL_AMOUNT); btn_up(B_OCTDN); frames(64);
    CHECK("OCT- held + K2 on TIDE SETTINGS: the turned value stays (no step back on its release)", v != 50u && jl_get(JL_AMOUNT) == v);
}

/* FR13 B5 (b7): a tap-tempo jump on the internal clock while playing keeps the step phase (the position scaled with the beat), as an external clock's
 * tempo change does: no owed steps fired at once, the arp stays on the grid */
static void test_tap_jump(void)
{
    uint32_t ob, nb, p0, p1, a0, a1;
    ui_power_on(); frame();
    song.g[G_BPM] = 120; transport_req = 1u; run(1008);
    ob = beat_samples(); p0 = trk[0].seq_pos; a0 = trk[0].arp_pos;
    ui.tap_n = 0; tempo_tap(); fm1_ms += 273u; tempo_tap();
    nb = beat_samples(); p1 = trk[0].seq_pos; a1 = trk[0].arp_pos;
    CHECK("tap-tempo jump (120 to 220): the step position scales with the beat (no flam of owed steps)",
          song.g[G_BPM] == 220 && nb != ob && p0 && llabs((int64_t)p1 * ob - (int64_t)p0 * nb) <= (int64_t)ob);
    CHECK("tap-tempo jump: the arp's position scales the same (it stays on the grid)",
          a0 >= 0x8000000u || llabs((int64_t)a1 * ob - (int64_t)a0 * nb) <= (int64_t)ob);
    transport_req = 2u; run(64);
}

/* a WILD roll with ARP ON keeps a SEQ Original on SEQ and never draws SEQ for another (morph_roll.c, TIDE_AMODE_KEEP / _END) */
static void test_seq_rule(void)
{
    int8_t o[P_COUNT], end[P_COUNT];
    uint32_t i, seed, kept = 1, drawn = 0, moved = 0;
    uint8_t sv = mrc;
    for (i = 0; i < P_COUNT; i++)
        o[i] = (int8_t)trk[0].p[i];
    mrc = MC_WILD | MC_ARP;
    o[P_AMODE] = AM_SEQ_ID;
    for (seed = 1; seed <= 300u; seed++) {
        morph_roll_pure(o, end, &ENG_ANALOG, 100, seed, 0, 1);
        kept &= end[P_AMODE] == AM_SEQ_ID;
    }
    o[P_AMODE] = 2;
    for (seed = 1; seed <= 300u; seed++) {
        morph_roll_pure(o, end, &ENG_ANALOG, 100, seed, 0, 1);
        drawn += end[P_AMODE] == AM_SEQ_ID;
        moved += end[P_AMODE] != 2;
    }
    mrc = sv;
    CHECK("SEQ rule: a SEQ Original stays SEQ (300 WILD rolls)", kept);
    CHECK("SEQ rule: another arp mode is never rolled into SEQ", !drawn);
    CHECK("SEQ rule:   while WILD still moves the arp mode", moved > 0u);
}

/* owner 2026-11-01: ARP SEQ on PLAY with no key held plays from the last chord held, else C4 (the steps as written); recording changes neither (audit liverec L1) */
static void test_seq_ghost(void)
{
    track_t *t = &trk[0];
    uint32_t i, heard = 0;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    t->p[P_SLEN] = 4;
    memset(t->step, 0, sizeof t->step);
    for (i = 0; i < 4u; i++) { t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = (uint8_t)(60 + 2 * i); t->step[i].vel = 100; }
    t->p[P_AMODE] = AM_SEQ_ID; t->p[P_ARATE] = 5; t->p[P_APROB] = 127; t->p[P_AOCT] = 1;
    memset(tide_chord_n, 0, sizeof tide_chord_n);
    run(320);
    CHECK("seq ghost: stopped, no key: silent as before", !t->arp_note);
    transport_req = 1u;
    for (i = 0; i < 60u; i++) { run(16); heard |= t->arp_note >= 60u && t->arp_note <= 66u; }
    CHECK("seq ghost: PLAY, no key: the steps play from C4, as written", song.playing && heard);
    input_on(t, 48, 100); heard = 0;
    for (i = 0; i < 60u; i++) { run(16); heard |= t->arp_note >= 48u && t->arp_note <= 54u; }
    CHECK("seq ghost: a key held plays as ever (from it)", t->nheld == 1u && heard);
    input_off(t, 48); heard = 0;
    for (i = 0; i < 60u; i++) { run(16); heard |= t->arp_note >= 48u && t->arp_note <= 54u; }
    CHECK("seq ghost: let go, it goes on from that key (the last chord)", !t->nheld && heard);
    {   /* REC armed (audit liverec L1): the stand-in keeps playing, and an ARP SEQ part's arp records nothing, so the pattern is as it was */
        step_t was[NSTEP];
        uint32_t last = 0, changes = 0;
        memcpy(was, t->step, sizeof was);
        song.rec = 1;
        for (i = 0; i < 240u; i++) { run(16); if (t->arp_note && t->arp_note != last) changes++; last = t->arp_note; }
        CHECK("seq ghost: recording: keeps playing, the pattern unchanged", changes >= 8u && !memcmp(was, t->step, sizeof was));
    }
    song.rec = 0;
    transport_req = 2u; run(320);
    CHECK("seq ghost: STOP: silent", !song.playing && !t->arp_note);
    t->p[P_AMODE] = 0;
}

/* audit G08: the stand-in is the part's chord (CHRD MIN7: C Eb G Bb from C4), not a single C4; CHRD OFF stays the single note */
static void test_seq_ghost_chord(void)
{
    track_t *t = &trk[0];
    uint32_t i, root = 0, nch = 0, third = 0, fifth = 0, seventh = 0;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    t->p[P_SLEN] = 4;
    memset(t->step, 0, sizeof t->step);
    for (i = 0; i < 4u; i++) { t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = 60; t->step[i].vel = 100; }
    t->p[P_AMODE] = AM_SEQ_ID; t->p[P_ARATE] = 5; t->p[P_APROB] = 127; t->p[P_AOCT] = 1;
    t->p[P_VOICE] = V_POLY; t->p[P_CHRD] = 7; t->p[P_VOIC] = 0;                    /* MIN7, CLOSE */
    memset(tide_chord_n, 0, sizeof tide_chord_n);
    run(320);
    transport_req = 1u;
    for (i = 0; i < 60u; i++) {
        run(16);
        root |= t->arp_note == 60u;
        nch += t->arp_ch[0] != 0u;
        third |= t->arp_ch[0] == 63u;
        fifth |= t->arp_ch[1] == 67u;
        seventh |= t->arp_ch[2] == 70u;
    }
    printf("seq ghost chord: CHRD MIN7, PLAY, no key: root %u, third %u, fifth %u, seventh %u (blocks with a chord note: %u)\n", root, third, fifth, seventh, nch);
    CHECK("seq ghost: CHRD MIN7, PLAY, no key: the stand-in is C Eb G Bb, not C4 alone", root && third && fifth && seventh);
    t->p[P_CHRD] = 0;
    transport_req = 2u; run(320);
    t->p[P_AMODE] = 0;
}

/* b7 MR2 part B: AUTO TIDE under a multi whose parts would wait for keys (M10 PAD SPLIT: a HOLD ALL pad without steps and an ARP SEQ part; the host build's slot 10 is a test scene, so the parts are set up by hand): with no key down both
 * parts sound within 4 bars, a real key replaces the ghost chord at once, STOP ends it, and a part under no AUTO TIDE stays silent as ever */
static void test_hold_ghost(void)
{
    track_t *a = &trk[0], *b = &trk[1];
    uint32_t i, heard_b = 0, voices;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    /* (M10's two parts, set up by hand: this build's slot 10 is a test scene) part 1 a latched pad with no steps, part 2 an ARP SEQ part */
    memset(a->step, 0, sizeof a->step); memset(b->step, 0, sizeof b->step);
    a->p[P_AMODE] = 0; a->p[P_AHOLD] = 2; a->nheld = a->arp_phys = 0;
    b->p[P_SLEN] = 4;
    for (i = 0; i < 4u; i++) { b->step[i].time = ST_NOTE; b->step[i].n = 1; b->step[i].note[0] = (uint8_t)(60 + 2 * i); b->step[i].vel = 100; }
    b->p[P_AMODE] = AM_SEQ_ID; b->p[P_ARATE] = 5; b->p[P_APROB] = 127; b->p[P_AOCT] = 1; b->p[P_AHOLD] = 2;
    memset(tide_chord_n, 0, sizeof tide_chord_n);
    tide_gh = 0;
    CHECK("hold ghost: part 1 is HOLD ALL without steps or arp", !arp_mode(a) && arp_hold(a) == 2 && !tide_gh_steps(a));
    transport_req = 1u; run(500);                        /* PLAY alone, AUTO TIDE off */
    CHECK("hold ghost: PLAY without AUTO TIDE: the pad waits for keys as ever", song.playing && !a->nheld && !TIDE_GH_ON(0));
    transport_req = 2u; run(500);
    tide_style_apply(STY_DUB);
    morph_musical = 1; morph.cfg = (uint8_t)(morph.cfg & ~MC_PIT);
    glide_launch(1u, 3u, 0u);
    for (i = 0; i < 1000u && !(TIDE_GH_ON(0) && heard_b); i++) {   /* (16 s: more than 4 bars of M10's 97 BPM) */
        run(16);
        heard_b |= b->arp_note != 0u;
    }
    CHECK("hold ghost: AUTO TIDE + PLAY, no key: part 1 latches TIDE's chord and part 2 plays within 4 bars", song.playing && TIDE_GH_ON(0) && a->nheld >= 1u && a->nheld <= 4u && heard_b);
    run(160);
    CHECK("hold ghost:   the chord stays latched, nothing down", a->nheld >= 1u && a->nheld <= 4u && !a->arp_phys);
    voices = gated(a, 200u);
    CHECK("hold ghost:   one voice a latched note", voices == a->nheld);
    input_on(a, 50, 100); input_off(a, 50);
    run(48);
    CHECK("hold ghost: a key replaces the ghost chord at once: the key's note alone, nothing of the ghost left", a->nheld == 1u && a->held[0] == 50u && !TIDE_GH_ON(0));
    voices = gated(a, 200u);
    CHECK("hold ghost:   and no doubled note", voices == 1u);
    run(1500);
    CHECK("hold ghost:   the player's chord is not taken for the ghost's", a->nheld == 1u && !TIDE_GH_ON(0));
    transport_req = 2u; run(500);
    CHECK("hold ghost: STOP: the AUTO TIDE chord ends (the player's latched chord stays for PLAY)", !song.playing && a->nheld == 1u);
    a->nheld = 0; a->arp_phys = 0;
    trk_note_off(a, 50);
    transport_req = 1u; run(1200);
    CHECK("hold ghost: PLAY again: the ghost chord comes back", song.playing && TIDE_GH_ON(0) && a->nheld >= 1u && a->nheld <= 4u);
    transport_req = 2u; run(500);
    CHECK("hold ghost: STOP: the ghost chord ends, no hung voice", !song.playing && !a->nheld && !TIDE_GH_ON(0));
    {   /* a plain key part (HOLD OFF, no arp, no steps; a cleared pattern, M27 EMPTY): silent under AUTO TIDE (owner, 1 December 2026), a key plays as ever;
         * HOLD ALL switched on while it plays brings the chord, switched off ends it */
        uint32_t any = 0;
        a->p[P_AHOLD] = 0; a->nheld = a->arp_phys = 0;
        gl.on = gl.armed = 0;
        glide_launch(1u, 3u, 0u);
        for (i = 0; i < 600u; i++) {
            run(16);
            any |= TIDE_GH_ON(0) | gated(a, 200u);
        }
        CHECK("hold ghost: a plain key part (HOLD OFF, no steps) under AUTO TIDE: silent", song.playing && glide_tide_on() && !any && !a->nheld);
        a->p[P_AHOLD] = 2;
        run(160);
        CHECK("hold ghost:   HOLD ALL switched on while it plays: the ghost chord", TIDE_GH_ON(0) && a->nheld >= 1u && gated(a, 200u) == a->nheld);
        a->p[P_AHOLD] = 0;
        run(500);
        CHECK("hold ghost:   HOLD off again: it ends and stays away, no hung voice", song.playing && !TIDE_GH_ON(0) && !a->nheld && gated(a, 200u) == 0u);
        input_on(a, 50, 100);
        run(48);
        CHECK("hold ghost:   a key plays that note alone", gated(a, 200u) == 1u && gated(a, 50u) == 1u && !TIDE_GH_ON(0));
        input_off(a, 50);
        run(500);
        transport_req = 2u; run(500);
        transport_req = 1u; run(1500);
        CHECK("hold ghost:   the next PLAY: still silent", song.playing && !TIDE_GH_ON(0) && gated(a, 200u) == 0u);
        transport_req = 2u; run(500);
        a->p[P_AHOLD] = 2;
    }
    {   /* a classic arp with nothing held: silent without AUTO TIDE, the ghost chord under it, a key takes over, STOP ends it */
        uint32_t heard = 0;
        gl.on = gl.armed = 0;
        a->p[P_AMODE] = 1; a->p[P_AHOLD] = 0; a->p[P_ARATE] = 5; a->p[P_APROB] = 127; a->p[P_AOCT] = 1;
        transport_req = 1u;
        for (i = 0; i < 120u; i++) { run(16); heard |= a->arp_note != 0u; }
        CHECK("hold ghost: a classic arp, PLAY, no AUTO TIDE, no key: silent as ever", song.playing && !heard);
        transport_req = 2u; run(500);
        glide_launch(1u, 3u, 0u);
        for (i = 0; i < 400u && !heard; i++) { run(16); heard |= a->arp_note != 0u; }
        CHECK("hold ghost: a classic arp, AUTO TIDE, no key: plays the ghost chord", song.playing && heard);
        input_on(a, 48, 100); heard = 0;
        for (i = 0; i < 60u; i++) { run(16); heard |= a->arp_note == 48u; }
        CHECK("hold ghost:   a key held takes over at once", a->nheld == 1u && heard);
        input_off(a, 48);
        transport_req = 2u; run(500);
        CHECK("hold ghost:   STOP: silent", !song.playing && !a->arp_note);
        a->p[P_AMODE] = 0;
    }
    gl.on = gl.armed = 0;
}

/* the ghost chord's notes start in the main loop while the audio interrupt runs the same note code: each note starts with the interrupts off, and what comes in
 * between two of them (the next block; a key; STOP) finds a chord in order. STOP comes as the ONE interrupt after the third note: with no block since the first, that note still
 * waits for its start (voice.c: two new voices a block) */
static uint32_t gi_n, gi_held[16], gi_do;                /* the places so far, the notes latched at each; what comes in: 0 a block at every place, 1 the same and a key after the second note, 2 STOP */
static void ghost_irq(void)
{
    static int32_t out[2 * CTL];
    uint32_t held = trk[0].nheld;
    if (gi_n < 16u)
        gi_held[gi_n++] = held;
    if (held == 2u && gi_do == 1u)
        input_on(&trk[0], 50, 100);
    if (gi_do == 2u) {
        if (held != 3u)
            return;
        transport_req = 2u;
    }
    mix_block(out, CTL);
}
static uint32_t gi_waiting(void)                         /* blocks, the main loop's poll after each, until the chord waits out an engine change; -> its notes that wait */
{
    static int32_t out[2 * CTL];
    uint32_t n;
    for (n = 0; n < 4u && !trk[0].xp_n; n++) {
        mix_block(out, CTL);
        tide_ghost_poll();
    }
    return TIDE_GH_ON(0) ? trk[0].xp_n : 0u;
}
static void test_hold_ghost_irq(void)
{
    track_t *a = &trk[0], *b = &trk[1];
    uint32_t i, k, seen, wait;
    for (k = 0; k < 7u; k++) {
        ui_power_on(); frame();
        transport_req = 2u; run(48);
        memset(a->step, 0, sizeof a->step); memset(b->step, 0, sizeof b->step);
        a->p[P_AMODE] = 0; a->p[P_AHOLD] = 0; a->nheld = a->arp_phys = 0;   /* (HOLD ALL below: until then no ghost chord) */
        a->p[P_VOICE] = V_POLY; a->p[P_CHRD] = 7; a->p[P_VOIC] = 0;   /* (MIN7: four notes) */
        b->p[P_AMODE] = 0; b->p[P_AHOLD] = 0;
        tide_gh = 0;
        tide_style_apply(STY_DUB);
        morph_musical = 1; morph.cfg = (uint8_t)(morph.cfg & ~MC_PIT);
        glide_launch(1u, k < 4u ? 3u : 2u, k < 4u ? 0u : 1u);   /* (4 to 6: the trip moves part 2 alone; a load on a part it moves ends it) */
        for (i = 0; i < 200u && !(glide_tide_on() && song.playing); i++)
            run(16);
        run(160);
        a->p[P_AHOLD] = 2;
        gi_n = 0; gi_do = k;
        at_guard = k < 3u ? ghost_irq : 0;
        tide_ghost_poll();
        at_guard = 0;
        for (i = 0, seen = 0; i < gi_n; i++)
            seen |= 1u << gi_held[i];
        if (!k) {
            if ((seen & 0xFu) != 0xFu)
                printf("  %u places with the interrupts let in, the notes latched there %x (a bit each)\n", gi_n, seen);
            CHECK("hold ghost, the interrupt in between: locked out for one note at a time (0, 1, 2, 3 notes latched as each lock is taken)", (seen & 0xFu) == 0xFu);
        }
        wait = 0;
        if (k == 3u)
            transport_req = 2u;                          /* (the very next block) */
        if (k > 3u) {                                    /* another engine's sound under the chord: its notes wait out the fade (voice.c xp_note) */
            run(480);
            set_engine_of(a, a->engine == ENGI_FM6 ? 0 : ENGI_FM6);
            panic_req |= 1u;
            a->p[P_VOICE] = V_POLY; a->p[P_AHOLD] = 2; a->p[P_AMODE] = 0; a->p[P_CHRD] = 7;
            wait = gi_waiting();
            if (wait != 4u)
                printf("  another engine loaded: %u notes of the chord wait out the fade\n", wait);
            if (k == 4u)
                transport_req = 2u;
            else if (k == 5u)
                input_on(a, 50, 100);
            else
                tide_ghost_poll();                       /* (no voice sounds yet: this pass takes the chord back, a later one starts it again) */
        }
        run(160);
        if (!k)
            CHECK("hold ghost, the interrupt in between: the whole chord, latched, one voice a note", TIDE_GH_ON(0) && a->nheld == 4u && !a->arp_phys &&
                  gated(a, 200u) == 4u && gated(a, 60u) == 1u && gated(a, 63u) == 1u && gated(a, 67u) == 1u && gated(a, 70u) == 1u);
        if (k == 1u) {
            CHECK("hold ghost, a key in between: the key's note alone, nothing of the ghost chord after it", !TIDE_GH_ON(0) && TIDE_GH_HAND(0) && a->nheld == 1u && a->held[0] == 50u &&
                  a->arp_phys == 1u && gated(a, 200u) == 1u && gated(a, 50u) == 1u);
            input_off(a, 50); run(48);
            CHECK("hold ghost, a key in between:   let go, it stays latched", !a->arp_phys && a->nheld == 1u && gated(a, 200u) == 1u);
        }
        if (k == 2u)
            CHECK("hold ghost, STOP after the third note, which still waits for its start: silent, nothing latched", (seen & 8u) && !song.playing && !TIDE_GH_ON(0) && !a->nheld && !a->arp_phys &&
                  gated(a, 200u) == 0u);
        if (k == 3u)
            CHECK("hold ghost, STOP in the block after the chord's start: silent, nothing latched", !song.playing && !TIDE_GH_ON(0) && !a->nheld && !a->arp_phys && gated(a, 200u) == 0u);
        if (k == 4u)
            CHECK("hold ghost, another engine loaded, STOP while the chord waits out the fade: silent, nothing latched", wait == 4u && !song.playing && !TIDE_GH_ON(0) && !a->nheld && gated(a, 200u) == 0u);
        if (k == 5u) {
            CHECK("hold ghost, another engine loaded, a key while the chord waits out the fade: the key's note alone", wait == 4u && !TIDE_GH_ON(0) && a->nheld == 1u && gated(a, 200u) == 1u && gated(a, 50u) == 1u);
            input_off(a, 50);
        }
        if (k == 6u) {
            CHECK("hold ghost, another engine loaded, two passes of the main loop within the fade: the chord that sounds is the ghost's", wait == 4u && TIDE_GH_ON(0) && a->nheld == 4u && gated(a, 200u) == 4u);
            transport_req = 2u; run(160);
            CHECK("hold ghost, another engine loaded, two passes of the main loop within the fade:   STOP ends it", !song.playing && !a->nheld && gated(a, 200u) == 0u);
        }
        transport_req = 2u; run(500);
        gl.on = gl.armed = 0;
    }
    a->p[P_CHRD] = 0;
}

/* GROUND under the ghost chord: it latches the chord as it latches a key (ground_run.c), but that latch ends with the ghost. The panel key of the ghost's own last note (C with CHRD OFF, the
 * chord's top note with MIN7) takes the part over at its FIRST press as every key does, and stops it at the second; HOLD switched off first changes nothing; when AUTO TIDE ends, it ends */
static void gg_key(uint32_t note, uint32_t ms)           /* the panel key of that note, down for ms and up for ms */
{
    uint32_t k;
    for (k = 0; k < 26u && kb_map(&trk[0], k) != note; k++)
        ;
    fm1_in.notes = host_notes = 1u << k;
    run(ms);
    fm1_in.notes = 0;
    run(ms);
}
static void test_hold_ghost_ground(void)
{
    static const char *const W[4] = {"C, CHRD OFF", "the top note, CHRD MIN7", "C, HOLD switched off before it", "AUTO TIDE ends, PLAY goes on"};
    track_t *a = &trk[0], *b = &trk[1];
    char l[128];
    uint32_t i, k;
    for (k = 0; k < 4u; k++) {
        uint32_t top = k == 1u ? 70u : 60u, gh;
        ground_t *S;
        ui_power_on(); frame();
        transport_req = 2u; run(48);
        song.sel = 0;
        init_engine_of(a, ENGI_GROUND); preset_load(a, 0, NENGINES); run(208);
        memset(a->step, 0, sizeof a->step); memset(b->step, 0, sizeof b->step);
        a->p[P_AMODE] = 0; a->p[P_AHOLD] = 0; a->nheld = a->arp_phys = 0;
        a->p[P_CHRD] = k == 1u ? 7 : 0; a->p[P_VOIC] = 0;
        b->p[P_AMODE] = 0; b->p[P_AHOLD] = 0;
        tide_gh = 0;
        tide_style_apply(STY_DUB);
        morph_musical = 1; morph.cfg = (uint8_t)(morph.cfg & ~MC_PIT);
        glide_launch(1u, 2u, 1u);                        /* (the trip moves part 2 alone: GROUND stays what it is) */
        for (i = 0; i < 200u && !(glide_tide_on() && song.playing); i++)
            run(16);
        a->p[P_AHOLD] = 2;
        run(1008);
        S = ground_of(a);
        gh = S && TIDE_GH_ON(0) && S->last == top && gated(a, 200u) == 1u;
        snprintf(l, sizeof l, "hold ghost, GROUND, %s: the ghost chord sounds", W[k]);
        CHECK(l, gh);
        if (!S)
            continue;
        if (k == 2u)
            a->p[P_AHOLD] = 0, run(496);
        if (k == 3u) {
            glide_stop(); run(3008);                     /* (more than the two beats GROUND has after its last note) */
            snprintf(l, sizeof l, "hold ghost, GROUND, %s: it ends with the ghost chord", W[k]);
            CHECK(l, song.playing && !TIDE_GH_ON(0) && gated(a, 200u) == 0u);
        }
        gg_key(top, 800);
        if (!gated(a, 200u) || S->root != 24u + top % 12u)
            printf("  GROUND, %s: note %u pressed once: %u voices, the root %u\n", W[k], top, gated(a, 200u), S->root);
        snprintf(l, sizeof l, "hold ghost, GROUND, %s: the key's first press takes the part over, it sounds on the key's root", W[k]);
        CHECK(l, song.playing && !TIDE_GH_ON(0) && gated(a, 200u) == 1u && S->latch && S->root == 24u + top % 12u);
        if (k != 1u) {
            gg_key(top, 800);
            snprintf(l, sizeof l, "hold ghost, GROUND, %s:   the second press stops it", W[k]);
            CHECK(l, song.playing && gated(a, 200u) == 0u && !S->latch);
        }
        transport_req = 2u; run(500);
        snprintf(l, sizeof l, "hold ghost, GROUND, %s:   STOP: silent", W[k]);
        CHECK(l, !song.playing && !TIDE_GH_ON(0) && gated(a, 200u) == 0u);
        gl.on = gl.armed = 0;
        a->p[P_CHRD] = 0;
    }
    init_engine_of(a, 0);
    run(208);
}

/* owner 2026-11-01: TIDE SETTINGS flickered while playing: a glide moves the part colour, the page is drawn again, and the hidden
 * cards cleared the card row under the list each time */
static void test_settings_flicker(void)
{
    uint32_t pg = 0, tp = 0, pages = sizeof PAGES / sizeof PAGES[0], i, fl = 0;
    static uint16_t ref[240 * 240];
    ui_power_on(); frame();
    while (pg < pages && PAGES[pg].graph != GR_TIDELIST) pg++;
    while (tp < pages && PAGES[tp].graph != GR_TIDE) tp++;
    ui.page = pg; ui.cursor = ui.bank = 0; page_entered(); run(320);
    memcpy(ref, host_screen, sizeof ref);
    gl.mode = GM_WANDER; gl.time = 0; gl.wait = 0;
    glide_launch(1u, morph_mask(0), 0); run(500);
    for (i = 0; i < 120u; i++) { host_fl_begin(); run(16); fl += host_fl_end(0, 240); }
    CHECK("settings flicker: gliding, the page never flashes", glide_running() && fl == 0u);
    glide_stop(); transport_req = 2u; run(320);
    ui.page = tp; page_entered(); run(320);
    ui.page = pg; page_entered(); run(320);
    CHECK("settings flicker: back from AUTO TIDE, no card left in the card row", !memcmp(host_screen + 142 * 240, ref + 142 * 240, 2u * 240u * 66u));
}

/* MR7 (owner 2026-11-09): a hand at bar 20 of a WANDER glide (16-bar trips, ARC on); TIDE takes the fader back on the phrase after
 * 8 untouched bars (bar 28) from where the hand left it; meanwhile the part stays in automatic EVOLVE (sqm_auto) and ARC keeps its place */
static uint32_t mr7_run(int touch, uint8_t *ph, uint8_t *cnt, uint32_t *fad)
{
    uint32_t bar = 0, moved = 0, held = 0, autos = 0, f;
    ui_power_on(); frame();
    project_load(MIDX(1));
    memset(&tarc, 0, sizeof tarc); morph.seed = 0x5EEDu;  /* (both runs from the same arc) */
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_WANDER; gl.time = 4u; gl.wait = 0; gl.on = gl.armed = 0;
    sqm_arc = 1;
    song.g[G_BPM] = 120;
    glide_launch(1u, 1u, 0);
    while (bar < 40u) {
        run(16);
        if (sqm_bar == bar)
            continue;
        bar = sqm_bar;
        ph[bar] = tarc.phase; cnt[bar] = tarc.cnt; fad[bar] = morph_fader_of(0);
        if (getenv("MR7_V")) printf("bar %u touch %d fad %u on %u hw %u hq %u to %u prog %u from %d ph %u cnt %u run %u\n", (unsigned)bar, touch, (unsigned)fad[bar], gl.on, gl.hw[0], gl.hq[0], gl.to, (unsigned)(gl.prog >> 10), gl.from[0][0], tarc.phase, tarc.cnt, tarc.run);
        autos += sqm_auto == 1u;
        if (touch && bar == 20u) {
            f = morph_fader_of(0);
#if TIDE_HOME
            if (touch == 2) {                            /* b22: the panel's MORPH knob that only holds a running glide is PERFORM's knob 1, one fader step a detent (AUTO TIDE's stops it: test_page1_no_hold) */
                perf_enter(); frame();
                turn(EN_K1, f > 30u ? -30 : 30);
                perf_leave(); frame();
            } else
#else
            if (touch == 2) {                            /* 1.0.0-b7: the hand on the MORPH page's K1, two fader steps a detent: 15 detents = the same 30 */
                ui.page = 0; while (PAGES[ui.page].graph != GR_MORPH) ui.page++;
                ui.cursor = ui.bank = 0; page_entered(); frame();
                turn(EN_K1, f > 30u ? -15 : 15);
                ui.page = 0; while (PAGES[ui.page].graph != GR_TIDE) ui.page++;   /* (as the MIDI run: AUTO TIDE's page) */
                page_entered();
            } else
#endif
                morph_push(MQ_FADER, 0u, f > 30u ? f - 30u : f + 30u);   /* (a hand pulls it back: MIDI) */
            run(32);
            held = gl.on && gl.hw[0] == 1u;
        }
    }
    if (touch) {
        uint32_t b, back = 0;
        for (b = 22; b <= 32u && !back; b++)
            if (fad[b] != fad[21])
                back = b;
        moved = back;
        CHECK("MR7: the hand holds the part", held);
    }
    CHECK("MR7: the part stays in automatic EVOLVE (sqm_auto every bar): ARC follows it", autos >= 38u);
    glide_stop(); transport_req = 2u; run(48);
    return moved;
}
/* 1.0.0-b7: HOME's FILTER, RESONANCE and ECHO turned during a glide do not hold it. b22: HOME's four knobs are all the sound's, none holds it; MORPH by hand is knob 1 of AUTO TIDE, where a hand on it
 * while the glide runs stops it for good (two detents) and has the fader: TIDE does not take that back (a hand on PERFORM's MORPH knob or from MIDI still only holds it: mr7_run) */
static void test_page1_no_hold(void)
{
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    song.sel = 0; SEL_BOTH = 0;
    gl.mode = GM_WANDER; gl.time = 4u; gl.wait = 0;
    glide_launch(1u, 1u, 0); run(2000);
    ui.page = 0; while (PAGES[ui.page].graph != GR_MORPH) ui.page++;
    ui.cursor = ui.bank = 0; page_entered(); frame();
#if TIDE_HOME
    {
        const int32_t p0 = morph_view(0, HM_CTL[home_ctl(0, 0)].id);
        uint32_t f;
        turn(EN_K1, p0 > 60 ? -4 : 4); turn(EN_K2, 2); turn(EN_K3, 2); turn(EN_K4, 2); run(64);
        CHECK("page 1: the sound's four knobs turned during a glide do not hold it", song.playing && glide_running() && !gl.hw[0]);
        ui.page = 0; while (PAGES[ui.page].graph != GR_TIDE) ui.page++;
        ui.cursor = ui.bank = 0; page_entered(); run(640);
        turn(EN_K1, 1); turn(EN_K1, 1); turn(EN_K1, 1); run(64);
        f = morph_fader_of(0);
        CHECK("  .. MORPH by hand (knob 1 of AUTO TIDE) stops it, PLAY goes on", song.playing && !glide_running() && f > 0u && f < 127u);
        run(24000);                                      /* (12 bars at 120: TIDE takes a held part back after 8) */
        CHECK("  .. and 12 bars on the fader is still the hand's", song.playing && !glide_running() && morph_fader_of(0) == f);
    }
#else
    turn(EN_K2, 2); turn(EN_K3, 2); turn(EN_K4, 2); run(64);
    CHECK("page 1: FILTER, RESONANCE, ECHO turned during a glide do not hold it", song.playing && glide_running() && !gl.hw[0]);
    turn(EN_K1, 3); run(64);
    CHECK("  .. MORPH (knob 1) does", gl.hw[0] == 1u);
#endif
    glide_stop(); transport_req = 2u; run(48);
}
static void test_hand_returns(void)
{
    uint8_t ph0[64] = {0}, c0[64] = {0}, ph1[64] = {0}, c1[64] = {0};
    uint32_t f0[64] = {0}, f1[64] = {0}, back, same = 1, b;
    char l[120];
    mr7_run(0, ph0, c0, f0);
    back = mr7_run(1, ph1, c1, f1);
    for (b = 1; b < 40u; b++)
        same &= ph0[b] == ph1[b] && c0[b] == c1[b];
    snprintf(l, sizeof l, "MR7: the glide moves again by bar 32 (from bar %u; fader %u at bar 21, %u at 32)", (unsigned)back, (unsigned)f1[21], (unsigned)f1[32]);
    CHECK(l, back >= 28u && back <= 32u);
    CHECK("MR7: ARC's phases equal a run with no touch", same);
    CHECK("MR7: the hand's fader held through bar 27", f1[27] == f1[21]);
    {   /* 1.0.0-b7: the same hand from the panel (b22: PERFORM's knob 1; before, the MORPH page's, half the twisting): TIDE takes it back as from MIDI */
        uint8_t ph2[64] = {0}, c2[64] = {0};
        uint32_t f2[64] = {0}, back2 = mr7_run(2, ph2, c2, f2);
        snprintf(l, sizeof l, "MR7: a hand on the panel's MORPH (30 steps) is taken back by bar 32 (from bar %u; fader %u at 21)", (unsigned)back2, (unsigned)f2[21]);
        CHECK(l, back2 >= 28u && back2 <= 32u && f2[21] == f1[21] && f2[27] == f2[21]);
    }
    {
        char st[48];                                     /* the page says so */
        ui_power_on(); frame();
        transport_req = 2u; run(48);
        song.sel = 0; gl.mode = GM_WANDER; gl.time = 4u; gl.wait = 0;
        glide_launch(1u, 1u, 0); run(4000);
        morph_do(MQ_FADER, 1u, 20u); run(32);
        tide_status(st);
        snprintf(l, sizeof l, "MR7: AUTO TIDE says the hand holds it (\"%s\")", st);
        CHECK(l, !strncmp(st, "HAND  ", 6) && strstr(st, " BAR"));
        ui.page = 0; while (ui.page < sizeof PAGES / sizeof PAGES[0] && PAGES[ui.page].graph != GR_TIDE) ui.page++;
        ui.cursor = ui.bank = 0; page_entered(); ui.force = 1; frame();
        if (getenv("MR7_SHOT")) screen(getenv("MR7_SHOT"));
        glide_stop(); transport_req = 2u; run(48);
    }
}

/* J2: JOURNEY launched with the fader away from A keeps the End B it is heard at (no swap in one block); worst second difference of the
 * output over the 120 blocks after the launch, dBFS (full scale 2^22) */
#ifndef J2_BLOCKS
#define J2_BLOCKS 2756u                                   /* (the launch bar at 120 BPM: 120 blocks of 32 samples are 87 ms, where M02 plays nothing) */
#endif
static double j2_launch(uint32_t fader, int *kept)
{
    static uint32_t acc;
    double worst = 0, pk = 0;
    int32_t to0, to1;
    uint32_t s0, s1, blocks = 0, i;
    int32_t p1 = 0, p2 = 0;
    ui_power_on(); frame();
    project_load(MIDX(1));                                     /* M02 */
    gl.mode = GM_JOURNEY; gl.time = 4u; gl.wait = 2u; gl.on = gl.armed = 0;
    song.sel = 0; SEL_BOTH = 0;
    song.master_q12 = 2048;                              /* (MASTER at its default position, main.c) */
    morph_do(MQ_FADER, 1u, fader); frame();
    transport_req = 1u; run(48);                         /* (PLAY, TIDE idle; C3 E3 G3 held) */
    fm1_in.notes = 0;
    for (uint32_t k = 0; k < 27u; k++)                   /* (the keys, as a player holds them) */
        if (kb_map(&trk[0], k) == 60u || kb_map(&trk[0], k) == 64u || kb_map(&trk[0], k) == 67u)
            fm1_in.notes |= 1u << k;
    run(4000);
    to0 = morph_to_of(0, 1u); s0 = mph[0].seed[1][mph[0].top[1]];
    k1_launch(1);                                        /* JOURNEY GLIDE TO B */
    for (i = 0; i < 2000u && blocks < J2_BLOCKS; i++) {       /* (the launch bar, from its downbeat) */
        int32_t out[2 * CTL];
        acc += (uint32_t)FS * 16u;
        while (acc >= 1000u * CTL) {
            acc -= 1000u * CTL;
            memset(out, 0, sizeof out); song.master_q12 = 2048;
            mix_block(out, CTL);
            if (!gl.armed && gl.on && blocks < J2_BLOCKS) {
                for (uint32_t n = 0; n < CTL; n++) {
                    int32_t x = out[2u * n], d = x - 2 * p1 + p2;
                    double a = d < 0 ? -(double)d : (double)d;
                    if (a > worst) worst = a;
                    if (fabs((double)x) > pk) pk = fabs((double)x);
                    p2 = p1; p1 = x;
                }
                blocks++;
            } else
                p2 = p1 = out[2u * (CTL - 1u)];
        }
        frame();
    }
    to1 = morph_to_of(0, 1u); s1 = mph[0].seed[1][mph[0].top[1]];
    if (getenv("J2_V")) printf("J2v fader %u playing %u on %u armed %u blocks %u i %u pk %.0f worst %.0f\n", (unsigned)fader, song.playing, gl.on, gl.armed, (unsigned)blocks, (unsigned)i, pk, worst);
    *kept = to0 == to1 && s0 == s1;
    fm1_in.notes = 0;
    glide_stop(); transport_req = 2u; run(48);
    return worst > 0 ? 20.0 * log10(worst / 4194304.0) : -200.0;
}
static void test_journey_away_from_a(void)
{
    int k0, k100;
    char l[120];
    double w0 = j2_launch(0u, &k0), w100 = j2_launch(100u, &k100);
    snprintf(l, sizeof l, "J2: JOURNEY from fader 100 keeps End B in the launch bar");
    CHECK(l, k100);
    snprintf(l, sizeof l, "J2: worst second difference in the launch bar: fader 100 %.1f dBFS, fader 0 %.1f dBFS (within 6 dB)", w100, w0);
    printf("%s\n", l);
    CHECK(l, w100 <= w0 + 6.0);
    CHECK("J2: from fader 0 JOURNEY still picks End B at the launch", !k0);
}

/* owner 2026-12-07, the Blipbrain box: CC119 then a PROGRAM CHANGE on a part's channel (DUEL, the part's own channel). A factory sound of the
 * engine the part plays goes on the other MORPH end and one AUTO TIDE trip (TIME, from the next downbeat) glides there, notes kept, MODE and
 * untouched; the next armed one glides back. Unarmed, another engine, CC119 0, or AUTO TIDE's own trip running: the PC loads as ever */
static uint32_t box_bank = 1;
static void box_pc(uint32_t ch, uint32_t arm, uint32_t slot)
{
    midi_control(ch, 0, 0);
    midi_control(ch, 32, box_bank);
    if (arm)
        midi_control(ch, 119, 4);
    midi_pc(ch, slot);
    run(32);
}
static void test_box_glide(void)
{
    uint32_t ch, e0, e, fk, k, s1 = 0, s2 = 0, so = 0, f1 = 0, f2 = 0, mid;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT; duell_mode = DM_SPLIT;
    run(48);
    gl.on = gl.armed = 0; gl.time = 0; gl.wait = 0; gl.mode = GM_JOURNEY;   /* (the owner's AUTO TIDE settings: they must not change) */
    song.g[G_BPM] = 120;                                 /* (1 bar: 2 s) */
    ch = trk_midi_ch(0);
    e0 = trk[0].eng_req;
    for (k = 0; k < UP_BANK && (!s2 || !so); k++) {      /* two factory slots on part 1's engine (not its sound now), one on another engine */
        if (up_used(k) || !sl_fac(k, &e, &fk))
            continue;
        if (eng_safe(e) == e0 && fk != trk[0].preset) {
            if (!s1) s1 = k + 1u, f1 = fk;
            else if (!s2 && fk != f1) s2 = k + 1u, f2 = fk;
        } else if (eng_safe(e) != e0 && !so)
            so = k + 1u;
    }
    CHECK("box glide: (the slots for the test: two on part 1's engine, one on another)", s1 && s2 && so && duell_mode == DM_SPLIT);
    transport_req = 1u; run(500);
    input_on(&trk[0], 60, 100);
    run(32);
    box_pc(ch, 1, s1 - 1u);
    CHECK("box glide: armed PC, same engine: queued for the next downbeat, the new sound on End B, nothing loaded, the note sounds",
          gl.on && gl_box && gl.mask == 1u && gl.to == 1u && morph_fader_of(0) == 0u && morph_to_of(0, 1u) == (int32_t)f1 &&
          trk[0].eng_req == e0 && gated(&trk[0], 60) == 1u);
    CHECK("box glide:   AUTO TIDE's MODE stays", gl.mode == GM_JOURNEY);
    run(2000 + 1000);
    mid = morph_fader_of(0);
    CHECK("box glide:   from the downbeat it moves, the note still sounding", mid > 0u && mid < 127u && gated(&trk[0], 60) == 1u);
    run(3000);
    CHECK("box glide:   one trip (TIME 1 bar): at B and stopped, the note still sounding, the engine the same",
          !gl.on && morph_fader_of(0) == 127u && gated(&trk[0], 60) == 1u && trk[0].eng_req == e0);
    box_pc(ch, 1, s2 - 1u);
    CHECK("box glide: the next armed PC goes back: its sound on End A", gl.on && gl_box && gl.to == 0u && morph_to_of(0, 0u) == (int32_t)f2);
    run(6000);
    CHECK("box glide:   at A, stopped", !gl.on && morph_fader_of(0) == 0u && gated(&trk[0], 60) == 1u);
    input_off(&trk[0], 60);
    box_pc(ch, 0, s1 - 1u);
    run(64);
    CHECK("box glide: an unarmed PC loads as ever (the part plays that sound, no trip)", !gl.on && trk[0].preset == f1 && trk[0].eng_req == e0);
    midi_control(ch, 119, 9);
    midi_control(ch, 119, 0);
    box_pc(ch, 0, s2 - 1u);
    run(64);
    CHECK("box glide: CC119 0 disarms: a load", !gl.on && trk[0].preset == f2);
    box_pc(ch, 1, so - 1u);
    run(600);
    CHECK("box glide: armed, another engine: a load (no trip)", !gl.on && trk[0].eng_req != e0);
    box_pc(ch, 0, s1 - 1u);
    run(600);
    glide_launch(1u, morph_mask(0), 0);
    run(32);
    box_pc(ch, 1, s2 - 1u);
    run(64);
    CHECK("box glide: AUTO TIDE's own trip running: the armed PC loads, the trip is not the box's", !gl_box && trk[0].preset == f2);
    glide_stop();
    run(64);
    transport_req = 2u; run(48);                         /* (a sound is saved while PLAY is stopped) */
    trk[0].p[P_REL] = 55;                                /* banks 3 and 4: the factory sound whatever is saved on its place (here on s1), to glide into as well */
    CHECK("box glide: (a saved sound on the first one's place)", !up_patch_save_part(0, s1 - 1u) && up_used(s1 - 1u));
    transport_req = 1u; run(500);
    box_pc(ch, 0, s2 - 1u);
    run(64);
    box_bank = 3u;
    box_pc(ch, 1, s1 - 1u);
    CHECK("box glide: bank 3, armed, a saved sound on the place: the factory sound glides in, nothing is loaded", gl.on && gl_box && gl.to == 1u && morph_to_of(0, 1u) == (int32_t)f1 && trk[0].preset == f2);
    glide_stop();
    box_bank = 1u;
    box_pc(ch, 1, s1 - 1u);
    run(64);
    CHECK("box glide:   bank 1, armed: the saved one is loaded, as ever", !gl.on && trk[0].user == s1 && trk[0].p[P_REL] == 55);
    box_bank = 3u;
    box_pc(ch, 0, s1 - 1u);
    run(64);
    CHECK("box glide:   bank 3, not armed: the factory sound is loaded", !gl.on && !trk[0].user && trk[0].preset == f1 && trk[0].eng_req == e0 && up_used(s1 - 1u));
    box_bank = 4u;
    box_pc(ch, 0, 46u);
    run(64);
    CHECK("box glide:   bank 4, program 46: #175, GROUND", !gl.on && !trk[0].user && trk[0].eng_req == ENGI_GROUND && !trk[0].preset);
    box_bank = 5u;
    box_pc(ch, 0, s1 - 1u);
    run(64);
    CHECK("box glide:   bank 5: ignored", trk[0].eng_req == ENGI_GROUND);
    box_bank = 1u;
    transport_req = 2u; run(48);
    sl_restore(s1 - 1u);
    transport_req = 2u; run(48);
    ui_mode_set = DM_LAYER; duell_mode_req = DM_LAYER; duell_mode = DM_LAYER;
    run(48);
}

/* owner's rig (2026-12-07): the TR-6S clocks the box, the box passes the clock to the FM-1 but no Start, so the FM-1 stays stopped. A box glide
 * still moves on that clock (from the next beat), waits while no clock comes, and AUTO TIDE's own trips still need PLAY */
static uint32_t ck_pulse;
static void run_clock(uint32_t ms, uint32_t on)
{
    for (uint32_t i = 0; i < ms / 16u; i++) {
        uint32_t due = (fm1_ms + 16u) * 48u / 1000u;    /* (120 BPM: 48 pulses a second) */
        while (on && ck_pulse < due) {
            midi_enqueue(0xFu | 0xF8u << 8, 1u);
            ck_pulse++;
        }
        if (!on)
            ck_pulse = (fm1_ms + 16u) * 48u / 1000u;
        run(16);
    }
}
static void test_box_glide_clock(void)
{
    uint32_t ch, e0, e, fk, k, s1 = 0, s2 = 0, f1 = 0, f2 = 0, mid;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT; duell_mode = DM_SPLIT;
    run(48);
    gl.on = gl.armed = 0; gl.time = 0; gl.wait = 0; gl.mode = GM_JOURNEY; 
    song.g[G_BPM] = 120;
    song.g[G_CLOCK] = 1;                                 /* (the USB clock, as from the box) */
    ck_pulse = fm1_ms * 48u / 1000u;
    ch = trk_midi_ch(0);
    e0 = trk[0].eng_req;
    for (k = 0; k < UP_BANK && !s2; k++) {
        if (up_used(k) || !sl_fac(k, &e, &fk) || eng_safe(e) != e0 || fk == trk[0].preset)
            continue;
        if (!s1) s1 = k + 1u, f1 = fk;
        else if (fk != f1) s2 = k + 1u, f2 = fk;
    }
    run_clock(1000, 1);
    CHECK("box glide, clock only: (the FM-1 stopped, an external clock arriving)", !song.playing && clock_src() && midi_clock.have_pulse && s1 && s2);
    box_pc(ch, 1, s1 - 1u);
    CHECK("box glide, clock only: an armed PC is taken (new sound on End B), nothing loaded", gl.on && gl_box && morph_to_of(0, 1u) == (int32_t)f1 && trk[0].eng_req == e0);
    run_clock(1500, 1);
    mid = morph_fader_of(0);
    CHECK("box glide, clock only:   it moves on the clock, without a Start", !song.playing && mid > 0u && mid < 127u);
    run_clock(2500, 1);
    CHECK("box glide, clock only:   and arrives at B, one trip", !gl.on && morph_fader_of(0) == 127u);
    box_pc(ch, 1, s2 - 1u);
    run_clock(3000, 0);
    CHECK("box glide, clock only: no clock: it waits where it is", gl.on && morph_fader_of(0) == 127u && morph_to_of(0, 0u) == (int32_t)f2);
    run_clock(4000, 1);
    CHECK("box glide, clock only:   the clock back: it goes on and arrives at A", !gl.on && morph_fader_of(0) == 0u);
    glide_launch(1u, morph_mask(0), 0);
    run_clock(3000, 1);
    CHECK("box glide, clock only: AUTO TIDE's own trip still waits for PLAY (no Start: it does not move)", gl.on && !gl_box && morph_fader_of(0) == 0u);
    glide_stop();
    song.g[G_CLOCK] = 0;
    run(48);
    ui_mode_set = DM_LAYER; duell_mode_req = DM_LAYER; duell_mode = DM_LAYER;
    run(48);
}

/* b22: DISTANCE stays with the part as its ducker does: a factory sound by program change, plain (test_box_far) or gliding, leaves the part where it stands in the
 * room, on both MORPH ends (End B is rolled inside the load: a value put back after it would leave End B at 0, and the fader would pull the part forward). The next
 * load still finds the part as the last one left it (undo.after), so UNDO keeps its copy from before the first. A sound loaded on the unit and a saved one bring their own */
static int32_t far_b(uint32_t p) { return *morph_bval(morph_ready(p), XW_BASE + X_FAR); }
static void test_box_far(void)
{
    uint32_t ch, e, fk, k, same = 0, other = 0, su = 0, e0, first;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT; duell_mode = DM_SPLIT;
    run(48);
    gl.on = gl.armed = 0;
    ch = trk_midi_ch(0);
    e0 = trk[0].eng_req;
    first = slot_of(&trk[0]);
    for (k = 0; k < UP_BANK; k++) {
        if (up_used(k) || !sl_fac(k, &e, &fk))
            continue;
        if (eng_safe(e) == e0 && fk != trk[0].preset && !same) same = k + 1u;
        else if (eng_safe(e) != e0 && !other && ds_value(ds_get(e, fk), P_DKDEP, 0) > 0) other = k + 1u;   /* (one with a ducker of its own: PUMP) */
        else if (same && other && !su) su = k + 1u;
    }
    XV(&trk[0], X_FAR) = 20;
    CHECK("box far: (a sound of the part's engine, one of another with a ducker of its own, and one saved with DISTANCE 20)", same && other && su && up_store_trk(&trk[0], su - 1u, "FAR 20", 0) == 3 && up_used(su - 1u));   /* (3: no flash in this build, kept in RAM) */
    XV(&trk[0], X_FAR) = 64;
    XV(&trk[1], X_FAR) = 33;
    box_pc(ch, 0, same - 1u);
    CHECK("box far: a factory sound by program change keeps the part's DISTANCE, End B's too", XV(&trk[0], X_FAR) == 64 && far_b(0) == 64);
    CHECK("box far:   .. and the part is as the load left it (UNDO)", undo.keep && track_sig(&trk[0]) == undo.after);
    box_pc(ch, 1, first);
    CHECK("box far: an armed one, gliding to End B, keeps it on both ends", gl.on && gl_box && XV(&trk[0], X_FAR) == 64 && far_b(0) == 64);
    glide_stop();
    run(48);
    trk[0].p[P_DKSRC] = 2; trk[0].p[P_DKDEP] = 60;
    box_pc(ch, 0, other - 1u);
    run(400);
    CHECK("box far: one of another engine too, the part's ducker over the sound's own; part 2's DISTANCE is untouched", trk[0].eng_req != e0 && XV(&trk[0], X_FAR) == 64 && far_b(0) == 64 &&
          trk[0].p[P_DKSRC] == 2 && trk[0].p[P_DKDEP] == 60 && XV(&trk[1], X_FAR) == 33);
    box_pc(ch, 0, su - 1u);
    CHECK("box far: a saved sound brings its own (20)", XV(&trk[0], X_FAR) == 20);
    XV(&trk[0], X_FAR) = 64;
    song.sel = 0;
    (void)sl_load(same - 1u);
    CHECK("box far: a factory sound loaded on the unit starts near (0), its ducker off", XV(&trk[0], X_FAR) == 0 && far_b(0) == 0 && trk[0].p[P_DKSRC] == 3);
    XV(&trk[1], X_FAR) = 0;
    (void)sl_restore(su - 1u);
    ui_mode_set = DM_LAYER; duell_mode_req = DM_LAYER; duell_mode = DM_LAYER;
    run(48);
}

/* owner 2026-12-07: "pump should be applied considerably, maybe over midi, kick pump -> yes definitely". The ducker is the part's: a sound load and a
 * box glide keep it (SRC MIDI, DEPTH 60 % here), and the kick note on the SIDECHAIN channel ducks the part */
static uint32_t duck_busy(uint32_t p) { return duck_st[p].ph != 0u || duck_st[p].dn != 0; }
static void test_box_pump(void)
{
    uint32_t ch, e0, e, fk, k, s1 = 0, s2 = 0, f1 = 0, i, quiet = 1;
    ui_power_on(); frame();
    transport_req = 2u; run(48);
    ui_mode_set = DM_SPLIT; duell_mode_req = DM_SPLIT; duell_mode = DM_SPLIT;
    run(48);
    gl.on = gl.armed = 0; gl.time = 0; gl.wait = 0;
    song.g[G_BPM] = 120;
    ch = trk_midi_ch(0);
    e0 = trk[0].eng_req;
    for (k = 0; k < UP_BANK && !s2; k++) {
        if (up_used(k) || !sl_fac(k, &e, &fk) || eng_safe(e) != e0 || fk == trk[0].preset)
            continue;
        if (!s1) s1 = k + 1u, f1 = fk;
        else if (fk != f1) s2 = k + 1u;
    }
    trk[0].p[P_DKSRC] = 2; trk[0].p[P_DKDEP] = 60;       /* (DUCK SRC MIDI, DEPTH 60 %: the owner's part) */
    sc_midi[0] = 9; sc_midi[1] = 36;                     /* (SIDECHAIN P1: channel 10, note 36: the defaults) */
    box_pc(ch, 0, s1 - 1u);
    run(200);
    CHECK("box pump: a plain sound load keeps the part's ducker (SRC MIDI, DEPTH 60)", trk[0].preset == f1 && trk[0].p[P_DKSRC] == 2 && trk[0].p[P_DKDEP] == 60);
    transport_req = 1u; run(500);
    box_pc(ch, 1, s2 - 1u);
    run(3000);
    CHECK("box pump: mid-glide the ducker is still the part's", gl.on && gl_box && morph_view(0, P_DKSRC) == 2 && morph_view(0, P_DKDEP) == 60);
    run(3500);
    CHECK("box pump: after the glide too", !gl.on && morph_fader_of(0) == 127u && morph_view(0, P_DKSRC) == 2 && morph_view(0, P_DKDEP) == 60);
    for (i = 0; i < 40u; i++) {
        run(16);
        quiet &= !duck_busy(0);
    }
    midi_enqueue(0x9u | 0x99u << 8 | 36u << 16 | 100u << 24, 1u);   /* (the box's kick: channel 10, note 36) */
    run(16);
    CHECK("box pump: no kick, no duck (SRC MIDI); the kick note on channel 10 ducks part 1", quiet && duck_busy(0));
    transport_req = 2u; run(48);
    trk[0].p[P_DKSRC] = 3; trk[0].p[P_DKDEP] = 0;
    ui_mode_set = DM_LAYER; duell_mode_req = DM_LAYER; duell_mode = DM_LAYER;
    run(48);
}

int main(void)
{
    uint32_t q[MQ_N], n;
    char name[40];
    map_info_t info;
    ui_power_on(); frame();
    song.playing = song.rec = 0;
    SEL_BOTH = 0;
    gl.mode = GM_ONCE; gl.on = gl.armed = 0;
    mq_r = mq_w = 0;
    memset(midi_tide_fired, 0, sizeof midi_tide_fired);
    CHECK("new targets append to stock IDs (b21: SEQ's code a spare)", MAP_T_GLIDE == MAP_T_RES_SMART + 1u && MAP_T_SPARE_SEQ == MAP_T_GLIDE + 1u);
    CHECK("GLIDE can be assigned to part 2", map_set(80, MAP_T_GLIDE, MAP_R_PART2, MAP_W_TYPED, 1, 0) == MAP_OK);
    CHECK("the old SEQ code is refused (b21)", map_set(81, MAP_T_SPARE_SEQ, MAP_R_PART2, MAP_W_TYPED, 1, 0) != MAP_OK);
    CHECK("GLIDE rejects a global rule", !map_rule_ok(MAP_T_GLIDE, MAP_R_GLOBAL));
    map_name(MAP_LINE(MAP_T_GLIDE, MAP_R_PART2, MAP_W_TYPED), name);
    CHECK("GLIDE has a map label", !strcmp(name, "GLIDE"));
    map_target_info(MAP_T_GLIDE, &trk[1], &info);
    CHECK("GLIDE is advertised as an action", info.kind == MAP_K_ACTION);

    midi_map_cc(3, &trk[0], 80, 0);
    midi_map_cc(3, &trk[0], 80, 20);
    n = morph_pop(q);
    CHECK("staying in A queues one launch", n == 1 && (q[0] & 255u) == MQ_GLIDE && (q[0] >> 16) == 0);
    CHECK("the queued part follows the map", n == 1 && ((q[0] >> 8) & 255u) == 1u);
    midi_map_cc(3, &trk[0], 80, 64);
    CHECK("neutral queues nothing", morph_pop(q) == 0);
    midi_map_cc(3, &trk[0], 80, 100);
    morph_poll();
    CHECK("B dispatch starts part 2's glide", gl.to == 1 && gl.mask == 2 && gl.pi == 1 && gl.on);
    midi_map_cc(3, &trk[0], 80, 127);
    CHECK("staying in B queues nothing", morph_pop(q) == 0);
    midi_map_cc(3, &trk[0], 80, 42);
    n = morph_pop(q);
    CHECK("crossing directly back to A retriggers", n == 1 && (q[0] >> 16) == 0);
    midi_map_cc(4, &trk[0], 80, 42);
    CHECK("zone latches are independent per channel", morph_pop(q) == 1);

    CHECK("GLIDE can also be assigned to part 1", map_set(82, MAP_T_GLIDE, MAP_R_PART1, MAP_W_TYPED, 1, 0) == MAP_OK);
    midi_map_cc(3, &trk[0], 82, 42);
    n = morph_pop(q);
    CHECK("same-channel part controllers have independent latches", n == 1 && ((q[0] >> 8) & 255u) == 0);
    midi_tide(3, NSHOWN, MAP_T_GLIDE, 0);
    CHECK("hidden tracks cannot launch a shown part", morph_pop(q) == 0);

    song.sel = 0; gl.on = gl.armed = 0;
    perf_enter();
    CHECK("PERFORM labels match its actions", !strcmp(PF_NAME[PF_ROLLA], "GLIDE A") && !strcmp(PF_NAME[PF_ROLLB], "GLIDE B"));
    perf_roll_n[1]++; perf_input(0, fm1_ms, 0);
    CHECK("PERFORM B launches a glide", gl.on && gl.to == 1 && gl.mask == 1);
    perf_roll_n[0]++; perf_input(0, fm1_ms, 0);
    CHECK("PERFORM A launches a glide", gl.on && gl.to == 0 && gl.mask == 1);
    frame();
    const char *shot = getenv("DUELL_TEST_SCREENSHOT");
    if (shot) screen(shot);
    gl.on = gl.armed = 0; perf_leave();
    btn_down(B_SEQ); frames(800);
    CHECK("SEQ tools opens with KEEP available", ui.layer == LAYER_SEQ && tl_cell(TL_KEEP));
    if (shot) screen("build/tide-seq-tools.ppm");
    btn_up(B_SEQ); frame();
    uint32_t pg=0, pages=sizeof PAGES/sizeof PAGES[0];
    while(pg<pages && PAGES[pg].graph!=GR_ROLL) pg++;
    CHECK("STEP page is reachable", pg<pages);
    if (pg<pages) {
        ui.page=pg; ui.cursor=ui.bank=0; page_entered();
        trk[0].p[P_SLEN]=16;
        memset(trk[0].step,0,sizeof trk[0].step);
        for(uint32_t k=0;k<16;k+=4) {
            trk[0].step[k].time=ST_NOTE; trk[0].step[k].n=1;
            trk[0].step[k].note[0]=(uint8_t)(60+k/2);
            trk[0].step[k].vel=100;
        }
        ui.force=1; frame();
        if (shot) screen("build/tide-step.ppm");
    }
    if (shot) {
        splash_frame(5,0); screen("build/tide-splash.ppm");
        ui.menu=2; ui.menu_scroll=1; ui.force=1; frame();
        screen("build/tide-about.ppm");
    }
    test_glide_transport();
    test_box_glide();
    test_box_glide_clock();
    test_box_pump();
    test_box_far();
    test_twist_stop();
    test_oct_reset_style();
    test_knob_steps();
    test_wait_off_in_hold();
    test_time_mid_trip();
    test_glide_beat_crossed();
    test_wait_off_paused();
    test_both_takeover();
    test_multi_keeps_roll_rows();
    test_both_apart();
    test_wait_edit_running();
    test_takeover_symmetric();
    test_takeover_routes();
    test_seq_rule();
    test_seq_ghost();
    test_seq_ghost_chord();
    test_hold_ghost();
    test_hold_ghost_irq();
    test_hold_ghost_ground();
    test_settings_flicker();
    test_hand_returns();
    test_page1_no_hold();
    test_journey_away_from_a();
    test_oct_used();
    test_tap_jump();
    printf("tidecontrols: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
