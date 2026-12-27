<h1 align="center"><a href="https://bestchickcorea.github.io/pleroma/emu/"><img src="docs/readme/banner.png" width="100%" alt="Pleroma: 256 tiny sounds on a map. Hold a chord. Play the place. An FM-1 lies in the circle around the cursor, its screen showing the same map. Click to play it in your browser."></a></h1>

<p align="center">
<a href="https://bestchickcorea.github.io/pleroma/emu/"><img src="docs/readme/play.png" height="50" alt="Play it now"></a>&nbsp;
<a href="https://bestchickcorea.github.io/pleroma/install/"><img src="docs/readme/install.png" height="50" alt="Install it"></a>&nbsp;
<a href="https://bestchickcorea.github.io/pleroma/emu/#controls"><img src="docs/readme/controls-button.png" height="50" alt="All the controls"></a>&nbsp;
<a href="https://bestchickcorea.github.io/pleroma/manual/"><img src="docs/readme/guide-button.png" height="50" alt="Read the guide"></a>&nbsp;
<a href="https://bestchickcorea.github.io/pleroma/#plugin"><img src="docs/readme/plugin-button.png" height="50" alt="Get the plugin"></a>
</p>

<p align="center"><b>Turn the M-VAVE FM-1 into a grain synthesizer with no samples in it.</b><br>
Every grain is a tiny synth patch, played at the pitch of your keys. Slide from dark to bright and from calm to noisy, and one held chord becomes a groove, a choir, rain on glass, or a broken radio.</p>

<table>
<tr>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/pleroma/emu/"><img src="docs/readme/emulator.jpg" alt="The emulator: the whole FM-1 on a web page, playing First Light"></a>
<h3><a href="https://bestchickcorea.github.io/pleroma/emu/">▶ Play it in your browser</a></h3>
The real firmware, with sound. No FM-1 needed. Click the screen, then press <b>PLAY/STOP</b>.
</td>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/pleroma/install/"><img src="docs/readme/installer.jpg" alt="The installer page, with its warning to back up first"></a>
<h3><a href="https://bestchickcorea.github.io/pleroma/install/">Install it on your FM-1</a></h3>
Over USB, from Chrome or Edge on a computer. <b>A beta:</b> make a full copy with <a href="https://github.com/jvitkauskas/m-flasher">M-Flasher</a> first.
</td>
</tr>
<tr>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/pleroma/install/#controls"><img src="docs/readme/controls.jpg" alt="The Controls page: the map with a cursor to drag, and every control beside it"></a>
<h3><a href="https://bestchickcorea.github.io/pleroma/install/#controls">Shape it from your computer</a></h3>
Drag the cursor over the map. All the controls are on one page, live over USB, each with what it does. They are under the <a href="https://bestchickcorea.github.io/pleroma/emu/#controls">emulator</a> too.
</td>
<td width="50%" valign="top">
<a href="https://bestchickcorea.github.io/pleroma/manual/"><img src="docs/readme/guide.jpg" alt="The guide, open at the quick start"></a>
<h3><a href="https://bestchickcorea.github.io/pleroma/manual/">Read the guide</a></h3>
A quick start, then every page: the map, rhythm, scales, engines, wavetables and saving.
</td>
</tr>
</table>

## In your DAW

<p align="center"><a href="https://bestchickcorea.github.io/pleroma/#plugin"><img src="docs/img/plugin.png" width="900" alt="The plugin's window: the map with its cursor and circle on the left, and knobs in groups on the right"></a></p>

The same sound engine as a **VST3 and an Audio Unit**, for macOS and Windows. No FM-1 needed. It follows your project's tempo, and every knob can be automated.

