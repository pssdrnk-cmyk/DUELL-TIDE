/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca UI input: LEDs, knobs and buttons, SEQ step entry, panel setup. */
#define KR_QUIET_MS 300u
static uint8_t kr_on[4];                                /* knob k: a reset happened, its detents are ignored while it goes on */
static uint32_t kr_t[4];
/* knob k's detents swallowed after a reset or a jump (kr_on) until it has been still KR_QUIET_MS: 1 = swallow this detent */
__attribute__((noinline)) static uint32_t kr_quiet(uint32_t k)
{
    if (!kr_on[k])
        return 0;
    if (fm1_ms - kr_t[k] < KR_QUIET_MS) {
        kr_t[k] = fm1_ms;
        return 1;
    }
    kr_on[k] = 0;
    return 0;
}
#include "ui_name.c"                                    /* NAME: naming user presets and projects */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

/* PLAY's second, green LED (its key-matrix LED is the red one): not in the key matrix (no key there), found on the hardware at column 8, row PA9 (bit 1) */
#define LED_PLAY_GREEN ((8u << 3) | 1u)
static void led_clear(uint8_t *nl, uint32_t id)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF)
        nl[q >> 3] &= (uint8_t)~(1u << (q & 7u));
}

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_FX, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_HOME};   /* MIXER: HOME's; REC is transport */

static uint32_t cur_fam(void) { return cur_page()->fam; }

static int layer_set_open(void);                       /* (ui_layer.c) */
static int ly_keys(uint32_t l);                        /* (ui_layer.c: layer l takes the keys; 0: they stay notes, the QUICK EDIT layers) */
static void glo_knob(uint32_t k, int32_t s);            /* (ui_layer.c: GLO's MIXER page and QUICK GLO: KNOB 1 LEVEL 1, 2 LEVEL 2, 3 PAN 1, 4 PAN 2) */
/* the OCT LEDs, bit 0 OCT- lit, bit 1 OCT+ lit, OCT_BREATH OCT+ breathing (can be pressed: dark .. ~60 %,
 * hal/fm1_input.h fm1_led_breath). In the dialogs and on action pages OCT- (back) is lit and OCT+ breathes
 * while it would do something; the menu: on a value row OCT- and OCT+ both breathe while that way has a value to go to,
 * on CALIBRATION / ABOUT OCT+ breathing alone (opens), in ABOUT OCT- lit (back); elsewhere the octave shift */
#define OCT_BREATH 4u
#define OCT_BREATH_DN 8u                                /* OCT- breathing (the menu: the previous value) */
static uint32_t oct_leds(void)
{
    if (name_on() && !ui.confirm && !ui.menu)           /* NAME: OCT- cancels, OCT+ (breathing) writes */
        return 1u | OCT_BREATH;
    if (layer_set_open())                               /* a SET layer: OCT- puts back (UNDO), OCT+ nothing */
        return 1u;
    if (ui.menu && !ui.confirm)
        return ui.menu >= 2u ? 1u :                    /* (TEST, ABOUT: OCT- back, lit) */
               !menu_valued(ui.menu_sel) ? OCT_BREATH :  /* BUTTON MAP / TEST / GUIDE / ABOUT / ERASE DATA: OCT+ opens */
               (menu_step(ui.menu_sel, -1) != menu_get(ui.menu_sel) ? OCT_BREATH_DN : 0u) |   /* a value: each */
               (menu_step(ui.menu_sel, 1) != menu_get(ui.menu_sel) ? OCT_BREATH : 0u);         /* way it can go */
    if (ui.confirm || act_cols())
        return 1u | (ui.confirm || act_ready() ? OCT_BREATH : 0u);
    return (song.octave < 0 ? 1u : 0u) | (song.octave > 0 ? 2u : 0u);
}

/* an ARP playing on any part flashes the ARP button on the beat, the bar's first beat longer: 1 lit, 0 dark,
 * 2 no ARP playing */
static uint32_t arp_led(void)
{
    uint32_t k, on = 0, b = beat_samples();
    for (k = 0; k < NPART; k++)
        on |= arp_mode(&trk[k]) && trk[k].nheld;      /* (as it plays now: MODULES' ARP OFF, no flash) */
    return !on ? 2u : beat_pos < (beat_n ? b / 6u : b / 2u);
}

/* the keys of the notes MIDI IN (USB and TRS, routed by ROUT) holds on track t, bit k = key k: as
 * play_leds, where the keys play that note at the octave now, the lowest key that gives it; a note no key plays is
 * not shown. Read from midi_control.c's own state (midi_note_held: the notes each channel holds for the track, the
 * pedal's too, and the tones of MIDI chords): no state here; nothing to do while MIDI holds none of the track's */
static uint32_t midi_leds(const track_t *t)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!midi_owners[trk_index(t)])
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)midi_note_held(t, note) << k;
    }
    return m;
}

/* the keys of the notes the selected track's sequencer and ARP sound now, bit k = key k: where the keys
 * play that note (kb_map: the octave, TRN, OFF-SCALE SNAP), the lowest key that gives it (SNAP
 * lets the keys beside a scale note give it too); a note no key plays is not shown. A snapshot of the ISR's seq_notes /
 * arp_note (arp_ch): no state of its own, nothing to do while nothing sounds */
static uint32_t play_leds(void)
{
    const track_t *t = TSEL;
    uint8_t s[4 + 4];
    uint32_t n = t->seq_n < 4u ? t->seq_n : 4u, i, k, note, used = 0, m = 0, hit;
    for (i = 0; i < n; i++)
        s[i] = t->seq_notes[i];
    if (t->arp_note | (t->arp_nz & 1u))
        s[n++] = t->arp_note;
    for (i = 0; i < 3u; i++)                            /* (the ARP's CHORD) */
        if (t->arp_ch[i] || ((t->arp_nz >> (i + 1u)) & 1u))
            s[n++] = t->arp_ch[i];
    for (k = 0; n && k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0, hit = 0; i < n; i++)
            if (s[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                hit = 1;
            }
        m |= hit << k;
    }
    return m | midi_leds(t);
}

/* On SEQ > STEP (the piano roll) while stopped, the keys of the
 * notes stored in the cursor step, bit k = key k: as play_leds, where the keys play that note now (kb_map: the
 * octave, TRN, OFF-SCALE), the lowest key that gives it; a note no key plays is not shown, nor a REST step's. Playing,
 * the keys show what plays (play_leds) instead. Read from the step: no state of its own */
static uint32_t step_leds(void)
{
    const track_t *t = TSEL;
    const step_t *st;
    uint32_t i, k, note, used = 0, m = 0;
    if (ui.menu || ui.confirm || !song.seq_mode || cur_page()->graph != GR_ROLL || song.playing ||
        ui.cursor >= NSTEP)
        return 0;
    st = &t->step[ui.cursor];
    if (!st->n || st->time == ST_REST)
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        for (i = 0; i < st->n && i < 4u; i++)
            if (st->note[i] == note && !((used >> i) & 1u)) {
                used |= 1u << i;
                m |= 1u << k;
            }
    }
    return m;
}

/* 1: the keys show a map of their own (NAME, a layer's map: SCL's scale, FX), lit or
 * dark; 0: the keys held and the notes playing, over the idle glow */
static int perf_leds_on(void) { return ui.perf && !ui.layer && !ui.menu && !ui.confirm && !name_on(); }   /* (PERFORM's map) */
static int keys_own(void)
{
    return (name_on() && !ui.menu) || ly_keys(ui.layer) || perf_leds_on();   /* (a QUICK EDIT layer: the keys play, as on the page) */
}

/* While the GLOBAL scale (ROOT, SCALE; core.h) is not CHROMATIC the keys show it
 * (MENU > SCALE LEDS AUTO, the default; OFF takes it away): bit k = key k, as the keys play now: the note a key gives with
 * TRN (OFF-SCALE SNAP: the keys outside the scale play a scale note, so only these are lit; PLAY: they play as they are).
 * *root: the keys of the scale's root. None with CHROMATIC (every key is in the scale: nothing to tell apart; the keys are
 * as without it) */
static uint32_t scale_leds(uint32_t *root)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, r = 0, mask = scale_mask(t);
    int32_t pc;
    *root = 0;
    if ((ui_rec_prefs & (PREF_SCALE_LEDS_OFF >> 8)) || (mask & 0xFFFu) == 0xFFFu)
        return 0;
    for (k = 0; k < 27u; k++) {
        pc = 53 + (int32_t)k + t->p[P_TRANS];
        pc = ((pc - root_of(t)) % 12 + 12) % 12;
        m |= ((mask >> pc) & 1u) << k;
        r |= (uint32_t)(pc == 0) << k;
    }
    *root = r & m;
    return m;
}

static uint32_t song_leds(void);
/* MENU > ANIM IDLE: after IDLE_LEDS_MS without panel input (ui.c scrn.idle: a button or key
 * pressed or held, a knob turned; what SCREEN OFF counts) the LEDs play the idle animation (hal/fm1_led_anim.h
 * fm1_idle_level: a soft light drifting over the keys and back, the buttons breathing with it; the scan draws it,
 * hal/fm1_input.h fm1_led_idle_start). Only with nothing going on: stopped (no count-in, no song, nothing armed or
 * waiting to start), no layer (held or locked), menu, dialog, NAME or UPDATE countdown, no key held or lit by the
 * selected track (MIDI IN notes), not with ANIM OFF. Any input ends it at once and is not swallowed (as SCREEN OFF's
 * wake would be): a key or a button down ends it in the scan before its next frame (the press acts as ever), a knob
 * here (the turn acts as ever); so does the transport starting (MIDI Start, the editor) or anything above. 1 = it has
 * the LEDs (ui_leds writes none). A dialog or the count-in count as input, as for SCREEN OFF (ui.c scr_frame) */
#define IDLE_LEDS_MS 60000u
static int idle_leds(void)
{
    int due = (ui_idle & 1u) && !(ui_prefs & PREF_ANIM_OFF) && !song.playing && !seq_counting() &&
              !song.rec && !transport_req && !ui.layer && !ui.lock && !ui.menu && !ui.confirm && !ui.uboot && !name_on() &&
              !(fm1_in.notes | fm1_in.buttons) && !panel_moved && !play_leds() && fm1_ms - scrn.idle >= IDLE_LEDS_MS;
    if (!due) {
        if (fm1_led_idle_on())
            fm1_led_anim_stop();
        return 0;
    }
    if (!fm1_led_anim_on())                            /* (not over the power-on sweep) */
        fm1_led_idle_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
    return fm1_led_idle_on();
}
/* CHORD live lighting: in chord mode the keys of the notes the held keys' chords sound (ui_graph.c chord_sounding), bit k = key k: as midi_leds, where the
 * keys play that note now (kb_map: the octave, TRN, OFF-SCALE), the lowest key that gives it; a note no key plays (outside the 27 keys, or a chord tone OFF-SCALE SNAP moves the keys
 * away from) is not lit. Chord mode off: none (chord_sounding gives nothing). Main loop only */
static uint32_t chord_leds(void)
{
    const track_t *t = TSEL;
    uint32_t set[4], k, note, m = 0, seen[4] = {0, 0, 0, 0};
    if (!chord_sounding(set))
        return 0;
    for (k = 0; k < 27u; k++) {
        note = kb_map(t, k);
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= ((set[note >> 5] >> (note & 31u)) & 1u) << k;
    }
    return m;
}
/* the key LEDs, bit k = key k: NAME's keys, the layer's map, else the keys held and the notes
 * the selected track's sequencer, ARP and MIDI IN play, on STEP while stopped the cursor step's notes, in chord mode the held keys' chord notes (chord_leds) */
static uint32_t key_leds(uint32_t *br)                 /* (*br: a layer's keys that breathe, layer_leds) */
{
    uint32_t c;
    if (br)
        *br = 0;
    c = name_on() && !ui.menu ? name_leds() : ly_keys(ui.layer) ? layer_leds(br) :
        perf_leds_on() ? perf_key_leds(0) : (fm1_in.notes & ~kb_layer & ~kb_perf) | play_leds() | step_leds() | chord_leds();   /* (chord_leds: chord mode's other chord notes) */
    return c;
}

/* The LEDs: lit = active (the page's family, PLAY / REC running, the keys held or playing, a map's keys), the ARP
 * beat flashes, the ones that can be pressed breathe (the open layer's button, OCT+ when it would act, a
 * layer's keys; dark .. ~60 % of lit and back, hal/fm1_input.h fm1_led_breath, in every mode: never a hard blink in
 * a dark room; LOW up to ~30 %, MEDIUM OFF MAX ~60 %; with LEDS OFF it is the only glow; MAX leaves it as it is,
 * between the dark active ones and the lit idle ones), every other button and key glows dim (the
 * buttons of the black FM-1 can be found in the dark; hal/fm1_input.h fm1_led_dim, a short pulse each frame).
 * MENU > LEDS (names: OFF, LOW, MEDIUM, MAX; the levels are one table, hal/fm1_input.h "THE LED LEVELS"):
 * MEDIUM (default) the idle ones at the mid level (lit 1 frame in 4, 25 %), LOW the minimum glow (~1/60, fm1_led_dim_level),
 * OFF no glow; MAX turns it around, as the stock firmware: the idle ones fully lit, the
 * active ones dark, no glow (the ARP beat: lit / dark). The keys' own maps (keys_own) stay lit or dark in every mode: their
 * dark keys read as dark. SCALE LEDS AUTO (scale_leds; the scale not CHROMATIC, not over a map of the keys' own): the keys outside the scale are completely dark with OFF-SCALE SNAP (they play a scale note) and glow
 * with PLAY (they play as they are), the scale's keys are lit at one level (fm1_led_scl), the root's at a higher one,
 * steady at full power (fm1_led_root), and a key held or playing pulsing at ~0.9 Hz (fm1_led_ktop).
 * LEDS is one brightness for everything, the keys too: the keyboard's levels per LEDS mode, KEY_LV
 * (/240 of lit; hal/fm1_input.h fm1_led_key_levels). The root is lit at the mode's top level, STEADY; a key
 * held or playing (keys, arp, sequencer, chord), with a scale and without, PULSES from that top level down to a still-bright
 * trough (MAX, whose active keys are dark: from dim to dark); out < scale < trough < root = peak, about 1.4x or more apart.
 * Each picture is built off-line and copied one byte per column, the
 * glow first: an LED going from lit to dim never has a dark frame */
/* THE KEYBOARD'S LEVELS (one table, /240 of lit: 24 = 1 frame in 10, 60 = 1 in 4, 120 = 1 in 2, 240 = lit), per LEDS mode
 * (its stored value): the keys out of the scale with OFF-SCALE PLAY (0: the glow, ~1.7 %; SNAP: dark in every mode), the
 * scale's keys, the root's (steady), a key held or playing: its pulse's peak and trough (TOP, LOW) */
enum { KL_OUT, KL_SCL, KL_ROOT, KL_TOP, KL_LOW };
static const uint8_t KEY_LV[LEDS_COUNT][5] = {
    {0u, 50u, 240u, 240u, 168u},                        /* MEDIUM: the glow, 21 %, root 100 %, played 100 % .. 70 % */
    {30u, 168u, 240u, 60u, 0u},                         /* MAX:    12.5 %, 70 %, root 100 %, played 25 % .. dark (inverted) */
    {0u, 60u, 240u, 240u, 168u},                        /* OFF:    the glow, 25 %, root 100 %, played 100 % .. 70 % */
    {0u, 40u, 120u, 120u, 84u},                         /* LOW:    the glow, 17 %, root 50 %, played 50 % .. 35 % */
};
static int rec_is_hold(void);                           /* (below: REC as the HOLD switch) */
static int hold_any(void);
static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, own[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint8_t nm[FM1_NCOL] = {0}, sh[FM1_NCOL] = {0}, sl[FM1_NCOL] = {0}, so[FM1_NCOL] = {0};
    uint8_t pm[FM1_NCOL] = {0}, rl[FM1_NCOL] = {0}, pk[FM1_NCOL] = {0}, nt[FM1_NCOL] = {0};
    uint32_t k, c, br, sc, sr = 0, pmid = 0;
    uint32_t fam = cur_fam(), mode = settings_leds < LEDS_COUNT ? settings_leds : LEDS_DIM;
    const uint8_t *kv = KEY_LV[mode];
    int keys_map = keys_own();
    static uint8_t ready;
    if (idle_leds() || fm1_led_anim_on())              /* the idle animation, the power-on sweep have them (main.c */
        return;                                         /* boot_leds) */
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    if (!ui.layer || FAM_BTN[fam] != layer_btn())
        led_put(nl, panel.btn[FAM_BTN[fam]], 1);
    if ((k = arp_led()) != 2u && (!ui.layer || layer_btn() != B_ARP))
        led_put(nl, panel.btn[B_ARP], FAM_BTN[fam] == B_ARP ? !k : (int)k);   /* (on ARP's page: dark flashes) */
    if (ui.layer)                                       /* the layer's button breathes while its map is up */
        led_put(nb, panel.btn[layer_btn()], 1);
    if (rec_is_hold())                                  /* REC is the HOLD switch here (rec_is_hold): its LED shows the HOLD */
        led_put(nl, panel.btn[B_REC], hold_any());
    else
        led_put(nl, panel.btn[B_REC], song.rec != 0u && ui.layer != LAYER_REC);   /* (its layer: it breathes) */
    k = oct_leds();
    led_put(nl, panel.btn[B_OCTDN], (int)(k & 1u));
    led_put(nl, panel.btn[B_OCTUP], (int)((k >> 1) & 1u));
    led_put(nb, panel.btn[B_OCTUP], (int)(k & OCT_BREATH));
    led_put(nb, panel.btn[B_OCTDN], (k & OCT_BREATH_DN) != 0u);
    c = key_leds(&br);
    sc = keys_map ? 0u : scale_leds(&sr);               /* SCALE LEDS: the scale's keys glow, the root's brighter */
    if (perf_leds_on())
        (void)perf_key_leds(&pmid);                     /* PERFORM: the row markers (steady, the in-scale level); lit: held */
    for (k = 0; k < 27u; k++) {
        uint32_t in = (sc >> k) & 1u, rt = (sr >> k) & 1u, idle = !((c >> k) & 1u);
        led_put(keys_map ? own : pk, 14u + k, (int)((c >> k) & 1u));   /* (held / playing: the mode's held level, below) */
        led_put(nd, 14u + k, !keys_map && !sc);   /* (the scale display: no glow) */
        led_put(nb, 14u + k, (int)((br >> k) & 1u));
        led_put(pm, 14u + k, (int)((pmid >> k) & 1u));
        if (!sc)
            continue;
        led_put(sh, 14u + k, in && !rt && idle);        /* in the scale, the root (KEY_LV; held: pk) */
        led_put(rl, 14u + k, rt && idle);
        led_put(kv[KL_OUT] ? sl : so, 14u + k, !in && idle && offscale_g == OS_PLAY);   /* OFF-SCALE PLAY: out of the scale, the glow or a level */
    }
    for (k = 0; k < NB; k++)
        led_put(nd, panel.btn[k], 1);
    led_clear(nd, panel.btn[B_PLAY]);                   /* PLAY's own LED (red) has no idle glow: it is lit only while running (below) */
    for (c = 0; c < FM1_NCOL; c++) {
        if (mode == LEDS_INV)                           /* MAX: the active ones dark, the rest lit */
            nl[c] = (uint8_t)(nd[c] & ~(nl[c] | pk[c]));
        if (mode == LEDS_DIM) {                         /* MEDIUM: the idle ones at the mid level (1 frame in 4, no glow) */
            nm[c] = nd[c];
            nd[c] = 0;
        } else if (mode != LEDS_DIM_LO) {               /* LOW: the glow; OFF, MAX: no glow (nothing at the mid level) */
            nd[c] = 0;
        }
        nm[c] &= (uint8_t)~(nb[c] | own[c]);
        nl[c] |= own[c];                                /* (the keys' own maps: lit in every mode) */
        nt[c] = (uint8_t)(pk[c] & ~nb[c]);              /* the keys held or playing: pulsing (MAX: dim..dark, its inversion above) */
        nd[c] |= so[c];                                 /* (the scale display's keys out of the scale: the glow, or) */
        sh[c] |= (uint8_t)(pm[c] & ~nl[c]);             /* PERFORM's row markers: the in-scale level in every mode (none inverted) */
        nd[c] &= (uint8_t)~nt[c];                       /* (no glow or mid frames under the pulse) */
        nm[c] &= (uint8_t)~nt[c];
        nl[c] &= (uint8_t)~nb[c];                       /* breathing: neither lit (MAX's idle) nor the glow */
        nd[c] &= (uint8_t)~nb[c];
    }
    /* PLAY / STOP: GREEN while stopped (a press plays), RED while playing, and while counting in on each beat (a press
     * stops). Two LEDs in the button, each lit or dark only (no dimmer in the hardware picture); in every LEDS mode, MAX too */
    if (song.playing || (seq_counting() && cin_pos < click_beat_len() / 4u))
        led_put(nl, panel.btn[B_PLAY], 1);
    else if (!seq_counting())
        nl[LED_PLAY_GREEN >> 3] |= (uint8_t)(1u << (LED_PLAY_GREEN & 7u));
    fm1_led_dim_level(mode == LEDS_DIM_LO);
    {   /* the played keys' pulse follows the notes: with an arp sounding, the sequencer running or a count-in, one pulse a beat
         * (the tempo's beat, 150..2000 ms), phase-locked: the peak as the beat starts, the trough by the next one; else free, ~0.9 Hz */
        uint32_t b = beat_samples(), ms = b * 1000u / (uint32_t)FS, ph = b ? (uint32_t)beat_pos * 65536u / b : 0u;
        if (arp_led() != 2u || song.playing || seq_counting())
            fm1_led_pulse(ms, ph > 65535u ? 65535u : ph);
        else
            fm1_led_pulse(0u, 0xFFFFFFFFu);
    }
    fm1_led_key_levels(kv[KL_OUT], kv[KL_SCL], kv[KL_ROOT], kv[KL_TOP], kv[KL_LOW]);
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[c] = nd[c];
        fm1_led_breath[c] = nb[c];
        fm1_led_mid[c] = nm[c];
        fm1_led_kout[c] = sl[c];                        /* the keyboard's levels (the scale display's: idle keys only, none lit, */
        fm1_led_scl[c] = sh[c];                         /* breathing or the glow; the held keys' level) */
        fm1_led_root[c] = rl[c];
        fm1_led_ktop[c] = nt[c];
    }
    for (c = 0; c < FM1_NCOL; c++)
        fm1_led[c] = nl[c];
}

