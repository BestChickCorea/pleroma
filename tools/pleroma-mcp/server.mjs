#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// Pleroma's assistant: a Model Context Protocol server (stdio, JSON-RPC, one message a line) that plays and shapes an
// M-VAVE FM-1 running Pleroma. Every change is heard at once; nothing is saved unless save_scene is called.
//   node server.mjs                    the FM-1 on USB
//   node server.mjs --sim app.wasm     the firmware itself in its place (app/build/emu/app.wasm)
//   node server.mjs --tools            the tools, as JSON
// The messages: web/control/pl.js (the Controls page's own) and app/remote.inc. Notes go as plain MIDI.
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { Pleroma, PAGES } from '../../web/control/pl.js';
import { REFERENCE } from './reference.mjs';

const VERSION = JSON.parse(readFileSync(new URL('./package.json', import.meta.url), 'utf8')).version;
const simAt = process.argv.indexOf('--sim');
const ENGINES = ['FM', 'WAVETABLE', 'PLUCK', 'NOISE', 'VOICE'];

/* ---- the FM-1 ---- */
let pl = null, changes = [];                                   // changes: for undo, the newest last
const wait = ms => (pl?.link.level ? (pl.link.run(ms), Promise.resolve()) : new Promise(r => setTimeout(r, ms)));
async function usbLinks() {
  let midi;
  try { const m = await import('@julusian/midi'); midi = m.default ?? m; } catch (e) { throw new Error(`USB MIDI isn't installed: run "npm install" in tools/pleroma-mcp (${e.message}).`); }
  const probe = K => { const p = new K(), n = Array.from({ length: p.getPortCount() }, (_, i) => p.getPortName(i)); p.destroy?.(); return n; };
  const ins = probe(midi.Input), outs = probe(midi.Output), bare = s => s.replace(/\s+\d+$/, '').toLowerCase();
  const like = s => /pleroma/i.test(s) ? 0 : /fm-?1|usb-?midi/i.test(s) ? 1 : 9;
  return ins.map((name, i) => ({ name, i, o: outs.indexOf(name) >= 0 ? outs.indexOf(name) : outs.findIndex(o => bare(o) === bare(name)) }))
    .filter(p => p.o >= 0 && like(p.name) < 9 && !/bluetooth/i.test(p.name)).sort((a, b) => like(a.name) - like(b.name))
    .map(p => () => {
      const input = new midi.Input(), output = new midi.Output();
      const link = { onmessage: null, send: d => output.sendMessage(d), midi: d => output.sendMessage(d), close() { try { input.closePort(); output.closePort(); input.destroy?.(); output.destroy?.(); } catch (_) { /* unplugged */ } } };
      input.ignoreTypes(false, true, true);
      input.on('message', (_, d) => { if (d[0] === 0xF0 && link.onmessage) link.onmessage(d); });
      input.openPort(p.i); output.openPort(p.o);
      return link;
    });
}
async function simLinks() {
  const { simLink } = await import('../sim.mjs');
  return [() => { const link = simLink(process.argv[simAt + 1]); link.midi = ([a, b, c]) => link.ex.web_midi_in(0, ((a >> 4) | (a << 8) | (b << 16) | (c << 24)) >>> 0); return link; }];
}
async function fm1() {
  if (pl && !pl.lost) { try { await pl.read(); return; } catch (_) { /* gone: look again */ } }
  if (pl) { pl.link.close(); pl = null; }
  changes = [];
  const links = simAt > 0 ? await simLinks() : await usbLinks();
  let why = '';
  for (const make of links) {
    let link = null;
    try { link = make(); const p = await new Pleroma(link).open(); p.readings = new Map(); pl = p; return; } catch (e) { why = e.message; link?.close(); }
  }
  throw new Error(links.length ? `An FM-1 is there, but Pleroma's controls didn't answer (${why}). It needs Pleroma 0.2 or later. On Windows only one program at a time can use its MIDI port, so close the installer page.`
    : 'No FM-1 running Pleroma found on USB. Is it plugged in and switched on? With no FM-1, the person can play it at https://bestchickcorea.github.io/pleroma/emu/, but this can\'t reach that page.');
}

/* ---- words ---- */
const sceneControls = () => pl.controls.filter(c => c.scope === 0);
async function words(c) {
  if (c.choices) return c.choices;
  if (!pl.readings.has(c.key)) pl.readings.set(c.key, await pl.texts(c));
  return pl.readings.get(c.key);
}
const engineNames = v => ENGINES.filter((_, e) => v >> e & 1).join(' ');
const reads = async (c, v = pl.get(c)) => (c.key === 'engines' ? engineNames(v) : (await words(c))[v - c.lo]);
const list = x => (Array.isArray(x) ? x : String(x).split(/[\s,+&]+/)).map(s => String(s).trim().toUpperCase()).filter(s => s && s !== 'AND');
/* other words for some of them */
const ALSO = { reverb: 'fx.space', room: 'fx.space', hall: 'fx.space', ambience: 'fx.space', delay: 'fx.echo', distortion: 'fx.drive', overdrive: 'fx.drive', saturation: 'fx.drive', bitcrush: 'fx.crush', bitcrusher: 'fx.crush', 'lo-fi': 'fx.crush',
  compression: 'fx.compress', compressor: 'fx.compress', volume: 'level', loudness: 'level', bpm: 'rhythm.tempo', brightness: 'map.x', cutoff: 'map.x', noisiness: 'map.y', density: 'grain.rate', length: 'grain.stretch', sustain: 'grain.stretch', 'fade in': 'fade.attack', 'fade out': 'fade.release', 'delay time': 'fx.echo_time',
  chords: 'chords.progression', 'chord progression': 'chords.progression', chord: 'chords.type', velocity: 'notes.velocity', root: 'notes.key' };
