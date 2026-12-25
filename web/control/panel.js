// SPDX-License-Identifier: MPL-2.0
// Pleroma on one page, live over USB: the installer's Controls tab, and under the emulator. The map in front, with a cursor
// you can drag, and every control beside it. The controls, their words and their places on the panel are the firmware's own
// (pl.js asks for them). Before an FM-1 is connected the page shows controls.json, the firmware's first scene.
// Nothing is kept on the FM-1 until Save.
// In the emulator's page window.pleromaEmu is the FM-1.
import { Pleroma, PAGES } from './pl.js';
import { askAll } from '../../base/web/fm1ports.js';

const SNAP = /*SNAP*/null;                                     // controls.json
const $ = (tag, props = {}, ...kids) => { const e = document.createElement(tag); for (const [k, v] of Object.entries(props)) k in e ? (e[k] = v) : e.setAttribute(k, v); e.append(...kids); return e; };
const S = (tag, props = {}, ...kids) => { const e = document.createElementNS('http://www.w3.org/2000/svg', tag); for (const [k, v] of Object.entries(props)) e.setAttribute(k, v); e.append(...kids); return e; };
const wait = ms => new Promise(r => setTimeout(r, ms));
const root = document.getElementById('plc');
const EMU = window.pleromaEmu ?? null;                         // { power(), send(bytes) }, and hear, alive set here
const T = EMU ? {
  connect: 'Turn on', off: 'It is off.', wait: 'Starting…', on: 'On', where: 'in this browser',
  saved: 'Saved. You can close this page.', kept: 'Kept. It is written once the sound stops: press Stop, and don’t close this page before it says Saved.' } : {
  connect: 'Connect', off: 'Not connected.', wait: 'Looking for the FM-1…', on: 'Connected', where: 'on the FM-1',
  saved: 'Saved. You can switch off.', kept: 'Kept. The FM-1 writes it once the sound stops: press Stop, and don’t switch off before it says Saved.' };
const STOPPED = 'The emulator stopped. Reload the page.';
const KNOB = ['', 'KNOB 1', 'KNOB 2', 'KNOB 3', 'KNOB 4', 'ALGORITHM', 'PRESETS'];
const LONG = { 'map.x': 'Dark to bright', 'map.y': 'Calm to noisy', pick: 'How grains are picked', move: 'The cursor by itself', 'loop.change': 'Loop change', 'map.pressure': 'Key pressure',
  'rhythm.step': 'Step length', level: 'Scene loudness', 'chords.type': 'Chord', 'settings.midi_channel': 'MIDI channel' };
const nice = c => LONG[c.key] ?? c.label.charAt(0) + c.label.slice(1).toLowerCase();
const ENGINES = [['FM', 'Metal, bells, bass'], ['Wavetable', 'The shapes you light below'], ['Pluck', 'Strings, wood, snares'], ['Noise', 'Breath, hiss, crunch'], ['Voice', 'Vowels']];
/* the cards: a title, its page's button, its controls */
const CARDS = [
  ['Movement', 2, ['move', 'move.speed', 'move.size']],
  ['Grains', 1, ['grain.stretch', 'loop.change', 'grain.clocks', 'map.pressure']],
  ['Fades', 12, ['fade.attack', 'fade.release', 'notes.velocity']],
  ['Rhythm', 3, ['rhythm', 'rhythm.tempo', 'rhythm.step', 'rhythm.swing']],
  ['Pattern', 4, ['euclid.steps', 'euclid.hits', 'euclid.rotate', 'euclid.accent']],
  ['Chords', 10, ['chords.progression', 'chords.each', 'chords.type', 'chords.voicing']],
  ['Your chords', 13, ['chords.length', ...Array.from({ length: 8 }, (_, n) => `chords.mine_${n + 1}`)]],
  ['Notes', 5, ['notes.key', 'notes.scale', 'notes.spread', 'notes.transpose']],
  ['Effects', 6, ['fx.drive', 'fx.crush', 'fx.echo', 'fx.space']],
  ['Levels and echo time', 11, ['fx.compress', 'fx.echo_time']],
  ['Settings', 9, SNAP.controls.filter(c => c.scope).map(c => c.key)]];
const FRONT = ['pick', 'map.x', 'map.y', 'grain.rate', 'map.scatter'];

