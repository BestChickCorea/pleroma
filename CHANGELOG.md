# Changelog

Changes to Pleroma, newest first. Each release's own notes are in [docs/release-notes.md](docs/release-notes.md).

## 0.3.0-beta - 2026-12-24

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
