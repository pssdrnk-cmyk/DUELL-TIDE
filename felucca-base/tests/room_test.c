/* SPDX-License-Identifier: GPL-3.0-only */
/* The room behind the parts (fx_room.c). On mode_test.c's rig (the DSP, MIDI in).
 *   build/host/room_test   (host_tests.sh "room")
 * ECHO TO ROOM
 *   OFF      0: the kept echoes are read by nothing (the mix with garbage in them is the mix without)
 *   LATE     a click into the delay send alone: the reverb gets the repeat, one block after the block it sounds in
 *   BOUND    the delay's FDBK and MIX and ECHO TO ROOM at their highest, every reverb TYPE x every delay MODE, STEREO and DUEL: no more than the limit after the notes, and
 *            silence at the end (a run under UBSan: tests of the group ubsanrender's kind, docs in the lane's report)
 *   DUEL     part 1's echoes never reach part 2's side, nor the other way
 *   STEP     the knob from 0 to 127 and back at once under loud echoes: no jump in the reverb's input
 * KICK DUCK
 *   OFF      no kick at any depth, and a kick at depth 0: bit for bit the mix without it, in all three modes
 *   WAY      down in 4 blocks to the depth, back in 200 ms, in lines; a second kick on the way and the depth turned while it is down make no jump
 *   WHAT     held down at 100 %: exactly the dry parts and the chorus are left, 6 reverbs x every delay mode, plain and modulated, STEREO / LAYER / DUEL
 *   DUEL     part 1's kick leaves part 2's side bit for bit alone, and the other way
 *   ONCE     the ring of before the kick goes down the same whether the part has its own MIDI ducker or not
 *   GROUND   the same kick with GROUND on part 2: the tails go down and GROUND dips to it, neither changes what the other does, also when the part's own ducker takes the note
 * DISTANCE
 *   DRY      a part at every value against itself at 0: its dry sound is a cosine down (0, -3, -24 dB), its three sends bit for bit the same, and back at 0 it is the same sound
 *   WAY      0 to 127 and back at once under a steady sound: in lines, 62 ms, no jump; a part that was silent starts at its value
 *   DUEL     part 1's DISTANCE leaves part 2's side alone, and the other way
 *   MORPH    End B's DISTANCE half way up the fader is half of it */
#define MODE_TEST_NO_MAIN 1
#include "mode_test.c"
#undef expect