let pl = null, link = null, access = null, live = false, spec = SNAP.controls, values = SNAP.values.slice(), lit = SNAP.lit.slice(), names = SNAP.names;
let chart = SNAP.map, waves = SNAP.waves, words = new Map(Object.entries(SNAP.texts)), byKey = new Map(spec.map(c => [c.key, c]));
let saved = { values: SNAP.values.slice(), lit: SNAP.lit.slice() }, st = null, cells = [], timer = 0, busy = false, beat = 0;
const waiting = new Map(), ui = {};                            // waiting: control -> newest value, until sent
let litWaiting = false;
const at = key => values[byKey.get(key).i];
const say = (t, bad) => { ui.status.keeping = false; ui.status.textContent = t; ui.status.classList.toggle('bad', !!bad); };
const reads = (c, v = values[c.i]) => (c.choices ? c.choices[v - c.lo] : words.get(c.key)?.[v - c.lo]) ?? String(v);
const placeOf = c => (c.scope ? `LINE ${c.knob}` : KNOB[c.knob] ?? '');
const wayTo = c => `On the FM-1: ${c.scope ? `press GLO, SELECT to line ${c.knob}, turn KNOB 1` : c.knob > 4 ? `the ${KNOB[c.knob]} knob` : `press ${PAGES[c.page][1]}, turn ${KNOB[c.knob]}`}`;

/* ---- undo: a step is one drag, one press, or a run of key presses on one control ---- */
let steps = [], held = 0, grips = 0;                           // held: the number of the drag under way, 0 if none
function remember(tag) {
  const now = performance.now(), last = steps[steps.length - 1];
  if (last && (held ? last.held === held : !last.held && last.tag === tag && now - last.t < 900)) { last.t = now; return; }
  steps.push({ values: values.slice(), lit: lit.slice(), tag, held, t: now });
  if (steps.length > 200) steps.shift();
}
function grip(e) {
  if (e.button) return;
  held = ++grips;
  const off = () => { held = 0; removeEventListener('pointerup', off); removeEventListener('pointercancel', off); };
  addEventListener('pointerup', off); addEventListener('pointercancel', off);
}
function undo() {
  const s = steps.pop();
  if (!s) return;
  for (const c of spec) if (s.values[c.i] !== values[c.i]) change(c, s.values[c.i]);
  if (s.lit.join() !== lit.join()) light(s.lit);
  say('Undone.');
  marks();
}

/* ---- sending: one message under way at a time, each control's newest value in the next ---- */
const open_ = () => live && !st?.comparing;
function put(list, tag) {                                       /* [[control, value] ..] by hand */
  const to = list.map(([c, v]) => [c, Math.min(c.hi, Math.max(c.lo, Math.round(v)))]).filter(([c, v]) => v !== values[c.i]);
  if (!open_() || !to.length) return;
  remember(tag ?? to[0][0].key);
  to.forEach(([c, v]) => change(c, v));
  marks();
}
function change(c, v) { values[c.i] = v; paint(c); if (live) { waiting.set(c, v); pump(); } }
function light(next) { lit = next.slice(); drawWaves(); if (live) { litWaiting = true; pump(); } }
async function pump() {
  if (busy || !live) return;
  busy = true;
  try {
    while (waiting.size || litWaiting) {
      if (waiting.size) {
        const list = [...waiting.entries()];
        waiting.clear();
        const got = await pl.set(list);
        list.forEach(([c], n) => { if (!waiting.has(c) && values[c.i] !== got[n]) { values[c.i] = got[n]; paint(c); } });
      }
      if (litWaiting) {
        litWaiting = false;
        const got = await pl.setLit(lit);
        if (!litWaiting && got.join() !== lit.join()) { lit = got.slice(); drawWaves(); }
      }
    }
  } catch (e) { lost(e); }
  busy = false;
}
const idle = async () => { for (let n = 0; (busy || waiting.size || litWaiting) && live && n < 100; n++) await wait(20); };

