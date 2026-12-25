<!-- What was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# Pleroma 0.2.1-beta

**It has not yet run on a real FM-1.** [Play it in your browser](https://bestchickcorea.github.io/pleroma/emu/): that is the firmware itself, with sound.
To try it on an FM-1 is at your own risk. Make a full copy with [M-Flasher](https://github.com/jvitkauskas/m-flasher) first.

### Fixed

Three timers could now and then misread an event from the same moment as an old one:

* A quick tap of GLO could open the large print instead of the settings.
* The lights could go out for an instant when a knob was turned while a save waited. Nothing was saved early.
* The screen reader could say a knob's value while it was still turning.

They were found by reading the code and shown in the simulator, not on an FM-1. More in the
[changelog](https://github.com/BestChickCorea/pleroma/blob/main/CHANGELOG.md).

### New

* A helper for Claude, Pleroma.mcpb: play and shape the FM-1 by asking. It works with 0.2.0-beta too.
  [How to set it up](https://bestchickcorea.github.io/pleroma/manual/#claude)

### If you have an earlier beta

Scenes and settings are kept: they are stored as before.

### Tested on a computer

* The engine: pitch, every patch over the keyboard, grain rates, Euclidean patterns, scales, picking, notes and latch, shedding,
  MIDI clock, one core against two bit for bit, and 3,000 random settings.
* The panel, saving only in silence, a failed write, and power-off, in the simulator. The emulator, in Chrome.
* Every simulator test twice, the second time with a clock that turns in the middle of a frame.
* The helper for Claude, against the firmware in the emulator.
* The controls over USB, against the firmware in the emulator, and their page in Chrome.
* The device build's own checks: size, RAM code, no software doubles, no 64-bit multiplies beside loads.

### Not yet tested on an FM-1: all of it

- [ ] Starts, and both cores run (GLO shows the load and the cores)
- [ ] The load with F06 and F16, four notes held, SPACE and ECHO up, GRAIN RATE full. Under 60 % is comfortable
- [ ] Every key, knob and button; pressure on the lowest 20 keys
- [ ] Saving: no click, no flash, and still there after a power-off
- [ ] The screen's colors: an older panel, and a newer one (GLO, SCREEN SPEED if it shows noise)
- [ ] The Controls tab over USB: connect, drag the cursor, turn a knob on the FM-1, save
- [ ] The helper for Claude over USB
- [ ] GLO: a tap is the settings every time, a hold is the large print
- [ ] MIDI notes and clock over USB and TRS
- [ ] The way out: REC held at power-on, then another firmware installed
- [ ] The scenes' loudness beside each other, on headphones and on the speaker

### Your saved scenes

Another firmware's saves can be overwritten: back up first.