static int rbad;
static int rx(const char *what, int ok)
{
    printf("room: %-150s %s\n", what, ok ? "ok" : "FAIL");
    rbad += !ok;
    return ok;
}
static uint64_t hashr(void)
{
    uint64_t h = 0xCBF29CE484222325ull;
    uint32_t i;
    for (i = 0; i < rec_n; i++)
        h = (h ^ (uint32_t)rec_l[i]) * 0x100000001B3ull, h = (h ^ (uint32_t)rec_r[i]) * 0x100000001B3ull;
    return h;
}
static void er_put(uint32_t v) { er_sel = (uint8_t)v; er_g = Q15_FROM_127((int32_t)v); }
/* a stab part: a short chord, the sends as given */
static void stab(uint32_t p, int32_t dly, int32_t rev)
{
    host_preset(&trk[p], eng_of("ANALOG"), 0);
    trk[p].p[P_TRIM] = 100;
    trk[p].p[P_SUS] = 0;
    trk[p].p[P_DEC] = 30;
    trk[p].p[P_REL] = 20;
    trk[p].p[P_AMODE] = 0;
    trk[p].p[P_CHOR] = 0;
    trk[p].p[P_DLY] = (int16_t)dly;
    trk[p].p[P_REV] = (int16_t)rev;
}
static void buses(int32_t type, int32_t mode, int32_t fb)
{
    song.g[G_RTYPE] = (int16_t)type;
    song.g[G_RSIZE] = 90;
    song.g[G_RDAMP] = 60;
    song.g[G_DFDBK] = (int16_t)fb;
    song.g[G_DMIX] = 127;
    song.g[G_DTIME] = 1;
    song.g[G_DMODE] = (int16_t)mode;
    song.g[G_DMDEP] = mode >= DMD_RAND ? 60 : 0;
}
static void hit(uint32_t p, uint32_t on)
{
    static const uint8_t N[3] = {48, 55, 58};
    uint32_t i;
    for (i = 0; i < 3u; i++)
        if (on)
            trk_note_on(&trk[p], N[i] + 5u * p, 110);
        else
            trk_note_off(&trk[p], N[i] + 5u * p);
}
static uint64_t scene_er(uint32_t mode, uint32_t er, uint32_t junk)
{
    uint32_t k, i;
    dsp_clean(mode);
    buses(5, DMD_DIGITAL, 80);
    stab(0, 100, 40);
    stab(1, 60, 60);
    er_put(er);
    rec_n = 0;
    for (k = 0; k < 4u; k++) {
        hit(k & 1u, 1);
        for (i = 0; i < FS / 4u / CTL; i++) {
            if (junk)
                memset(dly_ret, 0x15, sizeof dly_ret), memset(dly_ret_b, 0x2A, sizeof dly_ret_b);
            mblk(1);
        }
        hit(k & 1u, 0);
    }
    return hashr();
}
static void t_off(void)
{
    uint32_t m, ok = 1, ch = 1;
    for (m = 0; m < DM_N; m++) {
        uint64_t a = scene_er(m, 0, 0), b = scene_er(m, 0, 1), c = scene_er(m, 60, 0);
        ok &= a == b;
        ch &= a != c;
    }
    rx("ECHO TO ROOM 0, all three modes: the kept echoes (filled with junk before every block) change nothing", ok);
    rx("  .. and 60 does change the mix (the test hears it)", ch);
}
/* the buses alone: a click into the delay send */
static void t_late(void)
{
    static int32_t c[CTL], d[CTL], r[CTL], w[CTL];
    uint32_t b, i, first_d = 0, first_r = 0;
    dsp_clean(DM_STEREO);
    buses(0, DMD_DIGITAL, 40);
    er_put(127);
    for (b = 0; b < 4000u && !(first_d && first_r); b++) {
        for (i = 0; i < CTL; i++) {
            c[i] = d[i] = r[i] = 0;
            send_r[i] = 0;
        }
        if (b == 3u)
            for (i = 0; i < CTL; i++)
                d[i] = 12000;
        room_feed(CTL);
        for (i = 0; i < CTL; i++)
            if (send_r[i] && !first_r)
                first_r = b;
        fx_buses(c, d, r, w, CTL);
        for (i = 0; i < CTL; i++)
            if (dly_ret[i] && !first_d)
                first_d = b;
    }
    printf("room:   the repeat sounds in block %u, the reverb gets it in block %u\n", first_d, first_r);
    rx("the reverb gets the repeat one block after the block it sounds in", first_d && first_r == first_d + 1u);
}
static void t_bound(void)
{
    uint32_t mode, ty, dm, i, bad_pk = 0, bad_sil = 0, n = 0;
    int32_t worst = 0;
    for (mode = 0; mode < 2u; mode++)
        for (ty = 0; ty < 6u; ty++)
            for (dm = 0; dm < 4u; dm++) {
                int32_t pk_early, pk_late, end;
                dsp_clean(mode ? DM_SPLIT : DM_STEREO);
                buses((int32_t)ty, (int32_t)dm, 127);
                stab(0, 127, 127);
                stab(1, 127, 127);
                er_put(127);
                rec_n = 0;
                hit(0, 1), hit(1, 1);
                mblk(FS / 5u / CTL);
                hit(0, 0), hit(1, 0);
                mblk(FS * 9u / 5u / CTL);
                pk_early = peak_of(rec_l, rec_n) > peak_of(rec_r, rec_n) ? peak_of(rec_l, rec_n) : peak_of(rec_r, rec_n);
                i = rec_n;
                mblk(2u * FS / CTL);
                pk_late = peak_of(rec_l + i, rec_n - i);
                pk_late = peak_of(rec_r + i, rec_n - i) > pk_late ? peak_of(rec_r + i, rec_n - i) : pk_late;
                song.g[G_DFDBK] = 60;                    /* (at FDBK 127 the echoes themselves go on for minutes: let them run out) */
                for (i = 0; i < 20u * FS / CTL; i++)
                    mix_block(ob, CTL);
                for (end = 0, i = 0; i < FS / 2u / CTL; i++) {
                    int32_t p;
                    mix_block(ob, CTL);
                    p = peak_of(ob, 2u * CTL);
                    end = p > end ? p : end;
                }
                n++;
                worst = pk_early > worst ? pk_early : worst;
                if (pk_early > 32767 || pk_late > pk_early)
                    bad_pk++, printf("room:   %s TYPE %u MODE %u: peak %d then %d\n", mode ? "DUEL" : "STEREO", ty, dm, pk_early, pk_late);
                if (end)
                    bad_sil++, printf("room:   %s TYPE %u MODE %u: %d left at the end\n", mode ? "DUEL" : "STEREO", ty, dm, end);
            }
    printf("room:   %u cases, the loudest sample %.1f dBFS\n", n, dbfs(worst));
    rx("FDBK, MIX and ECHO TO ROOM at the highest, 6 reverbs x 4 delay modes x STEREO / DUEL: never past full scale, never louder later", bad_pk == 0);
    rx("  .. and exact silence at the end", bad_sil == 0);
}
static void t_duel(void)
{
    static int32_t keep[MAXB * CTL];
    uint32_t p, i, ok = 1, n0;
    for (p = 0; p < 2u; p++) {
        uint32_t loud;
        for (loud = 0; loud < 2u; loud++) {
            int32_t *own = p ? rec_r : rec_l;
            dsp_clean(DM_SPLIT);
            buses(5, DMD_DIGITAL, 90);
            stab(p, 100, 40);
            stab(1u - p, 127, 127);
            er_put(127);
            rec_n = 0;
            hit(p, 1);
            if (loud)
                hit(1u - p, 1);
            mblk(3u * FS / CTL);
            n0 = rec_n;
            for (i = 0; i < n0; i++)
                if (!loud)
                    keep[i] = own[i];
                else
                    ok &= keep[i] == own[i];
        }
    }
    rx("DUEL: each part's side is bit for bit the same whether the other part's echoes run or not (ECHO TO ROOM 127)", ok);
}
static void t_step(void)
{
    uint32_t b, i;
    int32_t last = 0, mx = 0, prev = 0, ref = 0;
    dsp_clean(DM_STEREO);
    er_put(0);
    for (b = 0; b < 200u; b++) {
        for (i = 0; i < CTL; i++) {
            dly_ret[i] = 20000;
            send_r[i] = 0;
        }
        er_sel = b < 100u ? 127u : 0u;
        room_feed(CTL);
        for (i = 0; i < CTL; i++) {
            int32_t s = send_r[i] - prev;
            prev = send_r[i];
            mx = abs(s) > mx ? abs(s) : mx;
        }
        if (b == 99u)
            last = send_r[CTL - 1u];
        ref = send_r[CTL - 1u];
    }
    printf("room:   the largest step a sample %d of %d (%.4f)\n", mx, last, (double)mx / last);
    rx("the knob from 0 to 127 and back at once under a steady echo: the reverb's input moves in a line, at most 1/2000 of it a sample, and arrives", mx * 2000 <= last + 2000 && last > 19900 && ref == 0);
}

