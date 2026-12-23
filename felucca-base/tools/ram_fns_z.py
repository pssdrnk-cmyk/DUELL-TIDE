# SPDX-License-Identifier: GPL-3.0-only
"""DUELL_RAMPLACE (two-core stage 1a, developer builds only): the code of range Z, the spare end of the memory pool.

Z starts after .pool (app_ram.ld: .ramz follows .pool in the POOL region; 0x01C6CE6C in cloud/base 85dee78) and must end below the
stack guard at 0x01C74000 (28.4 KB in that build). From there a direct call reaches the whole flash image and the flash reaches it,
and X (tools/ram_fns_x.py) and the hot block reach it too: so Z takes what the X engines call, and the rest of part 2's voice path
that is not yet hot (tools/hot_fns.py groups 1..3 stay where they are; the hot block keeps its headroom).

The list: the part_voice stage's call graph (fx.c, with the engines' render / block / done / amp entries) minus the hot set and range X,
plus the morph window around a part (morph_begin, its blend) and the matrix's mod_end. Measured on cloud/base 85dee78 (-Os, device bytes):
  FM6 (what is not hot)      fm6_sync 678, fm6_block 250, morph_fm6 240, fm6_done 230, fm6_env_advance 170, morph_fm_v 130,
                             atg_fm6 110, fm6_penv_advance 84, fm_byte 56, morph_stale 46                              1,994 B
  WAVE (what is not hot)     wv_speed 306, wave_block 190, wv_dmix 50                                                     546
  WHEEL                      wheel_render 872, wheel_block 694, drw_tilt 144, drw_level 68                             1,778
  voice loop and LFOs        part_voice 2,442, lfo_tick 274, uf_edge 160, esync_one 146, atg_voice 130, lfo_wave_of 110,
                             esync_coefs 106, atgt_bits 98, lfo_sync_inc 58, esync_coef 24, esync2_coef 24, spread_sum 24  3,596
  mod matrix                 mod_begin 1,102, mod_tsrc 196, mod_depth 114, mod_part_put 104, mod_gain 84, mod_end 42      1,642
  morph                      morph_apply 948, morph_begin 774, morph_dip 40                                               1,762
  helpers                    __udivdi3 262, memcpy 172, div_divlu 144, memset 126, div_samples 72, beat_samples 68,
                             part_rand 60, div_nlz32 58; PHYS's phys_slot_of 80, phys_reset 62                          1,104
                                                                                                                    about 12.4 KB
memset and memcpy are called from everywhere (the UI too): main.c fm1_cstart copies X and Z right after the boot guard, before anything
that could call them (tools/elfcheck.py check_ramplace follows every call before the copy).
"""
import os

