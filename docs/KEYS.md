# Keys: a root and scale per clock

Every clock can have a **key**: a root note and a scale. It belongs to the clock, next to tempo and meter,
because everything on a clock plays together. Two clocks can be in two keys.

Where the keys themselves sound (just intonation, 19 steps to the octave, Scala files) is the clock's
[tuning](TUNING.md), set from the same button.

The key changes no notes by itself, with one exception below. It is a fact about the project that other things read:

- **Scale MIDI effects** have a Key setting. On `Clock`, the effect moves every note to the nearest note of
  the clock's key, so changing the key once changes every track that follows it. While the clock has no key,
  the effect uses its own root and scale.
- **The piano roll**'s scale menu starts on the clock's key ("Key: D Minor"): rows outside the key are shaded,
  new and moved notes land on it, and "Fit to the scale" and the diatonic chord tool use it. Pick another
  scale in the menu to work against the key for a while.
- **Pattern clips** written in steps of the key (`s1 s3 s5`, see [PATTERNS.md](PATTERNS.md)) are the one
  thing whose notes do move: they are read again in the new key.
- **Programs and agents** read it from `state.get` (`clocks[].key`) to write parts that fit.

## Setting it

In the app, each clock strip in the header has a key button (it reads "No key" until one is set). Its menu
has Root, Scale and No key. Picking a root first gives a major key. Setting the key is one undo step.

```js
await sb.clocks.setKey({ clock: 'A', root: 2, scale: 'minor' }); // D minor
await sb.clocks.setKey({ clock: 'A' });                           // no key
```

```sh
signalbox clocks set-key a --root 2 --scale minor
```

To have the key worked out from what is played, right-click a MIDI clip and choose **Set the key from its
notes**. It weighs how long each note name sounds against every major and minor key and sets the best fit
on the track's clock. A relative major and minor share their notes (C major and A minor), so that choice
leans on which notes are held longest: check it by ear, and set the other one by hand when it is wrong.
The clip needs notes of three different names.

```js
const clock = await sb.clocks.keyFromClip({ track: 'keys', clip: 'c3' });
console.log(clock.key.name); // "A Minor"
```

One clip often says too little: a bass line on two notes, a riff on three. The key button's menu has
**From what the parts play**, which makes the same guess from every pitched part on the clock at once (MIDI
clips that are not muted, on tracks without a drum rack). It is the place to start with a song that came in
as MIDI without a key; with the key set, **Read the chords from the parts** on the chord lane
([CHORDS.md](CHORDS.md)) gives the chart, and each chord's tip says what it is in the key.

```js
const clock = await sb.clocks.keyFromParts({ clock: 'a' });
```

A song that has a chart and no notes yet has its key in the chords. **From the chords**, the next item on
the key button's menu, reads it there: every chord's tones count for as long as the chord lasts, its root
a little more and the first and last chord more again. A relative major and minor share their notes, so of
those two the one the song opens on wins: `Am | F | C | G` reads as A minor, `C | Am | F | G` as C major.

```js
await sb.clocks.writeChords({ clock: 'a', text: 'Am | F | C | G' });
const { key } = await sb.clocks.keyFromChords({ clock: 'a' });   // { root: 9, scale: 'minor', name: 'A Minor' }
```

`project.fromChart` does this by itself when the chart's first line gives no key and the clock has none,
before it writes the parts.

`root` is 0 for C up to 11 for B. Scales: `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian`,
`harmonicMinor`, `melodicMinor`, `locrian`, `majorPentatonic`, `minorPentatonic`, `blues`, `wholeTone`,
`chromatic`. The list lives in `engine/include/signalbox/Scales.h` and is shared by the Scale effect, the
clock and the piano roll.

A clock with a key reports it as `{ "root": 2, "scale": "minor", "name": "D Minor" }`.

### Flats in flat keys