/* ---------------------------------------------------------- input --- */
/* Predictable hardware response: each decoded detent is one value step; a fast turn keeps its full signed
 * detent count. MENU > KNOB ACCEL ON (OFF by default) multiplies a fast turn of a wide value (range > 32, not a
 * list of names; the FX and GLO layers' knobs too) by 2..4, by up to 8 over a range above 64. The main loop
 * reads the knobs many times a frame (main.c), so a read holds one detent as a rule: the speed is the time per
 * detent, ACC_RATE / ms -> 25 ms x2, 16 ms x3, 12 ms x4, 10 ms x5 .. 6 ms or less x8 (a flick: 12 detents in 120 ms
 * move a -100..100 FX macro ~50). Only the longer of this read's and the previous read's time counts, and only while
 * the turn goes on (both under ACC_GAP ms) in one direction: a slow turn, the first two detents of a turn, a single
 * quick detent (a bounce) and a reversal are one step per detent, and the sign is always the detents'.
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 its ms per detent (127 slow) */
#define ACC_GAP 40u
#define ACC_RATE 50u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25, a, i, m = 1;
    if (!(ui_prefs & PREF_ACCEL) || range <= 32 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP)
        i = 127u;                                       /* a new turn, or reversed */
    else if (pi < ACC_GAP) {
        m = ACC_RATE / (i > pi ? i : pi ? pi : 1u);
        a = range > 64 ? 8u : 4u;                       /* (the cap) */
        m = m < 1u ? 1u : m > a ? a : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    return s * (int32_t)m;
}


/* SEQ > STEP's piano roll: where step recording writes */
static int roll_on(void)
{
    return !ui.menu && !ui.confirm && song.seq_mode && cur_page()->graph == GR_ROLL;
}

/* REC tap on every page: arm / disarm recording on the selected track without navigating; arming while stopped
 * starts the transport too (live recording), except on STEP's piano roll: there it arms step
 * recording and the transport stays stopped: the keys write the cursor step (seq_entry), PLAY then records live.
 * Armed and playing, STEP's keys record live (at the play head) instead of writing the cursor step */
/* REC as the HOLD switch. "Sequencer mode" is the sequencer's own pages and layer: a SEQ page open (STEP, PARAMETER LOCKS: family
 * FAM_SEQ, not on HOME or PERFORM) or the SEQ layer held; there REC arms / disarms recording as ever. On EVERY other page REC toggles
 * the selected part's HOLD (arp on: OFF <-> ARP, from ALL to OFF; arp off: OFF <-> ALL) and its LED shows the HOLD (ui_leds). A recording
 * already armed (song.rec) stays armed meanwhile; it is only armed / disarmed on the sequencer pages, and the header's REC mark shows it
 * on every page */
static int rec_is_hold(void)
{
    if ((song.rec >> song.sel) & 1u)                    /* TIDE: the selected part is armed: REC disarms it on EVERY page and leaves HOLD alone
                                                         * (it could not be turned off from HOME, and the tap flipped HOLD by accident) */
        return 0;
    return !(ui.layer == LAYER_SEQ || (!ui.perf && !page_over && cur_page()->fam == FAM_SEQ));
}
/* the parts the keys play: LAYER both (seq.c key_on), DUEL and STEREO the selected part only. REC as HOLD acts on all of them */
static uint32_t hold_parts(void)
{
    return duell_mode == DM_LAYER ? 3u : 1u << song.sel;
}
static int hold_any(void)                               /* 1: any part the keys play has HOLD on */
{
    uint32_t m = hold_parts(), i;
    for (i = 0; i < 2u; i++)
        if (((m >> i) & 1u) && arp_hold(&trk[i]))      /* (as HOLD acts now: HOLD ARP with MODULES' ARP OFF latches nothing) */
            return 1;
    return 0;
}
static void rec_hold_tap(void)
{
    uint32_t m = hold_parts(), i, off = (uint32_t)hold_any();   /* one direction for all: any on -> all off, else all on */
    for (i = 0; i < 2u; i++) {
        track_t *t = &trk[i];
        if (!((m >> i) & 1u))
            continue;
        t->p[P_AHOLD] = (int16_t)(off ? 0 : arp_mode(t) != AM_OFF ? 1 : 2);   /* (its own arp state: ARP or ALL; the arp as it plays
                                                         * now, so with MODULES' ARP OFF the keys latch: OFF <-> ALL) */
        motion_capture(t, P_AHOLD, t->p[P_AHOLD]);
    }
    if (cur_page()->fam == FAM_TRK)                     /* TIDE: on HOME the tap is HOLD, so say how to record */
        ui_message(off ? "HOLD OFF: SEQ+REC=REC" : "HOLD ON: SEQ+REC=REC");
    else
    ui_message(off ? "HOLD OFF" : "HOLD ON");
    ui_redraw();
}
static int rec_tap(uint32_t seq)                        /* 1: the arming changed. seq: SEQ was down with REC (SEQ + REC: never HOLD) */
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    if (!seq && rec_is_hold()) {
        rec_hold_tap();
        return 1;
    }
    song.rec ^= bit;
    ui_redraw();                                     /* also refresh the status on MENU / ABOUT */
    if (!(song.rec & bit))
        ui_message("REC OFF");                          /* (said on every page, HOME included, where the header ring is small) */
    if ((song.rec & bit) && !song.playing && !seq_counting() && roll_on()) {
        ui_message(ui_prefs2 & (PREF_CHORD_ADD >> 16) ? "KEYS ADD TO STEP" : "KEYS REPLACE STEPS");   /* step recording:
                                                         * stopped, at the cursor (CHORD ENTRY ADD: adding) */
        return 1;
    }
    if ((song.rec & bit) && !song.playing && !seq_counting()) {
        if (cin_bars)
            transport_req = 1;                          /* the count-in on */
        else
            rec_wait |= bit;                            /* REC arms and waits, the first key starts PLAY (an external clock: the master's start) */
    }
    if ((song.rec & bit) && cur_page()->graph == GR_ROLL)
        ui_message("KEYS RECORD LIVE");               /* (seq_entry pauses while armed and playing) */
    if ((song.rec & bit) && trk[song.sel].p[P_AMODE] == AM_SEQ_ID)   /* TIDE: keys record into an ARP SEQ pattern */
        ui_message("ARP SEQ: KEYS RECORD");
    return 1;
}

/* live recording into the selected track now: the STEP page's key entry pauses meanwhile */
static int live_rec_sel(void)
{
    return ((song.rec >> song.sel) & 1u) && (song.playing || transport_req == 1u || seq_counting() || ((rec_wait >> song.sel) & 1u));
}

/* the OCT- / OCT+ dialog (ui_draw.c draws it); trk: the track or the slot it is about */
static void confirm_open(uint32_t kind, uint32_t trk)
{
    ui.confirm = (uint8_t)kind;
    ui.confirm_trk = (uint8_t)trk;
    ui.act = 0;
    ui_redraw();
}

/* MENU > CONTROL > STEP PREVIEW ON: on SEQ > STEP (the roll) with the transport
 * stopped, a move of the cursor by a knob (KNOB 1, PRESETS) sounds the step it lands on once,
 * on the selected track (seq.c seq_audition). Not while playing, counting in or in a song; step recording moving on
 * after its keys (seq_entry) does not.
 * OFF (the default): the cursor moves silently */
static void cursor_move(int32_t c)
{
    cursor_set(c);
    if ((ui_prefs2 & (PREF_PREVIEW >> 16)) && !song.playing && !seq_counting() && transport_req != 1u &&
        song.seq_mode && cur_page()->graph == GR_ROLL)
        aud_req = (uint16_t)((uint32_t)ui.cursor << 8 | (song.sel + 1u));
}

/* ------------------------------------------------- parameter locks --- */
/* While the selected part records (song.rec: the header's REC mark), a panel knob that
 * sets a lockable parameter records a PARAMETER LOCK (motion.c motion_knob_lock, reached through motion_capture, the one place
 * every page's knob edit goes through): stopped, on the step at the cursor; playing, on the step playing now. Record off: the
 * knobs only change the sound. SEQ > PARAMETER LOCKS is the list where a lock is changed, deleted or switched LOCK / AUTO.
 * NUDGE is on PARAMETER LOCKS' NUDGE rows. No step is ever held for a lock */

/* a panel knob's turn is applied between these two (ui_input's knob loop, the layers' knobs): motion.c records a lock when
 * the part records; one undo per knob gesture (OCT- + a PRESETS turn takes the locks back) */
static uint8_t knob_rec_k;                              /* the knob turning (its undo tag) */
#ifdef FELUCCA_OPEN
__attribute__((always_inline))   /* the open clang calls it out of line, from flash on the audio path (tools/hot_reach.py) */
#endif
static void knob_rec_undo(track_t *t)
{
    motion_undo_take(t, 0x100u | knob_rec_k);
}
static void knob_rec_begin(uint32_t k)
{
    uint32_t len = (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP);
    knob_rec_k = (uint8_t)k;
    motion_knob_begin(ui.cursor < len ? ui.cursor : NSTEP, knob_rec_undo);
}
static void knob_rec_end(void)
{
    if (motion_knob_end())
        motion_undo_done(TSEL);
}

static void step_edit(uint32_t slot, int32_t steps)
{
    step_t *st = &TSEL->step[ui.cursor];
    uint32_t i;
    switch (slot) {
    case 0:                                               /* STEP: the cursor */
        cursor_move(ui.cursor + steps);
        break;
    case 1:                                               /* NOTE: transpose the step */
        if (!st->n) {
            st->note[0] = last_note;
            st->n = 1;
            st->time = ST_NOTE;
            break;
        }
        for (i = 0; i < st->n; i++)
            st->note[i] = (uint8_t)clamp(st->note[i] + steps, 1, 127);
        st->time = ST_NOTE;
        last_note = st->note[0];
        break;
    case 2:                                               /* TIME; a note's LEN (ui.c note_set_len) */
        if (step_on(st)) {
            uint32_t was = note_len(TSEL, ui.cursor), n;
            step_undo_take(TSEL, 0x2000u);                /* (a knob turned on: one undo, OCT- + a PRESETS turn) */
            n = note_set_len(TSEL, ui.cursor, (uint32_t)clamp((int32_t)was + steps, 1, NSTEP));
            motion_undo_done(TSEL);
            if (steps > 0 && n == was)
                ui_message(ui.cursor + n < (uint32_t)clamp(TSEL->p[P_SLEN], 1, NSTEP) ? "NOTE AHEAD" : "END OF PATTERN");
            break;
        }
        st->time = (uint8_t)clamp((int32_t)st->time + (steps > 0 ? 1 : -1), ST_NOTE, ST_REST);
        break;
    default: {                                            /* FLAG: - / ACC / SLD / A+S */
        uint32_t f = (st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u);
        f = (uint32_t)clamp((int32_t)f + (steps > 0 ? 1 : -1), 0, 3);
        st->flags = (uint8_t)((st->flags & ~(SF_ACCENT | SF_SLIDE)) | (f & 1u ? SF_ACCENT : 0u) | (f & 2u ? SF_SLIDE : 0u));
        break;
    }
    }
}

/* ------------------------------------------------------- MORPH (4b) --- */
/* HOME's MORPH pages (SPEC 3.4, 3.4a, 3.5; morph.c). MORPH: KNOB 1 the fader 0..127 (A .. B), 2 ROLL
 * (a turn left past the detent rolls end A, right end B), 3 nothing (the morph keeps no history),
 * 4 AMOUNT 0..100 %; SAVE held saves the patch (patch_save_ask; a
 * press of SAVE opens the SAVE pages as everywhere). DUELL 1.1's MORPH SET page (KNOB 1 SMART / WILD, 2 ARP, 3 PITCH) has no page row in TIDE (params.c PAGES): TIDE SETTINGS (tide_ui.c) stands in its place;
 * it has no ROLL TYPE row (SMART / WILD: every new End B is rolled MUSIC; the KNOBS row is there) and ARP / PITCH have no row. The stored switches (morph.cfg) and the
 * MIDI messages for them (MQ_SMART, MQ_ARP, MQ_PITCH, morph_act below) remain. The part selection is the morph's TARGET: part_select below. Each control acts on the parts of
 * morph_mask: the selected part, or with BOTH both parts. MIDI's CCs (midi_control.c midi_morph) do the same
 * through the queue morph_poll runs, with the same messages */
#define MORPH_DET 3                                     /* detents a twist needs: one or two are a nudge, nothing (the tests' turn; ROLL fires on one) */
#define MORPH_REST_MS 400u                              /* .. a knob at rest this long: the gesture is over */
/* the gesture of KNOB 2 ROLL (g 0) / PATCHES' KNOB 3 star and SAVE (g 1) / GLO's KNOB 1 MUTE 1 (g 2) / KNOB 2 MUTE 2 (g 3) turned s now: -1 / +1 when it fires (once), 0 not (yet). A nudge below the
 * detent left alone fades (the rest); a reversal starts anew; a gesture that fired swallows its further detents until
 * the knob rests, so one twist is one action however far it turns */
static int32_t gesture_det(uint32_t g, int32_t s, int32_t det)
{
    uint32_t now = fm1_ms;
    if (now - ui.mg.t[g] > MORPH_REST_MS) {             /* rested: a new gesture */
        ui.mg.acc[g] = 0;
        ui.mg.fired[g] = 0;
    } else if (ui.mg.acc[g] && (ui.mg.acc[g] < 0) != (s < 0)) {
        ui.mg.acc[g] = 0;                               /* reversed before the detent: it counts anew */
    }
    ui.mg.t[g] = now;
    if (ui.mg.fired[g])
        return 0;
    ui.mg.acc[g] = (int8_t)clamp(ui.mg.acc[g] + s, -det, det);
    if (ui.mg.acc[g] > -det && ui.mg.acc[g] < det)
        return 0;
    ui.mg.fired[g] = 1;
    ui.mg.acc[g] = 0;
    return s < 0 ? -1 : 1;
}
/* the way a gesture is going (the card shows it): -1 / +1 while it builds up, 0 at rest or once it fired */
static int32_t morph_pending(uint32_t g)
{
    if (fm1_ms - ui.mg.t[g] > MORPH_REST_MS || ui.mg.fired[g] || !ui.mg.acc[g])
        return 0;
    return ui.mg.acc[g] < 0 ? -1 : 1;
}
static void morph_say_end(const char *a, uint32_t e) { ui_say(a, e ? "B" : "A"); }
/* The part selection (three positions with the play mode in the middle, docs/design/PLAY_MODE_SELECT.md): ONE selection, PART 1 /
 * the middle / PART 2. song.sel is the part (0, 1), song.both the middle; with both on, song.sel stays the last single part (the one the edit pages edit). There is no other target state. In the middle the MORPH fader, ROLL, AMOUNT, MORPH SET's settings and the glide act on both parts
 * (morph.c morph_mask / morph_parts, morph_glide.c through the same mask), both parts are highlighted, and the keys play the mode the PLAY MODE row says (duell_mode_req, TIDE SETTINGS):
 * LAYER both parts; STEREO and DUEL the part song.sel names, or with SPLIT set the lower keys part 1 and the upper part 2 (seq.c kb_part). The middle is named after that mode (LAYER, STEREO
 * or DUEL: play_pos). On PART 1 or PART 2 the part plays alone on every key, whatever the row says: the audio's mode is the row's, but LAYER is played as STEREO (seq.c MODE_WANT), so the
 * row keeps LAYER. A change of the mode the audio plays lets every held note go (seq.c mode_apply). The ALGORITHM encoder moves the selection (algo_input): on the BOTH pages (tide.h
 * HOME_BOTH_PAGE: HOME's MORPH, TIDE SETTINGS and AUTO TIDE, and PERFORM) PART 1, the middle, PART 2 from left to right, a detent a step, stopping at the ends; on every other page PART 1 /
 * PART 2 only, the page showing and editing that part alone, and the middle stays set for the BOTH pages (the glide that runs on both runs on). Changing the PLAY MODE row (mode_knob) also
 * puts ALGORITHM in the middle; a MODE CC does not. A learned MORPH TARGET CC (midi_control.c, 0-42 PART 1, 43-85 PART 2, 86-127 the middle) sets the same selection. Stored: the multi's TARGET
 * bit, the project's morph block and the settings byte carry song.both, and a load restores it; a multi that loads with LAYER comes up in the middle (multi.c); the row's mode is saved as ever
 * (settings, multi), nothing of its own for the position */
