/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Projects: the music as one record. SAVE > MULTI's multis (multi.c, their own
 * compact record, two per storage object). The project format below is used for the autosave (OBJ_AUTOSAVE)
 * and the editor's backup / restore of the music (editor_backup.c id 0); project_capture and project_restore_runtime
 * are shared with the multis.
 *
 * Format 11 ("FUNB", FUN11), PROJ_REV 8 (two parts, extension slots, hand-set B lists): 3840 bytes (a whole storage object, storage.c ST_PAYLOAD_MAX), little endian, parts A and B
 * only (NPART = 2: no hidden parts 3 and 4, no song chain block). From byte 0: the magic, the size, the 27 globals (int16), the selected part (62), NPART (63),
 * PROJ_PHYS (64), BASS MONO (65: 0 OFF, 1..11 the corner), P_COUNT (66), the revision PROJ_REV (67); from byte 68 per part its P_COUNT values (+64, a byte
 * each), then nx and nx extension slots (+64) and ne and ne hand-set B edits (wide id, value + 64; revision 6), engine, preset and 64 steps of 9 bytes (notes with the NUDGE in bit 7, time / count / flags, velocity with RATCH bit 0, two
 * bytes only step 1 uses (its first: the part's saved sound, proj_trk_t.own; its second, part 1's only: the multi, project_t.mu; the others written 0 and ignored), chance with RATCH bit 1); then the motion (388 bytes: 128 records), the parts' FM6 patches
 * (PROJ_FM6_OFF, NPART x 128 just before the name), the 12-byte name and the FNV-1a hash. 68 + 2 x (127 + 2 + 576) + 388 = 1866 of the 3568
 * bytes before the patches (the _Static_assert at proj_pack keeps it inside).
 *
 * A project loads only if it is exactly this format: the magic, the hash, P_COUNT (127) at byte 66 and the PROJ_REV at
 * byte 67 (CRUSH's BITS in INS A on the curve of ins_bits.h; the delay MODE; MIXER LEVEL and PATCH TRIM) must all match, NPART and PROJ_PHYS at bytes 63 / 64. Anything else, in
 * particular a project of an older format (FUN1 .. FUN10 of Felucca, a FUN11 of DUELL before 0.2.14: revision 0, fewer
 * parameters), is no project: proj_import returns 0, the autosave is ignored at power-on, a backup restore is refused (rc 2) and
 * nothing is changed. There are no readers for them.
 *
 * Built on the Mac too (tests/project_test.c, -DPROJ_HOST): the part above the #ifndef
 * PROJ_HOST needs core.h, params.c (TP) and engines.c. */
#define PROJ_MAGIC 0x46554E42u                 /* "FUNB" (FUN11, DUELL): parts A and B only */
#define PROJ_PHYS 2u                           /* project_t.phys, byte 64: always written 2, a project that says otherwise is not one */
#define PROJ_REV 8u                            /* byte 67: 8 = ROLL CHAINED storage: per part, after the extension slots, End B as values (a length byte, 0 = none, then morph.c's MBV block: the hand-set marks in it), then engine, preset and the steps. Revisions 7 (with the edit list and the 7-byte block) and before are refused */
#define PROJ_MB_N 7u                           /* End B's seed block: morph.c MB_N (a MULTI keeps it: multi.c; the project file does not since PROJ_REV 8) */
#define PROJ_BV_MAX (196u + TIDE_MBV_FMT_N)    /* End B as values: morph.c MBV_MAX (the _Static_assert at project_capture) */   /* TIDE hook (H9) */
#define PROJ_NAME_LEN 12u                      /* the name: the reserved tail's end */
typedef struct {                               /* one track */
    int16_t p[P_COUNT];
    int16_t x[NX];                             /* the extension slots (ext.h XV), -64 .. +127 */
    uint8_t engine, preset;
    uint8_t own;                               /* the saved sound it plays: its slot + 1, 0 none. Only for its name and number; the values are above (stored in step 1's reserved byte) */
    step_t step[NSTEP];
} proj_trk_t;
typedef struct {
    uint32_t magic, size;
    int16_t g[G_COUNT];
    uint8_t sel;                               /* the selected track */
    uint8_t parts;                             /* NPART (always; a stored project that says another number is refused) */
    uint8_t phys;                              /* PROJ_PHYS (always) */
    uint8_t bm;                                /* byte 65: BASS MONO, 0 OFF .. BM_N (core.h G_BM); a larger byte reads OFF */
    uint8_t mu;                                /* the multi the music came from (proj_mu_get below), 0 none: stored in part 1's step 1, its second reserved byte (a firmware before 1.4.0-b25 writes 0 there and skips it). Only autosave_boot reads it */
    proj_trk_t t[NTRK];
    uint8_t xe_n[NSHOWN];                      /* each shown part's hand-set B edits (up_xb.h): their number .. */
    xb_edit_t xe[NSHOWN][XB_MAX];              /* .. and the edits (project_capture fills them from the morph; project_restore_runtime hands them back) */
    uint8_t mb[NSHOWN][PROJ_MB_N];             /* each shown part's End B seed block (a MULTI's: multi.c; all 0: none) */
    uint8_t bvn[NSHOWN];                       /* PROJ_REV 8: each shown part's End B as values: the block's length (0: none) .. */
    uint8_t bv[NSHOWN][PROJ_BV_MAX];           /* .. and the block (morph.c MBV) */
    motion_store_t motion;
    uint8_t fm6[NTRK][FM6_PACKED];             /* each track's FM6 patch, packed (eng_fm6.c) */
    char name[PROJ_NAME_LEN];                  /* the project's name: upper-case ASCII 32..126, 0-padded; "" = none */
    uint32_t sum;
} project_t;
/* Format 11 from PROJ_REV 8, per part: P_COUNT values, nx (= NX when written), nx extension values (+64; a reader takes min(nx, NX) and gives the rest their defaults, and
 * skips the extra bytes of a newer firmware's longer list), End B as values (u8 length 0..PROJ_BV_MAX, 0 = none, then the block, morph.c MBV), then engine, preset and the steps. */
/* Serialized: params are biased bytes, steps pack n/time/flags. The reserved tail is zero and covered by the hash. The tail's last
 * 12 bytes (PROJ_NAME_OFF, just before the hash) are the project's name: ASCII 32..126 (upper case), 0-padded, all 0 = no name. */
#define PROJ_STORE_SIZE 3840u                  /* a whole storage object (storage.c ST_PAYLOAD_MAX) */
#define PROJ_NAME_OFF (PROJ_STORE_SIZE - 4u - PROJ_NAME_LEN)
#define PROJ_NTRK NTRK                         /* the tracks it stores (parts A and B) */
#define PROJ_FM6_OFF (PROJ_NAME_OFF - PROJ_NTRK * FM6_PACKED)   /* the patches */
typedef union { uint32_t align; uint8_t raw[PROJ_STORE_SIZE]; } project_store_t;
_Static_assert(G_COUNT == 27u, "FUN11 globals: 27");
_Static_assert(sizeof(project_store_t) == 3840u, "FUN11 size");

static uint32_t proj_hash(const void *p, uint32_t n)   /* FNV-1a over n bytes */
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t i, s = 0x811C9DC5u;
    for (i = 0; i < n; i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static uint32_t proj_sum(const project_t *p) { return proj_hash(p, sizeof *p - 4u); }
static int proj_ok(const project_t *q) { return q->magic == PROJ_MAGIC && q->size == sizeof *q &&
    q->sum == proj_sum(q) && motion_valid(&q->motion); }

/* every track's engine a number this firmware has (a removed one is: it plays silent): a project of another number
 * is not one (no engine number past the last is stored) */
static int proj_engines_ok(const project_t *q)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (q->t[t].engine >= NENGINES)
            return 0;
    return 1;
}
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st);
/* n bytes of a stored project -> q; 0 = not a project (any other format, size, hash or revision: nothing is changed) */
static int proj_import(project_t *q, const void *b, int n)
{
    return n == (int)PROJ_STORE_SIZE && proj_unpack(q, b, PROJ_STORE_SIZE) && proj_engines_ok(q);
}

