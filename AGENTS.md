# Working on Signalbox

Signalbox is a desktop app for doing things in time: audio, MIDI, lights, machines. A small C++ engine
(`engine/`, `server/`, `app/`) is surrounded by things that plug in through a public API (`api/`, `sdk/`,
`mcp/`, `cli/`, `extensions/`, `modules/`, `kinds/`). This file is for coding agents working in this
repository. `CLAUDE.md` points here.

## Before adding any feature: pick the kind of thing it is

Read [docs/EXTENDING.md](docs/EXTENDING.md) first. It has the full decision table and worked examples. The
short form, in the order to ask:

| If it... | It is | It goes in |
| --- | --- | --- |
| makes sound from notes (synth, sampler, drum machine) | an **instrument** | `modules/instruments/` (Faust or WebAssembly), or engine code registered as a slot loader for built-ins |
| changes audio passing through (tape, reverb, fuzz) | an **audio effect** | `modules/effects/` |
| changes notes before the instrument (arpeggiator, chord) | a **MIDI effect** | `modules/midi-effects/`, or a built-in MIDI effect in the engine |
| is content for something that exists (kit, rack, samples) | **content** | the matching folder; no code |
| sends timed values to a device | an **output driver** extension | `extensions/<name>/` using `ports.register` |
| edits the project, follows clocks or bridges to another program | a **program** extension | `extensions/<name>/` |
| is something to look at or click | a **view**: an extension panel, or an app view registered with the regions system | `extensions/<name>/panel/`, `app/Source/` |
| changes colours or where panels sit | a **theme** or **layout** | `themes/`, `layouts/` |
| is a new sort of content to hold on a timeline, or a new way to edit it | a **track kind** | `kinds/<name>/signalbox-kind.json` |
| needs new real-time code, an editor, or an API method | a **core change** | `engine/`, `server/`, `app/`, `api/` |

Hard rules:

- **A sound is never a track kind, a tab or a dock view of its own.** Instruments and effects load into
  slots on any track; an instrument's custom interface is the instrument's window, opened from its device
  card. We got this wrong twice (Tape as a track type, the Drum Machine as its own track and dock view); both
  are written up in docs/EXTENDING.md.
- **A track kind must be new in what it holds or how it is edited.** `TrackKinds::misfit` refuses anything
  else, and the bundled kinds (`audio`, `midi`, `trigger`, `signal`) are the list to compare against. Do not
  weaken that check to get a feature in; if it blocks something you believe is a real kind, say so in the
  pull request.
- **Nothing in the live note or audio path runs outside the engine.** Extension programs are for editing and
  bridging, never for real-time note or audio processing.
- **A new kind of extension is a decision for Matthew**, and so is a new item in Add Track, a new top-level
  view or a new section of Settings. Propose it; do not add it on the way to something else.
- **State the kind in the pull request.** Start the description with one line: "Kind: audio effect" (or
  whichever), and why, when the change adds something users can load, install or open.

## Other standing rules

- **An instrument or effect is a plugin, whatever its format** (Matthew, 2026-12-14; replaces "plugins means
  third-party only"). "Plugins" means anything that makes or changes sound in a slot: Signalbox's own (the
  built-in Synth, Drum Machine and Click, and the bundled Faust and WebAssembly modules) and third-party AU,
  VST3 and CLAP alike. They are listed together in the Library and the slot menus, with the maker and format
  beside each, and managed in Settings > Plugins (Signalbox's own under its Signalbox tab). "Extensions"
  means the things that change how Signalbox and its tracks work: programs, track kinds, signal track types,
  output drivers, views, themes and layouts, managed in Settings > Extensions. A track kind never owns a
  sound: a new MIDI track gets the session's default instrument (`Session::defaultInstrument`).
- No permanently visible instruction text in the app. Use tooltips and short empty states.
- Channel volume on a mixer strip is a fader beside the meter plus a dB number field that reads it out and
  can be dragged or typed (Matthew, 2026-12-14; replaces the number-only rule of PR 68). Pan is a centred
  horizontal slider.
- The API schema `api/signalbox.openrpc.json` is the source of truth. After changing it run
  `npm run generate`; CI fails on stale generated files (`npm run check`). Never hand-edit generated files
  (`sdk/src/generated.ts`, `docs/api/*`, `docs/cli/reference.md`, `mcp/src/tools.generated.js`,
  `cli/src/*.generated.js`, `tests/contract/contract.generated.test.mjs`).
- Every feature gets tests and a page or section in `docs/`, written for people and for agents.

## Building and testing

See [docs/BUILDING.md](docs/BUILDING.md). For engine and API work without the desktop app:

```sh
cmake -S . -B build -G Ninja -DSIGNALBOX_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
npm install && npm run check && npm run test:contract && npm run test:extensions && npm run test:mcp
```
