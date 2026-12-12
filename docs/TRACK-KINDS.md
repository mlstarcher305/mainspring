# Track kinds

> **Most ideas are not a track kind.** A sound is an instrument, an audio effect or a MIDI effect, and it
> loads on any track. A kind is only for a new sort of content or a new way to edit it, and Signalbox
> refuses a kind that is a bundled kind with a sound loaded. Read [EXTENDING.md](EXTENDING.md) first.

Signalbox does things at times. Audio and MIDI are two of the things it can do, and they get no special
treatment. A **track kind** says what a sort of track holds and how it is edited. Audio, MIDI, trigger and
signal tracks are four kinds like any other. They come as **bundled packages** in [kinds/](../kinds/), written
in the same format you use for your own. You can turn them off, or replace them with a package that has the
same id.

## When to write a kind

Take away whatever sound or device you have in mind and look at what is left. If it is an audio track, a
MIDI track, a trigger track or a signal track, do not write a kind:

| You have | Build | Not a kind because |
| --- | --- | --- |
| A sound that changes audio (tape, fuzz, a filter) | An audio effect in `modules/effects` | It should load on any track and group |
| A sound played by notes (a synth, drums) | An instrument in `modules/instruments` | It should load on any track that holds MIDI |
| Something that changes notes (an arpeggiator) | A MIDI effect in `modules/midi-effects` | The same |
| A track that starts with a chain already on it | A rack preset, or a script that calls `tracks.add` and `slots.set` | Starting slots are a setup, and the track is still an audio or MIDI track |
| A light or device type for a driver that is running | `signals.registerType` from the driver | It is a preset of the signal kind |

Write a kind when the content or the editor is new: an axis of a machine with position and speed lanes,
clips opened by an editor of your own, a track that holds both audio and MIDI clips.

`kinds.register` and `kinds.reload` enforce this. A kind that holds what a bundled kind holds and opens the
same editor is refused, with a message that names the bundled kind and says where each part belongs. Colour,
lane style, strip controls, clip player and starting slots do not make a kind new. A signal kind is new when
it brings its own lanes. A package with a bundled kind's own id replaces that kind and is allowed.

## What a kind decides, and what the core does

A kind picks and sets up parts that the core provides. It never adds native code to the core.

| A kind decides | The core provides, the same way for every kind |
| --- | --- |
| What its tracks hold: audio clips, MIDI clips, or signal lanes | Playing and recording clips; sending lanes to output ports |
| Which inputs a new track listens to, monitoring, starting level | Inputs, monitoring and the record path |
| Which clip player plays its audio clips | The players: `stretch` and `varispeed` |
| What its slots start with (built-ins, Faust, WebAssembly, plugins) | Running slots in real time, sandboxed |
| Which editor opens, how its lane is drawn, its colour | The editors and lane styles front ends offer |
| What its mixer strip shows | Faders, knobs, toggles, automation, groups, MIDI learn |

Kinds come in two tiers, and both use the same package:

