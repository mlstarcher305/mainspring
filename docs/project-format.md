# Project format

A Signalbox project is a folder whose name ends in `.signalbox`:

```
Song.signalbox/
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
  "format": "signalbox-project",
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
      "midiEffects": [ { "kind": "builtin", "name": "arpeggiator", "params": { "rate": 1, "octaves": 2 } } ],
      "clips": [
        { "id": "c2", "name": "Keys", "type": "midi", "start": 3.5, "length": 7,
          "notes": [ { "at": 0, "pitch": 62, "length": 0.5, "velocity": 0.7 } ] }
      ]
    }
  ]
}
```

## Fields

**Top level.** `format` is always `"signalbox-project"`; `version` is 1. A file with a higher version is
refused rather than half-read. `sampleRate` records the rate the project was saved at (informational).

**Clocks.** `id` is a short name tracks refer to. `bpm` is quarter notes per minute. `meter` is
`[numerator, denominator]`. A linked clock has `link: {to, ratio}`: its tempo is the other clock's tempo times
`ratio`, and its bar lines start together with the other clock's.

A clock whose tempo or meter changes along the way also has `tempo` and/or `meters`. Each list is complete,
its first entry repeating `bpm` or `meter`:

```json
"tempo":  [{"at": 0, "bpm": 100, "ramp": true}, {"at": 32, "bpm": 140, "ramp": false}],
"meters": [{"bar": 1, "meter": [4, 4]}, {"bar": 9, "meter": [7, 8]}]
```

A tempo entry starts at `at` quarters; with `ramp` the tempo moves in a straight line (per quarter) to the
next entry's tempo, otherwise it holds until then. A meter entry starts at the beginning of bar `bar`,
counted from 1 as people count bars. A linked clock takes its tempo from the other clock, so its own `tempo`
list only matters once it is unlinked; its `meters` always apply.

A clock with a key also has `"key": {"root": 2, "scale": "minor"}` (root 0 is C), and key changes along it are `"keyChanges": [{"at": 32, "root": 2, "scale": "major"}]`: see [KEYS.md](KEYS.md). A clock with a chord progression has `"chords": [{"at": 0, "root": 0, "type": "maj"}]`: see [CHORDS.md](CHORDS.md).

MIDI clips that share their notes carry the same `"link"` id: see [LINKED-CLIPS.md](LINKED-CLIPS.md).
A note with its own bend, pressure or timbre has `"expression": {"bend": [[at, value], ...]}`: see [MPE.md](MPE.md).
A MIDI clip written as a text pattern has `"pattern": {"text": "bd*2 [~ sn]", "cycle": 4}` next to the notes the text made: see [PATTERNS.md](PATTERNS.md).

**Tracks.** `kind` is the id of the track's [kind](TRACK-KINDS.md): `"audio"`, `"midi"`, `"signal"` or any installed kind's id. It sets what a new track starts with and how front ends show it; the track's contents are all saved here, so the project opens even where the kind is not installed. `clock`
names the clock the track follows. `monitor` is `"off"`, `"auto"` (hear the input while armed) or `"on"`.
`input.audio` is `[left, right]` device input channels counted from 0, `-1` for none (right `-1` means mono);
`input.midi` means the track takes notes from every MIDI input. `player` is how the track plays audio clips that follow the
tempo: `"stretch"` (pitch kept, the default, left out when saved) or `"varispeed"` (pitch follows speed, like
tape); a file without it takes its kind's player. A track may also have a looping `pattern`
(the scene format's patterns; click tracks use `"metronome"`) and the scene shorthand `"instrument": "synth"`.

**Slots.** Slot 0 is the instrument, 1 and up are effects in order. A track has 5 slots unless its chain
was grown or shrunk; then `"slotCount"` (1 to 128) gives the length, and files without it open as 5.
Groups and buses save their chain as the length of their `slots` list. `kind` picks what loads it:
`"builtin"` (with `name`: `synth`, `click` or `test-tone`), `"faust"` (with `path` to a `.dsp` file, reloaded
when it changes if `watch` is true, or inline `code`), `"plugin"` (with `plugin`, the plugin's identifier
string, and `name`), `"clap"` (with `path` to a `.clap` file and `plugin`, the CLAP id). A slot may also carry `state`: the processor's own settings as text (for a plugin,
its state blob in base64), saved on every save and handed back when it loads.