static void part_select(uint32_t pos)                   /* 0 PART 1, 1 PART 2, 2 the middle (both) */
{
#if TIDE_HOME
    const uint8_t f0 = ui.force;                        /* (HOME glides to its other layout, strip by strip: ui_graph.c hm. No redraw of the whole screen in front of it) */
#endif
    if (pos < 2u)
        track_select(pos);
    song.both = (uint8_t)(pos >= 2u);
    ui_redraw();
#if TIDE_HOME
    if (home_on() && !(ui_prefs & PREF_ANIM_OFF))
        ui.force = f0;
#endif
}
#if TIDE_PLAYSEL
/* docs/design/PLAY_MODE_SELECT.md: on the BOTH pages ALGORITHM is PART 1, the middle, PART 2 (part_select's three positions); the middle
 * selects both parts and is named by the PLAY MODE row: LAYER, STEREO or DUEL. PART 1 / PART 2 play that part alone on every key (core.h MODE_WANT: LAYER plays as STEREO there) */
static uint32_t play_pos(void)
{
    uint32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    if (!song.both)
        return song.sel ? PLS_P2 : PLS_P1;
    return m == DM_LAYER ? PLS_LAYER : m == DM_STEREO ? PLS_STEREO : PLS_DUEL;
}
static void part_say(void) { ui_message(PLS_NAME[play_pos()]); }
#else
static void part_say(void) { ui_message(song.both ? "BOTH" : song.sel ? "PART 2" : "PART 1"); }
#endif
/* an action on the parts of mask its message; from the page or MIDI */
static void morph_act(uint32_t kind, uint32_t mask, uint32_t v, uint32_t pi)
{
    if (kind == MQ_TARGET) {                            /* (a learned MORPH TARGET CC: the part selection) */
        part_select(v);
        part_say();
        return;
    }
    morph_do(kind, mask, v);
    if (kind == MQ_ROLL)
        morph_say_end("ROLLED ", v);
    else if (kind == MQ_SMART)
        ui_message(v ? "SMART ON" : "WILD");
    else if (kind == MQ_ARP)
        ui_message(v ? "ARP ON" : "ARP OFF");
    else if (kind == MQ_PITCH)
        ui_message(v ? "PITCH ON" : "PITCH OFF");
}
static void algo_input(int32_t s)
{
    const page_t *pg = cur_page();
    if (pg->fam == FAM_GLO && page_global(pg)) {        /* GLO (the MIXER first): the selected part still changes (the part every other page and the keys use); the screen stays global, so a message names it */
        uint32_t was = song.sel;
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
        if (song.sel != was)
            ui_message(song.sel ? "PART 2" : "PART 1");
    } else if (page_global(pg) || TIDE_MODE_PG(pg)) {   /* a GLOBAL page edits no part: the selector does nothing there */
        return;
    } else if (HOME_BOTH_PAGE(pg)) {                    /* PART 1, BOTH, PART 2 */
        uint32_t cur = song.both ? 1u : song.sel ? 2u : 0u;
        int32_t nv = clamp((int32_t)cur + (s > 0 ? 1 : -1), 0, 2);
        if ((uint32_t)nv == cur)
            return;
        part_select(nv == 1 ? 2u : nv ? 1u : 0u);
        part_say();
    } else                                              /* the edit pages: PART 1 / PART 2 (BOTH stays for the BOTH pages) */
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NSHOWN - 1));
}
#if DUELL_TEST_MODE
static void morph_roll_twist(int32_t s)                 /* ROLL A|B with its twist gesture (plain DUELL's MORPH page K2; TIDE: the TEST page's K2) */
{
    int32_t d = gesture_det(0, s, 1);                   /* (one detent: a roll is instant) */
    if (d)
        morph_act(MQ_ROLL, morph_mask(song.sel), d > 0, song.sel);
}
#endif
/* The page before HOME as the sound (TIDE_HOME 0): HOME's MORPH page, the hands-on page. K1 MORPH, two fader steps a detent (the ends still exact);
 * K2..K4 (a genre's MACROS, knob_sets.h: one knob moves up to three parameters together, each from the part's own value by its own factor and
 * sign, AUTO from the multi's name prefix, TIDE SETTINGS > KNOBS): each parameter turned as on its page (edit_param: motion, locks, MIDI LEARN, EDITABLE B, a card the selection
 * hides does nothing). The macro's first parameter is the one MIDI LEARN picks (the entries go last to first). BOTH: each part moves from its own value by the same steps (the
 * same acceleration; the selected part last, so MIDI LEARN picks its); a global (the delay's TIME, FDBK, COLR) moves once, with the first part, straight (no page: its card is
 * hidden as on its own page). A factor is in quarters of a step: the remainder is kept (kn_acc), so a half-rate parameter moves every second detent. OCT+ held + K1: End B a new roll
 * (the knob loop) */
static void edit_param(uint32_t slot, int32_t steps);
static page_t H1_PG = {"MORPH", FAM_TRK, SC_TRACK, GR_MORPH, {0xFFu, 0xFFu, 0xFFu, 0xFFu}};   /* (the macro's parameter is put in the knob's place before each turn) */
#if TIDE_HOME
static void tide_launch(int32_t s);                      /* (tide_ui.c) */
/* HOME as the sound (ui_home.c): knob slot turns the control the page shows there, as on the parameter's own page (edit_param: motion, locks, MIDI LEARN, EDITABLE B); one that goes
 * along (the filter's decay with the loudness's) by the same steps. With both parts chosen the four are CUTOFF DRIVE ECHO REVERB and a turn moves both parts, each from its own value.
 * Nothing is said over the header: the knob's own value lights up on the page (home_knobs) */
static void home_knob(uint32_t slot, int32_t s)
{
    const uint32_t pi = song.sel, c = home_ctl(pi, slot), et = ui.enc_t[EN_K1 + slot];
    uint32_t k;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {         /* (the other part first, so MIDI LEARN picks the named one's) */
        const uint32_t p = k ? pi : pi ^ 1u;
        song.sel = (uint8_t)p;
        page_over = &H1_PG;
        if (HM_CTL[c].id2) {
            ui.enc_t[EN_K1 + slot] = et;
            H1_PG.id[slot] = HM_CTL[c].id2;
            edit_param(slot, s);
        }
        ui.enc_t[EN_K1 + slot] = et;
        H1_PG.id[slot] = HM_CTL[c].id;
        edit_param(slot, s);
        page_over = 0;
    }
    song.sel = (uint8_t)pi;
}
/* OCT- held + a knob of HOME: what part pi plays of parameter id goes back to what it was as the sound was loaded, at the place its MORPH is at. At A the sound's own value (what a hand set at End B
 * stays there), at B End B's (A stays, as with every reset at B), between the two both, so the blend is the loaded one. A value the two ends share, or a sound whose End B is its A, is one value
 * wherever the fader is */
static void home_back(uint32_t pi, uint32_t id)
{
    morph_part_t *mp = &mph[pi];
    int16_t *vp = &trk[pi].p[id];
    const uint32_t i = home_ix(id), b = morph_b_kind(pi, id) == 1u, was = b && pin_get(morph_pins(mp), id);
    int8_t *bv = morph_bval(mp, id);
    if (i >= HM_NID)
        return;
    if (!b || mp->fader != 127u) {
        *vp = hm_orig[pi][0][i];
        motion_capture(&trk[pi], id, *vp);
    }
    if (!b || (!mp->fader && (!was || *bv != hm_orig[pi][1][i])))
        return;
    home_keep_b(pi, id);
    MORPH_LOCK();
    *bv = hm_orig[pi][1][i];
    if ((hm_pin[pi] >> i & 1u) || *vp != mp->base[id])   /* (still marked as set by hand where it came so, and where A has been turned since: End B would follow A) */
        morph_pins(mp)[id >> 3] |= (uint8_t)(1u << (id & 7u));
    else
        morph_pins(mp)[id >> 3] &= (uint8_t)~(1u << (id & 7u));
    morph_build(mp);
    MORPH_UNLOCK();
}
/* .. the knob in slot, with the parameter that goes along with it; both parts chosen: each back to its own, at its own fader's place */
static int home_reset(uint32_t slot)
{
    const uint32_t pi = song.sel, c = home_ctl(pi, slot);
    uint32_t k, j;
    if (card_hidden_vp(&trk[pi].p[HM_CTL[c].id]))
        return 2;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {
        const uint32_t p = k ? pi : pi ^ 1u;
        for (j = 0; j < 2u; j++)                         /* (the one that goes along first) */
            if (j || HM_CTL[c].id2)
                home_back(p, j ? HM_CTL[c].id : HM_CTL[c].id2);
        ml_knob(&trk[p], HM_CTL[c].id);
    }
    return 1;
}
/* the fader in words, over the header as the other knobs' values: "MORPH A", "MORPH 64", "MORPH B" */
static void home_say_morph(void)
{
    const uint32_t f = morph_fader_of(song.sel);
    char v[PV_LEN];
    if (f == 0u || f == 127u)
        str_cpy(v, f ? "B" : "A", sizeof v);
    else
        fmt_int(v, (int32_t)f);
    ui_say("MORPH ", v);
}
#endif
#if TIDE_HOME
static void morph_knob(uint32_t slot, int32_t s)         /* HOME's four; from AUTO TIDE's knob 1 (and the TEST page's) the fader itself, two steps a detent, the ends still exact */
{
    const uint32_t pi = song.sel;
    int32_t d;
    uint32_t k;
    if (cur_page()->graph == GR_MORPH) {
        home_knob(slot, s);
        return;
    }
    d = accel(EN_K1, s, 127) * 2;
    for (k = song.both ? 0u : 1u; k < 2u; k++) {         /* (BOTH: the other part first) */
        const uint32_t p = k ? pi : pi ^ 1u;
        morph_act(MQ_FADER, 1u << p, (uint32_t)clamp((int32_t)morph_fader_of(p) + d, 0, 127), p);
    }
    home_say_morph();
}
#else
static int8_t kn_acc[3][3];                              /* the quarter steps not yet moved, per knob and entry */
static void morph_knob(uint32_t slot, int32_t s)
{
    uint32_t pi = song.sel, n = song.both ? NSHOWN : 1u, k, p, j, et = ui.enc_t[EN_K1 + slot];
    const kn_e *en = KN_E[kn_cur()][slot ? slot - 1u : 0u];
    int32_t d = slot ? 0 : accel(EN_K1, s, 127) * 2, st[3] = {0, 0, 0}, gdone = 0;
    for (j = 0; slot && j < 3u && en[j].mul; j++) {      /* (the steps of each entry, once: every part gets the same) */
        int32_t a = kn_acc[slot - 1u][j] + s * en[j].mul;
        st[j] = a / 4;
        kn_acc[slot - 1u][j] = (int8_t)(a - st[j] * 4);
    }
    for (k = 0; k < n; k++) {
        p = (pi + 1u + k + (n == 1u)) % NSHOWN;         /* (BOTH: the other part first) */
        if (!slot) {
            morph_act(MQ_FADER, 1u << p, (uint32_t)clamp((int32_t)morph_fader_of(p) + d, 0, 127), p);
            continue;
        }
        song.sel = (uint8_t)p;
        if (slot == 3u && h1_wrp(&trk[p])) {             /* (b21: a WAVE part's K4 is WARP AMOUNT, turned as on the WAVE page; BOTH: the other part keeps the macro) */
            ui.enc_t[EN_K1 + slot] = et;
            H1_PG.id[slot] = P_E2;
            page_over = &H1_PG;
            edit_param(slot, s);
            page_over = 0;
            continue;
        }
        for (j = 3; j--;) {
            uint32_t id = KN_ID[en[j].ix];
            if (!en[j].mul || !st[j])
                continue;
            ui.enc_t[EN_K1 + slot] = et;
            if (en[j].ix >= KN_NP) {
                if (!gdone && !card_hidden_vp(&song.g[id]))   /* (once, with the first part the macro moves) */
                    song.g[id] = (int16_t)param_turn(glob_desc(id), song.g[id], accel(EN_K1 + slot, st[j], glob_desc(id)->max - glob_desc(id)->min));
                continue;
            }
            if (id == P_DKDEP && st[j] > 0 && trk[p].p[P_DKSRC] == 3)   /* (PUMP: a ducker that is OFF starts as PUMP, else the knob would do nothing) */
                trk[p].p[P_DKSRC] = 0;
            H1_PG.id[slot] = (uint8_t)id;
            page_over = &H1_PG;
            edit_param(slot, st[j]);
            page_over = 0;
        }
        gdone = 1;
    }
    song.sel = (uint8_t)pi;
    if (slot == 3u && h1_wrp(TSEL)) {
        char v[PV_LEN + 4];
        h1_wval(TSEL, v);
        ui_say("WARP AMOUNT ", v);
    } else if (slot) {                                          /* the knob's whole name and the value its row shows, over the title ("BLOOM 2.1ms"; the row keeps the short names) */
        static const char *const KN_FULL[KS_N][3] = {{"FILTER ", "RESONANCE ", "ECHO "}, {"SEND ", "FEEDBACK ", "TIME "}, {"FILTER ", "PUMP ", "REVERB "},
                                                     {"TENSION ", "DECAY ", "WASH "}, {"SQUELCH ", "BITE ", "DIRT "}, {"FILTER ", "GRIT ", "GLITCH "},
                                                     {"BLOOM ", "DRIFT ", "SPACE "}};
        const uint32_t set = kn_cur(), ix = KN_E[set][slot - 1u][0].ix;
        char v[PV_LEN + 4];
        h1_val(ix, TSEL, ix < KN_NP ? card_vv(&TSEL->p[KN_ID[ix]]) : song.g[KN_ID[ix]], v);
        ui_say(KN_FULL[set][slot - 1u], v);
    }
}
#endif
/* AMOUNT and SMART / ARP / PITCH <-> the settings bytes (ui.c ui_morph_set, ui_morph_cfg; byte 0's bit 7 is the part selection's BOTH: written and read back, so
 * a unit left on BOTH starts on BOTH): bytes changed from outside
 * (power-on, a settings import, the editor's restore) are read into the morph (and each part gets a fresh End B at that
 * AMOUNT and with those settings); a change made here is written into them and saved ~2 s after the last one (settings_save;
 * while playing it waits: project.c settings_poll), so a knob turned writes the flash once */
static uint32_t mset_dec(uint32_t b) { b &= 127u; return b && b <= 101u ? b - 1u : MORPH_AMOUNT_DEF; }
static uint32_t mset_enc(uint32_t a) { return a == MORPH_AMOUNT_DEF ? 0u : a + 1u; }
static void morph_settings(void)
{
    uint8_t *b = ui_morph_set, w[3];
    uint32_t pi;
    if (!ui.mset_ok || b[0] != ui.mset_seen[0] || b[1] != ui.mset_seen[1] || ui_morph_cfg != ui.mset_seen[2]) {
        morph.cfg = (uint8_t)(ui_morph_cfg & MC_SET);
        song.both = (uint8_t)(b[0] >> 7);               /* (the stored part selection: BOTH comes up BOTH, a single part as the part) */
        for (pi = 0; pi < NSHOWN; pi++) {
            morph_part_t *mp = &mph[pi];
            uint32_t was = mp->n[0], a = mset_dec(b[pi]);
            mp->aset = mp->amount = (uint8_t)a;
            mp->apre = 1;
            morph_ready(pi);                            /* (first use: rebased and rolled at this AMOUNT) */
            if (was) {                                  /* (first use: the sound's own AMOUNT stands; the settings' is the player's own) */
                mp->amount = (uint8_t)a;
                morph_roll_cfg(pi, 1u, morph_new_seed(), a, morph_cfg_of(pi));
            }
        }
        ui.mset_seen[0] = b[0];
        ui.mset_seen[1] = b[1];
        ui.mset_seen[2] = ui_morph_cfg;
        ui.mset_ok = 1;
        return;
    }
    w[0] = (uint8_t)((song.both ? 0x80u : 0u) | mset_enc(mph[0].n[0] ? mph[0].aset : MORPH_AMOUNT_DEF));
    w[1] = (uint8_t)mset_enc(mph[1].n[0] ? mph[1].aset : MORPH_AMOUNT_DEF);
    w[2] = (uint8_t)(morph.cfg & MC_SET);
    if (w[0] != b[0] || w[1] != b[1] || w[2] != ui_morph_cfg) {
        b[0] = ui.mset_seen[0] = w[0];
        b[1] = ui.mset_seen[1] = w[1];
        ui_morph_cfg = ui.mset_seen[2] = w[2];
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    } else if (ui.mset_dirty && fm1_ms - ui.mset_t >= 2000u) {
        ui.mset_dirty = 0;
        settings_save();
    }
}
/* SAVE held, from any page (SPEC 3.5): the dialog for the selected part's sound. A factory sound is saved as a new one of the player's, SAVE AS U26? (the next free
 * place, upreset.c slot_home), a saved sound over itself, OVERWRITE U2 NAME?; K1 picks another place (what it held is gone). With ALGORITHM's BOTH on the MORPH page
 * both parts' (OCT+ saves: upreset.c patch_save_do; OCT- cancels). No place free: STORE FULL. The undo of
 * the last load is OCT- held + a PRESETS turn (load_undo_gate, ui.c undo_swap) */