/* 12 stored name bytes -> d (PROJ_NAME_LEN + 1): up to the first 0, upper case; a byte outside 32..126 makes it
 * no name (a damaged tail never refuses the project) */
static uint32_t proj_name_get(char *d, const uint8_t *s)   /* its length */
{
    uint32_t i;
    for (i = 0; i < PROJ_NAME_LEN && s[i]; i++) {
        if (s[i] < 32u || s[i] > 126u) { i = 0; break; }
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32u : s[i]);
    }
    d[i] = 0;
    return i;
}

/* A stable serialized schema (see the top). Parts A and B only */
_Static_assert(68u + PROJ_NTRK * (P_COUNT + 2u + NSTEP * 9u + 1u + 255u + 1u + PROJ_BV_MAX) + sizeof(motion_store_t) <= PROJ_FM6_OFF &&
               NX <= 255u && PROJ_NTRK == NSHOWN && P_COUNT <= 127u && PROJ_FM6_OFF + PROJ_NTRK * FM6_PACKED + PROJ_NAME_LEN + 4u == PROJ_STORE_SIZE,
               "FUN11: the parts' values, extension slots, edit lists, steps and motion fit before the FM6 patches (else a save fails)");
static int proj_pack(project_store_t *out, const project_t *q)
{
    uint8_t *b = out->raw; uint32_t pos = 68u, t, i; uint32_t magic = PROJ_MAGIC, size = PROJ_STORE_SIZE, sum;
    motion_store_t mo;
    for (t = 0; t < PROJ_NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            if (q->fm6[t][i] > 127u) return 0;
    if (!motion_valid(&q->motion) || P_COUNT > 127u) return 0;
    memset(&mo, 0, sizeof mo);                          /* the motion of parts A and B  */
    mo.on = (uint8_t)(q->motion.on & ((1u << PROJ_NTRK) - 1u));
    for (i = 0; i < q->motion.count && i < MOTION_MAX; i++)
        if (MOTION_TRK(&q->motion.event[i]) < PROJ_NTRK)
            mo.event[mo.count++] = q->motion.event[i];
    memset(out, 0, sizeof *out); memcpy(b, &magic, 4); memcpy(b + 4, &size, 4);
    memcpy(b + 8, q->g, sizeof q->g); b[62] = (uint8_t)(q->sel < PROJ_NTRK ? q->sel : 0u); b[63] = q->parts; b[64] = q->phys; b[65] = q->bm <= BM_N ? q->bm : 0u;
    b[66] = P_COUNT;
    b[67] = PROJ_REV;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) {
            if (q->t[t].p[i] < -64 || q->t[t].p[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].p[i] + 64);
        }
        b[pos++] = NX;                                  /* PROJ_REV 6: the extension slots, dense, then the hand-set B edits */
        for (i = 0; i < NX; i++) {
            if (q->t[t].x[i] < -64 || q->t[t].x[i] > 127) return 0;
            b[pos++] = (uint8_t)(q->t[t].x[i] + 64);
        }
        if (q->bvn[t] > PROJ_BV_MAX) return 0;
        b[pos++] = q->bvn[t];                            /* PROJ_REV 8: End B as values (morph.c MBV) */
        memcpy(b + pos, q->bv[t], q->bvn[t]);
        pos += q->bvn[t];
        b[pos++] = q->t[t].engine; b[pos++] = q->t[t].preset;
        for (i = 0; i < NSTEP; i++) {
            const step_t *s = &q->t[t].step[i];
            uint32_t r = step_ratchet(s) - 1u;          /* RATCH: bit 7 of the velocity and chance bytes (see the top) */
            uint32_t nd = (uint32_t)step_nudge(s) & 15u;   /* NUDGE (FUN10): bit j in bit 7 of note j */
            if (s->n > 4u || s->time > ST_REST || (s->flags & ~(3u | SF_RATCH | SF_NUDGE)) || s->probability > 101u)
                return 0;
            for (uint32_t j = 0; j < 4u; j++)           /* what proj_unpack checks, so a saved project always loads: */
                b[pos++] = (uint8_t)((s->note[j] > 127u ? 127u : s->note[j]) | (nd >> j & 1u) << 7);   /* notes and
                                                         * velocity 0..127, accents */
            b[pos++] = (uint8_t)(s->n | s->time << 3 | (s->flags & 3u) << 5);   /* only on hits */
            b[pos++] = (uint8_t)((s->vel > 127u ? 127u : s->vel) | (r & 1u) << 7);
            b[pos++] = i ? 0 : q->t[t].own; b[pos++] = i || t ? 0 : q->mu;   /* (two reserved bytes, written 0; step 1's first one is the part's own, part 1's second one the multi; an earlier build ignores them) */
            b[pos++] = (uint8_t)(s->probability | (r >> 1) << 7);
        }
    }
    if (pos + sizeof mo > PROJ_FM6_OFF) return 0;
    memcpy(b + pos, &mo, sizeof mo);
    memcpy(b + PROJ_FM6_OFF, q->fm6, PROJ_NTRK * sizeof q->fm6[0]);
    {   /* the name (0-padded; stops at the first 0) */
        char n[PROJ_NAME_LEN + 1u];
        memcpy(b + PROJ_NAME_OFF, n, proj_name_get(n, (const uint8_t *)q->name));
    }
    sum = proj_hash(b, PROJ_STORE_SIZE - 4u); memcpy(b + PROJ_STORE_SIZE - 4u, &sum, 4);
    return 1;
}
#ifndef PROJ_HOST
/* ANALOG's E7 was its own filter's KEY TRK (0..127, 64 as it came) before filter 1 took that filter's place, and nothing read the byte until b22 made it INT2, OSC 2's interval (-24..24). A multi
 * of that time still holds it, and the range's fit would make it +24 semitones: a value or a lock outside INT2's range is the old one, so none (0: the sound as it was) */
