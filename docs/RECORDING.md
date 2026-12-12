# Recording: punch, count-in and metronome

Record arms a take on every record-enabled track. Three settings shape how a take starts and ends. All
three are saved with the project and are available in the Transport menu, over the API and from the
command line.

## Metronome

The metronome clicks on every beat of the first clock while the transport runs, with a higher click on
the first beat of each bar. It is a monitoring sound: it goes to the first output pair and is left out
of exports and bounces. Use it when you only need something to play against. A Click track is still the
choice when the click has to be routed, mixed or printed.

- App: the metronome button beside the transport buttons, Transport > Metronome, or Shift-K.
- API: `transport.setMetronome { "on": true }`.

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
  "metronome": true
}
```

All three keys are optional and default to off.

## For agents

Read `transport.get` for `punch`, `countInBars`, `metronome`, `recordWaiting` and `countInLeftSeconds`.
To record a fixed range without a person at the keyboard: arm the track, call `transport.setPunch`,
seek a bar or two before the punch-in point, call `transport.record`, and poll `transport.get` until
`recording` has been true and is false again.

## Controllers in MIDI takes

A MIDI take keeps what was played besides the notes: control changes (mod wheel, sustain pedal and the
rest), pitch bend and channel pressure. They land in the clip's `controls` and show in the piano roll's
controller lane, where they can be redrawn. A message that repeats the value before it is left out. A take from an MPE controller keeps each note's own bend, pressure and timbre: see [MPE.md](MPE.md).
