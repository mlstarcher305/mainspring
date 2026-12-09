# Project format

A Mainspring project is a folder whose name ends in `.mainspring`:

```
Song.mainspring/
  project.json      everything except audio
  audio/            every recording and imported audio file the project uses (WAV)
```

Saving copies any audio a clip uses into `audio/`, so the folder is complete on its own and can be moved,
zipped or put in git. `project.json` refers to those files by relative path.

`project.json` is plain JSON, written to be read and edited by people and by coding agents. A scene file
(see [scene-format.md](scene-format.md)) is a valid project too: the project format is a superset.

## Example

```json
{
  "format": "mainspring-project",
  "version": 1,
  "sampleRate": 48000,
  "transport": { "loop": { "enabled": false, "startSeconds": 0, "endSeconds": 8 } },
  "clocks": [
    { "id": "A", "bpm": 120, "meter": [4, 4] },
    { "id": "B", "bpm": 90, "meter": [7, 8], "link": { "to": "A", "ratio": 0.75 } }
  ],
  "tracks": [
    {
      "id": "t1", "name": "Vocal", "kind": "audio", "clock": "A",
      "gain": 0.8, "pan": 0, "muted": false, "solo": false, "monitor": "auto",
      "input": { "audio": [0, -1], "midi": false },
      "slots": [ { "slot": 1, "kind": "faust", "path": "/Users/me/lowpass.dsp", "watch": true } ],
      "clips": [
        { "id": "c1", "name": "Vocal take 1", "type": "audio", "start": 4,
          "file": "audio/Vocal take 1.wav", "offset": 0, "frames": 96000, "gain": 1 }
      ]
    },
    {
      "id": "t2", "name": "Keys", "kind": "midi", "clock": "B",
      "input": { "audio": [-1, -1], "midi": true },
      "slots": [ { "slot": 0, "kind": "builtin", "name": "synth" } ],
      "clips": [
        { "id": "c2", "name": "Keys", "type": "midi", "start": 3.5, "length": 7,
          "notes": [ { "at": 0, "pitch": 62, "length": 0.5, "velocity": 0.7 } ] }
      ]
    }
  ]
}
```

## Fields

**Top level.** `format` is always `"mainspring-project"`; `version` is 1. A file with a higher version is
refused rather than half-read. `sampleRate` records the rate the project was saved at (informational).

**Clocks.** `id` is a short name tracks refer to. `bpm` is quarter notes per minute. `meter` is
`[numerator, denominator]`. A linked clock has `link: {to, ratio}`: its tempo is the other clock's tempo times
`ratio`, and its bar lines start together with the other clock's.

**Tracks.** `kind` is `"audio"` or `"midi"` (it only changes defaults; any track can hold any clip). `clock`
names the clock the track follows. `monitor` is `"off"`, `"auto"` (hear the input while armed) or `"on"`.
`input.audio` is `[left, right]` device input channels counted from 0, `-1` for none (right `-1` means mono);
`input.midi` means the track takes notes from every MIDI input. A track may also have a looping `pattern`
(the scene format's patterns; click tracks use `"metronome"`) and the scene shorthand `"instrument": "synth"`.

**Slots.** Slot 0 is the instrument, 1 to 4 are effects in order. `kind` picks what loads it:
`"builtin"` (with `name`: `synth`, `click` or `test-tone`), `"faust"` (with `path` to a `.dsp` file, reloaded
when it changes if `watch` is true, or inline `code`), `"plugin"` (with `plugin`, the plugin's identifier
string, and `name`). Plugin settings are not saved yet.

**Clips.** Positions are in quarter notes **on the track's own clock**, so a clip stays on its bar when that
clock's tempo changes. MIDI clips have `length` (quarters) and `notes`, each with `at` and `length` in
quarters from the clip start, `pitch` (MIDI note number) and `velocity` (0 to 1). Audio clips have `file`,
`offset` (first frame of the file to play) and `frames` (how many to play); they play at the file's own speed,
so only their start follows tempo.

**Mixer.** Optional; a project without it plays every track straight into the master bus. Saved by Mainspring
0.2 and later:

```json
"mixer": {
  "master": { "gain": 1, "pan": 0, "muted": false, "automationOn": true, "automation": [],
              "parameters": {}, "slots": [{ "kind": "" }, { "kind": "" }, { "kind": "" }, { "kind": "" }] },
  "buses": [
    { "id": "b1", "name": "Echo", "gain": 1, "pan": 0, "muted": false, "clock": "A",
      "automationOn": true, "automation": [], "parameters": { "0:time": 0.45 },
      "slots": [{ "kind": "faust", "name": "echo", "code": "..." }, { "kind": "" }, { "kind": "" }, { "kind": "" }] }
  ],
  "tracks": {
    "t2": { "output": "master",
            "sends": [{ "bus": "b1", "level": 0.5, "preFader": false }, { "bus": "", "level": 0, "preFader": false },
                      { "bus": "", "level": 0, "preFader": false }, { "bus": "", "level": 0, "preFader": false }],
            "automationOn": true,
            "automation": [{ "target": "gain", "points": [{ "quarter": 0, "value": 0 }, { "quarter": 8, "value": 0.7 }] }],
            "parameters": { "0:tone": 0.4 } }
  }
}
```

Track gain, pan, mute and solo stay on the track itself; `mixer.tracks` holds only routing, sends, automation
and parameter values, keyed by track id. A bus has four effect `slots` (the same specs as track slots) and the
`clock` its automation follows (the first clock when missing). `output` is `"master"` or a bus id. Automation
`target` is `gain`, `pan`, `mute`, `send:N` or `param:SLOT:ID`; point positions are quarters on the strip's
clock, and `step: true` holds a value until the next point instead of ramping. `parameters` maps
`"SLOT:ID"` to a value; they are set again whenever the slot reloads. Unknown bus ids, tracks and targets are
ignored when opening.
