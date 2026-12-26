// SPDX-License-Identifier: MPL-2.0
// What the controls do to the sound, and recipes: for the assistant (server.mjs, the tool "reference"). Every control
// named `like.this` is one of the firmware's: test_mcp.mjs checks them.
export const REFERENCE = {
  overview: `Pleroma plays tiny sounds ("grains", 30 ms to 1 s) that lie on a map. Left is dark and right is bright, down is calm and up is noisy and snappy. For each note held, a clock keeps choosing one of the 256 sounds near the cursor and plays it at that note's pitch. There are no samples: each is a small synth patch.

In order of how much they change the sound:
1. Where the cursor is (map.x, map.y) and how far grains may stray from it (map.scatter). Small moves are gentle, and a glide across the map is a filter sweep and more.
2. How the next grain is chosen (pick), and how often (grain.rate, or rhythm).
3. How long each lasts (grain.stretch): short is plucked and gappy, full is a pad.
4. Which kinds of sound are on (engines, and which wavetables are lit).
5. Notes and scale, then effects.

It holds four notes. Nothing sounds until a note is held or PLAY is on.`,
  map: `map.x: dark to bright, 0 to 255. map.y: calm to noisy, 0 to 255. map.scatter is the circle's radius in the same units: 0 takes only the nearest sound, 30 to 60 is a family of like sounds, over 90 mixes most of the map.

The engines overlap, but lean to places: noise lies mostly high and to the left (breath, rumble, hiss), plucks to the right (strings, wood, snares higher up), voices from dark to the middle, FM and wavetables nearly everywhere.
- Low left: subs, soft hums, dark vowels.   - Low right: glassy tones, bright strings.
- Upper left: rumble, breath, wind.         - Upper right: snares, clicks, sparks.

explore_map lists what is under the cursor. With some engines off, a grain comes from the nearest of those left, so the circle can reach further than it looks.

move lets the cursor wander by itself: ORBIT is a circle (cyclic, like an LFO), WANDER a slow drift. move.speed and move.size shape it. Under 15 of speed is slow enough for ambient.`,
  picking: `pick:
- LOOP: eight choices repeated, so it makes riffs. loop.change is how often one is swapped (0% repeats for ever, 5 to 10% evolves). new_loop deals eight new ones.
- CHAIN: each grain is chosen to be like the one before. Smooth drones that evolve.
- SCATTER: any in the circle, nearer ones more often. Clouds, rain, texture.
- SMOOTH: no grains at all. One steady FM voice a note glides over the map: leads and pads. Then grain.rate, grain.stretch, map.scatter and the engines do nothing.`,
  grains: `grain.rate: grains a second, 5 to 80, when rhythm is FREE. Under 10 are separate hits, 10 to 25 a flutter, over 30 one texture.
grain.stretch: NATURAL lets each die away as it likes, FULL makes it last until the next. Slow rate with FULL is a pad; fast with NATURAL is dry and busy.
grain.clocks: SHARED makes a chord pulse together, OWN lets each note run free, which blurs chords into a cloud.
map.pressure: how much leaning on a key of the FM-1 widens the scatter.
fade.attack and fade.release are the whole note's, not a grain's: how long it swells (to 5 s) and how long it goes on after it is let go (30 ms to 10 s), its grains and all. For a pad 0.4 to 1 s in and 1 to 4 s out; for drums and plucks NONE and 80 MS. While old notes die away they take up some of the four voices, and a new one takes the faintest's.`,
  rhythm: `rhythm: FREE (grain.rate), GRID (every step sounds) or EUCLID (euclid.hits spread evenly over euclid.steps).
rhythm.tempo is in BPM. rhythm.step is a step's length: 1/16 is usual. rhythm.swing delays every second step: 30 to 55% swings. A MIDI clock coming in takes the tempo over.
Good patterns: 3 in 8, 5 in 8, 7 in 16, 5 in 13, 11 in 16, 4 in 9. euclid.rotate moves the start. euclid.accent makes the first hit stand out: 30 to 60% gives a pulse.
For a beat: LOOP, GRID or EUCLID, stretch low, cursor up and to the right, noise and pluck on.`,
  notes: `notes.scale keeps every note in notes.key, the person's own included. OFF leaves them alone.
notes.spread lets grains leap up to that many semitones above the note, on the scale. With LOOP that turns one held key into a tune; +12 or +24 with a pentatonic always sounds sweet. With NONE all grains play the note itself.
notes.transpose moves everything, before the scale.
notes.velocity is how much a MIDI keyboard's harder strokes are louder; the FM-1's own keys are all alike. From a MIDI keyboard the sustain pedal holds notes, the wheel bends two semitones, and the mod wheel or pressure widens the scatter by map.pressure.
Four notes at most: a fifth takes the oldest one's place.`,
  chords: `chords.progression plays a chord progression from one held note: that note is home, chord 1, and starts it over. The numbers are steps of the scale: 1-5-6-4 is C G Am F from C in MAJOR, and Cm Gm Ab Fm in MINOR. notes.scale sets the mood; notes.key does nothing while a progression runs. With the scale OFF it is major, or minor if a minor chord is held. DRIFT chooses each next chord itself and never repeats.
chords.each is how long a chord stays, at rhythm.tempo (in FREE too). chords.type: TRIAD plain, SEVENTH and NINTH richer and jazzier, SUS open and undecided, FIFTH hard and neutral. chords.voicing: SMOOTH moves as little as it can, WIDE spreads low and high, BLOCK slides the whole shape, as in house music.
Bright and familiar: 1-5-6-4, 1-6-4-5, 1-4. Wistful: 6-4-1-5. Epic, in MINOR: 1-6-3-7, 1-7-6-7. Flamenco, in MINOR or PHRYGIAN: 1-7-6-5. Jazz: 2-5-1 with SEVENTH or NINTH, CIRCLE. Ambient: DRIFT with NINTH, 4 BARS. Also CANON and 12 BARS.
Any other, up to eight chords, can be given as its steps: chords.progression 1-4-6-2 writes it as MINE. On the FM-1 the person can play it in: ARP four times with MINE chosen, REC, then one key a chord, home first, and REC again.
To play one: set it, then play_chord with one note, such as notes ["C3"], and hold.`,
  waves: `The wavetable engine takes only the lit waves, each grain the one nearest its own in brightness, so the map stays true. Families of eight: CLASSIC (sine to saw), PULSE, ORGAN, VOCAL, CHANT, GLASS, WIRE, HOLLOW, STRING, REED, SYNC, PHASE, FOLD, TORN, CHIP, BITS.
Soft: ORGAN, HOLLOW, CLASSIC. Human: VOCAL, CHANT. Bright and thin: GLASS, WIRE, REED. Aggressive: SYNC, FOLD, TORN. 8-bit: CHIP, BITS, PULSE.
It is only heard with WAVETABLE among the engines.`,
  effects: `In this order: fx.drive (to 30 warms, over 60 dirt), fx.crush (an old sampler: 20 to 40 grit, over 70 broken), fx.echo (two tapes that wobble; fx.echo_time is TAPE, free of the tempo, or a note length that keeps to rhythm.tempo, and 1/8+DOT is an eighth on the left and a dotted one on the right), fx.space (the room; over 90 is a cathedral). Each is OFF at 0. level is the scene's loudness: turn it down when raising drive or rate.
Last comes fx.compress, which evens out loud and quiet: 30 to 50% is gentle, over 80% dense, and brings up echoes and tails; OFF is the most lively. A limiter after it is always on, so nothing clips.`,
  words: `What people ask for, and what usually does it. Move a little, then ask.
- darker: map.x down 30 to 60. brighter: up. softer, calmer: map.y down. harsher, busier: map.y up.
- warmer: map.x down a little, fx.drive 20 to 30, fx.crush off.
- smoother: pick CHAIN, grain.stretch up, map.scatter down. choppier: grain.stretch down.
- slower: grain.rate or rhythm.tempo down. denser: grain.rate over 30, grain.clocks OWN.
- more alive: move WANDER, loop.change 10 to 20%, map.scatter up. steadier: the opposite.
- softer beginnings: fade.attack up. notes that ring on, less abrupt: fade.release up.
- echoes that clash with the beat: fx.echo_time 1/8+DOT or 1/8 DOT.
- dreamy, further away: fx.space 90, fx.echo 60, grain.stretch up. drier, closer: both under 15.
- more melodic: pick LOOP, a scale, notes.spread +12. simpler: notes.spread NONE.
- lo-fi: fx.crush 40, fx.drive 30, PULSE or CHIP waves.
- more human: engines VOICE and WAVETABLE, waves VOCAL and CHANT.
- metallic: engine FM alone or with PLUCK. wooden: PLUCK alone, map.y about 90.
- more even, fuller, punchy as a record: fx.compress up. more dynamic: down.
- sadder: notes.scale MINOR. happier: MAJOR. more harmony, a song: chords.progression.
- quieter, louder: level.`,
  recipes: `Start each with start_plain or a scene near it, then play_chord to hear it.
- Slow pad: pick CHAIN, grain.rate 12/S, grain.stretch FULL, map.x 90, map.y 60, map.scatter 35, move WANDER, move.speed 10, fade.attack 600 MS, fade.release 2.5 S, fx.space 90, fx.echo 40.
- Music box: engines PLUCK and FM, pick LOOP, rhythm EUCLID, steps 16, hits 11, grain.stretch 8%, map.x 175, map.y 100, scale MAJ PENTA, notes.spread +24, fx.echo 50.
- Rain on glass: engines FM, WAVETABLE and PLUCK, waves GLASS and WIRE, pick SCATTER, grain.rate 16/S, grain.clocks OWN, map.x 190, map.y 70, grain.stretch 10%, fx.space 75.
- Broken radio: engines all but PLUCK, waves CHIP and BITS, rhythm EUCLID, steps 16, hits 9, map.x 170, map.y 190, map.scatter 85, loop.change 30%, fx.drive 70, fx.crush 70.
- Sub groove: engines FM and WAVETABLE, waves CLASSIC and ORGAN, map.x 35, map.y 45, map.scatter 30, rhythm GRID, step 1/8, notes.transpose -12, grain.stretch 70%, fx.drive 50.
- Choir: engines VOICE and WAVETABLE, waves VOCAL and CHANT, pick CHAIN, grain.rate 30/S, grain.clocks OWN, grain.stretch 94%, map.x 90, map.y 80, move ORBIT, move.speed 15, fx.space 90, level 80.
- House chords: engines FM and WAVETABLE, pick LOOP, rhythm EUCLID, steps 16, hits 7, rhythm.tempo 122, scale MINOR, chords.progression 1-7-6-7, chords.type NINTH, chords.voicing BLOCK, grain.stretch 25%, map.x 110, map.y 80, fx.compress 60%.
- Endless hymn: engines VOICE and WAVETABLE, waves ORGAN and CHANT, pick CHAIN, grain.rate 20/S, grain.stretch FULL, map.x 90, map.y 40, scale MAJOR, chords.progression DRIFT, chords.each 2 BARS, chords.type NINTH, chords.voicing WIDE, fx.space 100.
- Hand percussion: engines PLUCK and NOISE, pick LOOP, rhythm EUCLID, steps 8, hits 5, map.x 160, map.y 200, map.scatter 60, grain.stretch NATURAL, rhythm.swing 35%.
- Gliding lead: pick SMOOTH, move ORBIT, move.speed 20, move.size 85, fx.echo 45, fx.space 60; one note at a time.`,
  trouble: `- Silent: no note is held and PLAY is off (play_chord), MASTER is down, or level is 0.
- fm1_status says some notes were left out, or notes drop: it is too busy. Lower grain.rate, fx.space, or play fewer notes.
- A control does nothing: it depends on another. grain.rate needs rhythm FREE; tempo, step and swing need GRID or EUCLID (tempo also times a chord progression and a synced echo); chords.* need a progression; euclid.* needs EUCLID; loop.change needs pick LOOP; move.speed and move.size need move.
- "Kept, not written yet": settings changed on the FM-1 wait for silence, and so does a save that failed. Stop the sound and wait before switching off. (Before 0.5.2 every save waited for silence.)
- The FM-1 isn't found: it must run Pleroma 0.2 or later. On Windows only one program can use its MIDI port: close the installer page.`,
};
