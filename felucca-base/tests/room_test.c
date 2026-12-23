/* SPDX-License-Identifier: GPL-3.0-only */
/* The room behind the parts (fx_room.c). On mode_test.c's rig (the DSP, MIDI in).
 *   build/host/room_test   (host_tests.sh "room")
 * ECHO TO ROOM
 *   OFF      0: the kept echoes are read by nothing (the mix with garbage in them is the mix without)
 *   LATE     a click into the delay send alone: the reverb gets the repeat, one block after the block it sounds in
 *   BOUND    the delay's FDBK and MIX and ECHO TO ROOM at their highest, every reverb TYPE x every delay MODE, STEREO and DUEL: no more than the limit after the notes, and
 *            silence at the end (a run under UBSan: tests of the group ubsanrender's kind, docs in the lane's report)
 *   DUEL     part 1's echoes never reach part 2's side, nor the other way
 *   STEP     the knob from 0 to 127 and back at once under loud echoes: no jump in the reverb's input */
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

int main(void)
{
    t_off();
    t_late();
    t_bound();
    t_duel();
    t_step();
    printf("ROOM: %s\n", rbad ? "FAIL" : "PASS");
    return rbad != 0;
}
