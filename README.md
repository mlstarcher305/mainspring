# Signalbox

Signalbox was called Mainspring until December 2026. Old `.mainspring` projects, `~/.mainspring` settings,
`mainspring-extension.json` manifests and `[mainspring:...]` Faust tags still open and work.

Signalbox is a free, open-core desktop app for making music and, more broadly, for sending and receiving
signals in time. It starts as a DAW (audio, MIDI, plugins), but its core is built from a few general
pieces: **clocks**, **signals**, **ports**, **tracks** and **transforms**. Music is the first thing built
on them; lights, video and machines are meant to follow as extensions.

A few ideas set it apart:

- **Every track can follow its own clock.** One track at 120 BPM in 4/4, the next at 90 BPM in 7/8, a third
  locked to the first at a 3:4 ratio. Plugins on each track are told their own track's tempo.
- **Extensions only through a public API.** The free core is a complete tool on its own; everything else
  plugs in through the same documented API that anyone can use. [docs/EXTENDING.md](docs/EXTENDING.md) says
  which kind of thing to build for an idea: an instrument, an effect, a program, a view, a driver or a track
  kind.
- **Documentation written for people and for coding agents**, so that someone can ask an agent such as
  Claude Code to build an extension from the docs alone.
- **Live-coded audio.** Audio modules can be edited and swapped in while the music keeps playing.

## Status

The opening spikes (M0 to M3), **M4 Recorder** and **M7 Arrange and edit** are built and their automated tests
pass. You can add your own audio and MIDI tracks, each on its own clock, record with input monitoring, edit
notes and clips with undo, change tempo and meter along each clock (ramps too), and have audio follow its
track's tempo. See the [spike report](docs/spike-report.md).

| Milestone | What it proves | State |
| --- | --- | --- |
| M0 Foundations | Builds, CI and an automated audio test harness | Done |
| M1 Two clocks | Tracks on different clocks stay exactly in time | Automated tests pass; one-hour soak on a Mac pending |
| M2 Plugins follow their track | Third-party plugins live on tracks with different tempos | Automated tests pass; listening test pending |
| M3 Hot-swapped module | Code edited during playback runs safely on the audio thread | Automated tests pass; listening test pending |
| M4 Recorder | Tracks, recording with latency compensation, arrange view, project files | Automated tests pass; recording test on a Mac pending |
| M7 Arrange and edit | Undo, piano roll, clip trim/split/loop/fades, tempo-following audio, tempo and meter changes | Automated tests pass; hands-on test on a Mac pending |

**To try it on a Mac**, follow [docs/RUNNING-ON-MAC.md](docs/RUNNING-ON-MAC.md). To build it yourself, see
[docs/BUILDING.md](docs/BUILDING.md).

## Repository layout

| Folder | What it holds |
| --- | --- |
| `engine/` | The real-time engine in plain C++20, with no UI or JUCE dependency |
| `faust/` | Runtime-compiled Faust modules (libfaust, interpreter backend) |
| `app/` | The desktop app (JUCE): audio devices, plugin hosting, the window |
| `testplugins/` | Small plugins used to test hosting: a tempo-synced delay and one that crashes on purpose |
| `examples/` | Faust files to live-code with |
| `tests/` | Automated tests, test scenes and reference renders |
| `tools/` | Command-line tools, starting with `signalbox-render` |
| `api/`, `server/`, `sdk/` | The public API: its schema, the server, and the TypeScript SDK generated from it |
| `cli/` | The `signalbox` command: every API method on the command line, JSON output for scripts and agents |
| `mcp/` | The MCP server that lets AI agents such as Claude Code drive Signalbox |
| `extensions/` | Example extensions, each with a test |
| `docs/` | Build and run instructions, formats, guides, the API reference, the spike report |

## Building on Signalbox

Start with the [guides](docs/guides/README.md): a first script, building an extension, the `signalbox`
command, connecting an AI agent over MCP, phones and OSC, hardware, and Faust instruments. Instruments and effects can also be
WebAssembly modules written in C or Rust ([docs/WASM.md](docs/WASM.md)). Audio, MIDI and signal tracks are
[track kind packages](docs/TRACK-KINDS.md), and you can write your own or replace them. The rules for extensions are in
[docs/EXTENSIONS.md](docs/EXTENSIONS.md) and the full API in [docs/api/reference.md](docs/api/reference.md).

## Building and testing

You need CMake 3.24 or newer, Ninja and a C++20 compiler (Xcode's command line tools on a Mac). The engine and
its tests alone build in about a minute:

```sh
cmake -S . -B build -G Ninja -DSIGNALBOX_BUILD_APP=OFF -DSIGNALBOX_WITH_FAUST=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

Leave out the two options to build the full app; see [docs/BUILDING.md](docs/BUILDING.md).

Render a scene to a WAV file and listen to it:

```sh
./build/tools/signalbox-render tests/scenes/two-clocks.json two-clocks.wav
```

## Licence

Signalbox is licensed under the GNU Affero General Public License v3.0 or later (see `LICENSE`). It uses
[JUCE](https://juce.com) under JUCE's AGPLv3 option. Extension SDKs and package formats will be published
under the MIT licence so extensions can use any licence their authors choose.
