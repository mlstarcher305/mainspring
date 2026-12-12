# Note expression (MPE)

A note in a MIDI clip can carry its own expression: how its pitch bends, how hard it is pressed and how its
timbre moves while it sounds. This is what MPE controllers (Seaboard, LinnStrument, Osmose, Push 3) send, and
what lets one note of a chord slide while the others stay put. Clip-wide controllers (the mod wheel, the
pitch wheel) are a different thing and still live in the clip's controller lanes.

## What a note holds

Each note has an optional list of points. A point has a time in quarters from the note's start, a type and a
value. Values move in a straight line between points of the same type and hold after the last one.

| Type | Value | Rest |
| --- | --- | --- |
| `bend` | semitones, -48 to 48 | 0 |
| `pressure` | 0 to 1 | 0 |
| `timbre` | 0 to 1 (MIDI CC 74) | 0.5 |

## How it plays

A clip in which any note has expression plays in MPE fashion: every note of the clip goes out on a MIDI
channel of its own, from 2 to 16, and its bend, pressure and timbre are sent on that channel. The channel
that has been free the longest is taken, so a release tail is disturbed as late as possible. Each channel is
put right (bend, pressure, timbre) just before its note starts, and curves are sent in steps of a 64th of a
quarter. The bend range on those channels is 48 semitones, the MPE default, unless the track says
otherwise (see [Bend range](#bend-range)). Stopping sends all notes off and
a centred bend on channels 2 to 16.

A clip without any expression plays exactly as before, on channel 1.

What follows it:

- The built-in synth bends each note by itself, swells with pressure and opens its filter with timbre. It
  also follows polyphonic aftertouch, the pressure some keyboards send for each key on one channel.
- A track with expressive notes announces the layout first, with the MPE Configuration Message (RPN 6 on
  channel 1 saying 15 member channels): when such notes first appear on the track and each time play starts
  on them. Instruments and hardware that switch to MPE on that message need no setting by hand; others
  ignore it. The bend range follows it, because the message resets the receiver's range.
- AU and VST3 instruments receive the channels as sent. Turn MPE on in the instrument and set its bend range
  to 48 semitones, or set the track's bend range to the instrument's.
- MIDI effects keep each note's channel.
- The sampler, when it plays one file across the keys, follows each note's bend, pressure and timbre:
  pressure makes the note louder (up to 6 dB at a full press; the Pressure parameter sets how much, 0 to 12)
  and timbre below its middle closes a low-pass filter over the note (the Timbre parameter sets how far).
  Aftertouch from an ordinary keyboard does the same for every note. Sampler kits and drum racks play the
  notes and ignore the expression.
- A track whose MIDI output is set to one channel sends everything on that channel, which flattens the
  expression. Leave the output on "Channel: as played" for an MPE synth.

## Recording

A take is treated as MPE when its notes arrive on two or more channels from 2 to 16. Bend, pressure and
CC 74 on those channels then go into the note held on that channel, and each note starts with what its
channel was last told. Everything on channel 1 stays a clip controller. A take from an ordinary keyboard is
recorded as before. Set the controller's bend range to 48 semitones, or the track's to the controller's.

## Bend range

A full pitch bend on a note's channel is 48 semitones, as MPE has it. Instruments and controllers that use
another range (12 and 24 are common) need the track to agree with them: open the track's menu and pick
**MPE bend range** (2, 12, 24, 48 or 96 semitones), or from the API:

```js
await sb.tracks.update({ track: 't2', mpeBendRange: 24 });
```

- Bends in clips are kept in semitones, so changing the range does not change what a clip says. It changes
  the bytes that are sent: a 12 semitone bend is a quarter of the way at 48 and half way at 24. A bend
  further than the range goes as far as the range does.
- The track tells its instrument the range with the standard message for it (pitch bend sensitivity, RPN 0,
  on channels 2 to 16) when the setting changes and each time play starts on clips with expression. The
  built-in synth follows it, and so do instruments and hardware that listen for it; set the others by hand.
- Takes recorded from an MPE controller are read with the track's range, so set it to the controller's
  before recording.
- It is saved with the project and undoable.

## In the piano roll

The lane menu at the bottom has **Note bend**, **Note pressure** and **Note timbre**. The lane shows the
curve of every note that has one; selected notes are brighter and show their points.

- Drag in the lane to draw a straight line into the selected notes, or with nothing selected into the notes
  sounding where the drag begins. The bend lane reaches 12 semitones up and down and lands on whole
  semitones; hold Alt for free values and a finer step.
- Right-drag removes the points under the drag.
- Tools > Clear this lane's note expression clears that type on the selected notes (or all).
- A note with a bend also shows it in the grid, whatever lane is open: a line over the note that follows
  where its pitch really goes, one row for a semitone, so a scoop starts below the note and a vibrato
  wavers around it.

Moving, copying, splitting and linking notes keeps their expression. A note made shorter keeps points past
its end; they are not played.

**Glide.** The tools menu has "Glide: slide each note into the next". Each selected note (or every note)
gets a bend over its last sixteenth that lands on the pitch of the note after it, the way a singer or a
fretless bass joins two notes. It needs the next note to start as this one ends, or within a sixteenth after.
Run it on a bass line or a lead and the notes join; the bend lane shows what it drew, and you can redraw
any of it there.

From the API it is `clips.glide {track, clip, glide?, notes?}` (`signalbox clips glide drums c1`); `glide` is
how long the slide takes in quarters, a sixteenth unless given.

## API and project file

`clips.addMidi` and `clips.setNotes` take notes with `expression`:

```json
{"start": 0, "length": 2, "pitch": 67, "velocity": 0.9,
 "expression": [{"at": 0, "type": "bend", "value": 0}, {"at": 1, "type": "bend", "value": 7},
                {"at": 0.5, "type": "pressure", "value": 1}]}
```

```sh
signalbox clips add-midi t2 0 4 --notes '[{"start":0,"length":2,"pitch":67,"expression":[{"at":0,"type":"bend","value":0},{"at":1,"type":"bend","value":2}]}]'
```

In the project file a note stores it by type, as pairs of time and value:
`"expression": {"bend": [[0, 0], [1, 7]], "pressure": [[0.5, 1]]}`.

## Not done yet

- Editing a bend on the note itself in the grid: the grid shows it, the lane edits it.
- MPE zones other than the lower zone.
- Pressure and timbre into the bundled WebAssembly pluck (it follows each note's bend). Faust instruments
  follow bends by themselves and take pressure and timbre through tagged controls ([faust-modules.md](faust-modules.md)); the bundled Simple Synth opens its filter with both.
