// SPDX-License-Identifier: MPL-2.0
// Pleroma from a computer: the messages (app/remote.inc). One copy, for everything that talks to it: the page of controls
// (panel.js), tools/make_controls.mjs and the tests.
//
// A link is { send(bytes), onmessage }: send takes a whole SysEx, F0 .. F7; onmessage is set here and called with each
// frame received.

export const PROTO = 1, WAVES = 128, PATCHES = 256;
const HEAD = [0xF0, 0x7D, 0x50, 0x4C];
const CMD = { hello: 1, describe: 2, dump: 3, set: 4, state: 5, act: 6, names: 7, text: 8, saved: 9, waves: 10, wave: 11, map: 12, why: 13 };
const ACT = { load: 1, save: 2, press: 3 };
export const BUTTONS = ['FX', 'SEL', 'ENV', 'LFO', 'EDIT', 'GLO', 'HOME', 'SAVE', 'ARP', 'SEQ', 'PLAY', 'REC', 'OCT-', 'OCT+'];
/* the FM-1's pages (PG_*), and the way to each */
export const PAGES = [['Map', 'HOME'], ['Grains', 'ENV'], ['Movement', 'LFO'], ['Rhythm', 'ARP'], ['Pattern', 'ARP twice'], ['Notes', 'SEQ'],
  ['Effects', 'FX'], ['Engines', 'EDIT'], ['Wavetables', 'EDIT twice'], ['Settings', 'GLO'],
  ['Chords', 'ARP three times'], ['Levels and echo time', 'FX twice'], ['Fades', 'ENV twice'], ['Your chords', 'ARP four times']];
const two = v => [(v >> 7) & 127, v & 127], val = v => two(v + 8192), num = (d, i) => (d[i] << 7) | d[i + 1];
const str = d => String.fromCharCode(...d);
const cstrs = d => str(d).split('\0');
const unlit = d => Array.from({ length: WAVES }, (_, w) => (d[Math.floor(w / 7)] >> (w % 7)) & 1);
const packed = lit => Array.from({ length: 19 }, (_, k) => { let v = 0; for (let b = 0; b < 7 && k * 7 + b < WAVES; b++) v |= (lit[k * 7 + b] ? 1 : 0) << b; return v; });