static void ec_old_ktr(project_t *q, uint32_t t)
{
    const param_desc_t *r = &ENG_ANALOG.edit[7];
    motion_store_t *m = &q->motion;
    uint32_t i, n = 0;
    if (q->t[t].p[P_E7] < r->min || q->t[t].p[P_E7] > r->max)
        q->t[t].p[P_E7] = 0;
    for (i = 0; i < m->count; i++) {
        motion_event_t ev = m->event[i];
        if (MOTION_TRK(&ev) != t || MOTION_TID(&ev) != P_E7 || (ev.value >= r->min && ev.value <= r->max))
            m->event[n++] = ev;
    }
    memset(m->event + n, 0, (MOTION_MAX - n) * sizeof m->event[0]);
    m->count = (uint8_t)n;
}
/* the parts of a project or a multi just unpacked that play an engine that was cut: converted (engconv.c), with their End B, their locks and the factory sound they came from */
static void ec_project(project_t *q)
{
    uint32_t t, i, e, n;
    for (t = 0; t < NSHOWN; t++) {
        proj_trk_t *d = &q->t[t];
        e = d->engine;
        if (ENGINES[e] == &ENG_ANALOG)
            ec_old_ktr(q, t);
        if (!ENGI_CUT(e))
            continue;
        memset(ec_in, 0, sizeof ec_in);
        for (i = 0; i < P_COUNT; i++)
            ec_in[i] = d->p[i];
        for (i = 0; i < NX; i++)
            ec_in[XW_BASE + i] = d->x[i];
        n = q->bvn[t];
        d->engine = (uint8_t)ec_sound(e, ec_in, q->bv[t], &n);
        q->bvn[t] = (uint8_t)n;
        for (i = 0; i < P_COUNT; i++)
            d->p[i] = ec_in[i];
        for (i = 0; i < NX; i++)
            d->x[i] = ec_in[XW_BASE + i];
        d->preset = (uint8_t)ds_moved(e, d->preset, d->engine);
        ec_motion(&q->motion, t, e, d->engine);
    }
}
#endif
/* a stored FUN11 (st = PROJ_STORE_SIZE; PROJ_NTRK parts) -> q. 0: not exactly this firmware's format (see the top) or damaged.
 */
static int proj_unpack(project_t *q, const uint8_t *b, uint32_t st)
{
    uint32_t pos = 68u, t, i, magic, size, sum;
    memcpy(&magic, b, 4); memcpy(&size, b + 4, 4); memcpy(&sum, b + st - 4u, 4);
    if (st != PROJ_STORE_SIZE || magic != PROJ_MAGIC || size != st || sum != proj_hash(b, st - 4u) ||
        b[66] != P_COUNT || b[67] != PROJ_REV || b[63] != NPART || b[64] != PROJ_PHYS)
        return 0;
    memset(q, 0, sizeof *q); q->magic = PROJ_MAGIC; q->size = sizeof *q;
    memcpy(q->g, b + 8, sizeof q->g); q->sel = b[62]; q->parts = b[63]; q->phys = b[64]; q->bm = b[65] <= BM_N ? b[65] : 0u;
    if (q->sel >= PROJ_NTRK)
        q->sel = 0;
    for (t = 0; t < PROJ_NTRK; t++) {
        for (i = 0; i < P_COUNT; i++) { if (b[pos] > 191u) return 0; q->t[t].p[i] = (int16_t)b[pos++] - 64; }
        {   /* the extension slots: min(nx, NX) of them, the rest their defaults; a longer list's extra bytes are skipped (they cannot run past the buffer: the _Static_assert at proj_pack) */
            uint32_t nx = b[pos++], nb;
            for (i = 0; i < nx; i++) if (b[pos + i] > 191u) return 0;
            for (i = 0; i < NX; i++) q->t[t].x[i] = (int16_t)(i < nx ? b[pos + i] : xb_def(i)) - 64;
            pos += nx;
            nb = b[pos++];                               /* PROJ_REV 8: End B as values (checked by the morph when it is used: morph_bv_load) */
            if (nb > PROJ_BV_MAX || (t >= NSHOWN && nb)) return 0;
            q->bvn[t] = (uint8_t)nb;
            memcpy(q->bv[t], b + pos, nb);
            pos += nb;
        }
        q->t[t].engine = b[pos++]; q->t[t].preset = b[pos++];
        if (q->t[t].engine >= NENGINES) return 0;
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i]; uint32_t meta, nd = 0;
            for (uint32_t j = 0; j < 4u; j++) {         /* (bit 7 of note j is bit j of the NUDGE) */
                nd |= (uint32_t)(b[pos] >> 7) << j;
                s->note[j] = b[pos++] & 127u;
            }
            meta = b[pos++];
            s->n = meta & 7u; s->time = (meta >> 3) & 3u; s->flags = (meta >> 5) & 3u;
            s->vel = b[pos] & 127u; meta |= (b[pos++] & 128u) << 1;      /* (RATCH bit 0 at bit 8 of meta) */
            if (!i) q->t[t].own = b[pos];
            if (!i && !t) q->mu = b[pos + 1u];
            pos += 2u;                                  /* (the reserved bytes) */
            s->probability = b[pos] & 127u; meta |= (b[pos++] & 128u) << 2;   /* (bit 1 at bit 9) */
            if ((meta & 255u) > 127u || s->n > 4u || s->time > ST_REST || s->probability > 101u) return 0;
            step_set_ratchet(s, (meta >> 8) + 1u);
            step_set_nudge(s, (int32_t)(nd ^ 8u) - 8);
        }
    }
    memcpy(&q->motion, b + pos, sizeof q->motion);