**Clips.** Positions are in quarter notes **on the track's own clock**, so a clip stays on its bar when that
clock's tempo changes. Every clip has `id`, `name`, `type` and `start`. Optional on any clip: `muted: true`
(kept but not heard, like an unused take) and `lane`, the row it is drawn in within its track (0 to 63,
default 0). See [Takes and comping](TRACK-KINDS.md#takes-and-comping).

MIDI clips have `length` (quarters) and `notes`, each with `at` and `length` in quarters from the start of
the clip's content, `pitch` (MIDI note number) and `velocity` (0 to 1). Optional: `offset`, the content
quarter heard at the clip's start (a clip trimmed at the front has one), and `loop`, a length in quarters:
the content from 0 to `loop` then repeats for as long as the clip lasts. Notes are cut at the clip's end and
at each loop end.

Audio clips have `file`, `offset` (first frame of the file to play), `frames` (how many to play) and `gain`,
and optionally `fadeIn` and `fadeOut` in seconds (equal-power curves), `crossfade` (seconds the clip plays on past
its end under the next clip's fade-in, see [CROSSFADES.md](CROSSFADES.md)), `warp` (tempo-following clips: a list of
`{"quarter": content quarter, "time": seconds into the file}` markers, see [WARP.md](WARP.md)) and `envelope`, a list of
`{"at": seconds, "gain": linear}` points placed by time in the file (not in the clip), so the shape stays on
the sound when the clip is trimmed or split; the gain moves in a straight line between points. They play at the file's own speed, so
only their start follows tempo. An audio clip with `stretch: {"bpm": N}` follows its track's tempo instead:
the file was played at N BPM, and the clip then has `length` (quarters), `contentOffset` and `loop` in
quarters, exactly like a MIDI clip, with content quarter 0 at frame `offset` of the file; `frames` is ignored.

**Frozen tracks.** A frozen track also has `frozen`: an audio clip (same fields as above) holding a render of
the track from its start, before its fader and pan, which plays in place of the track's clips, instrument and
inserts. The track's own `clips` and `slots` are kept as they were. `frozen.source` is a fingerprint of the
clips and slots the render was made from, so a front end can tell when they have changed since. Remove
`frozen` and the track plays normally again.

**Swing.** `"groove": {"swing": 0.333, "grid": 0.5}` plays every second step of `grid` quarters (0.5 eighths,
0.25 sixteenths) late on the track's MIDI clips. `swing` 0 is straight, 1/3 puts the late step on the
triplet, 0.75 is the most. Steps count from quarter 0 of the track's clock. Written only when swing is on.

**Colour.** `"colour": 3` on a track gives it one of the theme's six colours (0 to 5) in place of its
kind's. Written only for a track that has one.

**MIDI output.** A track can also have `"midiOut": {"device": "IAC Driver Bus 1", "channel": 2}`: the MIDI it
plays (from its clips and its inputs) is sent to that MIDI output device as well as to its instrument.
`channel` 1-16 rewrites every message to that channel; 0 or missing keeps the channels as they are. The
device is named, not numbered, so a project opened on another machine finds the port with the same name.

**Mixer.** Optional; a project without it gets one group, Main, going to outputs 1-2, with every track in
it. Saved by Signalbox since nested groups (`"routing": 2`):

```json
"mixer": {
  "routing": 2,
  "mixTarget": "out:1-2",
  "groups": [
    { "id": "main", "name": "Main", "mode": "sum", "output": "out:1-2", "gain": 1, "pan": 0, "muted": false,
      "colour": 0, "automationOn": true, "automation": [], "parameters": {},
      "slots": [{ "kind": "" }, { "kind": "" }, { "kind": "" }, { "kind": "" }] },
    { "id": "g1", "name": "Echo", "mode": "sum", "output": "main", "gain": 1, "pan": 0, "muted": false,
      "colour": 0, "clock": "A", "automationOn": true, "automation": [], "parameters": { "0:time": 0.45 },
      "slots": [{ "kind": "faust", "name": "echo", "code": "..." }, { "kind": "" }, { "kind": "" }, { "kind": "" }] },
    { "id": "g2", "name": "Lights", "mode": "vca", "link": true, "output": "none", "port": "dmx", "intensity": 0.8,
      "gain": 1, "pan": 0, "muted": false, "colour": 1, "automationOn": true, "automation": [], "parameters": {} }
  ],
  "tracks": {
    "t2": { "output": "main",
            "sends": [{ "bus": "g1", "level": 0.5, "preFader": false }, { "bus": "", "level": 0, "preFader": false },
                      { "bus": "", "level": 0, "preFader": false }, { "bus": "", "level": 0, "preFader": false }],
            "automationOn": true,
            "automation": [{ "target": "gain", "points": [{ "quarter": 0, "value": 0 }, { "quarter": 8, "value": 0.7 }] }],
            "parameters": { "0:tone": 0.4 } }
  }
}
```

Track gain, pan, mute and solo stay on the track itself; `mixer.tracks` holds only routing, sends, automation
and parameter values, keyed by track id. Every `output` (a track's or a group's) is a group id, a pair of
outputs (`"out:1-2"`, `"out:3-4"`, ...) or `"none"`; an output that names a missing group, or a group that
would go into itself, opens as `"none"` (tracks: the main group). A group's `mode` is `sum` (four effect
`slots`, the same specs as track slots) or `vca` (no audio of its own, no slots); `link`, `port` and
`intensity` are described in MIXING.md. `clock` is what its automation follows (the first clock when
missing). `mixTarget` is the output pair that counts as the mix. Automation `target` is `gain`, `pan`,
`mute`, `send:N` or `param:SLOT:ID`; point positions are quarters on the strip's clock, and `step: true`
holds a value until the next point instead of ramping. `parameters` maps `"SLOT:ID"` to a value; they are
set again whenever the slot reloads.

