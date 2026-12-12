# Tuning

A clock can have a **tuning**: where each key sounds when it is not the usual twelve equal steps to the
octave. Just intonation, old keyboard temperaments, 19 or 31 steps to the octave, quarter tones,
Bohlen-Pierce, or any scale from a Scala file. Everything the clock's tracks play is in it: clips, what
their MIDI effects make of them, and the notes you play on a keyboard.

The tuning belongs to the clock, like the [key](KEYS.md), so two clocks can run side by side in two tunings.

## In the app

Click the key button on a clock's strip and open **Tuning**:

- **Twelve equal steps** is the usual tuning (no tuning).
- The presets: Just intonation, Pythagorean, Quarter-comma meantone, Werckmeister III, Kirnberger III, 5, 7,
  19, 22, 24, 31 and 53 equal steps, and Bohlen-Pierce.
- **Scala file...** loads a `.scl` file. Thousands of scales are published in that format. A keyboard
  mapping of the same name beside it (`bayati.scl` and `bayati.kbm`) is read too: it says which key the scale
  starts on, what pitch it is tuned to and, if it says so, which keys play which notes: a seven-note scale
  on the white keys only, say. Keys the mapping leaves out play nothing, and the piano roll marks them with
  an x.
- **Laid out from** picks the note the tuning starts on. That note keeps its usual pitch and the others
  are measured from it. A new tuning starts from the root of the clock's key, or from C.

- **Concert pitch** sets what the A above middle C sounds at: 440 Hz as usual, 432, 415 for baroque pitch,
  442 to 444 for orchestras that tune high. Every key moves by the same amount, in twelve equal steps or in
  any of the tunings above, and it stays when you change the scale. The [Tuner](TUNER.md) on a track of
  the clock measures against it.

A clock in a tuning or at another concert pitch shows ≈ after its key, and the tooltip names both.

## How the keys are laid out

A tuning is a list of steps above its root, in cents, the last one being the period (1200 for an octave).
A tuning with twelve steps keeps the keyboard as it is and moves each note a little. A tuning with another
number of steps repeats every that many keys: in 19 equal steps the octave is 19 keys up, and in a
five-note scale every key is a scale note and the octave is five keys up.

The piano roll follows: in a tuning with other than twelve steps each key is drawn light or dark by the
note it sounds nearest to, and the key where the tuning starts again carries the name of the note it
sounds (C4, C5 and so on), so the octaves are easy to find. Every other key shows how many cents it sits from
the nearest of the twelve usual notes (+14, -31) once the rows are tall enough to read, in any tuning.

## What plays it

Signalbox plays a tuned note as the nearest ordinary key plus a small pitch bend, with each note on a MIDI
channel of its own. That is MPE, the way [notes with their own bends](MPE.md) play. The tuning is applied
last, just before the instrument, so clips and MIDI effects (arpeggiator, chord, scale) keep working with
the notes as written.

- The built-in synth plays it as written.
- The built-in synth, the sampler (when it plays one file across the keys), every Faust instrument and the
  bundled WebAssembly pluck follow the tuning with nothing to set up: each voice takes the bend of its own channel. A sampler kit and the
  drum machine play each sound at its own pitch, so a tuning passes them by.
- AU, VST3 and CLAP instruments need MPE turned on, with the same bend range as the track (48 semitones
  unless you changed it). An instrument without MPE hears one channel's bend for all its notes and will
  sound wrong on chords.
- A MIDI output to hardware sends the same channels; set the output to "Channel: as played".
- Drum machines and samplers that map sounds to keys should stay on a clock without a tuning: in a tuning
  a note may play a neighbouring key.

## From the API

```js
await sb.clocks.setTuning({ clock: 'a', preset: '19equal' });
await sb.clocks.setTuning({ clock: 'a', preset: 'just', root: 62 });        // pure intervals from D
await sb.clocks.setTuning({ clock: 'a', cents: [240, 480, 720, 960, 1200], name: 'Five equal' });
await sb.clocks.setTuning({ clock: 'a', scala: fs.readFileSync('bayati.scl', 'utf8') });
await sb.clocks.setTuning({ clock: 'a', a4: 432 });                           // twelve equal steps at A = 432 Hz
await sb.clocks.setTuning({ clock: 'a', preset: 'meantone', a4: 415 });       // a scale and concert pitch together
await sb.clocks.setTuning({ clock: 'a' });                                    // twelve equal steps at 440 again
const { tunings } = await sb.clocks.tunings();                                // the presets, with their cents
```

```sh
signalbox clocks set-tuning a --preset meantone
signalbox clocks set-tuning a --cents '[200, 400, 700, 900, 1200]' --root 57
signalbox clocks tunings
```

- `root` is a key number (60 is middle C, 69 the A at 440 Hz). Default 60.
- `kbm` is the text of a Scala keyboard mapping to go with the scale; it sets `root` and `a4` itself, and
  `keys` when the mapping skips or reorders keys.
- `keys` is a keyboard map written out: for each key of a round starting at `root`, the note of the scale it
  plays (0 is the root's own note) or -1 for a key that stays silent. `[0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]`
  puts a seven-note scale on the white keys. After the last entry the map starts again `keysOctave` notes
  higher (left out: one period of the scale, or 12 without a scale). A map works without a scale too:
  `--keys '[0, 2, 4, 6, 8, 10]' --keys-octave 12` makes every key a whole tone.
- `firstKey` and `lastKey` are the lowest and highest key that play (0 and 127 when left out); the keys
  outside them stay silent. A `.kbm` file sets them too.
- `a4` is concert pitch in Hz, 380 to 480. Left out it is 440, so give it again when you change the scale.
- The clock's state has `tuning: {id?, name, root, cents, a4, keys?, keysOctave?}` while it has one (`cents` is empty when only
  concert pitch is changed). Setting a tuning is one undo step.
- In the project file a clock stores `"tuning": {"name": "19equal", "root": 60, "cents": [...]}`. The cents
  are always written, so a file opens the same when a preset changes or does not exist. `"a4"` is written
  when it is not 440, and `"keys"` (with `"keysOctave"`) when there is a keyboard map.

## Not yet

- More than 15 notes at once share channels, so very thick chords can go out of tune for a moment.
- A change of tuning ends the notes that are sounding.
- A WebAssembly instrument gets the same MIDI and has to follow per-channel bends itself. The bundled pluck
  does, and [WASM.md](WASM.md) has a helper for your own.
- Tunings that change along the clock.
