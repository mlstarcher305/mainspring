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
- **Edit > Humanize the Song** does the same for every MIDI clip of the project in one undo step, which
  is the quick way to take the stiffness out of parts written from the chords: **A little**, **More**, or
  **Only the velocities**. Each clip gets its own chances, so two parts written alike drift apart a
  little, as two players would; linked clips change together and clips written as a pattern stay as
  written. From the API: `project.humanize {timing?, velocity?, seed?, tracks?}` returns the `clips` and
  `notes` changed (`timing` up to 0.25 quarter, `velocity` up to 0.5; the same `seed` on the same song
  gives the same result). The engine function is `Session::humanizeSong`.
- **Glide: slide each note into the next.** Each note bends into the pitch of the one after it over its last
  sixteenth. See [MPE.md](MPE.md); from the API it is `clips.glide`.

- **Transpose.** Up or down an octave or a semitone, and, when the clock has a key, a step or a third of
  that key: a line moved in the key stays in the key (C E G up a third in C major is E G B), and a note
  outside the key counts from the key's nearest note. A note that would leave the 128 MIDI notes stays where
  it is. From the API: `clips.transpose {track, clip, steps, inKey?, notes?}`; with `inKey` a step is the
  next note of the key the track's clock is in where the clip starts ([KEYS.md](KEYS.md)).
- **Half speed** and **Double speed.** Every note lasts twice (or half) as long and sits twice (or half) as
  far apart. With no notes selected the whole clip is stretched with them, its controller points, length
  and loop too, so it plays the same music in twice or half the time; clips after it on the lane stay
  where they are. With notes selected only they move, measured from the earliest of them, and the clip
  grows if they pass its end. From the API: `clips.scaleNotes {track, clip, factor, notes?}`, where
  `factor` is how many times as long (2 is half speed, 0.5 double speed, anything from 1/16 to 16).
- **Double the clip.** Writes what the clip plays a second time after itself and makes it twice as long, so
  it sounds as before, twice, and the second half is yours to vary: a one-bar beat becomes two bars with a
  different ending. A looping clip gets a loop twice as long. A clip after it on the lane is pushed along.
  Pattern clips are left alone (double the text instead). From the API: `clips.double {track, clip}`.
