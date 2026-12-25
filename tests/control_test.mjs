// SPDX-License-Identifier: MPL-2.0
// The controls over USB (app/remote.inc), by way of the page's own web/control/pl.js, against the firmware in app.wasm.
//   node tests/control_test.mjs app/build/emu/app.wasm
import { simLink } from '../tools/sim.mjs';
import { Pleroma } from '../web/control/pl.js';

const link = simLink(process.argv[2]), pl = await new Pleroma(link).open();
let n = 0, fails = 0;
const check = (ok, what) => { n++; if (!ok) { fails++; console.log(`  FAIL ${what}`); } };
check(pl.controls.length === 54 && new Set(pl.controls.map(c => c.key)).size === 54, '54 controls, each by a name of its own');
for (const c of pl.controls) {
  check(c.label && c.lo < c.hi, `${c.key}: a label and a range`);
  check(c.help || c.key === 'engines', `${c.key}: words`);
  check(c.knob, `${c.key}: a place on the panel`);
  if (c.choices) check(c.choices.length === c.hi - c.lo + 1 && c.choices.every(Boolean), `${c.key}: a name for each choice`);
  else if (c.key !== 'engines') check((await pl.texts(c)).length === c.hi - c.lo + 1, `${c.key}: every value reads`);
  const was = pl.get(c);
  for (const v of [c.lo, c.hi, was]) { const [got] = await pl.set([[c, v]]); check(got === v, `${c.key} takes ${v} (${got})`); }
  const [over] = await pl.set([[c, c.hi + 500]]); check(over === c.hi, `${c.key} stops at its end`);
  await pl.set([[c, was]]);
}
check((await pl.names()).length === 32, '32 scenes');
check((await pl.map()).length === 256, '256 patches on the map');
check((await pl.waves()).every(w => w.points.length === 23 && w.family), '128 waves with a family');

/* loading, editing, comparing, saving */
await pl.load(6); let st = await pl.state();
check(st.slot === 6 && st.name === '13 MOONS' && !st.edited, 'F07 loaded');
await pl.set([['fx.drive', 99]]); st = await pl.state();
check(st.edited && (await pl.saved()).values[pl.control('fx.drive').i] !== 99, 'edited; the saved scene keeps its own');
await pl.press('FX', true); await pl.read(); st = await pl.state();
check(st.comparing && pl.get('fx.drive') !== 99, 'A: as saved');
await pl.press('FX', true); await pl.read();
check(!(await pl.state()).comparing && pl.get('fx.drive') === 99, 'B: the edit, kept');
await pl.save(2, 'my name'); link.run(1500); st = await pl.state();
check(st.slot === 18 && st.name === 'MY NAME' && !st.edited && !st.unwritten, 'saved as U03, and written');
check((await pl.names())[18] === 'U03 MY NAME', 'its name in the list');

/* hits stop at the steps, whichever is set; a progression from the computer; a plain scene's name */
await pl.set([['euclid.steps', 5]]); check((await pl.set([['euclid.hits', 16]]))[0] === 5, 'hits stop at the steps');
await pl.set([['chords.progression', 3], ['chords.each', 0]]); await pl.press('PLAY'); link.run(100); st = await pl.state();
check(st.notes === 4 && st.playing, 'a progression plays'); await pl.press('PLAY');
await pl.set([['chords.progression', 0], ['fade.release', 60], ['fx.echo_time', 6]]); check((await pl.texts('fx.echo_time'))[6] === '1/8+DOT' && (await pl.texts('fade.release'))[20] === '80 MS', 'fades and echo times read');
await pl.press('SAVE', true); await pl.read(); st = await pl.state();
check(st.name === 'INIT' && pl.get('fx.compress') === 0 && pl.get('chords.progression') === 0, 'a plain scene is INIT, with nothing on it'); await pl.load(18);

/* the wavetables */
let lit = Array(128).fill(0); lit[5] = lit[127] = 1;
check((await pl.setLit(lit)).join() === lit.join(), 'two waves lit');
check((await pl.setLit(Array(128).fill(0))).join() === lit.join(), 'one must stay lit: nothing changed');

/* playing by itself: sound, and the grains it plays */
await pl.load(0); await pl.press('PLAY'); await pl.state(); const loud = link.level(1200); st = await pl.state();
check(st.playing && st.notes === 4 && st.hits.length > 3 && loud.peak_db > -40, `plays by itself (${st.hits.length} grains, ${loud.peak_db} dB)`);
await pl.press('PLAY'); link.run(100); check(!(await pl.state()).playing, 'and stops');
await pl.press('PLAY'); await pl.press('REC', true); link.run(100); check((await pl.state()).notes === 0, 'silence');
await pl.press('SAVE', true); check((await pl.state()).edited, 'a plain scene');

/* what does nothing just now, and why: together with the setting that wakes it */
await pl.load(0); let why = await pl.why();
check(why.get('rhythm.swing') === 'NEEDS GRID OR EUCLID' && why.get('euclid.hits') === 'NEEDS EUCLID' && why.get('chords.mine_8') === 'NEEDS PROGRESSION MINE' && !why.has('map.x') && !why.has('settings.theme'), 'what is idle in F01');
await pl.set([['rhythm', 2], ['chords.progression', 15], ['chords.length', 7], ['move', 1]]); why = await pl.why();
check(why.size === 3 && why.get('chords.mine_8') === 'PAST THE LENGTH' && why.get('grain.rate') === 'NEEDS FREE' && why.get('notes.key') === 'YOUR KEY IS HOME', `with all that on: ${[...why.keys()]}`);
await pl.load(0); await pl.set([['fade.release', 90]]); link.midi?.([0x90, 60, 100]); await pl.press('PLAY'); link.run(300); await pl.press('PLAY'); link.run(100); st = await pl.state();
check(st.notes === 0 && st.alive === 4, `dying away is told (${st.notes}, ${st.alive})`); await pl.press('REC', true); link.run(200); check((await pl.state()).alive === 0, 'and silence');

/* nonsense is answered, not taken */
for (const bad of [[2, 100, 0], [4, 0], [6, 9], [6, 3, 1, 0], [99], [8, 0, 0], [10, 1]]) {
  let r; try { r = await pl.ask(bad[0], bad.slice(1), 300); } catch (e) { r = null; }
  check(r === null || bad[0] === 6 && r[1] === 2, `message ${bad} is turned down`);
}
await pl.read(); check(pl.values.every((v, i) => v >= pl.controls[i].lo && v <= pl.controls[i].hi), 'every value in its range after all that');
console.log(fails ? `controls: ${fails} of ${n} failed` : `controls: ${n} checks passed`);
process.exit(fails ? 1 : 0);
