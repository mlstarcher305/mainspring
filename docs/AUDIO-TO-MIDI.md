# Audio to MIDI

Kind: core change (an analysis in the engine, a clip action and an API method).

Signalbox can listen to an audio clip and write what it hears as a MIDI clip: hum a bass line and get its
notes, or turn a drum loop into kick, snare and hat notes you can re-voice with the Drum Machine. The audio
clip stays where it is; the MIDI clip lands at the same place, with the same length, on a new track.

## In the app

Right-click an audio clip in the arrangement and pick **Convert to MIDI on a new track**, then:

- **Melody (one note at a time)** for a voice, a bass, a lead or a whistled tune. The notes go on a new
  MIDI track.
- **Melody with pitch bends (vibrato, scoops)** for the same kind of line when the way the pitch moves is
  part of it: a sung note's vibrato, a scoop up to a note, a bent string. Each note carries the movement
  heard inside it as its own bend ([MPE.md](MPE.md)), so the built-in synth or an MPE instrument plays it
  back, and the Note bend lane in the piano roll shows and edits it.
- **Drums** for a beat. The notes go on a new trigger track with the Drum Machine: kick on note 36, snare
  on 38, closed hi-hat on 42, open hi-hat on 46, crash cymbal on 49, and low, mid and high tom on 45, 47 and 50.

The new clip is selected. Undo takes the track and the clip away in one step.

## What it hears

| Mode | How | Works well | Does not work |
| --- | --- | --- | --- |
| Melody | A pitch estimate every 10 ms (the YIN method), joined into notes where the pitch holds; a new note starts when the pitch moves by more than about two thirds of a semitone, or the same pitch is struck again | One clear voice from about 40 Hz (the low E of a bass) to 1500 Hz, dry or with light reverb | Chords, two instruments at once, heavy distortion, drums |
| Drums | The transient detector that slicing uses, then each hit is sorted by where its energy sits: mostly below 150 Hz is a kick, mostly above 6 kHz is a hat, anything else a snare. A hit that rings at a clear pitch from 75 Hz up with next to nothing above 1 kHz is a tom: low under 115 Hz, mid under 185 Hz, high above. A hat that still has 2% of its brightness a tenth of a second on is an open hat, and one that still rings half a second on is a crash cymbal | Kick, snare, hat, cymbal and tom patterns, one hit at a time | Open hats and cymbals with another hit less than 0.2 s (0.62 s for a cymbal) after them, which come out as closed hats; toms hit less than 60 ms before the next hit, and hits that land together (a kick with a hat comes out as whichever is louder in its band) |

Velocity follows how loud each note is next to the loudest one in the clip. Vibrato stays inside one note
at its middle pitch (a swing that comes back within a fifth of a second is not a new note). Plain Melody
writes no bend. The bends mode (`expressive` in the API) writes the pitch inside each note as bend points
in semitones from the note, wherever it moves at least a tenth of a semitone, at most 256 points a note; a
note held straight gets none. In that mode a slide joins two notes into one: when the pitch travels from
one to the other for a twentieth of a second or more without a silence, and no further than an octave, the
result is a single note at the pitch it spends longest on, with a bend that makes the journey (a bent
string, a scoop into a note, portamento). A plain step from one note to the next arrives at once and stays
two notes. A clip that follows the tempo (or has warp
markers) is read through its warp, so the notes line up with what you hear. For a looped clip the first
pass is converted and the MIDI clip loops the same way.

**Sensitivity** (0 to 1, default 0.5): higher values take quieter and breathier notes and softer hits, and
find more false ones. The clip menu offers three settings for each mode: the plain entry (0.5), "quiet notes
too" or "soft hits too" (0.8), and "clear notes only" or "loud hits only" (0.25). If the first try gives
too many or too few notes, undo and pick another. The API takes any value.

## API

```sh
signalbox clips to-midi t1 c3                       # a melody, onto a new MIDI track
signalbox clips to-midi t1 c3 --mode expressive     # a melody with each note's vibrato and scoops as bends
signalbox clips to-midi t1 c3 --mode drums          # a beat, onto a new trigger track
signalbox clips to-midi t1 c3 --to-track t4 --sensitivity 0.7
```

`clips.toMidi` takes `track`, `clip`, and optionally `mode` (`melody`, `expressive` or `drums`), `toTrack` (a track that
holds notes) and `sensitivity`. It answers with the track, the new clip (with its notes) and how many notes
it wrote. A clip with nothing to hear is an error (1004), and so is a target track that holds audio or
signals.

For agents: the result's `clip.notes` are ordinary notes (`start` and `length` in quarters from the clip's
start, `pitch`, `velocity`, and in expressive mode `expression` points of kind `bend`), so they can be cleaned up with `clips.quantize` or rewritten with
`clips.setNotes` straight away.

## Limits for now

- One note at a time. Chords and full mixes need a different method (see stem separation on the roadmap).
- No pressure or timbre from the audio (bends only).
- Eight drum voices (kick, snare, closed and open hat, crash, three toms). Rides and claps come out as the nearest of those.
- The work happens at once on the message thread: a few seconds of audio takes a blink, several minutes
  takes a second or two.
