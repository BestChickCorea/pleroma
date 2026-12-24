# Pleroma

A grain synthesizer firmware for the M-VAVE FM-1 that stores no samples. 256 tiny patches lie on a map, dark to bright and
calm to noisy. A clock keeps playing the ones around your cursor, at the pitch of the keys you hold. Inspired by IRCAM's
CataRT. Unofficial: not made or endorsed by M-VAVE. MPL-2.0.

> **Status: 0.1.0-beta, the first build. It has not yet run on a real FM-1.** Everything below was tested on a computer: the
> engine, the panel in the simulator, and the browser emulator. Make a full copy of your FM-1 with
> [M-Flasher](https://github.com/jvitkauskas/m-flasher) before you install it. It is at your own risk.

<img src="docs/img/screen-map.png" width="240" alt="The map: 256 marks, a crosshair and a circle"> <img src="docs/img/screen-notes.png" width="240" alt="A scale on a piano octave"> <img src="docs/img/screen-waves.png" width="240" alt="Wavetables as pictures">

* **Five engines** on one map: FM with a wavefolder, wavetables, plucked strings, tuned noise, vowels
* **128 wavetables**, chosen by their pictures, all on the FM-1
* **Four ways to play it:** a loop that slowly changes, a chain of like sounds, a scatter, or one smooth voice
* **Rhythm:** free from 5 to 80 grains a second, a grid with swing, or Euclidean patterns. It follows a MIDI clock
* **Scales** for your notes, and grains that leap about on them
* Drive, crush, a wobbly echo, and space
* Four notes, PLAY to leave it running, a latch, 16 scenes and 16 of your own
* Phthalo green, and seven more colour themes on [Base16](https://github.com/tinted-theming/home) lines; large print; a screen reader's text

## Try it

**[Play it in your browser](https://bestchickcorea.github.io/pleroma/emu/)**, or start at [the web page](https://bestchickcorea.github.io/pleroma/). The controls sit where they do on its siblings,
[FM 101](https://bestchickcorea.github.io/fm-101/) and [Subtract 101](https://github.com/BestChickCorea/subtract-101): SELECT is the sound, PLAY runs it, SAVE, SELECT and SAVE keep it.

The same pages are in [`site/`](site/): download a page, open it in your browser.

| File | What |
| --- | --- |
| `Pleroma Emulator.html` | The firmware itself, in the browser, with sound. No FM-1 needed |
| `Pleroma Guide.html` | How to play it |
| `Pleroma Installer.html` | Back up, then install over USB (Chrome or Edge) |
| `pleroma.fwsc` | The firmware package alone |

The FM-1's firmwares share one place for what they save, so changing firmware can lose what another one kept. Back up first.

## Build and test

    git submodule update --init --recursive   # fm1-base and felucca-bsp
    ./build.sh                                # every test, then everything into site/
    tests/run_tests.sh                        # the tests alone

It needs Python with Pillow (and numpy, to check the generated files), a C compiler, and Julius Vitkauskas's
[pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm): `FM1B_OPEN_TC` is its `bin/`, tested with 23.1.8-4. The emulator
needs Emscripten, or clang with a WASI C library.

| Path | What |
| --- | --- |
| `app/dsp/pl_engine.*` | The engine: clocks, picking, the five engines, the effects, and who runs what on which core. Portable C99 |
| `app/dsp/pl_scene.c` | Every parameter in one table, the scales, the 16 scenes |
| `app/dsp/corpus_data.h`, `wave_data.h` | The map and the wavetables. Generated: don't edit |
| `tools/generate_corpus.py` | Renders thousands of patches through the engine, measures them, keeps 256 that fill the map |
| `tools/generate_waves.py` | The wavetables, from formulas |
| `app/app.c`, `themes.inc`, `screen.inc`, `panel.inc` | The app on fm1-base: storage and the saver, colours, pages, controls |
| `app/tests/`, `tests/` | Simulator scripts; the engine's tests; the emulator's |
| `web/`, `docs/guide.html`, `tools/make_*.py` | The pages and what fills them in |
| `base/` | fm1-base, a submodule |

A new map: `tools/generate_corpus.py --seed 8`, then `./build.sh`.

## Thanks

[fm1-base](https://github.com/charlesvestal/fm1-base) and its felucca-bsp (MPL-2.0), and pi32v2-llvm. FM operators and the
silent saver come from [FM 101](https://github.com/BestChickCorea/fm-101), the wavefolder from
[Hivegrind FM1](https://github.com/BestChickCorea/hivegrind-fm1). The package carries three files from JieLi's AC79 SDK
(Apache-2.0), as every FM-1 package does.
