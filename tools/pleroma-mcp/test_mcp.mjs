// SPDX-License-Identifier: MPL-2.0
// Every tool of the assistant, over the real protocol, against the firmware itself. It fails if a tool goes untested.
//   node test_mcp.mjs [app.wasm] [-v]
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { REFERENCE } from './reference.mjs';
const here = fileURLToPath(new URL('.', import.meta.url)), wasm = process.argv.slice(2).find(x => x[0] !== '-') || here + '../../app/build/emu/app.wasm';
const p = spawn(process.execPath, [here + 'server.mjs', '--sim', wasm], { stdio: ['pipe', 'pipe', 'inherit'] });
const waiting = new Map(), used = new Set(); let id = 0, ok = 0, bad = 0;
createInterface({ input: p.stdout }).on('line', s => { const m = JSON.parse(s); waiting.get(m.id)?.(m); });
p.on('exit', c => { if (c) { console.log(`FAIL the server stopped (${c})`); process.exit(1); } });
const rpc = (method, params) => new Promise(r => { const i = ++id; waiting.set(i, r); p.stdin.write(JSON.stringify({ jsonrpc: '2.0', id: i, method, params }) + '\n'); });
const check = (good, what) => { good ? ok++ : (bad++, console.log(`FAIL ${what}`)); };
async function tool(name, args, want, { fails = false, not } = {}) {
  used.add(name);
  const m = await rpc('tools/call', { name, arguments: args }), t = m.result?.content[0].text ?? JSON.stringify(m.error);
  check(!!m.result?.isError === fails && want.test(t) && !not?.test(t), `${name} ${JSON.stringify(args)}\n  ${t}\n  expected ${want}${not ? ` and not ${not}` : ''}`);
  if (process.argv.includes('-v')) console.log(`> ${name} ${JSON.stringify(args)}\n${t}\n`);
  return t;
}
const no = { fails: true }, set = (...c) => ({ changes: c.map(([name, value]) => ({ name, value })) });

