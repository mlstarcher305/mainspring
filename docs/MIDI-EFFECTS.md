# MIDI effects

A MIDI effect changes notes on their way to an instrument: an arpeggiator, a
chord maker, a scale lock. Every track whose kind holds MIDI has a
**MIDI-effect chain** in front of its instrument slot:

```
clips, pattern, live keys  ->  MIDI effect 0 -> MIDI effect 1 -> ...  ->  instrument -> inserts -> mixer
                                                                     \->  the track's MIDI output
```

- The chain runs on the audio thread, block by block, so it works the same on
  clips and on live playing, and with the transport stopped.
- What comes out of the last effect is what the instrument, the inserts and
  the track's MIDI output get, so an arpeggiator can drive a hardware synth.
- Recording keeps what you played, before the effects.
- Time comes from the track's own clock: an arpeggiator on a track at 90 BPM
  runs at 90 while the track next to it runs at 120. While the transport
  plays, steps land on that clock's grid; while it is stopped they run free at
  its tempo, starting on the first key.
- The chain has no fixed length (up to 64 effects). Adding, removing or
  bypassing an effect ends every note it was playing, so nothing hangs.

## Built-in effects

| Name | Parameters |
| --- | --- |
| `arpeggiator` | Pattern (Up, Down, Up and down, Random, As played, Converge: from the outside in, Diverge: from the middle out, Thumb: back to the lowest note between each of the others, Chord: every held note together on each step), Rate (1/2 to 1/32, with triplets and dotted eighths and sixteenths), Octaves (1 to 4), Gate (how much of each step a note lasts), Latch (keeps playing after the keys come up, until the next chord), Swing (0 to 0.75: how late every second step comes; with the transport running those are the off-beats of the clock). |
| `chord` | Shape: octave, fifth, major, minor, sus2, sus4, 7th chords, diminished, augmented, and Triad in the key and Seventh in the key, which build each chord from the [clock's key](KEYS.md) so one finger plays the chords that belong to it (in C major, D gives D minor and G gives G7; with no key set it reads C major). Inversion: root position, or the lowest one, two or three notes an octave up. |
| `scale` | Root and scale (major, minor, modes, pentatonics, blues, whole tone, chromatic): every note moves to the nearest note in the scale. Set Key to `Clock` and it follows the [clock's key](KEYS.md) instead of its own; set it to `Chord` and notes land on the tones of the [chord playing on the clock](CHORDS.md). Notes outside: `Move to the nearest`, or `Leave out`, which drops them so only the notes of the scale (or of the chord) play. |
| `note-length` | Length (1/32 to two bars, with triplets and dotted notes): every note lasts exactly that long, synced to the clock. |

Order matters: a Scale before an Arpeggiator corrects the held notes; after it,
each step.

## Using them from code

```js
await sb.midifx.add({ track: 'keys', kind: 'builtin', name: 'arpeggiator' });
await sb.midifx.setParameter({ track: 'keys', index: 0, id: 'rate', value: 1 });  // eighths
await sb.midifx.add({ track: 'keys', index: 0, kind: 'builtin', name: 'scale' }); // in front of it
await sb.midifx.setBypass({ track: 'keys', index: 1, bypass: true });
const { effects } = await sb.midifx.catalog();  // what is installed
```

`midifx.list`, `add`, `set`, `remove`, `move`, `setBypass`, `setParameter`
and `catalog` are in the [API reference](api/). Each change sends
`track.changed`, and `tracks.get` shows the chain as `midiEffects`. Parameters
that pick from a list carry `choices` (their names for 0, 1, 2 ...).

Effects have presets: `midifx.presets`, `applyPreset`, `savePreset` and
`removePreset`, and the Presets submenu of an effect's card. The arpeggiator
and several effects of the pack come with some. See
[PRESETS.md](PRESETS.md#presets-for-midi-effects).

## Libraries of MIDI effects

Anything that loads into a slot can be a MIDI effect once it says so:

- **WebAssembly modules** with `"midiEffect": true` (see "MIDI effects" in
  [WASM.md](WASM.md)). Put them in `~/.signalbox/modules/midi-effects/`, or
  ship several in an extension.
- **Extensions** can carry a library of them: list the files under
  `"modules"` in `signalbox-extension.json`. An extension that only brings
  files needs no `"entry"` program. [extensions/midi-effects-pack](../extensions/midi-effects-pack/)
  is one: Transpose, Velocity, Note echo, Chord tones, Chance (notes play only some of the time, at
  random pitches if you like) Ratchet (each note becomes a quick run of repeats on the clock), Strum (the notes of a chord start
  one after another, live; the piano roll's Strum tool writes the same into the clip), Key range (only the notes
  between two keys and two velocities pass: put one on each of two tracks that hear the same keyboard to split it
  between two instruments, or to layer them by how hard you play), Hold (keys keep sounding after you let
  go, until the next chord, or until the same key is pressed again), One note (of the keys held only the
  lowest, highest or latest sounds, so a bass gets the root of a left-hand chord) Lay back (every note
  comes a little late, by a fixed amount or a different one for each note, to sit a part behind the beat
  or loosen one that was drawn on the grid), Euclid (held keys play in a Euclidean rhythm on the clock:
  so many hits spread as evenly as they will go over so many steps, 3 over 8 for a tresillo), Accent (notes
  on the strong steps of the clock play harder and the ones between softer, for a pulse on the beat, the
  backbeat or every third step), Swing (the notes on every second eighth or sixteenth of the clock come
  late, from a light lilt to a hard shuffle), In key (every note gets one or two more beside it, so
  many steps of the clock's key above or below, for thirds and sixths that stay in the key), Legato
  (every note is held until the next one starts, so a line with gaps is joined up and a mono synth glides)
  Pedal (while any key is held, the root of the clock's key or a note you choose sounds underneath)
  Mirror (the keyboard turned upside down around one note, so a rising tune falls), Bounce (every
  note comes again like a dropped ball, sooner and softer each time), Trill (a held key and the next
  note of the clock's key take turns on the tempo), Grace (a quick note of the clock's key leads into
  each note, or into the first of each phrase), Voices (no more than so many notes sound at once; the
  oldest, lowest or highest gives way to a new one) and Run (the gap from the last note to the next is
  filled with a quick run through the notes of the clock's key). Its effects appear in
  `midifx.catalog` and in Settings > Extensions while it is on.
- **Plugins**: Audio Unit MIDI FX (`aumi`) and VST3 plugins with MIDI in and
  out but no audio out are hosted in the chain (desktop app; they run in
  Signalbox's own process, not the crash-safe sandbox).

Choosing a MIDI effect for an audio slot puts it at the end of the MIDI chain
instead; something that is not a MIDI effect stays in its MIDI-chain place
with an error and passes notes through.

## Knobs on a controller and on the mix strip

Right-click a knob on a MIDI effect's card in the Devices view:

- **MIDI learn**: move a knob or fader on your controller and it moves this parameter from then on (an
  arpeggiator's gate under your hand while you play). **Forget MIDI** takes the link away.
- **Put on the mix strip** shows the knob on the track's strip in the mix view, next to pan and the sends.

Both are the strip controls described in [MIXING.md](MIXING.md), with the target `midifx:INDEX:ID`: the
effect's place in the chain and the parameter's id.

```js
await sb.mixer.pinControl({ strip: 't2', control: { target: 'midifx:0:gate' } });
await sb.mixer.setControl({ strip: 't2', control: 'midifx:0:gate', value: 0.3 });
await sb.mixer.learn({ strip: 't2', control: 'midifx:0:gate' });
```

The control follows its effect when the chain changes (an effect added in front, a move), keeping its
controller, and goes away when the effect is removed or replaced by a different one.

## Automation

A MIDI effect's parameter can have an automation lane, like any device parameter: the arpeggiator's rate
that doubles in the last bar, a Scale root that changes with the section. In the arrange view, open a
track's automation lane and pick the parameter under the effect's name. From the API the target is the
same `midifx:INDEX:ID`:

```js
await sb.mixer.setAutomation({ strip: 't2', target: 'midifx:0:rate',
                               points: [{ quarter: 0, value: 1, step: true }, { quarter: 12, value: 2, step: true }] });
```

- Values are in the parameter's own range; a parameter with choices takes the nearest one.
- The lane is read as the playhead moves, about 50 times a second, so a change lands within a few
  milliseconds of its place and not on the exact sample. Put a step a little before the note it is for.
- Moving the knob while the lane plays takes over from it (or records the move in touch, latch and write
  modes), as with other automation. The card shows the value the lane is playing.
- The lane follows its effect when the chain changes and goes away with it.

## Track kinds

A MIDI effect is never a reason for a new track kind: it loads on any track
that holds MIDI. A kind can turn the chain off (`"midiEffects": false`) or start new tracks
with effects (`"midiEffects": [{ "kind": "builtin", "name": "arpeggiator" }]`).
See [TRACK-KINDS.md](TRACK-KINDS.md).

## Not yet

- MIDI-effect plugins inside the crash-safe sandbox.