static int mu_template_pick(uint32_t k)                 /* SAVE with M27 EMPTY picked: the pick moves to the multi that was loaded before it (else M01) and the normal save goes on from there; 1 = handled */
{
    if (k < MU_SLOTS)
        return 0;
    song.g[G_SLOT] = (int16_t)(project_prev_slot() + 1u);
    ui_message("PICK A SLOT, SAVE");
    return 1;
}
static void patch_save_ask(void)
{
    if (cur_page()->graph == GR_PATS) {     /* PATTERNS: the pattern slot picked, the part's pattern over it (the slot's */
        uint32_t ps = pat_pick();                       /* under its name; every slot holds a pattern) */
        if (PS_NUSER && ps >= PS_SLOTS) {
            ui_message("PICK A USER SLOT");
            return;
        }
        confirm_open(CF_HOLD_PSLOT, ps);
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {    /* MULTIS: the multi picked, the music over it under its name (an empty slot: NAME) */
        uint32_t k = (uint32_t)(song.g[G_SLOT] - 1) % MU_SHOWN;
        if (transport_busy())
            ui_message("STOP TO SAVE");
        else if (mu_template_pick(k))
            ;
        else if (project_used(k))
            confirm_open(CF_HOLD_MULTI, k);
        else
            name_open(NK_PROJ_SAVE, k);
        return;
    }
    if (transport_busy()) {                             /* (up_put refuses too: no dialog to say so later) */
        ui_message("STOP TO SAVE");
        return;
    }
    if (cur_page()->graph == GR_BROWSE)
        pl_commit();                                    /* (an accelerated K1 step still waiting loads first) */
    {
        uint32_t trk2 = PART_BOTH() && cur_page()->graph == GR_MORPH ? 2u : song.sel;   /* (the MORPH page
                                                         * only, where the header shows both) */
        uint32_t a = trk2 >= 2u ? slot_both(0) : slot_home(&trk[trk2 % NTRK]), b = trk2 >= 2u ? slot_both(1) : UP_SLOTS - 1u;
        if (a >= UP_SLOTS || b >= UP_SLOTS) {           /* a new sound, and no U place is free */
            ui_message("STORE FULL");
            return;
        }
        if (a == b && trk2 >= 2u) {                     /* both parts play one saved sound: the same slot twice would lose one */
            ui_message("SAME SLOT");
            return;
        }
        ui.svs = (uint8_t)a;                            /* (one part: K1 in the dialog picks another) */
        save_nm[0] = 0;
        confirm_open(CF_SAVE_OVER, trk2);
    }
}
/* every pass (before the screen's own input; the screen dark too): MIDI's queued actions in order, the settings */
static void morph_poll(void)
{
    uint32_t q[MQ_N], n = morph_pop(q), i;
    for (i = 0; i < n; i++) {
        uint32_t pi = (q[i] >> 8) & 0xFFu;
        if (!TIDE_MQ_ROUTE(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi))   /* TIDE hook */
        morph_act(q[i] & 0xFFu, pi == MQ_PART_ALL ? (1u << NSHOWN) - 1u : morph_mask(pi), q[i] >> 16, pi);   /* (ALL: LAYER's wheel) */
    }
    morph_settings();
}

/* ------------------------------------------------------- MODE (step 5) --- */
/* HOME's MODE page (SPEC 5b.1; TIDE: the MODE, XFADE and SPLIT rows of TIDE SETTINGS reach this through tide_ui.c jl_put / tide_knob / tide_list_oct, slot 0, 1, 2): KNOB 1 the output MODE, a detent a mode (SPLIT, STEREO, LAYER from left to right; the
 * detents of one read at once: SPLIT -> LAYER in one change, one dip); KNOB 2 XFADE, KNOB 3 SPLIT, KNOB 4 nothing (the cards
 * line up to the left, no gap in the knobs) (core.h mix_*).
 * The audio ISR takes it at its next block (seq.c mode_apply: every note let go; fx.c the mix's ~50 ms dip). A learned MIDI CC
 * sets it too (MODE has no shipped number: MIDI_MAP_DEFAULTS.csv) */
#define SPLIT_MID 67    /* SPLIT's stored value (note + 1) of the middle key: F#4 = note 66 = key 13 of F3 .. G5 (seq.c kb_raw at octave 0) */
static void mode_knob(uint32_t slot, int32_t s)
{
    int32_t m = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
#if TIDE_PLAYSEL
    if (slot >= 1u && (!song.both || (slot == 1u && m != DM_LAYER)))   /* XFADE and SPLIT in ALGORITHM's middle only; XFADE LAYER's, SPLIT any mode's */
        return;
#else
    if (slot >= 1u && m != DM_LAYER)                    /* XFADE and SPLIT are LAYER's only: no cards, no knobs in DUEL and STEREO */
        return;
#endif
    if (slot == 1u) {                                   /* XFADE 0..100 % (LAYER) */
        int32_t v = clamp((int32_t)mix_xf + s, 0, 100);
        if (v != mix_xf) {
            mix_xf = (uint8_t)v;
        }
        return;
    }
    if (slot == 2u) {                                   /* SPLIT OFF, MIDDLE, then the note C-1 .. G9 (LAYER) */
        int32_t v;
        if (mix_split == 0u && s < 0)                   /* OFF is the left end: a turn left there stays OFF */
            return;
        if (mix_split == 0u && s > 0)                   /* OFF, the first detent right is MIDDLE (the middle of the keys as played: it moves with OCT- / OCT+), more go on as below */
            v = s == 1 ? (int32_t)SPLIT_MIDDLE : clamp((int32_t)kb_raw(SPLIT_KEY) + 1 + s - 2, 1, 128);
        else if (mix_split == SPLIT_MIDDLE)             /* .. left OFF; right: the note MIDDLE stands for now (at octave 0 the MIDDLE KEY of the unit's 27 keys,
                                                         * F3 .. G5, key 13 = F#4, note 66, stored 67), then on from there; no snapping, only the step out of MIDDLE is this long */
            v = s < 0 ? 0 : clamp((int32_t)kb_raw(SPLIT_KEY) + 1 + s - 1, 1, 128);
        else                                            /* a note: by the detents; below the lowest it is MIDDLE (then OFF) */
            v = (int32_t)mix_split + s < 1 ? (int32_t)SPLIT_MIDDLE : clamp((int32_t)mix_split + s, 1, 128);
        if (v != mix_split) {
            mix_split = (uint8_t)v;
        }
        return;
    }
    m = clamp(m - s, 0, DM_N - 1);                      /* (the list reads LAYER, STEREO, DUEL from the top; a turn to the right still goes DOWN it, so toward DUEL = the smaller mode number) */
    if (m == duell_mode_req)
        return;
    duell_mode_req = (uint8_t)m;
#if TIDE_PLAYSEL
    song.both = 1;                                      /* (the row picks ALGORITHM's middle and moves it there, to be heard at once) */
#endif
    ui_say(TIDE_MODE_SAY, DM_NAME[m]);
}
/* PERFORM's SELECT = BALANCE (a position, not steps). SELECT moves a position p between -1 (part 2 only) and +1 (part 1 only);
 * 0 is the middle. It changes only the two MIXER levels, LEVEL 1 and LEVEL 2 (P_LEVEL), nothing else: no limiter, no audio stage. The position is stored as a whole
 * number of detents, perf_bal_pos, -32 .. +32 (32 detents from the middle to each end; p = perf_bal_pos / 32). The levels are never changed step by step: every
 * time they are computed again from the BASE levels (the levels as the user set them) and the position, in linear gain g (the level table LEVEL_Q12, 112 = 0 dB = 4096),
 * then quantised to the nearest table index:
 *     the part that goes down:  g' = g x (1 - |p|)
 *     the part that goes up:    g' = g + (g0dB - g) x |p|        (g0dB = LEVEL_Q12[112])
 * At p = 0 the levels are exactly the base levels (written back as they were, no rounding); at p = +1 part 2 is OFF and part 1 is at 0 dB; at p = -1 the mirror.
 * The base levels are captured when the position leaves 0. While the position is not 0, a change of a level by anyone else (knob, MIDI, editor, a loaded multi) is
 * found at the next SELECT step by comparing both levels with the ones this function wrote last: the levels as they are become the new base and the position
 * goes back to 0 (the step then starts from the middle). A turn to the right moves toward part 2 to the left toward part 1.
 * As the MIXER's knob (ui_layer.c glo_knob): motion_capture (P_LEVEL is no matrix destination: no recording), no MIDI LEARN pick (there is no balance target). Nothing new on the screen: no header message, no number */
#define PERF_BAL_DETENTS 32                             /* detents from the middle to each end */
#define PERF_BAL_HOME 112                               /* params.c P_LEVEL (F_DB): 112 = 0 dB, one step = 0.5 dB */
static int32_t perf_bal_pos;                            /* the position in detents, -32 (part 2 only) .. +32 (part 1 only); 0 = the middle */
static int16_t perf_bal_base[2];                        /* the levels as the user set them, valid while the position is not 0 */
static int16_t perf_bal_last[2];                        /* the levels this function wrote last, to find a change from outside */
static int32_t perf_bal_index(int32_t g)                /* the nearest level-table index (0 .. 127) to a linear gain, Q12 */
{
    int32_t i, best = 0, bd = 0x7FFFFFFF;
    for (i = 0; i < 128; i++) {
        int32_t d = (int32_t)LEVEL_Q12[i] - g;
        d = d < 0 ? -d : d;
        if (d < bd)
            bd = d, best = i;
    }
    return g <= 0 ? 0 : best;
}
/* the stateless formula: the level of one part from its base level, the position in detents (-32 .. +32) and whether this part is the one that goes up */
static int32_t perf_bal_level(int32_t base, int32_t detents, int32_t up)
{
    int32_t n = detents < 0 ? -detents : detents, g = (int32_t)LEVEL_Q12[base & 127], g0 = (int32_t)LEVEL_Q12[PERF_BAL_HOME];
    if (!n)
        return base;                                    /* (the middle: exactly the level the user set) */
    if (up)
        g += ((g0 - g) * n + (g0 >= g ? PERF_BAL_DETENTS / 2 : -PERF_BAL_DETENTS / 2)) / PERF_BAL_DETENTS;   /* g' = g + (g0dB - g) x |p| */
    else
        g = (g * (PERF_BAL_DETENTS - n) + PERF_BAL_DETENTS / 2) / PERF_BAL_DETENTS;                          /* g' = g x (1 - |p|) */
    return perf_bal_index(g);
}
static void perf_balance(int32_t s)
{
    int32_t k, pos;
    if (perf_bal_pos != 0 && (trk[0].p[P_LEVEL] != perf_bal_last[0] || trk[1].p[P_LEVEL] != perf_bal_last[1]))
        perf_bal_pos = 0;                               /* (a level was changed from outside: what stands now is the new base, the position is the middle) */
    if (perf_bal_pos == 0) {
        perf_bal_base[0] = trk[0].p[P_LEVEL];
        perf_bal_base[1] = trk[1].p[P_LEVEL];
    }
    pos = perf_bal_pos - s;                             /* (a step to the right = toward part 2 = the position falls) */
    pos = pos < -PERF_BAL_DETENTS ? -PERF_BAL_DETENTS : pos > PERF_BAL_DETENTS ? PERF_BAL_DETENTS : pos;
    perf_bal_pos = pos;
    for (k = 0; k < 2; k++) {
        track_t *t = &trk[k];
        int32_t v = perf_bal_level(perf_bal_base[k], pos, k == 0 ? pos > 0 : pos < 0);   /* (part 1 goes up for a positive position, part 2 for a negative one) */
        if (t->p[P_LEVEL] != v) {
            t->p[P_LEVEL] = (int16_t)v;
            motion_capture(t, P_LEVEL, t->p[P_LEVEL]);
        }
        perf_bal_last[k] = t->p[P_LEVEL];
    }
}
/* the MODE <-> its settings byte (ui.c ui_mode_set), as morph_settings: a byte changed from outside (power-on, a settings
 * import, the editor's restore) is asked for; a change made here or by a learned MODE CC is written into it and saved ~2 s after the
 * last one (morph_settings saves: mset_dirty) */
static void mode_settings(void)
{
    uint32_t b = ui_mode_set, w = duell_mode_req < DM_N ? duell_mode_req : DM_SPLIT;
    uint8_t mb[2] = {ui_mix_xf, ui_mix_split}, mw[2] = {mix_xf, mix_split};   /* ([15][5], BALANCE's byte, is a spare: neither read nor written) */
    if (!ui.mix_ok || mb[0] != ui.mix_seen[0] || mb[1] != ui.mix_seen[1]) {   /* from outside */
        mix_xf = mb[0] <= 100u ? mb[0] : 0u;
        mix_split = mb[1] <= 128u || mb[1] == SPLIT_MIDDLE ? mb[1] : 0u;   /* (MIDDLE) */
        memcpy(ui.mix_seen, mb, 2);
        ui.mix_ok = 1;
    } else if (mw[0] != mb[0] || mw[1] != mb[1]) {       /* changed here, by a typed XFADE or SPLIT CC (no shipped numbers) or a MULTI */
        ui_mix_xf = mw[0];
        ui_mix_split = mw[1];
        memcpy(ui.mix_seen, mw, 2);
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
    if (!ui.mode_ok || b != ui.mode_seen) {
        duell_mode_req = (uint8_t)(b < DM_N ? b : DM_SPLIT);
        ui.mode_seen = (uint8_t)b;
        ui.mode_ok = 1;
        return;
    }
    if (w != (b < DM_N ? b : DM_SPLIT)) {
        ui_mode_set = ui.mode_seen = (uint8_t)w;
        ui.mset_dirty = 1;
        ui.mset_t = fm1_ms;
    }
}

#if DUELL_TEST_MODE
/* MENU > SYSTEM > TEST (ui_menu.c graph_test): KNOB 1 MORPH and KNOB 2 ROLL are the MORPH page's (the same code: the morph fader of the part(s) the
 * MORPH TARGET names; ROLL A|B with its twist gesture), KNOB 3 LOAD MULTI steps through the used multis M01..M16 (clamped at the
 * ends, empty slots skipped) and loads the one it stops on at once (no dialog; playing goes on), KNOB 4 RESET clears the peak hold, the
 * missed count and restarts the average window */
static void test_knob(uint32_t slot, int32_t s)
{
    if (slot < 2u) {
        if (slot)
            morph_roll_twist(s);
        else
            morph_knob(0u, s);
        return;
    }
    if (slot == 3u) {
        test_reset();
        ui_message("RESET");
        return;
    }
    {
        int32_t k = (int32_t)test_slot(), dir = s > 0 ? 1 : -1, n = s > 0 ? s : -s, to = k;
        char b[24];
        if (k >= (int32_t)MU_SHOWN) {
            ui_message("NO MULTI SAVED");
            return;
        }
        for (; n > 0; n--) {
            int32_t j = to + dir;
            while (j >= 0 && j < (int32_t)MU_SHOWN && !project_used((uint32_t)j))
                j += dir;
            if (j < 0 || j >= (int32_t)MU_SHOWN)
                break;
            to = j;
        }
        if (to == k)
            return;
        test_pick = (uint8_t)to;
        project_load((uint32_t)to);
        if (project_cur_slot() != (uint32_t)to)        /* (empty or damaged: its own message stands) */
            return;
        str_cpy(b, "LOADED ", sizeof b);
        mu_label(b + 7, (uint32_t)to);
        str_cpy(b + str_len(b), " ", 2);
        project_cur_name(b + str_len(b));
        ui_message(b);
        test_t = 0;                                    /* (the meter's window starts over with the new load) */
    }
}
#endif

/* GLO > MIDI: the parts' MIDI channels (seq.c midi_pch) <-> their settings bytes (ui.c ui_midi_p1 / ui_midi_p2: 0 = the default, part 1
 * channel 1, part 2 channel 2; else the channel 1..16). A byte changed from outside (power-on, a settings import) is read here; a change
 * made on the page is written and saved ~2 s after the last one (morph_settings' timer) */
static uint32_t midi_ch_get(uint32_t k)
{
    uint32_t b = k ? ui_midi_p2 : ui_midi_p1;
    return b >= 1u && b <= 16u ? b - 1u : k;
}
static void midi_ch_sync(void)
{
    uint32_t k;
    for (k = 0; k < 2u; k++)
        if (midi_pch[k] != midi_ch_get(k))
            midi_pch[k] = (uint8_t)midi_ch_get(k);
    for (k = 0; k < 4u; k++)
        if (sc_midi[k] != sc_get(k))
            sc_midi[k] = (uint8_t)sc_get(k);
}
static void midi_ch_put(uint32_t k, uint32_t ch)
{
    uint8_t *b = k ? &ui_midi_p2 : &ui_midi_p1;
    if (ch > 15u || *b == (uint8_t)(ch + 1u))
        return;
    *b = (uint8_t)(ch + 1u);
    midi_pch[k] = (uint8_t)ch;
    ui.mset_dirty = 1;
    ui.mset_t = fm1_ms;
}
/* GLO's MIDI pages. MIDI: KNOB 1, 2 PART 1 CHANNEL, PART 2 CHANNEL (1..16, clamped, always adjustable, never faded), KNOB 3 MIDI IN (right = ANY CHANNEL,
 * left = PART CHANNEL: the project's G_ROUTE, stored 0 PART, 1 ANY), KNOB 4 none (CLK is on TEMPO). MIDI LEARN: KNOB 1 right = ON, left = OFF; KNOB 2 right = CLEAR every learned CC (SIDECHAIN's two
 * knobs are the DUCK parameters': the generic path) */
/* TEMPO's KNOB 2 TAP: each detent, either way, is one tap. The tempo of the last 4 taps (their mean interval; two taps
 * are enough) is set at once; 2 s without a tap starts over. The internal clock only (an external clock sets the tempo) */
#define TAP_RESET_MS 2000u
static void tempo_tap(void)
{
    uint32_t n = ui.tap_n, i, span;
    if (clock_src()) {
        ui_message("TAP: CLOCK IS EXT");
        return;
    }
    if (n && fm1_ms - ui.tap_t[n - 1u] > TAP_RESET_MS)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            ui.tap_t[i] = ui.tap_t[i + 1u];
        n = 3;
    }
    ui.tap_t[n++] = fm1_ms;
    ui.tap_n = (uint8_t)n;
    span = ui.tap_t[n - 1u] - ui.tap_t[0];
    if (n >= 2u && span) {
        uint32_t ob;
        MORPH_LOCK();                                   /* (interrupts off: the audio interrupt moves the positions) */
        ob = beat_samples();       /* (a jump on the internal clock keeps each part's step phase, as an external */
        song.g[G_BPM] = (int16_t)clamp((int32_t)((60000u * (n - 1u) + span / 2u) / span), GP[G_BPM].min, GP[G_BPM].max);
        if (song.playing && !clock_src() && beat_samples() != ob)   /* clock's tempo change does: no flam of owed steps, the arp stays on the grid) */
            clock_rescale(ob, beat_samples());
        MORPH_UNLOCK();
        ui.bpm_t = 40;
    }
}
/* the taps of the last 2 s counted (the TAP card shows them), 0 = none now */
static uint32_t tempo_tapping(void) { return ui.tap_n && fm1_ms - ui.tap_t[ui.tap_n - 1u] <= TAP_RESET_MS ? ui.tap_n : 0u; }
/* TEMPO's KNOB 4 CLK: the clock source AUTO / INT / USB / TRS (in that order: params.c CLK_ORDER), a detent a step, clamped */
static void clock_knob(int32_t steps)
{
    int16_t *cp = &song.g[G_CLOCK];
    int16_t v = (int16_t)param_turn(&GP[G_CLOCK], *cp, steps > 0 ? 1 : -1);
    if (v != *cp) {
        *cp = v;
    }
}
/* CLK AUTO: the header says once when the clock it plays on changes by itself (CLOCK USB, CLOCK TRS, CLOCK INT); not when
 * the CLK choice was changed (the knob says that: until the audio side has taken it, and one frame more, the source is only noted); every
 * frame (ui_input) */
static void clock_poll(void)
{
}
/* GLO > MODULES (core.h MODS_*, ui.c mods_put): K1 ARP, K2 SEQ, K3 SENDS, K4 PART FX, each a switch: right ON, left OFF (a
 * detent switches, as MIDI IN). The header says what the change does; MIDI LEARN cannot learn them (device switches, no CC) */
static void mods_knob(uint32_t slot, int32_t steps)
{
    uint32_t k = slot & 3u, bit = 1u << k, off = steps < 0;
    if (!steps)
        return;
    if (k < 2u) {                                       /* ARP and SEQ have three values, left to right OFF, FOLLOWS PATCH, KEEPS RUNNING */
        uint32_t was = mods_run_get(k), now = (uint32_t)clamp((int32_t)was + steps, 0, 2);
        if (now != was) {
            mods_run_put(k, now);                       /* (no header message: it would replace the page's title; the state is the value of its line) */
        }
        if (ui.ml.on)
            ui_say(MODS_NAME[k], ": NO LEARN");
        return;
    }
    if (((mods_get() & bit) != 0u) != off) {
        mods_put(bit, off);
    }
    if (ui.ml.on)
        ui_say(MODS_NAME[k], ": NO LEARN");             /* (as SPACE: no CC can be learned for a device switch) */
}
static void midi_knob(uint32_t slot, int32_t steps)
{
    if (cur_page()->graph == GR_MLEARN) {
        if (slot == 0u && steps && (steps > 0) != (ui.ml.on != 0u))
            ml_toggle();
        else if (slot == 1u && steps > 0)
            ui_message(ml_clear_all() ? "LEARN CLEARED" : "NOTHING LEARNED");
        return;
    }
    if (cur_page()->graph == GR_SCHAIN) {              /* SIDECHAIN: K1 P1 CH, K2 P1 NOTE, K3 P2 CH, K4 P2 NOTE (any SRC: a device setting). PART FX OFF: the ducker is skipped, no cards */
        uint32_t n;
        if ((mods_off & MODS_PFX) || !steps)
            return;
        if (slot & 1u) {
            n = (uint32_t)clamp((int32_t)sc_get(slot) + accel(EN_K1 + slot, steps, 127), 0, 127);
            sc_put(slot, n);
        } else {
            n = (uint32_t)clamp((int32_t)sc_get(slot) + steps, 0, 15);
            sc_put(slot, n);
        }
        return;
    }
    if (cur_page()->graph != GR_MIDI)
        return;
    {
        uint8_t vis[4];                                  /* T0227: the cards moved left (ui_draw.c midi_cards): knob k is the k-th that shows */
        uint32_t n = midi_cards(vis);
        if (slot >= n)
            return;
        slot = vis[slot];
    }
    if (slot == 2u) {
        uint32_t r = steps > 0 ? 1u : steps < 0 ? 0u : (uint32_t)song.g[G_ROUTE] == 1u;
        if (r != (uint32_t)(song.g[G_ROUTE] == 1)) {
            song.g[G_ROUTE] = (int16_t)r;
        }
        return;
    }
    if (slot < 2u) {
        uint32_t ch;
        ch = (uint32_t)clamp((int32_t)midi_ch_get(slot) + steps, 0, 15);
        midi_ch_put(slot, ch);
    }
}

/* the SCALE page's (and the SCL quick layer's) knobs, GLOBAL (core.h): K1 SCALE, K2 ROOT, K3 OFF-SCALE SNAP / PLAY, K4 none. Edits the RAM globals;
 * scale_sync (ui.c) keeps them in the settings. OFF-SCALE with the scale CHROMATIC has no card (nothing to snap) and its knob does nothing: the choice is kept for when a scale
 * is set */
static void scale_knob(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        int32_t v = clamp((int32_t)param_turn(&SCALE_D, scale_g, accel(EN_K1, steps, 0)), 0, SCALE_D.max);
        scale_g = (int16_t)v;
    } else if (slot == 1u) {
        root_g = (int16_t)clamp((int32_t)param_turn(&ROOT_D, root_g, accel(EN_K1 + 1u, steps, ROOT_D.max - ROOT_D.min)), 0, 11);
    } else if (slot == 2u && steps && scale_g) {      /* (CHROMATIC: the OFF-SCALE card is not shown, its knob does nothing) */
        offscale_g = (uint8_t)(steps > 0 ? OS_PLAY : OS_SNAP);
    }
}