- **Divide each note.** Into 2, 3, 4 or 8: each note becomes that many equal notes filling the same time, so
  a held hi-hat becomes a roll and a long chord becomes a pulse. With notes selected only they are divided.
  The pieces keep the note's pitch and velocity. From the API: `clips.divideNotes {track, clip, parts?,
  notes?}` with 2 to 64 parts.
- **Join touching notes of the same pitch.** Notes of one pitch that touch or overlap become a single note.
  It undoes Divide, and clears the doubled notes left by recording over a part. From the API:
  `clips.joinNotes {track, clip, notes?}`.
- **Arpeggiate chords.** Each chord becomes single notes, one on each grid line (or each sixteenth) from the
  chord's start to its end, going round its pitches up, down, or up and back. Held chords turn into a moving
  part in one step; undo brings the chords back. From the API: `clips.arpeggiate {track, clip, step?, order?,
  notes?}` with `step` in quarters (default 0.5) and `order` `up`, `down` or `upDown`.
- **Add a harmony.** Each note gets a second note that starts and ends with it, a little softer: a third or a
  sixth above or below, counted in the clock's key so it is major or minor as the key asks, or an octave
  above or below. The thirds and sixths are greyed until the clock has a key. With notes selected only those
  get a harmony. From the API: `clips.harmonize {track, clip, interval?, notes?}`, which returns how many
  notes were added; the new notes follow the old ones in the clip's list.
- **Rotate.** The whole pattern turns round its clip by a grid step or a beat, later or earlier: every note
  moves, and one pushed off the end comes in at the front (or the other way). A hat pattern turned by a
  sixteenth or a riff that starts on its second beat is one click. In a looping clip the notes turn round
  the loop. From the API: `clips.rotate {track, clip, by, notes?}` with `by` in quarters, negative for
  earlier.
- **Echo.** Each note comes again three times, in sixteenths, eighths, dotted eighths or quarters, softer
  each time, like a delay written into the notes, so any one echo can be moved, changed or removed. Echoes
  stop at the end of the clip (or of its loop), and none lands where a note of that pitch already starts.
  With notes selected only those echo. From the API: `clips.echo {track, clip, step?, repeats?, decay?,
  notes?}` with `step` in quarters (default 0.5), `repeats` 1 to 16 (default 3) and `decay` 0.1 to 1
  (default 0.6); it returns how many notes were added.
- **Select.** With one or more notes selected: every note of the same pitch (all the snare hits from one of
  them), the same pitch in every octave (every C), or the notes that were not selected. It changes only which
  notes are selected, so the tools above then work on them. It is in the app only; from the API, pass the
  note indices you want as `notes`.
- **Keep only.** The top line (the melody) or the bottom line (the bass) of a part played in chords: a note
  goes when another sounds with it and is higher, or lower. Notes sounding alone stay. Duplicate the clip to
  another track first to give the line its own instrument. From the API: `clips.keepLine {track, clip,
  line?, notes?}` with `line` `top` or `bottom`.
  The same submenu thins a busy part out. **Every other note** removes every second place in time and keeps
  the first, so eighths become quarters; notes that start together count as one place and a chord stays
  whole. **The notes on the beat** removes everything that does not start on a quarter of the clock. Both
  work on the selected notes when there are any. **Every other bar** keeps the notes of the first, third and
  fifth bar of the clip, or of the second, fourth and sixth, and so leaves room for an answer: duplicate a
  part to another track, keep the first bars on one and the second bars on the other, and the two
  instruments trade bars. From the API: `clips.thin {track, clip, keep?, notes?}` with `keep` `everyOther`,
  `onBeats`, `oddBars` or `evenBars`.
- **Chord inversion.** Up puts the lowest note of each chord on top, an octave or more higher; Down puts
  the highest note underneath. The chord keeps its name and takes its next shape, which is how one chord is
  led smoothly into the next. Choose it again for the inversion after that. Smooth does the leading for a whole progression: each chord's
  notes move by octaves to sit close to the chord before it, and the first chord stays. Single notes stay. From the API:
  Open spreads each chord of three or more notes by dropping the second note from the top an octave (the
  voicing pianists and arrangers call drop 2), which gives a close chord room; Close gathers each chord
  into the octave above its lowest note.
  `clips.turnChords {track, clip, direction?, notes?}` with `direction` `up`, `down`, `smooth`, `open` or
  `close`.
- **Fit into a range.** Brings every note (or the selected ones) into a register by octaves: Bass (E1 to
  G2), Low, Middle or High. The note names stay, so a line that wandered sits where the instrument sounds
  right, and a part copied from the keys can become a bass line. From the API:
  `clips.foldNotes {track, clip, low, high, notes?}` with MIDI note numbers at least 11 apart.
- **Length.** Staccato (half as long), twice as long, or every note a sixteenth, an eighth or a quarter.
  Starts stay where they are. From the API: `clips.setNoteLengths {track, clip, scale?, length?, notes?}`
  with `scale` (times as long) or `length` (quarters), one of them.
- **Reverse** and **Invert.** Reverse plays the notes backwards within the stretch they cover, from the
  first start to the last end; each keeps its length. Invert turns the line upside down around the middle of
  its lowest and highest notes, so it stays in the same range (C E G becomes G D# C). From the API:
  `clips.mirror {track, clip, axis, notes?}` with `axis` `time` or `pitch`.
- **Velocity.** Louder and Softer scale every velocity; Crescendo and Diminuendo draw a straight line from
  the first note to the last; All the same gives every note one level. From the API:
  `clips.setVelocities {track, clip, scale?, offset?, from?, to?, notes?}`: without `from` and `to` each
  velocity becomes velocity x `scale` + `offset`, and with both the notes ramp from one to the other.
  **Accent the beats** makes the notes that start on a beat of the clock louder and the rest a little
  softer, which gives a flat hi-hat or strummed part a pulse; **Accent the first beat of each bar** lifts
  only the downbeats. From the API these are `accent` (how much louder, 0 to 1) and `accentOn` (`beat` or
  `bar`) on the same method.

```sh
signalbox clips transpose keys c1 12
signalbox clips transpose keys c1 2 --in-key
signalbox clips scale-notes keys c1 2
signalbox clips mirror keys c1 time
signalbox clips set-velocities keys c1 --from 0.3 --to 1
```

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

Before changing a clip, `clips.describe {track, clip}` says what it plays without the notes themselves:
how many notes over how many bars, the lowest and highest pitch, how many sound at once (`voices`: 1 is a
single line), the `grid` every note starts on (in quarters; null when they fit none), and for a pitched
part the chords it plays, the key its notes point to and the percent of its note time outside the clock's
key (`outsideKey`). `text` says it in a sentence: "Soft chords: 97 notes over 4 bars, D3 to E5, up to 5 at
once, starting on sixteenths. It plays Dm9, G13." It reads the clip as it is heard and changes nothing, so
it is also the quick check after a tool has run: `voices` back to 1 after Keep only the top line, `grid`
0.25 after a quantize to sixteenths, `outsideKey` 0 after Fit to the scale.

```sh
signalbox clips describe keys c4
```

To tighten a recorded take without flattening it, use `strength` around 0.5 to 0.8. To write a swung
part into the notes (for export to another program), pass `swing`; to keep the notes straight and swing
only playback, set `swing` with `tracks.update`. The plain function behind all of this is `quantizeNotes` in
`engine/include/signalbox/Quantize.h`.

### One swing for the whole song

Swing only works when the parts agree on it: drums in triplet swing over a straight bass sound like a
mistake. **Edit > Swing the Song** sets the swing of every MIDI and trigger track in one undo step:
**Straight**, three amounts on eighths (a light swing, triplet swing, a hard shuffle) and three on
sixteenths (a touch, drum machine swing, triplet swing). It changes how the notes play and leaves the
notes alone, so trying another feel, or going back to straight, costs nothing. From the API:

```js
await sb.project.swing({ swing: 1 / 3 });                           // triplet swing on eighths, every track
await sb.project.swing({ swing: 0.2, grid: 0.25, tracks: ['t1'] }); // sixteenths, the drums only
await sb.project.swing({ swing: 0 });                               // straight again
```

It returns `{swing, grid, tracks}`, where `tracks` is how many changed; when every track was there already
nothing is recorded for undo. The engine function is `Session::swingSong`.
