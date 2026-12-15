# Extending Signalbox: which kind of thing to build

Read this before you add anything to Signalbox, whether you are a person, a coding agent working on
Signalbox itself, or an agent building for someone who uses it. Every idea fits one of the kinds below.
Pick the kind first, then read that kind's page. Building the wrong kind is the most common mistake, and
Signalbox refuses the commonest form of it (see [What Signalbox checks](#what-signalbox-checks)).

## The short version

Ask these in order and stop at the first yes.

| # | Question | Kind | Where it shows up |
| --- | --- | --- | --- |
| 1 | Does it **make sound from notes**? (a synth, a sampler, a drum machine, an organ) | **Instrument** | The instrument slot of any track that holds MIDI |
| 2 | Does it **change audio** passing through? (tape, reverb, distortion, a filter, a vocoder) | **Audio effect** | The insert slots of any track or group |
| 3 | Does it **change notes** on their way to an instrument? (an arpeggiator, a chord maker, a humanizer) | **MIDI effect** | The MIDI-effect chain of any track that holds MIDI |
| 4 | Is it **ready-made content** for something that exists? (a kit, a rack, a sample pack, a preset) | **Content** | The Library |
| 5 | Does it **send timed values to a device or program** outside Signalbox? (DMX lights, OSC, serial, a robot) | **Output driver** | An output port signal tracks route to |
| 6 | Is it a **ready-made signal track** for one device a driver handles? (an RGB light, a moving head) | **Signal track type** | + > Signal track |
| 7 | Does it **write or change the project** from outside: generate notes, import a file, automate faders, follow the transport, bridge to another program? | **Program** | Settings > Extensions |
| 8 | Is it **something to look at or click** next to the mixer and editors? | **View** | The side rails, the bottom dock, a floating panel |
| 9 | Does it only change **colours, fonts and sizes**, or **where panels sit**? | **Theme** or **layout** | Theme menu, View > Layouts |
| 10 | Is it done once and never again? (set up this project, fix these clips) | **Script** | Nowhere: it runs and is gone |
| 11 | Is it a **new sort of thing to record, hold on a timeline and edit**, which no track can hold today? | **Track kind** | + (Add track) |
| 12 | Does it need new real-time code in the engine, a new editor, or a new API method? | **Core change** | A pull request to Signalbox |

Track kind is near the bottom on purpose. Almost nothing is a track kind.

**The test for a track kind:** take the sound or the device away. Is what is left different from an audio
track, a MIDI track, a signal track and a trigger track, in what it holds or how it is edited? If what is
left is an ordinary track, the thing you took away is the extension, and it is an instrument, an effect or
a MIDI effect.

## The kinds

### Things that run in real time, inside the engine

These are **plugins**. Signalbox's own plugins are **modules**: one Faust (`.dsp`) or WebAssembly (`.wasm`)
file each, sandboxed, loaded on the audio thread. A module has parameters, and Signalbox draws them as knobs
on the device card, automates them, MIDI-learns them and saves them, with no extra work. Third-party AU, VST3
and CLAP plugins fill the same three roles, and people find them all in one list: the Library and the slot
menus show every instrument or effect together, with its maker and format, and Settings > Plugins manages
them (Signalbox's own under its Signalbox tab, not under Settings > Extensions).

The word to use: an instrument or an effect is a **plugin**, whatever its format. An **extension** changes
how Signalbox or its tracks work (a program, a track kind, a driver, a view, a theme). A track kind holds
notes, audio or signals and says how they are edited; it never owns a sound. A new MIDI track starts with
the default instrument, which is a plugin like any other and can be swapped for one.

| Kind | Is | Put it in | Loads with | Read |
| --- | --- | --- | --- | --- |
| Instrument | Notes in, audio out | `~/.signalbox/modules/instruments/`, or an extension's `"modules"` | `slots.set` slot 0 | [faust-modules.md](faust-modules.md), [WASM.md](WASM.md), [guides/faust-instrument.md](guides/faust-instrument.md) |
| Audio effect | Audio in, audio out | `~/.signalbox/modules/effects/`, or an extension's `"modules"` | `slots.set` slot 1 and up; group slots | the same |
| MIDI effect | Notes in, notes out | `~/.signalbox/modules/midi-effects/` (WebAssembly with `"midiEffect": true`), or an extension's `"modules"` | `midifx.add` | [MIDI-EFFECTS.md](MIDI-EFFECTS.md) |

Rules:

- A module works on **any** track that can take it. Never tie a sound to a track.
- Anything that must answer a note or a sample **in time** is a module. A program outside the engine (an
  extension's `main.js`) hears about things tens of milliseconds late and must never sit in the path of live
  notes or audio.
- Modules that ship with Signalbox itself go in [modules/](../modules/) and get a test in
  `tests/module_tests.cpp`.

### Content: files for things that already exist

No code. Each is a file or folder the matching part of Signalbox reads.

| Content | Where | Read |
| --- | --- | --- |
| Drum kit for the Drum Machine | `~/.signalbox/drum-kits/` (JSON, or a folder of samples) | [DRUMS.md](DRUMS.md) |
| Rack preset (devices side by side or split by key, with macros) | `racks/` (bundled), `~/.signalbox/racks/` (your own) | [RACKS.md](RACKS.md) |
| Samples | Any folder added to the sample library | [SAMPLES.md](SAMPLES.md) |
| Plugin presets | Saved from the plugin's slot | [PLUGINS.md](PLUGINS.md) |
| Presets for an instrument or effect module | `NAME.presets.json` beside the module, or saved from its slot into `~/.signalbox/presets/` | [PRESETS.md](PRESETS.md) |

If the idea is "the same instrument with different sounds", it is content.

### Things that run beside the engine, over the API

These are **extensions**: a folder with `signalbox-extension.json`, usually a Node program, sometimes only
files. They call the same public API as everything else, with the permissions the manifest asks for.
[EXTENSIONS.md](EXTENSIONS.md) has the rules; [extensions/](../extensions/README.md) has examples of each.

| Kind | Is | How | Example |
| --- | --- | --- | --- |
| Program | Code that edits the project, follows the clocks or bridges to something else, and is never in the live audio or note path | `"entry": "main.js"` | Euclidean rhythm, MIDI files, Fader swell, HTTP bridge |
| Output driver | A program that registers an **output port** and sends each frame to a device at its timestamp | `ports.register`, the `ports.frame` event | DMX lights, OSC out ([SIGNALS.md](SIGNALS.md)) |
| Signal track type | A preset of the signal kind for one device: its lanes, addresses and port | `signals.registerType`, from the driver | DMX's "RGB light" |
| View | A web page shown inside the window | `"panel"` and `"views"` | Step sequencer, Tap tempo |
| Pack | Modules, themes or layouts shipped together, with no program | `"modules"`, `"themes"`, `"layouts"` | MIDI effects pack |

One extension may do several of these (the DMX extension is a driver, two track types and a view). It may
not hide a module's job inside a program.

### Looks

| Kind | Is | Where | Read |
| --- | --- | --- | --- |
| Theme | Colours, fonts and sizes as JSON tokens | `~/.signalbox/themes/` or an extension's `"themes"` | [THEMES.md](THEMES.md) |
| Layout | Which views sit in which region | `~/.signalbox/layouts/` or an extension's `"layouts"` | [LAYOUTS.md](LAYOUTS.md) |

### Scripts

A one-off job needs nothing installed: a Node script with the SDK
([guides/first-script.md](guides/first-script.md)), the `signalbox` command
([guides/command-line.md](guides/command-line.md)), or an agent calling the MCP tools
([guides/use-with-ai-agents.md](guides/use-with-ai-agents.md)). "Give me a track with a compressor and a
reverb on it" is a script: `tracks.add`, then `slots.set` twice.

### Track kinds

A track kind is a package (`signalbox-kind.json`) that says what a sort of track **holds** and how it is
**edited**. The bundled ones are the whole list of what exists today:

| Kind | Holds | Edited as |
| --- | --- | --- |
| `audio` | Audio clips | Waveforms |
| `midi` | MIDI clips | A piano roll |
| `trigger` | MIDI clips | One named lane per trigger, no keys |
| `signal` | Lanes of curves and cues, sent to an output port | Signal lanes |

Write a new kind only when what it holds or how it is edited is not in that table: a motor axis with
position and speed lanes ([examples/kinds/motor-axis](../examples/kinds/motor-axis/)), a fixture type with no
driver program behind it, clips opened by an editor of your own. [TRACK-KINDS.md](TRACK-KINDS.md) has the
format.

A kind may start its tracks with something loaded (the trigger kind starts with the Drum Machine). That is a
convenience. The instrument is still an instrument that loads anywhere, and starting slots never make a kind.

### Core changes

Some things no extension can add, because they are parts of the core that every kind and module shares: a
clip player (how audio clips are read: `stretch`, `varispeed`), an editor or lane style, the transport, the
mixer, an API method. Those are C++ changes to this repository with tests, an entry in
`api/signalbox.openrpc.json`, and docs. If you are an outside agent and the idea needs one, say so to the
person you work for and stop; do not work around it with a kind or a program.

## Worked examples

| I want to add... | It is | Because |
| --- | --- | --- |
| Tape saturation, wow and flutter | Audio effect | It changes audio passing through. It should work on a vocal, a drum group and a synth alike. |
| A tape deck whose pitch drops as it slows | Nothing new: any track's clip player set to `varispeed`, on its own clock | The player is a core part and a setting of every track (`tracks.update` with `player`). |
| A drum machine | Instrument | It makes sound from notes. Its pads and step view are the instrument's own window. |
| A 909-style kit | Content (a drum kit) | Same instrument, different sounds. |
| A piano roll that shows drum names in place of keys | Already there: the `trigger` kind. Had it not been, a core change (an editor) plus a kind | It is a way to edit, with no sound of its own. |
| An arpeggiator, a strummer, a scale lock | MIDI effect | Notes in, notes out, in time with live playing. |
| A Euclidean rhythm generator that writes a clip | Program | It edits the project once. Nothing runs while the music plays. |
| A step sequencer grid | View (plus a program if it needs one) | It is another way to look at and edit a clip. |
| A chord-to-strum tool that rewrites a clip on request | Program | It edits clips. If it must work on live playing, it is a MIDI effect. |
| Support for DMX, a laser, a motor controller | Output driver | It sends timed values to a device. |
| "RGB par can", "moving head" for that driver | Signal track type | A preset of signal lanes for one device. |
| A robot arm axis usable with any driver | Track kind | New content (its own lanes), no driver tied to it. |
| A sidechain compressor | Audio effect | Changes audio. If the engine cannot route the key signal yet, that part is a core change. |
| A looper, a granular clip player, reverse playback | Core change | New ways to read or record clips belong to the core. |
| A vocal chain: EQ, compressor, reverb | Content (a rack preset) | Existing devices, arranged. |
| A "Vocal track" with that chain already on it | Script, or a rack preset dropped on an audio track | It is an audio track. Starting setups do not make a kind. |
| A dark purple look | Theme | Tokens only. |
| A layout that feels like another DAW | Layout | Where views sit. |
| Controlling Signalbox from a phone, a pedal, a console | Program (a bridge) or a view | It calls the API from outside. |
| Tempo that drifts over time | Program | It moves a clock through the API. |

## Two mistakes we made, so you do not repeat them

**Tape as a track type.** An agent asked for "tape" built a kind: an audio track with a saturation insert
already loaded, a strip with Drive, Wow and Tone, and its own colour. It appeared in Add Track beside Audio
and MIDI. Nothing about the track was new. Take the insert away and an audio track is left, so the insert
was the whole extension. Tape is now [modules/effects/tape.dsp](../modules/effects/tape.dsp), an audio
effect for any track, and the pitch-follows-speed part is the `varispeed` clip player every track has.

**The drum machine as its own track and tab.** An agent asked for a drum machine built a kind with a drum
synth in its instrument slot, then gave it a dock view of its own. Take the synth away and a MIDI track is
left. The drum machine is now an instrument that loads on any track that holds MIDI, and its pads and steps
open as the instrument's window. The part that really was a new way to edit, one named lane per drum,
became the `trigger` kind, which works with any instrument.

Both went wrong the same way: the kind format lets a track start with things loaded, and that made "a track
that sounds like X" look like a kind.

## What Signalbox checks

- **A track kind must be new in what it holds or how it is edited.** A kind package, or a call to
  `kinds.register`, that holds what a bundled kind holds and opens the same editor is refused (error 1004
  from the API; listed under `errors` by `kinds.reload`). The message names the bundled kind it duplicates
  and says where each part belongs: slot 0 is an instrument, insert slots are audio effects, and so on. A
  different colour, lane style, strip, clip player or starting slots do not count as new. Signal kinds count
  as new when they bring lanes of their own. A package with a bundled kind's own id still replaces that kind.
- **Tracks made from a refused kind still open.** A project keeps everything a track holds, so the track
  loads as before and shows as what it holds.
- **Extensions get only the permissions they ask for**, and a program cannot load native code into the
  engine. See [EXTENSIONS.md](EXTENSIONS.md).

Not checked by Signalbox, so check it yourself: a program doing a module's job (notes or audio in real
time), and a view doing a theme's or a layout's job.

## Before you build: a checklist for agents

1. Say in one sentence what the person will hear, see or control. Find its row in
   [The short version](#the-short-version).
2. If you landed on track kind, apply the test: remove the sound or device and compare what is left with the
   four bundled kinds. If it matches one, go back to rows 1 to 3.
3. Check that it does not exist: `library.list` shows everything installed, `midifx.catalog` the MIDI
   effects, and [feature docs](.) the core.
4. Read the page for the kind and copy the nearest example.
5. Tell the person which kind you chose and why, in one line, before writing code.
6. Test it the way the examples do (`node --test` for extensions, `tests/module_tests.cpp` for bundled
   modules), then install it and confirm it appears where the table says it should.