export class Pleroma {
  constructor(link) {
    this.link = link;
    this.waiting = null;
    this.chain = Promise.resolve();
    this.lost = false;
    link.onmessage = d => {
      const w = this.waiting;
      if (w && d.length > 5 && HEAD.every((h, i) => d[i] === h) && (d[4] === (w.cmd | 0x40) || d[4] === 0x7F)) {
        this.waiting = null; clearTimeout(w.timer);
        d[4] === 0x7F ? w.no(new Error(`The FM-1 didn't understand message ${d[5]}.`)) : w.yes(Array.from(d.slice(5, -1)));
      }
    };
  }
  /* one at a time: each answer belongs to the message before it */
  ask(cmd, body = [], ms = 1500) {
    const go = () => new Promise((yes, no) => {
      this.waiting = { cmd, yes, no, timer: setTimeout(() => { this.waiting = null; this.lost = true; no(new Error('The FM-1 did not answer.')); }, ms) };
      try { this.link.send([...HEAD, cmd, ...body, 0xF7]); } catch (e) { clearTimeout(this.waiting.timer); this.waiting = null; this.lost = true; no(e); }
    });
    const p = this.chain.then(go);
    this.chain = p.catch(() => {});
    return p;
  }
  /* HELLO, then every control described, then their values */
  async open(ms = 700) {
    const d = await this.ask(CMD.hello, [], ms);
    this.proto = d[0];
    this.version = str(d.slice(7));
    if (this.proto !== PROTO) throw new Error(`This FM-1 runs Pleroma ${this.version}, which speaks another version of the controls. Update it on the Install tab.`);
    this.slots = num(d, 3); this.factory = num(d, 5);
    this.controls = [];
    for (let i = 0, n = num(d, 1); i < n; i++) {
      const q = await this.ask(CMD.describe, two(i)), s = cstrs(q.slice(10));
      this.controls.push({ i, scope: q[2], page: q[3], knob: q[4], lo: num(q, 6) - 8192, hi: num(q, 8) - 8192, key: s[0], label: s[1], help: s[2], choices: q[5] ? s[3].split('\n') : null });
    }
    this.byKey = new Map(this.controls.map(c => [c.key, c]));
    await this.read();
    return this;
  }
  control(key) { const c = typeof key === 'string' ? this.byKey.get(key) : key; if (!c) throw new Error(`No control named ${key}.`); return c; }
  #all(d) { const n = this.controls.length; return { values: this.controls.map((_, i) => num(d, i * 2) - 8192), lit: unlit(d.slice(n * 2)) }; }
  async read() { Object.assign(this, this.#all(await this.ask(CMD.dump))); return this.values; }
  async saved() { return this.#all(await this.ask(CMD.saved)); }           // the scene as it was saved
  get(key) { return this.values[this.control(key).i]; }
  /* several at once, in order: [[key or control, value] ..] -> what each became */
  async set(list) {
    const cs = list.map(([k]) => this.control(k)), got = [];
    for (let at = 0; at < list.length; at += 60) {
      const d = await this.ask(CMD.set, list.slice(at, at + 60).flatMap(([, v], n) => [...two(cs[at + n].i), ...val(Math.round(v))]));
      cs.slice(at, at + 60).forEach((c, n) => got.push(this.values[c.i] = num(d, n * 2) - 8192));
    }
    return got;
  }
  /* which waves are lit: 128 of 0 or 1 -> what they became */
  async setLit(lit) { return (this.lit = unlit(await this.ask(CMD.waves, packed(lit)))); }
  /* how the screen writes every value of a control, lowest first */
  async texts(key) {
    const c = this.control(key), out = [];
    while (c.lo + out.length <= c.hi) {
      const d = await this.ask(CMD.text, [...two(c.i), ...val(c.lo + out.length)]), got = cstrs(d.slice(2)).slice(0, -1);
      if (!got.length) break;
      out.push(...got);
    }
    return out;
  }
  async state() {
    const d = await this.ask(CMD.state), f = d[2], n = d[11], s = cstrs(d.slice(12 + n * 2));
    return { slot: num(d, 0), edited: !!(f & 1), comparing: !!(f & 2), saving: !!(f & 4), playing: !!(f & 8), latch: !!(f & 16), cores: f & 32 ? 2 : 1,
      unwritten: !!(f & 64), page: d[3], notes: d[4], cpu: d[5], octave: d[6] - 64, x: num(d, 7), y: num(d, 9), hits: Array.from({ length: n }, (_, k) => num(d, 12 + k * 2)),
      alive: s.length > 4 ? 0 : s[3] ? s[3].charCodeAt(0) : num([0, d[4]], 0),       // (sounding or dying away; before 0.5.1 only the held ones)
      name: s[0], message: [s[1] || '', s[2] || ''].filter(Boolean).join(': ') };
  }
  /* what does nothing just now, and why, in the firmware's words: key -> "NEEDS EUCLID". Before 0.5.1 it couldn't say */
  async why() {
    const out = new Map();
    for (let at = 0; ;) {
      let d; try { d = await this.ask(CMD.why, two(at)); } catch (e) { if (this.lost) throw e; return out; }
      const was = at;
      for (let a = 2; a + 2 < d.length;) { const i = num(d, a), end = d.indexOf(0, a + 2); out.set(this.controls[i].key, str(d.slice(a + 2, end))); at = i + 1; a = end + 1; }
      if (at === was) return out;
    }
  }
  /* every slot's name: "F01 FIRST LIGHT" .. "U16 ..." */
  async names() {
    const out = [];
    while (out.length < this.slots) {
      const d = await this.ask(CMD.names, two(out.length)), got = cstrs(d.slice(2)).filter(Boolean);
      if (!got.length) break;
      out.push(...got);
    }
    return out;
  }
  /* the map: [x, y, engine] for each of its patches */
  async map() {
    const out = [];
    while (out.length < PATCHES) {
      const d = await this.ask(CMD.map, two(out.length)), was = out.length;
      for (let a = 2; a + 4 < d.length; a += 5) out.push([num(d, a), num(d, a + 2), d[a + 4]]);
      if (out.length === was) break;
    }
    return out;
  }
  /* the wavetables: { points: [23 of -60 .. 60], family } */
  async waves() {
    const out = [];
    for (let w = 0; w < WAVES; w++) { const d = await this.ask(CMD.wave, two(w)); out.push({ points: d.slice(2, 25).map(v => v - 64), family: str(d.slice(25)) }); }
    return out;
  }
  async act(action, ...args) {
    const d = await this.ask(CMD.act, [action, ...args.map(a => a & 127)]);
    if (d[1] === 1) throw new Error('The FM-1 can\'t do that now: its save page is open, or it is being backed up. HOME leaves the save page.');
    if (d[1] === 2) throw new Error('The FM-1 didn\'t take that.');
  }
  load(slot) { return this.act(ACT.load, ...two(slot)); }
  save(userSlot, name = '') { return this.act(ACT.save, userSlot, ...[...name.slice(0, 13)].map(ch => ch.charCodeAt(0))); }
  press(button, sel = false) { return this.act(ACT.press, BUTTONS.indexOf(button), sel ? 1 : 0); }
}