static void schain_jump(uint32_t knob, int32_t steps);
/* the matrix's DEST knob (the hide rule for modulation; release_drafts/MATRIX_DESTINATIONS.md): from `was`, the turn param_turn made to v
 * goes on in its direction past every destination the selected part does not offer now (mod.c mod_dst_offered: the EQ gains and list engine slots,
 * the slots and the SHAPE the current wave does not use, ..); with none left that way it stays where it was. A stored route to one stays and plays: the knob
 * only does not stop on it (turning away from it leaves it) */
static int32_t dst_turn(const param_desc_t *d, int32_t was, int32_t v)
{
    int32_t dir = enum_rank(d, v) > enum_rank(d, was) ? 1 : -1, n;
    if (v == was)
        return v;
    for (n = 0; n < MD_N && !mod_dst_offered(TSEL, v); n++) {
        int32_t w = param_turn(d, v, dir);
        if (w == v)
            return was;                                 /* (the end of the list: nothing offered beyond) */
        v = w;
    }
    return mod_dst_offered(TSEL, v) ? v : was;
}

static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
    const scope_ops_t *op = scope_ops(pg->scope);
    if (op && op->knob) {                                 /* a page with a controller of its own (ui.c SCOPE_OPS) */
        op->knob(slot, steps);
        return;
    }
    uint32_t knob = slot;                                 /* (the knob turned; slot: the page's card it addresses) */
    if (page_compacts(pg)) {                              /* the cards that show moved left: knob k is the k-th of them (ui_draw.c page_cards) */
        slot = knob_slot(pg, slot);
        if (slot > 3u)
            return;
    }
    if (steps && wv_e2_card(pg, slot) && mod_wv_slot(TSEL, slot - 1u, 1) == WV_E2_NONE) {   /* WAVE EDIT 2 K2 / K3 (params.c): the matrix slot it turns, taken now */
        ui_message("MATRIX FULL");                   /* (8 slots with amounts: the knob takes none) */
        return;
    }
    if (pg->graph == GR_TEMPO && slot == TEMPO_TAP_SLOT) {   /* TEMPO's KNOB 2 TAP: a detent either way is one tap (external clock: no card, no tap) */
        if (!clock_src())
            tempo_tap();
        return;
    }
    if (pg->graph == GR_TEMPO && slot == 0u) {            /* KNOB 1 CLK: the clock source (first; the source decides whether TEMPO is live) */
        if (steps)
            clock_knob(steps);
        return;
    }
    if (pg->scope == SC_MIDI && pg->id[slot & 3u] == 0xFFu) {   /* GLO's MIDI, MIDI LEARN: the channels, LEARN (KNOB 3, 4: the DUCK's own below) */
        midi_knob(slot, steps);
        return;
    }
    if (slot == 3u && duck_midi_page(pg)) {               /* DUCK 1/2 with SRC MIDI: K4 jumps to GLO > SIDECHAIN (the MIDI setup lives there) */
        schain_jump(knob, steps);
        return;
    }
    if (pg->graph == GR_EVENTS) {                         /* PARAMETER LOCKS (ui_events.c) */
        ev_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_ENGINE && slot == 0u) {           /* EDIT's first page (SPEC 1.2): KNOB 1 the next / previous engine (the PRESETS order, as the PRESETS */
        select_engine(eng_step(TSEL->eng_req, steps));    /* page's KNOB 2: select_engine); KNOB 2..4 the engine's first three controls (below, as any parameter card) */
        preset_hinted();
        return;
    }
    if (pg->graph == GR_BROWSE) {                         /* PATCHES: KNOB 1 the patch (the slot), KNOB 2 TYPE, */
        if (slot != 0u)
            pl_commit();                                  /* (a waiting accelerated step loads before another knob acts) */
        if (slot == 0u) {                                 /* KNOB 3 the star (left) and SAVE (right), KNOB 4 ENGINE: a filter, the part's engine stays */
            pl_step(EN_K1, steps);                        /* (KNOB ACCEL ON: by the turn speed, the sound it ends on loads: ui.c pl_step) */
        } else if (slot != 2u) {                          /* TYPE: ALL BASS ACID .. FX FAV, ENGINE: ALL ANALOG FM6 .. (ui.c list_kinds), no wrap */
            list_turn(slot == 3u, steps);
        } else {                                          /* one act a turn, however far it goes (gesture 1), so a bounce back after the star opens no window */
            int32_t d = gesture_det(1u, steps, 1);
            if (d > 0)                                    /* SAVE: the same window as the SAVE button held (rename, another slot, overwrite) */
                patch_save_ask();
            else if (d)                                   /* the star of the sound that plays, on / off, also when the filters leave it out (so a star taken off under FAV comes back; */
                preset_mark(!preset_favorite());          /* a sound in no slot: no star on the card, NO SLOT) */
        }
        return;
    }
    if ((act_cols() >> slot) & 1u) {                      /* an action's knob picks it (right) or drops it (left); */
        ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;   /* OCT+ does it (act_do) */
        return;
    }
    if (pg->graph == GR_PATS) {                          /* KNOB 1 the pattern */
        if (slot == 0u)
            ui.ppick = (uint8_t)clamp((int32_t)pat_pick() + steps, 0, (int32_t)pat_count() - 1);
        return;
    }
    if (fop_page(pg->graph)) {                           /* FM6's operators: KNOB 1 OP, 2..4 its bytes (ui_fm6op.c) */
        fop_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MOD && slot == 0u) {             /* MOD: KNOB 1 the slot, 2..4 its SRC DST AMT */
        mod_ui_slot = (uint8_t)clamp((int32_t)mod_ui_slot + (steps > 0 ? 1 : -1), 0, 3);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))   /* (a blank "-" card: no knob acts on it; e.g. a missing engine's) */
        return;
    if (card_hidden_vp(vp))                              /* a card the selection makes inapplicable (ui_draw.c): not shown, its knob does nothing */
        return;
    int32_t was = *vp;
    uint32_t bm = 0, bwid = 0;                           /* EDITABLE B (cloud job G): at the fader's B end a knob on a value the morph can move sets End B's (1); a value both ends share moves both (2) */
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {
        bwid = (uint32_t)(vp - TSEL->p);
        bm = morph_b_mode(song.sel, bwid);
    }
    if (bm == 1u) {                                      /* the turn starts from what is heard and shown, End B's value; A stays as it is, nothing is recorded or learned from it but the pick */
        int32_t cur = morph_view(song.sel, bwid);
        v = param_turn(d, cur, accel(EN_K1 + knob, steps, d->fmt == F_ENUM && d->max - d->min < 24 ? 0 : d->max - d->min));
        if (v != cur) {
            if (morph_b_set(song.sel, bwid, v))
                ui_message("B FULL: 32 VALUES");
            else if (rec_on(TSEL) && morph_b_say(3u, bwid))
                ui_message("B: NOT RECORDED");
        }
        if (bwid < P_COUNT)
            ml_knob(TSEL, bwid);                         /* (MIDI LEARN: picked) */
        return;
    }
    v = param_turn(d, *vp, accel(EN_K1 + knob, steps, d->fmt == F_ENUM && d->max - d->min < 24 ? 0 : d->max - d->min));   /* (the encoder turned: its acceleration) */
    if (d->names == N_MDST && pg->scope != SC_GLOBAL)
        v = dst_turn(d, was, v);                         /* the matrix DEST passes what is not offered (mod.c mod_dst_offered) */
    if (vp == &TSEL->p[P_TWTYPE])
        twin_type_set(TSEL, v == TT_COMB && ENGI_NO_COMB(TSEL->eng_req) ? TT_LADDER : v);   /* cloud job H: filter 2's TYPE (COMB is not in the list on WAVE and PHYS: the knob ends at LADDER, and twin_type_set refuses it anyway; entering or leaving COMB gives RES and CUTOFF 2 the new kind's defaults) */
    else if (vp == &XV(TSEL, X_LINK))
        twin_link_set(TSEL, v);                          /* .. and LINK keeps the sound (CUTOFF 2 converted between OFFSET and CUTOFF) */
    else
        *vp = (int16_t)v;
    if (bm == 2u && v != was && morph_b_say(2u, bwid))
        ui_message("SAME ON A AND B");
    if (vp == &TSEL->p[P_DKSRC])
        duck_set_part(song.sel);                         /* DUCK SRC PART on one part only: the other part's ducker goes OFF (params.c) */
    if (vp == &song.g[G_DMODE]) {                        /* the MODE in full in the header; into RANDOM / OCT UP with CHANCE at 0: it starts at DMD_CHANCE_DEF, said too (params.c dly_mode_changed) */
        if (dly_mode_changed(was))   /* (the full word OCTAVE UP + ": CHANCE 40 %" is 154 px, over the header message room of 150: that one message keeps OCT UP) */
            ui_say(song.g[G_DMODE] == DMD_OCTUP ? "OCT UP" : dly_mode_full(), ": CHANCE 40%");
        else
            ui_message(dly_mode_full());
    } else if (vp == &song.g[G_DMDEP]) {
        dmd_auto = 0;                                    /* (a turn of the DEPTH / CHANCE card: the value is the player's) */
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + P_COUNT && mod_is_src((uint32_t)(vp - TSEL->p)) && !*vp) {   /* a matrix SRC set to OFF: the slots after it move up (mod.c mod_compact); the cursor stays: it shows the slot that moved in */
        mod_compact(TSEL);
        ui_redraw();
    }
    if (pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN) {   /* (a global's: no automation or learn) */
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);   /* (record on: a lock, motion.c motion_knob_lock; the extension
                                                         * slots too, so SUB LEVEL, a matrix destination, is recorded as well) */
        if (vp < TSEL->p + P_COUNT)
            ml_knob(TSEL, (uint32_t)(vp - TSEL->p));    /* (MIDI LEARN: picked) */
    }
}

/* ---------------------------------------------------- OCT- + a knob: RESET --- */
/* OCT- held and a knob turned, on a normal page: that knob's card goes to its DEFAULT (the parameter's `def` in the table; the bipolar and
 * macro cards to their natural zero / centre), once, with "RESET <CARD>" in the header. The turn itself is not applied, and the knob's further
 * detents are ignored until it has been still for KR_QUIET_MS (no creeping after the reset, also after OCT- is let go). Normal turning (OCT-
 * not held) is unchanged. OCT- used so is a modifier: its release moves no octave (oct_rel). The reset goes through the same writes as a turn
 * (motion capture, MIDI LEARN) so automation and learn see a move to the default.
 * Where OCT- keeps its other meaning there is no reset (the press never began as a plain OCT-, oct_pend bit 0): the dialogs, NAME, the menu,
 * the action pages (act_cols: PATTERNS, MULTIS, TOOLS, the SAVE / LOAD / CLEAR / INIT pages, PARAMETER LOCKS), a SET layer (put back), MIDI LEARN
 * (clear) and any layer button held (the layer's knobs are the layer's). The QUICK EDIT layers (EDIT, LFO, ENV, ARP held) do reset their
 * cards (ui_layer.c layer_quick_reset); in QUICK FILTER a plain OCT- (no knob turned) still puts back */
static uint8_t oct_pend;                                /* bit 0 OCT-, bit 1 OCT+: pressed on a normal page, not let go yet */
static uint8_t oct_mod;                                 /* bit 0: OCT- was used as a modifier (a knob reset), bit 1 OCT+ (TIDE: the MORPH page's new End B): no octave on its release */

/* Commit a knob link into GLO and swallow the detents still in flight. */
static void glo_knob_jump(uint32_t page, uint32_t knob)
{
    ui.page = (uint8_t)page;
    ui.fam_last[FAM_GLO] = ui.page;
    knob &= 3u;
    kr_on[knob] = 1;
    kr_t[knob] = fm1_ms;
    page_entered();
}

/* DUCK 1/2 (FX) while the part's SRC is MIDI: K4 is a link card to GLO > SIDECHAIN (params.c duck_midi_page) */
static void schain_jump(uint32_t knob, int32_t steps)
{
    uint32_t i;
    if (!steps)
        return;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO && PAGES[i].graph == GR_SCHAIN)
            break;
    if (i >= NPAGES)
        return;
    glo_knob_jump(i, knob);
}

/* a twist of any knob of a page whose module is OFF (ui.c off_module, the notice of ui_graph.c graph_off) jumps to GLO > MODULES; the rest of that twist is swallowed (kr_on) in glo_knob_jump */
static void off_knob(uint32_t knob, int32_t steps)
{
    uint32_t i;
    if (!steps)
        return;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO && PAGES[i].scope == SC_MODS)
            break;
    if (i >= NPAGES)
        return;
    glo_knob_jump(i, knob);
}

/* 0: no reset on this card (the turn goes on as ever); 1: reset (said); 2: the card is not shown (a selection makes it inapplicable): nothing */
static int reset_desc(const param_desc_t *d, int16_t *vp, track_t *t, const char *name)
{
    if (!d || !vp || d->max == d->min || (d->label && d->label[0] == '-'))
        return 0;
    if (card_hidden_vp(vp))                             /* a card that is not shown (ui_draw.c card_hidden_vp): its knob does nothing */
        return 2;
    int32_t was = *vp, want = d->def;
    if (t && fm6_env_knob(t, vp) >= 0)
        want = fm6_env_value(t, (uint32_t)fm6_env_knob(t, vp));   /* (FM6's AMP ENV knob goes back on the number its patch gives) */
    if (t && vp == &t->p[P_TWTYPE])
        twin_type_set(t, d->def);                       /* (cloud job H: TYPE and LINK reset through their setters) */
    else if (t && vp == &XV(t, X_LINK))
        twin_link_set(t, d->def);
    else
        *vp = (int16_t)want;
    if (t && vp >= t->p && vp < t->p + P_COUNT && morph_view_on((uint32_t)(t - trk))) {   /* under a live morph the card shows
                                                         * live + (blend - Original) (morph.c morph_view), so the stored default is not what is heard or shown. The reset means the SOUNDING value:
                                                         * the stored one is moved by the difference (a continuous value: once; a stepped one: up to three tries), clamped to the range */
        uint32_t id = (uint32_t)(vp - t->p), tries;
        for (tries = 0; tries < 3u; tries++) {
            int32_t shown = morph_view((uint32_t)(t - trk), id);
            if (shown == want)
                break;
            *vp = (int16_t)clamp(*vp + (want - shown), d->min, d->max);
        }
    }
    if (vp == &song.g[G_DMODE])
        dly_mode_changed(was);                          /* MODE reset to DIGITAL: an unchanged CHANCE of the unit's own goes back to 0 */
    else if (vp == &song.g[G_DMDEP])
        dmd_auto = 0;
    if (t && vp >= t->p && vp < t->p + EXT_P_LEN) {
        motion_capture(t, (uint32_t)(vp - t->p), *vp);   /* (the extension slots too, as edit_param) */
        if (vp < t->p + P_COUNT)
            ml_knob(t, (uint32_t)(vp - t->p));
    }
    (void)name;
    return 1;
}
static int reset_say(const char *name)
{
    (void)name;
    return 1;
}
static void tide_home(uint32_t mask);                  /* (tide_ui.c) */
/* HOME as the sound: each knob back to the loaded sound's value (home_reset). The MORPH page of before: K1 back to the Original sound, as OCT- + K1 on AUTO TIDE (tide_home: the glide stops); K2..K4 the macro's parameters back to the loaded
 * sound's values (morph.c h1_orig), on the part(s) the selection names (a global once: h1_gorig); a card the selection hides (ECHO with SENDS OFF): nothing (2) */