/* ---- a control: a slider with its value in words, buttons for up to four choices, a menu for more ---- */
let ids = 0;
const backButton = go => { const b = $('button', { type: 'button', className: 'plc-back', title: 'Back to the saved value' }, '↺'); b.onclick = go; return b; };
function control(key) {
  const c = byKey.get(key), id = `plc-${++ids}`, name = nice(c), back = backButton(() => put([[c, saved.values[c.i]]], `${key} back`));
  const ex = $('p', { className: 'plc-ex', id: `${id}-x` }), tag = $('span', { className: 'plc-at', title: wayTo(c) }, placeOf(c)), says = c.help.split('\n');
  const cell = { c, back };
  let row;
  if (c.choices && c.choices.length <= 4) {
    const radios = c.choices.map((t, n) => $('input', { type: 'radio', name: id, value: c.lo + n, id: `${id}-${n}`, onchange: () => put([[c, c.lo + n]]) }));
    row = $('div', { className: 'plc-c', role: 'radiogroup', 'aria-labelledby': `${id}-l`, 'aria-describedby': ex.id }, $('span', { className: 'plc-l', id: `${id}-l` }, name), tag, back,
      $('div', { className: 'plc-opts' }, ...radios.map((r, n) => $('span', {}, r, $('label', { htmlFor: r.id }, c.choices[n])))), ex);
    cell.show = v => radios.forEach(r => { r.checked = +r.value === v; });
    cell.focus = () => (radios.find(r => r.checked) ?? radios[0]).focus();
  } else if (c.choices) {
    const s = $('select', { id, 'aria-describedby': ex.id }, ...c.choices.map((t, n) => $('option', { value: c.lo + n }, t)));
    s.onchange = () => put([[c, +s.value]]);
    row = $('div', { className: 'plc-c' }, $('label', { className: 'plc-l', htmlFor: id }, name), tag, back, s, ex);
    cell.show = v => { s.value = v; };
    cell.focus = () => s.focus();
  } else {
    const r = $('input', { type: 'range', id, min: c.lo, max: c.hi, step: 1, 'aria-describedby': ex.id }), o = $('output', { htmlFor: id });
    r.onpointerdown = grip;
    r.oninput = () => put([[c, +r.value]]);
    row = $('div', { className: 'plc-c' }, $('label', { className: 'plc-l', htmlFor: id }, name), tag, back, o, r, ex);
    cell.show = v => { r.value = v; o.textContent = reads(c, v); r.setAttribute('aria-valuetext', o.textContent); r.style.setProperty('--at', `${(v - c.lo) / (c.hi - c.lo) * 100}%`); };
    cell.focus = () => r.focus();
  }
  const words_ = v => { const t = says[v - c.lo] && says.length > 1 ? says[v - c.lo].replace(/^[A-Z]+: /, '').replace(/^./, x => x.toUpperCase()) : says[0]; if (ex.textContent !== t) ex.textContent = t; };
  const show = cell.show; cell.show = v => { show(v); words_(v); };
  row.dataset.key = key;
  cells.push(cell);
  return row;
}

/* ---- the map: the FM-1's own picture, larger. Drag anywhere on it ---- */
const W = 510, H = 330, PX = 20, PY = 20, mx = x => PX + x * (W - 2 * PX) / 255, my = y => H - PY - y * (H - 2 * PY) / 255;
const SHAPE = [r => S('circle', { r }), r => S('rect', { x: -r, y: -r, width: 2 * r, height: 2 * r }), r => S('path', { d: `M0 ${-r * 1.2} L${r * 1.1} ${r} H${-r * 1.1} Z` }),
  r => S('path', { d: `M${-r} ${-r} L${r} ${r} M${r} ${-r} L${-r} ${r}` }), r => S('circle', { r })];
