# Example track kinds

Each folder here is a track kind package: a `signalbox-kind.json` and the files it uses. Copy a folder into
`~/.signalbox/kinds/` and call `kinds.reload` (or restart Signalbox) to use it. [docs/TRACK-KINDS.md](../../docs/TRACK-KINDS.md)
explains the format.

| Kind | What it shows |
| --- | --- |
| [motor-axis](motor-axis/) | A new sort of content: one axis of a machine, as a position curve, a speed-limit curve and a cue lane. It works with any output port (the OSC out extension sends its lanes as `/axis/position`, `/axis/speed` and `/axis/cue`). |

The bundled audio, MIDI, signal and trigger kinds are in [kinds/](../../kinds/), in the same format.

## What is not here, and why

A track kind is for a new sort of content or a new way to edit it. Most ideas are something else, and
Signalbox refuses a kind package that is really a bundled kind with a sound loaded. Two examples used to live
in this folder and were exactly that mistake:

- **Tape** was an audio track with a saturation insert and its own strip. Tape is an **audio effect**:
  it is now [modules/effects/tape.dsp](../../modules/effects/tape.dsp) and loads on any track.
- **Faust drums** was a MIDI track with a drum synth in its instrument slot. Drums are an **instrument**:
  the Drum Machine and [modules/instruments/drums.dsp](../../modules/instruments/drums.dsp) load on any
  track that holds MIDI.

[docs/EXTENDING.md](../../docs/EXTENDING.md) says which kind of extension fits which idea.