#if TIDE_HOME
static int reset_morph(uint32_t k) { return home_reset(k); }
#else
static int reset_morph(uint32_t k)
{
    uint32_t mask = morph_mask(song.sel), p, j, wm = 0;
    const kn_e *en = KN_E[kn_cur()][(k - 1u) % 3u];
    if (k == 0u) {
        tide_home(mask);
        ui_message("BACK TO ORIGINAL");
        return 1;
    }
    for (p = 0; k == 3u && p < NSHOWN; p++)              /* (b21: a WAVE part's K4 is WARP AMOUNT: back to the sound's, morph.c h1_worig) */
        if (((mask >> p) & 1u) && h1_wrp(&trk[p])) {
            wm |= 1u << p;
            trk[p].p[P_E2] = h1_worig[p];
            motion_capture(&trk[p], P_E2, trk[p].p[P_E2]);
            ml_knob(&trk[p], P_E2);
        }
    mask &= ~wm;
    if (!mask)
        return 1;
    if (en[0].ix < KN_NP ? card_hidden_vp(&trk[(wm >> song.sel) & 1u ? song.sel ^ 1u : song.sel].p[KN_ID[en[0].ix]]) : card_hidden_vp(&song.g[KN_ID[en[0].ix]]))
        return wm ? 1 : 2;
    for (j = 0; j < 3u; j++) {                           /* (all of the macro's parameters back to the sound's; the lead's learn last) */
        uint32_t ix = en[2u - j].ix, id = KN_ID[ix];
        if (!en[2u - j].mul)
            continue;
        kn_acc[(k - 1u) % 3u][2u - j] = 0;
        if (ix >= KN_NP) {
            song.g[id] = h1_gorig[ix - KN_NP];
            continue;
        }
        for (p = 0; p < NSHOWN; p++)
            if ((mask >> p) & 1u) {
                trk[p].p[id] = h1_orig[p][ix];
                if (id == P_DKDEP)
                    trk[p].p[P_DKSRC] = (int16_t)h1_orig[p][K_DKS];
                motion_capture(&trk[p], id, trk[p].p[id]);
                ml_knob(&trk[p], id);
            }
    }
    return 1;
}
#endif
static int reset_perf(uint32_t k)
{
    if (k == 0u) {
        morph_act(MQ_FADER, morph_mask(song.sel), 0u, song.sel);
        return reset_say("MORPH");
    }
    if (k == 1u) {
        perf_space = 0;
        return reset_say("SPACE");
    }
    if (k == 2u) {
        perf_filt = 0;
        return reset_say("KILL");
    }
    perf_depth = 100;
    return reset_say("DEPTH");
}
static int reset_scale(uint32_t k)
{
    if (k == 0u) {
        scale_g = SCALE_D.def;
        return reset_say("SCALE");
    }
    if (k == 1u) {
        root_g = ROOT_D.def;
        return reset_say("ROOT");
    }
    return 0;
}
static int reset_midi(uint32_t k)                       /* SIDECHAIN: that channel or note to its default (channel 10, note C2) */
{
    if (cur_page()->graph != GR_SCHAIN || (mods_off & MODS_PFX))
        return 0;
    sc_put(k, (k & 1u) ? SC_NOTE_DEF : SC_CH_DEF);
    return reset_say(k == 0u ? "P1 SC CH" : k == 1u ? "P1 SC NOTE" : k == 2u ? "P2 SC CH" : "P2 SC NOTE");
}
static int reset_mods(uint32_t k)                       /* GLO > MODULES: the switch to its default, ON */
{
    if ((k & 3u) < 2u)
        mods_run_put(k & 3u, 1u);                       /* (ARP, SEQ: FOLLOWS PATCH) */
    else
        mods_put(1u << (k & 3u), 0u);
    return 1;                                           /* (reset to ON, no "RESET .." message over the title) */
}
static int reset_glo(uint32_t k)                        /* GLO's MIXER: K1 LEVEL 1, K2 LEVEL 2, K3 PAN 1, K4 PAN 2 (PAN in DUEL: no card, no reset) */
{
    static const char *const GN[4] = {"LEVEL 1", "LEVEL 2", "PAN 1", "PAN 2"};
    uint32_t id = (k >> 1) & 1u ? P_PAN : P_LEVEL;
    track_t *t = &trk[k & 1u];
    if (id == P_PAN && duell_mode_req == DM_SPLIT)
        return 2;                                       /* (no card: the knob does nothing, OCT- was a modifier) */
    return reset_desc(&TP[id], &t->p[id], t, GN[k & 3u]);
}
static int knob_reset(uint32_t k)
{
    const page_t *pg = cur_page();
    const scope_ops_t *op = scope_ops(pg->scope);
    const param_desc_t *d;
    int16_t *vp;
    if (act_cols())
        return 0;
    if (op)                                             /* a page with a controller of its own (ui.c SCOPE_OPS) */
        return op->reset ? op->reset(k) : 0;
    if (page_compacts(pg)) {                            /* T0227: knob k is the k-th card that shows (ui_draw.c page_cards); none: nothing to reset */
        k = knob_slot(pg, k);
        if (k > 3u)
            return 2;
    }
    if (pg->graph == GR_EVENTS || (pg->graph == GR_ENGINE && k == 0u) || pg->graph == GR_BROWSE || pg->graph == GR_PATS ||
        (pg->graph == GR_MOD && k == 0u) || fop_page(pg->graph) ||
        (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) || (pg->scope == SC_MIDI && pg->id[k & 3u] == 0xFFu))
        return 0;
    d = page_desc(pg, k, &vp);
    if (d && vp && pg->scope != SC_GLOBAL && vp >= TSEL->p && vp < TSEL->p + EXT_P_LEN && d->max != d->min && !(d->label && d->label[0] == '-') && !card_hidden_vp(vp) &&
        morph_b_mode(song.sel, (uint32_t)(vp - TSEL->p)) == 1u) {   /* EDITABLE B: at the B end the reset is End B's value to the default, A stays */
        morph_b_set(song.sel, (uint32_t)(vp - TSEL->p), d->def);
        return 1;
    }
    return reset_desc(d, vp, pg->scope == SC_GLOBAL ? 0 : TSEL, 0);
}

/* OCT- / OCT+ on a normal page act on RELEASE (the dialogs, menu and action pages act on release too: oct_taps). Called each
 * pass: a button let go moves the octave one step, unless OCT- was a modifier (a knob reset while it was down) or both were down together
 * (then the octave went to 0 at the second press, ui_input's loop). `blocked`: a screen where OCT± mean something else is up: nothing is
 * kept pending (a press made there is no octave later) */
static void oct_rel(int blocked)
{
    uint32_t now = ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1;
    uint32_t rel;
    if (blocked) {
        oct_pend = 0;
    } else {
        rel = oct_pend & ~now;
        if ((rel & 1u) && !(oct_mod & 1u)) {
            song.octave += song.octave > -3 ? -1 : 0;
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;                  /* (the OCTAVE page, ui_draw.c) */
            ui_redraw();
        }
        if ((rel & 2u) && !(oct_mod & 2u)) {
            song.octave += song.octave < 3 ? 1 : 0;
            oct_show_t0 = fm1_ms ? fm1_ms : 1u;
            ui_redraw();
        }
        oct_pend &= (uint8_t)now;
    }
    if (!(now & 1u))
        oct_mod &= (uint8_t)~1u;
    if (!(now & 2u))
        oct_mod &= (uint8_t)~2u;
}

/* OCT+ on an action page: the picked action. A load stays picked (browse and load again); the others
 * are dropped once done. Flash writes only while stopped; over the user's data: the dialog */
static void act_do(void)
{
    uint32_t c = act_col(), id, k = (uint32_t)song.g[G_SLOT] - 1u;
    if (!c--)
        return;
    if (cur_page()->graph == GR_EVENTS) {
        ev_oct();
        return;
    }
    if (cur_page()->graph == GR_TOOLS) {
        if (c > 1u)
            return;
        if (!act_ready()) {                               /* RESTORE with nothing to restore */
            ui_message("ALL FACTORY");
            return;
        }
        if (c == 1u && transport_busy())                  /* (RESTORE ALL writes flash) */
            ui_message("STOP TO SAVE");
        else
            confirm_open(c == 0u ? CF_INIT_SOUND : CF_RESTORE_ALL, song.sel);
        return;
    }
    if (cur_page()->graph == GR_PATS) {                   /* LOAD (1), SAVE (2): the slot picked */
        uint32_t ps = pat_pick();
        if (c == 2u) {
            if (PS_NUSER && ps >= PS_SLOTS) {                         /* a displaced default pattern loads, never saves */
                ui_message("PICK A USER SLOT");
                return;
            }
            confirm_open(CF_OVR_PSLOT, ps);               /* (replaces what the slot holds: the dialog, then the NAME screen) */
        } else if (pat_needs_confirm(TSEL)) {             /* the user's steps: the dialog */
            confirm_open(CF_LOAD_PAT, song.sel);
        } else {                                          /* empty, or a pattern loaded and untouched */
            pat_load_ui(TSEL, ps);
        }
        return;
    }
    if (cur_page()->graph == GR_SLOTS) {                  /* MULTI: 1 LOAD (stays picked), 2 SAVE (NAME first) */
        if (c != 1u)
            ui.act = 0;
        if (c == 1u) {
            project_load(k);                              /* (no dialog, as PROJECT's LOAD; playing: it goes on) */
        } else if (c == 2u) {
            if (transport_busy())
                ui_message("STOP TO SAVE");
            else if (mu_template_pick(k))
                ;
            else if (project_used(k))
                confirm_open(CF_OVR_PROJ, k);             /* OVERWRITE M05? */
            else
                name_open(NK_PROJ_SAVE, k);
        }
        return;
    }
    id = cur_page()->id[c & 3u];
    ui.act = 0;
    switch (id) {
    default:                                              /* G_INITSND */
        init_sound();                                     /* engine defaults + its first preset (the steps stay), KEY TRK at its new-sound default */
        ui_message("SOUND INIT");
        ui_redraw();
        break;
    }
}

/* OCT- / OCT+ where they answer (the dialogs, the menu, action pages): on release, and only a press
 * that began there; both down together (UPDATE MODE, main.c) is no tap. Bit 0 OCT-, bit 1 OCT+ */