#ifndef PROJ_HOST
    if (q->motion.count <= MOTION_MAX)
        ec_project(q);                              /* (a part of an engine that was cut: engconv.c) */
#endif
    if (q->motion.count <= MOTION_MAX)
        motion_sanitize(&q->motion);                /* (events on targets that are not recorded: dropped, the project stays) */
    if (!motion_valid(&q->motion) || (q->motion.on >> PROJ_NTRK)) return 0;
    for (i = 0; i < q->motion.count; i++)
        if (MOTION_TRK(&q->motion.event[i]) >= PROJ_NTRK) return 0;
    for (t = 0; t < PROJ_NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++)
            q->fm6[t][i] = b[PROJ_FM6_OFF + t * FM6_PACKED + i] & 0x7Fu;
    {
        char n[PROJ_NAME_LEN + 1u];
        memcpy(q->name, n, proj_name_get(n, b + PROJ_NAME_OFF));
    }
    q->sum = proj_sum(q);
    return 1;
}

#ifndef PROJ_HOST
static project_t proj_scratch               /* decoded main-loop work, never audio ISR */
    SCRATCH_BSS;                             /* (ordinary RAM) */
static char proj_name[PROJ_NAME_LEN + 1u]    /* the name of the music as it is now (loaded, saved, the editor's */
    __attribute__((section(".pool")));       /* runtime restore); "" = none. A save takes it unless one is given */
#define PROJ_NO_SLOT 0xFFu
static uint8_t proj_cur = PROJ_NO_SLOT;      /* DUELL: the MULTI (0..MU_SHOWN - 1) the music was loaded from or last saved to (a rename
                                              * of it renames the music too; the autosave keeps it: proj_mu_get); PROJ_NO_SLOT none (the editor's restore) */
static union {                               /* serialized main-loop work; no retained expansion */
    project_store_t s;
    uint8_t raw[3840];                         /* (the staging of a backup object, up to a storage object: editor_backup.c) */
} proj_wire_u __attribute__((section(".pool")));
#define proj_wire (proj_wire_u.s)
static uint8_t proj_wire_gen;                /* +1 whenever proj_wire is rewritten (a backup's runtime copy lives there) */
static uint8_t proj_keep_play;               /* project_restore_runtime: 1 = the transport keeps running (a MULTI load) */
static uint8_t proj_morph_skip;              /* project_restore_runtime: 1 = the caller sets End B itself (a MULTI load: multi.c project_load) */

static void proj_steps(step_t *s)            /* a loaded sequence stays inside its fixed fields */
{
    uint32_t i, j;
    for (i = 0; i < NSTEP; i++) {
        if (s[i].n > 4u) s[i].n = 4;
        if (s[i].time > ST_REST) s[i].time = ST_REST;
        for (j = 0; j < 4u; j++) s[i].note[j] &= 127u;
    }
}

/* an import may hold values the runtime cannot take: keep them inside the fields and ranges */
static void proj_bound(project_t *q)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        proj_steps(q->t[t].step);
        for (i = 0; i < NSTEP; i++) {
            step_t *s = &q->t[t].step[i];
            s->flags &= 3u | SF_RATCH | SF_NUDGE;
            s->vel &= 127u;
            if (s->probability > 101u) s->probability = 0;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(q->t[t].engine % NENGINES, i);
            q->t[t].p[i] = (int16_t)param_fit(d, q->t[t].p[i]);   /* (a removed KIT: the kit it plays) */
        }
        for (i = 0; i < NX; i++)                        /* (the extension slots: the byte range only, until the descriptors of job B fit them) */
            q->t[t].x[i] = (int16_t)(q->t[t].x[i] < -64 ? -64 : q->t[t].x[i] > 127 ? 127 : q->t[t].x[i]);
    }
    q->sum = proj_sum(q);
}

_Static_assert(PROJ_BV_MAX == MBV_MAX, "project.c PROJ_BV_MAX: morph.c MBV_MAX");
static uint32_t proj_mu_get(void);
static void project_capture(project_t *p)
{
    uint32_t i;
    uint32_t f = motion_guard();
    memset(p, 0, sizeof *p);
    p->magic = PROJ_MAGIC;
    p->size = sizeof *p;
    for (i = 0; i < G_COUNT; i++)
        p->g[i] = song.g[i];
    p->sel = song.sel;
    p->parts = NPART;
    p->phys = PROJ_PHYS;
    p->mu = (uint8_t)proj_mu_get();
    p->bm = 0;                                          /* (byte 65: BASS MONO is a unit setting (ui.c ms_sync): written 0, not read) */
    for (i = 0; i < NTRK; i++) {
        motion_swap_own(&trk[i]);                       /* (the sound's own values, not the ones a lock or an event sounds now: the values, the slots and End B) */
        for (uint32_t j = 0; j < P_COUNT; j++) p->t[i].p[j] = trk[i].p[j];
        for (uint32_t j = 0; j < NX; j++) p->t[i].x[j] = (int16_t)(XV(&trk[i], j) < -64 ? -64 : XV(&trk[i], j) > 127 ? 127 : XV(&trk[i], j));   /* (the hand-set B edits, p->xe: none live yet, job G) */
        p->t[i].engine = trk[i].eng_req;
        p->t[i].preset = trk[i].preset;
        p->t[i].own = trk[i].user && up_used((uint32_t)trk[i].user - 1u) ? trk[i].user : 0;
        memcpy(p->t[i].step, trk[i].step, sizeof trk[i].step);
        fm6_pack(fm6_patch[i], p->fm6[i]);
        if (i < NSHOWN) {                               /* the part's End B: as values for the project file (PROJ_REV 8, against the values above; the marks of the values set by hand in it),
                                                         * and its roll's seed block and the values set by hand for a MULTI (multi.c, as before) */
            int16_t ref[EXT_P_LEN];
            memset(ref, 0, sizeof ref);
            for (uint32_t j = 0; j < P_COUNT; j++) ref[j] = p->t[i].p[j];
            for (uint32_t j = 0; j < NX; j++) ref[XW_BASE + j] = p->t[i].x[j];
            p->bvn[i] = (uint8_t)morph_bv_make(i, ref, p->bv[i]);
            if (!morph_blk_peek(i, p->mb[i]))
                memset(p->mb[i], 0, PROJ_MB_N);
            p->xe_n[i] = (uint8_t)morph_edits(i, p->xe[i]);
        }
        motion_swap_own(&trk[i]);
    }
    p->motion = motion;
    motion_unguard(f);
    memcpy(p->name, proj_name, str_len(proj_name));
    p->sum = proj_sum(p);
}