- **Real-time kinds** do their sound work in slots that run inside the engine: [Faust](faust-modules.md) and
  [WebAssembly](WASM.md) modules are sandboxed (a bad module can't crash the audio), and plugins can run in
  their own process. The bundled trigger kind is one: it starts with the Drum Machine in its instrument slot.
- **Control-rate kinds** hold signal lanes that go to an output port, usually an
  [extension's driver](SIGNALS.md) for lights, motors, OSC or serial devices. A few milliseconds of slack is
  fine there, so the work happens out of process.

## The package format

A kind is a folder with a `signalbox-kind.json`, plus any files its slots use:

```json
{
  "id": "org.signalbox.examples.motor-axis",
  "name": "Motor axis",
  "description": "One axis of a machine: where it should be and how fast it may move.",
  "holds": ["signal"],
  "signal": {
    "port": "",
    "loop": 0,
    "lanes": [
      { "id": "position", "name": "Position", "kind": "curve", "min": 0, "max": 1, "address": "/axis/position" },
      { "id": "speed", "name": "Speed limit", "kind": "curve", "min": 0, "max": 1, "default": 1, "address": "/axis/speed" },
      { "id": "cues", "name": "Cues", "kind": "cues", "address": "/axis/cue" }
    ]
  },
  "editor": "signal-lanes",
  "lane": "signal",
  "colour": "#0d9488"
}
```

| Key | Meaning |
| --- | --- |
| `id` | Letters, digits and `. - _ /`. Use a reverse domain name for your own (`com.you.axis`). The same id as another kind replaces it. |
| `name` | Shown in menus. New tracks are called "Motor axis 1", "Motor axis 2" and so on. |
| `description` | One sentence for menus and browsers. |
| `holds` | `"audio"` and/or `"midi"` clips, or `"signal"` lanes (not both clips and lanes). |
| `inputs` | `audio: true` listens to the first audio input; `midi: true` takes notes from every MIDI input. |
| `monitor` | `"off"`, `"auto"` (hear the input while armed) or `"on"`. |
| `gain` | Starting fader, linear (1 is 0 dB). Default 0.8. |
| `player` | How its tracks play audio clips that follow the tempo: `"stretch"` (default) or `"varispeed"`. See [Clip players](#clip-players). |
| `slots` | What new tracks start with: slot 0 is the instrument, 1 and up the inserts (a slot past 4 makes the chain longer). Each is a slot spec as `slots.set` takes it. A relative `path` is inside the package folder. Starting slots are a convenience and never the reason for a kind: the instrument or effect is a module of its own. |
| `midiEffects` | Whether its tracks have a MIDI-effect chain in front of the instrument: `true`, `false`, or a list of effects new tracks start with (`[{ "kind": "builtin", "name": "arpeggiator" }]`). Kinds that hold MIDI have one unless they say `false`. See [MIDI-EFFECTS.md](MIDI-EFFECTS.md). |
| `signal` | For kinds that hold signal: the `port`, `loop` and `lanes` new tracks start with (see SIGNALS.md). |
| `editor` | What opens on a clip or lane: `"piano-roll"`, `"triggers"` (the piano roll as one named lane per trigger, no keys), `"audio"`, `"signal-lanes"`, `"none"`, or `"panel:<extension id>"` for an extension's own panel. |
| `lane` | How the arrange lane is drawn: `"notes"`, `"waveform"`, `"signal"` or `"blocks"`. |
| `colour` | `"#rrggbb"`, or leave it out for the theme's colour. |
| `controls` | The mixer strip, as [mixer.declareControls](MIXING.md) takes it. Leave it out for the standard gain, pan, mute, solo and sends. |

Unknown keys are ignored, so packages written for a newer Signalbox still load.

## Installing a kind

Put the folder in `~/.signalbox/kinds/` and either restart Signalbox or call `kinds.reload`
(`signalbox kinds reload` from the command line). `kinds.reload` reports packages it could not read, and packages that are not a kind at all, and why.

```sh
cp -R examples/kinds/motor-axis ~/.signalbox/kinds/
signalbox kinds reload
signalbox tracks add org.signalbox.examples.motor-axis
```

[examples/kinds/](../examples/kinds/) has the **Motor axis** package: signal lanes for a position, a speed
limit and cues, for any output port. That folder's README also says what used to be there and why it left
(Tape is an audio effect, drums are an instrument).

An extension can also offer kinds while it runs, with `kinds.register`. They go away when it stops, and
tracks made from them stay.

## Turning kinds off and replacing them

`kinds.setEnabled` turns a kind off or on, and Signalbox remembers the choice in
`~/.signalbox/kinds/settings.json`. A kind that is off is not offered when you add a track. Tracks that
already use it keep working. The bundled audio, MIDI and signal kinds can be turned off too.
In the app, **Settings > Extensions > Track types** (also Track > Manage track types...) lists every
kind with a switch, and Reload, Show in Finder and Remove for packages in the kinds folder.

A package with the id `audio` replaces the bundled audio kind. `kinds.list` shows it with `replaces: true`,
and the bundled one comes back if the package goes away.

## Projects

A project saves each track's kind id and everything the track holds: clips, lanes, slots, inputs and mixer
settings. So a project opens even where its kinds are not installed. Those tracks play exactly as before,
and front ends fall back to what the track holds to pick an editor and lane style. Their mixer strips show
the standard controls until the kind is installed again.

## Signal track types

`signals.registerType` predates kinds and still works. A track type is a preset of the `signal` kind: it
gives a new signal track its lanes, port and loop. The DMX extension's "RGB light" is one. Tracks made from a
type have the kind `signal` and the type's id in `signal.type`.

## Clip players

The **clip player** is the core part that turns a track's audio clips into sound. A kind picks one with
`player`, and any track can swap it later (`tracks.update` with `player`, or `signalbox tracks update <id>
--player varispeed`). The choice is saved with the track.

| Player | A clip that follows the tempo... | Good for |
| --- | --- | --- |
| `stretch` | keeps its pitch while the tempo moves (the time stretcher) | loops and stems that must stay in key |
| `varispeed` | plays faster or slower, so its pitch follows the speed, like tape or a record | tape decks, turntables, pitch dives, slowed-down textures |

Clips that play at their own speed (not following the tempo) sound the same in both players. On a
varispeed track, new audio clips, recorded or added, follow the tempo from the start, at the tempo they came
in at. So they sound as recorded until the track's clock moves, and then speed and pitch move together.
Because every track follows its own clock, a varispeed track on its own clock is a tape deck
with a speed control: change that clock's tempo (or draw a tempo ramp for a tape stop) and the tape
follows.

Varispeed reads the source with 4-point Hermite interpolation and keeps no state between blocks, so a locate
or a loop lands cleanly and every render of a project gives the same samples.

## Takes and comping

Takes are another core part every kind gets, built from two fields every clip has: `muted` (kept but not
heard) and `lane` (the row it is drawn in within the track). They work the same for audio and MIDI clips.

- Recording over a clip puts the new take on a lane above everything it overlaps. An audio take replaces
  what was under it: the older takes are split at its edges and muted where it plays. A MIDI take layers,
  like an overdub, and nothing is muted.
- Loop recording: with the loop on, recording goes round the loop like playback, and each pass becomes an
  audio take on its own lane, the last one heard (all reading one file). MIDI passes are layered into one
  clip over the loop, as an overdub.
- `clips.comp {track, clip, start, end}` makes one clip the one heard over a range. Clips of the same type
  that overlap the range are split at its edges and muted inside it; the chosen clip is unmuted there. This
  is how you build one performance out of the best parts of several takes. It's one undo step.
- `clips.setMuted` and `clips.setLane` change a clip by hand.

## The built-in sampler

A `builtin` slot named `sampler` with a `path` plays samples without any code:

- A WAV file plays at the pitch of each note. The root note (where it plays at its own speed) comes from
  the file name when it ends in a note (`bell-c4.wav` is 60, C4 = 60), else 60, and is a parameter.
- A folder of WAV files is a kit: one file to a note, played at its own pitch, one-shot. A name that
  starts with a note number or name (`38 snare.wav`, `D2 snare.wav`) picks the note; the rest fill free
  notes from 36 (the General MIDI kick) up, in name order. Zero-padded numbers (`01 kick.wav`) only sort.

Parameters: root, tune (cents), attack, release, one shot, start (fraction of the file), volume (dB),
velocity (how much velocity counts), pressure (how many dB a full press adds, 0 to 12) and timbre (how far a
note's timbre closes its filter, 0 to 1); those two are for one file across the keys, see [MPE.md](MPE.md).
Loop (0 or 1), loop start and loop end (fractions of the file) keep a held note going round between two points
of the file, with a short fade at the seam, so a short sample can hold a long note. A one-shot and a kit play
each file through once. Reverse (0 or 1) plays the file backwards; start and the loop points then count from
its end. A kind can use it like any built-in slot, for example
`{"slot": 0, "kind": "builtin", "name": "sampler", "path": "kit"}` with the kit folder inside the kind.

```js
await sb.slots.set({ track: "drums", slot: 0, kind: "builtin", name: "sampler", path: "/Users/me/Kits/909" });
```

## Swing

Any track can swing its MIDI clips: every second step of a grid (eighths or sixteenths) plays late.
`tracks.update` with `swing` (0 straight, 0.333 triplet feel, up to 0.75) and `swingGrid` (0.5 or 0.25)
sets it, undoably, and the track reports both while it swings. Swing is applied when the clips are
published to the audio thread, so it costs nothing while playing; recorded notes stay straight in the
clip, which keeps editing and quantizing simple. Tracks on different clocks swing on their own clock's
grid, so a 3/4 track and a 4/4 track each swing in their own time.

```js
await sb.tracks.update({ track: "hats", swing: 0.25, swingGrid: 0.25 });
```

## What a kind cannot change (yet)

A kind picks a clip player from the ones the core has; it can't bring its own playback code. New players
(granular, reverse, scrubbing) would be added to the core as more choices.