static uint32_t oct_taps(uint32_t pressed, int here)
{
    static uint8_t down, chord;
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP];
    uint32_t now = ((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1, tap;
    if (here)
        down |= (uint8_t)(((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1);
    if (now == 3u)
        chord = 1;
    tap = down & ~now & ~oct_mod;                       /* (OCT- used as a modifier, by a PRESETS turn or a knob, is no tap) */
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    return tap;
}

/* MENU > CONTROL > CHORD ENTRY ADD (chords with one hand): a key's notes go into the cursor step beside what
 * is there (up to 4), or out of it when its note is there already (a key that adds a chord takes all of it out); MONO
 * keeps one note (another key replaces it). A TIE or REST step becomes a note step; one with no note left a REST, as
 * EDIT leaves it */
static void step_toggle(const track_t *t, step_t *st, const uint8_t *ch, uint32_t n)
{
    uint32_t i, j, k;
    if (st->time != ST_NOTE) {
        st->n = 0;
        st->time = ST_NOTE;
    }
    for (j = 0; j < st->n && st->note[j] != ch[0]; j++)
        ;
    if (j < st->n) {                                   /* there: its notes out */
        for (i = 0; i < n; i++)
            for (j = 0; j < st->n; j++)
                if (st->note[j] == ch[i]) {
                    for (k = j; k + 1u < st->n; k++)
                        st->note[k] = st->note[k + 1u];
                    st->n--;
                    break;
                }
        if (!st->n)
            st->time = ST_REST;
        return;
    }
    if (t->p[P_VOICE]) {   /* MONO / LEG / UNI: one note */
        st->note[0] = ch[0];
        st->n = 1;
        return;
    }
    for (i = 0; i < n && st->n < 4u; i++) {
        for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
            ;
        if (j == st->n)
            st->note[st->n++] = ch[i];
    }
}

/* SEQ step entry = step recording (only with the track armed and the transport stopped), acid
 * style: the keys pressed together (POLY: up to 4 notes, MONO: the last one) become the cursor step; releasing all
 * keys moves on one step (wrapping inside LEN). With CHRD on a key writes what it sounds, as live recording does:
 * POLY its chord, MONO the chord's root. MENU > CONTROL > CHORD ENTRY ADD: each key adds its notes to
 * the cursor step or takes them out (step_toggle), one after another with one hand, and letting go moves nothing: the
 * cursor moves by KNOB 1 (STEP) or PRESETS only, as it always could (EDIT still clears the step and moves on) */
static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t k, add = (ui_prefs2 & (PREF_CHORD_ADD >> 16)) != 0u;
    for (k = 0; k < 27u; k++) {
        uint8_t ch[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t note, n, i, j;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        if (!ui.entry_open) {
            ui.entry_open = 1;
            if (!add) {
                st->n = 0;
                st->time = ST_NOTE;
            }
        }
        n = chord_make(t, note, ch, &r, &mask);        /* (CHRD OFF, a kit: the note alone; MONO: the root) */
        if (add)
            step_toggle(t, st, ch, n);
        else if (t->p[P_VOICE]) {
            st->note[0] = ch[0];
            st->n = 1;
        } else {
            for (i = 0; i < n && st->n < 4u; i++) {
                for (j = 0; j < st->n && st->note[j] != ch[i]; j++)
                    ;
                if (j == st->n)
                    st->note[st->n++] = ch[i];
            }
        }
        last_note = (uint8_t)note;
    }
    if (ui.entry_open && !(fm1_in.notes & ~kb_layer)) {
        if (add)
            ui.entry_open = 0;                          /* (ADD: the cursor stays) */
        else
            cursor_set(ui.cursor + 1);
    }
}

/* The PRESETS knob by page (SPEC 1.1a: no navigation; the menu, a dialog, NAME and the layers: ui_input before this).
 *   The list / action pages PATTERNS, MULTI and TOOLS: nothing (a sound load there would drop the track's motion: never)
 *   PATCHES, HOME, PRESETS and every other page (the SEQ pages, EDIT, ENV, LFO, FX, SCL, ARP, MIXER, CLOCK, ...): the selected track's sound, one list over
 *     every engine, then the used user presets, stepped as PATCHES' KNOB 1 does (pl_step: KNOB ACCEL ON, a fast turn loads only where it
 *     settles). A sound load keeps the steps (OCT- + a PRESETS turn undoes it, below) */
static int presets_loads(const page_t *pg)
{
    uint32_t g = pg->graph;
    /* STEP and PARAMETER LOCKS load too: there is no held-step
     * NUDGE on PRESETS (NUDGE is PARAMETER LOCKS' rows) and a sound load keeps the motion that still means the same
     * (ui.c load_motion_hold, motion_sound_loaded), as on HOME. The list / action pages stay out */
    return !(g == GR_SLOTS || g == GR_PATS || g == GR_TOOLS);
}
static void presets_turn(int32_t s)
{
    if (presets_loads(cur_page()))
        pl_step(EN_PRESET, s);
}
/* OCT- held + a PRESETS turn (the load undo. ui.c undo_swap puts back the copy the last load, SEQ tool or lock edit took
 * (held again: the same again); once per gesture, the detents still in flight are dropped (pu_t, as a knob reset's kr_on). OCT- is a modifier then (no octave
 * on its release). Only where PRESETS loads and OCT- is a plain button (not PERFORM, the dialogs, the menu, the action pages, the SET layers) and not on the
 * TIDE pages, where OCT- + a knob is the STYLE reset (tide_ui.c): there a turn loads as it always did */
static int load_undo_gate(void)
{
    const page_t *pg = cur_page();
    return !ui.perf && (oct_pend & 1u) && ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) &&
           presets_loads(pg) && !TIDE_PAGE(pg);
}

/* PLAY STOP (label: it plays and stops): running, a press stops at once; stopped, a short press starts on its RELEASE (a press never starts
 * anything: held 0.6 s it is STOP ALL and nothing starts); a second press within 300 ms (the first starts on release: a blip at most) or
 * a hold of 0.6 s STOP ALL: seq.c stop_all (transport and arps stopped, every voice faded out at once, held-note state cleared, All Sound
 * Off + All Notes Off out on both parts' channels). The hold fires once while the button is down; letting go does nothing more */
#define PLAY_DBL_TICKS (300u * 1000u * FM1_TICKS_PER_US)
#define PLAY_HOLD_TICKS (600u * 1000u * FM1_TICKS_PER_US)
static void play_stop_all(void)
{
    transport_req = 4;
    ui_message("STOP ALL");
    ui.msg_t = 50;
}
/* PLAY STOP pressed (ui_input's buttons; the GUIDE's too, ui_guide.c) */
static void play_press(uint32_t now)
{
    if (ui.play_last && now - ui.play_last < PLAY_DBL_TICKS) {   /* the second press within 300 ms: STOP ALL (the first one acted at once) */
        play_stop_all();
        ui.play_last = 0;
        ui.play_t0 = 0;
        ui.play_go = 0;
        return;
    }
    ui.play_last = now | 1u;                            /* (a hold: PLAY_HOLD_TICKS, play_hold) */
    ui.play_t0 = now | 1u;
    if (song.playing || seq_counting())                 /* (a count-in: PLAY stops it); PLAY loops the parts' */
        transport_req = 2;                              /* patterns until STOP (no song mode) */
    else
        ui.play_go = 1;                                 /* stopped: nothing starts on the press (a hold is STOP ALL, a fade-out must not */
}                                                       /* start the sequencer first); a short press starts on release (play_hold) */
static void play_hold(uint32_t now)
{
    if (!((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u)) {
        ui.play_t0 = 0;
        if (ui.play_go) {                               /* a short press from stopped: it starts now, on the release (a hold is STOP ALL, */
            ui.play_go = 0;                             /* nothing starts) */
            if (!song.playing && !seq_counting() && !name_on() && !ui.confirm) {
                transport_req = 1;                      /* (not if something started it meanwhile: MIDI Start, REC) */
                if (mods_off & MODS_SEQ)
                    ui_message(MODS_FULL[1]);           /* (PLAY runs the clock, the arps and the LFO sync; no stored step plays) */
            }
        }
        return;
    }
    if (ui.play_t0 && now - (ui.play_t0 & ~1u) > PLAY_HOLD_TICKS) {
        ui.play_go = 0;
        play_stop_all();
        ui.play_t0 = 0;
        ui.play_last = 0;
    }
}

/* HOME / REC / SAVE: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
/* a dialog or NAME cancelled by HOME or a page button: nothing written. "NOT SAVED" for NAME and the save dialogs, "CANCELLED" for the others */
#define CF_SAVES ((1u << CF_OVR_PROJ) | (1u << CF_OVR_USER) | (1u << CF_OVR_PSLOT) | (1u << CF_SAVE_OVER) | (1u << CF_HOLD_PSLOT) | (1u << CF_HOLD_MULTI))
__attribute__((noinline)) static void dlg_cancel(void)
{
    ui_message(name_on() || ((CF_SAVES >> ui.confirm) & 1u) ? "NOT SAVED" : "CANCELLED");
    name_close();
    ui.confirm = 0;
    ui_redraw();
}

static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~6u;                     /* (bit 2: REC's "SEQ was down", ui_input) */
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* the quick layers: ui_layer.c (included after this file); the GUIDE (ui_guide.c, at its end) */
static int guide_input(uint32_t pressed, uint32_t rec, uint32_t now);
static void layer_masks(void);
static void layer_arm(uint32_t pressed, uint32_t now);
static uint32_t layer_held(void);
static int layer_knobs_quiet(void);
static uint32_t layer_gesture(uint32_t now, uint32_t combo);
static void layer_show(void);
static void layer_tap(uint32_t l);
static void layer_keys(uint32_t keys);
static void layer_knob(uint32_t k, int32_t s);
static void fx_map_sync(void);
static void fx_assign(int32_t s);
static void fx_default(void);
static int layer_set_open(void);
static uint32_t layer_oct(uint32_t pressed, uint32_t oct);
static int layer_glo_oct(uint32_t b);                   /* (OCT- / OCT+ with GLO held: MUTE 1 / MUTE 2) */
static int layer_glo_held(void);                        /* (GLO down: OCT- / OCT+ are the mutes, nobody's taps) */
static void layer_oct_open(uint32_t pressed);
static int layer_allowed(void);
static uint32_t ly_bit(uint32_t l);
static void layer_lock_input(uint32_t pressed);

/* a page button went down (EDIT FX ENV LFO ARP SEQ SCL GLO: not HOME, SAVE, PLAY, REC, OCT): leaves a dialog or NAME */
static int leave_pressed(uint32_t pressed)
{
    static const uint8_t LV[] = {B_EDIT, B_FX, B_ENV, B_LFO, B_ARP, B_SEQ, B_SCL, B_GLO};
    uint32_t i, m = 0;
    for (i = 0; i < sizeof LV; i++)
        m |= 1u << panel.btn[LV[i]];
    return (pressed & m) != 0u;
}

static void tl_undo_take(track_t *t);                  /* (ui_tools.c: the undo copy of a SEQ tool) */
#define STEP_UNDO_HINT "[OCT-] + PRESETS: UNDO"         /* (the STEP clear's second message and QUICK SEQ's line: hold OCT-, turn PRESETS) */
/* step c of t holds something EDIT's clear would take: notes, a tie, a step setting, or a lock (a NOTE step with no notes, as a fresh pattern's, is empty) */
static int step_full(const track_t *t, uint32_t c)
{
    const step_t *s = &t->step[c];
    uint32_t i, k = trk_index(t);
    if (s->n || s->time == ST_TIE || s->flags || s->vel || s->probability)
        return 1;
    for (i = 0; i < motion.count; i++)
        if (MOTION_TRK(&motion.event[i]) == k && (motion.event[i].param & MOTION_LOCK) && (motion.event[i].place & 63u) == c)
            return 1;
    return 0;
}

/* a page button let go (they act on release; a layer's own button: layer_gesture). 1: it acted (EDIT on STEP, USER,
 * PROJECT, PARAMETER LOCKS) instead of opening a page */
static int page_tap(uint32_t b)
{
    uint32_t f;
    if (b == B_EDIT && song.seq_mode && cur_page()->graph == GR_ROLL) {   /* STEP: EDIT clears the step (its locks with it), one undo (OCT- + PRESETS: tl_undo_take, as the SEQ tools) */
        char m[20];
        uint32_t c = ui.cursor % NSTEP;
        if (step_full(TSEL, c)) {                       /* (an empty step: nothing to clear, the last edit's undo stays) */
            tl_undo_take(TSEL);
            step_clear(&TSEL->step[c]);
            (void)motion_clear_locks(TSEL, c);
            fmt_int(m, (int32_t)c + 1);
            ui_say("STEP ", m);
            str_cpy(ui.msg + str_len(ui.msg), " CLEARED", sizeof ui.msg - str_len(ui.msg));
            ui.msg_t = 100;                             /* (long enough to read before the hint replaces it) */
            str_cpy(ui.msg2, STEP_UNDO_HINT, sizeof ui.msg2);   /* (then the gesture that brings it back) */
        } else {
            ui_message("STEP EMPTY");
        }
        cursor_set(ui.cursor + 1);
        return 1;
    }
    if (b == B_EDIT && cur_page()->graph == GR_EVENTS) {   /* PARAMETER LOCKS: EDIT deletes the row's record */
        ev_delete();
        return 1;
    }
    /* (SAVE > PATCHES / MULTIS: every page button leaves them, saving nothing.) */
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)        /* (GLO SEQ SAVE ..: HOME is ui_input's, home_tap) */
        if (FAM_BTN[f] == b && b != B_HOME) {
            open_family(f);
            return 0;
        }
    return 0;
}

/* a track on an engine the firmware lacks (a stored SAMPLE / GRAIN / SLICE sound, engines.c eng_gone_on; it plays silent): the no-file
 * icon and NO ENGINE (ui.c MSG_NO_ENGINE). Once per track and engine: at power-on, a sound, multi or project load; again after another
 * engine or a project load. One a frame; after a message already showing (LOADED) as the second message. Not on notes */
static void gone_notice(void)
{
    uint32_t k, code;
    for (k = 0; k < NSHOWN; k++) {
        code = 0;
        if (!eng_gone_on(&trk[k], &code)) {
            snd_said[k] = 0;
            continue;
        }
        if (snd_said[k] == code)
            continue;
        snd_said[k] = (uint8_t)code;
        if (ui.msg_t)
            str_cpy(ui.msg2, MSG_NO_ENGINE, sizeof ui.msg2);
        else
            ui_message(MSG_NO_ENGINE);
        return;
    }
}

/* messages of things that happened elsewhere (a load, the editor, MIDI in): after this frame's own */
static void ui_notices(void)
{
    static uint32_t midi_t, midi_last;
    gone_notice();
#if DUELL_TWOCORE
    if (tc_say) {                                       /* the second core is not playing part 2 (a fault, a pause, or it did not start): fewer voices; said once each time */
        tc_say = 0;
        if (ui.msg_t)
            str_cpy(ui.msg2, "ONE CORE ONLY: FEWER VOICES", sizeof ui.msg2);
        else
            ui_message("ONE CORE ONLY: FEWER VOICES");
    }
#endif
    ml_poll();                                          /* (MIDI LEARN: a CC came for the picked parameter) */
    if (motion_full) { motion_full = 0; ui_message("PARAMETER LOCKS FULL"); }
    if (midi_hint) {                                    /* MIDI notes into a track that is not selected */
        uint32_t h = midi_hint;
        midi_hint = 0;
        if (!ui.msg_t && (h != midi_last || fm1_ms - midi_t > 4000u)) {
            midi_last = h;
            midi_t = fm1_ms;
        }
    }
}

/* the power-on splash (ui_draw.c): any button, key or knob ends it and is used up by that (the page is not drawn under it);
 * MIDI never does. Called by ui_input while it is up */
static void splash_input(uint32_t pressed, uint32_t notes)
{
    uint32_t k, moved = 0;
    for (k = 0; k < NE; k++)
        moved |= panel_enc(k) != 0;
    if (splash_guide) {                                 /* the first start: OCT + goes to the guide, HOME skips it (the guide is then seen); nothing else ends this splash */
        if ((pressed >> panel.btn[B_HOME]) & 1u) {
            splash_guide = 0;
            ui_prefs2 |= (uint8_t)(PREF_GUIDE_SEEN >> 16);
            settings_save();
            splash_end();
        } else if ((pressed >> panel.btn[B_OCTUP]) & 1u)
            splash_end();
        return;
    }
    if (pressed || notes || moved)
        splash_end();
}

/* the first start of a unit with no valid settings (ui.c first_boot_pending): once the settings bytes are synced (mode_settings,
 * morph_settings have run), MODE is LAYER (the default of a new unit) and factory multi M01 is loaded exactly as SAVE > MULTIS' LOAD does it
 * (project_load(0): the factory record, both parts, the mode, tempo and globals the multi holds, nothing hard-coded here). The settings are
 * saved at once (settings_save, 2 s after the changes at the latest), so the next start finds valid settings and starts as any other */
static void first_boot_poll(void)
{
    if (!first_boot_pending || !ui.mode_ok || !ui.mix_ok || !ui.mset_ok)
        return;
    first_boot_pending = 0;
    duell_mode_req = DM_LAYER;
    {   /* (a new unit takes all of M01, XFADE .. too, whatever MODE RECALL says: it is the one load that is not the user's) */
        uint8_t keep = ui_prefs2;
        ui_prefs2 |= PREF_MODE_RECALL >> 16;
        project_load(TIDE_FIRST_MULTI);                 /* TIDE hook */
        ui_prefs2 = keep;
    }
    SEL_BOTH = 1;                                       /* (a new unit in LAYER starts with the part selector on BOTH; plain DUELL: MT_BOTH) */
    settings_save();
}

static uint32_t pu_t;                                  /* fm1_ms of the last PRESETS detent swallowed after a load undo, 0 = none (load_undo_gate) */
/* each pass first: the polls (FM6, MORPH, TIDE, PROGRAM CHANGE, PATCHES) and the settings that follow their bytes */
static void in_sync(void)
{
    fm6_poll();                                         /* FM6: PTCH turned -> its patch */
    morph_poll();                                       /* DUELL 4b: MIDI's MORPH actions, AMOUNT / TARGET's settings */
    TIDE_POLL();                                         /* TIDE hook */
    pc_poll();                                          /* DUELL: MIDI's PROGRAM CHANGEs (ui.c) */
    pl_poll();                                          /* PATCHES' accelerated K1 loads the sound it settled on (ui.c) */
    mode_settings();                                    /* DUELL step 5: the MODE and its settings byte */
    scale_sync();                                       /* DUELL: the global SCALE / ROOT / OFF-SCALE <-> their settings bytes (ui.c) */
    midi_ch_sync();                                     /* DUELL step 6: GLO > MIDI' parts' channels and their settings bytes */
    first_boot_poll();                                  /* a new unit starts in LAYER with M01 (TIDE: M02) */
    clock_poll();                                       /* CLK AUTO's switch said in the header */
#if DUELL_VELO
    sense_enable(keyvel_on());
    sense_at_enable(aftert_on());
    sense_vel_type_set(keyvel_type());                  /* (the curve types, from the saved setting the same way) */
    sense_at_type_set(aftert_type());                       /* (MENU > CONTROL > AFTERTOUCH: the same way, its own line) */                          /* (MENU > CONTROL > KEY VELOCITY: from the saved setting at power-on, and a record imported later; a no-op while it holds) */
#endif
#if defined(FELUCCA_HOST_SCOPE) && FELUCCA_HOST_SCOPE
    scope_mix = 0;                                      /* (the scope always draws OUT; a stored MIX bit is ignored) */
#endif
    rp_apply();                                         /* (MENU > CLICK, CLICK LEVEL, COUNT-IN: click.c, seq.c) */
    cmp_sync();                                         /* (GLO > COMP: song.cp[] <-> the settings word, fx.c cmp_cfg for the audio side) */
    ms_sync();                                          /* (GLO > WIDTH: song.ms[] <-> the settings bytes, fx.c wd_sel for the audio side) */
    room_sync();                                        /* (TAILS > ECHO TO ROOM: song.rm[] <-> its settings byte, fx_room.c er_sel for the audio side) */
    bm_sel = (uint8_t)(song.bm > 0 && song.bm <= (int16_t)BM_N ? song.bm : 0);   /* (MASTER > BASS MONO: fx.c; the editor take effect here too) */
    mods_apply();                                       /* (GLO > MODULES: the four switches to the audio side, core.h mods_off) */
    if (!ui.menu)
        usb_serial_apply();                             /* (MENU > USB SERIAL: when the menu has closed) */
}
/* the MENU is open: SAVE / REC taps do nothing, ERASE DATA's dialog over it takes OCT+ / OCT-, else menu_input */
static void in_menu(uint32_t pressed, uint32_t oct)
{
    if (ui.save_t0)
        ui.save_t0 |= 2u;
    ui.pg_down = 0;
    if (ui.confirm == CF_ERASE_ALL) {               /* MENU > SYSTEM > ERASE DATA's dialog, over the menu: OCT+ YES erases and */
        if (oct & 2u) {                             /* restarts the unit as new; OCT- NO and any page button cancel, nothing erased */
            int rc = erase_data_run();
            ui.confirm = 0;
            ui_redraw();
            ui_message(rc == 0 ? "ERASED, RESTARTING" : rc == 3 ? "STOP TO ERASE" : "ERASE FAILED");
        } else if ((oct & 1u) || leave_pressed(pressed)) {
            ui.confirm = 0;
            ui_redraw();
            ui_message("NOTHING ERASED");
        }
        enc_drop();
        return;
    }
    if (!ui.home_t0)
        menu_input(oct);
}
/* NAME: the keys type, KNOB 1 / 2 and OCT+ / OCT- edit (ui_name.c); SAVE does nothing, PLAY only stops */
static void in_name(uint32_t pressed, uint32_t notes, uint32_t oct)
{
    if (ui.save_t0)                                 /* SAVE does nothing */
        ui.save_t0 |= 2u;
    if (((pressed >> panel.btn[B_PLAY]) & 1u) && (song.playing || seq_counting()))
        transport_req = 2;                          /* PLAY stops a transport started meanwhile (MIDI Start, the
                                                     * editor) so the name can be saved; it never starts one */
    ui.pg_down = 0;
    name_input(notes, oct);
}
/* a dialog's OCT+: what it asked for (kind: ui.confirm before it closed) */
static void confirm_do(uint32_t kind)
{
    if (kind == CF_OVR_PROJ) {                  /* overwrite: the NAME screen writes it */
        name_open(NK_PROJ_SAVE, ui.confirm_trk % MU_SHOWN);
    } else if (kind == CF_HOLD_PSLOT) {         /* SAVE held on PATTERNS: straight into the slot, its name kept */
        char tag[4], pn[13];
        pat_label(ui.confirm_trk % PS_SLOTS, tag, pn);
        if (ui.confirm_trk % PS_SLOTS >= PS_USER0 && !ps_changed(ui.confirm_trk % PS_SLOTS))
            pn[0] = 0;                          /* (an empty USER slot has no name to keep) */
        pslot_save_ui(ui.confirm_trk % PS_SLOTS, pn);
    } else if (kind == CF_HOLD_MULTI) {         /* SAVE held on MULTIS: straight into the slot, its name kept */
        char pn[13];
        project_name(ui.confirm_trk % MU_SHOWN, pn);
        project_save_as(ui.confirm_trk % MU_SHOWN, pn);
    } else if (kind == CF_RESTORE_ALL) {
        patch_restore_all_do();
    } else if (kind == CF_LOAD_PAT) {
        pat_load_ui(&trk[ui.confirm_trk % NTRK], pat_pick());
    } else if (kind == CF_CLEAR_MOTION) {
        track_t *t = &trk[ui.confirm_trk % NTRK];
        load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); ui_message("PARAMETER LOCKS CLEARED");
    } else if (kind == CF_OVR_PSLOT) {
        name_open(NK_PATTERN, ui.confirm_trk % PS_SLOTS);
    } else if (kind == CF_SAVE_OVER) {
        patch_save_do(ui.confirm_trk >= 2u);
    } else if (kind == CF_INIT_SOUND) {
        init_sound(); ui_message("SOUND INIT");
    } else {
        track_t *t = &trk[ui.confirm_trk % NTRK];
        load_begin(t, UNDO_PAT);
        track_defaults_steps(t);
        load_end(t);
        panic_req |= (uint8_t)(1u << trk_index(t));   /* and the latched chord, its voices too (HOLD ALL: forgotten without a note-off they sounded on) */
        if (kind != CF_CLEAR_TRK)
            ui_message("PATTERN CLEARED");
    }
}
/* a dialog is open: OCT+ does it, OCT- cancels, nothing else reacts; SAVE held picks the slot with K1, K2 RENAME */
static void in_confirm(uint32_t oct)
{
    if (oct & 2u) {
        uint32_t kind = ui.confirm;
        ui.confirm = 0;
        ui_redraw();
        confirm_do(kind);
    } else if (oct & 1u) {
        ui.confirm = 0;
        ui_redraw();
    }
    if (ui.confirm == CF_SAVE_OVER && ui.confirm_trk < 2u) {   /* SAVE held: K1 picks the slot the sound goes to (round the ends) */
        int32_t st = panel_enc(EN_K1);
        if (st) {
            int32_t d = (ui_prefs & PREF_ACCEL) ? accel(EN_K1, st, (int32_t)OWN_SAVE) : st > 0 ? 1 : -1;
            ui.svs = OWN_SLOT[(uint32_t)((int32_t)tab_at(OWN_SLOT, OWN_SAVE - 1u, ui.svs) + d + 2 * (int32_t)OWN_SAVE) % OWN_SAVE];
            ui_redraw();
        }
        if (panel_enc(EN_K2)) {                     /* K2 RENAME - the NAME screen for the sound's name, back here after it */
            name_open(NK_SAVE_NAME, ui.confirm_trk);
            ui.confirm = 0;
            kr_on[1] = 1;                           /* the rest of that twist is not typed into the name (kr_quiet in name_input) */
            kr_t[1] = fm1_ms;
        }
    }
    ui.pg_down = 0;
    enc_drop();
}
/* the buttons pressed this pass (PLAY, the octaves; the page buttons act when let go: page_tap) */
static void in_buttons(uint32_t pressed, uint32_t now, uint32_t lay)
{
    uint32_t id, b;
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            play_press(now);
            break;
        case B_SEQ:
        case B_REC:                                     /* tap: above; held, its layer (ui_layer.c) */
        case B_SAVE:
        case B_GLO:                                     /* (QUICK GLO; a tap is layer_tap's) */
        case B_EDIT:
        case B_LFO:                                     /* (the QUICK EDIT layers; a tap is layer_tap's, as EDIT's) */
        case B_ENV:
        case B_ARP:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if (layer_glo_oct(b))                       /* (GLO held: OCT- mutes part 1, OCT+ part 2; no octave, no pending tap) */
                break;
            if (act_cols() || layer_set_open() || ui.ml.on)   /* action pages: enter / back (below); SET layers: OCT-; */
                break;                                  /* MIDI LEARN: clear / done (below) */
            if ((fm1_in.buttons & both) == both) {      /* both together: the octave to 0 now, no tap after it */
                song.octave = 0;
                oct_show_t0 = fm1_ms ? fm1_ms : 1u;
                ui_redraw();
                oct_pend = 0;
            } else {                                    /* one: the octave moves when it is let go (oct_rel), unless OCT- */
                oct_press_t0 = oct_pend ? oct_press_t0 : (fm1_ms ? fm1_ms : 1u);
                oct_pend |= (uint8_t)(b == B_OCTDN ? 1u : 2u);   /* was used as a modifier (knob_reset) */
            }
            break;
        }
        case B_FX:                                      /* FX: its page when let go; held 0.7 s, PERFORM (ui_perform.c perf_input); */
            if (ui.perf || (ui.fx_t0 & 2u))             /* in PERFORM a tap goes back (perf_input), no FX page */
                break;
            /* fall through */
        default:                                        /* page buttons (GLO): when let go */
            if (!lay)                                   /* (with a layer held: swallowed) */
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    b = ui.pg_down & ~fm1_in.buttons;
    ui.pg_down &= (uint16_t)~b;
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
}
/* an OCT tap on the action pages (OCT+ does the picked action, OCT- drops it or goes HOME), MIDI LEARN, TIDE LIST */
static void in_oct(uint32_t oct)
{
    if (act_cols() && (oct & 2u)) {                     /* action pages: OCT+ does the picked action, */
        act_do();
    } else if (act_cols() && (oct & 1u)) {              /* OCT- drops it, or (none picked) goes HOME */
        if (cur_page()->graph != GR_PATS && cur_page()->graph != GR_SLOTS && ui.act)   /* (PATTERNS, MULTIS: LOAD is always picked: OCT- goes HOME) */
            ui.act = 0;
        else
            go_main();
    } else if (ui.ml.on && oct) {                          /* MIDI LEARN: OCT- clears the picked CC, OCT+ done */
        ml_oct(oct);
    } else if (oct && TIDE_LIST_ON()) {                    /* TIDE hook (TIDE LIST: the row's value one on / back) */
        TIDE_LIST_OCT(oct);
    }
}
/* PRESETS turned s detents: the load undo with OCT- held, PERFORM's sounds, else the next / previous sound */
static void in_presets(int32_t s)
{
    oct_mod |= (uint8_t)((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u);   /* (OCT- held + PRESETS: a modifier, no octave or tap on its release) */
    if (pu_t && fm1_ms - pu_t >= KR_QUIET_MS)
        pu_t = 0;
    if (pu_t) {                                     /* after an undo: still turning, ignored until still */
        pu_t = fm1_ms ? fm1_ms : 1u;
    } else if (load_undo_gate()) {                  /* OCT- held: the load undo, once (ui.c undo_swap) */
        pl_pend_on = 0;                             /* (a fast turn's waiting place does not load after it) */
        if (!TIDE_ROLL_UNDO(s))                     /* TIDE hook: the newest edit a roll: back (left) or forward (right) */
            undo_swap();
        oct_mod |= 1u;
        pu_t = fm1_ms ? fm1_ms : 1u;
    } else if (ui.perf) {                           /* PERFORM: the sound of the part(s) ALGORITHM chose (BOTH: each part its own step) */
        perf_presets(s);
    } else {
        presets_turn(s);
    }
}
/* SELECT turned: the sub-page (PERFORM: BALANCE) */
static void in_select(int32_t s)
{
    if (ui.perf)                                    /* PERFORM: one page, nothing to select: SELECT is BALANCE (the two MIXER LEVELs, perf_balance) */
        perf_balance(s);
    else
        page_select(s);
    if (ui.msg_t && ui.msg[0] == 'H' && ui.msg[5] == '[')   /* the tap's "HOLD [..] QUICK" goes with the first SELECT step, so the page's own name shows (ui_layer.c says it) */
        ui.msg_t = 0;
}
/* KNOB k turned s detents: OCT- held resets its card, OCT+ + K1 on MORPH rolls End B, else the page's edit */
static void in_knob(uint32_t k, int32_t s)
{
    const page_t *pg = cur_page();
    int16_t *hv;
    if (kr_quiet(k))                                /* a reset's knob still turning: ignored until it has been still (no creeping) */
        return;
    oct_mod |= (uint8_t)((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u);   /* (OCT- held + a knob, TIDE SETTINGS too: OCT- is a modifier) */
    if (off_module(pg)) {                           /* its module is OFF: any knob jumps to MODULES */
        off_knob(k, s);
        return;
    }
    if ((oct_pend & 1u) && ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u)) {
        /* OCT- held + a knob: that card to its default (once; the turn is not applied). No reset for that knob / page (0): the turn is
         * swallowed all the same: the value stays, and OCT- is a modifier, so its release moves no octave. 2: inapplicable */
        knob_rec_begin(k);                          /* (record on: the reset value of a lockable parameter is recorded as its lock) */
        knob_reset(k);
        knob_rec_end();
        oct_mod |= 1u;
        kr_on[k] = 1;
        kr_t[k] = fm1_ms;
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        return;
    }
    if (!k && pg->graph == GR_MORPH && (oct_pend & 2u) && ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u)) {
        /* the MORPH page: OCT+ held + a click of K1, either way: End B a new roll (once a twist; the fader stays), OCT+ a modifier (no octave on its release) */
        morph_act(MQ_ROLL, morph_mask(song.sel), 1u, song.sel);
        oct_mod |= 2u;
        kr_on[k] = 1;
        kr_t[k] = fm1_ms;
        return;
    }
#if TIDE_HOME
    if (!k && pg->graph == GR_TIDE && (oct_pend & 2u) && ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u)) {
        tide_launch(s);                             /* AUTO TIDE (its knob 1 is MORPH by hand: HOME's four are the sound's): OCT+ held + a click of K1: the glide (once a twist) */
        oct_mod |= 2u;
        kr_on[k] = 1;
        kr_t[k] = fm1_ms;
        return;
    }
