# Pleroma's helper for Claude

An MCP server that lets Claude, or any app that speaks the Model Context Protocol, play and shape an M-VAVE FM-1 running
**Pleroma 0.2 or later**, live over USB.

## Set up

**Claude desktop app:** download [Pleroma.mcpb](https://bestchickcorea.github.io/pleroma/claude/Pleroma.mcpb), double-click it and choose
Install. Plug the FM-1 in, then ask "What is Pleroma playing?"

**By hand** (Node.js 20 or later): in this folder, `npm install`, then add a stdio server that runs
`node /full/path/to/tools/pleroma-mcp/server.mjs`. For Claude Code:
`claude mcp add pleroma -- node /full/path/to/tools/pleroma-mcp/server.mjs`.

On Windows only one program can use the FM-1's MIDI port: close the installer page while the helper works. On a Mac they
share it.

## Tools

| Tool | |
| --- | --- |
| `fm1_status`, `describe_sound`, `list_parameters` | what plays; every value, and what differs from the saved scene; every control |
| `move_on_map`, `explore_map` | go to a place or glide there; what lies around a place |
| `set_parameters`, `choose_waves` | any controls by name, as the screen shows them; wavetables by family |
| `play_chord`, `new_loop`, `stop` | a chord for a while or held; eight new grains; silence |
| `compare`, `undo`, `start_plain` | the saved scene against yours; take back up to 50 changes; a plain scene |
| `list_scenes`, `load_scene`, `save_scene` | scenes. It asks before losing changes, and before saving over a scene |
| `reference` | what the controls do to the sound, and recipes |

## How it works

The FM-1 describes its own controls (`app/remote.inc`), so this can't drift from the firmware. `web/control/pl.js` holds the
messages; the Controls page uses the same file. Notes go as plain MIDI.

`node test_mcp.mjs` runs every tool against the firmware itself, built for the emulator (`./build.sh` first), and follows
every recipe. `tools/make_mcpb.sh OUT` packs the extension.
