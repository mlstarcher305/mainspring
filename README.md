# Mainspring

Mainspring is a free, open-core desktop app for making music and, more broadly, for sending and receiving
signals in time. It starts as a DAW (audio, MIDI, plugins), but its core is built from a few general
pieces: **clocks**, **signals**, **ports**, **tracks** and **transforms**. Music is the first thing built
on them; lights, video and machines are meant to follow as extensions.

A few ideas set it apart:

- **Every track can follow its own clock.** One track at 120 BPM in 4/4, the next at 90 BPM in 7/8, a third
  locked to the first at a 3:4 ratio. Plugins on each track are told their own track's tempo.
- **Extensions only through a public API.** The free core is a complete tool on its own; everything else
  plugs in through the same documented API that anyone can use.
- **Documentation written for people and for coding agents**, so that someone can ask an agent such as
  Claude Code to build an extension from the docs alone.
- **Live-coded audio.** Audio modules can be edited and swapped in while the music keeps playing.

## Status

Early spikes (milestones M0 to M3 of the plan). Nothing here is ready for real music yet.

| Milestone | What it proves | State |
| --- | --- | --- |
| M0 Foundations | Builds, CI and an automated audio test harness | In progress |
| M1 Two clocks | Tracks on different clocks stay exactly in time | In progress |
| M2 Plugins follow their track | Third-party plugins live on tracks with different tempos | Not started |
| M3 Hot-swapped module | Code edited during playback runs safely on the audio thread | Not started |

## Repository layout

| Folder | What it holds |
| --- | --- |
| `engine/` | The real-time engine in plain C++20, with no UI or JUCE dependency |
| `tests/` | Automated tests, test scenes and reference renders |
| `tools/` | Command-line tools, starting with `mainspring-render` |
| `docs/` | Build instructions, formats and milestone notes |

## Building and testing the engine

You need CMake 3.24 or newer, Ninja and a C++20 compiler (Xcode's command line tools on a Mac).

```sh
cmake -S . -B build -G Ninja -DMAINSPRING_BUILD_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

Render a scene to a WAV file and listen to it:

```sh
./build/tools/mainspring-render tests/scenes/two-clocks.json two-clocks.wav
```

## Licence

Mainspring is licensed under the GNU Affero General Public License v3.0 or later (see `LICENSE`). It uses
[JUCE](https://juce.com) under JUCE's AGPLv3 option. Extension SDKs and package formats will be published
under the MIT licence so extensions can use any licence their authors choose.
