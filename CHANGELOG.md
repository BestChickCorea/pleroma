# Changelog

Changes to Pleroma, newest first. Each release's own notes are in [docs/release-notes.md](docs/release-notes.md).

## 0.6.0-beta - 2026-12-26

### Added

- **The plugin:** a VST3 and an Audio Unit, and an app, for macOS and Windows, around the firmware's own engine. All 48 controls can be
  automated; the tempo and the steps can follow the host. `plugin/`, built and tested on GitHub with each release.
- The web page, the guide, the installer and the emulator lead to it.

### Changed

- The firmware is as in 0.5.2. The names of the controls and the color themes moved to files that the plugin reads too.

## 0.5.2-beta - 2026-12-25

### Fixed

- **A scene saved while something sounds is written at once.** It waited for silence, so with PLAY or the latch on it stayed KEPT, and
  switching off lost it. The sound is held down for a moment, everything that waits is written in that one pause, and it comes
  up again; the notes and the rhythm go on underneath. Settings changed on their own still wait for silence.

### Tests

- The dip: down and up in 8 ms without a step, and the sound after it bit for bit what it would have been. Saves with a key held, with
  PLAY on, with SAVE held down, and with a flash that fails.

## 0.5.1-beta - 2026-12-25

### Faster

- **The screen sends only the strips that changed.** All of it went out some 20 times a second, 77 ms each time on a newer FM-1's
  slower screen, and knobs and buttons waited meanwhile. Now nothing goes out while nothing moves, but for a refresh every two
  seconds; over the panel tests, a tenth of what it was.

### Fixed

- The circle on the map widens with the mod wheel and MIDI pressure too, as the sound does.
- With SMOOTH, eight more knobs that do nothing are gray (the rhythm, its steps, CLOCKS, PRESSURE, NOTE SPREAD, the engines), and so is
  TEMPO while a MIDI clock leads, and a chord of your own past LENGTH.
- The helper for Claude said "Silent" while notes let go were still dying away.

### Changed

- Why a control does nothing just now is said once, by the firmware, and asked over USB (`0D WHY`) by the page of controls and the
  helper, which each had a list of their own. STATE ends with how many notes sound or die away. Both are additions.
- One copy each of the text and note-name helpers, of a step's length and of the circle's size; a note's fade times are worked
  out once a block, not four times. The sound is 0.5.0's bit for bit.
- The guide's pictures are kept compressed: 0.1 MB, not 3. The engine's tests run beside the others.

### Tests

- At 494 moments of the panel tests the screen is the same, pixel for pixel, as when all of it is always sent.
- In 768 random settings, a control called idle changes nothing, bit for bit; and every control is heard in some.

## 0.5.0-beta - 2026-12-24

### Added

- **Your own chord progressions**: MINE, the last on the list, up to eight chords. ARP a fourth time opens its page; REC there writes
  it from the keys, home first. The helper for Claude takes one as "1-4-6-2".