Older projects (Signalbox 0.2 to the first nested-groups release) saved `"master"`, `"buses"` (each going to
the master) and `"groups"` of kind `vca` or `link` with `members`. They open as: Main (id `main`, the old
master, going to `out:1-2`), one group per bus going to Main, and one `vca` group per old group (link on
for link groups) holding the old members and going where its first member went. Controls and MIDI learn on
`master` move to `main`. Unknown tracks and targets are
ignored when opening. A signal track has a `"signal"` object: `type`, `port`, `loop` (quarters, 0 for none) and `lanes`, each `{id, name, kind: "curve"|"cues", min, max, default, address, level?, points: [{quarter, value, step?}], cues: [{quarter, name, data}]}` (see SIGNALS.md).

Markers are an optional top-level `"markers"` list: `[{ "id": "m1", "name": "Chorus", "seconds": 32, "colour": 3 }]`,
in seconds from the start of the timeline (so the same on every clock), sorted by time. `colour` is an
index into the theme's clock colours and is left out for the default. Adding, moving, renaming and removing
markers can be undone.

The cue list is an optional top-level `"cues"` list, in play order:
`[{ "id": "q1", "marker": "m1", "follow": "next" }, { "id": "q2", "marker": "m3", "end": "m4", "name": "Outro", "follow": "wait", "wait": 4 }]`.
`marker` is where the cue starts; `end` (left out for the next marker in time) where it ends; `name` (left out
to show the marker's name); `follow` is `next`, `stop`, `wait` or `loop`, and `wait` is in seconds. Removing a
marker removes the cues that start at it. Cue edits can be undone. See [PERFORMANCE.md](PERFORMANCE.md#the-cue-list).

The app's `"ui"` object may hold `trackHeights` and `foldedGroups` (groups folded
away in the arrangement); it is not part of undo.

## MIDI effects

A track's `midiEffects` list is its MIDI-effect chain, in the order notes meet
the effects (left out when empty). Each entry is a slot spec (`kind`, `name`,
`path`, `code`, `plugin`, `sandbox`, `watch`, `state`) plus `bypass` (true
when turned off) and `params` (values set, by parameter id; parameters left
out use their defaults). See [MIDI-EFFECTS.md](MIDI-EFFECTS.md).

## Modulators

A strip's entry under `mixer` may hold `"modulators"`: see [MODULATION.md](MODULATION.md).

## Templates

A built-in template is a project document with one extra top-level key, `"template": {"name", "description"}`,
which is ignored when the document is opened as a project. See [TEMPLATES.md](TEMPLATES.md).

## Comparing and merging projects

`project.json` is text, so a project folder can live in git. The command line reads two saved projects
and says what changed in musical terms, matching clocks, tracks, clips and groups by their ids. It needs
no running Signalbox, and each argument is a `.signalbox` folder or a `project.json`:

```
$ signalbox project diff Monday.signalbox Tuesday.signalbox --human
clock A
  bpm: 120 is now 100
track "Piano"
  name: "Keys" is now "Piano"
  slot 1 (chorus) added (faust)
track "Piano" > clip "Riff"
  notes: 1 note added (2 before, 3 now)
Project
  track "Drums" added (trigger, 0 clips)
```

Without `--human` the same list comes as JSON: `{"same": false, "changes": [{"where": [...], "change":
"added" | "removed" | "changed" | "moved", "text": "..."}]}`. A note that moved or changed length counts
as one removed and one added. Key order inside the file is ignored.

`signalbox project merge <base> <ours> <theirs> --out merged.json` combines two sets of changes made
from the same starting point. Changes to different things are both kept: one person's new notes in a
clip and another's new track, a tempo change and a renamed track, notes added by both to the same clip.
When both changed the same value differently, ours is kept, the place is printed on standard error as
`conflict: ...`, and the exit code is 1. Something removed on one side and changed on the other is kept
and reported the same way. Audio files are not merged; copy both `audio/` folders together.

To have git use it for every project, add to `.gitattributes`:

```
*.signalbox/project.json merge=signalbox
```

and to `.git/config` (or with `git config`):

```
[merge "signalbox"]
    name = Signalbox project merge
    driver = signalbox project merge %O %A %B --out %A
```

## Other programs

To move a song to or from Bitwig Studio, Studio One or Cubase, see [DAWPROJECT.md](DAWPROJECT.md).
For a plain MIDI file of the notes, which nearly every music program reads, see [MIDI-FILES.md](MIDI-FILES.md).
