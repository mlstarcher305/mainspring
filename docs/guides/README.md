# Guides

Tutorials for people (and coding agents) building on Signalbox. Each one is
hands-on and ends with something running. For the complete list of methods
and events, see the [API reference](../api/reference.md).

Building something new? Start with [EXTENDING.md](../EXTENDING.md): it says which
kind of thing an idea is (an instrument, an effect, a MIDI effect, a program, a
view, a driver, a track kind) before you write any code.

| Guide | You will |
|---|---|
| [Make a simple song](make-a-song.md) | Drums, a synth part, a reverb and a WAV file, with only what ships in the app |
| [Sketch a song from a chord chart](sketch-a-song.md) | Chords, a part on every track, six sections, a break and an ending, by menu or by script |
| [Your first script](first-script.md) | Drive Signalbox from a Node script, or from any language that can open a WebSocket |
| [Build an extension](build-an-extension.md) | Write, install, configure and test an extension, step by step |
| [The signalbox command](command-line.md) | Drive Signalbox from a terminal or a shell script, with a section for agents |
| [Use Signalbox with AI agents](use-with-ai-agents.md) | Connect Claude Code, Claude Desktop or any MCP client, and have an agent build for you |
| [Control it from a phone or OSC app](phone-and-osc.md) | Pair a phone, send OSC from TouchOSC-style apps, build your own control page |
| [Connect hardware](connect-hardware.md) | Microcontrollers over HTTP or OSC, serial devices, MIDI controllers through a panel |
| [Play a Faust instrument](faust-instrument.md) | Write an instrument in Faust and load it into a track from code |

Where to look next:

- [EXTENDING.md](../EXTENDING.md): which kind of thing to build, with worked examples
- [EXTENSIONS.md](../EXTENSIONS.md): the full rules for extensions (manifest, permissions, lifecycle, panels)
- [extensions/](../../extensions/README.md): fourteen example extensions, each with a test
- [WASM.md](../WASM.md): instruments and effects in C, Rust or anything else that compiles to WebAssembly
- [API.md](../API.md): how the API is built and secured