#include "multi.c"                              /* DUELL: SAVE > MULTI, the multis */

/* project_t.mu, what the autosave keeps of the multi loaded: 0 none (and every record of a firmware before 1.4.0-b25), else the multi's number, 1..MU_SHOWN, as long as the player
 * left its marks alone. What he changed is in the same byte: bits 6 and 7, part 1 / part 2 plays a pattern of PATTERNS since (ui.c pat_load: its pattern and level marks are off);
 * and a built-in drone multi (MU_DRONE) with its STYLE turned by hand is PMU_HAND + 2 x that STYLE + (0 M25, 1 M26) instead of its number. A single row changed by hand (STYLE
 * CUSTOM) under a drone multi has no value of its own: it is stored as the number, so DRONE's rows come back */
#define PMU_HAND 32u
#define PMU_NSTY 5u                             /* the STYLEs before DRONE (tide_ui.c STY_*) */
_Static_assert(MU_SHOWN < PMU_HAND && PMU_HAND + 2u * PMU_NSTY <= 64u && MU_DRONE(MU_SLOTS - 2u) && MU_DRONE(MU_SLOTS - 1u) && !MU_DRONE(MU_SLOTS) && !MU_DRONE(MU_SLOTS - 3u), "project_t.mu: 6 bits");
static uint32_t proj_mu_get(void)
{
    uint32_t k = proj_cur, m, pi;
    if (k >= MU_SHOWN)
        return 0;
    m = k + 1u;
#ifdef STY_N                                    /* (tide_ui.c; some host tests are built without it) */
    _Static_assert(STY_DRONE == PMU_NSTY, "project_t.mu: a STYLE");
    if (MU_DRONE(k) && tide_drone_on && tide_style < STY_DRONE)
        m = PMU_HAND + 2u * tide_style + (k - (MU_SLOTS - 2u));
#endif
    for (pi = 0; pi < NSHOWN; pi++)
        if (!pat_from[pi] || (project_factory(k) && !tide_mu[pi]))
            m |= 64u << pi;
    return m;
}
/* .. and back, at power-on, the music restored: the state a LOAD of that multi leaves around the music, with what the player changed of it. The multi may be another one by now (its
 * place saved over, an editor's restore, another firmware's factory multis): only with the name the music has is it still that multi, else the music has no number */
static void proj_mu_put(uint32_t m)
{
    uint32_t c = m & 63u, k = c < PMU_HAND ? c - 1u : MU_SLOTS - 2u + (c & 1u), pi;
    if (k >= MU_SHOWN || c >= PMU_HAND + 2u * PMU_NSTY || !project_used(k) || !str_eq(mu_names[k], proj_name))
        return;
    proj_cur = (uint8_t)k;
    song.g[G_SLOT] = (int16_t)(k + 1u);         /* (the MULTIS page's pick: SAVE offers its place) */
    pat_from_set(k + 1u);
    for (pi = 0; pi < NSHOWN; pi++)
        if (m >> (6u + pi) & 1u)
            pat_from[pi] = 0;
        else if (project_factory(k))
            tide_mu[pi] = (uint8_t)(df_of(k) + 1u);
#ifdef STY_N
    if (c >= PMU_HAND) {
        tide_settings();                        /* (the settings' STYLE is kept, DRONE's rows are set: tide_drone) */
        if (tide_drone_on)
            tide_style_apply((c - PMU_HAND) >> 1);
    }
#endif
}

