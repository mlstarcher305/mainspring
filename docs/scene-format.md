# Scene files

A scene is a small JSON file describing clocks, tracks and timed commands. It is the spike-stage stand-in for a
project file: the render tests, `mainspring-render` and the app's **Open scene...** button all read it.

```json
{
  "name": "two-clocks",
  "sampleRate": 48000,
  "seconds": 14,
  "clocks": [
    { "id": "A", "bpm": 120, "meter": [4, 4] },
    { "id": "B", "bpm": 90, "meter": [7, 8] }
  ],
  "tracks": [
    { "id": "A-click", "clock": "A", "instrument": "click", "pattern": "metronome", "gain": 0.35, "pan": -0.6 },
    { "id": "B-arp", "clock": "B", "instrument": "synth",
      "pattern": { "lengthBars": 1, "notes": [ { "at": 0, "pitch": 64, "length": 0.4, "velocity": 0.9 } ] } }
  ],
  "commands": [
    { "at": 5, "type": "link", "clock": "B", "to": "A", "ratio": 0.75 },
    { "at": 10, "type": "tempo", "clock": "A", "bpm": 100 }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `clocks[].bpm` | Tempo in quarter notes per minute, whatever the meter. |
| `clocks[].meter` | `[numerator, denominator]`. A 7/8 bar is 3.5 quarters long. |
| `tracks[].clock` | The clock this track follows. Everything on the track, plugins included, hears this clock. |
| `tracks[].instrument` | `click`, `synth` or `tone` (built-in sounds). |
| `tracks[].pattern` | `"metronome"` (one click per meter beat, bar line accented, follows meter changes) or an object with `lengthQuarters` or `lengthBars` and `notes`. |
| `notes[].at`, `length` | Positions in quarter notes from the start of the pattern. The pattern loops. |
| `commands[].at` | Seconds from the start. |
| `tempo` command | Sets a clock's tempo from that exact sample on. A linked clock is unlinked. |
| `link` command | Links `clock` to `to` so its tempo is `to`'s tempo times `ratio`. Takes effect on `to`'s next bar line, where `clock` jumps to the start of its own next bar. |
| `unlink` command | Keeps the current tempo and position, and stops following. |