const mark = (e, r = 4) => { const m = SHAPE[e](r); m.setAttribute('class', `mk e${e}`); return m; };
let dots = [];
function buildMap() {
  dots = chart.map(([x, y, e]) => { const g = S('g', { class: 'dot', transform: `translate(${mx(x).toFixed(1)} ${my(y).toFixed(1)})` }, mark(e)); g.e = e; return g; });
  ui.ring = S('ellipse', { class: 'ring' }); ui.anchor = S('rect', { x: -4, y: -4, width: 8, height: 8, class: 'anchor' });
  ui.cross = S('g', { class: 'cross' }, S('path', { d: 'M-16 0 H16 M0 -16 V16' }));
  ui.svg = S('svg', { viewBox: `0 0 ${W} ${H}`, class: 'plc-map', 'aria-hidden': 'true' }, ...dots, ui.ring, ui.anchor, ui.cross,
    ...[['DARK', 8, H / 2, 'v'], ['BRIGHT', W - 4, H / 2, 'v'], ['CALM', W / 2, H - 4, ''], ['NOISY', W / 2, 13, '']].map(([t, x, y, v]) => S('text', { x, y, class: 'edge', 'text-anchor': 'middle', ...(v && { transform: `rotate(-90 ${x} ${y})` }) }, t)));
  const go = e => { const r = ui.svg.getBoundingClientRect(), x = (e.clientX - r.left) * W / r.width, y = (e.clientY - r.top) * H / r.height;
    put([[byKey.get('map.x'), (x - PX) * 255 / (W - 2 * PX)], [byKey.get('map.y'), (H - PY - y) * 255 / (H - 2 * PY)]], 'map'); };
  ui.svg.onpointerdown = e => { if (e.button || !open_()) return; e.preventDefault(); grip(e); ui.svg.setPointerCapture(e.pointerId); go(e); ui.svg.onpointermove = go; };
  ui.svg.onpointerup = ui.svg.onpointercancel = () => { ui.svg.onpointermove = null; };
  ui.mapbox.replaceChildren(ui.svg);
}
function cursor() {
  const moving = live && at('move'), x = mx(moving && st ? st.x : at('map.x')), y = my(moving && st ? st.y : at('map.y')), r = at('map.scatter'), smooth = at('pick') === 3;
  ui.cross.setAttribute('transform', `translate(${x} ${y})`);
  ui.anchor.setAttribute('transform', `translate(${mx(at('map.x'))} ${my(at('map.y'))})`); ui.anchor.style.display = moving ? '' : 'none';
  for (const [k, v] of [['cx', x], ['cy', y], ['rx', r * (W - 2 * PX) / 255], ['ry', r * (H - 2 * PY) / 255]]) ui.ring.setAttribute(k, v);
  ui.ring.style.display = smooth ? 'none' : '';
  const on = smooth ? 1 : at('engines');
  if (on !== cursor.on) { cursor.on = on; dots.forEach(d => d.classList.toggle('out', !(on >> d.e & 1))); }
}
function sparkle(hits) {                                        /* the grains just played */
  for (const h of new Set(hits)) { const d = dots[h]; if (!d) continue; d.classList.remove('hit'); void d.getBoundingClientRect(); d.classList.add('hit'); }
}

/* ---- the pattern, the engines, the wavetables ---- */
function drawSteps() {
  const mode = at('rhythm'), n = mode === 2 ? at('euclid.steps') : 16, k = at('euclid.hits'), ro = at('euclid.rotate');
  ui.steps.hidden = !mode;
  if (!mode) return;
  /* (as the firmware's: step s sounds when s * hits mod steps < hits) */
  ui.steps.replaceChildren(...Array.from({ length: n }, (_, i) => $('i', { className: mode === 1 || ((i + ro) % n) * k % n < k ? 'on' : '' })));
}
function buildEngines() {
  const c = byKey.get('engines');
  ui.engines = ENGINES.map(([name, what], e) => {
    const b = $('button', { type: 'button', className: 'plc-eng', onclick: () => { const v = at('engines') ^ (1 << e); v ? put([[c, v]], `engine ${e}`) : say('One engine must stay on. Turn another on first.', true); } },
      S('svg', { viewBox: '-8 -8 16 16', 'aria-hidden': 'true' }, mark(e, 5)), $('b', {}, name), $('span', {}, what));
    return b;
  });
  const back = backButton(() => put([[c, saved.values[c.i]]], 'engines back'));
  cells.push({ c, back, show: v => ui.engines.forEach((b, e) => b.setAttribute('aria-pressed', !!(v >> e & 1))), focus: () => ui.engines[0].focus() });
  return card('Engines', 7, [$('p', { className: 'plc-ex' }, 'Which kinds of sound the map plays. One must stay on.'), $('div', { className: 'plc-engs' }, ...ui.engines), control('level')], back);
}
function setWaves(next, tag) {
  if (!open_()) return;
  if (!next.some(Boolean)) return say('One wave must stay lit. Light another first.', true);
  remember(tag); light(next); marks();
}
function buildWaves() {
  ui.waves = [];
  const rows = Array.from({ length: 16 }, (_, f) => {
    const all = $('button', { type: 'button', className: 'plc-fam', title: 'Light or darken the whole family', onclick: () => { const on = lit.slice(f * 8, f * 8 + 8).every(Boolean); setWaves(lit.map((v, w) => (w >> 3 === f ? (on ? 0 : 1) : v)), `family ${f}`); } }, waves[f * 8].family.charAt(0) + waves[f * 8].family.slice(1).toLowerCase());
    ui.waves.push(...Array.from({ length: 8 }, (_, k) => { const w = f * 8 + k;
      return $('button', { type: 'button', className: 'plc-wave', 'aria-label': `${waves[w].family} ${k + 1}`, onclick: () => setWaves(lit.map((v, n) => (n === w ? 1 - v : v)), `wave ${w}`) },
        S('svg', { viewBox: '-1 -66 46 132', preserveAspectRatio: 'none', 'aria-hidden': 'true' }, S('polyline', { points: waves[w].points.map((v, x) => `${x * 2},${-v}`).join(' ') }))); }));
    return $('div', { className: 'plc-wrow' }, all, ...ui.waves.slice(f * 8, f * 8 + 8));
  });
  ui.litBack = backButton(() => setWaves(saved.lit, 'waves back'));
  ui.litCount = $('span', { className: 'plc-sub' });
  return card('Wavetables', 8, [$('p', { className: 'plc-ex' }, 'The Wavetable engine uses the lit ones. Press a picture, or a name for its whole family.'), ui.litCount, $('div', { className: 'plc-wavs' }, ...rows)], ui.litBack);
}
function drawWaves() {
  ui.waves.forEach((b, w) => b.setAttribute('aria-pressed', !!lit[w]));
  ui.litCount.textContent = `${lit.filter(Boolean).length} of 128 lit`;
}