static int project_restore_runtime(const project_t *input)
{
    project_t *p = &proj_scratch;
    uint32_t i, k;
    int16_t fit[NTRK][P_COUNT];                         /* (the main loop's stack: ~1.6 KB) */
    uint8_t fv[NTRK][FP_SIZE + 1u];
    int32_t fslot[NTRK];
    if (!proj_ok(input) || !proj_engines_ok(input)) return 1;
    bd_dl_ok = 0;                                       /* the deadline's items from the audio interrupt again until budget_poll's next publish (budget.h) */
    if (p != input) memcpy(p, input, sizeof *p);
    if (!proj_keep_play)
        transport_req = 2;
    panic_req = (1u << NTRK) - 1u;                      /* (every note off) */
    panic_keep = 0;                                     /* (a project or multi load keeps nothing of the arp) */
    /* the slow part first, interrupts on (a window of ~74 k instructions here once, a quarter of the audio interrupt's time: a load
     * with the audio running missed blocks): every value fitted to its range, each FM6 patch unpacked and the SLOT it shows found
     * (fm6_adopt_slot compares with up to 32 factory patches). The window then only copies */
    for (k = 0; k < NTRK; k++) {
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;                         /* (< NENGINES: proj_engines_ok) */
        for (i = 0; i < P_COUNT; i++) {                 /* every value back inside its range (param_fit) */
            const param_desc_t *d = param_desc_of(e, i);
            fit[k][i] = (int16_t)param_fit(d, s->p[i]);
        }
        proj_steps(p->t[k].step);                       /* (the steps inside their fields: p is the scratch copy) */
        fm6_unpack(p->fm6[k], fv[k]);
        fslot[k] = e == ENGI_FM6 ? fm6_adopt_slot(fv[k], fit[k][P_E7]) : fit[k][P_E7];
    }
    fm1_irq_off();                                      /* the audio ISR must not see half a project */
    if (!proj_keep_play) {                              /* (a MULTI load keeps the transport: multi.c project_load) */
        seq_stop();
        transport_req = 0;
    }
    motion_end();                                       /* (a MULTI in the step of a lock: what it holds beside t->p, PITCH's offset, ends with it) */
    motion = p->motion;
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)
            song.g[i] = (int16_t)(i == G_TUNE && (p->g[i] < TUNE_MIN || p->g[i] > TUNE_MAX) ? TUNE_DEF :
                                  i == G_SHPITCH && p->g[i] != SHP_DOWN ? SHP_UP :   /* (SHIM's PITCH has no BOTH: a stored BOTH, or any value but DOWN, reads UP) */   /* (MASTER TUNE is A4 in 0.1 Hz: a project's cents, or any value out of range, read 440.0, not the nearest end) */
                                  clamp(p->g[i], GP[i].min, GP[i].max));
    /* (BASS MONO is a device setting, ui.c ms_sync: a project's byte 65 is written but not read) */
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        const proj_trk_t *s = &p->t[k];
        uint32_t e = s->engine;
        t->eng_req = (uint8_t)e;
        t->user = s->own && s->own <= UP_SLOTS && up_used(s->own - 1u) && up_engine(s->own - 1u) == e ? s->own : 0;   /* (it may be gone since, or another one) */
        if (k < NSHOWN)
            fac_from[k] = 0;
        if (k < NLIVE)
            eng_prev[k].ok = 0;                         /* (another sound: ui.c engine_change) */
        if (k < NSHOWN)
            lent_was[k].on = 0;                         /* (the steps that come with it are the part's own: upreset.c ds_seq_back) */
        memcpy(t->p, fit[k], sizeof fit[k]);
        for (i = 0; i < NX; i++)                        /* the extension slots (already inside -64 .. 127: proj_bound) */
            XV(t, i) = s->x[i];
        t->preset = (uint8_t)(s->preset == DS_NONE ? DS_NONE : !ds_count(e) ? 0u : s->preset < ds_count(e) ? s->preset : DS_NONE);   /* (sounds.c; a number past the engine's sounds, a WAVE sound that moved down in b23: its name reads INIT, not another's) */
        memcpy(t->step, s->step, sizeof t->step);
        fm6_set_patch(k, fv[k]);                        /* the project's own FM6 patch, never reloaded from SLOT: F n if it is that */
        fm6_env_look(k, FM6_LOOK_KEEP);                 /* (its own AMP ENV knobs stay; the numbers its patch gives are noted) */
        fm6_own_ok &= (uint8_t)~(1u << k);              /* factory patch, else OWN (fm6_adopt, done above) */
        lchaos_reset(t);                                /* (the CHAOS LFOs from the part's own point: the same at every load, voice.c) */
        if (e == ENGI_FM6)
            t->p[P_E7] = (int16_t)fslot[k];
        fm6_slot[k] = (uint8_t)fslot[k];
        (void)mod_legacy_move(t);                       /* the DEST cards' routes of older projects into free matrix slots (same sound), then the preselected pairs at amount 0 (mod.c) */
        mod_preselect(t);
        mod_compact(t);
    }
    if (song.playing)
        motion_begin();                                 /* (it plays on: the sounds' own values are known before a knob records its first lock) */
    song.sel = (uint8_t)(p->sel < NTRK ? p->sel : 0u);
    fm1_irq_on();
    proj_name_get(proj_name, (const uint8_t *)p->name);
    proj_cur = PROJ_NO_SLOT;                            /* (project_load: its slot) */
    pat_from_set(0);                                    /* (project_load: no MULTI's pattern; multi.c sets the slot after a MULTI load) */
    undo.trk = 0;                                       /* (ui.c) the undo copy belongs to the previous project */
    undo_depth++;                                       /* and these loads take none */
    for (k = 0; k < NTRK; k++)
        pat_sig[k] = ~steps_sig(&trk[k]);               /* a project's steps are the user's */
    undo_depth--;
    TIDE_LOADED(3u);                                    /* TIDE hook (H18): both parts start as written, the arc at RISE */
    if (!proj_morph_skip)                               /* PROJ_REV 8: each part's End B as saved (the autosave, a backup): its values (the marks of the values set by hand in them); a project without leaves the morph as it was (the next action re-bases it) */
        for (k = 0; k < NSHOWN; k++)
            if (p->bvn[k])
                morph_load_part_v(k, p->bv[k]);
    sync_reload = 1;
    ui_redraw();
    ui_message("LOADED");
    memset(snd_said, 0, sizeof snd_said);               /* a part on a removed engine is said again (NO ENGINE), after LOADED */
    return 0;
}
/* settings + learned panel table: one flash object. The flash copy wins at
 * boot (the .noinit copies are garbage after a power-off). */
#include "settings_persist.c"
#if FELUCCA_FLASH
static persist_head_t persist_saved __attribute__((section(".pool")));   /* the last saved record BEFORE the map, and a CRC-32 of its map (not a second copy of the 320 bytes: repair R1) */
static uint32_t persist_saved_map;
static uint32_t persist_map_crc(const uint16_t *map) { return st_crc32(map, 2u * MAP_N); }
static void persist_note(const persist_t *p)       /* p is the record now in the flash */
{
    memcpy(&persist_saved, p, sizeof persist_saved);
    persist_saved_map = persist_map_crc(p->map);
    memcpy(tide_tail_saved, p->map_tail + TIDE_TAIL_AT, TIDE_TAIL_N);
}
static void persist_base(persist_t *p)             /* p := the saved record's head (fields this build does not export survive); the map is the caller's export */
{
    memset(p, 0, sizeof *p);
    memcpy(p, &persist_saved, sizeof persist_saved);
}
static int persist_is_saved(const persist_t *p)    /* the exported p equals what is in the flash */
{
    return !memcmp(p, &persist_saved, sizeof persist_saved) && persist_map_crc(p->map) == persist_saved_map
           && !memcmp(p->map_tail + TIDE_TAIL_AT, tide_tail_saved, TIDE_TAIL_N)
        ;
}
static uint8_t persist_pending;                 /* 1 requested, 2 waiting after a flash error */
static uint32_t persist_retry_ms;
#endif

/* The velocity calibration: up to VELO_CAL_MAX bytes of the key calibration in their own
 * storage object (OBJ_VELO, an A/B pair, 0xC6000 / 0xC7000, commit record last: a power cut leaves the old record). The bytes belong to the caller: the store keeps
 * them whole and checks only the length. Without flash (host tests, the browser build) a RAM copy stands in, gone at power-off. Main loop only, and the transport
 * must be stopped for a save (the same flash erase as every store: the caller checks transport_busy).
 *   velo_cal_load(buf, n): the record into buf (n bytes of room); its length (1..VELO_CAL_MAX), or -1 when there is none, it is damaged or longer than n.
 *   velo_cal_save(buf, n): n bytes (1..VELO_CAL_MAX) as the record; 0 saved, -1 the length is wrong, else the flash driver's error (a write that failed leaves the old record). */
#define VELO_CAL_MAX 128u
#if !FELUCCA_FLASH
static uint8_t velo_ram[VELO_CAL_MAX];
static int velo_ram_n = -1;
#endif
#if DUELL_VELO
int velo_cal_load(uint8_t *buf, uint32_t n)       /* (sense.h declares it: external with KEY SENSE built in; static otherwise, so a build without it is byte for byte as before) */
#else
static int velo_cal_load(uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n)
        return -1;