function find(k) {
  const said = String(k).trim().toLowerCase(), key = ALSO[said] ?? said, c = pl.byKey.get(key) ?? pl.controls.find(q => q.label.toLowerCase() === key || q.key.replace(/^.*\./, '') === key);
  if (c) return c;
  const w = key.split(/[^a-z0-9]+/).filter(x => x.length > 2), near = pl.controls.filter(q => w.some(x => `${q.key} ${q.label.toLowerCase()}`.includes(x))).map(q => q.key).slice(0, 8);
  throw new Error(`There is no "${k}".${near.length ? ` Did you mean ${near.join(', ')}?` : ' list_parameters has them all.'}`);
}
/* a value as a person might give it: what the screen shows (9/S, 45%, +12 ST, ORBIT), a number of that, or a percentage
 * of a control that has no unit */
async function valueOf(c, v) {
  if (c.key === 'engines') {
    const got = /^ALL$/i.test(String(v).trim()) ? ENGINES : list(v).map(s => ENGINES.find(e => e.startsWith(s.replace(/S$/, '')) || (s.startsWith('WAVE') && e === 'WAVETABLE')) ?? (() => { throw new Error(`"${s}" is no engine: ${ENGINES.join(', ')}, or ALL.`); })());
    const bits = got.reduce((b, e) => b | 1 << ENGINES.indexOf(e), 0);
    if (!bits) throw new Error('One engine must stay on.');
    return { value: bits };
  }
  const tidy = t => t.toUpperCase().replace(/\s+/g, ''), s = tidy(String(v === true ? 'ON' : v === false ? 'OFF' : v)), w = await words(c);
  let n = w.findIndex(t => tidy(t) === s);
  if (n < 0 && c.choices) { const some = w.map((t, i) => i).filter(i => tidy(w[i]).startsWith(s) || w[i].toUpperCase().split(' ').includes(s)); const one = some.length > 1 ? some.filter(i => !w[i].includes(' ')) : some; if (one.length === 1) n = one[0]; }
  if (n >= 0) return { value: c.lo + n };
  /* a time: milliseconds or seconds, the nearest there is */
  const ms = t => { const q = /^(\d*\.?\d+)(MS|MILLISECONDS?|S|SEC|SECONDS?)$/.exec(t); return q ? +q[1] * (q[2][0] === 'M' ? 1 : 1000) : /^(NONE|OFF|0)$/.test(t) ? 0 : NaN; };
  if (!c.choices && /\d(MS|S)$/.test(tidy(w[w.length - 1])) && !w[0].includes('/')) {
    const part = /^(\d*\.?\d+)%$/.exec(s);
    if (part) return { value: Math.round(c.lo + (c.hi - c.lo) * Math.min(100, +part[1]) / 100), end: +part[1] > 100 };
    if (Number.isNaN(ms(s))) throw new Error(`${c.key} is a time, ${w[0]} to ${w[w.length - 1]}: "300 ms" or "2 s".`);
    const times = w.map(t => ms(tidy(t))), want = ms(s);
    n = times.reduce((best, x, i) => (Math.abs(x - want) < Math.abs(times[best] - want) ? i : best), 0);
    return { value: c.lo + n, end: want > times[times.length - 1] || want < times[0] };
  }
  const m = /^([+-]?\d*\.?\d+)(%|\/S|BPM|ST|SEMITONES|CENTS|)$/.exec(s);
  if (c.choices || !m) throw new Error(`${c.key}: "${v}" is not one of its values (${c.choices ? c.choices.join(', ') : `${w[0]} to ${w[w.length - 1]}`}).`);
  const at = w.map(t => { const q = /^([+-]?\d*\.?\d+)/.exec(tidy(t)); return q ? +q[1] : NaN; }), pc = w.some(t => t.includes('%'));
  at.forEach((x, i) => { if (Number.isNaN(x)) at[i] = i > w.length / 2 ? (pc ? 100 : at[i - 1]) : 0; });        // (OFF, NONE, NATURAL, ALL; FULL)
  const want = m[2] === '%' && !pc ? at[0] + (at[at.length - 1] - at[0]) * +m[1] / 100 : +m[1];
  n = at.reduce((best, x, i) => (Math.abs(x - want) < Math.abs(at[best] - want) ? i : best), 0);
  return { value: c.lo + n, end: want > Math.max(...at) || want < Math.min(...at) };
}
const slotOf = x => {
  const s = String(x).trim().toUpperCase().match(/^([FU])\s*0*(\d+)$/), top = s && s[1] === 'F' ? pl.factory : pl.slots - pl.factory;
  if (!s || +s[2] < 1 || +s[2] > top) throw new Error(`"${x}" is no scene: F01 to F${pl.factory}, or U01 to U${pl.slots - pl.factory}.`);
  return (s[1] === 'U' ? pl.factory : 0) + +s[2] - 1;
};
const PC = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
const KINDS = { '': [0, 4, 7], M: [0, 4, 7], MAJ: [0, 4, 7], MAJOR: [0, 4, 7], m: [0, 3, 7], min: [0, 3, 7], minor: [0, 3, 7], '-': [0, 3, 7], 5: [0, 7, 12], 6: [0, 4, 7, 9], m6: [0, 3, 7, 9], 7: [0, 4, 7, 10], maj7: [0, 4, 7, 11], M7: [0, 4, 7, 11], m7: [0, 3, 7, 10], min7: [0, 3, 7, 10],
  sus2: [0, 2, 7], sus4: [0, 5, 7], sus: [0, 5, 7], dim: [0, 3, 6], dim7: [0, 3, 6, 9], m7b5: [0, 3, 6, 10], aug: [0, 4, 8], '+': [0, 4, 8], add9: [0, 4, 7, 14], madd9: [0, 3, 7, 14], 9: [0, 4, 10, 14], maj9: [0, 4, 11, 14], m9: [0, 3, 10, 14] };