/* ---- the page ---- */
const card = (title, page, kids, back) => $('section', { className: `plc-card p${page}` }, $('h2', {}, title, ' ', $('span', { className: 'plc-by', title: 'This page’s button on the FM-1' }, PAGES[page][1]), ...(back ? [back] : [])), ...kids);
function shell() {
  const plain = (text, onclick, props = {}) => $('button', { type: 'button', className: 'plain', onclick, ...props }, text);
  ui.status = $('p', { id: 'plc-status', role: 'status', 'aria-live': 'polite' });
  ui.where = $('p', { className: 'plc-where' });
  ui.connect = $('button', { type: 'button', onclick: connect }, T.connect);
  ui.slot = $('select', { id: 'plc-slot', 'aria-label': 'Scene' });
  ui.slot.onchange = () => load(+ui.slot.value);
  ui.play = plain('Play', () => act(() => pl.press('PLAY')), { title: 'It plays its last chord by itself. PLAY/STOP on the FM-1' });
  ui.deal = plain('New loop', () => act(() => pl.press('REC'), 'Eight new steps.'), { title: 'Eight new grains for the loop. REC on the FM-1' });
  ui.undo = plain('Undo', undo);
  ui.compare = plain('Compare', () => compare(), { 'aria-pressed': 'false', title: 'Hear the saved scene, then yours again. SEL + FX on the FM-1' });
  ui.init = plain('Start plain', async () => { if (st?.edited && !confirm('Start from a plain scene? The changes you haven’t saved are lost.')) return; await idle(); await act(() => pl.press('SAVE', true), 'A plain scene. Nothing is saved yet.'); steps = []; }, { title: 'A plain scene to build on. SEL + SAVE on the FM-1' });
  ui.saveOpen = plain('Save', () => { place(); ui.dialog.showModal(); });
  ui.panic = plain('Silence', () => act(() => pl.press('REC', true), 'Everything stopped.'), { title: 'SEL + REC on the FM-1' });
  ui.saveTo = $('select', { id: 'plc-to' }); ui.saveTo.onchange = place;
  ui.saveName = $('input', { type: 'text', id: 'plc-name', maxLength: 13, autocapitalize: 'characters', autocomplete: 'off' });
  ui.over = $('p', { className: 'plc-ex' });
  ui.dialog = $('dialog', { className: 'plc-dialog', 'aria-labelledby': 'plc-dt' }, $('form', { method: 'dialog', onsubmit: save },
    $('h2', { id: 'plc-dt' }, 'Save this scene'), $('label', { htmlFor: 'plc-to' }, 'Place'), ui.saveTo, $('label', { htmlFor: 'plc-name' }, 'Name'), ui.saveName, ui.over,
    $('div', { className: 'plc-row' }, $('button', { type: 'submit' }, 'Save'), plain('Cancel', () => ui.dialog.close()))));
  ui.mapbox = $('div', { className: 'plc-mapbox' });
  ui.front = $('div', { className: 'plc-front' });
  ui.cards = $('div', { className: 'plc-cards' });
  ui.wide = $('div', { className: 'plc-wide' }); ui.kinds = $('div', { className: 'plc-kinds' });
  ui.steps = $('div', { className: 'plc-steps', 'aria-hidden': 'true' });
  root.append($('h1', { className: 'plc-h' }, 'Controls'),
    $('div', { className: 'plc-bar' }, $('div', { className: 'plc-link' }, ui.connect, $('div', {}, ui.status, ui.where)), ui.slot,
      $('div', { className: 'plc-row' }, ui.play, ui.deal, ui.undo, ui.compare, ui.saveOpen, ui.init, ui.panic)),
    $('div', { className: 'plc-work' }, $('section', { className: 'plc-left', 'aria-label': 'The map' }, ui.mapbox, ui.front, ui.kinds), ui.cards), ui.wide, ui.dialog);
}
function slots() {
  ui.slot.replaceChildren(...names.map((n, i) => $('option', { value: i }, n)));
  ui.saveTo.replaceChildren(...names.slice(SNAP.factory).map((n, i) => $('option', { value: i }, n)));
}
function build() {
  byKey = new Map(spec.map(c => [c.key, c])); cells = []; cursor.on = -1;
  buildMap();
  ui.front.replaceChildren(...FRONT.map(control));
  ui.cards.replaceChildren(...CARDS.map(([t, p, keys]) => card(t, p, [...(p === 4 ? [ui.steps] : []), ...keys.map(control)])));
  ui.kinds.replaceChildren(buildEngines()); ui.wide.replaceChildren(buildWaves());
  slots(); if (!live) ui.slot.value = SNAP.slot;
  cells.forEach(e => e.show(values[e.c.i])); after(); drawWaves(); lock(); marks();
}
function after() { cursor(); drawSteps(); useful(); }
/* what does nothing just now is quieter, and says why in its place's title */
function useful() {
  const r = at('rhythm'), p = at('pick');
  const off = { 'grain.rate': r !== 0 || p === 3, 'rhythm.tempo': !r && !at('chords.progression') && !(at('fx.echo') && at('fx.echo_time')), 'fx.echo_time': !at('fx.echo'), 'chords.each': !at('chords.progression'), 'chords.type': !at('chords.progression'), 'chords.voicing': !at('chords.progression'), 'notes.key': !!at('chords.progression') || !at('notes.scale'), 'rhythm.step': !r, 'rhythm.swing': !r, 'euclid.steps': r !== 2, 'euclid.hits': r !== 2, 'euclid.rotate': r !== 2, 'euclid.accent': !r,
    'move.speed': !at('move'), 'move.size': !at('move'), 'loop.change': p !== 0, 'map.scatter': p === 3, 'grain.stretch': p === 3 };
  for (const [k, v] of Object.entries(off)) root.querySelector(`[data-key="${k}"]`)?.classList.toggle('unused', v);
  const mine = at('chords.progression') === byKey.get('chords.progression').hi, card = root.querySelector('.plc-card.p13');       /* (MINE: the last) */
  if (card) card.hidden = !mine;
  if (mine) for (let n = 1; n <= 8; n++) { const row = root.querySelector(`[data-key="chords.mine_${n}"]`); if (row) row.hidden = n > at('chords.length'); }
}
function paint(c) { for (const e of cells) if (e.c === c) e.show(values[c.i]); after(); }
function marks() {
  for (const e of cells) {
    const on = open_() && saved.values[e.c.i] !== values[e.c.i] && !e.c.scope;
    if (!on && document.activeElement === e.back) e.focus();
    e.back.hidden = !on;
    if (on) e.back.setAttribute('aria-label', e.c.key === 'engines' ? 'Engines: back to the saved ones' : `${nice(e.c)}: back to ${reads(e.c, saved.values[e.c.i])}`);
  }
  ui.litBack.hidden = !open_() || saved.lit.join() === lit.join(); ui.litBack.setAttribute('aria-label', 'Wavetables: back to the saved ones');
  ui.undo.disabled = !open_() || !steps.length;
  ui.compare.disabled = !live || !(st?.edited || st?.comparing);
}
function lock() {
  const a = !open_();
  root.classList.toggle('offline', !live); root.classList.toggle('locked', a);
  for (const box of [ui.front, ui.cards]) box.querySelectorAll('input, select').forEach(e => { e.disabled = a; });
  for (const box of [ui.wide, ui.kinds]) box.querySelectorAll('button, input').forEach(e => { e.disabled = a; });
  for (const e of [ui.slot, ui.play, ui.deal, ui.saveOpen, ui.init, ui.panic]) e.disabled = !live;
}

