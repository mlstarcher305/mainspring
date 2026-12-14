# Recording: punch, count-in and metronome

Record arms a take on every record-enabled track. Three settings shape how a take starts and ends. All
three are saved with the project and are available in the Transport menu, over the API and from the
command line.

## Tap tempo

To set the tempo by feel, press **Shift-T** in time with the music (Transport > Tap Tempo, or "Tap Tempo" in
the command palette). From the second tap the first clock takes the tempo of your taps, averaged over the
last eight and rounded to a tenth of a beat a minute; pause for two seconds and the next tap starts over.
Quick taps are one step to undo. Over the API, set the number itself with `clocks.setTempo`; the averaging
is `signalbox::TapTempo` in `engine/include/signalbox/TapTempo.h` for other front ends.

## Metronome

The metronome clicks on every beat of the first clock while the transport runs, with a higher click on
the first beat of each bar. It is a monitoring sound: it goes to the first output pair unless you send
it elsewhere, and it is left out of exports and bounces. Use it when you only need something to play
against. A Click track is still the choice when the click has to be mixed with effects or printed.

- App: the metronome button beside the transport buttons, Transport > Metronome, or Shift-K.
- API: `transport.setMetronome { "on": true }`.

### Where the click goes

On stage the click usually belongs in the drummer's in-ears and nowhere near the room. Three settings
cover that, and they apply to the count-in as well:

- **Output**: any output pair of the audio device (1-2, 3-4, ...). The click is added to that pair after
  the mix, so no group fader or mute touches it. If the device has fewer outputs, the click is silent.
- **Level**: -60 to +12 dB.
- **Follows**: which clock the metronome counts. The first clock is the default, and the count-in counts
  the same clock.

- App: right-click the metronome button, or Transport > Click Output, Click Level, Click Follows.
- API: `transport.setMetronome { "on": true, "output": 3, "levelDb": -6, "clock": "b" }`. `output` is
  the left channel of the pair, so it is odd. Leave a setting out to keep it.
- Command line: `signalbox transport set-metronome true --output 3 --level-db -6`.

Guide tracks (spoken cues, a count recorded as audio) need nothing special: put them in a group and
route that group to the same output pair as the click.

## Count-in

With a count-in set, pressing Record from a stop clicks that many bars first. The playhead stands still
during the count, so recording begins exactly where the playhead was. The Record button blinks while
the count runs, and `transport.get` reports `recordWaiting: true` with `countInLeftSeconds`. Pressing
Play or Stop during the count cancels it. A count-in applies only when Record starts the transport;
pressing Record while already playing drops in at once.

- App: Transport > Count-In Before Recording (Off, 1, 2 or 4 bars).
- API: `transport.setCountIn { "bars": 2 }` (0 to 8).

## Punch in and out

Punch limits recording to a range. With punch on, Record plays from the playhead as usual and the take
begins at the punch-in point and ends at the punch-out point, to the sample. Playback carries on after
the punch-out. Before the punch-in point `transport.get` reports `recordWaiting: true`; inside the
range it reports `recording: true`.

- App: Transport > Punch In/Out (P) sets the punch range from the selected time range, or from the loop
  range when nothing is selected, and turns punch on. The same command turns it off. The range shows
  as two flags in the ruler.
- API: `transport.setPunch { "enabled": true, "inSeconds": 4, "outSeconds": 8 }`. Setting the range is
  one undo step.

Punch and count-in combine: the count plays first, then playback runs up to the punch-in point.

## In the project file

```json
"transport": {
  "punch": { "enabled": true, "inSeconds": 4, "outSeconds": 8 },
  "countInBars": 2,
  "metronome": true,
  "click": { "output": 3, "levelDb": -6, "clock": "b" }
}
```

All keys are optional and default to off. `click` is written only when it differs from outputs 1-2,
0 dB and the first clock.

## For agents

Read `transport.get` for `punch`, `countInBars`, `metronome`, `click` (present only when it is not the
default), `recordWaiting` and `countInLeftSeconds`.
To record a fixed range without a person at the keyboard: arm the track, call `transport.setPunch`,
seek a bar or two before the punch-in point, call `transport.record`, and poll `transport.get` until
`recording` has been true and is false again.

## Controllers in MIDI takes

A MIDI take keeps what was played besides the notes: control changes (mod wheel, sustain pedal and the
rest), pitch bend and channel pressure. They land in the clip's `controls` and show in the piano roll's
controller lane, where they can be redrawn. The sustain pedal (controller 64) holds notes on the Basic synth, the Sampler and every bundled Faust instrument: notes ring on after their keys until the pedal comes up, live and from a clip. Plugins and WebAssembly instruments are handed the pedal and do with it what they were written to. A message that repeats the value before it is left out. A take from an MPE controller keeps each note's own bend, pressure and timbre: see [MPE.md](MPE.md).

## Capture: keep what was just played

Every MIDI track remembers what it heard while it was not recording, for the last five minutes: its MIDI
input while it is monitored (armed, or Hear set to on), and notes played from the screen or the API.
Transport > **Capture MIDI** (Shift-Cmd-R) makes a clip of the last phrase on every track that heard one.

- A phrase is everything since the last silence of ten seconds, locate, or start or stop of the transport.
- Played while the transport ran, the notes land where they sounded. The clip starts on the bar line before
  the first note and ends on the bar line after the last.
- Played with the transport stopped, the first note starts the clip at the bar the playhead is in, and the
  rest follow at the clock's tempo. The tempo is not guessed from the playing.
- Controllers, pitch bend, pressure and each note's own expression ([MPE](MPE.md)) come along, as in a take.
- The clip goes on a lane of its own where it would cover another clip, as a take does.
- Capturing forgets the phrase, and it is one undo step. What went into a take is not kept for capture.

From the API: `clips.capture {track?}` returns the clips it made, or error 1004 when nothing was played.

## Playing notes without a keyboard

`tracks.playNote {track, note, velocity, channel?}` plays a note into a track at once, as a keyboard would,
whether or not the track is armed. Velocity 0 lets the note go. It is for screen keyboards, phone pages,
panels and agents. The note is recorded while the track is recording, and remembered for capture otherwise.

```sh
signalbox tracks play-note t2 60 --velocity 0.9
signalbox tracks play-note t2 60 --velocity 0
signalbox clips capture
```

Over OSC: `/signalbox/tracks/playNote <track> <note> <velocity>`.