const pitch = (s, octave) => { const m = /^([A-Ga-g])([#♯b♭]?)(-?\d)?$/.exec(s); if (!m) return null; return PC[m[1].toUpperCase()] + (/[#♯]/.test(m[2]) ? 1 : m[2] ? -1 : 0) + 12 * ((m[3] === undefined ? octave : +m[3]) + 1); };
function notesOf({ chord, notes, octave = 3 }) {
  let out;
  if (notes) out = notes.map(s => { const n = pitch(String(s).trim(), octave); if (n === null) throw new Error(`"${s}" is no note: C3, F#4, Bb2.`); return n; });
  else {
    const m = /^\s*([A-Ga-g][#♯b♭]?)\s*(.*?)\s*$/.exec(String(chord ?? '')), t = m?.[2].replace(/\s+/g, '');
    const kind = m && (KINDS[t] ?? KINDS[t.toLowerCase()] ?? KINDS[t.toUpperCase()]);
    if (!kind) throw new Error(`"${chord ?? ''}" is no chord this knows. Try Cm7, F# minor, D sus2, or give "notes" such as ["C3", "Eb3", "G3"].`);
    out = kind.map(k => pitch(m[1], octave) + k);
  }
  out = [...new Set(out)];
  if (out.length > 4) throw new Error('Pleroma holds four notes at most.');
  if (out.some(n => n < 12 || n > 108)) throw new Error('Notes from C0 to C8.');
  return out;
}
const NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'], noteName = n => NAMES[n % 12] + (Math.floor(n / 12) - 1);
function midi(status, note, vel) { const ch = pl.get('settings.midi_channel'); pl.link.midi([status | (ch ? ch - 1 : 0), note, vel]); }
const lower = s => s.charAt(0) + s.slice(1).toLowerCase();

/* ---- changing, so that it can be taken back ---- */
/* before: [[control, value] ..] as they were; lit: the waves as they were; slot: load it first */
const keep = (what, before, extra = {}) => { changes.push({ what, before, ...extra }); if (changes.length > 50) changes.shift(); };
const whole = async what => { const st = await pl.state(); keep(what, st.edited ? sceneControls().map(c => [c, pl.get(c)]) : [], { slot: st.slot, lit: st.edited ? pl.lit.slice() : null }); };
/* a change made while the saved scene plays for comparing goes to the person's own version, as on the FM-1 */
async function mine() { if ((await pl.state()).comparing) { await pl.press('FX', true); await pl.read(); } }
async function change(what, sets, tell = true) {
  await mine();
  const before = sets.map(([c]) => [c, pl.get(c)]), was = await Promise.all(before.map(([c, v]) => reads(c, v)));
  const got = await pl.set(sets);
  if (sets.some(([c]) => c.key === 'euclid.steps')) { before.push([pl.control('euclid.hits'), pl.get('euclid.hits')]); await pl.read(); }      // (fewer steps can lower the hits)
  keep(what, before);
  return tell ? Promise.all(sets.map(async ([c], i) => `${c.key}: ${was[i]} -> ${await reads(c, got[i])}`)) : got;
}
/* which chord progression runs, 0 none (Pleroma before 0.3 has none) */
const progression = () => (pl.byKey.has('chords.progression') ? pl.get('chords.progression') : 0);
const isMine = () => progression() === pl.control('chords.progression').hi;
/* what a control needs before it is heard */
function idle(c) {
  const r = pl.get('rhythm'), p = pl.get('pick'), g = progression(), need = {
    'grain.rate': (r !== 0 && 'rhythm FREE') || (p === 3 && 'pick other than SMOOTH'), 'rhythm.tempo': !r && !g && !(pl.get('fx.echo') && pl.byKey.has('fx.echo_time') && pl.get('fx.echo_time')) && 'rhythm GRID or EUCLID, a chord progression, or an fx.echo_time other than TAPE', 'fx.echo_time': !pl.get('fx.echo') && 'fx.echo above 0', 'chords.each': !g && 'a chords.progression', 'chords.type': !g && 'a chords.progression', 'chords.voicing': !g && 'a chords.progression', 'notes.key': (g && 'chords.progression OFF: with one, the lowest key held is the key') || (!pl.get('notes.scale') && 'a notes.scale'), 'rhythm.step': !r && 'rhythm GRID or EUCLID', 'rhythm.swing': !r && 'rhythm GRID or EUCLID', 'euclid.accent': !r && 'rhythm GRID or EUCLID',
    'euclid.steps': r !== 2 && 'rhythm EUCLID', 'euclid.hits': r !== 2 && 'rhythm EUCLID', 'euclid.rotate': r !== 2 && 'rhythm EUCLID', 'move.speed': !pl.get('move') && 'move ORBIT or WANDER', 'move.size': !pl.get('move') && 'move ORBIT or WANDER',
    'loop.change': p !== 0 && 'pick LOOP', 'map.scatter': p === 3 && 'pick other than SMOOTH', 'grain.stretch': p === 3 && 'pick other than SMOOTH' }[c.key];
  const own = /^chords\.(length|mine_)/.test(c.key) && (isMine() ? '' : 'chords.progression MINE');
  if (own) return `${c.key} isn't heard now: it needs ${own}.`;
  return need ? `${c.key} isn't heard now: it needs ${need}.` : '';
}
const place = (x, y) => `${x < 64 ? 'dark' : x < 108 ? 'fairly dark' : x < 148 ? 'neither dark nor bright' : x < 192 ? 'fairly bright' : 'bright'}, ${y < 64 ? 'calm' : y < 108 ? 'fairly calm' : y < 148 ? 'between calm and noisy' : y < 192 ? 'fairly noisy' : 'noisy'}`;
const families = async () => { pl.pictures ??= (await pl.waves()).filter((_, w) => !(w & 7)).map(w => w.family); return pl.pictures; };
const litSay = async () => { const f = await families(), on = f.map((n, i) => [n, pl.lit.slice(i * 8, i * 8 + 8).filter(Boolean).length]).filter(([, n]) => n); return on.length === 16 && on.every(([, n]) => n === 8) ? 'all 128' : on.map(([n, k]) => (k === 8 ? n : `${n} (${k} of 8)`)).join(', '); };
const statusText = async () => {
  const st = await pl.state(), names = await pl.names(), g = async k => reads(pl.control(k));
  return [`Pleroma ${pl.version.toLowerCase()}${pl.link.level ? ' (the firmware in the emulator, not an FM-1)' : ''}. Scene ${names[st.slot]}${st.comparing ? ', and the SAVED version is playing for comparing: the person\'s own is kept' : st.edited ? ', changed and not saved' : ''}.`,
    `${st.notes ? `${st.notes} note${st.notes > 1 ? 's' : ''} sounding${st.playing ? ', playing by itself' : st.latch ? ', latched' : ''}` : 'Silent: no note is held (play_chord starts it)'}. Cursor at ${pl.get('map.x')}, ${pl.get('map.y')} of 255: ${place(pl.get('map.x'), pl.get('map.y'))}${pl.get('move') ? `, moving by itself (${await g('move')}), now at ${st.x}, ${st.y}` : ''}.`,
    `Picking: ${await g('pick')}. Rhythm: ${await g('rhythm')}${pl.get('rhythm') ? ` at ${await g('rhythm.tempo')} BPM` : `, ${await g('grain.rate')}`}. Engines: ${await g('engines')}. Scale: ${pl.get('notes.scale') ? `${progression() ? '' : `${await g('notes.key')} `}${await g('notes.scale')}` : 'off'}.${progression() ? ` Chords: ${await g('chords.progression')}, ${(await g('chords.each')).toLowerCase()} each, in the key of the lowest note held.` : ''}`,
    `The FM-1 is ${st.cpu}% busy, on ${st.cores === 2 ? 'both cores' : 'one core'}. Its screen is on the ${PAGES[st.page]?.[0] ?? ''} page${st.saving ? ', with the save page open' : ''}.`,
    st.unwritten ? 'Something kept waits for silence before it is written: they shouldn\'t switch off yet.' : '', st.message ? `On its screen: ${st.message}` : ''].filter(Boolean).join('\n');
};

/* ---- the tools ---- */
const any = { anyOf: [{ type: 'string' }, { type: 'number' }, { type: 'boolean' }, { type: 'array', items: { type: 'string' } }] };
const pos = what => ({ type: 'number', minimum: 0, maximum: 255, description: what }), by = what => ({ type: 'number', minimum: -255, maximum: 255, description: what });
const TOOLS = [
  { name: 'fm1_status', title: 'What the FM-1 is doing', read: true, description: 'What Pleroma is doing now: the scene and whether it has unsaved changes, what sounds, where the cursor is, and how busy the FM-1 is.', props: {}, run: statusText },
  { name: 'describe_sound', title: 'The whole sound in words', read: true, description: 'Every control and its value now. What differs from the saved scene is marked. Read it before changing a sound.', props: {},
    async run() {
      const sv = await pl.saved(), names = await pl.names(), st = await pl.state(), out = [];
      for (const c of sceneControls()) out.push(`${c.key} = ${await reads(c)}${sv.values[c.i] !== pl.get(c) ? ` (saved: ${await reads(c, sv.values[c.i])})` : ''}${idle(c) ? ' (not heard now)' : ''}`);
      return `${names[st.slot]}${st.comparing ? ', the saved version playing' : ''}\n${out.join('\n')}\nwavetables lit: ${await litSay()}${sv.lit.join() !== pl.lit.join() ? ' (changed)' : ''}`;
    } },
  { name: 'list_parameters', title: 'Controls, ranges and choices', read: true, description: 'The controls set_parameters takes: name, value now, range or choices, what it does, and where it is on the FM-1. Give "search" for some of them.', props: { search: { type: 'string' } },
    async run({ search }) {
      const w = (search ?? '').toLowerCase(), hit = pl.controls.filter(c => !w || `${c.key} ${c.label} ${c.help}`.toLowerCase().includes(w));
      if (!hit.length) throw new Error(`Nothing matches "${search}". Without "search" it lists all ${pl.controls.length}.`);
      const K = ['', 'KNOB 1', 'KNOB 2', 'KNOB 3', 'KNOB 4', 'ALGORITHM', 'PRESETS'];
      return (await Promise.all(hit.map(async c => { const t = c.key === 'engines' ? null : await words(c);
        return `${c.key} = ${await reads(c)}; ${t ? (c.choices ? t.join(', ') : `${t[0]} to ${t[t.length - 1]}`) : `any of ${ENGINES.join(', ')}`}. ${c.help.replace(/\n/g, ' ') || 'Which kinds of sound the map plays.'} [${c.scope ? `GLO, line ${c.knob}` : c.knob > 4 ? K[c.knob] : `${PAGES[c.page][1]}, ${K[c.knob]}`}]`; }))).join('\n');
    } },
  { name: 'set_parameters', title: 'Change controls', description: 'Changes one or more controls, heard at once, as one step for undo. A chords.progression may also be steps of your own, such as "1-4-6-2". Values as the screen shows them: "20/S", "45%", "+12 ST", "EUCLID", "MAJ PENTA", 120, or for engines a list such as ["FM", "PLUCK"]. For a slow change of the cursor use move_on_map.',
    props: { changes: { type: 'array', minItems: 1, maxItems: 40, items: { type: 'object', properties: { name: { type: 'string', description: 'as in list_parameters, such as fx.echo' }, value: any }, required: ['name', 'value'] } } }, need: ['changes'],
    async run({ changes: list_ }) {
      const sets = [], notes = [];
      for (const { name, value } of list_) {
        /* a progression that isn't on the list becomes the person's own */
        const own = /^\s*[1-7]([-\s,]+[1-7]){0,7}\s*$/.test(String(value)) && find(name).key === 'chords.progression' && pl.byKey.has('chords.length') && String(value).match(/[1-7]/g);
        if (own && !(await words(find(name))).includes(own.join('-'))) {
          sets.push([pl.control('chords.length'), own.length], ...own.map((d, n) => [pl.control(`chords.mine_${n + 1}`), +d]), [pl.control('chords.progression'), pl.control('chords.progression').hi]);
          continue;
        } const c = find(name), v = await valueOf(c, value); sets.push([c, v.value]); if (v.end) notes.push(`${c.key} goes no further.`); }
      const said = await change(sets.map(([c]) => c.key).join(', '), sets);
      return [...said, ...new Set([...notes, ...sets.map(([c]) => idle(c)).filter(Boolean)])].join('\n');
    } },
  { name: 'move_on_map', title: 'Move the cursor over the map', description: 'Moves the cursor: the biggest change of sound there is. "to_*" goes to a place, "by_*" moves from here (darker is dark_bright down). Give "seconds" to glide there while it plays.',
    props: { to_dark_bright: pos('0 dark to 255 bright'), to_calm_noisy: pos('0 calm to 255 noisy'), by_dark_bright: by('minus for darker, plus for brighter'), by_calm_noisy: by('minus for calmer, plus for noisier'), seconds: { type: 'number', minimum: 0, maximum: 30, description: 'how long the glide takes (default 1)' } },
    async run({ to_dark_bright: tx, to_calm_noisy: ty, by_dark_bright: dx, by_calm_noisy: dy, seconds = 1 }) {
      if ([tx, ty, dx, dy].every(v => v === undefined)) throw new Error('Say where: to_dark_bright, to_calm_noisy, by_dark_bright or by_calm_noisy.');
      await mine();
      const X = pl.control('map.x'), Y = pl.control('map.y'), x0 = pl.get(X), y0 = pl.get(Y), end = v => Math.min(255, Math.max(0, Math.round(v)));
      const x1 = end(tx ?? x0 + (dx ?? 0)), y1 = end(ty ?? y0 + (dy ?? 0)), n = Math.max(1, Math.round(Math.min(30, Math.max(0, seconds)) * 20)), t0 = Date.now();
      keep('the cursor', [[X, x0], [Y, y0]]);
      for (let k = 1; k <= n; k++) { await pl.set([[X, x0 + (x1 - x0) * k / n], [Y, y0 + (y1 - y0) * k / n]]); if (k < n) await wait(Math.max(5, t0 + k * 50 - Date.now())); }
      return `The cursor went from ${x0}, ${y0} to ${x1}, ${y1}: ${place(x1, y1)}.${(await pl.state()).notes ? '' : ' Nothing is sounding: play_chord to hear it.'}`;
    } },
  { name: 'explore_map', title: 'What lies here on the map', read: true, description: 'The sounds in the circle around the cursor, or around another place, by kind. Changes nothing.', props: { dark_bright: pos('another place: 0 dark to 255 bright'), calm_noisy: pos('0 calm to 255 noisy') },
    async run({ dark_bright: x = pl.get('map.x'), calm_noisy: y = pl.get('map.y') }) {
      pl.chart ??= await pl.map();
      const r = pl.get('map.scatter'), on = pl.get('engines'), near = pl.chart.map(([a, b, e]) => ({ e, d: Math.hypot(a - x, b - y) })).sort((a, b) => a.d - b.d), live = near.filter(p => on >> p.e & 1), inside = live.filter(p => p.d <= r);
      const count = ps => ENGINES.map((n, e) => [n, ps.filter(p => p.e === e).length]).filter(([, k]) => k).map(([n, k]) => `${k} ${n}`).join(', ');
      return `At ${x}, ${y} (${place(x, y)}), scatter ${r}: ${inside.length ? `${inside.length} sounds in the circle: ${count(inside)}` : `none in the circle, so the nearest plays: ${ENGINES[live[0].e]}`}.\nThe nearest is ${ENGINES[live[0].e]}, ${Math.round(live[0].d)} away.${on === 31 ? '' : ` Switched off here: ${count(near.filter(p => p.d <= Math.max(r, 30) && !(on >> p.e & 1))) || 'nothing'}.`}`;
    } },
  { name: 'choose_waves', title: 'Choose wavetables by family', description: 'Which wavetables the WAVETABLE engine uses, by family of eight. "only" lights just these, "add" and "remove" change some. Families: CLASSIC, PULSE, ORGAN, VOCAL, CHANT, GLASS, WIRE, HOLLOW, STRING, REED, SYNC, PHASE, FOLD, TORN, CHIP, BITS, or ALL.',
    props: { only: { type: 'array', items: { type: 'string' } }, add: { type: 'array', items: { type: 'string' } }, remove: { type: 'array', items: { type: 'string' } } },
    async run({ only, add, remove }) {
      if (!only && !add && !remove) throw new Error('Give "only", "add" or "remove".');
      await mine();
      const f = await families(), was = pl.lit.slice(), next = only ? Array(128).fill(0) : was.slice();
      const mark = (names, v) => { for (const s of list(names)) { const at = s === 'ALL' ? f.map((_, i) => i) : [f.findIndex(n => n === s || n === `${s}S` || `${n}S` === s)]; if (at[0] < 0) throw new Error(`"${s}" is no family: ${f.join(', ')}, or ALL.`); at.forEach(i => next.fill(v, i * 8, i * 8 + 8)); } };
      if (only) mark(only, 1); if (add) mark(add, 1); if (remove) mark(remove, 0);
      if (!next.some(Boolean)) throw new Error('One wave must stay lit.');
      keep('the wavetables', [], { lit: was });
      await pl.setLit(next);
      return `Lit: ${await litSay()}.${pl.get('engines') & 2 ? '' : ' The WAVETABLE engine is off, so they aren\'t heard: add it to engines.'}`;
    } },
  { name: 'play_chord', title: 'Play a chord', description: 'Plays up to four notes for the person to hear: "chord" as Cm7, F# minor or D sus2, or "notes" as ["C3", "G3"]. With "hold" it goes on by itself until stop, or until they press PLAY/STOP. Otherwise for "seconds".',
    props: { chord: { type: 'string' }, notes: { type: 'array', minItems: 1, maxItems: 4, items: { type: 'string' } }, octave: { type: 'integer', minimum: 0, maximum: 6, description: 'the root\'s, where none is given (default 3)' }, seconds: { type: 'number', minimum: 0.2, maximum: 30, description: 'default 4' }, hold: { type: 'boolean' } },
    async run(a) {
      const ns = notesOf(a), said = ns.map(noteName).join(' '), st = await pl.state(), prog = progression();
      const follow = prog ? ` The progression ${await reads(pl.control('chords.progression'))} runs from ${noteName(Math.min(...ns))}, the lowest: the chords are its own.` : '';
      const goes = !a.hold && (st.playing || st.latch);         // (the FM-1 keeps what is played: a chord for some seconds can't end)
      if (a.hold || goes) {
        if (!st.playing && !goes) { await pl.press('PLAY'); await wait(40); }
        for (const n of ns) midi(0x90, n, 100);
        await wait(80);
        for (const n of ns) midi(0x80, n, 0);
        await wait(60);
        return `Playing ${said} by itself, until stop.${goes ? ` ${st.playing ? 'PLAY' : 'The latch'} was on already, so it doesn't end after ${a.seconds ?? 4} seconds.` : ''}${follow}${pl.get('notes.scale') && !prog ? ' The scale is on, so notes outside it move into it.' : ''}`;
      }
      const s = Math.min(30, Math.max(0.2, a.seconds ?? 4));
      for (const n of ns) midi(0x90, n, 100);
      try { await wait(s * 1000); } finally { for (const n of ns) midi(0x80, n, 0); }
      return `Played ${said} for ${s} seconds.${follow} Ask the person how it sounded: you can't hear it.`;
    } },
  { name: 'stop', title: 'Stop the sound', description: 'Lets go of everything: what plays by itself, latched and held notes. Everything falls silent.', props: {}, async run() { await pl.press('REC', true); await wait(50); return 'Silent.'; } },
  { name: 'new_loop', title: 'Deal a new loop', description: 'Eight new grains for LOOP. The old ones are gone: undo doesn\'t bring them back.', props: {}, async run() { await pl.press('REC'); return pl.get('pick') ? 'Dealt, but heard only with pick LOOP.' : 'Eight new steps.'; } },
  { name: 'compare', title: 'Hear the saved scene, or theirs', description: 'Plays the scene as it was saved, or the person\'s changed version again. Their changes are kept.', props: { hear: { type: 'string', enum: ['saved', 'edited'] } }, need: ['hear'],
    async run({ hear }) {
      if (hear !== 'saved' && hear !== 'edited') throw new Error('hear is "saved" or "edited".');
      const st = await pl.state();
      if (!st.edited && !st.comparing) return 'Nothing has been changed: they are the same.';
      if (st.comparing !== (hear === 'saved')) await pl.press('FX', true);
      return hear === 'saved' ? 'The saved scene plays now. compare with "edited" goes back to theirs.' : 'Their own version plays again.';
    } },
  { name: 'undo', title: 'Take back a change', description: 'Takes back the last change made here, then the one before it, up to 50. It knows only this helper\'s changes, not the FM-1\'s own knobs, and it can\'t take back a save.', props: {},
    async run() {
      const u = changes.pop();
      if (!u) return 'There is nothing of this helper\'s to take back.';
      await mine();
      if (u.slot !== undefined) { await pl.load(u.slot); await pl.read(); }
      if (u.before.length) await pl.set(u.before);
      if (u.lit) await pl.setLit(u.lit);
      return `Taken back: ${u.what}.${changes.length ? ` ${changes.length} more can be.` : ''}`;
    } },
  { name: 'start_plain', title: 'Start from a plain scene', description: 'A plain scene to build on. Nothing is saved, and undo goes back to what was there.', props: {},
    async run() { await mine(); await whole('starting plain'); await pl.press('SAVE', true); return 'A plain scene. Nothing is saved.'; } },
  { name: 'list_scenes', title: 'The scenes', read: true, description: 'F01 to F16 are built in, U01 to U16 the person\'s own.', props: {}, async run() { const st = await pl.state(); return (await pl.names()).map((n, i) => n + (i === st.slot ? ` (this one${st.edited ? ', changed' : ''})` : '')).join('\n'); } },
  { name: 'load_scene', title: 'Load a scene', description: 'Loads a scene. If the sound has unsaved changes it says so and stops, unless "discard_changes" is true: ask the person first. undo goes back, changes included.', props: { scene: { type: 'string', description: 'F01 to F16 or U01 to U16' }, discard_changes: { type: 'boolean' } }, need: ['scene'],
    async run({ scene, discard_changes }) {
      const slot = slotOf(scene), st = await pl.state(), names = await pl.names();
      if ((st.edited || st.comparing) && !discard_changes) throw new Error(`${names[st.slot]} has changes that aren't saved. Ask the person whether to save them first, or give discard_changes.`);
      await mine(); await whole(`loading ${names[slot]}`); await pl.load(slot);
      return `Loaded ${names[slot]}.`;
    } },
  { name: 'save_scene', title: 'Save the sound', destroy: true, description: 'Saves the sound as one of the person\'s sixteen scenes, for good, over what is there. Only when they ask, and to the place they choose. It is written once the sound stops.', props: { scene: { type: 'string', description: 'U01 to U16' }, name: { type: 'string', maxLength: 13, description: 'letters, digits and spaces; as it is without' }, replace: { type: 'boolean', description: 'true only if the person agreed to lose the scene that is there' } }, need: ['scene'],
    async run({ scene, name, replace }) {
      const slot = slotOf(scene), u = slot - pl.factory;
      if (u < 0) throw new Error('F01 to F16 are built in: save to U01 to U16.');
      const was = (await pl.names())[slot];
      if (!/ EMPTY$/.test(was) && !replace) throw new Error(`${was} is there already and would be lost. Ask the person, then give replace, or choose an empty place.`);
      await mine(); await pl.save(u, name ?? ''); await wait(400);
      const st = await pl.state(), now = (await pl.names())[slot];
      return `Kept as ${now}.${st.unwritten ? ` It plays from memory and is written once ${st.notes ? 'the sound stops (use stop)' : 'the FM-1 has been still for a moment'}. They shouldn't switch off before its screen says SAVED.` : ' Written.'}`;
    } },
  { name: 'reference', title: 'How the controls shape the sound', read: true, off: true, description: `Notes on what the controls do to the sound, what to turn for words like "warmer", and recipes. Topics: ${Object.keys(REFERENCE).join(', ')}.`, props: { topic: { type: 'string', enum: Object.keys(REFERENCE) } },
    async run({ topic = 'overview' }) { if (!Object.hasOwn(REFERENCE, topic)) throw new Error(`Topics: ${Object.keys(REFERENCE).join(', ')}.`); return REFERENCE[topic]; } },
];
const toolList = () => TOOLS.map(t => ({ name: t.name, title: t.title, description: t.description, inputSchema: { type: 'object', properties: t.props, ...(t.need && { required: t.need }), additionalProperties: false },
  annotations: { title: t.title, readOnlyHint: !!t.read, destructiveHint: !!t.destroy, openWorldHint: false } }));

/* ---- JSON-RPC ---- */
const INSTRUCTIONS = 'Pleroma is a grain synthesizer on an M-VAVE FM-1, plugged in over USB. Its sounds lie on a map: left is dark, right is bright, down is calm, up is noisy. Changes are heard at once, but you can\'t hear them: make a change, say in plain words what it should do, and ask how it sounds. '
  + 'Read fm1_status first, and reference (words, recipes) before shaping a sound. Move a little at a time unless asked for something new. If nothing sounds, offer play_chord with hold so both of the person\'s hands are free. undo takes back your changes one by one. '
  + 'Never save unless the person asks, and never over a scene without their word. Don\'t load another scene over unsaved changes without asking. When it helps, say which knob does it on the FM-1 (list_parameters has the places).';
const out = m => process.stdout.write(JSON.stringify({ jsonrpc: '2.0', ...m }) + '\n');
let chain = Promise.resolve();
async function call(id, { name, arguments: args }) {
  const t = TOOLS.find(x => x.name === name), a = args ?? {};
  if (!t) return out({ id, error: { code: -32602, message: `No tool "${name}"` } });
  try {
    for (const k of t.need ?? []) if (a[k] === undefined) throw new Error(`"${k}" is missing.`);
    for (const k of Object.keys(a)) if (!Object.hasOwn(t.props, k)) throw new Error(`${name} takes no "${k}". It takes: ${Object.keys(t.props).join(', ') || 'nothing'}.`);
    if (!t.off) await fm1();
    out({ id, result: { content: [{ type: 'text', text: await t.run(a) }] } });
  } catch (e) { out({ id, result: { content: [{ type: 'text', text: e.message }], isError: true } }); }
}
function serve() {
  createInterface({ input: process.stdin }).on('line', s => {
    if (!s.trim()) return;
    let m; try { m = JSON.parse(s); } catch (_) { return out({ id: null, error: { code: -32700, message: 'Not JSON' } }); }
    if (m.id === undefined) return;                            /* (a notification) */
    if (m.method === 'initialize') return out({ id: m.id, result: { protocolVersion: m.params?.protocolVersion ?? '2025-06-18', capabilities: { tools: {} }, serverInfo: { name: 'pleroma', title: 'Pleroma on the FM-1', version: VERSION }, instructions: INSTRUCTIONS } });
    if (m.method === 'ping') return out({ id: m.id, result: {} });
    if (m.method === 'tools/list') return out({ id: m.id, result: { tools: toolList() } });
    if (m.method === 'tools/call') { chain = chain.then(() => call(m.id, m.params ?? {})); return; }      /* one at a time: it is one instrument */
    out({ id: m.id, error: { code: -32601, message: `No method ${m.method}` } });
  }).on('close', () => chain.then(() => { if (pl) pl.link.close(); process.exit(0); }));
}
if (process.argv.includes('--tools')) console.log(JSON.stringify(toolList())); else serve();