#if FELUCCA_FLASH
    return flash_ok ? st_load(OBJ_VELO, buf, n < VELO_CAL_MAX ? n : VELO_CAL_MAX) : -1;
#else
    if (velo_ram_n < 0 || (uint32_t)velo_ram_n > n)
        return -1;
    memcpy(buf, velo_ram, (uint32_t)velo_ram_n);
    return velo_ram_n;
#endif
}
#if DUELL_VELO
int velo_cal_save(const uint8_t *buf, uint32_t n)
#else
static int velo_cal_save(const uint8_t *buf, uint32_t n)
#endif
{
    if (!buf || !n || n > VELO_CAL_MAX)
        return -1;
#if FELUCCA_FLASH
    return flash_ok ? st_save(OBJ_VELO, buf, n) : -1;
#else
    memcpy(velo_ram, buf, n);
    velo_ram_n = (int)n;
    return 0;
#endif
}

static void persist_boot(void)                    /* before settings_init / panel_init */
{
#if FELUCCA_FLASH
    persist_t p;
    uint32_t f = irq_save();
    uint32_t id = FL_FAR(fl_jedec_ram)();
    flash_ok = id == 0x856014u || id == 0xB36014u;        /* the FM-1's two 1 MiB parts (hal/fm1_flash.h), else stay RAM-only */
    irq_restore(f);
    if (!flash_ok) {
        settings_defaults(favorites.factory[15]);  /* (RAM only, as a new unit: the defaults) */
        return;
    }
    fl_plain_window_init();                        /* flash above 0x93000 reads as plaintext through XIP (the stores' read-back) */
    {
        int n = st_load(OBJ_SETTINGS, &p, sizeof p);
        if (settings_import(&p, n))
            persist_note(&p);
        else {
            first_boot_pending = 1;                    /* no valid settings: a new unit (ui_input.c first_boot_poll) */
            settings.magic = 0;                        /* ERASE DATA must reset the theme: `settings` (the colour */
            panel.magic = 0;                           /* theme) and `panel` (the button / knob map, panel.c) are .noinit RAM, and the erase's restart is a chip reset
                                                        * (fm1_reboot) that keeps RAM, so the old ones would come back and the first start would save them again. No record =
                                                        * a new unit: the first theme and the built-in map (settings_init, panel_init; a BUTTON MAP calibration redoes it) */
            settings_defaults(favorites.factory[15]);  /* KNOB ACCEL ON, CLICK REC, USB SERIAL OFF (before usb_serial_apply) */
        }
    }
    multi_boot();                                  /* DUELL: the multis' names, so SAVE > MULTI's list is right */
    up_boot();                                     /* user presets */
    if (fav_norm())                                /* (once: settings from before the U numbers) */
        persist_pending = 1;                       /* (written when nothing sounds: settings_poll) */
#else
    settings_defaults(favorites.factory[15]);      /* (no flash, as a new unit: the defaults) */
#endif
}

static int erase_busy(void);                      /* erase_data.c (included below): ERASE DATA done, the restart pending */
static int autosave_quiet(void);                  /* below: transport stopped, no key / button down, no voice sounding, the tail gone */
static int notes_quiet(void);                     /* .. without the tail */
#define SET_WAIT_MS 60000u                        /* a changed setting waits this long at most for the tail; then the first moment without a note does (notes that never pause for 2 s) */
static uint32_t persist_ms;                       /* when it was changed */
static void settings_poll(void)
{
#if FELUCCA_FLASH
    persist_t p;
    if (erase_busy())
        return;                                    /* nothing is written over the erased flash */
    ps_poll();                                     /* DUELL: pattern slots saved / erased (patslot.c) */
    /* a flash erase stops the audio ~40 ms, so the write waits until nothing sounds (autosave_quiet: transport
     * stopped, no key or button down, no voice, release tails included), not only for the transport: the one-time "layer seen"
     * bit, set on the first open of a layer while a multi is played by hand, would click and spike the CPU bar */
    if (!persist_pending || !flash_ok || !(fm1_ms - persist_ms >= SET_WAIT_MS ? notes_quiet() : autosave_quiet()) ||
        (persist_pending == 2u && (uint32_t)(fm1_ms - persist_retry_ms) < 1000u))
        return;
    persist_base(&p);
    settings_export(&p);
    if (persist_is_saved(&p)) {
        persist_pending = 0;
        return;                                    /* unchanged: no erase cycle */
    }
    if (st_save(OBJ_SETTINGS, &p, sizeof p) == 0) {
        persist_note(&p);
        persist_pending = 0;
    } else {
        persist_pending = 2;
        persist_retry_ms = fm1_ms;
    }
#endif
}

static void settings_save(void)
{
#if FELUCCA_FLASH
    if (!persist_pending)
        persist_ms = fm1_ms;
    persist_pending = 1;
#endif
    settings_poll();
}

/* The autosave (1.2, Discussion #130): the music as it is (what a project holds: every track's sound, steps, LEN DIV
 * SWING GATE, mix, the song, the automation and locks, the FM6 patches, the name) kept in its own storage object
 * (OBJ_AUTOSAVE, A/B at 0xE5000 / 0xE6000, never one of the four project slots), and put back at power-on
 * (autosave_boot) with MENU > SYSTEM > RESTORE LAST ON (the default). Flash wear: a 4 KiB erase per write, the two
 * sectors taking turns, so a write only when
 *   - something a project holds changed since the last one (autosave_sig: a hash of those values, no copy, the multi's
 *     number with them; not the selected track, nor the PROJECT page's own controls),
 *   - and it has stayed the same for AS_IDLE_MS (10 s) with the transport stopped, no key or button down, no voice
 *     sounding and no editor transfer (a backup or a sample: autosave_hold); an erase stops the audio for its
 *     ~40 ms, as every save does, so it never happens while anything plays,
 *   - and at least AS_GAP_MS (60 s) after the one before (AS_RETRY_MS after a failed write).
 * So at most one write a minute while editing, none while playing or idle: about 100,000 erase cycles per sector
 * give over 200,000 writes, a write a minute for 8 hours a day for over a year, far more with real pauses.
 * RESTORE LAST OFF writes none (and restores none). Never after a crash, a hang or a failed boot (main.c): the music
 * that was playing then could be what crashed. Checked every AS_POLL_MS; the main loop only (never the audio ISR) */
