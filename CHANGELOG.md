# Changelog

Changes to Pleroma, newest first. Each release's own notes are in [docs/release-notes.md](docs/release-notes.md).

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