GROUPS = {
    "FM6": ["fm6_sync", "fm6_block", "morph_fm6", "fm6_done", "fm6_env_advance", "morph_fm_v", "atg_fm6",
            "fm6_penv_advance", "fm_byte", "morph_stale"],
    "WAVE": ["wv_speed", "wave_block", "wv_dmix", "wv_wmap", "wv_wset", "wv_wpost", "wv_wend", "wv_spread"],   # (b21: WARP MODE (the phase maps, the mode's figures, MIRROR / FOLD, the SYNC step) and POSITION SPREAD)
    "WHEEL": ["wheel_render", "wheel_block", "drw_tilt", "drw_level"],
    "VOICE LOOP": ["part_voice", "lfo_tick", "uf_edge", "esync_one", "atg_voice", "lfo_wave_of", "esync_coefs", "atgt_bits",
                   "lfo_sync_inc", "esync_coef", "esync2_coef", "spread_sum", "acid_lad", "acid_coef", "osc_acsq_n", "acid_edge", "an_inc2",
                   "lchaos_step"],   # (b21: the chaos LFO's Lorenz step, voice.c, reached from lfo_tick)
    "MOD": ["mod_begin", "mod_tsrc", "mod_depth", "mod_part_put", "mod_gain", "mod_end"],
    "MORPH": ["morph_apply", "morph_begin", "morph_dip"],
    "HELPERS": ["__udivdi3", "memcpy", "div_divlu", "memset", "div_samples", "beat_samples", "part_rand", "div_nlz32", "isqrt32", "isqrt64",
                "phys_slot_of", "phys_reset"],
}
# TIDE split the blend body from morph_apply; keep the audio body in RAM with its wrapper.
GROUPS["MORPH"].append("morph_apply_at")
# K3 (TIDE 1.0.0-b4): the ease ladder's per-half step (audio.c ease_step, a few compares); its level change ease_set stays in the flash (tools/ram_allow.py)
GROUPS["EASE"] = ["ease_step"]
# TIDE 1.0.0-b5 (CPU audit K5): the silent delay and master checks, every block (fx.c sil_dly, sil_mst)
GROUPS["SILENT BUS"] = ["sil_dly", "sil_mst"]
# B15 (fx lane, work/b15/cpu/fx/REPORT.md): the send buses' and the master's every-block code of STEREO / LAYER (bus A) out of the flash's cache: the chorus and
# delay loop, the reverb's entry, low cut, ROOM (from the hot block, which it no longer fits) and HALL, the master and its knee (about 5 KB). Bus B (SPLIT) stays in the flash
GROUPS["B15 FX"] = ["fx_buses_m", "dly_wr", "dly_col", "cho_zrun", "rev_side_mix", "dly_side_mix",
                    "rev_tail", "rev_run", "rev_locut", "rev_room", "rev_hall", "rev_front", "mix_master", "master_knee"]