async function act(f, note) {
  if (!live) return;
  try { await f(); if (note) say(note); beat = 0; follow(); } catch (e) { pl.lost ? lost(e) : say(e.message, true); }
}
async function load(i) {
  if ((st?.edited || st?.comparing) && !confirm('The scene has changes that aren’t saved. Load another one and lose them?')) { ui.slot.value = st.slot; return; }
  await idle();
  await act(async () => { await pl.load(i); steps = []; }, `Loaded ${names[i]}.`);
}
async function compare() { await idle(); await act(() => pl.press('FX', true), st?.comparing ? 'Yours again.' : 'This is the saved scene. Press again for yours.'); }
function place() { ui.over.textContent = `This replaces ${names[SNAP.factory + +ui.saveTo.value]} ${T.where}.`; ui.saveName.placeholder = st?.name ?? 'As it is'; }
async function save(e) {
  e.preventDefault();
  const i = +ui.saveTo.value, name = ui.saveName.value.trim();
  ui.dialog.close();
  await idle();
  await act(() => pl.save(i, name), T.kept);
  ui.status.keeping = live && ui.status.textContent === T.kept;
  if (live) try { names = await pl.names(); slots(); } catch (x) { lost(x); }
}

/* ---- following the FM-1: its cursor and grains quickly, every value turned on its panel a few times a second ---- */
let before_ = '';
async function follow() {
  clearTimeout(timer);
  if (!live) return;
  if (!document.hidden && !root.hidden) {
    try {
      st = await pl.state();
      const now = [st.slot, st.comparing].join();
      if (now !== before_ || beat % 4 === 0) {
        if (before_ && before_.split(',')[0] !== String(st.slot)) steps = [];
        saved = await pl.saved();
        if (!waiting.size && !litWaiting && !busy && !held) {
          await pl.read();
          if (!waiting.size && !litWaiting && !busy && !held) {
            const old = values; values = pl.values.slice();
            spec.forEach(c => { if (old[c.i] !== values[c.i]) paint(c); });
            if (pl.lit.join() !== lit.join()) { lit = pl.lit.slice(); drawWaves(); }
          }
        }
        if (now !== before_) { before_ = now; lock(); }
        marks();
      }
      beat++;
      shown();
    } catch (e) { return lost(e); }
  }
  clearTimeout(timer);
  timer = setTimeout(follow, 110);
}
function shown() {
  if (document.activeElement !== ui.slot) ui.slot.value = st.slot;
  ui.play.textContent = st.playing ? 'Stop' : 'Play'; ui.play.classList.toggle('going', st.playing);
  ui.compare.textContent = st.comparing ? 'Back to yours' : 'Compare'; ui.compare.setAttribute('aria-pressed', st.comparing);
  if (ui.status.keeping && !st.unwritten) say(T.saved);         /* (it says so once every byte is written) */
  ui.where.textContent = [st.comparing ? 'PLAYING THE SAVED SCENE' : st.edited ? 'EDITED' : '', `${PAGES[st.page]?.[0] ?? ''} page`, `${st.notes} note${st.notes === 1 ? '' : 's'}`, st.unwritten ? 'waiting to save' : ''].filter(Boolean).join(' · ');
  cursor(); sparkle(st.hits);
}

