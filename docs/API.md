# Building on the Signalbox API

Everything Signalbox does can be driven from outside the app: from a script, a web page, a phone, a hardware
controller, or an AI agent. This page gets you started. The full reference is generated from the schema:

- [docs/api/reference.md](api/reference.md) (Markdown, good for reading on GitHub or feeding to an agent)
- [docs/api/index.html](api/index.html), also served by a running Signalbox at `http://127.0.0.1:7400/docs/`
- [api/signalbox.openrpc.json](../api/signalbox.openrpc.json), the machine-readable schema (OpenRPC 1.3), also
  at `http://127.0.0.1:7400/api/schema`

## How it fits together

| Piece | Where | Licence |
|---|---|---|
| The schema, the single source of truth | `api/signalbox.openrpc.json` | MIT |
| The server inside the app and in `signalboxd` | `server/` (C++) | AGPL-3.0 |
| TypeScript SDK, typed methods generated from the schema | `sdk/` (`@signalbox/sdk`) | MIT |
| Reference docs, generated | `docs/api/` | MIT |
| Contract tests, generated: one per example, event, OSC route and invalid call | `tests/contract/` | MIT |
| Phone remote page (the M5 demo) | `web/remote/` | MIT |
| Control surface page (mix, cues, loopers; see [SURFACE.md](SURFACE.md)) | `web/remote/surface/` | MIT |
| The `signalbox` command, commands generated from the schema | `cli/` (`@signalbox/cli`) | MIT |
| MCP server for AI agents, tools generated from the schema | `mcp/` (`@signalbox/mcp`) | MIT |

The server validates every request against the schema before any handler runs, and checks every result against
it too, so the docs cannot drift from what the server does. CI fails if anything generated was edited by hand.

## Talking to Signalbox

JSON-RPC 2.0 over a WebSocket at `ws://127.0.0.1:7400/api`:

```json
{"jsonrpc":"2.0","id":1,"method":"clocks.setTempo","params":{"clock":"a","bpm":140}}
```

With the SDK (`npm install` at the repo root, then import from `sdk/dist`):

```ts
import { connect } from '@signalbox/sdk';

const ms = await connect();                          // add { token } from another device
await ms.tracks.add({ kind: 'midi', name: 'Lead', clock: 'b' });
await ms.slots.set({ track: 't3', slot: 0, kind: 'builtin', name: 'synth' });
await ms.clips.addMidi({ track: 't3', start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 64 }] });
ms.on('clocks.tick', (t) => console.log(t.clocks));
await ms.transport.play();
```

Over OSC (UDP port 7401): `/signalbox/transport/play`, `/signalbox/clocks/setTempo "a" 140.0`. Each method's
OSC address and argument order is in the reference. Any other address can be learned by a control: see "OSC" under MIDI learn in [MIXING.md](MIXING.md).

A runnable example: `node examples/api/follow-clocks.mjs`. Step-by-step tutorials are in
[guides/](guides/README.md), and [guides/use-with-ai-agents.md](guides/use-with-ai-agents.md) connects
Claude Code or another MCP client.

## Security

- Signalbox listens only on 127.0.0.1 until you allow other devices.
- Programs on your computer need no token. Other devices need the pairing token, and so do web pages that
  Signalbox did not serve itself (so a random website open in your browser cannot drive Signalbox).
- Host names other than IP addresses, `localhost` and `*.local` are refused, which blocks DNS-rebinding attacks.
- File access (saving and opening projects, adding audio files, loading Faust from a path) is only allowed from
  your own computer, never from other devices.
- The token lives in `~/.signalbox/api-token` (readable only by you). Delete it to make a new one.

## Changing the API

1. Edit `api/signalbox.openrpc.json`. Every method needs a summary, described params, an `x-osc` entry (or
   `null`), and at least one example: the examples become the contract tests.
2. Run `npm run generate` (writes the SDK, the docs, the contract tests, the MCP tools and the CLI commands).
3. Add the handler in `server/src/SessionApi.cpp`. The server refuses to start if a method has no handler.
4. Build (`cmake --build build`) and run `npm run test:contract` and `ctest`.

## Running without the app

`signalboxd` is the engine and the API with no window and no audio device, for developing clients on any machine
and for CI:

```sh
cmake -S . -B build -G Ninja -DSIGNALBOX_BUILD_APP=OFF && cmake --build build --target signalboxd
./build/tools/signalboxd                 # opens examples/api-demo.json
./build/tools/signalboxd --allow-remote  # prints a link for your phone
```

It is silent: it runs the engine in real time against a null output, so clocks, events and the phone page all
behave as they do in the app.
