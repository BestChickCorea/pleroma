<!-- What was tried on a real FM-1 and with which build, and what was not. Update it before each release. -->
# Pleroma 0.1.0-beta

The first build. **It has not yet run on a real FM-1.** [Play it in your browser](https://bestchickcorea.github.io/pleroma/emu/): that is the firmware itself, with sound.
To try it on an FM-1 is at your own risk. Make a full copy with [M-Flasher](https://github.com/jvitkauskas/m-flasher) first.

### Its siblings' controls

SELECT is the scene, PLAY/STOP lets it play by itself, SEL + PLAY taps the tempo, SEL + ARP latches, SEL + SAVE starts from a plain
scene, SEL + FX compares. The screen reads in the same order as on FM 101 and Subtract 101. The map is Pleroma's own.

### Tested on a computer

* The engine: pitch, every patch over the keyboard, grain rates, Euclidean patterns, scales, picking, notes and latch, shedding,
  MIDI clock, one core against two bit for bit, and 3,000 random settings.
* The panel, saving only in silence, a failed write, and power-off, in the simulator. The emulator, in Chrome.
* The device build's own checks: size, RAM code, no software doubles, no 64-bit multiplies beside loads.

### Not yet tested on an FM-1: all of it

- [ ] Starts, and both cores run (GLO shows the load and the cores)
- [ ] The load with F06 and F16, four notes held, SPACE and ECHO up, GRAIN RATE full. Under 60 % is comfortable
- [ ] Every key, knob and button; pressure on the lowest 20 keys
- [ ] Saving: no click, no flash, and still there after a power-off
- [ ] The screen's colours: an older panel, and a newer one (GLO, SCREEN SPEED if it shows noise)
- [ ] MIDI notes and clock over USB and TRS
- [ ] The way out: REC held at power-on, then another firmware installed
- [ ] The scenes' loudness beside each other, on headphones and on the speaker

### Your saved scenes

Nothing to carry over yet. Another firmware's saves can be overwritten: back up first.