class PortLink {
  constructor(p) { this.p = p; this.onmessage = null; this.hear = e => this.onmessage && this.onmessage(e.data); p.input.addEventListener('midimessage', this.hear); }
  send(b) { this.p.output.send(b); }
  close() { this.p.input.removeEventListener('midimessage', this.hear); }
}
class EmuLink {
  constructor() { this.onmessage = null; EMU.hear = d => this.onmessage && this.onmessage(d); }
  send(b) { EMU.send(b); }
  close() { EMU.hear = null; }
}
let trying = false, was = false;
async function connect() {
  if (trying || live) return;
  if (!EMU && !navigator.requestMIDIAccess) return say('This browser can’t reach USB MIDI. Open this page in Chrome or Edge on a computer.', true);
  trying = true; ui.connect.disabled = true; say(T.wait);
  try {
    if (EMU) await EMU.power();
    else if (!access) {
      try { access = await navigator.requestMIDIAccess({ sysex: true }); } catch (_) { throw new Error('MIDI wasn’t allowed. Allow it in the site settings, beside the address, and press Connect again.'); }
      access.addEventListener('statechange', changed);
    }
    const found = EMU ? [EMU] : await askAll(access);
    if (!found.length) throw new Error('No FM-1 found. Plug it in by USB, switch it on, and press Connect again.');
    say('Reading its controls…');
    let why = '';
    pl = null;
    for (const p of found) {
      link = EMU ? new EmuLink() : new PortLink(p);
      try { pl = await new Pleroma(link).open(1500); break; } catch (e) {
        link.close(); pl = null;
        why = EMU ? STOPPED : /did not answer/.test(e.message) ? `This FM-1 runs ${p.firmware}, which can’t be controlled from here. Install Pleroma 0.2 or later on the Install tab.` : e.message;
      }
    }
    if (!pl) throw new Error(why);
    spec = pl.controls; values = pl.values.slice(); lit = pl.lit.slice(); names = await pl.names(); saved = await pl.saved();
    if (pl.version.toUpperCase() !== SNAP.version.toUpperCase()) {   /* another build: its own words and pictures */
      words = new Map();
      for (const c of spec) if (!c.choices && c.key !== 'engines') words.set(c.key, await pl.texts(c));
      chart = await pl.map(); waves = await pl.waves();
    }
    st = await pl.state();
    live = true; waiting.clear(); litWaiting = busy = false; held = 0; steps = []; before_ = ''; beat = 0;
    build();
    was = true; ui.connect.hidden = true;
    say(`${T.on}: Pleroma ${pl.version.toLowerCase()}.`);
    follow();
  } catch (e) { say(e.message, true); }
  trying = false; ui.connect.disabled = false;
}
function lost(e) {
  if (!live) return;
  live = false; link.close(); clearTimeout(timer); waiting.clear(); litWaiting = false; steps = []; st = null; held = 0;
  if (ui.dialog.open) ui.dialog.close();
  ui.where.textContent = ''; ui.play.textContent = 'Play'; ui.play.classList.remove('going'); ui.compare.textContent = 'Compare'; ui.compare.setAttribute('aria-pressed', 'false');
  ui.connect.hidden = false; lock(); marks(); cursor();
  say(EMU ? STOPPED : `The FM-1 is gone${e && !/did not answer/.test(e.message) ? '' : ': it stopped answering'}. Plug it back in, or press Connect.`, true);
}
function changed() {
  if (live && link.p.output.state === 'disconnected') lost(new Error('unplugged'));
  else if (!live && !trying && was && !root.hidden) setTimeout(() => { if (!live) connect(); }, 1500);
}

