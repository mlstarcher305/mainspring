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

They are the files in [`templates/`](../templates), built into the app. Each is a project document
([project-format.md](project-format.md)) with one extra key, `"template": {"name", "description"}`.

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
