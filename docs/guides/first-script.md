# Your first script

Signalbox listens for programs on `ws://127.0.0.1:7400/api`. A program on the
same computer needs no token. This guide drives it from Node.js, then shows
the same calls without the SDK so you can use any language.

You need Signalbox running (the app, or `build/tools/signalboxd` from a
build; see [BUILDING.md](../BUILDING.md)) and Node.js 22 or newer.

## 1. Connect and look around

Save as `hello.mjs` in the repository folder:

```js
import { connect } from './sdk/dist/index.js';

const ms = await connect({ client: 'hello' });
const hello = await ms.session.hello({});
console.log(`${hello.app} ${hello.appVersion}, API ${hello.apiVersion}, ${hello.sampleRate} Hz`);

const { clocks } = await ms.clocks.list();
for (const c of clocks) console.log(`clock ${c.id}: ${c.bpm} BPM in ${c.meter.numerator}/${c.meter.denominator}`);

const { tracks } = await ms.tracks.list();
for (const t of tracks) console.log(`track ${t.id} "${t.name}" (${t.kind}) on clock ${t.clock}`);
ms.close();
```

```
node hello.mjs
```

Outside the repository, `npm install` the SDK from the `sdk/` folder, or
import it by path as above. In an extension, Signalbox hands you its path
(see [Build an extension](build-an-extension.md)).

## 2. Make some sound

Add a MIDI track, give it a one-bar phrase and play it:

```js
import { connect } from './sdk/dist/index.js';

const ms = await connect({ client: 'first-notes' });
const { clocks } = await ms.clocks.list();
const track = await ms.tracks.add({ kind: 'midi', name: 'First notes', clock: clocks[0].id });

// Positions are in quarter notes on the track's clock. A new MIDI track
// already has the built-in synth in slot 0.
const notes = [60, 63, 67, 70].map((pitch, i) => ({ start: i, length: 0.9, pitch, velocity: 0.8 }));
await ms.clips.addMidi({ track: track.id, start: 0, length: 4, notes });

await ms.transport.play();
setTimeout(async () => {
  await ms.transport.stop();
  ms.close();
}, 4000);
```

## 3. Listen for events

`ms.on` subscribes for you. Clock positions arrive about 20 times a second
while the transport plays:

```js
ms.on('clocks.tick', ({ clocks }) => {
  console.log(clocks.map((c) => `${c.id} ${c.bar}.${c.beat}`).join('   '));
});
ms.on('transport.changed', (t) => console.log(t.playing ? 'playing' : 'stopped'));
```

`examples/api/follow-clocks.mjs` is a complete version.

## 4. Errors

A failed call throws a `SignalboxError` with a `code`. Codes from 1000 up are
Signalbox's own (1001 not found, 1004 invalid value, and so on; each method's
entry in the reference lists them). -32602 means the parameters did not match
the schema, and `err.data.path` says which one.

```js
try {
  await ms.clocks.setTempo({ clock: 'nope', bpm: 120 });
} catch (err) {
  console.log(err.code, err.message); // 1001 ...
}
```

## Without the SDK

Every call is a JSON-RPC 2.0 message over the WebSocket, so any language
works. In Python, with the `websockets` package:

```python
import asyncio, json, websockets

async def main():
    async with websockets.connect("ws://127.0.0.1:7400/api") as ws:
        await ws.send(json.dumps({"jsonrpc": "2.0", "id": 1, "method": "clocks.list", "params": {}}))
        print(json.loads(await ws.recv())["result"])
        await ws.send(json.dumps({"jsonrpc": "2.0", "id": 2, "method": "events.subscribe",
                                  "params": {"events": ["transport.changed"]}}))
        await ws.send(json.dumps({"jsonrpc": "2.0", "id": 3, "method": "transport.play", "params": {}}))
        for _ in range(4):
            print(json.loads(await ws.recv()))  # replies have an id; events have a method and no id

asyncio.run(main())
```

Replies carry the `id` you sent. Events arrive as notifications: a `method`
(the event name) and `params`, no `id`. The machine-readable schema is at
`http://127.0.0.1:7400/api/schema` if you want to generate a client.

## Next

- Keep it running inside Signalbox as an [extension](build-an-extension.md).
- Let an agent write the script for you: [Use Signalbox with AI agents](use-with-ai-agents.md).