#define AS_POLL_MS 250u
#define AS_IDLE_MS 10000u
#define AS_GAP_MS 60000u
#define AS_RETRY_MS 30000u
static struct {
    uint32_t saved, seen;                        /* the signature written last (or loaded at power-on), seen last */
    uint32_t t, last, poll;                      /* fm1_ms: seen changed / busy, the last write, the last check */
    uint32_t writes;                             /* (written since power-on: the host tests count them) */
    uint8_t wrote, err;                          /* a write since power-on (last is valid); the last one failed */
} as __attribute__((section(".pool")));

static uint32_t as_mix(uint32_t h, const void *p, uint32_t n)   /* FNV-1a, continued */
{
    const uint8_t *b = p;
    while (n--) {
        h ^= *b++;
        h *= 16777619u;
    }
    return h;
}

/* what an autosave would hold, hashed (no copy, no RAM): project_capture's values */
static uint32_t autosave_sig(void)
{
    uint32_t h = 2166136261u, i, j;
    for (i = 0; i < NTRK; i++) {
        const track_t *t = &trk[i];
        for (j = 0; j < P_COUNT; j++) {
            int16_t v = motion_base_value(t, j);
            h = as_mix(h, &v, sizeof v);
        }
        for (j = 0; j < NX; j++) {                  /* (cloud plan, job A: the extension slots are part of the music) */
            int16_t v = motion_base_value(t, XWID(j));
            h = as_mix(h, &v, sizeof v);
        }
        h = as_mix(h, &t->eng_req, 1);
        h = as_mix(h, &t->preset, 1);
        h = as_mix(h, &t->user, 1);                 /* (a SAVE changes nothing else: the name after the next power-on) */
        h = as_mix(h, t->step, sizeof t->step);
        h = as_mix(h, fm6_patch[i], sizeof fm6_patch[i]);
    }
    for (i = 0; i < G_COUNT; i++)
        if (i != G_SLOT && i != G_LOAD && i != G_SAVE)       /* (G_SHMOD, SHIM's MOD) */
            h = as_mix(h, &song.g[i], sizeof song.g[i]);
    h = as_mix(h, &motion, sizeof motion);
    h = as_mix(h, &(uint32_t){morph_sig()}, 4u);        /* (End B's roll and the values set by hand are part of the music) */
    h = as_mix(h, &(uint32_t){proj_mu_get()}, 4u);      /* (another multi may hold the same music) */
    return as_mix(h, proj_name, sizeof proj_name);
}

#ifndef TAIL_QUIET                                      /* (audio.c; a host test without it) */
#define TAIL_QUIET() 1
#endif
/* nothing going on that an erase (the audio stopped ~40 ms) would be heard in, or would race */
static int notes_quiet(void)
{
    uint32_t k, i;
    if (transport_busy() || fm1_in.notes || fm1_in.buttons)
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].active)
                return 0;
    return 1;
}
static int autosave_quiet(void) { return TAIL_QUIET() && notes_quiet(); }   /* (audio.c: the delay's and the reverb's tail gone too) */

static void autosave_hold(void) { as.t = fm1_ms; }   /* the editor's transfers: their staging RAM is proj_wire */

/* main loop, every pass (after settings_poll) */
static void autosave_poll(void)
{
#if FELUCCA_FLASH
    uint32_t sig;
    if (!flash_ok || fm1_ms - as.poll < AS_POLL_MS)
        return;
    as.poll = fm1_ms;
    sig = autosave_sig();
    if (sig != as.seen || !autosave_quiet()) {
        as.seen = sig;
        as.t = fm1_ms;
        return;
    }
    if (sig == as.saved || (ui_prefs & PREF_RESTORE_OFF) || fm1_ms - as.t < AS_IDLE_MS ||
        (as.wrote && fm1_ms - as.last < (as.err ? AS_RETRY_MS : AS_GAP_MS)))
        return;
    as.last = fm1_ms;
    as.wrote = 1;
    project_capture(&proj_scratch);
    proj_wire_gen++;
    as.err = !proj_pack(&proj_wire, &proj_scratch) || st_save(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire) != 0;
    if (!as.err) {
        as.saved = sig;
        as.writes++;
    }
#endif
}

/* power-on, after the defaults (main.c): the autosave becomes the music when `allowed` (no crash, hang or failed boot
 * before) and RESTORE LAST is ON; an autosave that does not load (none, torn, damaged, another format) is ignored.
 * A part never starts muted (MUTE is a part's setting, kept in multis and the autosave while editing, but
 * power-on is audible, see boot_unmute); a restored autosave is cleared of it, a later multi LOAD keeps its stored mute.
 * The multi it came from is loaded as before (proj_mu_put). The music now (restored or not) is what is saved: nothing is written until it changes. 1 = restored */
static void boot_unmute(void)                     /* power-on is audible: no part starts muted */
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_MUTE] = 0;
}

static int autosave_boot(int allowed)
{
    int rc = 0;
#if FELUCCA_FLASH
#ifdef STY_N                                         /* (ui_knob.c and tide_ui.c; some host tests are built without them) */
    morph_settings();                                /* the MORPH's settings bytes first, on every start: their first read rolls End B (ui_knob.c). In the main loop it would roll over
                                                      * the one restored here, or, with nothing restored, count as a change: the power-on sounds written over the music stored */
#endif
    if (flash_ok && allowed && !(ui_prefs & PREF_RESTORE_OFF)) {
        int n;
        uint32_t mu;
        proj_wire_gen++;
        n = st_load(OBJ_AUTOSAVE, &proj_wire, sizeof proj_wire);
        if (n > 0 && proj_import(&proj_scratch, &proj_wire, n)) {
            proj_bound(&proj_scratch);
            mu = proj_scratch.mu;
            if (!project_restore_runtime(&proj_scratch)) {
                ui_message("RESTORED");
                rc = 1;
                boot_unmute();
                proj_mu_put(mu);
            }
        }
    }
#else
    (void)allowed;
#endif
    as.saved = as.seen = autosave_sig();
    as.t = fm1_ms;
    return rc;
}

#include "erase_data.c"                          /* ERASE DATA (MENU > SYSTEM, editor cmd 80) */
#if FELUCCA_FLASH
_Static_assert(sizeof(project_store_t) <= ST_PAYLOAD_MAX, "project does not fit one flash sector");
_Static_assert(sizeof(persist_t) <= ST_PAYLOAD_MAX, "settings do not fit one flash sector");
#endif
#endif /* PROJ_HOST */
