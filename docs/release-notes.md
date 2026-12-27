<!-- What was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# Pleroma 0.6.0-beta

**Pleroma is a plugin too: a VST3 and an Audio Unit, for macOS and Windows.** The same sound engine, with the whole map and every
control in one window, no FM-1 needed. The firmware sounds and works as it did in 0.5.2-beta.

**This is a beta.** The plugin has passed its own tests, and the checks that Apple and plugin makers use, on an Intel Mac and a Windows PC at GitHub.
It is built for Apple chips too, but has not run on one yet, and nobody has played it in a DAW yet. For the firmware, one real FM-1 has run 0.5; [play it in your browser](https://bestchickcorea.github.io/pleroma/emu/) first.
To try it on an FM-1 is at your own risk. Make a full copy with [M-Flasher](https://github.com/jvitkauskas/m-flasher) first.

### The plugin

* **macOS 11 or later:** `Pleroma-0.6.0-beta-macOS.pkg`. It installs the Audio Unit, the VST3 and an app. It isn't signed with a paid Apple
  certificate, so open it once, press Done, then go to System Settings, Privacy & Security, and press Open Anyway.
* **Windows 10 or later, 64-bit:** `Pleroma-0.6.0-beta-Windows.zip`. Copy `Pleroma.vst3` into `C:\Program Files\Common Files\VST3`.
* It follows your project's tempo and lays the steps on its beats. Every knob can be automated.
* It has the 16 scenes, the 128 waves, the chord progressions and the 8 color themes. Your own scenes are files; the FM-1 can't read them yet.
* It is built with [JUCE](https://juce.com), so the plugin as a whole is under the AGPL-3.0. Pleroma's own source stays MPL-2.0.

[How to install and use it](https://bestchickcorea.github.io/pleroma/manual/#plugin)

### New in 0.5

* **Chord progressions from one key.** Press ARP three times, choose a progression, and hold a key: it is home, and the chords
  follow. 13 to choose from, DRIFT, which makes them up as it goes, or your own: press REC and play them in. [How it works](https://bestchickcorea.github.io/pleroma/manual/#chords)
* **A compressor**, so a single note and a full chord are closer in loudness. Press FX twice for its knob and the meters.
* **A limiter**, always on: nothing clips.
* **Notes that swell and die away.** Press ENV twice for ATTACK and RELEASE. Six of the built-in scenes use them.
* **More from a MIDI keyboard:** velocity, sustain pedal, pitch bend, mod wheel.
* **Gray knobs:** one that does nothing just now is gray, and says what it needs when you turn it.
* **An echo in time.** ECHO TIME, on the second FX page, follows the tempo. The built-in scenes with a rhythm use it.
* The helper for Claude, Pleroma.mcpb, knows about chords. If you have it already, install the new one over it.

### Fixed in 0.5

* Saving while something plays: the sound dips for a moment and the scene is written, instead of waiting for silence.
* The screen sends only what changed, so knobs and buttons wait less.
* The circle on the map follows the mod wheel.
* HITS no longer goes past STEPS.
* SEL + SAVE's plain scene is called INIT, not by the last scene's name.
* The first note after switching on is on time.
* The helper says when a chord won't end by itself, and knows what reverb is.

### If you have an earlier beta

Your scenes and settings are kept, and your scenes sound as they did: the new controls start where they change nothing. **There is no way back for
new scenes:** an earlier Pleroma shows U01 to U16 as EMPTY. Make a backup on the installer page before you update.

More in the [changelog](https://github.com/BestChickCorea/pleroma/blob/main/CHANGELOG.md).

### Tested on a real FM-1, with 0.5.0-beta

* It starts, and both cores run. It was updated from an earlier beta.
* The load with four notes held: 10 to 13 % in all 16 scenes. With a progression of ninths changing every beat, a 10 s release and
  everything turned up: 14 to 16 %. Nothing was dropped.
* A long release goes on after the notes are let go, and silence ends it at once.
* The controls over USB, by way of the helper for Claude: your own progression, fades, the echo's time, scenes changed while they
  play, undo. What waits to be written is written in silence.

### Tested on a computer, with this version

* The plugin: the same sound at every buffer size, in tune at every sample rate from 44.1 to 192 kHz, steps on the project's beats at five
  tempos and through loops, its state saved and restored, two at once, and random settings. Then pluginval at its strictest, on macOS
  and Windows, and Apple's auval.
* The engine: pitch, every patch over the keyboard, rhythms, scales, chords, progressions, the compressor and limiter, fades, the echo's time, notes and latch,
  shedding, MIDI clock, one core against two bit for bit, and 3,000 random settings.
* The panel, saving only in silence, a failed write, and power-off, in the simulator, twice: once with a clock that turns in the middle of a frame.
* The update from 0.2.1, 0.3.0 and 0.4.0: their stored scenes and settings, and backups they made.
* The controls over USB and the helper for Claude, against the firmware in the emulator. Their page, and the emulator, in Chrome.
* The device build's own checks: size, RAM code, no software doubles, no 64-bit multiplies beside loads.

### Not yet tested on an FM-1

- [ ] By ear: the loudness, and no click when new keys take the place of fading ones
- [ ] Saved scenes carried over from an earlier version (on a computer only)
- [ ] Every key, knob and button by hand; pressure on the lowest 20 keys
- [ ] A save with PLAY on: one short, clean dip, and the scene there after a power-off
- [ ] A saved scene still there after a power-off, with no click or flash while it is written
- [ ] The screen's colors: an older panel, and a newer one (GLO, SCREEN SPEED if it shows noise)
- [ ] The Controls tab over USB in Chrome
- [ ] GLO: a tap is the settings every time, a hold is the large print
- [ ] MIDI notes, clock, pedal and wheels over USB and TRS
- [ ] The way out: REC held at power-on, then another firmware installed

### Your saved scenes

Another firmware's saves can be overwritten: back up first.
