#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// web/control/controls.json from the firmware itself (the emulator's app.wasm, which answers as an FM-1 does): every
// control as app/remote.inc describes it, how each value reads, the scenes' names, the map and the wavetables' pictures.
// The page of controls shows it before an FM-1 is connected, and the guide's table is made of it.
//   node tools/make_controls.mjs app/build/emu/app.wasm            writes it
//   node tools/make_controls.mjs app/build/emu/app.wasm --check    fails if it is not what the firmware says
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { simLink } from './sim.mjs';
import { Pleroma, PAGES } from '../web/control/pl.js';

const [wasm, flag] = process.argv.slice(2);
const out = fileURLToPath(new URL('../web/control/controls.json', import.meta.url));
const pl = await new Pleroma(simLink(wasm)).open(), texts = {};
const { slot } = await pl.state();
for (const c of pl.controls) if (!c.choices && c.key !== 'engines') texts[c.key] = await pl.texts(c);
const json = JSON.stringify({ version: pl.version, factory: pl.factory, slot, controls: pl.controls, values: pl.values, lit: pl.lit, texts,
  idle: [...await pl.why()], pages: PAGES, names: await pl.names(), map: await pl.map(), waves: await pl.waves() }) + '\n';
const bare = s => s.replace(/"version":"[^"]*"/, '');
if (flag === '--check') {
  let had = '';
  try { had = readFileSync(out, 'utf8'); } catch (_) { /* none yet */ }
  if (bare(had) !== bare(json)) { console.error('web/control/controls.json is not what the firmware says: run node tools/make_controls.mjs app/build/emu/app.wasm'); process.exit(1); }
  console.log(`controls.json: matches the firmware (${pl.controls.length} controls)`);
} else {
  writeFileSync(out, json);
  console.log(`controls.json: ${pl.controls.length} controls, ${json.length} bytes`);
}
process.exit(0);
