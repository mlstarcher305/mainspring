# Quantize

Quantize pulls the notes of a MIDI clip onto the grid. It edits the notes themselves and is one undo
step. A track's swing is a different thing: it leaves the notes where they are and changes how they
play.

## In the app

- **Edit > Quantize (Cmd-U).** With notes selected in the piano roll, or with the piano roll focused, it
  moves those notes (every note when none is selected) to the piano roll's grid. Otherwise it quantizes
  every MIDI clip selected in the arrangement to the snap grid. When the snap grid is Adaptive,
  sixteenths are used.
- **Piano roll > Tools.** Quantize starts to the grid, quantize halfway (50%), and quantize starts and
  ends.

The same menu has the tools that go the other way, off the grid on purpose, and each is in the API too:

- **Strum chords upward / downward.** Where notes start together, each starts a sixty-fourth note after the
  one below it (or above it), the way a hand crosses the strings. The notes still end together. From the API:
  `clips.strum {track, clip, step?, down?, notes?}`, with `step` in quarters.
- **Humanize timing and velocity** and **Legato: each note lasts until the next.** From the API:
  `clips.humanize {track, clip, timing?, velocity?, seed?, notes?}` (the same `seed` gives the same result)
  and `clips.legato {track, clip, notes?}`.
- **Glide: slide each note into the next.** Each note bends into the pitch of the one after it over its last
  sixteenth. See [MPE.md](MPE.md); from the API it is `clips.glide`.

Grid lines are the timeline's. A clip that starts between lines still has its notes land on the bar
grid you see in the arrangement.

## API

`clips.quantize` takes the track and clip, and optionally:

| Param | Meaning | Default |
| --- | --- | --- |
| `grid` | Quarters between grid lines (1 = quarter notes, 0.5 = eighths, 0.25 = sixteenths) | 0.25 |
| `strength` | 0 to 1: how far each note moves toward its line | 1 |
| `swing` | 0 to 0.75: every second line sits this share of a step late (0.3333 = triplet feel) | 0 |
| `ends` | Also move note ends; a note is never made shorter than one step | false |
| `notes` | Indices of the notes to move | every note |

It returns `{ "changed": n, "clip": ... }`. No undo step is made when nothing moves.

```sh
signalbox clips quantize drums c1 --grid 0.25 --strength 0.8
```

## For agents

To tighten a recorded take without flattening it, use `strength` around 0.5 to 0.8. To write a swung
part into the notes (for export to another program), pass `swing`; to keep the notes straight and swing
only playback, set `swing` with `tracks.update`. The plain function behind all of this is `quantizeNotes` in
`engine/include/signalbox/Quantize.h`.