/* ---- the installer's two tabs ---- */
const tabs = EMU ? [] : ['install', 'controls'].map(n => document.getElementById(`tab-${n}`));
function tab() {
  if (EMU) return;                                             /* always there, under the emulator */
  const on = /^#controls\b/.test(location.hash);
  document.body.classList.toggle('plc-on', on); root.hidden = !on;
  tabs.forEach((t, n) => { const sel = !!n === on; t.setAttribute('aria-selected', sel); t.tabIndex = sel ? 0 : -1; });
  if (on) follow();
  if (on && !live && navigator.permissions) navigator.permissions.query({ name: 'midi', sysex: true }).then(p => { if (p.state === 'granted') connect(); }, () => {});
}
tabs.forEach((t, n) => {
  t.onclick = () => { history.replaceState(null, '', n ? '#controls' : '#install'); tab(); };
  t.onkeydown = e => { if (e.key === 'ArrowRight' || e.key === 'ArrowLeft') { tabs[1 - n].click(); tabs[1 - n].focus(); } };
});
addEventListener('hashchange', tab);
addEventListener('pagehide', () => { if (live) link.close(); });
shell(); build();
say(`${T.off} This is ${names[SNAP.slot]}.`);
if (EMU) {
  /* however the emulator was turned on, the controls are live by themselves */
  let last = 0;
  EMU.alive = () => { const now = performance.now(); if (!live && !trying && now - last > 1500) { last = now; connect(); } };
}
tab();