static void kd_rest(uint32_t depth)
{
    memset(kd, 0, sizeof kd);
    kd_run = 0;
    kd_sel = (uint8_t)depth;
    sc_midi[0] = sc_midi[2] = SC_CH_DEF, sc_midi[1] = sc_midi[3] = SC_NOTE_DEF;
}
static void kick(uint32_t p) { midi_event(0x90u, sc_midi[2u * p], sc_midi[2u * p + 1u], 100); }
static uint64_t scene_kd(uint32_t mode, uint32_t depth, uint32_t kicks)
{
    uint32_t k;
    dsp_clean(mode);
    buses(2, DMD_PING, 80);
    stab(0, 100, 60);
    stab(1, 60, 80);
    er_put(64);
    kd_rest(depth);
    rec_n = 0;
    for (k = 0; k < 6u; k++) {
        if (kicks)
            kick(0);
        hit(k & 1u, 1);
        mblk(FS / 5u / CTL);
        hit(k & 1u, 0);
    }
    return hashr();
}
static void t_kd_off(void)
{
    uint32_t m, a = 1, b = 1, c = 1;
    for (m = 0; m < DM_N; m++) {
        uint64_t h = scene_kd(m, 0, 0);
        a &= scene_kd(m, 65, 0) == h && scene_kd(m, 100, 0) == h;
        b &= scene_kd(m, 0, 1) == h;
        c &= scene_kd(m, 65, 1) != h;
    }
    rx("KICK DUCK, all three modes: no kick and 65 or 100 %: the mix bit for bit as with it off", a);
    rx("  .. kicks at 0 %: the same", b);
    rx("  .. kicks at 65 % do change it (the test hears them)", c);
}
static void t_kd_way(void)
{
    uint32_t b, low = 0, back = 0, half = 0;
    int32_t mx = 0, top = 0, last = 0, jump = 0;
    dsp_clean(DM_STEREO);
    kd_rest(65);
    room_kick(SC_CH_DEF, SC_NOTE_DEF, 100);
    for (b = 1; b < 2000u && kd_run; b++) {
        room_breathe();
        jump |= kd[0].q0 != last;
        last = kd[0].q;
        mx = abs(kd[0].q - kd[0].q0) > mx ? abs(kd[0].q - kd[0].q0) : mx;
        if (kd[0].q > top)
            top = kd[0].q, low = b;
        if (!half && low && kd[0].q < top / 2)
            half = b;
        if (kd[0].q)
            back = b;
    }
    printf("room:   down %.1f dB in %.1f ms, half way back at %.0f ms, back at %.0f ms, the largest move a sample %.4f\n", 20.0 * log10(1.0 - top / 32768.0), low * CTL * 1000.0 / FS,
           half * CTL * 1000.0 / FS, back * CTL * 1000.0 / FS, mx / 32768.0 / CTL);
    rx("KICK DUCK 65 %: -9 dB within 3 ms, back between 190 and 210 ms, then at rest", top == 65 * 32768 / 100 && low <= 4u && back * CTL * 1000u / FS >= 190u && back * CTL * 1000u / FS <= 210u && !kd_run);
    rx("  .. every block starts where the last one ended", !jump);
    kd_rest(65);
    last = 0, jump = 0, mx = 0;
    for (b = 0; b < 1200u; b++) {
        if (b % 97u == 0u)
            room_kick(SC_CH_DEF, SC_NOTE_DEF, 100);
        kd_sel = b % 31u < 9u ? 0 : b % 31u < 20u ? 100 : 40;
        room_breathe();
        jump |= kd[0].q0 != last || kd[0].q < 0 || kd[0].q > 32768;
        last = kd[0].q;
        mx = abs(kd[0].q - kd[0].q0) > mx ? abs(kd[0].q - kd[0].q0) : mx;
    }
    rx("  .. kicks on the way back and the depth turned 0 / 100 / 40 % all the time: no jump, at most 3/8 of the range in a block (0.7 ms)", !jump && mx <= KD_STEP);
}
/* a soft kick dents the room as deep as it is loud, a full one after or before it stays a full one */
static int32_t kd_deep(uint32_t v0, uint32_t gap, uint32_t v1)
{
    int32_t top = 0;
    uint32_t b;
    kd_rest(65);
    room_kick(SC_CH_DEF, SC_NOTE_DEF, v0);
    for (b = 1; b < 600u; b++) {
        if (v1 && b == gap)
            room_kick(SC_CH_DEF, SC_NOTE_DEF, v1);
        room_breathe();
        top = kd[0].q > top ? kd[0].q : top;
    }
    return top;
}
static void t_kd_soft(void)
{
    int32_t full = kd_deep(100, 0, 0), g40 = kd_deep(40, 0, 0), g59 = kd_deep(59, 0, 0), last = -1, up = 1, way = 1;
    uint32_t v, b;
    for (v = 1; v <= 127u; v++) {
        int32_t d = kd_deep(v, 0, 0);
        up &= d >= last && d <= full;
        last = d;
    }
    printf("room:   a kick at 100 takes %.1f dB off, a ghost at 59 %.1f, at 40 %.1f\n", 20.0 * log10(1.0 - full / 32768.0), 20.0 * log10(1.0 - g59 / 32768.0), 20.0 * log10(1.0 - g40 / 32768.0));
    rx("KICK DUCK: a ghost note at 40 ducks under a third of a full kick's depth, at 59 half, the way up is steady, from 75 on all of it", g40 * 3 < full && abs(g59 * 2 - full) < full / 20 && up && kd_deep(75, 0, 0) == full);
    rx("  .. a full kick 2 blocks after a ghost, or a ghost 2 blocks after a full kick: the full depth", kd_deep(40, 2, 100) == full && kd_deep(100, 2, 40) == full);
    kd_rest(65);
    room_kick(SC_CH_DEF, SC_NOTE_DEF, 100);
    for (b = 0; b < 40u; b++)
        room_breathe();
    v = (uint32_t)kd[0].x;
    room_kick(SC_CH_DEF, SC_NOTE_DEF, 40);
    room_breathe();
    way = kd[0].x < (int32_t)v;
    rx("  .. a ghost while the room is still lower than it asks for: the way back goes on, no jump", way && !kd[0].hit);
}
static void t_kd_what(void)
{
    static int32_t kl[MAXB * CTL], kr[MAXB * CTL];
    uint32_t mode, ty, dm, md, i, n = 0, bad = 0, n0;
    for (mode = 0; mode < DM_N; mode++)
        for (ty = 0; ty < 6u; ty++)
            for (dm = 0; dm < 4u; dm++)
                for (md = 0; md < 2u; md++) {
                    uint32_t w, b;
                    if (md && dm >= DMD_RAND)
                        continue;
                    for (w = 0; w < 2u; w++) {           /* the sends at 0, then the sends up and the returns held down at 100 % */
                        dsp_clean(mode);
                        buses((int32_t)ty, (int32_t)dm, 80);
                        song.g[G_PINGSPREAD] = 70;
                        if (dm < DMD_RAND)
                            song.g[G_DMDEP] = md ? 80 : 0;
                        stab(0, w ? 110 : 0, w ? 100 : 0);
                        stab(1, w ? 90 : 0, w ? 110 : 0);
                        trk[0].p[P_CHOR] = 90;
                        er_put(w ? 90 : 0);
                        kd_rest(100);
                        rec_n = 0;
                        hit(0, 1), hit(1, 1);
                        for (b = 0; b < FS / CTL; b++) {
                            if (w)
                                kd[0].x = kd[1].x = kd[0].q = kd[1].q = 32768, kd[0].hit = kd[1].hit = 32768, kd_run = 1;
                            mblk(1);
                        }
                        n0 = rec_n;
                        if (!w)
                            memcpy(kl, rec_l, n0 * sizeof kl[0]), memcpy(kr, rec_r, n0 * sizeof kr[0]);
                    }
                    for (i = 0, b = 0; i < n0; i++)
                        b += kl[i] != rec_l[i] || kr[i] != rec_r[i];
                    n++;
                    if (b)
                        bad++, printf("room:   mode %u TYPE %u delay %u mod %u: %u samples differ\n", mode, ty, dm, md, b);
                }
    printf("room:   %u cases\n", n);
    rx("KICK DUCK held down at 100 %: what is left is bit for bit the mix with the sends at 0 (dry and chorus), the sides gone too", bad == 0);
}
static void t_kd_duel(void)
{
    static int32_t keep[2][MAXB * CTL];
    uint32_t p, k, i, ok = 1, ch = 0;
    for (p = 0; p < 2u; p++) {
        for (k = 0; k < 2u; k++) {
            dsp_clean(DM_SPLIT);
            buses(5, DMD_DIGITAL, 90);
            stab(0, 100, 80);
            stab(1, 100, 80);
            er_put(90);
            kd_rest(80);
            sc_midi[1] = 36, sc_midi[3] = 40;
            rec_n = 0;
            hit(0, 1), hit(1, 1);
            mblk(FS / 4u / CTL);
            if (k)
                kick(p);
            mblk(FS / 2u / CTL);
            if (!k)
                memcpy(keep[0], rec_l, rec_n * 4u), memcpy(keep[1], rec_r, rec_n * 4u);
        }
        for (i = 0; i < rec_n; i++) {
            ok &= p ? keep[0][i] == rec_l[i] : keep[1][i] == rec_r[i];
            ch += p ? keep[1][i] != rec_r[i] : keep[0][i] != rec_l[i];
        }
    }
    rx("DUEL: a part's kick ducks its own side alone, the other side is bit for bit the same", ok && ch > 1000u);
    kd_rest(0);
}
static void t_kd_once(void)
{
    static int32_t keep[MAXB * CTL];
    uint32_t w, i, ok = 1;
    for (w = 0; w < 2u; w++) {
        dsp_clean(DM_STEREO);
        buses(5, DMD_DIGITAL, 90);
        stab(0, 100, 80);
        trk[0].p[P_DKSRC] = 2;                          /* the part's own ducker on the same kick, off and at 100 % */
        trk[0].p[P_DKDEP] = w ? 100 : 0;
        er_put(64);
        kd_rest(65);
        rec_n = 0;
        hit(0, 1);
        mblk(FS / 20u / CTL);
        hit(0, 0);
        mblk(FS / 2u / CTL);
        kick(0);
        i = rec_n;
        mblk(FS / 2u / CTL);
        if (!w)
            memcpy(keep, rec_l, rec_n * 4u);
    }
    for (; i < rec_n; i++)
        ok &= keep[i] == rec_l[i];
    rx("the ring of before the kick goes down once: bit for bit the same with the part's own MIDI ducker at 100 % beside it", ok);
}
/* GROUND (part 2) listens to the same kick (ground_run.c ground_hear) as the tails do */
static void t_kd_ground(void)
{
    static ground_t was;
    uint32_t m, src, w, heard = 1, same = 1, tails = 1, dips = 1;
    for (m = 0; m < DM_N; m++)
        for (src = 0; src < 2u; src++) {
            uint64_t h[3];
            for (w = 0; w < 3u; w++) {                  /* kicks at 0 %, kicks at 100 %, no kick at 100 % */
                uint32_t k;
                ground_t *S;
                dsp_clean(m);
                buses(2, DMD_PING, 80);
                stab(0, 100, 80);
                host_preset(&trk[1], eng_of("GROUND"), 0);
                trk[1].p[P_DLY] = 60, trk[1].p[P_REV] = 60;
                trk[1].p[P_DKSRC] = src ? 2 : 0;        /* (2 = MIDI with one note: midi_event drops the kick's note after both have heard it) */
                trk[1].p[P_DKDEP] = 0;
                er_put(64);
                kd_rest(w ? 100 : 0);
                rec_n = 0;
                trk_note_on(&trk[1], 33, 110);
                mblk(40);
                S = ground_of(&trk[1]);
                memset(S, 0, sizeof *S);
                for (k = 0; k < 4u; k++) {
                    hit(0, 1);
                    mblk(FS / 20u / CTL);
                    hit(0, 0);
                    if (w < 2u) {
                        kick(1);
                        heard &= S->kick == 100u && S->kseen & 1u && (w ? kd_run && kd[dm_split ? 1 : 0].hit : !kd_run);
                    }
                    mblk(FS / 4u / CTL);
                }
                h[w] = hashr();
                if (!w)
                    was = *S;
                else if (w == 1u)
                    same &= !memcmp(&was, S, sizeof was);
                else
                    dips &= memcmp(&was, S, sizeof was) != 0;
                trk_note_off(&trk[1], 33);
            }
            tails &= h[0] != h[1];
        }
    rx("GROUND on part 2, all three modes, the part's ducker on PUMP or on that same note: one kick reaches GROUND and the tails", heard);
    rx("  .. GROUND's own state is bit for bit the same at KICK DUCK 0 and 100 %", same && dips);
    rx("  .. and the tails do go down under it", tails);
    kd_rest(0);
}