# .. and PERFORM's master stage with its K3 FILTER (its per-sample filter, about 2.3 KB): TIDE's ARC drives that filter (PF_FILT, perform.c tarc_flt) through most of a TRAVEL or EVOLVE
# trip, +50 us a block on the unit while it runs (work/b15/cpu/root/ROOT_CAUSE.md); b10's "no factory multi uses it" (tools/ram_allow.py) predates ARC
GROUPS["B15 FX"] += ["perf_master", "perf_filter", "pf_chan", "pf_stage_coefs"]   # (range Z keeps its 8 KB pool headroom: mix_sends, perf_block and pf_fade, branches once a block, stay in the flash)
# GROUND (b22, eng_ground.c, ground_run.c): its render, and the transport / bar watch at the end of events_block (a compare a part while no part is on GROUND); its once-a-block step
# is in range X (tools/ram_fns_x.py)
GROUPS["GROUND"] = ["ground_render", "ground_tick", "ground_of"]
# b22: NOISE's make-up by mode (eng_noise.c, once a block, called by noise_render in range X, which is full)
GROUPS["NOISE"] = ["noise_mk"]
NAMES = [f for fs in GROUPS.values() for f in fs]
# DUELL_TWOCORE=1 (two-core stage 1, the merge of cloud/job5 with this line): what core 1 runs beyond the list above. The real call graph of the job (tc_job_run,
# fm1_c1_main: the relocations of the compiled object, tools/ram_reach.py, docs/TWOCORE_REACH_REAL.md) reaches 153 functions; 109 are placed already (hot 22, X 39, Z 48), 44 are not:
# 16 of them only hang on the engine table's pointers (note_on, desc: core 0's events and the UI call them, the job never does) and stay in the flash; .c1_text goes to
# range X (tools/ram_fns_x.py C1_NAMES); the other 28 are here: part_fx / part_mix / part_rest and what they call (EQ, inserts, ducking, sends, the mutes), and
# core 1's two helpers. Only with the flag: the RAM1 build (RAMPLACE alone) keeps its 87 functions byte for byte. Device bytes of that build: 7,270 B (join0233, with T0229's track_dist_ramp, and mix_ramp in range X; the list was re-made with tools/ram_reach.py on the joined line; join0233-shrink: range Z 20,912 B in the bench two-core build).
TWOCORE_GROUPS = {
    "PART CHAIN": ["part_fx", "part_mix", "part_rest", "pfx_mix", "pfx_mute", "pfx_snap", "pfx_restart", "acc_prep", "part_lvl", "pan_follow", "dist_follow",
                   "space_tap", "duck_part", "perf_mute", "perf_mute_sd", "perf_mute_rest",
                   "track_dist_ramp", "mx_slew"],   # (join0233: T0229's matrix round: SAT's blend ramp, which part 2's job calls (mix_ramp is in range X, tools/ram_fns_x.py); mx_slew, eq_taylor and eq_q28 are out-of-line helpers made in join0233-shrink so that mod_begin, mod_depth and eq_design stay small; mod_param is inlined into mod_begin and is no longer a function)
    "EQ AND INSERTS": ["track_eq", "eq_design", "eq_taylor", "eq_q28", "eq_hz_q8", "eq_rest", "ins_lofi", "ins_drive", "ins_rest", "__divdi3"],
    "CORE 1": ["tc_ctx_hash", "tc_c1_init", "retired_render"],
    # cloud wave 1, job B: what core 1 now reaches in flash that did not exist before (tools/ram_reach.py on the merged base: 1,430 device bytes): the voice chain's sequence
    # (chain_block and what it calls: they run only once a feature job makes chain_on true, but part_voice calls them), the matrix's CYCLE routes (mod_cycle_voice) and mod_begin's
    # descriptor lookup for a per-block destination (mod_pd, track_desc, xdesc: this one is on an existing path: any matrix route to a per-block destination on part 2)
    "VOICE CHAIN (job B)": ["chain_block", "chain_f1", "chain_stages", "chain_raw", "mod_cycle_voice", "mod_pd", "track_desc", "xdesc"],
    # cloud wave 2, jobs E and F (tools/ram_reach.py on the merged cloud/base3-wave3, 7,668 device bytes): TWIN's filter 2 (chain_f2 and the filter types, DRIVE, the plan, the cutoff sum, mod_f2_voice),
    # the SUB layer (chain_sub, sub_pass, chain_sub_on, fm6_sub_follow), the CYCLE envelope (cycle_tick, cycle_value) and WAVE STEPS (wave_steps), chain_voice (no longer folded into chain_block)
    "TWIN, SUB, CYCLE, STEPS (jobs E, F)": ["chain_f2", "chain_f2_pre", "chain_f2_on", "f2_lad", "f2_plan", "f2_cut", "mod_f2_voice",
                   "chain_sub", "chain_sub_on", "fm6_sub_follow", "cycle_tick", "cycle_value", "wave_steps", "chain_voice"],
}
TWOCORE = os.environ.get("DUELL_TWOCORE") == "1"
if TWOCORE:
    NAMES = NAMES + [f for fs in TWOCORE_GROUPS.values() for f in fs]
    NAMES = [f for f in NAMES if f not in ("mod_tsrc", "mod_part_put")]   # hunt3: these two are in range X in TWOCORE builds (ram_fns_x.py X_FROM_Z)
    if os.environ.get("DUELL_TIDE") != "0" and os.environ.get("DUELL_K4") != "0":
        NAMES = NAMES + ["tcb_c1_rev", "mpj_c1"]   # TIDE K4 (twocore_run.c): core 1's reverb job, a tail call from core 1's loop in range X to rev_tail in the flash, which X cannot reach by a direct call; Z can. B15 MPJ: mpj_c1, core 1's tail call to mix_master in the flash, the same way
# TIDE 1.0.0-b5 (RAM room for the one-part change): cold code back to the flash, about 1 KB of range Z. The EQ's coefficient design (fx.c eq_design and
# its helpers eq_q28, eq_taylor, eq_hz_q8, and __divdi3, which only they call from RAM) runs when a band's integer key changes (a knob step, a morph
# step, a band turned on or off), not every block: track_eq, the per-block filter, stays in range Z (tools/ram_allow.py has the reason). morph_apply
# is called only from the UI (ui_input, morph_effective_x).
TIDE_FLASH = ("eq_design", "eq_q28", "eq_taylor", "eq_hz_q8", "__divdi3", "morph_apply")
NAMES = [f for f in NAMES if f not in TIDE_FLASH]
HI = 0x01C74000                                 # the stack guard (app_ram.ld _guard0): Z ends below it