**[Get the plugin](https://bestchickcorea.github.io/pleroma/#plugin)** · [How to install it](https://bestchickcorea.github.io/pleroma/manual/#plugin)

## Shape it by asking

Plug the FM-1 in, and tell Claude what you want to hear:

> *"Make this darker and slower."*
>
> *"Hold an F minor 7 and drift toward the noisy side for twenty seconds."*
>
> *"Build me rain on glass."*

**[Get the helper for Claude](https://bestchickcorea.github.io/pleroma/claude/Pleroma.mcpb)**, then double-click it with the Claude desktop app installed. It can take back each change, and it saves only when you ask. You need an FM-1 running Pleroma 0.2 or later. [How it works](tools/pleroma-mcp/README.md)

## You play a place

<p align="center"><img src="docs/readme/map.gif" width="760" alt="The map playing: the cursor circles by itself, and the marks inside its ring flash as they sound"></p>

Left is dark and right is bright. Low is calm and high is noisy. A clock keeps playing the sounds around your cursor, and the ones you hear light up. Set the cursor to orbit or wander, and both hands are free for the knobs.

<table>
<tr>
<td align="center" valign="top" width="25%"><img src="docs/img/screen-rhythm.png" width="200" alt="A 13-step Euclidean pattern"><br><b>Give it a pulse</b><br>Free, on a grid with swing, or Euclidean. It follows a MIDI clock.</td>
<td align="center" valign="top" width="25%"><img src="docs/img/screen-chords.png" width="200" alt="Four boxes with chord names, the first one lit"><br><b>Hold one key, get the chords</b><br>13 progressions, or one that drifts for ever. Plain, jazzy or stark.</td>
<td align="center" valign="top" width="25%"><img src="docs/img/screen-waves.png" width="200" alt="Rows of small wave pictures, some lit"><br><b>Pick waves by eye</b><br>128 wavetables, all on the FM-1. Light the ones you like.</td>
<td align="center" valign="top" width="25%"><img src="docs/img/screen-engines.png" width="200" alt="Five engines, each with its own mark"><br><b>Mix five engines</b><br>FM, wavetables, plucks, noise and voices, on one map.</td>
</tr>
</table>

- **Four ways to choose the next grain:** a loop that slowly changes, a chain of like sounds, a scatter, or one smooth gliding voice.
- **Always in key:** 13 scales. Grains leap about on them, so one held note becomes a tune.
- **Your own progressions:** press REC and play them in, one key a chord. Up to eight.
- **Expressive over MIDI:** velocity, sustain pedal, pitch bend and mod wheel.
- **Slow swells and long tails:** a note can take 5 seconds to come and 10 to go, its grains and all.
- **Effects with character:** drive, an old sampler's crunch, an echo that wobbles or keeps time, and space. A compressor keeps it even, and a limiter keeps it clean.
- **16 scenes to start from**, and 16 places for your own. Save while it plays: the sound dips for a moment, without a click.
- **Easy on the eyes:** phthalo green, and seven more color themes on [Base16](https://github.com/tinted-theming/home) lines. Large print, low motion, and text for a screen reader.

## Your first minute

1. Open the [emulator](https://bestchickcorea.github.io/pleroma/emu/) and click its screen.
2. Press **PLAY/STOP**. It plays a chord by itself. Your own keys change it.
3. Turn **SELECT** to hear the other scenes.
4. Turn **KNOB 1** and **KNOB 2** to move over the map.
5. Turn **ALGORITHM**: the same place, four ways to play it.

## Before you install

> **This is a beta. One real FM-1 has run it so far.** [What was tested, and what was not](docs/release-notes.md). Installing it is at your own risk.

- Make a full copy of your FM-1 with [M-Flasher](https://github.com/jvitkauskas/m-flasher) first, so you can always go back.
- The FM-1's firmwares share one place for what they save. Changing firmware can lose what another one kept.
- The firmware file is on the [releases page](https://github.com/BestChickCorea/pleroma/releases). The same pages, to open from disk, are in [`site/`](site/).

## Build and test

    git submodule update --init --recursive   # fm1-base and felucca-bsp
    ./build.sh                                # every test, then everything into site/
    tests/run_tests.sh                        # the tests alone

The plugin builds on its own, with CMake; it fetches [JUCE](https://juce.com):

    cmake -S plugin -B build/plugin -DCMAKE_BUILD_TYPE=Release && cmake --build build/plugin

The rest needs Python with Pillow (and numpy, to check the generated files), a C compiler, and Julius Vitkauskas's
[pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm): `FM1B_OPEN_TC` is its `bin/`, tested with 23.1.8-4. The emulator
needs Emscripten, or clang with a WASI C library.

| Path | What |
| --- | --- |
| `app/dsp/pl_engine.*` | The engine: clocks, picking, the five engines, the effects, and who runs what on which core. Portable C99 |
| `app/dsp/pl_scene.c` | Every parameter in one table, the scales, the 16 scenes |
| `app/dsp/corpus_data.h`, `wave_data.h` | The map and the wavetables. Generated: don't edit |
| `tools/generate_corpus.py` | Renders thousands of patches through the engine, measures them, keeps 256 that fill the map |
| `tools/generate_waves.py` | The wavetables, from formulas |
| `app/app.c`, `themes.inc`, `screen.inc`, `panel.inc` | The app on fm1-base: storage and the saver, colors, pages, controls |
| `app/tests/`, `tests/` | Simulator scripts; the engine's tests; the emulator's; what 0.2.1 stored, to upgrade from |
| `app/remote.inc`, `web/control/` | The controls over USB, and the page that shows them |
| `plugin/`, `tests/plugin/` | The VST3 and Audio Unit around the same engine, and its tests |
| `tools/pleroma-mcp/` | The helper for Claude, a Model Context Protocol server, and its tests |
| `web/`, `docs/guide.html`, `tools/make_*` | The pages and what fills them in |
| `base/` | fm1-base, a submodule |

A new map: `tools/generate_corpus.py --seed 8`, then `./build.sh`.

## Thanks

[fm1-base](https://github.com/charlesvestal/fm1-base) and its felucca-bsp (MPL-2.0), and Julius Vitkauskas's pi32v2-llvm. The idea of playing a
map of sounds comes from IRCAM's CataRT. The package carries three files from JieLi's AC79 SDK (Apache-2.0), as every FM-1 package does.

Unofficial: not made or endorsed by M-VAVE. MPL-2.0. The plugin is built with JUCE under the AGPL-3.0, so the built plugin as a whole is
under the [AGPL-3.0](https://www.gnu.org/licenses/agpl-3.0.html). VST is a registered trademark of Steinberg Media Technologies GmbH.