static void far_rest(void)                              /* DISTANCE 0, the parts silent (as mix_gather leaves one) */
{
    uint32_t p;
    for (p = 0; p < NLIVE; p++) {
        XV(&trk[p], X_FAR) = 0;
        far_v[p] = 0;
        far_d[p] = -1;
    }
}
/* part 0's own block, taken from the mix as the parts are summed: the dry sound and the sends, 0.4 s of a held chord whose DISTANCE is v (after `at` blocks) */
#define FAR_N (4u * FS / 10u / CTL)
static int32_t far_dry[2][FAR_N * CTL], far_snd[2][3][FAR_N * CTL];
static void far_take(uint32_t w, int32_t v, uint32_t at, int32_t v2)
{
    uint32_t b;
    dsp_clean(DM_STEREO);
    buses(5, DMD_DIGITAL, 60);
    stab(0, 90, 100);
    trk[0].p[P_SUS] = 110;
    trk[0].p[P_CHOR] = 70;
    trk[0].p[P_PAN] = 20;
    far_rest();
    kd_rest(0);
    XV(&trk[0], X_FAR) = (int16_t)v;
    rec_n = 0;
    hit(0, 1);
    for (b = 0; b < FAR_N; b++) {
        if (b == at)
            XV(&trk[0], X_FAR) = (int16_t)v2;
        mblk(1);
        memcpy(far_dry[w] + b * CTL, pacc[0].l, sizeof pacc[0].l);
        memcpy(far_snd[w][0] + b * CTL, pacc[0].sc, sizeof pacc[0].sc);
        memcpy(far_snd[w][1] + b * CTL, pacc[0].sd, sizeof pacc[0].sd);
        memcpy(far_snd[w][2] + b * CTL, pacc[0].sr, sizeof pacc[0].sr);
    }
}
static double far_db(uint32_t from)
{
    double a = 0, b = 0;
    uint32_t i;
    for (i = from; i < FAR_N * CTL; i++)
        a += (double)far_dry[0][i] * far_dry[0][i], b += (double)far_dry[1][i] * far_dry[1][i];
    return 10.0 * log10(b / a);
}
static void t_far_dry(void)
{
    static const uint8_t V[] = {1, 16, 32, 48, 64, 80, 96, 112, 127};
    uint32_t k, ok = 1, oks = 1, same;
    double d64 = 0, d127 = 0, last = 0;
    far_take(0, 0, FAR_N, 0);
    printf("room:   DISTANCE");
    for (k = 0; k < sizeof V; k++) {
        double d, w = 20.0 * log10(cos(V[k] / 127.0 * 86.384 * 3.14159265358979 / 180.0));
        far_take(1, V[k], FAR_N, 0);
        d = far_db(0);
        printf("  %u %+.2f dB", V[k], d);
        ok &= fabs(d - w) < 0.05 && d < last;
        last = d;
        oks &= !memcmp(far_snd[0], far_snd[1], sizeof far_snd[0]);
        d64 = V[k] == 64u ? d : d64;
        d127 = V[k] == 127u ? d : d127;
    }
    printf("\n");
    rx("DISTANCE: the dry sound goes down on a cosine: about -3 dB at 64, -24 dB at 127", ok && fabs(d64 + 2.8) < 0.2 && fabs(d127 + 24.0) < 0.2);
    rx("  .. the chorus, delay and reverb sends are bit for bit the same at every value", oks && far_snd[0][2][FS / 5u] != 0);
    far_take(1, 127, FAR_N / 4u, 0);
    same = !memcmp(far_dry[0] + (FAR_N / 4u + 90u) * CTL, far_dry[1] + (FAR_N / 4u + 90u) * CTL, (FAR_N - FAR_N / 4u - 90u) * CTL * sizeof far_dry[0][0]);
    rx("  .. turned back to 0 under the held chord: bit for bit the sound that never was away", same && memcmp(far_dry[0], far_dry[1], CTL * 8u * sizeof far_dry[0][0]));
    far_rest();
}
static void t_far_way(void)
{
    uint32_t b, i, at = 0, back = 0, bad = 0;
    int32_t prev = 1 << 20, mx = 0, lo = 0;
    far_rest();
    far_d[0] = 0;                                       /* (it sounds) */
    for (b = 0; b < 200u; b++) {
        for (i = 0; i < CTL; i++)
            pacc[0].l[i] = 1 << 20, pacc[0].r[i] = -(1 << 20);
        far_v[0] = b < 100u ? 127u : 0u;
        if (far_v[0] | far_d[0])
            room_far(0, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t s = abs(pacc[0].l[i] - prev);
            prev = pacc[0].l[i];
            mx = s > mx ? s : mx;
            bad += abs(pacc[0].l[i] + pacc[0].r[i]) > 1;
        }
        if (!at && far_d[0] == 127 * 256)
            at = b + 1u, lo = prev;
        if (b >= 100u && !back && far_d[0] == 0)
            back = b - 99u;
    }
    printf("room:   the whole way in %u blocks (%.0f ms), back in %u; the largest step a sample %.5f of the sound; at 127 %.4f of it\n", at, at * CTL * 1000.0 / FS, back, mx / 1048576.0, lo / 1048576.0);
    rx("  .. 0 to 127 and back at once under a steady sound: in lines, about 60 ms each way, at most 1/1500 of the sound a sample, both sides alike", at == 85u && back == 85u && mx * 1500 < 1 << 20 && !bad && prev == 1 << 20);
    far_take(0, 0, FAR_N, 0);
    far_take(1, 127, FAR_N, 0);
    for (i = b = 0; i < 8u * CTL; i++)
        b += abs(far_dry[1][i]) > abs(far_dry[0][i]) / 15 + 2;
    rx("  .. a part that was silent starts at its value (no fade over its first note)", b == 0u);
    far_rest();
}
static void t_far_duel(void)
{
    static int32_t keep[2][MAXB * CTL];
    uint32_t p, k, i, ok = 1, ch = 0;
    for (p = 0; p < 2u; p++) {
        for (k = 0; k < 2u; k++) {
            dsp_clean(DM_SPLIT);
            buses(5, DMD_DIGITAL, 90);
            stab(0, 100, 80);
            stab(1, 100, 80);
            far_rest();
            XV(&trk[p], X_FAR) = k ? 127 : 0;
            rec_n = 0;
            hit(0, 1), hit(1, 1);
            mblk(FS / 2u / CTL);
            if (!k)
                memcpy(keep[0], rec_l, rec_n * 4u), memcpy(keep[1], rec_r, rec_n * 4u);
        }
        for (i = 0; i < rec_n; i++) {
            ok &= p ? keep[0][i] == rec_l[i] : keep[1][i] == rec_r[i];
            ch += p ? keep[1][i] != rec_r[i] : keep[0][i] != rec_l[i];
        }
    }
    rx("DUEL: a part's DISTANCE is its own, the other side is bit for bit the same", ok && ch > 1000u);
    far_rest();
}
static void t_far_morph(void)
{
    int32_t a, h, b;
    dsp_clean(DM_STEREO);
    stab(0, 60, 60);
    far_rest();
    XV(&trk[0], X_FAR) = 20;
    morph_ready(0);
    morph_roll_seed(0, 1u, 4242u);
    a = morph_curx(&mph[0], 1)[X_FAR];
    mph[0].fader = 127;
    morph_b_set(0, XW_BASE + X_FAR, 120);
    b = morph_curx(&mph[0], 1)[X_FAR];
    mph[0].fader = 64;
    hit(0, 1);
    mblk(400);
    h = far_v[0];
    printf("room:   DISTANCE 20, End B's %d after a roll, then set to %d; the fader half way plays %d, the stored value is %d\n", a, b, h, XV(&trk[0], X_FAR));
    rx("MORPH: a roll leaves DISTANCE alone, End B's can be set, half way the part plays half way between, the stored value stays", a == 20 && b == 120 && abs(h - 70) <= 2 && XV(&trk[0], X_FAR) == 20);
    mph[0].fader = 0;
    far_rest();
}

int main(void)
{
    t_off();
    t_late();
    t_bound();
    t_duel();
    t_step();
    t_kd_off();
    t_kd_way();
    t_kd_soft();
    t_kd_what();
    t_kd_duel();
    t_kd_once();
    t_kd_ground();
    t_far_dry();
    t_far_way();
    t_far_duel();
    t_far_morph();
    printf("ROOM: %s\n", rbad ? "FAIL" : "PASS");
    return rbad != 0;
}
