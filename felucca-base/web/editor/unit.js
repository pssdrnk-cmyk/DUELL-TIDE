// SPDX-License-Identifier: GPL-3.0-only
// DUELL editor: the unit as the editor sees it. Reads both parts and the globals, writes parameters (coalesced, one request at a time through
// the link), follows the unit by WATCH pushes, loads and stores patches, loads and saves multis, reads and sets MENU settings.
// No DOM: editor/test_editor.mjs runs it against the simulated unit.
import { CMD, v14, rv14, cstr, parseInfo, parseTrackQuery, parseTrackDump, parseDump, parseNames, parseUpList, parseMenu, parseLearn, parseStep, stepBytes, xReadArgs, xWriteArgs, parseXReply, parseMotion, motionSetArgs, motionDeleteArgs, MOTION_ERR, slotLabel, SND, parseFactory, parseOwn, parsePlayed, parseValues, SLOTS_OLD, SLOTS_WIDE } from "./proto.js";
import { lo7, hi7, join7 } from "./modbypass.js";
import { L, ID, P_E0, NX, X, descOf, xdescOf, xDefaults, clampTo } from "./layout.js";
import { BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";
import { multiObjId, multiSlotsOf } from "./duellbackup.js";

// b24 (INFO 44 01 bit 3, `numbered`): an entry of the patch list has an id. Below 192 it is a slot, as ever: here a sound the player saved, shown as U1, U2 .. FAC + n is factory sound #n + 1, which
// has no slot of its own: it is loaded with PRESET and is there also when a saved sound has its slot. On a unit without the bit every id is a slot and shows its place in the list, as before
export const FAC = 256;
export class UnitError extends Error { constructor(msg, rc) { super(msg); this.rc = rc; } }
// the filter cutoffs (fmt 23 FILT: the multimode filter's CUT, 0..82; fmt 5 CUTOFF: an engine's own) move in steps of at most this many per write (see queueWrite)
const slewOf = (d) => (d && !d.names && (d.fmt === 23 || d.fmt === 5) ? Math.max(2, Math.round((d.max - d.min) / 24)) : 0);

export class Unit {
  static POLL_REST = 4;                                // the poll reads this many of the other MENU rows a turn (pollSettings)
  static POLL_G = 4;                                   // .. and the global dump every this many polls
  static MIN_GAP = 20;                                 // ms between two writes of one parameter (0.2.25)
  constructor(link) {
    this.link = link; this.info = null; this.compat = null; this.parts = []; this.g = []; this.selected = 0; this.ntrk = 2;
    this.listeners = new Map(); this.sending = new Map(); this.latest = new Map(); this.menu = null; this.slots = null; this.names = new Map();
    link.onpush = (cmd, a) => this.push(cmd, a);
  }
  on(type, fn) { (this.listeners.get(type) || this.listeners.set(type, []).get(type)).push(fn); return this; }
  off(type, fn) { const l = this.listeners.get(type); if (l) { const i = l.indexOf(fn); if (i >= 0) l.splice(i, 1); } return this; }
  emit(type, d) { for (const fn of this.listeners.get(type) || []) fn(d); }
  req(cmd, args = [], timeout) { return this.link.request([cmd, args], { timeout }); }
  // b12 (INFO 44 01 bit 2): 192 slots, ids 0..191; a slot k >= 128 is addressed by SLOT_HI [1] (cmd 90, no reply) right before the command and k - 128 in the slot byte
  get wide() { return !!this.info?.slots175; }
  get nslots() { return this.wide ? SLOTS_WIDE : SLOTS_OLD; }
  get numbered() { return !!this.info?.numbers && this.wide; }
  label(id) {                                                            // #1..#124, U1..U4, #125..#188 (a 128 slot unit: #1..#128 as before)
    if (!this.numbered) return slotLabel(id, this.wide);
    return id >= FAC ? `#${id - FAC + 1}` : `U${(this.own?.slots.indexOf(id) ?? -1) + 1}`;   // (b24: the numbers of the unit's own screens)
  }
  // the list as the page shows it, and one entry of it (a slot without a saved sound is an empty place on a b24 unit: { empty })
  rows() { return this.numbered ? [...(this.facts || []), ...(this.own?.slots || []).map((k) => this.slots?.[k]).filter((s) => s?.saved)] : this.slots || []; }
  at(id) {
    if (!this.numbered) return this.slots?.[id];
    if (id >= FAC) return this.facts?.[id - FAC];
    const s = this.slots?.[id];
    return s && !s.saved ? { slot: id, name: "", saved: false, empty: true } : s;
  }
  // where a new sound goes (the unit's own rule, upreset.c own_free): the first free U number from U26 on, then U1 .. U25, passing over a slot whose room of the store is full. taken: slots spoken for. null: full
  nextFree(taken = []) {
    const { slots: o, first, save, low, high } = this.own, t = new Set(taken), used = (k) => t.has(k) || !!this.slots?.[k]?.saved, room = (k) => (k >= SLOTS_OLD ? 1 : 0), n = [0, 0];
    for (const k of o) if (used(k)) n[room(k)]++;
    for (let i = 0; i < save; i++) { const k = o[(i + first) % save]; if (!used(k) && n[room(k)] < [low, high][room(k)]) return k; }
    return null;
  }
  // can a sound be saved there: a saved one's place, or one of the U numbers that can all be taken at once (U1 .. U150)
  isTarget(id) { return this.numbered ? id < FAC && (!!this.slots?.[id]?.saved || this.own.slots.indexOf(id) < this.own.save) : id >= 0 && id < this.nslots; }
  // "5", "#5": factory sound #5; "U3": the slot of U3. null: no such number
  idOf(text) {
    const m = /^\s*([#uU]?)\s*(\d{1,3})\s*$/.exec(String(text)); if (!m) return null;
    const n = +m[2] - 1;
    if (/u/i.test(m[1])) return this.own?.slots[n] ?? null;
    return n >= 0 && n < (this.facts?.length ?? 0) ? FAC + n : null;
  }
  // a request whose argument `at` is a slot: the link sends SLOT_HI first for k >= 128 (one turn, so nothing comes between), the byte is k & 127. The reply echoes the byte as sent.
  sreq(cmd, args, timeout, at = 0) {
    const k = args[at];
    if (!(k >= 128)) return this.req(cmd, args, timeout);
    if (!this.wide) return Promise.reject(new UnitError(`This unit has no slot ${k + 1} (it has ${SLOTS_OLD}).`, 1));
    const a = args.slice(); a[at] = k & 127;
    return this.link.request([cmd, a], { timeout, hi: true });
  }
  get writable() { return !!this.info && this.compat === null; }   // compat: null = fine, else the reason the unit is read-only

  // ---- connect
  async connect() {
    this.info = parseInfo(await this.req(CMD.INFO, [], 2500));
    const i = this.info;
    if (i.pcount !== L.P_COUNT || i.gcount !== L.G_COUNT || i.pe0 !== L.P_E0 || i.nEng !== L.NENGINES) {
      this.compat = `This unit reports ${i.pcount} parameters (engine parameters from ${i.pe0}); this editor knows ${L.P_COUNT} (from ${L.P_E0}). Nothing is written.`;
    } else if (i.engines.some((n, k) => n !== L.ENG[k].name)) {
      this.compat = "This unit's engine list differs from the one this editor was built for. Nothing is written.";
    } else this.compat = null;
    this.ntrk = Math.min(i.ntrk || 2, 4);
    await this.req(CMD.WATCH, [7]);                  // (bit 2, item 159: the other part's values are pushed too; a unit without it answers 3)
    this.link.keepAlive?.(1000);
    if (this.numbered) this.own = parseOwn(await this.req(CMD.SOUNDS, [SND.OWN]));
    await this.readAll();
    this.startPoll();
    this.emit("connected", this);
  }
  async readAll() {
    const t = parseTrackQuery(await this.req(CMD.TRACK), this.ntrk);
    this.selected = Math.min(t.selected, 1);
    this.parts = [];
    for (let k = 0; k < 2; k++) {
      const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
      this.parts.push({ eng: d.eng, preset: d.preset, p: d.p, x: await this.readX(k), name: null });
    }
    this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g;
    await this.readBypass(); await this.readPlayed();
    this.emit("reload", { part: -1 });
  }
  async readPart(k) {
    const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
    this.parts[k] = { eng: d.eng, preset: d.preset, p: d.p, x: await this.readX(k), name: this.parts[k]?.name ?? null, slot: this.parts[k]?.slot ?? null, played: this.parts[k]?.played };   // (slot: the patch slot the editor loaded or stored, 0.2.25 layout round; null: not known; b24: the id the unit reports, readPlayed)
    await this.readBypass(); await this.readPlayed();
    this.emit("reload", { part: k });
  }
  // b24: which sound each part plays, as the unit's own screens name it (SOUNDS op 2). It is taken over when the unit's answer changes, so a file's sound the editor loaded keeps its own name
  async readPlayed() {
    if (!this.numbered) return;
    const r = parsePlayed(await this.req(CMD.SOUNDS, [SND.PARTS]));
    let ch = false;
    for (let k = 0; k < 2; k++) {
      const q = this.parts[k], id = r[k]?.kind === 1 ? FAC + r[k].n : r[k]?.kind === 2 ? this.own.slots[r[k].n] ?? null : null;
      if (!q || q.played === id) continue;
      const s = id == null ? null : await this.soundAt(id);
      q.played = id; q.slot = id; q.name = s?.name ?? null; q.fromUnit = false; ch = true;
    }
    if (ch) this.emit("played", {});
  }
  // the sound id has on the unit now; a saved one that is not as the list has it (saved on the unit): the list is read again. A sound saved over itself under a new name keeps its place, so the poll does not see it: Load from unit does
  async soundAt(id) {
    if (id >= FAC) return this.facts ? this.facts[id - FAC] : factoryRow(parseFactory(await this.req(CMD.SOUNDS, [SND.FACTORY, ...v14(id - FAC)])).sounds[0]);
    const s = parseUpList(await this.sreq(CMD.UP_LIST, [id, 1]), id).slots[0], was = this.slots?.[id];
    if (was && (!was.saved || was.name !== s.name || was.eng !== s.eng || was.cat !== s.cat)) await this.listSlots();
    return s;
  }
  // the part's extension slots (protocol scope 2, INFO tag 59): NX values through TRACK_PARAM's scope byte; a unit without the tag has none, the slots are their defaults (the FILTER tab's cards say so)
  async readX(part) {
    const x = xDefaults();
    if (this.info?.nx == null) return x;
    for (let k = 0; k < Math.min(NX, this.info.nx); k++) x[k] = parseXReply(await this.req(CMD.TRACK_PARAM, xReadArgs(part, k))).v;
    return x;
  }
  get hasX() { return this.info?.nx != null; }
  // item 159 (INFO 4F): the part's STORED Original (what a save stores), not the values at the MORPH fader the editor shows: the librarian's copy of a sound compares and writes these
  async readStored(part) { return parseTrackDump(await this.req(CMD.TRACK_DUMP, [part, 1]), L.P_COUNT).p; }
  async writeStored(part, id, v) { this.guard(); await this.req(CMD.TRACK_PARAM, [part, id, ...v14(v), 4]); }
  // BYPASS (a proposal, modbypass.js): two volatile masks of 11 bits (one per part: the modules and the part's effects) and one of 5 bits (the shared buses and master stages). The unit clears a part's mask when a
  // sound loads into it, and the shared one when any sound loads, so every read of a part reads them again.
  get hasBypass() { return !!this.info?.bypass; }
  async readBypass() {
    if (!this.hasBypass) { this.byp = [0, 0]; this.bypG = 0; return; }
    const a = await this.req(CMD.BYPASS, [0]);
    this.byp = [join7(a[1], a[2]), join7(a[3], a[4])]; this.bypG = a[5] & 127;
  }
  async writeBypass(part, mask) {
    this.guard();
    if (!this.hasBypass) throw new UnitError("This unit's firmware has no bypass yet.");
    const a = await this.req(CMD.BYPASS, [1, part, lo7(mask), hi7(mask)]);
    (this.byp ||= [0, 0])[part] = join7(a[2], a[3]);
    this.emit("bypass", { part });
  }
  async writeBypassGlobal(mask) {
    this.guard();
    if (!this.hasBypass) throw new UnitError("This unit's firmware has no bypass yet.");
    const a = await this.req(CMD.BYPASS, [2, mask & 127]);
    this.bypG = a[1] & 127;
    this.emit("bypass", { part: -1 });
  }
  bypassMask(part) { return this.byp?.[part] ?? 0; }
  async readGlobals() { this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g; this.emit("globals", {}); }
  disconnect() { clearInterval(this.pollTimer); this.link.close(); }

  // ---- following the unit
  push(cmd, a) {
    if (cmd === CMD.CHANGED) {                       // scope, id, v14 (the selected track, a global, or scope 2: an extension slot of the selected track)
      const v = rv14(a, 2);
      if (a[0] === 1) { this.g[a[1]] = v; this.emit("global", { id: a[1], v }); }
      else if (a[0] === 2) { if (this.parts[this.selected]) this.setX(this.selected, a[1], v, false); }
      else if (this.parts[this.selected]) this.set(this.selected, a[1], v, false);
    } else if (cmd === CMD.TRACK_CHANGED) {          // track, id, v14 [, scope 2: an extension slot] (item 159, WATCH bit 2)
      if (a[0] < 2) { if (a[4] === 2) this.setX(a[0], a[1], rv14(a, 2), false); else this.set(a[0], a[1], rv14(a, 2), false); }
    } else if (cmd === CMD.STEP_CHANGED) {            // index, track
      this.emit("step", { index: a[0], part: a[1] ?? this.selected });
    } else if (cmd === CMD.RELOAD) {                 // engine, preset, track
      const t = a[2] ?? this.selected;
      // 0.2.25 (owner: after a multi load on the unit only the selected part followed): the unit pushes RELOAD for its selected part only (editor.c
      // ed_poll), but a multi load, a selection change or a sound load may have changed both: both parts and the globals are read again
      if (t < 2) { const was = this.selected; this.selected = t; this.emit("selected", { part: t, was }); this.readBoth(true).catch((e) => this.emit("error", e)); }
    }
  }
  // both parts and the globals again (a load on the unit). byUnit: a part whose sound changed loses the name the editor gave it (the unit does not say which slot it plays)
  async readBoth(byUnit = false) {
    if (this.reading) { this.readAgain = true; return this.reading; }
    this.reading = (async () => {
      do {
        this.readAgain = false;
        for (let k = 0; k < 2; k++) {
          const eng0 = this.engChange?.[k] ?? 0, before = this.parts[k], was = before && { p: before.p.slice(), x: before.x?.slice() };   // (the values before the first request: the unit's pushes go on writing into before while it is read)
          const d = parseTrackDump(await this.req(CMD.TRACK_DUMP, [k]), L.P_COUNT);
          const x = await this.readX(k);
          const changed = !before || before.eng !== d.eng || before.preset !== d.preset || d.p.some((v, i) => i !== ID.P_LEVEL && i !== ID.P_PAN && i !== ID.P_MUTE && v !== before.p[i]) || x.some((v, i) => v !== before.x?.[i]);
          // a sound loaded on the unit: another engine or preset, or more than 6 values that are new and that nothing wrote into meanwhile (a value a push moved during the read is the MORPH's, not a load's)
          const own = eng0 % 2 === 1 || (this.engChange?.[k] ?? 0) !== eng0;
          const reloaded = byUnit && changed && !own && before && (before.eng !== d.eng || before.preset !== d.preset || d.p.filter((v, i) => v !== was.p[i] && before.p[i] === was.p[i]).length + x.filter((v, i) => v !== was.x?.[i] && before.x?.[i] === was.x?.[i]).length > 6);
          this.parts[k] = { eng: d.eng, preset: d.preset, p: d.p, x, name: reloaded ? null : before?.name ?? null, slot: reloaded ? null : before?.slot ?? null, played: reloaded ? undefined : before?.played, fromUnit: reloaded || (!changed && !!before?.fromUnit) };
          if (reloaded) this.emit("sound", { part: k });   // (a sound loaded on the unit itself)
          if (changed) this.emit("reload", { part: k });
        }
        this.g = parseDump(await this.req(CMD.DUMP), L.P_COUNT, L.G_COUNT).g; this.emit("globals", {});
        await this.readBypass(); this.emit("bypass", { part: -1 }); await this.readPlayed();
      } while (this.readAgain);
    })();
    try { await this.reading; } finally { this.reading = null; }
  }
  // 0.2.25: a light check every few seconds (TRACK query: the selected part, each part's engine and preset): a change the unit did not push is read
  startPoll(ms = 2500) {
    clearInterval(this.pollTimer);
    this.pollTimer = setInterval(async () => {
      if (this.polling || this.reading || [...this.sending.values()].some(Boolean) || (typeof document !== "undefined" && document.hidden)) return;
      this.polling = true;
      try {
        const t = parseTrackQuery(await this.req(CMD.TRACK, [], 1500), this.ntrk);
        const sel = Math.min(t.selected, 1), diff = sel !== this.selected || [0, 1].some((k) => t.tracks[k] && this.parts[k] && (t.tracks[k].eng !== this.parts[k].eng || t.tracks[k].preset !== this.parts[k].preset));
        if (diff) { const was = this.selected; this.selected = sel; this.emit("selected", { part: sel, was }); await this.readBoth(true); } else await this.readPlayed();   // (b24: a sound saved or deleted on the unit)
        if (this.menu) await this.pollSettings();          // the MENU / device settings (WIDTH, BASS MONO, COMP ... the MODULES switches) and now and then the globals
      } catch { /* the next poll */ } finally { this.polling = false; }
    }, ms);
    this.pollTimer.unref?.();                          // (node: the tests end without a disconnect)
  }
  // 0.2.25 (owner: a WIDTH or BASS MONO changed on the unit did not show in the editor): the unit pushes song.g[] changes (CHANGED) but the MENU / device settings (WIDTH, BASS MONO,
  // COMP, SIDECHAIN, the MODULES switches and the MENU rows) only answer MENU_DESC. Every poll reads the ids 28..42 and 47..49 (the panel's own settings: one small request each) and a turn of
  // the others (POLL_REST of the MENU rows), and every POLL_G polls the global dump (a push lost, a value changed by a load). A setting the user is writing now (a write queued or in flight),
  // or any poll while a pointer is held down in the editor (isBusy, set by app.js: a slider being dragged), is left alone: the next poll reads it.
  async pollSettings() {
    if (this.isBusy?.()) return;
    const mine = (key) => this.sending.get(key) || this.latest.has(key);
    const own = (m) => (m.id >= 28 && m.id <= 42) || m.id === 47 || m.id === 48 || m.id === 49, hot = this.menu.filter(own), rest = this.menu.filter((m) => !own(m));
    const n = Math.min(Unit.POLL_REST, rest.length), turn = [];
    for (let i = 0; i < n; i++) turn.push(rest[((this.pollRest ?? 0) + i) % rest.length]);
    this.pollRest = rest.length ? ((this.pollRest ?? 0) + n) % rest.length : 0;
    let ch = false;
    for (const m of [...hot, ...turn]) {
      if (mine(`m:${m.id}`)) continue;
      const f = parseMenu(await this.req(CMD.MENU_DESC, [m.index], 1500));
      if (f && f.value !== m.value && !mine(`m:${m.id}`) && !this.isBusy?.()) { m.value = f.value; ch = true; }
    }
    if (ch) this.emit("menu", this.menu);
    if (((this.pollG = (this.pollG ?? 0) + 1) % Unit.POLL_G) === 0) {
      const g = parseDump(await this.req(CMD.DUMP, [], 2500), L.P_COUNT, L.G_COUNT).g;
      for (let id = 0; id < g.length; id++) {
        if (g[id] === this.g[id] || mine(`g:${id}`) || this.isBusy?.()) continue;
        this.g[id] = g[id]; this.emit("global", { id, v: g[id], byUs: false });
      }
    }
  }
  set(part, id, v, byUs) {
    const p = this.parts[part]; if (!p) return;
    p.p[id] = v; this.emit("param", { part, id, v, byUs });
  }
  setX(part, k, v, byUs) {
    const p = this.parts[part]; if (!p) return;
    (p.x ||= xDefaults())[k] = v; this.emit("param", { part, id: k, scope: 2, v, byUs });
  }

  // ---- parameter writes: the latest value of a parameter goes out when the one before is answered (a dragged slider sends what it needs)
  writeParam(part, id, v) {
    this.guard();
    const d = descOf(this.parts[part], id); v = clampTo(d, Math.round(v));
    const old = this.parts[part].p[id];
    this.set(part, id, v, true);
    if (!this.sending.get(`p${part}:${id}`)) (this.sentVal ||= new Map()).set(`p${part}:${id}`, old);   // (the slew starts from the value the unit has now)
    this.queueWrite(`p${part}:${id}`, v, async (val) => {
      const a = await this.req(CMD.TRACK_PARAM, [part, id, ...v14(val)]);
      const got = rv14(a, 2); if (got !== val && !this.latest.has(`p${part}:${id}`)) this.set(part, id, got, true);
      if (id === ID.P_TWTYPE && !this.latest.has(`p${part}:${id}`)) await this.readTwin(part);   // (a TYPE change moves CUTOFF 2 and RES 2 on entering or leaving COMB: the unit pushes only for the selected part)
    }, { slew: slewOf(d) });
  }
  // an extension slot (protocol scope 2); LINK also converts CUTOFF 2 (twin_link_set), so CUTOFF 2 is read back
  writeX(part, k, v) {
    this.guard();
    if (!this.hasX) throw new UnitError("This unit's firmware has no extension values (INFO tag 59 is missing).");
    const d = xdescOf(this.parts[part], k); v = clampTo(d, Math.round(v));
    this.setX(part, k, v, true);
    this.queueWrite(`x${part}:${k}`, v, async (val) => {
      const r = parseXReply(await this.req(CMD.TRACK_PARAM, xWriteArgs(part, k, val)));
      if (r.v !== val && !this.latest.has(`x${part}:${k}`)) this.setX(part, k, r.v, true);
      if (k === X.X_LINK && !this.latest.has(`x${part}:${k}`)) await this.readTwin(part);
    });
  }
  async readTwin(part) {                              // CUTOFF 2 and RES 2 of a part (they change meaning with LINK and TYPE)
    for (const id of [ID.P_CUT2, ID.P_RES2]) { const a = await this.req(CMD.TRACK_PARAM, [part, id]); this.set(part, id, rv14(a, 2), true); }
  }
  writeGlobal(id, v) {
    this.guard();
    v = clampTo(L.GP[id], Math.round(v)); this.g[id] = v; this.emit("global", { id, v, byUs: true });
    this.queueWrite(`g:${id}`, v, async (val) => {
      const a = await this.req(CMD.SET, [1, id, ...v14(val)]);
      const got = rv14(a, 2); if (got !== val) { this.g[id] = got; this.emit("global", { id, v: got, byUs: true }); }
    });
  }
  // 0.2.25 (owner: the cutoff crackled when it was dragged in the editor): at most one write of a parameter every MIN_GAP ms (about 50 a second; the
  // last value always goes out), and a value with a slew (opt.slew: the largest step a write may take, the filter cutoffs) walks to its target in
  // steps of that size instead of jumping: a fast drag reaches the unit as a quick, even sweep
  queueWrite(key, v, send, opt = {}) {
    this.latest.set(key, v);
    if (opt.slew) (this.slew ||= new Map()).set(key, opt.slew);
    if (this.sending.get(key)) return;
    this.sending.set(key, true);
    const sent = (this.sentAt ||= new Map()), last = (this.sentVal ||= new Map());
    (async () => {
      try {
        while (this.latest.has(key)) {
          const gap = Unit.MIN_GAP - (Date.now() - (sent.get(key) ?? 0));
          if (gap > 0) await new Promise((r) => setTimeout(r, gap));
          let val = this.latest.get(key);
          const st = this.slew?.get(key), prev = last.get(key);
          if (st && prev != null && Math.abs(val - prev) > st) val = prev + Math.sign(val - prev) * st;   // (the target stays in latest: the loop goes on)
          else this.latest.delete(key);
          sent.set(key, Date.now()); last.set(key, val);
          await send(val);
        }
      } catch (e) { this.latest.delete(key); this.emit("error", e); }
      finally { this.sending.set(key, false); }
    })();
  }
  // every queued write is out (but: the caller's own hold, which it must not wait for)
  async idle(but = null) { while ([...this.sending].some(([k, v]) => v && k !== but)) await new Promise((r) => setTimeout(r, 5)); }
  // work of several requests that a sound load must not cut in two (a load waits in idle(), as it does for a queued write)
  async hold(key, fn) { this.sending.set(key, true); try { return await fn(); } finally { this.sending.set(key, false); } }
  guard() { if (!this.writable) throw new UnitError(this.compat || "Not connected"); }

  // ---- the selected part of the unit (what ALGORITHM does on the device)
  async select(part) {
    this.guard();
    if (this.selected === part) return;
    await this.idle();
    const a = await this.req(CMD.TRACK, [part]); this.selected = Math.min(parseTrackQuery(a, this.ntrk).selected, 1);
    this.emit("selected", { part: this.selected });
  }
  async setEngine(part, eng) {
    await this.select(part); await this.idle();
    const n = (this.engChange ||= [0, 0]);           // odd while the part's engine is being changed from here (readBoth: not a load on the unit)
    n[part]++;
    try {
      await this.req(CMD.SET, [1, ID.G_ENGSEL, ...v14(eng)]);
      await this.readPart(part);
    } finally { n[part]++; }
  }

  // INIT (the unit's MENU > AUDIO > INITIALIZE SOUND, ui.c init_sound): the engine's first sound with every common setting at its default, then KEY TRACKING at
  // its new-sound default. PRESET (engine, 0) is exactly the first half (ui.c apply_preset_to; the arp and the chord keys OFF); the steps and the mixer stay
  async initSound(part) {
    this.guard(); await this.select(part); await this.idle();
    const eng = L.ENG[this.parts[part].eng]?.name === "-" ? 0 : this.parts[part].eng;
    await this.req(CMD.PRESET, [eng, 0]);
    this.emit("sound", { part });                    // (another sound is in the part: what belongs to the one before, as its UNDO history, goes)
    await this.req(CMD.TRACK_PARAM, [part, ID.P_KTRK, ...v14(L.TP[ID.P_KTRK].def)]);
    await this.readPart(part);
    if (this.numbered) return;                       // (b24: the unit says which sound it is: the engine's first one)
    this.parts[part].name = null;
    this.parts[part].slot = null;
  }
  // FM6: the part's own voice, the 128-byte packed record (FM6_GET / FM6_PUT target 0, index = the part). A PUT is heard at once and makes SLOT OWN.
  async readFm6(part) {
    const a = await this.req(CMD.FM6_GET, [0, part], 2000);
    if (a[2]) throw new UnitError("The unit did not give the FM6 voice of this part.", a[2]);
    return a.slice(3, 3 + 128);
  }
  writeFm6(part, packed) {
    this.guard();
    this.queueWrite(`fm6:${part}`, Array.from(packed), (val) => this.putFm6(part, val));
  }
  // the same write for a caller that waits for it and is told when the unit does not take it (UNDO)
  async putFm6(part, packed) {
    this.guard();
    const a = await this.req(CMD.FM6_PUT, [0, part, ...Array.from(packed, (x) => x & 127)], 2000);
    if (a[2]) throw new UnitError("The unit refused the FM6 voice.", a[2]);
    const s = await this.req(CMD.TRACK_PARAM, [part, P_E0 + 7]);                   // SLOT is OWN now (or F n when it is a factory voice unchanged)
    this.set(part, P_E0 + 7, rv14(s, 2), false);
  }
  // the USER voices (FM6_GET / FM6_PUT target 3, index = the slot): with b12 an index >= 128 goes with SLOT_HI like any slot command
  async readFm6User(index) {
    const a = await this.sreq(CMD.FM6_GET, [3, index], 2000, 1);
    if (a[2]) throw new UnitError("The unit did not give that FM6 voice.", a[2]);
    return a.slice(3, 3 + 128);
  }
  async writeFm6User(index, packed) {
    this.guard();
    const a = await this.sreq(CMD.FM6_PUT, [3, index, ...Array.from(packed, (x) => x & 127)], 2000, 1);
    if (a[2]) throw new UnitError("The unit refused the FM6 voice.", a[2]);
  }

  // ---- patch slots (DUELL 0.2.17: ONE list of 128 slots, b12: 175, b18: 178, b22: 192; slot i is its saved record, or else the factory sound at browse position i, #NN = i + 1)
  async factoryNames(eng) {
    if (this.names.has(eng)) return this.names.get(eng);
    const n = parseNames(await this.req(CMD.NAMES, [eng])).names; this.names.set(eng, n); return n;
  }
  async loadFactory(part, eng, idx) {                 // a factory sound by engine and index (the EDIT pages' sound list; the slots do not need it)
    await this.select(part); await this.idle();
    await this.req(CMD.PRESET, [eng, idx]);
    this.emit("sound", { part });
    await this.readPart(part);
  }
  // the 128 (b12: 175, b18: 178, b22: 192) slots: [{slot, eng, name, cat, saved}] (saved: it holds a saved record; false: it holds its factory sound)
  // b24: also the factory sounds in the order of their numbers (once; fresh: again, for the stars set on the unit) and the stars of the saved sounds; the page shows rows()
  async listSlots(onProgress, fresh = false) {
    const all = [];
    const n = this.nslots;
    if (this.numbered && (fresh || !this.facts)) {
      const f = [];
      for (let total = 1; f.length < total;) {
        const r = parseFactory(await this.req(CMD.SOUNDS, [SND.FACTORY, ...v14(f.length)])); total = r.total;
        if (!r.count) break;
        f.push(...r.sounds.map(factoryRow)); onProgress?.(f.length, total + n);
      }
      this.facts = f;
    }
    for (let s = 0; s < n; s += 16) {
      const r = parseUpList(await this.sreq(CMD.UP_LIST, [s, 16]), s);
      all.push(...r.slots); onProgress?.(Math.min(s + 16, n), n);
    }
    if (this.numbered) {                              // (a star of a slot is asked for 32 slots at a time, where a sound is saved)
      for (let s = 0; s < n; s += 32) {
        if (!all.slice(s, s + 32).some((x) => x.saved)) continue;
        const a = await this.req(CMD.FAV_GET, [...favAt(s), 32]);
        if (a[0] === 0) for (let i = 0; i < 32; i++) all[s + i].star = !!a[5 + i];
      }
    }
    this.slots = all.slice(0, n); this.emit("patches", this.slots); return this.slots;
  }
  // the star (the unit's FAVORITES) of a sound of the list: a factory sound's own, or a saved sound's
  async setStar(id, on) {
    this.guard();
    const s = this.at(id); if (!s || s.empty) throw new UnitError("There is no sound there.");
    const a = await this.req(CMD.FAV_SET, [...(id >= FAC ? [s.eng, ...v14(s.idx)] : favAt(id)), on ? 1 : 0], 4000);
    if (a.length < 5) throw new UnitError("The unit did not take the star.", a[0]);
    s.star = !!on; this.emit("patches", this.slots);
  }
  // a factory sound's values (UP_GET gives the saved sound where one has its slot)
  async factoryValues(id) {
    const v = parseValues(await this.req(CMD.SOUNDS, [SND.VALUES, ...v14(id - FAC)], 3000), L.P_COUNT);
    if (!v) throw new UnitError("The unit did not give that sound.");
    return v;
  }
  async loadSlot(part, slot) {                        // the slot's record, else its factory sound, into the part
    if (slot >= FAC) {                                // (b24: a factory sound of the list)
      if (!this.facts) await this.listSlots();
      const f = this.at(slot); if (!f) throw new UnitError("There is no such sound.");
      await this.loadFactory(part, f.eng, f.idx);
      Object.assign(this.parts[part], { slot, played: slot, name: f.name, fromUnit: false });
      return;
    }
    await this.select(part); await this.idle();
    const a = await this.sreq(CMD.UP_LOAD, [slot]);
    if (a[1] !== 0) throw new UnitError("That slot is not valid.", a[1]);
    this.emit("sound", { part });
    await this.readPart(part);
    this.parts[part].slot = slot;
    if (this.numbered) this.parts[part].played = slot;
  }
  // Saves the part's CURRENT sound over a slot (UP_STORE: the unit stores it itself, so End B and the arp block are kept; UP_PUT would drop them). What
  // the slot held is gone (a saved record, or nothing but its factory sound, which RESTORE brings back).
  async saveSlot(part, slot, name) { await this.storePart(part, slot, name); await this.listSlots(); await this.readPlayed(); }
  // b24: factory sound `id` as a sound of the player's own, whole: the unit loads it into the part and saves it there itself, as its own SAVE does. (SOUNDS op 3 and UP_PUT carry the P_COUNT
  // values only: without the extension values, End B and the arp, 114 of the 188 came out as another sound.) The part plays the copy afterwards; the caller reads the list again
  async keepFactory(part, id, slot, name) {
    this.guard();
    await this.loadSlot(part, id); await this.storePart(part, slot, name);
    Object.assign(this.parts[part], { name, played: slot });
  }
  async storePart(part, slot, name) {
    await this.select(part); await this.idle();
    const a = await this.sreq(CMD.UP_STORE, [slot, ...cstr(name)], 6000);
    if (a[1] === 1) throw new UnitError("The unit refused the name or the slot.", 1);
    if (a[1] === 2) throw new UnitError("The unit could not write: it could not stop playback in time, or the flash failed. Stop playback on the unit and try again.", 2);
    if (a[1] === 6) throw new UnitError(`STORE FULL: the unit's patch store holds all the patches it can (150 with TIDE b12, 126 before). ${this.numbered ? "Save over one of your sounds, or delete one first." : "Save over a used slot, or restore a saved patch first."}`, 6);
    if (a[1] !== 0) throw new UnitError(`The unit answered error ${a[1]}.`, a[1]);
    if (this.parts[part]) this.parts[part].slot = slot;
  }
  // RESTORE: the slot's saved record is removed and its factory sound is back (UP_ERASE; a slot that holds its factory sound already: rc 0, nothing written)
  async restoreSlot(slot) {
    this.guard();
    const a = await this.sreq(CMD.UP_ERASE, [slot], 6000);
    if (a[1] !== 0) throw new UnitError(`The unit could not ${this.numbered ? "delete the sound" : "restore the slot"} (playback could not be stopped, or a flash error).`, a[1]);
    await this.listSlots(); await this.readPlayed();
  }
  // RESTORE ALL: every slot that holds a saved record, one after the other (the unit does a power cut safe write for each)
  async restoreAll(onProgress) {
    this.guard();
    const todo = (this.slots || await this.listSlots()).filter((s) => s.saved).map((s) => s.slot);
    for (const [i, s] of todo.entries()) {
      const a = await this.sreq(CMD.UP_ERASE, [s], 6000);
      if (a[1] !== 0) { await this.listSlots(); throw new UnitError(this.numbered ? `The unit could not delete ${this.label(s)} (playback could not be stopped, or a flash error). ${i} of ${todo.length} are deleted; run it again.` : `The unit could not restore slot ${this.label(s)} (playback could not be stopped, or a flash error). The slots before it are restored; run it again.`, a[1]); }
      onProgress?.(i + 1, todo.length);
    }
    await this.listSlots(); await this.readPlayed();
    return todo.length;
  }

  // ---- multis
  async multiUsed() {
    const used = [];
    for (let s = 0; s < multiSlotsOf(this.info?.caps); s++) { const a = await this.req(CMD.PROJECT, [2, s]); used.push(!!a[2]); }
    this.multis = used; this.emit("multis", used); return used;
  }
  async loadMulti(slot) {
    this.guard(); await this.idle();
    await this.req(CMD.PROJECT, [0, slot], 4000);
    await this.readAll();
  }
  async saveMulti(slot) {
    this.guard(); await this.idle();
    let a;
    try { a = await this.req(CMD.PROJECT, [1, slot], 8000); }
    catch { throw new UnitError("The unit did not confirm the save. It refuses to save while playing; stop playback on the unit and check the multi there."); }
    if (!a[2]) throw new UnitError("The unit did not store the multi.");
    await this.multiUsed();
  }
  // the multi objects (BACKUP ids 13..20, and 42..46 with caps bit 6; a LIST stops playback on the unit): returns [name | null] x16 (x26 with caps bit 6; stored records only)
  async readMultiObjects() {
    const l = await this.req(BACKUP_CMD.LIST, [], 4000);
    if (l[0] !== 1 || l[1] !== 0) throw new UnitError(l[1] === 3 ? "The unit is playing. Stop playback on the unit first." : `The unit refused the list (error ${l[1]}).`, l[1]);
    const n = l[2], sizes = new Map();
    for (let i = 0; i < n; i++) sizes.set(l[3 + i * 11], bkR32(l, 3 + i * 11 + 1));
    const objs = [];
    const nObj = multiSlotsOf(this.info?.caps) / 2;
    for (let o = 0; o < nObj; o++) {
      const size = sizes.get(multiObjId(o)) ?? 0, b = new Uint8Array(size);
      for (let off = 0; off < size; off += 256) {
        const c = Math.min(256, size - off), a = await this.req(BACKUP_CMD.GET, [multiObjId(o), ...bkU32(off), c & 127, c >> 7], 2500);
        if (a[1]) throw new UnitError(`The unit refused to read the multis (error ${a[1]}).`, a[1]);
        b.set(bkUnpack(a.slice(9), c), off);
      }
      objs.push(b);
    }
    this.multiObjs = objs;
    const names = Array(nObj * 2).fill(null);
    objs.forEach((b, o) => { if (b.length >= 8) for (let h = 0, at = 8; h < 2; at += b[4 + 2 * h] | b[5 + 2 * h] << 8, h++) { const len = b[4 + 2 * h] | b[5 + 2 * h] << 8; if (len) names[2 * o + h] = text(b, at + 8, 12); } });
    this.multiNames = names; this.emit("multinames", names); return names;
  }
  // rename a STORED multi: the object is read back, the name bytes changed and the object written (the partner multi's record is copied unchanged)
  async renameMulti(slot, name) {
    this.guard(); await this.idle();
    if (!/^[ -~]{1,12}$/.test(name)) throw new UnitError("A name is 1 to 12 plain characters.");
    await this.readMultiObjects();
    const o = slot >> 1, b = this.multiObjs[o].slice(), h = slot & 1;
    const len = [b[4] | b[5] << 8, b[6] | b[7] << 8];
    if (b.length < 8 || !len[h]) throw new UnitError("This multi is not stored on the unit (a factory or empty slot): save it first, then rename it.");
    const at = 8 + (h ? len[0] : 0) + 8;
    for (let i = 0; i < 12; i++) b[at + i] = i < name.length ? name.charCodeAt(i) : 0;
    const put = async (args) => { const a = await this.req(BACKUP_CMD.PUT, args, 8000); if (a[2]) throw new UnitError(`The unit refused the write (error ${a[2]}).`, a[2]); };
    const id = multiObjId(o);
    await put([0, id, ...bkU32(b.length), ...bkU32(bkCrc(b))]);
    try {
      for (let off = 0; off < b.length; off += 256) await put([1, id, ...bkU32(off), ...bkPack(b.subarray(off, off + 256))]);
      await put([2, id]);
    } catch (e) { await this.req(BACKUP_CMD.PUT, [3, id]).catch(() => {}); throw e; }
    await this.readMultiObjects();
  }

  // ---- MENU settings and MIDI LEARN
  async readMenu() {
    const items = [];
    for (let i = 0; i < (this.info.menuCount ?? 0); i++) { const m = parseMenu(await this.req(CMD.MENU_DESC, [i])); if (m) items.push(m); }
    this.menu = items; this.emit("menu", items); return items;
  }
  async setMenu(id, v) {
    this.guard();
    const a = await this.req(CMD.MENU_SET, [id, ...v14(v)], 3000);
    if (a[0] === 1) throw new UnitError("The unit does not know that setting.", 1);
    const m = this.menu?.find((x) => x.id === id); if (m) m.value = rv14(a, 2);
    if (id === 0 && this.menu) this.emit("menu", this.menu);   // COLOR: the page's theme follows
    return rv14(a, 2);
  }
  async readLearn() { this.learn = this.info.learn ? parseLearn(await this.req(CMD.LEARN_GET)) : null; this.emit("learn", this.learn); return this.learn; }
  async learnClear(cc) {
    this.guard(); const a = await this.req(CMD.LEARN_SET, cc == null ? [2] : [1, cc], 4000);
    if (a[0] !== 0 && a[0] !== 3 && a[0] !== 4) throw new UnitError(`The unit refused (error ${a[0]}).`, a[0]);
    this.learn = parseLearn(a); this.emit("learn", this.learn);
  }
  // from: a row's {track, id} of now, when it keeps its number and changes where it goes. The unit refuses a number that moves something else (rc 6), the row's own old
  // destination too: force (a fifth byte) takes it, sent only while the reply's list shows the number still on that row
  async learnSet(cc, track, id, from = null) {
    this.guard(); let a = await this.req(CMD.LEARN_SET, [0, cc, track, id], 4000);
    if (a[0] === 6 && from && parseLearn(a).some((e) => e.cc === cc && e.track === from.track && e.id === from.id)) a = await this.req(CMD.LEARN_SET, [0, cc, track, id, 1], 4000);
    if (a[0] === 5) throw new UnitError("The learn map is full (16 entries): clear one first.", 5);
    if (a[0] === 1) throw new UnitError("The unit does not accept that CC (some are never learned: bank select, mod wheel, expression, pedal ...).", 1);
    this.learn = parseLearn(a); this.emit("learn", this.learn);
    if (a[0] === 6) throw new UnitError(`CC ${cc} already moves ${text(a, 66, 40) || "something else"}. Pick another CC number.`, 6);   // (the owner's name follows the 16 entries)
  }

  // ---- steps of a part (TRACK_STEP reaches any part)
  async readSteps(part, n) {
    const out = [];
    for (let i = 0; i < n; i++) out.push(parseStep(await this.req(CMD.TRACK_STEP, [part, i]), 1));
    return out;
  }
  async readStep(part, index) { return parseStep(await this.req(CMD.TRACK_STEP, [part, index]), 1); }
  // ---- the sequencer's parameter locks (MOTION, ops 3..11; INFO tag 4C). A row: { step 0..63, tid (the target id, see proto.js), v, lock (true: a LOCK, false: an AUTO event) }.
  // The records are shared by the tracks (max 128): the unit answers rc 2, "PARAMETER LOCKS FULL", when they are used.
  get hasLocks() { return !!this.info && this.info.locks != null; }
  async readLocks(part) {
    const op8 = this.info.motionMax > 64, r = parseMotion(await this.req(CMD.MOTION, [part, op8 ? 8 : 7]), op8, this.info.lockWide);
    return { rows: r.rows, max: r.max, on: r.on };
  }
  async putLock(part, step, tid, v, lock) {
    this.guard();
    if (tid >= 128 && !this.info.lockWide) throw new UnitError("This unit's firmware cannot lock that destination yet.");
    const a = await this.req(CMD.MOTION, motionSetArgs(part, step, tid, v, lock));
    if (a[1]) throw new UnitError(MOTION_ERR[a[1]] ?? "The unit refused this lock.", a[1]);
  }
  async deleteLock(part, step, tid) {
    this.guard();
    const a = await this.req(CMD.MOTION, motionDeleteArgs(part, step, tid));
    if (a[1]) throw new UnitError(MOTION_ERR[a[1]] ?? "The unit refused this lock.", a[1]);
  }
  async writeStep(part, index, s) {
    this.guard();
    const a = await this.req(CMD.TRACK_STEP, [part, index, ...stepBytes(s)]);
    return parseStep(a, 1);
  }
}
const factoryRow = (s) => ({ slot: FAC + s.n, fac: true, eng: s.eng, idx: s.idx, place: s.place, name: s.name, cat: s.cat, saved: false, star: s.star });
const favAt = (slot) => (slot < SLOTS_OLD ? [L.NENGINES, ...v14(slot)] : [13, ...v14(slot - SLOTS_OLD)]);   // a saved sound's star (favorites.c): row NENGINES for the slots 0..127, row 13 for those past them
const text = (b, from, n) => { let s = ""; for (let i = 0; i < n && b[from + i]; i++) s += String.fromCharCode(b[from + i]); return s; };
