# Example extensions

Small, complete extensions to copy from. Each folder is a working extension:
a `signalbox-extension.json` manifest, a `main.js`, usually a separate module
with the logic (so it can be tested without Signalbox), and a `.test.mjs`
that installs it into a real `signalboxd` and checks what it did.

These are all extensions in the narrow sense: programs, views, drivers and
packs that work over the API. An instrument, an audio effect or a MIDI effect
is a module instead, and very little is a track kind.
[docs/EXTENDING.md](../docs/EXTENDING.md) says which kind an idea is; the Kind
column below uses its words.

Install one while Signalbox runs:

```
node tools/signalbox-ext.mjs install extensions/euclid
```

Most read an optional `config.json` beside the manifest. Signalbox restarts
an extension when files in its folder change, so editing `config.json` is
how you change its settings. Each `main.js` starts with a comment listing
its settings.

| Extension | Kind | What it shows | Permissions |
|---|---|---|---|
| [Step sequencer](step-sequencer/) | View + program | The reference extension: a process, a panel with a 16-step grid, a Faust drum kit, code shared by both | transport, clocks, tracks, clips, slots |
| [Tempo drift](tempo-drift/) | Program | A long-running process changing a clock over time, and putting it back when stopped | clocks |
| [Euclidean rhythm](euclid/) | Program (runs once) | A generator that writes notes once and exits (exit code 0 means finished) | tracks, clips |
| [Melody maker](melody-maker/) | Program (runs once) | Seeded randomness: the same seed always gives the same melody | tracks, clips |
| [MIDI effects pack](midi-effects-pack/) | Pack of MIDI effects | An extension with no program: it brings three WebAssembly MIDI effects (Transpose, Velocity, Note echo) for the MIDI-effect chain. The old arpeggiator extension is now the built-in Arpeggiator MIDI effect | none |
| [Polymeter starter](polymeter/) | Program (runs once) | Several clocks in different meters, one track on each | clocks, tracks, clips |
| [MIDI files](midi-import/) | Program (runs once) | Reading a file from disk and turning it into tracks, and writing the song's notes out as one; a dependency-free MIDI file reader and writer ([docs](../docs/MIDI-FILES.md)) | clocks, tracks, clips |
| [DAWproject import and export](dawproject/) | Program (runs once) | Reading and writing another program's project file: a zip reader and writer, a small XML reader, audio clips from files, and writing into its own folder without restarting for ever ([docs](../docs/DAWPROJECT.md)) | clocks, tracks, clips |
| [Song end](song-end/) | Program | Following `clocks.tick` and acting on the transport at a bar | transport, clocks |
| [Fader swell](fader-swell/) | Program (runs once) | Writing mixer automation (fades, swells, tremolo) | tracks, mixer |
| [Faust drone](faust-drone/) | Program that loads an instrument | Loading a Faust instrument from a `.dsp` file, with a fallback when the build has no Faust | tracks, clips, slots |
| [Tap tempo](tap-tempo/) | View | A panel-only extension: a phone-sized page that sets a clock's tempo | none (the panel has the opener's access) |
| [HTTP bridge](http-bridge/) | Program (bridge) | A bridge to other devices: plain HTTP for microcontrollers, scripts and home automation | transport, clocks, tracks |
| [Event logger](event-logger/) | Program | Listening to events without any permissions, and writing a file without restarting itself | none |
| [Project snapshots](snapshots/) | Program | Periodic work with `project.get`, keeping files outside the extension folder | project |
| [DMX lights](dmx/) | Output driver + signal track types + view | An output driver: a port, track types, frames sent at their timestamps over Art-Net or DMX USB Pro; a panel with a light preview (a mirror port) and curve editor | signals, tracks, clocks, transport |
| [OSC out](osc-out/) | Output driver + signal track types | A second output driver, for anything that speaks OSC (TouchDesigner, Max, Pure Data, QLab, robots on a microcontroller): curves as float messages, cues as messages, a dependency-free OSC encoder | signals, tracks |
| [Serial out](serial-out/) | Output driver + signal track types | A third output driver, for an Arduino or any USB serial device: curves and cues as lines of text, a device that can be unplugged and put back | signals, tracks |
| [Serial in](serial-in/) | Program (bridge) | Controls from a device: lines such as `knob 512` mapped in `config.json` to any API call, paced so a noisy sensor cannot flood the API; readings on the message bus for panels | transport, clocks, tracks, mixer, slots |
| [Library sync](library-sync/) | Program (bridge) | Keeping the sample library, with its tags and stars, in a storage bucket of your own and fetching samples on demand on another computer: `samples.addRemote`, the `samples.fetchRequested` event, `samples.arrived`; an S3 client with request signing and no dependencies ([docs](../docs/LIBRARY-SYNC.md)) | samples |
| [Setlist](setlist/) | View + program | Performance mode: preloading the next song, show-safe, and a panel that talks to its process over the message bus | project, transport, show |

## Running the tests

Build `signalboxd` (see [docs/BUILDING.md](../docs/BUILDING.md)), then:

```
npm run test:extensions
```

Each test copies its extension to a temporary folder, writes a `config.json`
if it needs one, starts a fresh `signalboxd`, installs the extension and
checks the project through the API. The helpers are in
[tests/harness/extension.mjs](../tests/harness/extension.mjs); use them for
your own extensions too.

## Two things that catch people out

- **Writing files into your own folder restarts you.** Signalbox reloads an
  extension when a file in its folder changes, except in `node_modules` and
  hidden files and folders. Write logs and data to a name starting with a
  dot (the event logger uses `.events.jsonl`) or outside the folder.
- **Clips don't loop yet.** To keep a pattern going, write it into a long
  clip (the step sequencer and Euclidean rhythm repeat their notes to fill
  one), or extend the clip as the playhead nears its end.