#endif
    if (k == 0u && pg->graph == GR_SLOTS) {         /* MULTIS knob 1 wraps (M27 EMPTY is one step from M01) */
        mu_slot_turn(s);
        ui.hot_col = 0u;
        ui.hot_t = 40;
        return;
    }
    if (k == 3u && pg->graph == GR_SLOTS) {         /* SAVE > MULTIS, knob 4: the next / previous genre's first multi (ui_draw.c mu_genre_jump) */
        mu_genre_jump(s);
        ui.hot_col = 3u;
        ui.hot_t = 40;
        return;
    }
    const scope_ops_t *op = scope_ops(pg->scope);
    if ((op && ((op->hot >> k) & 1u) && !(pg->graph == GR_MORPHSET && k == 3u)) || page_desc(pg, k, &hv) ||
        (k == 3u && duck_midi_page(pg)) ||
        (pg->graph == GR_TEMPO && k == TEMPO_TAP_SLOT) ||
        ((pg->graph == GR_MOD || pg->graph == GR_PATS) && k == 0u)
        || fop_page(pg->graph)) {   /* (not an empty
                                                                                                      * column) */
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
    }
    knob_rec_begin(k);                              /* (record on: a lockable parameter's turn records a lock, motion.c) */
    edit_param(k, s);                               /* (song.sel's part only: the edit pages are single-part, part_select) */
    knob_rec_end();
}
/* one pass of the panel: the polls, then the layers' combos, dialogs and NAME, the buttons, the encoders and knobs (in_*) */
static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), k;
    uint32_t home, rec, save, rseq;
    uint32_t oct;
    uint32_t lay, combo = 0, lytap, lkeys, kq = 0;
    int32_t s, ks[4] = {0, 0, 0, 0};
#if DUELL_BENCH
    if (bench_input(pressed, notes))                    /* (bench builds: the BENCH screen takes the frame, its keys and knobs; src/bench.c) */
        return;
#endif
    in_sync();
    if (scr_input(pressed, notes))                      /* MENU > SCREEN OFF: dark, or the wake gesture: swallowed */
        return;                                         /* (before the buttons' timers: no tap or hold after it) */
    if (splash_on) {                                    /* the power-on splash: its key ends it, nothing else sees it */
        splash_input(pressed, notes);
        return;
    }
    play_hold(now);
    home = btn_hold(&ui.home_t0, B_HOME, now, 1);
    rseq = ui.rec_t0 & 4u;                              /* (SEQ was down while REC was: SEQ + REC arms, however they are let go) */
    rec = btn_hold(&ui.rec_t0, B_REC, now, 0);          /* (a tap; held, the REC layer: ui_layer.c) */
    if (ui.rec_t0 && ui.layer == LAYER_SEQ)
        ui.rec_t0 |= 4u;
    if (ui.guide && guide_input(pressed, rec, now))     /* the GUIDE takes the frame (ui_guide.c); a page button or SAVE */
        return;                                         /* closed it and goes on below to its job, as from the MENU */
    if (ui.menu && (leave_pressed(pressed) || ((pressed >> panel.btn[B_SAVE]) & 1u))) {   /* a page button (or SAVE) while the MENU is */
        if (ui.confirm == CF_ERASE_ALL)                 /* open (any tab, ABOUT, TEST, ERASE DATA's dialog): the menu closes (a changed setting is */
            ui_message("NOTHING ERASED");               /* saved as HOME does; a dialog is cancelled, nothing erased) and the button goes on to its */
        menu_close();                                   /* page like on any page (the same way as a dialog's, below). CALIBRATION is its own loop */
    }
    save = btn_hold(&ui.save_t0, B_SAVE, now, !ui.menu && !ui.confirm);   /* held: SAVE OVER (patch_save_ask) */
    if (!ui.menu && (ui.confirm || name_on()) && leave_pressed(pressed)) {   /* a page button in a dialog / NAME: cancelled (nothing */
        dlg_cancel();                                   /* written, before the layers look at it, so the button goes on to its
                                                         * page like on any page) */
    }
    layer_lock_input(pressed);                          /* (a button closes a locked layer) */
    layer_arm(pressed, now);
    if (((pressed >> panel.btn[B_REC]) & 1u) && ui.ly == LAYER_REC)
        ui.rec_t0 |= 2u;                                /* (REC is its layer's button now: its tap is layer_tap's) */
    layer_oct_open(pressed);                            /* (OCT± with a SET layer's button down: it opens now) */
    oct = oct_taps(pressed, (ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on || TIDE_LIST_ON()) && !layer_glo_held());   /* TIDE hook */   /* (with GLO held OCT- / OCT+ are the mutes: no tap for anyone) */
    oct = layer_oct(pressed, oct);                      /* (a SET layer's OCT-: put back) */
    oct_rel(ui.menu || ui.confirm || act_cols() || name_on() || layer_set_open() || ui.ml.on || TIDE_LIST_ON());   /* TIDE hook */   /* (OCT± on a normal page: on release) */
    layer_masks();                                      /* seq.c: keys pressed with a layer's button are its own */
    lay = layer_held();
    {   /* a key pressed with the button: a combo (its edge, or the ISR already took it); then not the grid's or a step's */
        static uint32_t kb_seen;
        lkeys = kb_layer & ~kb_seen;
        combo = lay && (lkeys || (notes && ly_keys(ui.ly)));   /* (a QUICK EDIT layer's keys are notes: no combo, its tap stays a tap) */
        kb_seen = kb_layer;
    }
    if (lay && ly_keys(ui.ly))
        lkeys |= notes & ~fm1_in.notes;                 /* (tapped and let go already) */
    notes &= ~kb_layer;
    perf_input(pressed, now, lay);                      /* PERFORM: FX held / tapped, its keys (ui_perform.c) */
    notes &= ~(kb_perf | (perf_keys ? PF_WHITE : 0u));   /* (its keys are no grid's or step's) */
    if (lay) {                                          /* a layer's button held: keys, knobs and buttons are combos */
        combo |= (pressed & ~ly_bit(ui.ly) &            /* (REC + PLAY: PLAY plays and REC let go soon is still */
                  ~(ui.ly == LAYER_REC ? 1u << panel.btn[B_PLAY] : 0u)) != 0u;   /* a tap, it arms) */
        notes = 0;                                      /* (the keys are the layer's, not the grid's or a step's) */
        if (pressed & (1u << panel.btn[B_SAVE]))       /* no SAVE OVER, no page */
            ui.save_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_HOME]))       /* no menu, no HOME */
            ui.home_t0 |= 2u;
        for (k = 0; k < 4u; k++)                        /* KNOB 1..4: the layer's (ui_layer.c layer_knob) */
            if ((ks[k] = panel_enc(EN_K1 + k)) != 0)
                combo = 1;
        panel_enc(EN_PRESET);                           /* (a stray turn would load another sound: dropped) */
        panel_enc(EN_ALGO);                             /* (another track: OCT- puts back the layer's track only) */
        panel_enc(EN_SELECT);                           /* (SELECT turns the page, never in a layer: nothing) */
    } else if ((kq = (uint32_t)layer_knobs_quiet()) != 0) {   /* a layer letting go: KNOB 1..4 are nobody's */
        for (k = 0; k < 4u; k++)
            if (panel_enc(EN_K1 + k) != 0)
                combo = 1;                              /* (with the button let go this frame: no tap) */
    }
    lytap = layer_gesture(now, combo);
    layer_show();
    layer_keys(lkeys);
    for (k = 0; k < 4u; k++)
        if (ks[k]) {
            knob_rec_begin(k);                          /* (record on: a lockable parameter's turn records a lock) */
            layer_knob(k, ks[k]);
            knob_rec_end();
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    song.grid = (uint8_t)keys_mode();                 /* (the menu, a dialog: the keys play again; NAME: silent) */
    if (home == BT_TAP && ui.menu) {                    /* HOME (pressed, or held) closes the menu, from ABOUT too; */
        menu_close();                                   /* the release of the hold that opened it is no tap */
        home = BT_NONE;                                 /* (menu_close went HOME already) */
    } else if (home == BT_HOLD) {                       /* HOME held: open the menu, or leave it */
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 1;                                /* (at the tab and row it was left at) */
            ui.confirm = 0;                             /* (a clear dialog is cancelled, NAME too) */
            name_close();
            ui_redraw();
            song.seq_mode = 0;
        }
    }
    if (rec == BT_TAP && !ui.menu && !ui.confirm && !name_on())   /* REC pressed in another layer (REC alone: */
        rec_tap(rseq);                                  /* its layer's tap); nothing in the menu, a dialog or NAME */
    if (ui.menu) {                                      /* SAVE / REC taps do nothing here (HOME: above) */
        in_menu(pressed, oct);
        return;
    }
    if ((ui.confirm || name_on()) && home == BT_TAP) {  /* HOME in a dialog / NAME: cancelled, nothing written, then HOME's page */
        dlg_cancel();
        home_tap();
        home = BT_NONE;
    }
    if (name_on() && !ui.confirm) {                     /* NAME: the keys type, KNOB 1 / 2, OCT+ / OCT- (ui_name.c); */
        in_name(pressed, notes, oct);
        return;
    }
    if (save == BT_HOLD && !ui.confirm)                 /* SAVE held: the patch saved over itself, after its dialog */
        patch_save_ask();
    else if (save == BT_TAP && !ui.confirm)             /* SAVE acts on release (a hold is SAVE OVER): the SAVE pages, */
        open_family(FAM_SAVE);                          /* from every page (it saves nothing by itself) */
    if (ui.confirm) {                                   /* OCT- cancels, OCT+ does it; nothing else reacts */
        in_confirm(oct);
        return;
    }
    if (lytap)                                          /* a layer's button acts on release (held: the layer; SEQ's */
        layer_tap(lytap);                               /* on every page, its tap the SEQ pages) */
    if (home == BT_TAP)                                 /* HOME acts on release: a hold opens the menu */
        home_tap();
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
    in_buttons(pressed, now, lay);
    if (oct)
        in_oct(oct);
    song.grid = (uint8_t)keys_mode();                 /* (seq.c: NAME's keys are silent) */
    if (song.seq_mode && cur_page()->graph == GR_ROLL) {   /* STEP */
        if (live_rec_sel() || !((song.rec >> song.sel) & 1u))   /* armed and playing: the keys record live, not
                                                         * into the cursor step too; not armed: they
                                                         * only play, being on STEP writes nothing */
            ui.entry_open = 0;
        else
            seq_entry(notes);                           /* armed and stopped: step recording at the cursor */
    }

    /* the knobs a layer took above are not read again here. The TIMER5 scan (10 kHz) counts detents while this
     * pass runs, so one landing after the layer's read went to the page as well: KNOB 1..4 edited the layer's control
     * and the page under it (HOME's sound, motion recorded), PRESETS could load a sound. They stay for the next pass */
    kq |= lay;
    if (!lay && (s = panel_enc(EN_PRESET)) != 0) {
        in_presets(s);
    }
    if (!lay && (s = panel_enc(EN_ALGO)) != 0)        /* ALGORITHM: the part on every page; MORPH, PERFORM: PART 1 / BOTH / PART 2 */
        algo_input(s);
    if ((s = panel_enc(EN_SELECT)) != 0 && !lay) {      /* SELECT: the previous / next sub-page of the screen (SPEC 1.2); never the tempo */
        in_select(s);
    }
    for (k = 0; k < 4u && !kq; k++)
        if ((s = panel_enc(EN_K1 + k)) != 0)
            in_knob(k, s);
    ui_notices();
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot). A piano key cancels at
 * any time: the keys are not part of what is taught, so one works whatever the buttons' table says */
#define SETUP_IDLE_MS 30000u
#define SETUP_GIVE_UP(t0) (fm1_ms - (t0) > SETUP_IDLE_MS || fm1_in.notes != 0u)
static void setup_title(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    {   /* the title with its icon (the menu row's), centred together; M from y 8 */
        const char *t = "BUTTON MAP";                  /* (the MENU row's name) */
        int32_t x = (240 - (16 + 6 + text_w(&AF_M, t))) / 2;
        cv_begin(240, 24, T_BG);
        GFX_HOOK_ALIGN(0, 0, 240, 0, AL_H | AL_N(2), "calibration title centred");
        GFX_HOOK_ALIGN(0, HEAD_MY + AF_M_CAP_Y, 0, HEAD_MY + AF_M_CAP_Y + AF_M_CAP_H, AL_V | AL_PASS,
                       "header icon on its title's line");
        (void)x;                                        /* (no icon in a title) */
        cv_text(x + 22, HEAD_MY, &AF_M, t, T_TEXT);
        cv_blit(0, 5);
    }
    draw_text_box(0, 32, 240, &AF_S, "TEACH EACH BUTTON AND KNOB", T_MID, 1);
    draw_text_box(0, 206, 240, &AF_S, "ANY KEY: CANCEL", T_DIM, 1);
}
static void setup_show(const char *what, const char *name)     /* "PRESS" / "TURN RIGHT", the control */
{
    draw_text_box(0, 80, 240, &AF_S, what, T_MID, 1);
    draw_text_box(0, 100, 240, &AF_L, name, T_THEME, 1);
}
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    setup_title();
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (SETUP_GIVE_UP(t0))
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        setup_show("PRESS", B_NAME[i]);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (SETUP_GIVE_UP(t0))
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        setup_show("TURN RIGHT", E_NAME[i]);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (SETUP_GIVE_UP(t0))
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui_redraw();
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui_redraw();
    ui_message("SETUP CANCELLED");
}
