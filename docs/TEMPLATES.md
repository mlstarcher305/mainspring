# Templates

A template is a project to start a new one from: its clocks, tracks, groups, sounds, effects, routing and
whatever clips it holds. Starting from a template gives an unsaved project, so the template itself never
changes by working in it.

## In the app

- **File > New from Template** lists the built-in templates first, then your own.
- **File > Save as Template...** saves the project that is open as a template, under a name you give it. The
  project stays the project it was, with its folder and its unsaved changes.
- **File > New from Template > Show Templates Folder** opens the folder so you can rename or delete templates.
- The command palette (Cmd-Shift-P) has "New from ..." for every template and "Save as Template".

The first save of a project started from a template asks where to put it, and copies any audio the template
held into the new project folder.

## Built-in templates

| Id | Name | What it holds |
| --- | --- | --- |
| `song-starter` | Song starter | Drums, bass, keys and two audio tracks at 120 BPM |
| `recording-session` | Recording session | Four audio tracks, the metronome on and a one-bar count-in |
| `band` | Band | Drum Machine through Drum Bus, Bass Guitar, Electric Guitar through Amp, Piano, Organ and a vocal track through Voice Strip, with sends to a Room group, at 110 BPM |
| `electronic` | Electronic | Drum Machine through Drum Bus, 808 Bass, Synth Pluck through Tempo Delay, a Pulse pad, Lead and Riser, sends to a Reverb group and a Limiter on Main, at 126 BPM |
| `ambient` | Ambient | Glass, Air, a felt Piano, Chimes, Weather and Drone, with sends to a Shimmer group, at 72 BPM |
| `lo-fi` | Lo-fi | Drum Machine through Drum Bus, Upright Bass, Keys through Tape, Kalimba and a nylon Guitar, sends to a Room group and Vinyl on Main, at 80 BPM |
| `orchestra` | Orchestra sketch | Strings, a solo cello (Bow), Pizzicato, Flute, a clarinet (Woodwinds), horns (Brass), a harp (Guitar) and Timpani, all with sends to a Hall group, at 96 BPM |
| `demo` | Demo song | A finished sixteen-bar tune on the Lo-fi sounds: an intro, a groove and an outro with MIDI clips on every track, the chords on the chord lane, the key set to C major and a marker for each part, at 80 BPM |

They are the files in [`templates/`](../templates), built into the app. Each is a project document
([project-format.md](project-format.md)) with one extra key, `"template": {"name", "description"}`.

The demo song is there to press play on and then take apart: every part is ordinary MIDI clips, so the notes,
sounds and mix can all be changed, and File > New from Template always starts from the original. A template can hold
clips, markers, chords and a key like any project; `demo` is the one built-in template that does.

### Sounds in a built-in template

A built-in template names a bundled sound by where it sits in the bundled modules folder, not by a full path,
because that folder is somewhere else on every computer:

```json
{"id": "t4", "name": "Piano", "kind": "midi", "clock": "A", "instrument": "synth",
 "slots": [{"slot": 0, "kind": "faust", "path": "instruments/piano.dsp"}]}
```

The app puts the folder in front when it starts. The same goes for a group's `slots` under `mixer.groups`.
Where a sound sits is set under `mixer`, as in any project: `"parameters": {"<slot>:<parameter id>": value}`
on the track or group, and only for what differs from how the sound starts. If the sound is not there (a build
without the bundled modules), the slot is left out and the template still opens; a MIDI track that also says
`"instrument": "synth"` then plays the basic synth. A template of your own needs none of this: it is saved
with full paths like any project.

`tests/contract/templates.test.mjs` opens every file in `templates/` and checks that each sound loads, that
each parameter it sets exists, is in range and lands, and that groups and sends are as written. A new file
there is picked up by the build and by that test.

## Your own templates

Your templates are ordinary project folders in `~/.signalbox/templates/`, one `Name.signalbox` folder each,
audio included. Anything that opens as a project works there, so you can copy a project folder in by hand. A
template of yours with the same id as a built-in one stands in for it. A template's id is its folder name
without `.signalbox`; names are limited to letters, digits, spaces, `-` and `_` (anything else becomes `_`).

## API

| Method | What it does |
| --- | --- |
| `project.templates` | Lists templates: `id`, `name`, `description`, `builtin` |
| `project.new` with `{"template": "<id>"}` | Starts a new project from a template |
| `project.saveTemplate` `{name, replace}` | Saves the open project as a template. Local connections only |

```sh
signalbox project templates
signalbox project new --template song-starter
signalbox project save-template "Band rehearsal"
```

`project.saveTemplate` refuses a name that is taken unless `replace` is true.

## What kind of thing a template is

A template is content: a project document, with no code. It is not a track kind, and a track with a chain
preloaded is a rack preset ([RACKS.md](RACKS.md)), not a template.
