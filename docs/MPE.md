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
quarter. The bend range on those channels is 48 semitones, the MPE default. Stopping sends all notes off and
a centred bend on channels 2 to 16.

A clip without any expression plays exactly as before, on channel 1.

What follows it:

- The built-in synth bends each note by itself, swells with pressure and opens its filter with timbre.
- AU and VST3 instruments receive the channels as sent. Turn MPE on in the instrument and set its bend range
  to 48 semitones.
- MIDI effects keep each note's channel.
- The sampler and drum racks play the notes and ignore the expression.
- A track whose MIDI output is set to one channel sends everything on that channel, which flattens the
  expression. Leave the output on "Channel: as played" for an MPE synth.

## Recording

A take is treated as MPE when its notes arrive on two or more channels from 2 to 16. Bend, pressure and
CC 74 on those channels then go into the note held on that channel, and each note starts with what its
channel was last told. Everything on channel 1 stays a clip controller. A take from an ordinary keyboard is
recorded as before. Set the controller's bend range to 48 semitones.

## In the piano roll

The lane menu at the bottom has **Note bend**, **Note pressure** and **Note timbre**. The lane shows the
curve of every note that has one; selected notes are brighter and show their points.

- Drag in the lane to draw a straight line into the selected notes, or with nothing selected into the notes
  sounding where the drag begins. The bend lane reaches 12 semitones up and down and lands on whole
  semitones; hold Alt for free values and a finer step.
- Right-drag removes the points under the drag.
- Tools > Clear this lane's note expression clears that type on the selected notes (or all).

Moving, copying, splitting and linking notes keeps their expression. A note made shorter keeps points past
its end; they are not played.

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

- Bends drawn on the note itself in the grid; the lane is the only editor.
- A setting for the bend range (it is 48 semitones).
- MPE zones other than the lower zone, and sending the MPE configuration message.
- Expression into Faust and WebAssembly instruments (they receive the MIDI but the bundled ones do not use
  it).