Names follow the key. In F, B flat, E flat, A flat and D flat (with a scale that has a major third) and in D,
G, C, F, B flat and E flat (with a scale that has a minor third) the black keys are written as flats: the key
is "Bb Major" and its chords are "Bb", "Eb", "Gm7/Bb". Every other key, and a clock with no key, uses sharps.
This holds for the key button, the chord lane, the chord menus, `key.name`, the `name` of each chord in a
clock's state, `clocks.keyChords`, `clocks.chordNumerals`, `clocks.chordChart`, `markers.outline`, `markers.turnaround` and
`project.stockChart`. A key change changes the spelling from its place on. Only the names change: `root` is
still 0 to 11, and a chart may be typed either way ("A#" and "Bb" read as the same chord).
In the app the chord menu's roots, bass notes and swaps and the piano roll's key names follow the same rule,
and the key button's Root menu lists each black key under both names ("A# / Bb").
The rule is `keySpellsFlat` in `engine/include/signalbox/Scales.h`.

## Changing key along the way

The key above holds from the clock's start. A song that modulates adds **key changes**: from each one's
place on, that key holds until the next.

- In the app, put the playhead in the bar where the new key starts, open the clock's key button and use
  "Change key from this bar" (Root, Scale or No key). The button always shows the key where the playhead is.
  "Remove the key changes" clears them all. The chord lane in the arrange view marks each change with a
  line and the key's name ("Key: D Major") where there is room, and it shows itself once a clock has one.
- Drag a key change's line in the chord lane to move it. It snaps to beats (hold Alt for the exact spot) and
  one it lands on gives way. Right-click the line for "Remove this key change".
- Scale effects set to `Clock` follow the key in force at each note, so a note just before the change and
  one on it are each kept in their own key.
- The piano roll uses the key where the clip starts.

```js
await sb.clocks.setKeyChanges({
  clock: 'A',
  changes: [
    { at: 32, root: 2, scale: 'major' }, // D major from bar 9 (in 4/4)
    { at: 64 },                          // no key from bar 17
  ],
});
```

```sh
signalbox clocks set-key-changes a '[{"at":32,"root":2,"scale":"major"}]'
```

- `at` is in quarters from the clock's start and must be more than 0. A change with no `scale` is a stretch
  with no key, where a Scale effect uses its own root and scale.
- The list replaces the one before, and an empty list clears it. Two changes at one place keep the later
  one, and a change that repeats the key before it is dropped. It is one undo step.
- A clock with key changes reports them as `keyChanges`, each with its `name`.

## In the project file

```json
"clocks": [{ "id": "A", "bpm": 120, "meter": [4, 4], "key": { "root": 2, "scale": "minor" } }]
```

Key changes are saved beside it as `"keyChanges": [{ "at": 32, "root": 2, "scale": "major" }, { "at": 64 }]`.

A clock without a key has no `key` entry. A scale name this version does not know is ignored on load.

## In the engine

The key reaches processors in `TimeInfo` (`keyRoot`, `keyMask`: the scale's notes as bits above the root, 0
for no key), so an instrument or effect built into the engine can follow it in real time. It changes on a
block boundary. When the clock has key changes, `TimeInfo::keyAtOffset(offset, root, mask)` gives the key
at a sample inside the block (the spans live in the clock's `TimeMap`, `keyAt(quarter)`).

## Not yet

- A pattern clip in steps of the key is read in one key, the one where it starts (as the piano roll shows
  one key per clip). A clip that runs across a key change does not change key halfway: split it there.
- Plugins do not receive the key. WebAssembly modules do: export `sb_harmony` ([WASM.md](WASM.md)).

## Transpose the song

**Edit > Transpose the Song** moves everything to another key in one step: every clock's key, its key
changes and its chords, and the notes of every MIDI track that plays pitches. Tracks with a drum rack and
trigger tracks stay as they are, and so do audio clips. A pattern clip written in steps of the key
(`s1 s3 s5`) follows the new key by itself; a pattern written in note names becomes plain notes, moved like
the rest. A note that would leave the 128 MIDI notes stays where it is. It is one step to undo.

```js
await sb.project.transpose({ semitones: -2 });                    // a whole tone down for the singer
await sb.project.transpose({ semitones: 12, tracks: ["t3"] });    // only the notes on one track, and the keys
```

Naming `tracks` chooses whose notes move; the keys and chords always move. The engine function is
`Session::transposeSong` in `engine/src/SessionTranspose.cpp`.
