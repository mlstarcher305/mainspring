# Keys: a root and scale per clock

Every clock can have a **key**: a root note and a scale. It belongs to the clock, next to tempo and meter,
because everything on a clock plays together. Two clocks can be in two keys.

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

`root` is 0 for C up to 11 for B. Scales: `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian`,
`harmonicMinor`, `melodicMinor`, `locrian`, `majorPentatonic`, `minorPentatonic`, `blues`, `wholeTone`,
`chromatic`. The list lives in `engine/include/signalbox/Scales.h` and is shared by the Scale effect, the
clock and the piano roll.

A clock with a key reports it as `{ "root": 2, "scale": "minor", "name": "D Minor" }`.

## In the project file

```json
"clocks": [{ "id": "A", "bpm": 120, "meter": [4, 4], "key": { "root": 2, "scale": "minor" } }]
```

A clock without a key has no `key` entry. A scale name this version does not know is ignored on load.

## In the engine

The key reaches processors in `TimeInfo` (`keyRoot`, `keyMask`: the scale's notes as bits above the root, 0
for no key), so an instrument or effect built into the engine can follow it in real time. It changes on a
block boundary.

## Not yet

- Key changes along the timeline (the key is one value for the whole clock). Chords do change along it: see [CHORDS.md](CHORDS.md).
- Tunings other than twelve-tone equal temperament.
- Plugins and WebAssembly modules do not receive the key.
