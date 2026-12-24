<!-- What was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# Pleroma 0.2.0-beta

**It has not yet run on a real FM-1.** [Play it in your browser](https://bestchickcorea.github.io/pleroma/emu/): that is the firmware itself, with sound.
To try it on an FM-1 is at your own risk. Make a full copy with [M-Flasher](https://github.com/jvitkauskas/m-flasher) first.

### New

* Controls on a computer: the map with a cursor to drag, and every control on one page, live. On the
  [installer page](https://bestchickcorea.github.io/pleroma/install/#controls) for an FM-1 over USB, and under the [emulator](https://bestchickcorea.github.io/pleroma/emu/#controls).
* Undo, Compare, Save with a name, and all 128 wavetables at once, there.
* The installer is on the web page.

### If you have 0.1.0-beta

Scenes and settings are kept: they are stored as before.

### Tested on a computer

* The engine: pitch, every patch over the keyboard, grain rates, Euclidean patterns, scales, picking, notes and latch, shedding,
  MIDI clock, one core against two bit for bit, and 3,000 random settings.
* The panel, saving only in silence, a failed write, and power-off, in the simulator. The emulator, in Chrome.
* The controls over USB, against the firmware in the emulator, and their page in Chrome.
* The device build's own checks: size, RAM code, no software doubles, no 64-bit multiplies beside loads.

### Not yet tested on an FM-1: all of it

- [ ] Starts, and both cores run (GLO shows the load and the cores)
- [ ] The load with F06 and F16, four notes held, SPACE and ECHO up, GRAIN RATE full. Under 60 % is comfortable
- [ ] Every key, knob and button; pressure on the lowest 20 keys
- [ ] Saving: no click, no flash, and still there after a power-off
- [ ] The screen's colors: an older panel, and a newer one (GLO, SCREEN SPEED if it shows noise)
- [ ] The Controls tab over USB: connect, drag the cursor, turn a knob on the FM-1, save
- [ ] MIDI notes and clock over USB and TRS
- [ ] The way out: REC held at power-on, then another firmware installed
- [ ] The scenes' loudness beside each other, on headphones and on the speaker

### Your saved scenes

Another firmware's saves can be overwritten: back up first.
