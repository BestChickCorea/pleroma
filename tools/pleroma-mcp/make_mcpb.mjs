// SPDX-License-Identifier: MPL-2.0
// The folder that becomes Pleroma.mcpb, the Claude desktop extension (tools/make_mcpb.sh installs its USB MIDI package
// and zips it):   node make_mcpb.mjs OUT ICON.png
import { mkdirSync, copyFileSync, writeFileSync, readFileSync, rmSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
const here = fileURLToPath(new URL('.', import.meta.url)), [out, icon] = process.argv.slice(2);
if (!out || !icon) { console.error('node make_mcpb.mjs OUT ICON.png'); process.exit(1); }
rmSync(out, { recursive: true, force: true });
const S = out + '/server/tools/pleroma-mcp/', W = out + '/server/web/control/';
mkdirSync(S, { recursive: true }); mkdirSync(W, { recursive: true });
for (const f of ['server.mjs', 'reference.mjs', 'package.json']) copyFileSync(here + f, S + f);
for (const f of ['pl.js', 'package.json']) copyFileSync(here + '../../web/control/' + f, W + f);
copyFileSync(icon, out + '/icon.png'); copyFileSync(here + '../../LICENSE', out + '/LICENSE');
writeFileSync(out + '/THIRD-PARTY-NOTICES.txt', `Pleroma's assistant (MPL-2.0, see LICENSE) carries these packages for USB MIDI, each under its own licence, whose text
is beside it in node_modules:
  @julusian/midi (MIT), with RtMidi (Copyright (c) 2003-2023 Gary P. Scavone, MIT-style)
  node-addon-api (MIT), pkg-prebuilds (MIT), and what they need
The source: https://github.com/BestChickCorea/pleroma (tools/pleroma-mcp).
`);
const pkg = JSON.parse(readFileSync(here + 'package.json', 'utf8'));
writeFileSync(out + '/package.json', JSON.stringify({ name: pkg.name, version: pkg.version, private: true, type: 'module', dependencies: pkg.dependencies }, null, 2) + '\n');
const tools = JSON.parse(execFileSync(process.execPath, [here + 'server.mjs', '--tools'], { encoding: 'utf8' })).map(({ name, description }) => ({ name, description }));
writeFileSync(out + '/manifest.json', JSON.stringify({
  manifest_version: '0.3', name: 'pleroma', display_name: 'Pleroma', version: pkg.version,
  description: 'Lets Claude play and shape an M-VAVE FM-1 running Pleroma, live over USB: say "darker and slower" and hear it change.',
  long_description: 'With an M-VAVE FM-1 running Pleroma 0.2 or later plugged in over USB, Claude can move the cursor over the map, glide it while a chord plays, change any control by name, choose wavetables, load scenes and compare your sound with the saved one. It can take back its changes one by one, up to 50.\n\nTry: "What is it playing?", "Make this darker and slower", "Hold an F minor 7 and drift toward the noisy side for twenty seconds", "Build me rain on glass".\n\nIt saves a scene only when you ask, and never over another without your word. Claude can\'t hear your FM-1, so it will ask you how it sounds.\n\nOn Windows, close the installer page meanwhile: one program at a time can use the FM-1\'s MIDI port.\n\nUnofficial: not made or endorsed by M-VAVE.',
  author: { name: 'BestChickCorea' }, repository: { type: 'git', url: 'https://github.com/BestChickCorea/pleroma' }, license: 'MPL-2.0', icon: 'icon.png',
  server: { type: 'node', entry_point: 'server/tools/pleroma-mcp/server.mjs', mcp_config: { command: 'node', args: ['${__dirname}/server/tools/pleroma-mcp/server.mjs'], env: {} } },
  tools, keywords: ['synthesizer', 'granular', 'FM-1', 'sound design', 'MIDI'],
  compatibility: { platforms: ['darwin', 'win32'], runtimes: { node: '>=20.0.0' } },
}, null, 2) + '\n');
console.log(`mcpb     ${tools.length} tools`);
