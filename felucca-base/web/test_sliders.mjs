// SPDX-License-Identifier: GPL-3.0-only
// DUELL 0.2.24 (owner: the ENV 2 / LFO 1 / LFO 2 -> CUTOFF depth sliders of MULTI FILTER could not be dragged). Headless Chrome drives /editor/?mock=1 and DRAGS EVERY
// slider of the editor with real mouse events: every tab of part 1 and of the global column, every visible <input type=range> (the relabelled depth cards included). A drag
// must land near its target (a control rebuilt mid-drag loses the pointer after the first move) and the simulated unit must receive exactly that parameter. Also: a bipolar
// slider (PAN, a depth, WIDTH) draws its fill from its zero point, a plain one from the left. Skipped (exit 0) when no Chrome is installed (CHROME=/path overrides).
//   node web/test_sliders.mjs      (use the emsdk node)
import http from "node:http";
import { readFile } from "node:fs/promises";
import { extname, join, normalize } from "node:path";
import { fileURLToPath } from "node:url";
import { launch, CHROME } from "./cdp.mjs";

if (!CHROME) { console.log("SKIP sliders: no Chrome found"); process.exit(0); }
let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(112)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const ROOT = fileURLToPath(new URL(".", import.meta.url));
const MIME = { ".js": "text/javascript", ".mjs": "text/javascript", ".json": "application/json", ".html": "text/html", ".css": "text/css", ".png": "image/png", ".svg": "image/svg+xml", ".ttf": "font/ttf", ".wav": "audio/wav" };
const server = http.createServer(async (req, res) => {
  try { let p = decodeURIComponent(new URL(req.url, "http://x").pathname); if (p.endsWith("/")) p += "index.html"; const f = normalize(join(ROOT, p)); if (!f.startsWith(ROOT)) throw new Error("outside");
    const b = await readFile(f); res.writeHead(200, { "content-type": MIME[extname(f)] || "application/octet-stream" }); res.end(b); } catch { res.writeHead(404); res.end("not found"); }
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const c = await launch();
const E = (x) => c.eval(x);
const idle = () => E("(async () => { await window.__app.unit.idle(); return true; })()");
const snap = () => E("JSON.stringify({ p: window.__app.mock.parts.map((q) => q.p), x: window.__app.mock.parts.map((q) => q.x), g: window.__app.mock.g, m: window.__app.mock.menu.map((x) => x[6]), lk: JSON.stringify(window.__app.mock.motion ?? []) })").then(JSON.parse);   // (lk: DUELL 1.1's PARAMETER LOCKS records, mockunit.js this.motion: the LOCKS tab's sliders edit those)
const changed = (a, b) => {
  const out = [];
  if (a.lk !== b.lk) out.push("a PARAMETER LOCKS record");
  for (let k = 0; k < 2; k++) a.p[k].forEach((v, i) => { if (v !== b.p[k][i]) out.push(`part ${k + 1} id ${i}`); });
  for (let k = 0; k < 2; k++) a.x[k].forEach((v, i) => { if (v !== b.x[k][i]) out.push(`part ${k + 1} extension slot ${i}`); });   // (cloud job I: SUB OSC, CYCLE ENV and the TWIN cards' slots)
  a.g.forEach((v, i) => { if (v !== b.g[i]) out.push(`global ${i}`); });
  a.m.forEach((v, i) => { if (v !== b.m[i]) out.push(`menu ${i}`); });
  return out;
};
// the visible sliders of column col (0 part 1, 2 the global one): their label, value, range and the thumb's track in page coordinates
const sliders = (col) => E(`JSON.stringify((() => {
  const column = document.querySelectorAll('.col')[${col}], out = [];
  for (const el of column.querySelectorAll('.cell input[type=range]')) {
    const cell = el.closest('.cell');
    if (!el.offsetParent || cell.classList.contains('gone') || el.disabled || el.closest('.ladding')) continue;   // (the LOCKS tab's add row: its STEP picks where a new lock goes and writes nothing)
    const r = el.getBoundingClientRect(), lab = cell.querySelector('.lab')?.textContent || '?', card = cell.closest('section')?.querySelector('h3')?.firstChild?.textContent?.trim() || '';
    const fill = cell.querySelector('.fill'), bip = !!cell.querySelector('.slider.bipolar');
    out.push({ lab, card, min: +el.min, max: +el.max, v: +el.value, x0: r.left + 6, x1: r.right - 6, y: r.top + r.height / 2, bip, fill: fill ? { left: fill.style.left, width: fill.style.width } : null });
  }
  return out;
})())`).then(JSON.parse);
const tabsOf = (col) => E(`JSON.stringify([...document.querySelectorAll('.col')[${col}].querySelectorAll('.tab')].map((b) => b.textContent))`).then(JSON.parse);
const clickTab = (col, name) => E(`(() => { const b = [...document.querySelectorAll('.col')[${col}].querySelectorAll('.tab')].find((x) => x.textContent === ${JSON.stringify(name)}); b.click(); return !!b; })()`);

await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=1`, 1920, 1080);
await c.until("!!window.__app && !!window.__app.unit && !!window.__app.mock", 15000);
await idle();
// part 1 on WHEEL: an engine with the multimode filter (ufilt 1), so MULTI FILTER shows the ENV 2 / LFO 1 / LFO 2 depth sliders (on ANALOG the routes drive its own filter: hidden there, as on the unit)
await E("(async () => { const u = window.__app.unit; const list = u.info.engines || []; const e = list.indexOf('WHEEL'); if (e >= 0 && u.parts[0].eng !== e) await u.setEngine(0, e); return true; })()");
await idle(); await c.sleep(100);
await E("(async () => { window.__app.unit.writeParam(0, 43, 1); await window.__app.unit.idle(); return true; })()");   // (cloud job I: the second filter on (LP), so TWIN FILTER, TWIN CUTOFF MOD and TWIN CHAIN are drawn and their sliders dragged)
await idle(); await c.sleep(100);
let total = 0, dragged = 0, bipolarSeen = 0, plainSeen = 0;
const broken = [];
for (const col of [0, 2]) {
  const tabs = (await tabsOf(col)).filter((t) => !["SEQ", "PATCHES", "MULTIS", "PATTERNS", "WAVETABLES"].includes(t));   // (no parameter sliders there)
  for (const tab of tabs) {
    await clickTab(col, tab); await idle(); await c.sleep(60);
    const list = await sliders(col);
    for (let si = 0; si < list.length; si++) {
      // 0.2.25: a column can be taller than the window (the GLOBAL tab with the MASTER cards): the slider is scrolled into view first, then measured again
      await E(`(() => { const all = [...document.querySelectorAll('.col')[${col}].querySelectorAll('.cell input[type=range]')].filter((el) => el.offsetParent && !el.closest('.cell').classList.contains('gone') && !el.disabled && !el.closest('.ladding')); all[${si}]?.scrollIntoView({ block: 'center' }); return true; })()`);
      await c.sleep(30);
      const s = (await sliders(col))[si] ?? list[si];
      if (s.max <= s.min) continue;
      total++;
      const span = s.max - s.min, width = s.x1 - s.x0;
      const tx = (v) => s.x0 + (v - s.min) / span * width;
      const target = s.v - s.min < span / 2 ? s.min + Math.round(span * 0.85) : s.min + Math.round(span * 0.15);   // the far side of the range: a long drag
      const before = await snap();
      await c.drag(tx(s.v), s.y, tx(target), s.y);
      await idle(); await c.sleep(40);
      const after = await snap(), diff = changed(before, after);
      const now = (await sliders(col)).filter((q) => q.lab === s.lab).sort((a, b) => Math.abs(a.x0 - s.x0) + Math.abs(a.y - s.y) - Math.abs(b.x0 - s.x0) - Math.abs(b.y - s.y))[0];   /* (by label, the nearest: a card's heading may appear after a late read, a body may be drawn again) */
      const landed = now && Math.abs(now.v - target) <= Math.max(2, span * 0.08);
      if (landed && diff.length >= 1) dragged++;
      else broken.push(`${tab} / ${s.card} / ${s.lab}: value ${s.v} -> ${now ? now.v : "?"} (target ${target}), unit changed [${diff.join(", ")}]`);
      // the fill: from the left (plain) or from the zero point (bipolar), as drawn after the drag
      if (now && now.fill) {
        const left = parseFloat(now.fill.left), w = parseFloat(now.fill.width), zero = s.min < 0 && s.max > 0 ? 0 : null;
        if (now.bip !== (s.min < 0 && s.max > 0)) broken.push(`${tab} / ${s.card} / ${s.lab}: range ${s.min}..${s.max} is drawn ${now.bip ? "from the centre" : "from the left"} (the centre fill is only for a range that goes below zero)`);
        if (now.bip) {
          bipolarSeen++;
          const z = zero ?? 0, lo = Math.min(now.v, z), hi = Math.max(now.v, z);
          if (Math.abs(left - (lo - s.min) / span * 100) > 1.5 || Math.abs(w - (hi - lo) / span * 100) > 1.5) broken.push(`${tab} / ${s.card} / ${s.lab}: bipolar fill left ${left} width ${w} for value ${now.v} (zero ${z})`);
        } else {
          plainSeen++;
          if (Math.abs(left) > 0.5 || Math.abs(w - (now.v - s.min) / span * 100) > 1.5) broken.push(`${tab} / ${s.card} / ${s.lab}: fill left ${left} width ${w} for value ${now.v}`);
        }
      }
      // back to where it was (so the hide rules of the other cards stay as the mock starts)
      if (col === 0) {
        const i = before.p[0].findIndex((v, k) => v !== after.p[0][k]);
        if (i >= 0) await E(`(async () => { window.__app.unit.writeParam(0, ${i}, ${before.p[0][i]}); return true; })()`).catch(() => {});
        const xi = before.x[0].findIndex((v, k) => v !== after.x[0][k]);
        if (xi >= 0) await E(`(async () => { window.__app.unit.writeX(0, ${xi}, ${before.x[0][xi]}); return true; })()`).catch(() => {});
      }
      await idle();
    }
  }
}
for (const b of broken) console.log("  broken: " + b);
ok(total > 60, `sliders: ${total} sliders found over the tabs of part 1 and the global column`);
ok(broken.length === 0, `sliders: every slider can be dragged with the mouse and reaches its target; the simulated unit receives the parameter (${dragged} of ${total} fine)`);
ok(bipolarSeen >= 8 && plainSeen >= 20, `sliders: the fill bar follows the value: ${bipolarSeen} bipolar ones from their zero point, ${plainSeen} plain ones from the left`);
{   // the depth cards of MULTI FILTER (the owner's broken ones) are among the dragged, under their own labels (cloud job I: on the FILTER tab)
  await clickTab(0, "FILTER"); await idle(); await c.sleep(100);
  const list = await sliders(0), labs = list.map((s) => s.lab);
  // (T0229: the cutoff amounts, owner 0b; DUELL 1.1, owner items 12, 23: inside the MULTI FILTER box, no MULTI CUTOFF MOD card)
  // (1.1 dropped the LFO 2 cutoff depth: no unit page has it; the knob number leads a label)
  const want = ["KEY TRACK", "FILTER ENV DEPTH", "LFO 1 DEPTH"], cm = list.map((s) => ({ ...s, lab: s.lab.replace(/^\d/, "") })).filter((s) => s.card === "MULTI FILTER" && want.includes(s.lab)).map((s) => s.lab);
  ok(want.join() === cm.join() && !list.some((s) => s.card === "MULTI CUTOFF MOD"), `sliders: MULTI FILTER (part 1 on PHASE) holds KEY TRACK, FILTER ENV DEPTH, LFO 1 DEPTH, all dragged above (${cm.join(", ")})`);
}
{   // T0227 (owner): the engine drop-down changes the engine at once (no dialog), one undo step puts it back; the ENGINE tab has ONE card of the engine's own controls
  await clickTab(0, "ENGINE"); await idle(); await c.sleep(100);
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, sel = window.__app.cols[0].engSel, list = u.info.engines || [];
    const was = u.parts[0].eng, to = list.indexOf('WAVE');
    sel.value = String(to); sel.dispatchEvent(new Event('change'));
    for (let i = 0; i < 100 && u.parts[0].eng !== to; i++) await new Promise((r) => setTimeout(r, 20));
    const dialog = !!document.querySelector('dialog[open]');
    await new Promise((r) => setTimeout(r, 200));
    const cards = [...document.querySelectorAll('.col')[0].querySelectorAll('.colbody section h3')].map((h) => h.firstChild?.textContent?.trim() || '').filter((t) => /^WAVE/.test(t));
    const changed = u.parts[0].eng === to;
    await app.doUndo(0);
    return JSON.stringify({ dialog, changed, cards, back: u.parts[0].eng === was });
  })()`));
  ok(r.changed && !r.dialog, `editor: the engine drop-down changes the engine at once, no dialog (${JSON.stringify(r)})`);
  ok(r.cards.length === 1 && r.cards[0] === "WAVETABLE", `editor: ONE card of the engine's own controls, titled WAVETABLE once (no engine prefix, no NOW PLAYING card) (${r.cards.join(" / ")})`);
  ok(r.back, "editor: one undo puts the engine back");
}
{   // UNDO goes with the sound: whatever comes into a part by the page's own controls takes that part's history along; the other part's stays
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, col = document.querySelectorAll('.col')[0], wait = (f) => new Promise(async (res) => { for (let i = 0; i < 150 && !f(); i++) await new Promise((r) => setTimeout(r, 20)); await u.idle(); await new Promise((r) => setTimeout(r, 100)); res(); });
    const mark = () => { app.undo.clear(); app.undo.record(0, 45, 1, 2); app.undo.record(1, 45, 1, 2); }, left = () => [app.undo.canUndo(0), app.undo.canUndo(1)].join();
    if (!u.slots) await u.listSlots();
    mark(); const was = u.parts[0].slot; col.querySelector('.step.next').click(); await wait(() => u.parts[0].slot !== was); const arrow = left();
    mark(); const to = u.rows()[9].slot, dt = new DataTransfer(); dt.setData('application/x-duell-slot', String(to)); col.dispatchEvent(new DragEvent('drop', { bubbles: true, cancelable: true, dataTransfer: dt })); await wait(() => u.parts[0].slot === to); const drop = left();
    return JSON.stringify({ arrow, drop });
  })()`));
  ok(r.arrow === "false,true", `editor: the patch arrow forgets that part's UNDO history, not the other part's (${r.arrow})`);
  ok(r.drop === "false,true", `editor: a sound dropped on the part too (${r.drop})`);
}
{   // UNDO of an FM6 voice byte with the voice editor closed: read, put back, written, and only then "Undone"; the part's own Undo button takes it
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, col = document.querySelectorAll('.col')[0], sleep = (ms) => new Promise((r) => setTimeout(r, ms));
    await u.setEngine(0, u.info.engines.indexOf('FM6')); app.opsOpen[0] = true; app.setPartTab(0, 'engine');
    for (let i = 0; i < 150 && !app.fm6[0]?.voice; i++) await sleep(20);
    const alg = async () => { const v = await u.readFm6(0); return v.join(); };
    app.undo.clear(); app.undo.record(0, 45, u.parts[0].p[45], u.parts[0].p[45] + 1);
    const before = await alg(), sel = col.querySelector('select[aria-label=Algorithm]');
    const turn = async () => { sel.value = String((+sel.value + 1) % 32); sel.dispatchEvent(new Event('change')); await u.idle(); };
    await turn(); const edited = await alg(); app.setPartTab(0, 'fx');
    const closed = !app.fm6[0];
    await app.doUndo(); await u.idle();
    const ctrlz = await alg(), left = app.undo.list.length;
    app.opsOpen[0] = true; app.setPartTab(0, 'engine'); for (let i = 0; i < 150 && !app.fm6[0]?.voice; i++) await sleep(20);
    const sel2 = col.querySelector('select[aria-label=Algorithm]'); sel2.value = String((+sel2.value + 1) % 32); sel2.dispatchEvent(new Event('change')); await u.idle(); app.setPartTab(0, 'fx');
    const btn = [...col.querySelectorAll('.colhead button')].find((b) => b.textContent === 'Undo'); app.refresh(); await sleep(100); btn.click(); await sleep(300); await u.idle();
    const button = await alg(), after = app.undo.list.map((e) => e.items[0].where).join();
    return JSON.stringify({ closed, edited: edited !== before, ctrlz: ctrlz === before, left, button: button === before, after });
  })()`));
  ok(r.closed && r.edited && r.ctrlz && r.left === 1, `editor: UNDO of an FM6 voice edit with the voice editor closed writes the voice back (${JSON.stringify(r)})`);
  ok(r.button && r.after === "0", `editor: the part's Undo button takes the FM6 voice edit, not an older one (${r.after})`);
}
{   // FM6 undos that overlap (a held Ctrl+Z with the editor closed): every byte goes back; a write the unit refuses is not reported as "Undone"
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, sleep = (ms) => new Promise((r) => setTimeout(r, ms));
    const { CMD } = await import('/editor/proto.js'), { FM6 } = await import('/editor/fm6voice.js');
    app.setPartTab(0, 'fx'); await u.idle(); app.undo.clear();
    const rd = async () => Array.from(FM6.unpack(await u.readFm6(0))), before = await rd(), edited = before.slice();
    for (const i of [83, 100, 115]) { edited[i] = before[i] ? before[i] - 1 : 1; app.undo.record('f0', i, before[i], edited[i]); }
    u.writeFm6(0, FM6.pack(edited)); await u.idle();
    u.link.delay = 20;
    await Promise.all([app.doUndo(), app.doUndo(), app.doUndo()]); await u.idle(); u.link.delay = 0;
    const after = await rd(), wrong = [83, 100, 115].filter((i) => after[i] !== before[i]).join();
    app.undo.record('f0', 100, before[100], before[100] + 1);
    const real = u.req.bind(u); u.req = async (c, a, t) => { const x = await real(c, a, t); if (c !== CMD.FM6_PUT) return x; const q = Array.from(x); q[2] = 1; return q; };
    await app.doUndo(); await sleep(50); u.req = real;
    return JSON.stringify({ wrong, refused: document.getElementById('msg').textContent });
  })()`));
  ok(r.wrong === "", `editor: three FM6 undos at once put every byte back (wrong: ${r.wrong})`);
  ok(/refused the FM6 voice/.test(r.refused), `editor: an FM6 undo the unit refuses says so, not "Undone" (${r.refused})`);
}
{   // a held Ctrl+Z over a SOURCE change and voice edits after it: the SOURCE (another voice) goes back last and no voice write lands on top of it
  for (const closed of [false, true]) {
    const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, m = app.mock, sleep = (ms) => new Promise((r) => setTimeout(r, ms)), col = document.querySelectorAll('.col')[0];
      const { P_E0 } = await import('/editor/layout.js'), SRC = P_E0 + 7;
      app.setPartTab(0, 'fx'); u.writeParam(0, SRC, 1); await u.idle(); app.opsOpen[0] = true; app.setPartTab(0, 'engine');
      for (let i = 0; i < 150 && !app.fm6[0]?.voice; i++) await sleep(20);
      const rd = async () => (await u.readFm6(0)).join(), before = await rd(), ev = (el, v, t) => { el.value = String(v); el.dispatchEvent(new Event(t, { bubbles: true })); };
      app.undo.clear();
      ev([...col.querySelectorAll('input[type=range]')].find((x) => x.getAttribute('aria-label') === 'SOURCE'), 4, 'input'); await u.idle(); await app.fm6[0].reload();
      const alg = col.querySelector('select[aria-label=Algorithm]'); ev(alg, (+alg.value + 1) % 32, 'change'); await u.idle();
      const op = col.querySelector('.opgrid section input[type=range]'); ev(op, +op.value > +op.min + 3 ? +op.value - 3 : +op.value + 3, 'input'); await u.idle();
      const n = app.undo.list.length; if (${closed}) app.setPartTab(0, 'fx');
      u.link.delay = 20; await Promise.all(Array.from({ length: n }, () => app.doUndo())); await u.idle(); u.link.delay = 0;
      return JSON.stringify({ n, source: m.parts[0].p[SRC], voice: (await rd()) === before });
    })()`));
    ok(r.n === 3 && r.source === 1 && r.voice, `editor: held Ctrl+Z puts SOURCE and voice back, voice editor ${closed ? "closed" : "open"} (${JSON.stringify(r)})`);
  }
}
{   // a sound loaded while an FM6 undo is on its way (editor closed: read, then write): the undo's voice does not land on the new sound
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, m = app.mock, sleep = (ms) => new Promise((r) => setTimeout(r, ms));
    const { CMD } = await import('/editor/proto.js');
    app.setPartTab(0, 'fx'); await u.idle(); app.undo.clear();
    const now = m.parts[0].fm6 ? Array.from(m.parts[0].fm6) : Array.from(await u.readFm6(0)), other = now.map((v, i) => (i < 100 ? 7 : v));
    app.undo.record('f0', 100, 1, 2);
    const real = m.request.bind(m); m.request = async (req, o) => { const x = await real(req, o); if (req[0] === CMD.PRESET) m.parts[0].fm6 = Uint8Array.from(other); return x; };
    u.link.delay = 20;
    const undone = app.doUndo(); await sleep(5); const load = u.loadFactory(0, u.info.engines.indexOf('FM6'), 1);
    await undone; await load; await u.idle();
    const intact = Array.from(m.parts[0].fm6).join() === other.join();
    // the same with another write still under way when the undo starts: which of the two waits wakes first depends on 5 ms timers, so ten times
    const { ID } = await import('/editor/layout.js'); let late = 0; u.link.delay = 2;
    for (let i = 0; i < 10; i++) {
      m.parts[0].fm6 = Uint8Array.from(now); app.undo.clear(); app.undo.record('f0', 100, 1, 2);
      u.writeParam(0, ID.P_FREEA, m.parts[0].p[ID.P_FREEA] > 500 ? 0 : 1000);
      const a = app.doUndo(); await sleep(3); const b = u.loadFactory(0, u.info.engines.indexOf('FM6'), 1);
      await a; await b; await u.idle(); if (Array.from(m.parts[0].fm6).join() !== other.join()) late++;
    }
    u.link.delay = 0; m.request = real;
    return JSON.stringify({ intact, late });
  })()`));
  ok(r.intact, `editor: a sound loaded while an FM6 undo is on its way keeps its own voice (${JSON.stringify(r)})`);
  ok(r.late === 0, `editor: and while the undo still waits for another write (${r.late} of 10 got the old voice)`);
}
{   // MIDI MAP: a refused number says who has it; a row changes its destination; a refused new number leaves the row
  const r = JSON.parse(await E(`(async () => { const app = window.__app, u = app.unit, sleep = (ms) => new Promise((r) => setTimeout(r, ms)), msg = () => document.getElementById('msg').textContent;
    app.setGlobalTab('midimap', true); await sleep(300);
    const box = () => document.querySelector('.mmcard'), add = () => box().querySelector('.mmadd'), row = () => box().querySelector('.mmrows .mmrow');
    const press = async () => { [...add().querySelectorAll('button')].find((b) => b.textContent === 'Assign').click(); await sleep(250); };
    const set = async (el, v) => { el.value = v; el.dispatchEvent(new Event('change')); await sleep(250); };
    await press(); const shipped = msg();
    add().querySelector('input').value = '20'; await press(); const first = JSON.stringify(u.learn);
    const ds = row().querySelectorAll('select')[1], next = ds.options[ds.selectedIndex + 1].value; await set(ds, next);
    const moved = u.learn.length === 1 && u.learn[0].cc === 20 && u.learn[0].id === +next, movedMsg = msg();
    await set(row().querySelector('input'), '74'); const kept = u.learn.length === 1 && u.learn[0].cc === 20, refused = msg(), shown = row().querySelector('input').value;
    add().querySelector('input').value = '20'; const pid = add().querySelectorAll('select')[1]; pid.value = [...pid.options].find((o) => +o.value !== u.learn[0].id).value; await press(); const owner = msg();
    return JSON.stringify({ shipped, moved, movedMsg, kept, refused, shown, owner });
  })()`));
  ok(/CC 74 already moves CUTOFF/.test(r.shipped), `editor: MIDI MAP: Assign of a number the unit uses says who has it (${r.shipped})`);
  ok(r.moved, `editor: MIDI MAP: a row changes its destination and keeps its number (${r.movedMsg})`);
  ok(r.kept && r.shown === "20" && /already moves CUTOFF/.test(r.refused), `editor: MIDI MAP: a refused new number leaves the assignment (${r.refused})`);
  ok(/CC 20 already moves PART 1 \S/.test(r.owner), `editor: MIDI MAP: a row's number is named as the page names it (${r.owner})`);
}
{   // the built-in multi's tooltip names the unit's own stored slots
  await c.open(`http://127.0.0.1:${server.address().port}/editor/?mock=u4`, 1920, 1080);
  await c.until("!!window.__app && !!window.__app.unit && !!window.__app.mock", 15000); await idle();
  await E("window.__app.setGlobalTab('multis', true); true"); await c.sleep(300);
  const t = await E("[...document.querySelectorAll('.mrow2')].map((r) => r.querySelector('button')?.closest('.mrow2').title).filter((t) => /read-only/.test(t)).length + ' | ' + ([...document.querySelectorAll('.mrow2 button')].map((b) => b.title).join(' ') + [...document.querySelectorAll('.mrow2')].map((r) => r.title).join(' ')).match(/M01 to M\\d\\d/g)?.join()");
  ok(/M01 to M26$/.test(t), `editor: a built-in multi's tooltip says to save into the unit's own slots (${t})`);
}
const errs = c.errors().filter((e) => !/favicon|"source":"network"/.test(JSON.stringify(e)));   /* (a missing favicon is no page error) */
for (const e of errs) console.log("  page error: " + String(JSON.stringify(e.params?.exceptionDetails?.exception?.description || e.params?.args?.map((a) => a.value) || e.params || e)).slice(0, 300));
ok(errs.length === 0, `sliders: no page errors (${errs.length})`);
await c.close();
server.close();
console.log(fails ? `\nSLIDER TESTS FAILED (${fails})` : "\nslider tests passed");
process.exit(fails ? 1 : 0);