const init = (await rpc('initialize', { protocolVersion: '2025-06-18' })).result, { tools } = (await rpc('tools/list')).result;
check(init.serverInfo.name === 'pleroma' && /can't hear/.test(init.instructions) && /Never save unless/.test(init.instructions), 'its name and instructions');
check((await rpc('nonsense')).error.code === -32601 && (await rpc('tools/call', { name: 'nonsense' })).error.code === -32602, 'an unknown method, an unknown tool');

await tool('fm1_status', {}, /Scene F01 FIRST LIGHT\.\nSilent[^]*neither dark nor bright, fairly calm[^]*both cores/, { not: /not saved|undefined|NaN/ });
const all = await tool('list_parameters', {}, /map\.x = 120; 0 to 255\. Where on the map.*\[HOME, KNOB 1\][^]*settings\.screen_speed = AUTO; AUTO, SAFE 12 MHZ, FAST.*\[GLO, line 6\]/, { not: /undefined|NaN/ });
check(all.split('\n').length === 54, '54 controls');
await tool('list_parameters', { search: 'zebra' }, /Nothing matches/, no);
await tool('describe_sound', {}, /F01 FIRST LIGHT\nmap\.x = 120\n[^]*rhythm\.tempo = 120 \(not heard now\)[^]*wavetables lit: all 128$/, { not: /saved:|undefined/ });

/* values as people say them */
await tool('set_parameters', set(['grain.rate', '20/S'], ['fx.echo', '50%'], ['pick', 'chain'], ['notes.transpose', -12], ['notes.spread', '+7'], ['grain.stretch', 'full'], ['engines', ['voice', 'wave']], ['notes.scale', 'min penta'], ['notes.key', 'F#']),
  /grain\.rate: 9\/S -> 20\/S\nfx\.echo: 45 -> 6[34]\npick: LOOP -> CHAIN\nnotes\.transpose: 0 -> -12\nnotes\.spread: \+12 ST -> \+7 ST\ngrain\.stretch: 35% -> FULL\nengines: FM WAVETABLE PLUCK NOISE VOICE -> WAVETABLE VOICE\nnotes\.scale: MAJ PENTA -> MIN PENTA\nnotes\.key: C -> F#/);
await tool('set_parameters', set(['drive', 30], ['fx.crush', 'off'], ['settings.tune', '5'], ['settings.large_print', true]), /fx\.drive: OFF -> 30\nfx\.crush: OFF -> OFF\nsettings\.tune: 0 CENTS -> \+5 CENTS\nsettings\.large_print: OFF -> ON/);
await tool('set_parameters', set(['rhythm.tempo', 999]), /120 -> 240\nrhythm\.tempo goes no further\.\nrhythm\.tempo isn't heard now: it needs GRID or EUCLID\./);
await tool('set_parameters', set(['notes.scale', 'banjo']), /not one of its values \(OFF, MAJOR/, no);
await tool('set_parameters', set(['engines', []]), /One engine must stay on/, no);
await tool('set_parameters', set(['engines', 'tuba']), /no engine/, no);
await tool('set_parameters', set(['echos', 3]), /no "echos"\. (Did you mean|list_parameters)/, no);
await tool('set_parameters', set(['reverb space', 3]), /Did you mean fx\.space/, no);
await tool('set_parameters', {}, /"changes" is missing/, no);
await tool('fm1_status', { colour: 1 }, /takes no "colour"/, no);
await tool('describe_sound', {}, /pick = CHAIN \(saved: LOOP\)/);

await tool('set_parameters', set(['notes.scale', 'maj']), /MIN PENTA -> MAJOR$/); await tool('undo', {}, /notes\.scale/);

/* other words for them */
await tool('set_parameters', set(['Reverb', 70], ['delay', 'off'], ['compression', '30%'], ['chord progression', '1-5-6-4']), /fx\.space: 45 -> 70\nfx\.echo: 6[34] -> OFF\nfx\.compress: 50% -> 30%\nchords\.progression: OFF -> 1-5-6-4$/);
await tool('undo', {}, /fx\.space/);
await tool('set_parameters', set(['fade in', '500 ms'], ['fade.release', '2.5 s'], ['delay time', '1/8']), /fade\.attack: NONE -> (49|50|51)0 MS\nfade\.release: 80 MS -> 2\.[456] S\nfx\.echo_time: TAPE -> 1\/8$/);
await tool('undo', {}, /fade/);
await tool('set_parameters', set(['fade.release', '30 seconds']), /-> 10\.2 S\nfade\.release goes no further/); await tool('set_parameters', set(['fade.release', '50%']), /-> 590 MS$/); await tool('set_parameters', set(['fade.release', 2]), /is a time/, no); await tool('undo', {}, /fade/); await tool('undo', {}, /fade/);

/* undo, step by step, to where it began */
await tool('undo', {}, /Taken back: rhythm\.tempo\. 2 more/); await tool('undo', {}, /1 more/); await tool('undo', {}, /Taken back: grain\.rate.*\.$/);
await tool('undo', {}, /nothing/);
await tool('describe_sound', {}, /map\.x = 120/, { not: /saved:/ });
await tool('set_parameters', set(['rhythm', 'euclid'], ['euclid.hits', 12]), /EUCLID/);
await tool('set_parameters', set(['euclid.steps', 8]), /16 -> 8/); await tool('list_parameters', { search: 'euclid.hits' }, /= 8;/);
await tool('undo', {}, /steps/); await tool('list_parameters', { search: 'euclid.hits' }, /= 12;/); await tool('undo', {}, /rhythm/);

/* the map */
await tool('move_on_map', { by_dark_bright: -60, seconds: 0.5 }, /from 120, 90 to 60, 90: dark, fairly calm\. Nothing is sounding/);
await tool('move_on_map', { to_dark_bright: 240, to_calm_noisy: 230 }, /to 240, 230: bright, noisy/);
await tool('move_on_map', { by_calm_noisy: 200, seconds: 0 }, /to 240, 255/);
await tool('move_on_map', {}, /Say where/, no);
await tool('explore_map', {}, /At 240, 255[^]*(in the circle|the nearest plays)/);
await tool('explore_map', { dark_bright: 20, calm_noisy: 200 }, /At 20, 200 \(dark, noisy\), scatter 55: \d+ sounds in the circle:.*NOISE/);
await tool('undo', {}, /cursor/); await tool('undo', {}, /cursor/); await tool('undo', {}, /cursor/); await tool('fm1_status', {}, /Cursor at 120, 90/);

/* wavetables */
await tool('choose_waves', { only: ['glass', 'Wires'] }, /^Lit: GLASS, WIRE\.$/);
await tool('choose_waves', { add: ['chip'], remove: ['glass'] }, /^Lit: WIRE, CHIP\.$/);
await tool('choose_waves', { remove: ['ALL'] }, /One wave must stay lit/, no);
await tool('choose_waves', { only: ['brass'] }, /no family/, no); await tool('choose_waves', {}, /Give/, no);
await tool('undo', {}, /wavetables/); await tool('undo', {}, /wavetables/); await tool('describe_sound', {}, /all 128$/);

/* playing */
await tool('play_chord', { chord: 'Cm7', seconds: 0.5 }, /Played C3 D#3 G3 A#3 for 0\.5/); await tool('fm1_status', {}, /Silent/);
await tool('set_parameters', set(['fade.release', '3 s']), /-> [23]\.\d S/); await tool('play_chord', { chord: 'C', seconds: 0.3 }, /Played/); await tool('fm1_status', {}, /3 notes let go and still dying away/); await tool('stop', {}, /Silent/); await tool('fm1_status', {}, /Silent/); await tool('undo', {}, /fade/);
await tool('play_chord', { chord: 'F# minor', octave: 4, hold: true }, /Playing F#4 A4 C#5 by itself/); await tool('fm1_status', {}, /3 notes sounding, playing by itself/);
await tool('play_chord', { notes: ['C2', 'Bb3'], hold: true }, /C2 A#3/); await tool('fm1_status', {}, /2 notes sounding/);
await tool('new_loop', {}, /Eight new steps/);
await tool('play_chord', { chord: 'G', seconds: 0.5 }, /Playing G3 B3 D4 by itself, until stop\. PLAY was on already, so it doesn't end after 0\.5 seconds/); await tool('fm1_status', {}, /3 notes sounding, playing by itself/); await tool('stop', {}, /Silent/);
await tool('set_parameters', set(['chord progression', '1-4-6-2-5']), /chords\.length: 4 -> 5\n[^]*chords\.mine_4: 4 -> 2[^]*chords\.progression: OFF -> MINE$/); await tool('undo', {}, /chords/); await tool('describe_sound', {}, /chords\.progression = OFF\n[^]*chords\.length = 4 \(not heard now\)/);
await tool('set_parameters', set(['mine_2', 3]), /it needs progression MINE\./); await tool('undo', {}, /mine_2/);
await tool('set_parameters', set(['chords.voicing', 'wide']), /isn't heard now: it needs a progression\./); await tool('set_parameters', set(['chords', 'drift'], ['chords.type', 'ninth']), /OFF -> DRIFT/);
await tool('play_chord', { notes: ['D3'], hold: true }, /The progression DRIFT runs from D3/); await tool('fm1_status', {}, /4 notes sounding[^]*Chords: DRIFT, 1 bar each/); await tool('undo', {}, /chords/); await tool('undo', {}, /voicing/);
await tool('stop', {}, /Silent/); await tool('fm1_status', {}, /Silent/);
await tool('play_chord', { chord: 'H7' }, /no chord/, no); await tool('play_chord', { notes: ['C3', 'D3', 'E3', 'F3', 'G3'] }, /four notes at most/, no); await tool('play_chord', {}, /no chord/, no);
await tool('set_parameters', set(['settings.midi_channel', 5]), /ALL -> 5/); await tool('play_chord', { chord: 'C', hold: true }, /C3 E3 G3/); await tool('fm1_status', {}, /3 notes/); await tool('stop', {}, /Silent/); await tool('undo', {}, /midi_channel/);

/* comparing, scenes, saving */
await tool('compare', { hear: 'saved' }, /Nothing has been changed/);
await tool('set_parameters', set(['fx.drive', 77]), /77/);
await tool('compare', { hear: 'saved' }, /saved scene plays/); await tool('fm1_status', {}, /SAVED version is playing/); await tool('compare', { hear: 'edited' }, /own version/); await tool('compare', { hear: 'both' }, /"saved" or "edited"/, no);
await tool('compare', { hear: 'saved' }, /saved/); await tool('set_parameters', set(['fx.crush', 9]), /OFF -> 9/); await tool('describe_sound', {}, /fx\.drive = 77 \(saved: OFF\)\nfx\.crush = 9/);
await tool('list_scenes', {}, /^F01 FIRST LIGHT \(this one, changed\)[^]*U16 EMPTY$/);
await tool('load_scene', { scene: 'F07' }, /aren't saved/, no); await tool('load_scene', { scene: 'F07', discard_changes: true }, /Loaded F07 13 MOONS/);
await tool('undo', {}, /loading F07/); await tool('describe_sound', {}, /F01 FIRST LIGHT[^]*fx\.drive = 77 \(saved: OFF\)\nfx\.crush = 9/);
await tool('load_scene', { scene: 'Z9' }, /no scene/, no);
await tool('save_scene', { scene: 'F02' }, /built in/, no); await tool('save_scene', { scene: 'U03', name: 'Rusty bells' }, /Kept as U03 RUSTY BELLS/);
await tool('save_scene', { scene: 'U3' }, /RUSTY BELLS is there already/, no); await tool('save_scene', { scene: 'U03', replace: true }, /Kept as U03 RUSTY BELLS/);
await tool('start_plain', {}, /plain scene/); await tool('fm1_status', {}, /U03 RUSTY BELLS, changed and not saved/); await tool('undo', {}, /starting plain/); await tool('describe_sound', {}, /fx\.drive = 77/, { not: /saved:/ });

/* the reference: every control it names is the firmware's, and its recipes can be followed */
await tool('reference', {}, /tiny sounds/); await tool('reference', { topic: 'cheese' }, /Topics/, no);
const { controls, waves } = JSON.parse(readFileSync(here + '../../web/control/controls.json', 'utf8')), keys = new Set(controls.map(c => c.key)), fam = new Set(waves.map(w => w.family));
for (const [topic, t] of Object.entries(REFERENCE)) {
  await tool('reference', { topic }, /./);
  for (const k of t.match(/\b(map|grain|loop|move|rhythm|euclid|notes|fx|settings|chords|fade)\.[a-z_]+\b/g) ?? []) check(keys.has(k), `reference, ${topic}: no control ${k}`);
}
for (const f of fam) check(REFERENCE.waves.includes(f), `reference: no word of ${f}`);
for (const line of REFERENCE.recipes.split('\n').filter(l => l[0] === '-')) {
  const c = [];
  for (const s of line.slice(line.indexOf(':') + 1).replace(/;.*$/, '').replace(/\.$/, '').split(/, /)) {
    const m = /^ ?(?:(engines|waves) (.*)|(?:(steps|hits|step|scale) |([a-z]+(?:\.[a-z_]+)?) )(.+))$/.exec(s);
    if (!m) { if (/^[A-Z]+( and [A-Z]+)?$/.test(s) && c.length) c[c.length - 1][1] += ` ${s}`; else check(false, `recipe not understood: "${s}" in ${line}`); continue; }
    c.push(m[1] ? [m[1], m[2]] : [{ steps: 'euclid.steps', hits: 'euclid.hits', step: 'rhythm.step', scale: 'notes.scale' }[m[3]] ?? m[4], m[5]]);
  }
  for (const [k, v] of c) if (k === 'waves') await tool('choose_waves', { only: v.split(/ and | /) }, /^Lit/); else await tool('set_parameters', set([k, v.replace('all but PLUCK', 'FM WAVETABLE NOISE VOICE')]), /->/, { not: /no further/ });
}
for (const t of tools) check(used.has(t.name), `${t.name} is not tested`);
console.log(bad ? `assistant: ${bad} of ${ok + bad} failed` : `assistant: ${ok} checks passed, ${tools.length} tools`);
p.stdin.end(); process.exitCode = bad ? 1 : 0;
