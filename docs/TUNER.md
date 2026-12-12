# Tuner

The Tuner is a built-in audio effect that listens to what passes through it and shows the note it hears
and how far off it is. It goes in any effect slot, on a track or a group, so it tunes a guitar on an audio
track, checks a synth, or watches a vocal.

Kind: an audio effect (see [EXTENDING.md](EXTENDING.md)). It is a device in a slot, with no view of its own.

## Adding one

Right-click in a track's device chain, or use a slot's menu, and choose **Built in > Tuner**. For an
instrument on an input, arm the track or set Hear to on so its audio reaches the chain.

From the API: `slots.set { track, slot, kind: "builtin", name: "tuner" }`.

## What the card shows

| Readout | Id | What it says |
| --- | --- | --- |
| Note | `note` | The nearest note, such as E2 or A4, or `-` when nothing is heard. |
| Cents | `cents` | How far the pitch is from that note, from -50 (flat) to +50 (sharp). The bar grows left or right from the middle; in tune is an empty bar and 0. |
| Frequency | `frequency` | The pitch in Hz. |

| Control | Id | Values | What it does |
| --- | --- | --- | --- |
| A4 (Hz) | `reference` | 415 to 466, default 440 | The pitch of the A above middle C that the notes are measured from. |
| Mute | `mute` | 0 Off, 1 On | On silences the track after the Tuner while it keeps listening, for tuning on stage. Like every control it can be tied to a foot switch with MIDI learn. |

## What to know

- On a clock whose [concert pitch](TUNING.md) is not 440 Hz the Tuner measures against the clock's A, so a
  guitar tuned with it matches the instruments on that clock. The A4 control counts on a clock at 440.
- It hears one note at a time, from about 30 Hz (the low B of a five-string bass) to 1500 Hz. Chords and
  drums give no steady reading.
- The reading is the middle of the last three estimates, 20 a second, so it settles within a tenth of a
  second or so. It stays through a note's tail and clears after 0.4 s of silence or noise.
- The audio passes through untouched unless Mute is on, and the Tuner adds no delay.
- The slot's own on/off button bypasses it, and then it stops listening.

## For agents

`mixer.readouts { strip, slot }` returns `note` (the MIDI note number as `value`, -1 for none, and the name as
`text`), `cents` and `frequency`. Read it a few times a second. `mixer.setParameter` sets `reference` and
`mute`.