- **MIDI**: velocity (with VELOCITY, on ENV's second page), the sustain pedal, pitch bend (two semitones), and the mod wheel or
  channel pressure, which widen the scatter as leaning on a key does. Reset All Controllers.
- **A knob that does nothing just now is drawn gray**, and says what it needs when it is turned.
- Over USB: `notes.velocity`, `chords.length`, `chords.mine_1` to `chords.mine_8`.

### Fixed

- Keys of a held chord come up one by one. With a progression, home moved to the next of them for that moment, and with a long
  release the wrong chord died away. Home moves now only if a key stays down 0.15 s longer.

### Changed

- Scenes kept by earlier versions start with VELOCITY OFF, so they play as they did.

### Tests

- The pedal, bend, velocity and chords lifted finger by finger; a progression written by hand and by playing; an update from 0.4.0.
  Without a progression the sound at velocity 100 is 0.4.0's bit for bit.

## 0.4.0-beta - 2026-12-24 (not released)

### Added

- **ATTACK and RELEASE**, on a second ENV page: up to 5 s in and 10 s out. A note let go keeps its grains coming while it dies
  away. A new note takes a free place, then the faintest dying one's, then the oldest held one's.
- **ECHO TIME**, on the second FX page: 1/16 to 1/4 at the tempo (the MIDI clock's too), or TAPE, as it always was. The echo's
  memory is 835 ms a side, not 557. A time that does not fit halves.
- Over USB: `fade.attack`, `fade.release`, `fx.echo_time`.

### Changed

- The limiter's meter shows peaks it has just caught, for about a second, and READY when there are none. It read 0 DB nearly
  always, as if it were off: a peak is over before the screen looks.
- Six of the built-in scenes have fades now (GLASS RAIN, CHOIR SWARM, BOWED METAL, SLOW BREATH, SMOOTH ORBIT, FULLNESS), and in the
  seven with a rhythm the echo keeps time. With NONE, 80 MS and TAPE the sound is 0.3.0's bit for bit.
- A scene is stored in 96 bytes and says how many parameters it holds, so later ones need no new size. Scenes and backups of
  0.3.0 and before are brought over and sound as they did.
- MIDI's All Notes Off lets go, with the release; All Sound Off is at once.

### Tests

- The time of every fade, in every way of picking and rhythm; places taken without a click; the echo's time on each side at nine
  tempos; an update from 0.3.0 as well.

## 0.3.0-beta - 2026-12-24 (not released)

### Added

- **Chord progressions**, the third ARP page. One held key is home, and the chords follow on the scene's scale: 13
  progressions, or DRIFT, which chooses as it goes. EACH LASTS, CHORD (triad to ninth) and VOICING shape them. With steps
  to count (GRID, EUCLID) a chord changes exactly with one.
- **A compressor** (COMPRESS), on the second FX page with LEVEL and three meters. The built-in scenes start at 50%: a
  single note is now about 3 dB under a full chord, not 5. It keeps what a chord's loudness was, within 1 dB on average.
- **A limiter**, always on, in place of the soft clip at the end. It hears 0.7 ms ahead, and nothing passes its ceiling.
- Over USB: `chords.progression`, `chords.each`, `chords.type`, `chords.voicing`, `fx.compress`. The messages are as before.
- The helper for Claude knows the chords, and takes other words for some controls (reverb, delay, compression, volume).

### Changed

- A scene is stored in 80 bytes, not 64, with room for more. Scenes and backups of 0.2.1 and before are brought over, with the
  compressor off, so they keep their sound. **An earlier Pleroma can't read the new ones:** it shows U01 to U16 as EMPTY.

### Fixed

- HITS could be set above STEPS, where nothing changed.
- SEL + SAVE's plain scene kept the last scene's name. It is INIT now.
- In the first second after switching on, the first note of a GRID or EUCLID scene could come up to a step late.
- The helper for Claude: a chord "for 2 seconds" while PLAY was on went on, though it said it had ended. It says so now.

### Tests

- Every chord on every scale from every key; the time of each change in every rhythm; 4,000 random keys, latches and
  progressions with no note left hanging; the limiter against 40 dB too much; the compressor.
- `app/tests/upgrade.txt`: an FM-1's flash, and a backup, as 0.2.1 itself wrote them (`tests/data`).

## 0.2.1-beta - 2026-12-24

### Fixed

- **Timers that could take a stamp from just now for one from weeks ago.** The FM-1's clock can move on by a millisecond
  between a frame reading it and a button, key or knob in that frame being stamped. Unsigned, `now - stamp` then wraps to
  about 4 billion. These go through `ms_since()` now (`app/app.c`), which counts such a stamp as 0 ms ago. On a real FM-1
  this could now and then make:
  - a quick tap of GLO open the large print instead of the settings (`ui.glo_at`);
  - the lights go out for one frame while a save waits and a knob is turned (`sv.touched`). Nothing was written early;
  - the screen reader say a knob's value while it was still turning, not once it was still (`ann_later`, `ann_tick`).

  `sv.dark_at`, stamped `now | 1u`, could not slip, as frames are 16 ms apart. It uses `ms_since()` too.

  Nothing else changes: no message, control name, saved data or behavior.

  Pleroma has no "the computer has gone" timer, where this was first found (Ohmblobs). The computer's messages press a
  button whole, SEL included, and hold nothing down.

### Tests

- `app/tests/timers.txt`: SEL + a button from the computer, SEL + a knob while the computer talks, a tap and a hold of GLO,
  and the screen reader's lines, at each moment of a frame.
- The simulator's scripts run a second time with a clock that turns in the middle of a pass
  (`tests/timers/ticking_cc.py`). The usual simulator's stands still there, and passed the old code; this one fails it.
