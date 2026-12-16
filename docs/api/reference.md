<!-- Generated from api/signalbox.openrpc.json by tools/apigen (gen-docs.mjs). Do not edit: change the schema and run npm run generate. -->

# Signalbox API 0.1.0

Control Signalbox from outside the app. Every call is JSON-RPC 2.0 over a WebSocket at ws://<host>:7400/api, and most calls can also be sent as OSC messages over UDP to port 7401. This file is the single source of truth: the server validates every request against it, and the TypeScript SDK, the reference docs and the contract tests are generated from it.

Machine-readable schema: [`signalbox.openrpc.json`](signalbox.openrpc.json) (OpenRPC 1.3). A running Signalbox also serves it at `/api/schema`.

## Clocks

A clock maps the engine's sample timeline onto musical time. Every track follows exactly one clock, and any number of clocks run at once, each with its own tempo and meter. A clock is either free (it owns its tempo) or linked to another clock at a tempo ratio, in which case it follows that clock's tempo changes exactly. Positions are measured in quarter notes ('quarters') from the clock's start, so a bar of 7/8 is 3.5 quarters long. Bars and beats are counted from 1.

## Tracks

A track has a kind (audio or midi), follows one clock, holds clips, and plays them through an instrument slot (slot 0) and a chain of insert slots (1 and up; 4 to start with, as many as you add). Everything a track's instruments and effects are told about time comes from its own clock. Tracks, clips and clocks are named by string ids that stay the same while the project is open and are saved with it.

## Clips and positions

Clip positions and lengths are in quarters on their track's clock, so a clip stays on its bar when that clock's tempo changes. Note positions are in quarters from the clip start. The transport's position is in seconds and samples on the shared timeline, which every clock maps onto musical time in its own way.

## Connecting and pairing

The server listens on the computer itself only (127.0.0.1) unless 'Allow other devices' is switched on. Programs on the same computer connect without a token. Other devices, and web pages served from anywhere other than Signalbox itself, must pass the pairing token as a query parameter: ws://<host>:7400/api?token=<token>. The app shows the token and a ready-made link for your phone. Over OSC, send /signalbox/pair with the token once from each device; the server then accepts OSC from that address until it restarts. File methods (project.save, project.open, clips.addAudio, and Faust from a path) only work for programs on the same computer, never from other devices.

## Events

Call events.subscribe with the names of the events you want. The server then sends JSON-RPC notifications (messages with a method and params but no id) whose method is the event name. clocks.tick arrives about 20 times a second while the transport plays, and once when it stops.

## OSC

A method's OSC address is /signalbox/ followed by its name with dots turned into slashes, for example /signalbox/clocks/setTempo. Arguments are the method's parameters in the order its 'OSC arguments' line lists them; ints and floats are interchangeable, and an OSC nil skips an optional parameter (so /signalbox/tracks/update "bells" nil nil 1 mutes a track without touching its gain or pan). Methods without parameters ignore a single argument of 0, so a button in a phone OSC app that sends 1 on press and 0 on release triggers once. OSC calls get no reply; use the WebSocket for results.

## Errors

Errors use JSON-RPC error objects. -32700 means the message was not JSON, -32600 that it was not a JSON-RPC request, -32601 an unknown method, -32602 parameters that do not match this schema (error.data.path names the offending parameter), and -32603 an internal error. Signalbox's own errors start at 1000 and are listed under each method.

## Extensions

An extension is a folder with a signalbox-extension.json manifest and a JavaScript entry file. Signalbox runs each extension in its own Node.js process, gives it a token that only allows the permissions its manifest asks for, restarts it if it crashes, and restarts it when its files change. An extension can also have a panel: a web page Signalbox serves at /extensions/<id>/ that uses the same API. See docs/EXTENSIONS.md.

## Methods

### session.hello

Identify the server and list what it can do. Call this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `client` | `string` | no | A short name for your program, shown in Signalbox's log. (up to 80 characters) |

Result: `Hello`

OSC: `/signalbox/session/hello`

Example, Say hello:

```ts
await ms.session.hello({ client: "my-script" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "session.hello",
  "params": {
    "client": "my-script"
  }
}
```

```json
{
  "app": "Signalbox",
  "appVersion": "0.1.0",
  "apiVersion": "0.1.0",
  "sampleRate": 48000,
  "capabilities": [],
  "local": true,
  "extension": null,
  "permissions": null
}
```

### transport.play

Start playback. Starts every clock from its current position. Calling it while already playing does nothing.

No parameters.

Result: `TransportState`

OSC: `/signalbox/transport/play`

Sends: `transport.changed`, `clocks.tick`

Example, Play:

```ts
await ms.transport.play();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.play",
  "params": {}
}
```

```json
{
  "playing": true,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  }
}
```

### transport.stop

Stop playback and return to the start. Stops the transport (and recording), silences held notes and moves every clock back to quarter 0.

No parameters.

Result: `TransportState`

OSC: `/signalbox/transport/stop`

Sends: `transport.changed`

Example, Stop (after transport.play):

```ts
await ms.transport.stop();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.stop",
  "params": {}
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  }
}
```

### transport.get

Read the transport state.

No parameters.

Result: `TransportState`

OSC: not available.

Example, Read the transport:

```ts
await ms.transport.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.get",
  "params": {}
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  }
}
```

### transport.record

Start or stop recording. Recording starts playback if it is stopped. Each armed track gets a new clip when recording stops; recording.finished reports it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `on` | `boolean` | yes | True to record into every armed track, false to stop recording and keep playing. |

Result: `TransportState`

OSC: `/signalbox/transport/record` with arguments `on`

Sends: `transport.changed`

Example, Record:

```ts
await ms.transport.record({ on: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.record",
  "params": {
    "on": true
  }
}
```

```json
{
  "playing": true,
  "recording": true,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  }
}
```

### transport.locate

Move the playhead. Every clock jumps to where it would be at that moment. Works while playing or stopped. While playing with launch quantize on, it waits for the next grid line (see transport.setQuantize).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `seconds` | `number` | yes | Where to go, in seconds from the start of the timeline. (≥ 0) |

Result: `TransportState`

OSC: `/signalbox/transport/locate` with arguments `seconds`

Sends: `transport.changed`

Example, Go to 2 seconds:

```ts
await ms.transport.locate({ seconds: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.locate",
  "params": {
    "seconds": 2
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 96000,
  "positionSeconds": 2,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  }
}
```

### transport.setLoop

Turn the loop on or off and set its range.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `enabled` | `boolean` | yes | True to loop. |
| `startSeconds` | `number` | no | Loop start in seconds. Defaults to the current loop start. (≥ 0) |
| `endSeconds` | `number` | no | Loop end in seconds; must be after the start. Defaults to the current loop end. (≥ 0) |

Result: `TransportState`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/transport/setLoop` with arguments `enabled`, `startSeconds`, `endSeconds`

Sends: `transport.changed`

Example, Loop the first 4 seconds:

```ts
await ms.transport.setLoop({ enabled: true, startSeconds: 0, endSeconds: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setLoop",
  "params": {
    "enabled": true,
    "startSeconds": 0,
    "endSeconds": 4
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": true,
    "startSeconds": 0,
    "endSeconds": 4
  }
}
```

### transport.setPunch

Turn punch in/out on or off and set its range. With punch on, transport.record only records between inSeconds and outSeconds. Pressed before the punch-in point, Record plays and drops into record there on the exact sample (TransportState.recordWaiting is true until then); at the punch-out point recording ends and playback carries on. Pressed past the punch-out point, Record records as if punch were off. Saved with the project. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `enabled` | `boolean` | yes | True to punch. |
| `inSeconds` | `number` | no | Where recording starts, in seconds. Defaults to the current punch-in point. (≥ 0) |
| `outSeconds` | `number` | no | Where recording ends, in seconds; must be after inSeconds. Defaults to the current punch-out point. (≥ 0) |

Result: `TransportState`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/transport/setPunch` with arguments `enabled`, `inSeconds`, `outSeconds`

Sends: `transport.changed`

Example, Record only bars 3 and 4 (at 120 BPM):

```ts
await ms.transport.setPunch({ enabled: true, inSeconds: 4, outSeconds: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setPunch",
  "params": {
    "enabled": true,
    "inSeconds": 4,
    "outSeconds": 8
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  },
  "punch": {
    "enabled": true,
    "inSeconds": 4,
    "outSeconds": 8
  }
}
```

Example, Punch out must come after punch in:

```ts
await ms.transport.setPunch({ enabled: true, inSeconds: 8, outSeconds: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setPunch",
  "params": {
    "enabled": true,
    "inSeconds": 8,
    "outSeconds": 4
  }
}
```

```json
// error 1004
```

### transport.setCountIn

Set how many bars are counted in before recording. When Record is pressed while stopped, the engine first clicks this many bars of the first clock, at the tempo and meter under the playhead, while the playhead stands still; recording then starts on the sample the last bar ends. TransportState.recordWaiting is true and countInLeftSeconds counts down meanwhile. Play, Stop or record off during the count cancels it. No count-in happens when Record is pressed while already playing. Saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bars` | `number` | yes | Bars to count, 0 to 8; 0 turns the count-in off. (≥ 0, ≤ 8) |

Result: `TransportState`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/transport/setCountIn` with arguments `bars`

Sends: `transport.changed`

Example, Count one bar in:

```ts
await ms.transport.setCountIn({ bars: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setCountIn",
  "params": {
    "bars": 1
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  },
  "countInBars": 1
}
```

### transport.setMetronome

Turn the metronome on or off, and say where it clicks. A click on every beat of a clock while playing, higher on the bar line. It is never part of an export, a bounce or a freeze. By default it goes to outputs 1-2 at full level and follows the first clock. `output` sends it (and the count-in) to another pair, such as 3 for outputs 3-4 feeding in-ears, so the audience does not hear it; a pair the audio device does not have stays silent. `levelDb` sets how loud, `clock` which clock it follows. What is left out stays as it was. Saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `on` | `boolean` | yes | True to click. |
| `output` | `number` | no | The left output of the pair to click on: 1, 3, 5 and so on. (≥ 1, ≤ 63) |
| `levelDb` | `number` | no | The click's level in dB, -60 to 12. 0 is the usual level. (≥ -60, ≤ 12) |
| `clock` | `ClockId` | no | The clock the metronome follows. (1 to 64 characters) |

Result: `TransportState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/transport/setMetronome` with arguments `on`

Sends: `transport.changed`

Example, Metronome on:

```ts
await ms.transport.setMetronome({ on: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setMetronome",
  "params": {
    "on": true
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  },
  "metronome": true
}
```

Example, Click in the in-ears on outputs 3-4, a little quieter, following clock b:

```ts
await ms.transport.setMetronome({ on: true, output: 3, levelDb: -6, clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setMetronome",
  "params": {
    "on": true,
    "output": 3,
    "levelDb": -6,
    "clock": "b"
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  },
  "metronome": true,
  "click": {
    "output": 3,
    "levelDb": -6,
    "clock": "b"
  }
}
```

Example, Outputs come in pairs:

```ts
await ms.transport.setMetronome({ on: true, output: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setMetronome",
  "params": {
    "on": true,
    "output": 2
  }
}
```

```json
// error 1004
```

### clocks.list

List every clock with its tempo, meter, link and position.

No parameters.

Result: `{ clocks: ClockState[]; }`

OSC: not available.

Example, List clocks:

```ts
await ms.clocks.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.list",
  "params": {}
}
```

```json
{
  "clocks": [
    {
      "id": "a",
      "bpm": 120,
      "meter": {
        "numerator": 4,
        "denominator": 4
      },
      "link": null,
      "quarter": 0,
      "bar": 1,
      "beat": 1
    },
    {
      "id": "b",
      "bpm": 90,
      "meter": {
        "numerator": 7,
        "denominator": 8
      },
      "link": null,
      "quarter": 0,
      "bar": 1,
      "beat": 1
    }
  ]
}
```

### clocks.get

Read one clock.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Read clock a:

```ts
await ms.clocks.get({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.get",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### clocks.add

Add a clock. The new clock starts at the current position of the timeline. Up to 64 clocks.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bpm` | `Bpm` | no | Starting tempo. Default 120. (≥ 1, ≤ 999) |
| `numerator` | `number` | no | Beats per bar. Default 4. (≥ 1, ≤ 64) |
| `denominator` | `1 \| 2 \| 4 \| 8 \| 16 \| 32` | no | Beat unit. Default 4. (one of 1, 2, 4, 8, 16, 32) |
| `id` | `ClockId` | no | The id you want. If it is taken or left out, Signalbox picks one. (1 to 64 characters) |

Result: `ClockState`

Errors: 1005 Limit reached (Too many clocks or tracks.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Add a 5/4 clock at 100 BPM:

```ts
await ms.clocks.add({ bpm: 100, numerator: 5, denominator: 4, id: "c" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.add",
  "params": {
    "bpm": 100,
    "numerator": 5,
    "denominator": 4,
    "id": "c"
  }
}
```

```json
{
  "id": "c",
  "bpm": 100,
  "meter": {
    "numerator": 5,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### clocks.setTempo

Change a clock's tempo. The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `bpm` | `Bpm` | yes | Quarter notes per minute. (≥ 1, ≤ 999) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/clocks/setTempo` with arguments `clock`, `bpm`

Sends: `clocks.changed`

Example, Set clock a to 132 BPM:

```ts
await ms.clocks.setTempo({ clock: "a", bpm: 132 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setTempo",
  "params": {
    "clock": "a",
    "bpm": 132
  }
}
```

```json
{
  "id": "a",
  "bpm": 132,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### clocks.setMeter

Change a clock's meter. Applies within one audio block. Metronome tracks on the clock follow the new meter.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `numerator` | `number` | yes | Beats per bar. (≥ 1, ≤ 64) |
| `denominator` | `1 \| 2 \| 4 \| 8 \| 16 \| 32` | yes | The note value of one beat: 4 for quarters, 8 for eighths. (one of 1, 2, 4, 8, 16, 32) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clocks/setMeter` with arguments `clock`, `numerator`, `denominator`

Sends: `clocks.changed`

Example, Put clock b in 5/8:

```ts
await ms.clocks.setMeter({ clock: "b", numerator: 5, denominator: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setMeter",
  "params": {
    "clock": "b",
    "numerator": 5,
    "denominator": 8
  }
}
```

```json
{
  "id": "b",
  "bpm": 90,
  "meter": {
    "numerator": 5,
    "denominator": 8
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### clocks.setKey

Set or clear the key of a clock. A clock's key is the root note and scale of everything that follows it. Scale MIDI effects whose Key is set to Clock move notes into it, and the piano roll shades the notes outside it. It changes no notes by itself, except in pattern clips written in steps of the key (`s1 s3 s5`), which are read again in the new key. Leave out scale to clear the key. It is one undo step and is saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `root` | `number` | no | The root note: 0 is C, 1 is C sharp, up to 11 for B. Ignored when the key is cleared. (≥ 0, ≤ 11) |
| `scale` | `ScaleId` | no | The scale. Without it the clock has no key. (one of "major", "minor", "dorian", "phrygian", "lydian", "mixolydian", "harmonicMinor", "majorPentatonic", "minorPentatonic", "blues", "wholeTone", "chromatic", "melodicMinor", "locrian") |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Put clock a in D minor:

```ts
await ms.clocks.setKey({ clock: "a", root: 2, scale: "minor" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setKey",
  "params": {
    "clock": "a",
    "root": 2,
    "scale": "minor"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "key": {
    "root": 2,
    "scale": "minor",
    "name": "D Minor"
  }
}
```

### clocks.keyChords

List the chords a clock's key offers: one on each step of its scale. The chords built in thirds on each step of the key in force on the clock (C major gives C, Dm, Em, F, G, Am, Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Use them to write a progression that fits: `clocks.setChords` or `clocks.writeChords` takes them from here. Only scales of seven notes have them; a step whose stack of thirds is no chord in the list is left out. Changes nothing. Refused when the clock has no key at that place.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `at` | `number` | no | The quarter of the clock whose key is meant, for a clock with key changes. Default 0. (≥ 0) |
| `sevenths` | `boolean` | no | Four-note chords in place of triads. Default false. |

Result: `{ clock: ClockId; key: { root: number; scale: string; }; chords: { /** The step of the scale the chord stands on, from 1. */ step: number; /** 0 is C. */ root: number; /** A chord type id, as in `clocks.setChords`. */ type: string; /** As written on a chart. */ name: string; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, The chords of D minor (after clocks.setKey):

```ts
await ms.clocks.keyChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyChords",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clock": "a",
  "key": {
    "root": 2,
    "scale": "minor"
  },
  "chords": [
    {
      "step": 1,
      "root": 2,
      "type": "min",
      "name": "Dm"
    },
    {
      "step": 2,
      "root": 4,
      "type": "dim",
      "name": "Edim"
    },
    {
      "step": 3,
      "root": 5,
      "type": "maj",
      "name": "F"
    },
    {
      "step": 4,
      "root": 7,
      "type": "min",
      "name": "Gm"
    },
    {
      "step": 5,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "step": 6,
      "root": 10,
      "type": "maj",
      "name": "A#"
    },
    {
      "step": 7,
      "root": 0,
      "type": "maj",
      "name": "C"
    }
  ]
}
```

Example, A clock with no key has none:

```ts
await ms.clocks.keyChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyChords",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.progressions

List stock chord progressions spelled in a clock's key. The progressions the chord menu's Write a progression from here offers, in the key of the clock: each as the steps of the scale its chords stand on and as chord text, a bar a chord, ready for `clocks.writeChords` (`C | G | Am | F`). Some have a name (Canon, Twelve-bar blues); the others are known by their chords. A scale without seven notes offers no chords and so no progressions. To make each chord last two bars or half a bar afterwards, use `clocks.paceChords`. Changes nothing.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `at` | `number` | no | The quarter of the clock whose key is meant, for a clock with key changes. Default 0. (≥ 0) |

Result: `{ clock: ClockId; key: { root: number; scale: string; }; progressions: { /** Its name, or empty for one known by its chords. */ name: string; /** The steps of the scale, one a bar. */ steps: number[]; /** The chords in this key, as `clocks.writeChords` reads them. */ text: string; bars: number; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, In A minor (after clocks.setKey):

```ts
await ms.clocks.progressions({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.progressions",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clock": "a",
  "key": {
    "root": 9,
    "scale": "minor"
  },
  "progressions": [
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        5,
        6,
        4
      ],
      "text": "Am | Em | F | Dm"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        6,
        4,
        5
      ],
      "text": "Am | F | Dm | Em"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        6,
        4,
        1,
        5
      ],
      "text": "F | Dm | Am | Em"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        4,
        5,
        4
      ],
      "text": "Am | Dm | Em | Dm"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        7,
        6,
        5
      ],
      "text": "Am | G | F | Em"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        2,
        5,
        1,
        6
      ],
      "text": "Bm7b5 | Em7 | Am7 | Fmaj7"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        6,
        2,
        5
      ],
      "text": "Am7 | Fmaj7 | Bm7b5 | Em7"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        1,
        4,
        6,
        5
      ],
      "text": "Am | Dm | F | Em"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        6,
        5,
        4,
        5
      ],
      "text": "F | Em | Dm | Em"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        4,
        1,
        5,
        6
      ],
      "text": "Dm | Am | Em | F"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        6,
        2,
        5,
        1
      ],
      "text": "Fmaj7 | Bm7b5 | Em7 | Am7"
    },
    {
      "bars": 4,
      "name": "",
      "steps": [
        4,
        5,
        3,
        6
      ],
      "text": "Dm7 | Em7 | Cmaj7 | Fmaj7"
    },
    {
      "bars": 8,
      "name": "Canon",
      "steps": [
        1,
        5,
        6,
        3,
        4,
        1,
        4,
        5
      ],
      "text": "Am | Em | F | C | Dm | Am | Dm | Em"
    },
    {
      "bars": 12,
      "name": "Twelve-bar blues",
      "steps": [
        1,
        1,
        1,
        1,
        4,
        4,
        1,
        1,
        5,
        4,
        1,
        5
      ],
      "text": "Am | Am | Am | Am | Dm | Dm | Am | Am | Em | Dm | Am | Em"
    }
  ]
}
```

Example, A clock with no key has none:

```ts
await ms.clocks.progressions({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.progressions",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.chordNumerals

Read a clock's chords as Roman numerals in its key. What each chord on the chord lane is in the key at its place: G7 in C major is `V7`, A minor `vi`, Bb `bVII`. Numerals say how a progression works whatever key it is in, which is what an agent needs to compare it with another, continue it or explain it. The numeral counts the steps of the key's own scale when it has seven notes (in A minor, C is `III`) and of the major scale otherwise; small letters mean a minor third; `°` is diminished and `ø` half diminished. `inKey` says whether every tone of the chord is a note of the scale. A chord where the clock has no key has `numeral`, `inKey` and `key` null. `text` is the numerals in order, one space apart. Read-only.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `{ clock: ClockId; chords: Array<{ /** The quarter of the clock the chord starts at. */ at: number; name: string; numeral: string | null; inKey: boolean | null; key: { root: number; scale: string; } | null; }>; text: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Four chords in C major (after clocks.setKey, clocks.writeChords):

```ts
await ms.clocks.chordNumerals({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordNumerals",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "chords": [
    {
      "at": 0,
      "inKey": true,
      "key": {
        "root": 0,
        "scale": "major"
      },
      "name": "C",
      "numeral": "I"
    },
    {
      "at": 4,
      "inKey": true,
      "key": {
        "root": 0,
        "scale": "major"
      },
      "name": "G7",
      "numeral": "V7"
    },
    {
      "at": 8,
      "inKey": true,
      "key": {
        "root": 0,
        "scale": "major"
      },
      "name": "Am",
      "numeral": "vi"
    },
    {
      "at": 12,
      "inKey": false,
      "key": {
        "root": 0,
        "scale": "major"
      },
      "name": "A#",
      "numeral": "bVII"
    }
  ],
  "clock": "a",
  "text": "I V7 vi bVII"
}
```

### clocks.chordChart

Read the song's chords as a chart: sections, bars and bar lines. The chord lane written out the way a player reads it. The first line has the key at the start, the tempo and the meter. Then comes each section of the song (the stretch from one marker to the next, as `markers.outline` finds them; what lies before the first marker is called Start) with its name and length, and its bars four to a line between bar lines: `| Dm9 | G13 | Cmaj9 | A7b13 |`. Chords that share a bar stand side by side, and a bar that repeats the single chord of the bar before is written `%`. With `numerals` the chords are written by their place in the key at each chord (`ii9`, `V13`), which reads the same in any key and goes back in through `clocks.writeChords`; a chord where the clock has no key keeps its name. A song without markers or clips is charted as one stretch to the end of its last chord's bar. Refused with 1004 when the clock has no chords. Read-only.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `numerals` | `boolean` | no | Write each chord by its place in the key instead of by name. Default false. |

Result: `{ clock: ClockId; /** The chart, a line of text per row. */ text: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Eight bars in C major (after clocks.setKey, clocks.writeChords):

```ts
await ms.clocks.chordChart({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordChart",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clock": "a",
  "text": "C Major, 120 BPM, 4/4\n\n| C | % | F G | G7 |\n| Am | % | F | G7 |\n"
}
```

Example, The same by place in the key (after clocks.setKey, clocks.writeChords):

```ts
await ms.clocks.chordChart({ clock: "a", numerals: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordChart",
  "params": {
    "clock": "a",
    "numerals": true
  }
}
```

```json
{
  "clock": "a",
  "text": "C Major, 120 BPM, 4/4\n\n| I | % | IV V | V7 |\n| vi | % | IV | V7 |\n"
}
```

Example, A clock without chords has no chart:

```ts
await ms.clocks.chordChart({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordChart",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.writeChart

Write a whole chord chart: rows of chords and the names of the sections. A song's harmony and form in one text, the way charts are passed around. Each line is a row of chords as `clocks.writeChords` reads them (`| C | % | F G | G7 |`, or without bar lines a bar for each chord; numerals and numbers where the clock has a key at `at`), or the name of the section that starts with the next row. A line is a name when it is not chords, and always when it ends in `:`, stands in `[brackets]` or carries a note in parentheses such as `(8 bars)`, which is how to name a section `A` or `B`. Blank lines are skipped, and so is a first line that tells the tempo, so what `clocks.chordChart` returns can be written back as it is. The chords are written from `at` on as by `clocks.writeChords`, and each named section gets a marker where its first row starts, the same name in the same colour; when the chart names any section, markers that were inside the stretch it covers are replaced. One undo step. Fails with 1004 and changes nothing when the chart has no chords or a word in a row of chords is not a chord.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `text` | `string` | yes | The chart, a row or a section name per line. (1 to 20000 characters) |
| `at` | `number` | no | The quarter of the clock where the first bar starts. Default 0. (≥ 0) |

Result: `{ clock: ClockState; /** The markers made for the named sections, in order. Empty when the chart names none. */ markers: Marker[]; /** The quarter of the clock where the chart ends. */ end: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`, `markers.changed`

Example, A verse and a chorus:

```ts
await ms.clocks.writeChart({ clock: "a", text: "Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.writeChart",
  "params": {
    "clock": "a",
    "text": "Verse\n| C | % | F G | G7 |\n\nChorus\n| Am | F | C | G |"
  }
}
```

```json
{
  "clock": {
    "bar": 1,
    "beat": 1,
    "bpm": 120,
    "chords": [
      {
        "at": 0,
        "name": "C",
        "root": 0,
        "type": "maj"
      },
      {
        "at": 8,
        "name": "F",
        "root": 5,
        "type": "maj"
      },
      {
        "at": 10,
        "name": "G",
        "root": 7,
        "type": "maj"
      },
      {
        "at": 12,
        "name": "G7",
        "root": 7,
        "type": "7"
      },
      {
        "at": 16,
        "name": "Am",
        "root": 9,
        "type": "min"
      },
      {
        "at": 20,
        "name": "F",
        "root": 5,
        "type": "maj"
      },
      {
        "at": 24,
        "name": "C",
        "root": 0,
        "type": "maj"
      },
      {
        "at": 28,
        "name": "G",
        "root": 7,
        "type": "maj"
      }
    ],
    "id": "a",
    "link": null,
    "meter": {
      "denominator": 4,
      "numerator": 4
    },
    "quarter": 0
  },
  "end": 32,
  "markers": [
    {
      "colour": 0,
      "end": null,
      "id": "m1",
      "name": "Verse",
      "seconds": 0
    },
    {
      "colour": 1,
      "end": null,
      "id": "m2",
      "name": "Chorus",
      "seconds": 8
    }
  ]
}
```

Example, A chart without chords is refused:

```ts
await ms.clocks.writeChart({ clock: "a", text: "Verse\nChorus" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.writeChart",
  "params": {
    "clock": "a",
    "text": "Verse\nChorus"
  }
}
```

```json
// error 1004
```

### clocks.setTuning

Set or clear the tuning of a clock. A clock's tuning says where each key sounds when it is not the usual twelve equal steps to the octave. Every note the clock's tracks play (from clips, from their MIDI effects and from a keyboard played live) then sounds at the nearest key to its tuned pitch, on a MIDI channel of its own with a pitch bend for the rest, the way notes with expression do (MPE): the built-in synth, MPE instruments and MPE hardware play it as written. Clips and MIDI effects keep working with the notes as written; the tuning is applied last, just before the instrument. Give one of `preset` (an id from clocks.tunings), `cents` (the steps of one period above the root, rising, the last one the period: 1200 for an octave) or `scala` (the text of a Scala .scl file). With none of them the clock goes back to twelve equal steps. `a4` is concert pitch, with or without one of those: what the A above middle C sounds at in Hz (432, say), which moves every key by the same amount; left out, it is 440. A tuning with N steps repeats every N keys, so with 19 equal steps an octave is 19 keys. `keys` is a keyboard map for when the keys should not simply take the notes one after another: one entry for each key of a round starting at the root, each the note of the scale that key plays (0 is the root's own) or -1 for a key that stays silent; a seven-note scale on the white keys is [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6]. It is one undo step and is saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `preset` | `string` | no | The id of a tuning from clocks.tunings, such as just, meantone, 19equal or bohlen-pierce. (up to 100 characters) |
| `cents` | `number[]` | no | The steps of one period above the root, in cents, rising; the last is the period. [100, 200, ... 1200] is twelve equal steps. (at least 1 item, each > 0, ≤ 12000) |
| `scala` | `string` | no | The text of a Scala scale file (.scl). (up to 65536 characters) |
| `root` | `number` | no | The key that keeps its usual pitch; the tuning is laid out from it in both directions. 60 is middle C, 69 is the A at 440 Hz. (≥ 0, ≤ 127) |
| `a4` | `number` | no | Concert pitch: what the A above middle C sounds at, in Hz. Every key moves with it. (≥ 380, ≤ 480) |
| `kbm` | `string` | no | The text of a Scala keyboard mapping (.kbm), to go with the scale: the key it starts on becomes `root`, its reference key and frequency set `a4`, its first and last key become `firstKey` and `lastKey`, and a map that skips or reorders keys becomes `keys` and `keysOctave`. (up to 65536 characters) |
| `keys` | `number[]` | no | A keyboard map: for each key of a round starting at `root`, the note of the scale it plays (0 is the root's own note), or -1 for a key that stays silent. After the last entry the map starts again `keysOctave` notes higher. Not together with `kbm`. (at least 1 item, each ≥ -1, ≤ 511) |
| `keysOctave` | `number` | no | How many notes of the scale higher each round of `keys` starts. Left out, one period of the scale (12 without a scale). (≥ 1, ≤ 512) |
| `firstKey` | `number` | no | The lowest key that plays; the keys below it stay silent. (≥ 0, ≤ 127) |
| `lastKey` | `number` | no | The highest key that plays; the keys above it stay silent. (≥ 0, ≤ 127) |
| `name` | `string` | no | A name to show for `cents`. A preset is shown by its own name and a Scala file by its description. (up to 100 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Put clock a in quarter tones around A 440:

```ts
await ms.clocks.setTuning({ clock: "a", preset: "24equal", root: 69 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setTuning",
  "params": {
    "clock": "a",
    "preset": "24equal",
    "root": 69
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "tuning": {
    "id": "24equal",
    "name": "24 equal steps (quarter tones)",
    "root": 69,
    "cents": [
      50,
      100,
      150,
      200,
      250,
      300,
      350,
      400,
      450,
      500,
      550,
      600,
      650,
      700,
      750,
      800,
      850,
      900,
      950,
      1000,
      1050,
      1100,
      1150,
      1200
    ],
    "a4": 440
  }
}
```

Example, Tune clock a to A = 432 Hz, still in twelve equal steps:

```ts
await ms.clocks.setTuning({ clock: "a", a4: 432 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setTuning",
  "params": {
    "clock": "a",
    "a4": 432
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "tuning": {
    "name": "Twelve equal steps",
    "root": 60,
    "cents": [],
    "a4": 432
  }
}
```

### clocks.tunings

List the tunings that come with Signalbox. The presets clocks.setTuning takes by id: just intonation, historical temperaments, equal divisions of the octave and Bohlen-Pierce. Each comes with its steps in cents, so a program can show or change them and send the result as `cents`.

No parameters.

Result: `{ tunings: { id: string; name: string; cents: number[]; }[]; }`

OSC: not available.

Example, Just intonation comes first:

```ts
await ms.clocks.tunings();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.tunings",
  "params": {}
}
```

```json
{
  "tunings": [
    {
      "id": "just",
      "name": "Just intonation",
      "cents": [
        111.731285,
        203.910002,
        315.641287,
        386.313714,
        498.044999,
        590.223716,
        701.955001,
        813.686286,
        884.358713,
        1017.596288,
        1088.268715,
        1200
      ]
    }
  ]
}
```

### clocks.setKeyChanges

Set the key changes along a clock. The key from `clocks.setKey` holds from the clock's start. Each change here takes over from its place on: Scale MIDI effects whose Key is set to Clock follow the key in force at each note. A change with no scale is a stretch with no key. The list replaces the one before and an empty list clears it; two changes at one place keep the later one, and a change that repeats the key before it is dropped. It is one undo step and is saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `changes` | `KeyChange[]` | yes | The key changes, in any order. |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Go up a tone at bar 9 of clock a:

```ts
await ms.clocks.setKeyChanges({ clock: "a", changes: [{at: 32, root: 2, scale: "major"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setKeyChanges",
  "params": {
    "clock": "a",
    "changes": [
      {
        "at": 32,
        "root": 2,
        "scale": "major"
      }
    ]
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "keyChanges": [
    {
      "at": 32,
      "root": 2,
      "scale": "major",
      "name": "D Major"
    }
  ]
}
```

### clocks.setChords

Set the chords along a clock. A clock can carry a chord progression: each chord holds from its quarter until the next one. Scale MIDI effects whose Key is set to Chord move notes onto the tones of the chord playing at that moment, the arrangement shows the chords above the ruler, and programs read them from `state.get` to write parts that fit. The list replaces the one before; an empty list clears it. A chord of type `none` marks a stretch with no chord. It is one undo step and is saved with the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `chords` | `ChordChange[]` | yes | Every chord along the clock. |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Four bars: C, A minor, F major seventh, G seventh:

```ts
await ms.clocks.setChords({ clock: "a", chords: [{at: 0, root: 0, type: "maj"}, {at: 4, root: 9, type: "min"}, {at: 8, root: 5, type: "maj7"}, {at: 12, root: 7, type: "7"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setChords",
  "params": {
    "clock": "a",
    "chords": [
      {
        "at": 0,
        "root": 0,
        "type": "maj"
      },
      {
        "at": 4,
        "root": 9,
        "type": "min"
      },
      {
        "at": 8,
        "root": 5,
        "type": "maj7"
      },
      {
        "at": 12,
        "root": 7,
        "type": "7"
      }
    ]
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 4,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "at": 8,
      "root": 5,
      "type": "maj7",
      "name": "Fmaj7"
    },
    {
      "at": 12,
      "root": 7,
      "type": "7",
      "name": "G7"
    }
  ]
}
```

### clocks.colourChords

Make a clock's chords plainer or richer: triads, sevenths or ninths. The chords that start from `from` up to `to` (all of them when both are left out) become their plain triads, or gain a seventh or a ninth. When the clock has a key at `from` the sevenths and ninths are the key's own: in C major C becomes Cmaj7, G becomes G7, and E minor stays a seventh when ninths are asked for, its ninth lying outside the key. Without a key a major chord gets a major seventh and a minor chord a minor seventh, and a chord that already has a seventh keeps its kind. Suspended and augmented chords and `none` are left alone; a bass note stays. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `colour` | `"triads" \| "sevenths" \| "ninths"` | no | `triads`, `sevenths` (the default) or `ninths`. (one of "triads", "sevenths", "ninths") |
| `from` | `number` | no | The quarter the change starts at. Default 0. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | The quarter it stops before. Default: the end. (≥ 0, ≤ 1000000) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, C G Am F with the sevenths of C major (after clocks.setKey, clocks.setChords):

```ts
await ms.clocks.colourChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.colourChords",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj7",
      "name": "Cmaj7"
    },
    {
      "at": 4,
      "root": 7,
      "type": "7",
      "name": "G7"
    },
    {
      "at": 8,
      "root": 9,
      "type": "m7",
      "name": "Am7"
    },
    {
      "at": 12,
      "root": 5,
      "type": "maj7",
      "name": "Fmaj7"
    }
  ],
  "key": {
    "root": 0,
    "scale": "major",
    "name": "C Major"
  }
}
```

### clocks.stepBass

Put thirds and fifths in the bass where that makes the bass line move by step. Among the chords that start in the stretch, one whose root leaps from the bass note before it gets its third or its fifth in the bass when that note lies a step (one or two semitones) from the bass note before and from the bass note after: C G Am becomes C G/B Am. Chords that already connect by step, chords that have a bass note of their own, and those no inversion helps are left alone, as are the first and last chord of the lane. With `roots` every bass note in the stretch is taken away instead, so the roots are back in the bass. The parts written from the chords (`clips.fromChords` with a bass part) and the Scale effect follow the bass notes. One undo step; nothing changes and no step is taken when no chord qualifies.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `roots` | `boolean` | no | True to take the bass notes away instead. Default false. |
| `from` | `number` | no | The quarter the change starts at. Default 0. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | The quarter it stops before. Default: the end. (≥ 0, ≤ 1000000) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, C G Am F with the bass walking down (after clocks.setChords):

```ts
await ms.clocks.stepBass({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.stepBass",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 4,
      "root": 7,
      "type": "maj",
      "bass": 11,
      "name": "G/B"
    },
    {
      "at": 8,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "at": 12,
      "root": 5,
      "type": "maj",
      "name": "F"
    }
  ]
}
```

### clocks.fitParts

Fit every part to the clock's chords, after the chords changed. Clips do not follow the chord lane by themselves: change a chord and the parts written earlier still play the old one. This moves the notes of every MIDI clip on the clock's tracks that play notes (drum tracks are left alone) onto the chords as they are now, the way `clips.fitToChords` does for one clip: each note goes to the nearest tone of the chord in force where it starts. With `from` and `to` only clips that overlap that stretch are done. Linked clips are done once. Notes that step between chord tones land on chord tones too, so a melody comes out plainer; a clip that loops is fitted to the chords under its first pass. One undo step, and none when every note already fits.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock whose chords and tracks are meant. (1 to 64 characters) |
| `from` | `number` | no | Only clips that overlap the stretch from here, in quarters of the clock. Default: every clip. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | The end of that stretch. (≥ 0, ≤ 1000000) |

Result: `{ clock: ClockId; /** How many clips had notes moved. */ clips: number; /** How many notes moved. */ notes: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The bells follow a new chord (after clips.addMidi, clocks.writeChords):

```ts
await ms.clocks.fitParts({ clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.fitParts",
  "params": {
    "clock": "b"
  }
}
```

```json
{
  "clock": "b",
  "clips": 1,
  "notes": 2
}
```

Example, A clock without chords:

```ts
await ms.clocks.fitParts({ clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.fitParts",
  "params": {
    "clock": "b"
  }
}
```

```json
// error 1004
```

### clocks.paceChords

Spread a clock's chords out or pull them together. Every chord after `from` moves so that it lies `factor` times as far from `from`: with 2 each chord lasts twice as long, with 0.5 half as long. Chords at or before `from` stay. Use it for a progression that should change every two bars, or twice a bar. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `from` | `number` | no | The quarter the chords are spread from. Default 0. (≥ 0, ≤ 1000000) |
| `factor` | `number` | yes | How many times as long each chord lasts. (≥ 0.0625, ≤ 16) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A chord every two bars (after clocks.setChords):

```ts
await ms.clocks.paceChords({ clock: "a", factor: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.paceChords",
  "params": {
    "clock": "a",
    "factor": 2
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 8,
      "root": 7,
      "type": "maj",
      "name": "G"
    },
    {
      "at": 16,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "at": 24,
      "root": 5,
      "type": "maj",
      "name": "F"
    }
  ]
}
```

### clocks.pushChords

Bring a clock's chord changes in an eighth early, or put them back on the beat. Pushed chords, the way a band anticipates a change: every chord that starts on a whole quarter after `from` and before `to` comes in an eighth early (`by: "sixteenth"` for a sixteenth). The chord at `from` itself stays, and so does a chord already off the beat, so calling it twice changes nothing more. Parts written from the chords afterwards (`clips.fromChords`, `clips.partsFromChords`) and the tools that follow the chords take the pushed places. `by: "none"` goes the other way: chords in the stretch that are off the beat move to the next whole quarter. One undo step; nothing changes and no step is taken when no chord moves.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `from` | `number` | no | Chords after this quarter move. Default: every chord but one at the very start. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | Chords before this quarter move. Default: to the end. (≥ 0, ≤ 1000000) |
| `by` | `"eighth" \| "sixteenth" \| "none"` | no | How early. Default `eighth`. (one of "eighth", "sixteenth", "none") |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Every change an eighth early (after clocks.setChords):

```ts
await ms.clocks.pushChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.pushChords",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 3.5,
      "root": 7,
      "type": "maj",
      "name": "G"
    },
    {
      "at": 7.5,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "at": 11.5,
      "root": 5,
      "type": "maj",
      "name": "F"
    }
  ]
}
```

### clocks.repeatChords

Write a stretch of a clock's chords again and again after it. The chords sounding from `from` up to `to` are written again from `to` on, pass after pass, until `until` (all in quarters), over what was there. The chord sounding at `from` opens each pass, and the chord that sounded at `until` is put back there. Use it to fill a song with a progression written once. Refused when no chord sounds in the stretch. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `from` | `number` | yes | Where the stretch to repeat starts, in quarters. (≥ 0, ≤ 1000000) |
| `to` | `number` | yes | Where it ends and the copies start. (≥ 0, ≤ 1000000) |
| `until` | `number` | yes | Where the copies stop. (≥ 0, ≤ 1000000) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Two bars of C and G fill eight (after clocks.setChords):

```ts
await ms.clocks.repeatChords({ clock: "a", from: 0, to: 8, until: 16 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.repeatChords",
  "params": {
    "clock": "a",
    "from": 0,
    "to": 8,
    "until": 16
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 4,
      "root": 7,
      "type": "maj",
      "name": "G"
    },
    {
      "at": 8,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 12,
      "root": 7,
      "type": "maj",
      "name": "G"
    }
  ]
}
```

### clocks.writeChords

Write chords along a clock by name. Chords as people write them: `C Am | Fmaj7 G7`. Bars are separated by `|` and the chords inside a bar share it evenly; without any `|` each chord gets a bar of its own. `%` holds the chord before it and `N.C.` is a stretch with no chord. A chord is a root (a letter, with `#` or `b`) and a type as in ChordType, with the usual other spellings understood (`min`, `-`, `M7`, `+`, `sus`). A slash chord names the note underneath after a `/` (`C/E`, `Dm7/G`). The text starts at `at` and its bars are as long as the clock's meter makes them there. Chords already inside the stretch the text covers are replaced and the rest stay; when chords follow further along, a chord the stretch cuts into picks up again where the text ends (typed past the last chord, the last typed chord holds). Where the clock has a key, a chord may also be written as its place in the key: Roman numerals (`I vi | IV V7`, small letters for minor, `bVII`, `vii°`, `iiø7`) or numbers (`1 6m | 4 5`), read in the key at `at` and stored as the chords they name, so the same line gives the progression in any key. Names and numerals mix freely; a numeral where there is no key fails with 1004. A word that is not a chord fails with 1004 and changes nothing. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `text` | `string` | yes | The chords, for example `Dm7 G7 | Cmaj7`, or in a key `ii7 V7 | Imaj7`. (1 to 4000 characters) |
| `at` | `number` | no | The quarter of the clock where the first bar starts. Default 0. (≥ 0) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Four bars typed from the start:

```ts
await ms.clocks.writeChords({ clock: "a", text: "C Am Fmaj7 G7" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.writeChords",
  "params": {
    "clock": "a",
    "text": "C Am Fmaj7 G7"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 4,
      "root": 9,
      "type": "min",
      "name": "Am"
    },
    {
      "at": 8,
      "root": 5,
      "type": "maj7",
      "name": "Fmaj7"
    },
    {
      "at": 12,
      "root": 7,
      "type": "7",
      "name": "G7"
    }
  ]
}
```

Example, The same progression by numerals, in G major (after clocks.setKey):

```ts
await ms.clocks.writeChords({ clock: "a", text: "I V | vi IV" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.writeChords",
  "params": {
    "clock": "a",
    "text": "I V | vi IV"
  }
}
```

```json
{
  "bar": 1,
  "beat": 1,
  "bpm": 120,
  "chords": [
    {
      "at": 0,
      "name": "G",
      "root": 7,
      "type": "maj"
    },
    {
      "at": 2,
      "name": "D",
      "root": 2,
      "type": "maj"
    },
    {
      "at": 4,
      "name": "Em",
      "root": 4,
      "type": "min"
    },
    {
      "at": 6,
      "name": "C",
      "root": 0,
      "type": "maj"
    }
  ],
  "id": "a",
  "key": {
    "name": "G Major",
    "root": 7,
    "scale": "major"
  },
  "link": null,
  "meter": {
    "denominator": 4,
    "numerator": 4
  },
  "quarter": 0
}
```

### clocks.chordsFromClip

Read the chords a MIDI clip plays and write them along its track's clock. The reverse of `clips.fromChords`: play or draw the chords, then have them named. A chord is read at each place in the clip where notes start and three or more notes of different names then sound together (starts within an eighth of a quarter count as one place, so a strummed chord is one chord). The lowest note is the root when a chord fits that way, and the bass of a slash chord when it does not; a chord may be played without its fifth, and notes that fit no known chord are passed over. The clip is read as it is heard, loops unrolled. The chords go on the clock the track follows, over the clip's stretch and in place of the chords that were there; chords before and after the clip stay, and a chord that held where the clip ends takes over again there. One undo step. Refused when the clip holds no chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, C then A minor, played as block chords (after clips.addMidi):

```ts
await ms.clocks.chordsFromClip({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordsFromClip",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "chords": [
    {
      "at": 0,
      "root": 0,
      "type": "maj",
      "name": "C"
    },
    {
      "at": 4,
      "root": 9,
      "type": "min",
      "name": "Am"
    }
  ]
}
```

Example, A clip with no chords in it is refused (after clips.addMidi):

```ts
await ms.clocks.chordsFromClip({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordsFromClip",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clocks.chordsFromParts

Write a clock's chords from what its parts play together. For a song whose parts were played or drawn before any chord was written. Reads the notes of every pitched part on the clock together (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled) and writes a chart by the bar: in each bar the chord that covers most of what sounds, so a bass line and a pad two tracks apart make their chord and passing notes or a walking bass do not write chords of their own. A bar gets two chords when its halves plainly differ, and a bar with fewer than three note names keeps the chord before it. The chart is as good as what is played: a voicing without its root is named from the notes that are there. The chords replace those over the bars the parts cover; chords before and after stay. One undo step. With the chords on the lane, every chord tool works on the song: `clips.fromChords`, `clocks.chordNumerals`, `clocks.fitParts`. For the chords of one clip exactly as played, use `clocks.chordsFromClip`.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A bass note and two notes above it make a chord (after tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.clocks.chordsFromParts({ clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordsFromParts",
  "params": {
    "clock": "b"
  }
}
```

```json
{
  "bar": 1,
  "beat": 1,
  "bpm": 90,
  "chords": [
    {
      "at": 0,
      "name": "C",
      "root": 0,
      "type": "maj"
    }
  ],
  "id": "b",
  "link": null,
  "meter": {
    "denominator": 8,
    "numerator": 7
  },
  "quarter": 0
}
```

Example, No parts, no chords:

```ts
await ms.clocks.chordsFromParts({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.chordsFromParts",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.keyFromParts

Guess a clock's key from what its parts play together and set it. The guess of `clocks.keyFromClip` made from every pitched part on the clock at once (MIDI clips that are not muted, on MIDI tracks without a drum rack, as they are heard with loops unrolled): how long each note name sounds across the parts is weighed against the usual weight of notes in every major and minor key, and the best fit becomes the clock's key, as `clocks.setKey` would set it. One part alone often says too little (a bass line on two notes, a riff on three); together the parts usually name the key. A relative major and minor share their notes, so check the guess by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the parts hold notes of fewer than three different names. A good first call on a song that came in as MIDI without a key, before `clocks.chordsFromParts` and `clocks.chordNumerals`.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A bass on E and A under a tune on the white keys reads as A minor (after tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.clocks.keyFromParts({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromParts",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "key": {
    "root": 9,
    "scale": "minor",
    "name": "A Minor"
  }
}
```

Example, No parts, no key:

```ts
await ms.clocks.keyFromParts({ clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromParts",
  "params": {
    "clock": "b"
  }
}
```

```json
// error 1004
```

### clocks.keyFromChords

Guess a clock's key from its chords and set it. The guess of `clocks.keyFromParts` made from the chord lane, for a song that has a chart and no notes yet: every chord's tones count for as long as the chord lasts, its root twice and the first and last chord twice again, and the best fit among the major and minor keys becomes the clock's key, as `clocks.setKey` would set it. A relative major and minor share their notes; of those two the one the song opens on wins (a chart that starts on Am reads as A minor, one that starts on C as C major). One undo step. Refused when the chords name fewer than three different notes. `project.fromChart` does this by itself for a chart whose first line gives no key, before the parts are written, so the melody and the review have a key to go by.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Am, F, C and G opening on Am read as A minor (after clocks.writeChords):

```ts
await ms.clocks.keyFromChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromChords",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "bar": 1,
  "beat": 1,
  "bpm": 120,
  "chords": [
    {
      "at": 0,
      "name": "Am",
      "root": 9,
      "type": "min"
    },
    {
      "at": 4,
      "name": "F",
      "root": 5,
      "type": "maj"
    },
    {
      "at": 8,
      "name": "C",
      "root": 0,
      "type": "maj"
    },
    {
      "at": 12,
      "name": "G",
      "root": 7,
      "type": "maj"
    }
  ],
  "id": "a",
  "key": {
    "name": "A Minor",
    "root": 9,
    "scale": "minor"
  },
  "link": null,
  "meter": {
    "denominator": 4,
    "numerator": 4
  },
  "quarter": 0
}
```

Example, Without chords it is refused:

```ts
await ms.clocks.keyFromChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromChords",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.keyFromClip

Guess the key of a MIDI clip from its notes and make it the key of its track's clock. Weighs how long each note name sounds in the clip (as it is heard, loops unrolled) against the usual weight of notes in every major and minor key, and sets the best fit as the key of the clock the track follows, as `clocks.setKey` would. A relative major and minor share their notes, so the guess between those two leans on which notes are held longest: check it by ear and set the other with `clocks.setKey` when it is wrong. One undo step. Refused when the clip holds notes of fewer than three different names.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A tune that sits on A, C and E reads as A minor (after clips.addMidi):

```ts
await ms.clocks.keyFromClip({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromClip",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "key": {
    "root": 9,
    "scale": "minor",
    "name": "A Minor"
  }
}
```

Example, One note says too little (after clips.addMidi):

```ts
await ms.clocks.keyFromClip({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.keyFromClip",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clocks.tempoFromClip

Set a clock's tempo so that an audio clip lasts a number of bars. The way to start a song from a loop: say how many bars the audio clip is, and the clock its track follows gets the tempo at which that is true (bars of the meter where the clip starts). A clip that follows the tempo is given the new tempo as its source tempo too, so it plays at its own speed and fills the bars exactly. Refused for a clock with tempo changes or a linked clock, and when the tempo would fall outside 20 to 400 BPM. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `bars` | `number` | no | How many bars the clip is. Default 1. (≥ 1, ≤ 256) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A 1.6 second sample as one bar of 7/8 (after clips.addAudio):

```ts
await ms.clocks.tempoFromClip({ track: "bells", clip: "c1", bars: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.tempoFromClip",
  "params": {
    "track": "bells",
    "clip": "c1",
    "bars": 1
  }
}
```

```json
{
  "id": "b",
  "bpm": 131.25,
  "meter": {
    "numerator": 7,
    "denominator": 8
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

Example, A MIDI clip has no length of its own to go by (after clips.addMidi):

```ts
await ms.clocks.tempoFromClip({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.tempoFromClip",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clocks.setTempoChanges

Set every tempo along a clock: speed-ups, slow-downs and ramps. The list is complete and starts at quarter 0 with the clock's base tempo; send one entry to remove all changes. Clips stay on their quarters, so they move in time with the tempo. A linked clock takes its tempo from its parent, so it is refused until unlinked. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `tempos` | `TempoChange[]` | yes | Every tempo, the first at quarter 0. (at least 1 item) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Ramp clock a from 120 to 140 over eight bars:

```ts
await ms.clocks.setTempoChanges({ clock: "a", tempos: [{at: 0, bpm: 120, ramp: true}, {at: 32, bpm: 140}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setTempoChanges",
  "params": {
    "clock": "a",
    "tempos": [
      {
        "at": 0,
        "bpm": 120,
        "ramp": true
      },
      {
        "at": 32,
        "bpm": 140
      }
    ]
  }
}
```

```json
{
  "id": "a",
  "bpm": 120,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "tempos": [
    {
      "at": 0,
      "bpm": 120,
      "ramp": true
    },
    {
      "at": 32,
      "bpm": 140,
      "ramp": false
    }
  ]
}
```

### clocks.slowEnding

Slow the tempo down over the last bars of the song. A ritardando for the ending: over the last `bars` bars before the end of the clock's last clip the tempo falls in a straight line to `to` percent of what it is where the slowing starts. It is written as two tempo changes (a ramp), to see and edit with `clocks.setTempoChanges`; clips stay on their quarters and take longer to play. It goes well after `clips.addEnding`, so the held chord arrives late and stays. Refused for a linked clock, for a clock nothing plays on, and when the tempo already changes in or after those bars (take those changes out first, which is also how to undo a slowing by hand). Markers are placed in seconds, so one that lies after the start of the slowing no longer sits on its bar. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `bars` | `number` | no | How many bars the slowing takes, counted back from the end of the last clip. Default 2. (≥ 1, ≤ 8) |
| `to` | `number` | no | The tempo at the very end, as a percentage of the tempo where the slowing starts. Default 70. (≥ 30, ≤ 95) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, The last two bars slow to 70 percent (after clips.addMidi):

```ts
await ms.clocks.slowEnding({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.slowEnding",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "bar": 1,
  "beat": 1,
  "bpm": 120,
  "id": "a",
  "link": null,
  "meter": {
    "denominator": 4,
    "numerator": 4
  },
  "quarter": 0,
  "tempos": [
    {
      "at": 0,
      "bpm": 120,
      "ramp": false
    },
    {
      "at": 8,
      "bpm": 120,
      "ramp": true
    },
    {
      "at": 16,
      "bpm": 84,
      "ramp": false
    }
  ]
}
```

Example, Nothing plays on the clock yet:

```ts
await ms.clocks.slowEnding({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.slowEnding",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clocks.setMeterChanges

Set every meter along a clock, for odd bars and changing time signatures. The list is complete and starts at bar 1 with the clock's base meter; send one entry to remove all changes. Metronome tracks and bar numbers follow it. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `meters` | `MeterChange[]` | yes | Every meter, the first at bar 1. (at least 1 item) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, Clock b in 4/4, with a bar of 7/8 at bar 9:

```ts
await ms.clocks.setMeterChanges({ clock: "b", meters: [{bar: 1, numerator: 4, denominator: 4}, {bar: 9, numerator: 7, denominator: 8}, {bar: 10, numerator: 4, denominator: 4}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.setMeterChanges",
  "params": {
    "clock": "b",
    "meters": [
      {
        "bar": 1,
        "numerator": 4,
        "denominator": 4
      },
      {
        "bar": 9,
        "numerator": 7,
        "denominator": 8
      },
      {
        "bar": 10,
        "numerator": 4,
        "denominator": 4
      }
    ]
  }
}
```

```json
{
  "id": "b",
  "bpm": 90,
  "meter": {
    "numerator": 4,
    "denominator": 4
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1,
  "meters": [
    {
      "bar": 1,
      "numerator": 4,
      "denominator": 4
    },
    {
      "bar": 9,
      "numerator": 7,
      "denominator": 8
    },
    {
      "bar": 10,
      "numerator": 4,
      "denominator": 4
    }
  ]
}
```

### clocks.link

Make a clock follow another clock's tempo at a ratio. From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result shows the new link straight away; clocks.get and clocks.tick show the new tempo once the link has taken effect.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock that will follow. (1 to 64 characters) |
| `parent` | `ClockId` | yes | The clock to follow. It must not be the same clock or one that already follows this clock. (1 to 64 characters) |
| `ratio` | `number` | yes | This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2. (> 0, ≤ 16) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1002 Invalid link (The link would make a clock follow itself, directly or through other clocks.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clocks/link` with arguments `clock`, `parent`, `ratio`

Sends: `clocks.changed`

Example, Lock b to a at 3:4:

```ts
await ms.clocks.link({ clock: "b", parent: "a", ratio: 0.75 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.link",
  "params": {
    "clock": "b",
    "parent": "a",
    "ratio": 0.75
  }
}
```

```json
{
  "id": "b",
  "bpm": 90,
  "meter": {
    "numerator": 7,
    "denominator": 8
  },
  "link": {
    "parent": "a",
    "ratio": 0.75
  },
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### clocks.unlink

Stop following another clock. The clock keeps its current tempo and position and becomes free. Unlinking a free clock does nothing.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clocks/unlink` with arguments `clock`

Sends: `clocks.changed`

Example, Free clock b (after clocks.link):

```ts
await ms.clocks.unlink({ clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clocks.unlink",
  "params": {
    "clock": "b"
  }
}
```

```json
{
  "id": "b",
  "bpm": 90,
  "meter": {
    "numerator": 7,
    "denominator": 8
  },
  "link": null,
  "quarter": 0,
  "bar": 1,
  "beat": 1
}
```

### tracks.list

List every track in order, without clips and slots.

No parameters.

Result: `{ tracks: TrackSummary[]; }`

OSC: not available.

Example, List tracks:

```ts
await ms.tracks.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.list",
  "params": {}
}
```

```json
{
  "tracks": [
    {
      "id": "drums",
      "name": "drums",
      "kind": "midi",
      "clock": "a",
      "gain": 0.8,
      "pan": 0,
      "muted": false,
      "solo": false,
      "armed": false
    },
    {
      "id": "bells",
      "name": "bells",
      "kind": "midi",
      "clock": "b",
      "gain": 0.8,
      "pan": 0,
      "muted": false,
      "solo": false,
      "armed": false
    }
  ]
}
```

### tracks.get

Read one track, with its clips and slots.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Read the drums:

```ts
await ms.tracks.get({ track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.get",
  "params": {
    "track": "drums"
  }
}
```

```json
{
  "id": "drums",
  "name": "drums",
  "kind": "midi",
  "clock": "a",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "click",
      "loaded": "click",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ]
}
```

### tracks.add

Add a track. The new track goes at the end of the list. It can be added while playing. A track starts with what its kind gives it. The instrument is a plugin in slot 0, not part of the kind: a new MIDI track starts with the default instrument (the built-in synth); replace it with slots.set. A signal track starts from a track type (see signals.registerType) or, with no type, with one curve lane called value.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `kind` | `TrackKind` | yes | The track kind: audio for recording and playing audio, midi for notes into an instrument, signal for lanes sent to a port, or any installed kind's id. An unknown kind is NotFound; a kind that is turned off is InvalidValue. (1 to 200 characters) |
| `name` | `string` | no | A display name. Default "Audio N" or "MIDI N". (up to 200 characters) |
| `clock` | `ClockId` | no | The clock to follow. Default: the first clock. (1 to 64 characters) |
| `type` | `string` | no | For kind signal: the track type to start from. |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/add` with arguments `kind`, `name`, `clock`

Sends: `tracks.changed`

Example, Add a MIDI track on clock b:

```ts
await ms.tracks.add({ kind: "midi", name: "Lead", clock: "b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.add",
  "params": {
    "kind": "midi",
    "name": "Lead",
    "clock": "b"
  }
}
```

```json
{
  "id": "t1",
  "name": "Lead",
  "kind": "midi",
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "synth",
      "loaded": "synth",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ]
}
```

Example, Refused in show-safe mode (after show.set):

```ts
await ms.tracks.add({ kind: "midi" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.add",
  "params": {
    "kind": "midi"
  }
}
```

```json
// error 1010
```

### tracks.duplicate

Copy a track, with its sounds, settings and clips, right below it. The copy has the same kind, clock, instrument, effects and MIDI effects with their settings, the same level, pan, output, sends, automation and modulators, and (unless clips is false) copies of the clips, with ids of their own. Linked clips stay linked to the ones they were copied from. It is named after the track with the next free number ("Bass" gives "Bass 2"), is not armed and not frozen, and takes one undo step. Its sounds load in the background like any slot: watch slots[].loading. MIDI learn and OSC learn mappings are not copied. With `transpose`, the copy is a double of a part: every note in its clips is moved by that many semitones (12 for an octave up), the copied clips are unlinked from the ones they came from so the two tracks can differ, and the track is named for the move ("Lead +12"). Only a track that plays notes can be doubled this way, not a drum track or an audio track.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track to copy. (1 to 64 characters) |
| `clips` | `boolean` | no | False to copy the track without its clips. Default true. |
| `transpose` | `number` | no | Semitones to move every note of the copy by, to double a part an octave or another interval away. Needs the clips. (≥ -48, ≤ 48) |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/tracks/duplicate` with arguments `track`

Sends: `tracks.changed`

Example, A second bells track:

```ts
await ms.tracks.duplicate({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.duplicate",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "armed": false,
  "clips": [],
  "clock": "b",
  "gain": 0.8,
  "id": "t3",
  "input": {
    "left": -1,
    "midi": false,
    "right": -1
  },
  "kind": "midi",
  "look": {
    "colour": "",
    "editor": "piano-roll",
    "holds": [
      "midi"
    ],
    "kindName": "MIDI",
    "lane": "notes"
  },
  "midiEffects": [],
  "monitor": "auto",
  "muted": false,
  "name": "bells 2",
  "pan": 0,
  "player": "stretch",
  "slots": [
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 0,
      "kind": "builtin",
      "loaded": "Basic synth",
      "loading": false,
      "name": "synth",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 1,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 2,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 3,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 4,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    }
  ],
  "solo": false
}
```

Example, Without its clips:

```ts
await ms.tracks.duplicate({ track: "drums", clips: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.duplicate",
  "params": {
    "track": "drums",
    "clips": false
  }
}
```

```json
{
  "armed": false,
  "clips": [],
  "clock": "a",
  "gain": 0.8,
  "id": "t3",
  "input": {
    "left": -1,
    "midi": false,
    "right": -1
  },
  "kind": "midi",
  "look": {
    "colour": "",
    "editor": "piano-roll",
    "holds": [
      "midi"
    ],
    "kindName": "MIDI",
    "lane": "notes"
  },
  "midiEffects": [],
  "monitor": "auto",
  "muted": false,
  "name": "drums 2",
  "pan": 0,
  "player": "stretch",
  "slots": [
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 0,
      "kind": "builtin",
      "loaded": "Basic synth",
      "loading": false,
      "name": "synth",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 1,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 2,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 3,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 4,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    }
  ],
  "solo": false
}
```

Example, No such track:

```ts
await ms.tracks.duplicate({ track: "nothing" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.duplicate",
  "params": {
    "track": "nothing"
  }
}
```

```json
// error 1001
```

Example, Refused in show-safe mode (after show.set):

```ts
await ms.tracks.duplicate({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.duplicate",
  "params": {
    "track": "bells"
  }
}
```

```json
// error 1010
```

Example, The bells again, an octave up:

```ts
await ms.tracks.duplicate({ track: "bells", transpose: 12 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.duplicate",
  "params": {
    "track": "bells",
    "transpose": 12
  }
}
```

```json
{
  "armed": false,
  "clips": [],
  "clock": "b",
  "gain": 0.8,
  "id": "t3",
  "input": {
    "left": -1,
    "midi": false,
    "right": -1
  },
  "kind": "midi",
  "look": {
    "colour": "",
    "editor": "piano-roll",
    "holds": [
      "midi"
    ],
    "kindName": "MIDI",
    "lane": "notes"
  },
  "midiEffects": [],
  "monitor": "auto",
  "muted": false,
  "name": "bells +12",
  "pan": 0,
  "player": "stretch",
  "slots": [
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 0,
      "kind": "builtin",
      "loaded": "Basic synth",
      "loading": false,
      "name": "synth",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 1,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 2,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 3,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    },
    {
      "bypassedForCpu": false,
      "error": "",
      "index": 4,
      "kind": "",
      "loaded": "",
      "loading": false,
      "name": "",
      "sandbox": false
    }
  ],
  "solo": false
}
```

### tracks.transpose

Move every note on a track up or down. A whole part in another register: every note in the track's MIDI clips moves by `semitones` (-12 for an octave down), in one undo step. The key, the chords and the other tracks stay as they are; to move the whole song use `project.transpose`, and for one clip `clips.transpose`. Linked clips on the track move once and stay linked to each other; a clip linked to one on another track is unlinked first, so the other track does not move. Notes that would leave the MIDI range stay where they are. Only a track that plays notes can be transposed, not a drum track or an audio track, and a track without notes is refused.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track whose notes to move. (1 to 64 characters) |
| `semitones` | `number` | yes | How far, up (positive) or down. 12 is an octave. (≥ -48, ≤ 48) |

Result: `{ /** How many clips moved (linked ones count once). */ clips: number; track: Track; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The bells an octave down (after clips.addMidi):

```ts
await ms.tracks.transpose({ track: "bells", semitones: -12 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.transpose",
  "params": {
    "track": "bells",
    "semitones": -12
  }
}
```

```json
{
  "clips": 1,
  "track": {
    "armed": false,
    "clips": [
      {
        "id": "c1",
        "lane": 0,
        "length": 4,
        "muted": false,
        "name": "bells",
        "notes": [
          {
            "length": 1,
            "pitch": 48,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 52,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 2,
            "pitch": 55,
            "start": 2,
            "velocity": 0.8
          }
        ],
        "start": 0,
        "type": "midi"
      }
    ],
    "clock": "b",
    "gain": 0.8,
    "id": "bells",
    "input": {
      "left": -1,
      "midi": false,
      "right": -1
    },
    "kind": "midi",
    "look": {
      "colour": "",
      "editor": "piano-roll",
      "holds": [
        "midi"
      ],
      "kindName": "MIDI",
      "lane": "notes"
    },
    "midiEffects": [],
    "monitor": "auto",
    "muted": false,
    "name": "bells",
    "pan": 0,
    "player": "stretch",
    "slots": [
      {
        "bypassedForCpu": false,
        "error": "",
        "index": 0,
        "kind": "builtin",
        "loaded": "Basic synth",
        "loading": false,
        "name": "synth",
        "sandbox": false
      },
      {
        "bypassedForCpu": false,
        "error": "",
        "index": 1,
        "kind": "",
        "loaded": "",
        "loading": false,
        "name": "",
        "sandbox": false
      },
      {
        "bypassedForCpu": false,
        "error": "",
        "index": 2,
        "kind": "",
        "loaded": "",
        "loading": false,
        "name": "",
        "sandbox": false
      },
      {
        "bypassedForCpu": false,
        "error": "",
        "index": 3,
        "kind": "",
        "loaded": "",
        "loading": false,
        "name": "",
        "sandbox": false
      },
      {
        "bypassedForCpu": false,
        "error": "",
        "index": 4,
        "kind": "",
        "loaded": "",
        "loading": false,
        "name": "",
        "sandbox": false
      }
    ],
    "solo": false
  }
}
```

Example, A track without notes:

```ts
await ms.tracks.transpose({ track: "bells", semitones: 12 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.transpose",
  "params": {
    "track": "bells",
    "semitones": 12
  }
}
```

```json
// error 1004
```

### tracks.swapClips

Two tracks trade their parts. Every clip of one track goes to the other and the other's come back, each in the same place, so the bass line can be heard on the keys or the arpeggio on another instrument without copying anything by hand. Sounds, effects, mix strips and automation stay with their tracks; the clips keep their ids, links and names. Both tracks must follow the same clock and be of one sort (two tracks that play notes, or two drum tracks) and hold MIDI clips only. One undo step; calling it again trades them back.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | One of the two tracks. (1 to 64 characters) |
| `with` | `TrackId` | yes | The other track. (1 to 64 characters) |

Result: `{ /** How many clips changed tracks. */ clips: number; /** The two tracks as they are now, in the order given. */ tracks: Track[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The drums track's line on a new track (after tracks.add, clips.addMidi):

```ts
await ms.tracks.swapClips({ track: "drums", with: "t3" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.swapClips",
  "params": {
    "track": "drums",
    "with": "t3"
  }
}
```

```json
{
  "clips": 1,
  "tracks": [
    {
      "armed": false,
      "clips": [],
      "clock": "a",
      "gain": 0.8,
      "id": "drums",
      "input": {
        "left": -1,
        "midi": false,
        "right": -1
      },
      "kind": "midi",
      "look": {
        "colour": "",
        "editor": "piano-roll",
        "holds": [
          "midi"
        ],
        "kindName": "MIDI",
        "lane": "notes"
      },
      "midiEffects": [],
      "monitor": "auto",
      "muted": false,
      "name": "drums",
      "pan": 0,
      "player": "stretch",
      "slots": [
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 0,
          "kind": "builtin",
          "loaded": "Click",
          "loading": false,
          "name": "click",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 1,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 2,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 3,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 4,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        }
      ],
      "solo": false
    },
    {
      "armed": false,
      "clips": [
        {
          "id": "c1",
          "lane": 0,
          "length": 4,
          "muted": false,
          "name": "drums",
          "notes": [
            {
              "length": 1,
              "pitch": 60,
              "start": 0,
              "velocity": 0.8
            }
          ],
          "start": 0,
          "type": "midi"
        }
      ],
      "clock": "a",
      "gain": 0.8,
      "id": "t3",
      "input": {
        "left": -1,
        "midi": true,
        "right": -1
      },
      "kind": "midi",
      "look": {
        "colour": "",
        "editor": "piano-roll",
        "holds": [
          "midi"
        ],
        "kindName": "MIDI",
        "lane": "notes"
      },
      "midiEffects": [],
      "monitor": "auto",
      "muted": false,
      "name": "Keys",
      "pan": 0,
      "player": "stretch",
      "slots": [
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 0,
          "kind": "builtin",
          "loaded": "Basic synth",
          "loading": false,
          "name": "synth",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 1,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 2,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 3,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        },
        {
          "bypassedForCpu": false,
          "error": "",
          "index": 4,
          "kind": "",
          "loaded": "",
          "loading": false,
          "name": "",
          "sandbox": false
        }
      ],
      "solo": false
    }
  ]
}
```

Example, Tracks on different clocks cannot trade:

```ts
await ms.tracks.swapClips({ track: "drums", with: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.swapClips",
  "params": {
    "track": "drums",
    "with": "bells"
  }
}
```

```json
// error 1004
```

### tracks.remove

Remove a track and its clips.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |

Result: `{ removed: TrackId; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/remove` with arguments `track`

Sends: `tracks.changed`

Example, Remove the bells:

```ts
await ms.tracks.remove({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.remove",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "removed": "bells"
}
```

### tracks.removeEmpty

Remove every track that has no clip. Tidies up after a template or a sketch: every track with no clip and no recorded take is removed, with its sounds and its mixer strip, in one undo step. Refused when no track is empty, and when every track is (then nothing is on the timeline yet and the tracks are what the project has). Tracks kept empty on purpose, such as a live input or an instrument played by hand, go too, so read `tracks.list` first when in doubt; `project.undo` brings them all back.

No parameters.

Result: `{ /** The tracks that were removed. */ removed: TrackId[]; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`

Example, Only the drums have a clip (after clips.addMidi):

```ts
await ms.tracks.removeEmpty();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.removeEmpty",
  "params": {}
}
```

```json
{
  "removed": [
    "bells"
  ]
}
```

Example, Nothing on the timeline yet:

```ts
await ms.tracks.removeEmpty();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.removeEmpty",
  "params": {}
}
```

```json
// error 1004
```

### tracks.move

Move a track to a new position in the list.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The new position, from 0. (≥ 0) |

Result: `{ tracks: TrackSummary[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/move` with arguments `track`, `index`

Sends: `tracks.changed`

Example, Put the bells first:

```ts
await ms.tracks.move({ track: "bells", index: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.move",
  "params": {
    "track": "bells",
    "index": 0
  }
}
```

```json
{
  "tracks": [
    {
      "id": "bells",
      "name": "bells",
      "kind": "midi",
      "clock": "b",
      "gain": 0.8,
      "pan": 0,
      "muted": false,
      "solo": false,
      "armed": false
    },
    {
      "id": "drums",
      "name": "drums",
      "kind": "midi",
      "clock": "a",
      "gain": 0.8,
      "pan": 0,
      "muted": false,
      "solo": false,
      "armed": false
    }
  ]
}
```

### tracks.freeze

Freeze a track: play a render of it in place of its instrument and inserts. Renders the track offline from its start, before its fader and pan, in the background (watch the track's freeze.rendering). When done the track plays the render and its instrument and inserts stop using CPU; its clips and slots are kept, and freeze.stale says when they have changed since. Signal tracks make no audio and cannot be frozen. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `tail` | `number` | no | Seconds rendered past the end of the last clip, for reverb and release tails. Default 2. (≥ 0, ≤ 60) |
| `seconds` | `number` | no | Render this many seconds from the start instead (for a track without clips, such as a drone). (> 0, ≤ 1800) |

Result: `{ track: TrackId; rendering: true; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/freeze` with arguments `track`

Sends: `track.changed`

Example, Freeze the bells:

```ts
await ms.tracks.freeze({ track: "bells", seconds: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.freeze",
  "params": {
    "track": "bells",
    "seconds": 2
  }
}
```

```json
{
  "track": "bells",
  "rendering": true
}
```

### tracks.bounce

Bounce a track in place: render it onto a new audio track and mute this one. Renders like tracks.freeze, then adds an audio track right after this one holding the render, with this track's fader, pan and output, and mutes this track. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `tail` | `number` | no | Seconds rendered past the end of the last clip, for reverb and release tails. Default 2. (≥ 0, ≤ 60) |
| `seconds` | `number` | no | Render this many seconds from the start instead (for a track without clips, such as a drone). (> 0, ≤ 1800) |

Result: `{ track: TrackId; rendering: true; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/bounce` with arguments `track`

Sends: `track.changed`

Example, Bounce the bells:

```ts
await ms.tracks.bounce({ track: "bells", seconds: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.bounce",
  "params": {
    "track": "bells",
    "seconds": 2
  }
}
```

```json
{
  "track": "bells",
  "rendering": true
}
```

### tracks.bounceRange

Bounce part of a track in place: a time range or some clips, rendered to audio. Renders the track as it sounds (instrument, MIDI effects and inserts, before the fader) over a time range, or over the extent of the named clips with only those clips playing, in the background like tracks.bounce. When done, in one undo step: the render goes on a new audio track after this one (same fader, pan and output), or on this track, rendered without its inserts since it then plays through them; and the source inside the range is cut out at the range's edges and muted (default), kept, or deleted. On the same track muted source moves to a lane of its own, like an old take.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `from` | `number` | no | Range start in seconds from the start of the timeline. With `to`; leave both out to use the clips' extent. (≥ 0) |
| `to` | `number` | no | Range end in seconds. (≥ 0) |
| `clips` | `ClipId[]` | no | Only these clips play in the render and are muted, kept or deleted after it. Default: every clip. (each 1 to 64 characters) |
| `target` | `"new" \| "same"` | no | Where the render goes: a new audio track (`new`) or this track (`same`). (one of "new", "same") |
| `source` | `"mute" \| "keep" \| "delete"` | no | What happens to the source inside the range. `keep` is refused with target `same`, which would play it twice. (one of "mute", "keep", "delete") |
| `tail` | `number` | no | Seconds rendered past the range, for reverb and release tails. Default 0. (≥ 0, ≤ 60) |

Result: `{ track: TrackId; rendering: true; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/bounceRange` with arguments `track`, `from`, `to`

Sends: `track.changed`

Example, Bounce the bells' first two seconds:

```ts
await ms.tracks.bounceRange({ track: "bells", from: 0, to: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.bounceRange",
  "params": {
    "track": "bells",
    "from": 0,
    "to": 2
  }
}
```

```json
{
  "track": "bells",
  "rendering": true
}
```

Example, Keeping the source on the same track is refused:

```ts
await ms.tracks.bounceRange({ track: "bells", from: 0, to: 2, target: "same", source: "keep" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.bounceRange",
  "params": {
    "track": "bells",
    "from": 0,
    "to": 2,
    "target": "same",
    "source": "keep"
  }
}
```

```json
// error 1004
```

### tracks.unfreeze

Unfreeze a track, or stop a freeze or bounce that is rendering. The track plays its own clips through its instrument and inserts again. The render's file stays in the project's audio folder, so undo can bring it back. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |

Result: `{ track: TrackId; frozen: false; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/tracks/unfreeze` with arguments `track`

Sends: `track.changed`

Example, Unfreeze the bells:

```ts
await ms.tracks.unfreeze({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.unfreeze",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "track": "bells",
  "frozen": false
}
```

### tracks.update

Change a track's settings. Only the settings you pass change.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `name` | `string` | no | Display name. (1 to 200 characters) |
| `clock` | `ClockId` | no | The clock to follow. (1 to 64 characters) |
| `gain` | `number` | no | Linear gain, 1 for unity. (≥ 0, ≤ 4) |
| `pan` | `number` | no | -1 for left, 0 for centre, 1 for right. (≥ -1, ≤ 1) |
| `muted` | `boolean` | no | True to silence the track. |
| `solo` | `boolean` | no | True to solo the track. |
| `armed` | `boolean` | no | True to record into this track when recording starts. |
| `monitor` | `MonitorMode` | no | When to hear the track's input: off, auto (while armed) or on. (one of "off", "auto", "on") |
| `player` | `ClipPlayer` | no | How the track plays audio clips that follow the tempo: stretch (pitch kept) or varispeed (pitch follows speed, like tape). (one of "stretch", "varispeed") |
| `swing` | `number` | no | Swing on the track's MIDI clips: every second step of swingGrid plays late. 0 is straight, 0.333 puts the late step on the triplet, 0.75 is the most. (≥ 0, ≤ 0.75) |
| `swingGrid` | `0.5 \| 0.25` | no | The step swing works on, in quarters: 0.5 (eighths, the default) or 0.25 (sixteenths). (one of 0.5, 0.25) |
| `mpeBendRange` | `number` | no | MPE: how many semitones a full pitch bend is on the channels of notes with their own expression (2 to 16). 48 is the MPE default; set it to what the instrument or controller uses. The track tells the instrument (RPN 0 on those channels) when it changes and when play starts. (≥ 1, ≤ 96) |
| `colour` | `number` | no | The track's own colour: 0 to 5, one of the theme's six, or -1 to go back to its kind's colour. Tints the track's bar and its clips. (≥ -1, ≤ 5) |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/tracks/update` with arguments `track`, `gain`, `pan`, `muted`, `solo`, `armed`

Sends: `track.changed`

Example, Mute the bells:

```ts
await ms.tracks.update({ track: "bells", muted: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.update",
  "params": {
    "track": "bells",
    "muted": true
  }
}
```

```json
{
  "id": "bells",
  "name": "bells",
  "kind": "midi",
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": true,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "synth",
      "loaded": "synth",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ]
}
```

Example, Swing the bells by sixteenths:

```ts
await ms.tracks.update({ track: "bells", swing: 0.333, swingGrid: 0.25 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.update",
  "params": {
    "track": "bells",
    "swing": 0.333,
    "swingGrid": 0.25
  }
}
```

```json
{
  "id": "bells",
  "name": "bells",
  "kind": "midi",
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "synth",
      "loaded": "synth",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ],
  "swing": 0.333,
  "swingGrid": 0.25
}
```

Example, Give the bells a colour of their own:

```ts
await ms.tracks.update({ track: "bells", colour: 3 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.update",
  "params": {
    "track": "bells",
    "colour": 3
  }
}
```

```json
{
  "id": "bells",
  "name": "bells",
  "kind": "midi",
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "colour": 3,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "synth",
      "loaded": "synth",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ]
}
```

### tracks.spreadPans

Pan the tracks apart for a first stereo picture. A sketch with every part in the middle sounds crowded. This puts the tracks named (every track when `tracks` is left out) left and right turn about, the first ones nearest the middle (with an odd number the first stays in it) and the last at `width`, and brings the parts that belong in the middle back to it: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie low), and tracks named Kick, Snare, Lead, Vox, Vocal or Voice. Signal tracks are passed over. It sets each track's `pan`, as `tracks.update` does, in one undo step, and returns the tracks whose pan changed; an empty list means they were already there. It is a starting point to adjust by ear, not a mix.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `tracks` | `TrackId[]` | no | The tracks to place. Default: every track. (each 1 to 64 characters) |
| `width` | `number` | no | How far out the outermost tracks go: 1 is hard left and right. Default 0.6. (≥ 0.1, ≤ 1) |

Result: `{ /** The tracks whose pan changed. */ tracks: { id: TrackId; pan: number; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `track.changed`

Example, Two keyboards either side of the drums (after tracks.add):

```ts
await ms.tracks.spreadPans({ width: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.spreadPans",
  "params": {
    "width": 0.5
  }
}
```

```json
{
  "tracks": [
    {
      "id": "bells",
      "pan": -0.5
    },
    {
      "id": "t3",
      "pan": 0.5
    }
  ]
}
```

Example, Only the drums and one other track:

```ts
await ms.tracks.spreadPans();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.spreadPans",
  "params": {}
}
```

```json
// error 1004
```

### tracks.instrumentsByName

Give each track that still plays the default instrument one that fits its name Looks at the name of every track that holds MIDI and still plays the instrument a new track starts with (or has an empty instrument slot), and loads an installed instrument that fits it: Bass gets the bass guitar, Upright bass the upright, Piano the piano, Keys or Rhodes the electric piano, Organ, Guitar, Strings or Pad, Cello, Flute, Sax, Brass or Horns, Choir, Lead or Melody, Bells, Marimba or Vibes and so on; a track named after any installed instrument gets that one, and one named Drums, Kit or Beat gets the Drum Machine. Whole words count, in any case. Only instruments this build can load are picked. Tracks whose instrument somebody already chose are left alone unless `replace` is true; tracks whose name says nothing are left alone always. One undo step ("Instruments by name"), none when nothing changes. Useful after importing a MIDI file, or before `project.fromChart` on tracks just added and named.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `tracks` | `TrackId[]` | no | The tracks to look at. Default: every track. (each 1 to 64 characters) |
| `replace` | `boolean` | no | Also change tracks whose instrument is not the default one. |
| `apply` | `boolean` | no | False only looks: the result lists what would be chosen and nothing changes. |

Result: `{ /** The tracks that got an instrument. */ tracks: { id: TrackId; /** The instrument's name. */ instrument: string; /** The slot kind it was loaded as (`faust`, `wasm`, `drums`). */ kind: string; /** The module's file; empty for the Drum Machine. */ path: string; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `slot.changed`

Example, A track named Drums gets the Drum Machine (after tracks.add):

```ts
await ms.tracks.instrumentsByName({ tracks: ["t3"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.instrumentsByName",
  "params": {
    "tracks": [
      "t3"
    ]
  }
}
```

```json
{
  "tracks": [
    {
      "id": "t3",
      "instrument": "Drum Machine",
      "kind": "drums",
      "path": ""
    }
  ]
}
```

### tracks.effectsByName

Give each track without effects a first effect chain that fits its name Looks at the name of every track that holds MIDI and has no effect after its instrument yet, and loads one of the rack presets that come with Signalbox (`racks.presets`) into the slot after the instrument: a track named Drums, Kit or Beat gets Glue (a compressor and an EQ), Lead, Melody, Solo, Vocal, Flute, Sax, Bells or Kalimba gets Space (an echo into a reverb), Pad, Strings, Choir, Organ, Keys or Synth gets Wide beside dry (a chorused copy with its own reverb beside the sound), Electric guitar or Lead guitar gets Crunch, Bass or Sub gets Low end (a compressor into a bass enhancer), and Piano, Guitar, Acoustic or Harp gets Room (a short reverb). The first of these that fits wins, so a bass guitar gets Low end. Tracks whose name says nothing stay dry. Whole words count, in any case. Each chain arrives with its macros, so one or two knobs (its macros, in `racks.get`) take it further or pull it back. A track that already has an effect is left alone. One undo step ("Effects by name"), none when nothing changes; `slot.changed` follows for each track that got a chain. The presets are built from Faust effects: a build without Faust picks nothing. Useful after `tracks.instrumentsByName`, when a sketch has its sounds and is still dry.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `tracks` | `TrackId[]` | no | The tracks to look at. Default: every track. (each 1 to 64 characters) |
| `apply` | `boolean` | no | False only looks: the result lists what would be chosen and nothing changes. |

Result: `{ /** The tracks that got a chain. */ tracks: { id: TrackId; /** The rack preset's name, as `racks.presets` lists it. */ preset: string; /** The slot the rack went into. */ slot: number; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, A track whose name says nothing stays dry (after tracks.update):

```ts
await ms.tracks.effectsByName({ tracks: ["drums"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.effectsByName",
  "params": {
    "tracks": [
      "drums"
    ]
  }
}
```

```json
{
  "tracks": []
}
```

### tracks.roughLevels

Set a first balance of the tracks by what each part is. A sketch whose faders nobody has touched has every part equally loud. This sets each track's `gain`, as `tracks.update` does, by its `role`: drum tracks (a trigger track, a track with the Drum Machine, or one named Kick, Snare, Drums, Kit, Perc or Beat) at 0.8, the `bass` (a track named Bass or Sub, or a MIDI track whose notes lie low) and the `lead` (a track named Lead, Vox, Vocal, Voice, Melody or Solo) at 0.7, and every other track with clips, the `support`, at 0.5. Tracks named in `tracks` only, or every track; signal tracks and tracks without clips are passed over. One undo step. It returns the tracks whose gain changed; an empty list means they were already there. It goes by names and notes and does not listen: it is a place to start mixing from, not a mix. `tracks.spreadPans` is its companion for left and right. In the app it is Set rough levels by part on a track header's menu. Refused when fewer than two tracks have clips.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `tracks` | `TrackId[]` | no | The tracks to balance. Default: every track. (each 1 to 64 characters) |

Result: `{ /** The tracks whose gain changed. */ tracks: Array<{ id: TrackId; role: "drums" | "bass" | "lead" | "support"; gain: number; }>; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `track.changed`

Example, The keys step back behind the drums (after tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.tracks.roughLevels();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.roughLevels",
  "params": {}
}
```

```json
{
  "tracks": [
    {
      "gain": 0.5,
      "id": "bells",
      "role": "support"
    }
  ]
}
```

Example, With clips on fewer than two tracks it is refused:

```ts
await ms.tracks.roughLevels();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.roughLevels",
  "params": {}
}
```

```json
// error 1004
```

### tracks.levelByListening

Set the balance of the tracks by listening to the song. `tracks.roughLevels` guesses a balance from names and notes; this one hears it. The song is rendered in the background, faster than it plays and without a sound, and each track's loudness is measured before its fader over the stretches where it plays. When the render ends the faders (`gain`, as `tracks.update` sets it) are put so the parts sit as the rough levels mean them to, whatever each instrument's own loudness: drums in front, the `bass` and the `lead` just under them, the `support` further back, in the ratios 0.8, 0.7 and 0.5. The track that needs the most fader ends at 0.8 and the others come down under it. Tracks named in `tracks` only, or every track; muted tracks, tracks that stay silent, signal tracks and tracks without clips are left alone, and solo is ignored. The call returns at once with `running` true: wait for the `tracks.listening` event that says `finished`, or ask `tracks.listening` until it does, which then lists what was heard and where each fader went. The faders move in one undo step ("Levels by listening") and `track.changed` is sent for each when the listen ends; a second listen of the same song moves nothing. With `marker` only that section is heard, which is quicker and balances the tracks as they sound there (a chorus, where everyone plays, says more than a whole song with a long quiet intro); tracks without a clip in the section keep their faders. In the app it is Set levels by listening on a track header's menu, and Set levels by listening to this section on a marker's. Refused when fewer than two tracks have clips, and while an export or another listen runs.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `tracks` | `TrackId[]` | no | The tracks to balance against each other. Default: every track. (each 1 to 64 characters) |
| `marker` | `MarkerId` | no | Listen to this marker's section only (to its end marker, the next marker or the end of the song). The tracks with clips there are balanced as they sound in it. Default: the whole song. (1 to 64 characters) |

Result: `ListenStatus`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `tracks.listening`

Example, A listen begins (after tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.tracks.levelByListening();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.levelByListening",
  "params": {}
}
```

```json
{
  "running": true,
  "finished": false,
  "progress": 0,
  "error": "",
  "tracks": []
}
```

Example, With clips on fewer than two tracks it is refused:

```ts
await ms.tracks.levelByListening();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.levelByListening",
  "params": {}
}
```

```json
// error 1004
```

### tracks.listening

Get the progress and the result of the current or last listen for levels. What `tracks.levelByListening` is doing or did: `running` with its `progress` while the song is rendered, then `finished` with the `tracks` that were heard, each with its `role`, its `loudness` before the fader, the `gain` its fader was put at and whether that `changed` it. `error` says why a listen ended without a balance (fewer than two tracks made a sound).

No parameters.

Result: `ListenStatus`

OSC: not available.

Example, No listen yet:

```ts
await ms.tracks.listening();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.listening",
  "params": {}
}
```

```json
{
  "running": false,
  "finished": false,
  "progress": 0,
  "error": "",
  "tracks": []
}
```

### tracks.setInput

Choose a track's inputs.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `left` | `number` | yes | Audio input channel from 0, or -1 for none. (≥ -1, ≤ 255) |
| `right` | `number` | no | Second channel for a stereo input, or -1 for mono. Default -1. (≥ -1, ≤ 255) |
| `midi` | `boolean` | no | True to take notes from the MIDI inputs. Default false. |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `track.changed`

Example, Record from input 1:

```ts
await ms.tracks.setInput({ track: "drums", left: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.setInput",
  "params": {
    "track": "drums",
    "left": 0
  }
}
```

```json
{
  "id": "drums",
  "name": "drums",
  "kind": "midi",
  "clock": "a",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": 0,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "click",
      "loaded": "click",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ]
}
```

### slots.set

Put an instrument or effect in a track's slot, or empty it. Loading happens in the background while audio keeps playing; the old processor crossfades into the new one. The result says loading is under way; slot.changed reports when it is done, and session.error if it failed. Faust needs the "faust" capability, plugins the "plugins" capability (see session.hello). This is how every instrument (slot 0) and audio effect (slot 1 and up) is used, on any track: a new sound is a module for a slot, never a new track kind.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | yes | 0 is the instrument slot; 1 and up are the insert effects, in order. A slot past the end of the chain grows it (to at most 127), with empty slots between. (≥ 0, ≤ 127) |
| `kind` | `SlotKind` | yes | What to load: "builtin" (by name: the instruments synth, sampler, click and tone, and the effect looper, see docs/LOOPER.md), "faust" (Faust code), "wasm" (a WebAssembly module, see docs/WASM.md), "plugin" (a VST3, Audio Unit or CLAP plugin the app's scan found, by pluginId, desktop app only), "clap" (a CLAP plugin by the path of its .clap file, see docs/PLUGINS.md), "rack" (chains of devices side by side; name "audio" or "instrument" for a new one, code for a saved one, see racks.get), or "" to empty the slot. (one of "", "builtin", "faust", "plugin", "wasm", "clap", "drums", "rack") |
| `name` | `string` | no | Built-in name (synth, sampler, click, tone, looper, ltc, tuner), or a display name for Faust code or a WebAssembly module. (up to 200 characters) |
| `code` | `string` | no | Faust source code, for kind faust; or the module's bytes in base64, for kind wasm. (up to 1000000 characters) |
| `path` | `string` | no | A .dsp file (kind faust), a .wasm file (kind wasm), a .clap file (kind clap), or for the built-in sampler a WAV file (played at the pitch of each note) or a folder of WAV files (a kit, one file per note from 36 up; a name starting with a note number or name such as "38 snare" or "D2 snare" picks the note). Faust and WebAssembly files are reloaded when they change. Only from programs on this computer. (up to 4096 characters) |
| `pluginId` | `string` | no | The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. (up to 1000 characters) |
| `sandbox` | `boolean` | no | For plugins: run it in its own process, so a crash or a hang there cannot take Signalbox down (the slot goes silent, or passes audio through for an effect, until it is loaded again). Adds no latency, a little CPU per block. Desktop app on macOS and Linux. |

Result: `SlotState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/slots/set` with arguments `track`, `slot`, `kind`, `name`

Sends: `slot.changed`

Example, Put the synth on the drums:

```ts
await ms.slots.set({ track: "drums", slot: 0, kind: "builtin", name: "synth" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "slots.set",
  "params": {
    "track": "drums",
    "slot": 0,
    "kind": "builtin",
    "name": "synth"
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "synth",
  "loaded": "",
  "loading": true,
  "error": "",
  "bypassedForCpu": false
}
```

Example, Put a WebAssembly effect on the bells:

```ts
await ms.slots.set({ track: "bells", slot: 1, kind: "wasm", path: "{repo}/modules/wasm/gain.wasm" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "slots.set",
  "params": {
    "track": "bells",
    "slot": 1,
    "kind": "wasm",
    "path": "{repo}/modules/wasm/gain.wasm"
  }
}
```

```json
{
  "index": 1,
  "kind": "wasm",
  "name": "",
  "loaded": "",
  "loading": true,
  "error": "",
  "bypassedForCpu": false
}
```

Example, Play a sample on the bells:

```ts
await ms.slots.set({ track: "bells", slot: 0, kind: "builtin", name: "sampler", path: "{repo}/modules/samples/bell-c4.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "slots.set",
  "params": {
    "track": "bells",
    "slot": 0,
    "kind": "builtin",
    "name": "sampler",
    "path": "{repo}/modules/samples/bell-c4.wav"
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "sampler",
  "loaded": "",
  "loading": true,
  "error": "",
  "bypassedForCpu": false
}
```

Example, Put the looper after the synth on the drums:

```ts
await ms.slots.set({ track: "drums", slot: 1, kind: "builtin", name: "looper" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "slots.set",
  "params": {
    "track": "drums",
    "slot": 1,
    "kind": "builtin",
    "name": "looper"
  }
}
```

```json
{
  "index": 1,
  "kind": "builtin",
  "name": "looper",
  "loaded": "",
  "loading": true,
  "error": "",
  "bypassedForCpu": false
}
```

### clips.addMidi

Add a MIDI clip to a track.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `start` | `number` | yes | Where the clip starts, in quarters on the track's clock. (≥ 0) |
| `length` | `number` | yes | Clip length in quarters. (> 0, ≤ 100000) |
| `notes` | `Note[]` | no | The notes. Default none. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A one-bar clip with middle C:

```ts
await ms.clips.addMidi({ track: "drums", start: 0, length: 4, notes: [{start: 0, length: 0.5, pitch: 60, velocity: 0.8}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addMidi",
  "params": {
    "track": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      }
    ]
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 4,
  "notes": [
    {
      "start": 0,
      "length": 0.5,
      "pitch": 60,
      "velocity": 0.8
    }
  ]
}
```

### clips.addAudio

Add an audio file to a track as a clip. The file is read into memory and copied into the project folder when the project is saved.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `file` | `string` | yes | Path to a WAV file on this computer. Only from programs on this computer. (1 to 4096 characters) |
| `start` | `number` | yes | Where the clip starts, in quarters on the track's clock. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A missing file is refused:

```ts
await ms.clips.addAudio({ track: "drums", file: "/no/such/file.wav", start: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addAudio",
  "params": {
    "track": "drums",
    "file": "/no/such/file.wav",
    "start": 0
  }
}
```

```json
// error 1004
```

### clips.setNotes

Replace a MIDI clip's notes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `notes` | `Note[]` | yes | The new notes. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Two notes (after clips.addMidi):

```ts
await ms.clips.setNotes({ track: "drums", clip: "c1", notes: [{start: 0, length: 1, pitch: 62, velocity: 0.9}, {start: 2, length: 1, pitch: 65, velocity: 0.7}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 62,
        "velocity": 0.9
      },
      {
        "start": 2,
        "length": 1,
        "pitch": 65,
        "velocity": 0.7
      }
    ]
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 4,
  "notes": [
    {
      "start": 0,
      "length": 1,
      "pitch": 62,
      "velocity": 0.9
    },
    {
      "start": 2,
      "length": 1,
      "pitch": 65,
      "velocity": 0.7
    }
  ]
}
```

### clips.quantize

Pull a MIDI clip's notes toward the grid. Moves note starts (and ends, when asked) toward the nearest grid line. Grid lines count from quarter 0 of the track's clock, so a clip that starts off the grid still lands on the timeline's grid. One undo step ("Quantize"); nothing is recorded when no note moves. This edits the notes; a track's swing (tracks.update) only changes how they play.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `grid` | `number` | no | Quarters between grid lines: 1 is quarter notes, 0.5 eighths, 0.25 sixteenths, 0.3333 eighth triplets. (> 0, ≤ 64) |
| `strength` | `number` | no | How far each note moves toward its line: 1 lands on it, 0.5 goes halfway. (≥ 0, ≤ 1) |
| `swing` | `number` | no | Every second grid line sits this share of a step late. 0 is straight; 0.3333 puts it on the triplet. (≥ 0, ≤ 0.75) |
| `ends` | `boolean` | no | Also move note ends to the grid. A note is never made shorter than one step. |
| `notes` | `number[]` | no | Indices into the clip's notes to glide. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved or changed length. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Sixteenths (after clips.addMidi):

```ts
await ms.clips.quantize({ track: "drums", clip: "c1", grid: 0.25 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.quantize",
  "params": {
    "track": "drums",
    "clip": "c1",
    "grid": 0.25
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 36,
        "velocity": 0.9
      },
      {
        "start": 1,
        "length": 0.5,
        "pitch": 38,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.glide

Slide each note of a MIDI clip into the note after it. Gives each note a bend of its own (note expression, MPE) over its last `glide` quarters, at most its second half, that lands on the pitch of the note that follows, the way a singer or a fretless bass joins two notes. The note that follows is the next to start among the chosen notes, as this one ends or up to a sixteenth after; of several starting together, the nearest in pitch. A note's earlier bend is replaced; notes with nothing to slide to are left alone. One undo step ("Glide"); nothing is recorded when no note changes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `glide` | `number` | no | How long the slide takes, in quarters, at the end of each note. (≥ 0, ≤ 64) |
| `notes` | `number[]` | no | Indices into the clip's notes to strum; only these count as chords. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes got a new bend. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Join a three-note line (after clips.addMidi):

```ts
await ms.clips.glide({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.glide",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8,
        "expression": [
          {
            "at": 0.75,
            "type": "bend",
            "value": 0
          },
          {
            "at": 1,
            "type": "bend",
            "value": 4
          }
        ]
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8,
        "expression": [
          {
            "at": 0.75,
            "type": "bend",
            "value": 0
          },
          {
            "at": 1,
            "type": "bend",
            "value": -2
          }
        ]
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 62,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.legato

Make each note of a MIDI clip last until the next one starts. Sets each note's length so it ends where the next note starts (the next start after its own among the notes looked at), so a line has no gaps and no overlaps. Notes of a chord all reach the next start; the last notes keep their length. One undo step ("Legato"); nothing is recorded when no note changes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on; only these count as the line. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed length. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Close the gaps in a line (after clips.addMidi):

```ts
await ms.clips.legato({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.legato",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1.5,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 2.5,
        "length": 0.25,
        "pitch": 62,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.fromChords

Write the chords along a track's clock into a new MIDI clip on the track. Turns the chord lane into something to hear and edit. `part` picks what is written: `chords` plays every tone of each chord in one register (F3 up to E4), so one chord leads to the next with little movement; `bass` plays the root, or the bass note of a slash chord, low; `arpeggio` plays the tones from middle C up, one after another in eighths. Five more give the part a rhythm, counted from where each chord starts: `stabs` plays the chord short on every quarter, `offbeat` on the eighth between quarters, `strum` strums it like a rhythm guitar (down on beats 1, 2 and 4 of each four quarters counted from the bar line, up on the eighths between: down, down up, up down up; the up strokes are softer and take the top three notes, and each stroke is spread a little from note to note), `bassEighths` the bass note in eighths, `bassFifths` the bass note and the fifth above it turn about, in quarters, `bassOctaves` the bass note in eighths, low on each quarter and an octave up on the eighth after it, and `bassWalk` walks up the chord in quarters (root, third, fifth, then its seventh or sixth) and steps to a semitone from the next chord's bass note on the last quarter before it. In 6/8, 9/8 and 12/8, where the beat is a dotted quarter, these parts count in those beats: `stabs`, `bassFifths` and `bassWalk` land on each beat, `offbeat` and the upper octave of `bassOctaves` on the two eighths after it, and `strum` goes down on each beat and up on its last eighth; the `melody` uses rhythms of dotted beats. `melody` sketches a tune above the chords in four-bar phrases: long notes on tones of the chord, short ones stepping between them through the clock's key (through the chord when there is no key), and each phrase ending on its chord's root; the same chords always give the same tune, so treat it as a first draft to edit. `bassKick` locks the bass to the kick drum: a bass note of the chord in force on every kick (note 36 or 35) that the drum tracks on the same clock play in the stretch, each held until the next kick or for a quarter; it is refused when no kick plays there. `pedal` holds one low note under every chord, the note a bass or an organ keeps while the harmony moves above it: the first note of the clock's key, or the root of the first chord when the clock has no key, struck again where each chord starts. `line` writes one long note a chord, the slow inner line a string or pad voice plays: the chord's third or its seventh (the sixth or the fifth when it has no seventh), whichever is nearest the note before, so it moves by a step or holds a shared tone (Dm7 G7 Cmaj7 gives F, F, E). `answer` writes an answering line: wherever the highest other pitched part on the clock rests for a quarter or more after its first note, or holds one note for close to two quarters or longer (then from an eighth after that note starts), a short phrase of up to four eighth notes climbs the chord in force from G3 and holds its last note, leaving an eighth free before that part comes back in; it is refused when no other part plays in the stretch or when that part never rests for a beat or holds a long note. `harmony` writes a second voice under that same highest part: a note for each of its notes, with the same start and length, on the nearest tone of the chord in force a minor third to a major sixth below, a little softer; it is refused when no other part plays in the stretch. A chord that lasts longer than a bar is played again at each bar, and a stretch with no chord stays empty. The clip is named after the part and takes one undo step. The notes are ordinary notes: change them, or run the other note tools on them.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | A track that holds MIDI clips. The chords are those of its clock. (1 to 64 characters) |
| `part` | `"chords" \| "bass" \| "arpeggio" \| "stabs" \| "offbeat" \| "bassEighths" \| "bassFifths" \| "bassWalk" \| "melody" \| "line" \| "bassKick" \| "pedal" \| "bassOctaves" \| "strum" \| "answer" \| "harmony" \| "afterbeats"` | no | What to write. Default chords. `afterbeats` plays the chord short on every beat of the bar but the first, the answer to a bass on the one (a waltz's chords). (one of "chords", "bass", "arpeggio", "stabs", "offbeat", "bassEighths", "bassFifths", "bassWalk", "melody", "line", "bassKick", "pedal", "bassOctaves", "strum", "answer", "harmony", "afterbeats") |
| `from` | `number` | no | Where the clip starts, in quarters of the track's clock. Default: the first chord. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | Where it ends. Default: the end of the bar the last chord starts in. (≥ 0, ≤ 1000000) |
| `variation` | `number` | no | For the `melody` part: which of eight tunes to write over the same chords. 0 is the first; the others start from another note, order the bars' rhythms differently or turn the phrases the other way. For the `arpeggio` part: the shape, 0 up (the default), 1 down, 2 up and down, 3 broken (low, top, middle, top), 4 up in sixteenths, 5 up over two octaves; 6 and 7 are 0 and 1 again. Other parts ignore it. (≥ 0, ≤ 7) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A bass line under two bars of chords (after clocks.writeChords):

```ts
await ms.clips.fromChords({ track: "drums", part: "bass" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.fromChords",
  "params": {
    "track": "drums",
    "part": "bass"
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "Bass line",
  "start": 0,
  "length": 8,
  "notes": [
    {
      "start": 0,
      "length": 3.9375,
      "pitch": 36,
      "velocity": 0.8
    },
    {
      "start": 4,
      "length": 3.9375,
      "pitch": 33,
      "velocity": 0.8
    }
  ]
}
```

Example, A clock with no chords:

```ts
await ms.clips.fromChords({ track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.fromChords",
  "params": {
    "track": "drums"
  }
}
```

```json
// error 1004
```

### clips.partsFromChords

Write a part from a clock's chords on every empty track that follows it. A chord chart to a playable sketch in one call, and one undo step. Among the tracks that follow the clock and hold MIDI clips, each one with no clip in the stretch gets a part: the track with `bass` in its name a bass line of roots and fifths (`bassFifths`), the other pitched tracks a part each by name (Keys, Piano or Chords block `chords`, or a Pad, Organ, Strings or Choir when no such track is there; Arp, Pluck, Harp or Kalimba an `arpeggio`; Lead, Melody, Flute or Voice a `melody` sketch; Guitar, Strum, Ukulele or Banjo strummed chords (`strum`); a Pad, Organ, Strings or Choir beside a chord track a slow `line`), and up to three tracks whose names say nothing the chords, arpeggio and melody still free, in track order, and the first drum track (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) a stock beat as a pattern clip (`beat`; the Backbeat unless `beat` names another). A track that already has a clip in the stretch is left alone, so calling it again fills only what is still empty. The parts are those of `clips.fromChords`; the clips are ordinary clips to edit afterwards.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose chords to write. Default: the first clock. (1 to 64 characters) |
| `from` | `number` | no | Where the clips start, in quarters of the clock. Default: the first chord. (≥ 0, ≤ 1000000) |
| `to` | `number` | no | Where they end. Default: the end of the bar the last chord starts in. (≥ 0, ≤ 1000000) |
| `beat` | `string` | no | The stock beat for the drum track, by name in any case: Four on the floor, Backbeat, Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step, Twelve-eight or Ride swing. Default: Backbeat. An unknown name is refused and the error lists the names. (1 to 40 characters) |
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | A feel for the whole band: it picks the beat (unless `beat` names one), what the chord player does and how the bass moves. `rock` (the default) is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three: the Waltz beat, the chord on beats two and three (`afterbeats`) and the root on one. `sixeight` is the style for 6/8: the Six eight beat (kick on one, snare on four), the chord rolled in eighths (`arpeggio`) and the root on one. `twelveeight` is the slow blues in 12/8: the Slow blues beat, the chord rolled in eighths and the root on one. `fivefour` is for 5/4: the Five four beat (three beats and two), the chord short on every beat (`stabs`) and the root on one. `seveneight` is for 7/8: the Seven eight beat (two, two and three eighths), the chord rolled in eighths and the root on one. All five are refused on a clock in another meter, and the other styles are refused in theirs. It is for a clock in 3/4 and is refused elsewhere. The other parts (arpeggio, melody, strum, line) are the same in every style. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |

Result: `{ clock: ClockId; /** What was written, one entry per track. */ clips: Array<{ track: TrackId; part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats"; clip: Clip; }>; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A beat under two bars of chords (after clocks.writeChords):

```ts
await ms.clips.partsFromChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.partsFromChords",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clock": "a",
  "clips": [
    {
      "track": "drums",
      "part": "beat",
      "clip": {
        "id": "c1",
        "type": "midi",
        "name": "Backbeat",
        "start": 0,
        "length": 8,
        "notes": [
          {
            "start": 0,
            "length": 1,
            "pitch": 36,
            "velocity": 0.8
          }
        ]
      }
    }
  ]
}
```

Example, A clock with no chords:

```ts
await ms.clips.partsFromChords({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.partsFromChords",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

Example, The same chords as a disco track (after clocks.writeChords):

```ts
await ms.clips.partsFromChords({ clock: "a", style: "disco" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.partsFromChords",
  "params": {
    "clock": "a",
    "style": "disco"
  }
}
```

```json
{
  "clips": [
    {
      "clip": {
        "id": "c1",
        "lane": 0,
        "length": 8,
        "loop": 4,
        "muted": false,
        "name": "Disco",
        "notes": [
          {
            "length": 1,
            "pitch": 36,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 46,
            "start": 0.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 36,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 46,
            "start": 1.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 36,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 46,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 36,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 46,
            "start": 3.5,
            "velocity": 0.8
          }
        ],
        "pattern": {
          "cycle": 4,
          "text": "bd*4, ~ sn ~ sn, [hh oh]*4"
        },
        "start": 0,
        "type": "midi"
      },
      "part": "beat",
      "track": "drums"
    }
  ],
  "clock": "a"
}
```

### clips.addEnding

End the song: one last held chord on every track that plays. A sketch that just stops sounds unfinished. This writes an ending at the bar line after the last MIDI clip on the clock: every track that follows the clock and has MIDI clips gets one more clip, `bars` long. Pitched tracks strike the home chord once and hold it (`chord`), a part whose notes lie low holds the chord's root (`bass`), and drum tracks (trigger tracks, tracks with the Drum Machine, and tracks with Drum, Kit, Perc or Beat in their name) play one kick with a crash on the downbeat (`hit`, a pattern clip one bar long). The home chord is the tonic chord of the clock's key at that place; without a key it is the first chord on the chord lane. One undo step. The clips are named Ending and are ordinary clips to edit.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose tracks get the ending. Default: the first clock. (1 to 64 characters) |
| `bars` | `number` | no | How long the last chord is held. Default 2. (≥ 1, ≤ 8) |

Result: `{ clock: ClockId; /** What was written, one entry per track. */ clips: Array<{ track: TrackId; part: "chord" | "bass" | "hit"; clip: Clip; }>; /** Where the ending starts, in quarters of the clock. */ from: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A last kick and a held C chord after two bars (after clocks.setKey, tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.clips.addEnding({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addEnding",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clock": "a",
  "from": 8,
  "clips": [
    {
      "track": "drums",
      "part": "hit",
      "clip": {
        "id": "c3",
        "type": "midi",
        "name": "Ending",
        "start": 8,
        "length": 4,
        "notes": [
          {
            "start": 0,
            "length": 1,
            "pitch": 36,
            "velocity": 0.8
          }
        ]
      }
    },
    {
      "track": "t3",
      "part": "chord",
      "clip": {
        "id": "c4",
        "type": "midi",
        "name": "Ending",
        "start": 8,
        "length": 8,
        "notes": [
          {
            "start": 0,
            "length": 7.9375,
            "pitch": 55,
            "velocity": 0.7
          }
        ]
      }
    }
  ]
}
```

Example, Nothing to end:

```ts
await ms.clips.addEnding({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addEnding",
  "params": {
    "clock": "a"
  }
}
```

```json
// error 1004
```

### clips.addCountIn

Start the song with a count-in on the drum track. One or two bars of the clock's first meter are inserted at the very start, so every clip, marker, chord, key change and automation point of the project moves later by that much, and the first drum track on the clock (a trigger track, a MIDI track with the Drum Machine, or one with Drum, Kit, Perc or Beat in its name) gets a clip named `Count-in` there, written as a pattern: rim clicks on every beat, or over two bars on every other beat and then on every beat ("one, two, one two three four"). The beats are the meter's own: three in 3/4, seven eighths in 7/8, the dotted beats of 9/8 and 12/8; in 6/8 one bar counts the six eighths and two bars the two dotted beats, then the eighths. It is an ordinary pattern clip to edit or mute afterwards. Refused when the clock has no drum track. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose drum track counts in. Default: the first clock. (1 to 64 characters) |
| `bars` | `1 \| 2` | no | 1 (the default) or 2 bars. (one of 1, 2) |

Result: `{ clock: ClockId; /** The drum track that counts in. */ track: TrackId; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A bar of clicks before the song (after clips.addMidi):

```ts
await ms.clips.addCountIn({ clock: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addCountIn",
  "params": {
    "clock": "a"
  }
}
```

```json
{
  "clip": {
    "id": "c2",
    "lane": 0,
    "length": 4,
    "loop": 4,
    "muted": false,
    "name": "Count-in",
    "notes": [
      {
        "length": 1,
        "pitch": 37,
        "start": 0,
        "velocity": 0.8
      },
      {
        "length": 1,
        "pitch": 37,
        "start": 1,
        "velocity": 0.8
      },
      {
        "length": 1,
        "pitch": 37,
        "start": 2,
        "velocity": 0.8
      },
      {
        "length": 1,
        "pitch": 37,
        "start": 3,
        "velocity": 0.8
      }
    ],
    "pattern": {
      "cycle": 4,
      "text": "rim*4"
    },
    "start": 0,
    "type": "midi"
  },
  "clock": "a",
  "track": "drums"
}
```

Example, An unknown clock is not found:

```ts
await ms.clips.addCountIn({ clock: "nothing" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.addCountIn",
  "params": {
    "clock": "nothing"
  }
}
```

```json
// error 1001
```

### clips.transpose

Move the notes of a MIDI clip up or down. Moves each note steps up (down when negative). A step is a semitone, or with inKey the next note of the key the track's clock is in where the clip starts (clocks.setKey); a note outside the key then counts from the key's nearest note, so a line moved in key stays in key. A note that would leave the 128 MIDI notes stays where it is. One undo step ("Transpose"); nothing is recorded when no note changes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `steps` | `number` | yes | How far: semitones, or steps of the key with inKey. 12 is an octave up, -12 an octave down (7 and -7 with inKey in a seven-note scale). (≥ -127, ≤ 127) |
| `inKey` | `boolean` | no | True to move by steps of the clock's key where the clip starts. InvalidValue when the clock has no key there. Default false. |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Up an octave (after clips.addMidi):

```ts
await ms.clips.transpose({ track: "drums", clip: "c1", steps: 12 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transpose",
  "params": {
    "track": "drums",
    "clip": "c1",
    "steps": 12
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 72,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 76,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 79,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Up a third in C major (after clocks.setKey, clips.addMidi):

```ts
await ms.clips.transpose({ track: "drums", clip: "c1", steps: 2, inKey: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transpose",
  "params": {
    "track": "drums",
    "clip": "c1",
    "steps": 2,
    "inKey": true
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 71,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Only the first note, down a semitone (after clips.addMidi):

```ts
await ms.clips.transpose({ track: "drums", clip: "c1", steps: -1, notes: [0] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transpose",
  "params": {
    "track": "drums",
    "clip": "c1",
    "steps": -1,
    "notes": [
      0
    ]
  }
}
```

```json
{
  "changed": 1,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 59,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, In key on a clock with no key (after clips.addMidi):

```ts
await ms.clips.transpose({ track: "drums", clip: "c1", steps: 1, inKey: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transpose",
  "params": {
    "track": "drums",
    "clip": "c1",
    "steps": 1,
    "inKey": true
  }
}
```

```json
// error 1004
```

### clips.mirror

Play a MIDI clip's notes backwards, or turn them upside down. With axis `time` the notes play backwards within the stretch they cover, from the first start to the last end; each keeps its length, and a note's own expression runs backwards with it. With axis `pitch` the line turns upside down around the middle of its lowest and highest notes, so it stays in the same range. One undo step ("Reverse" or "Invert"). Returns how many notes changed and the clip.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `axis` | `"time" \| "pitch"` | yes | `time` to reverse, `pitch` to invert. (one of "time", "pitch") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Backwards (after clips.addMidi):

```ts
await ms.clips.mirror({ track: "drums", clip: "c1", axis: "time" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.mirror",
  "params": {
    "track": "drums",
    "clip": "c1",
    "axis": "time"
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 3,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 2,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Upside down (after clips.addMidi):

```ts
await ms.clips.mirror({ track: "drums", clip: "c1", axis: "pitch" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.mirror",
  "params": {
    "track": "drums",
    "clip": "c1",
    "axis": "pitch"
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 63,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 60,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.divideNotes

Divide a MIDI clip's notes into equal parts. Each note becomes `parts` notes of equal length filling the same time, so a held hi-hat becomes a roll and a long chord becomes a pulse. The pieces keep the note's pitch, velocity and chance; a note's own expression is dropped. A note whose pieces would be shorter than 1/64 of a quarter is left whole. Indices of notes change afterwards: read them from the returned clip. One undo step ("Divide notes").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `parts` | `number` | no | How many notes each becomes. 2 when left out. (≥ 2, ≤ 64) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes were divided. */ divided: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The second note into four (after clips.addMidi):

```ts
await ms.clips.divideNotes({ track: "drums", clip: "c1", parts: 4, notes: [1] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.divideNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "parts": 4,
    "notes": [
      1
    ]
  }
}
```

```json
{
  "divided": 1,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 0.5,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 2.5,
        "length": 0.5,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 3,
        "length": 0.5,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 3.5,
        "length": 0.5,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.divideNotes({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.divideNotes",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.joinNotes

Join a MIDI clip's touching notes of the same pitch into one. Notes of one pitch that touch or overlap become a single note from the first start to the last end, with the first one's velocity, chance and expression. It undoes `clips.divideNotes` and clears doubled notes left by recording over a part. Indices of notes change afterwards: read them from the returned clip. One undo step ("Join notes").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes went away. */ joined: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Two touching notes become one (after clips.addMidi):

```ts
await ms.clips.joinNotes({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.joinNotes",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "joined": 1,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.joinNotes({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.joinNotes",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.keepLine

Keep only the top or the bottom line of a MIDI clip's notes. Takes one line out of a part played in chords: the top line is the melody, the bottom line the bass. A note goes when another of the notes worked on sounds together with it and is higher (`top`) or lower (`bottom`); notes sounding alone stay. Duplicate the clip to another track first to give the line an instrument of its own and keep the chords. Indices of notes change afterwards: read them from the returned clip. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `line` | `"top" \| "bottom"` | no | Which line stays. Default `top`. (one of "top", "bottom") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes went away. */ removed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The melody over two chords (after clips.addMidi):

```ts
await ms.clips.keepLine({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.keepLine",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "removed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 69,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.keepLine({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.keepLine",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.thin

Thin a MIDI clip's notes out: every other one, or only those on the beat. `everyOther` takes the notes (or `notes`) place by place, where notes starting within 1/64 of a quarter of each other are one place so a chord stays whole, and removes every second place; the first stays. `onBeats` removes every note that does not start within 1/32 of a whole quarter of the track's clock. `oddBars` keeps the notes that start in the first, third, fifth bar counted from the clip's start (in bars of the meter there) and `evenBars` those in the bars between: two copies of a part thinned the two ways, on two tracks, answer each other. Use it for a sparser copy of a busy part: a breakdown, a half-time hat. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `keep` | `"everyOther" \| "onBeats" \| "oddBars" \| "evenBars"` | no | What stays. Default `everyOther`. (one of "everyOther", "onBeats", "oddBars", "evenBars") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes went away. */ removed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Eighths become quarters (after clips.addMidi):

```ts
await ms.clips.thin({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.thin",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "removed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 42,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 0.5,
        "pitch": 42,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.thin({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.thin",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.foldNotes

Bring a MIDI clip's notes into a range of pitches by octaves. Each note (or each of `notes`) below `low` goes up by octaves until it is in the range, and each above `high` comes down; notes inside it stay. The note names do not change, so a part written for one instrument fits another: a bass line folded into 28 to 43 (E1 to G2), a tune folded into a kalimba's two octaves. The range has to span 11 semitones or more so every note name has a place. One undo step. Middle C is 60.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `low` | `number` | yes | The lowest pitch of the range, as a MIDI note number. (≥ 0, ≤ 116) |
| `high` | `number` | yes | The highest pitch of the range, 11 or more above `low`. (≥ 11, ≤ 127) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A line that wanders comes into the bass register (after clips.addMidi):

```ts
await ms.clips.foldNotes({ track: "drums", clip: "c1", low: 28, high: 43 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.foldNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "low": 28,
    "high": 43
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 36,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 36,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 1,
        "pitch": 38,
        "velocity": 0.8
      },
      {
        "start": 3,
        "length": 1,
        "pitch": 43,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.foldNotes({ track: "drums", clip: "nope", low: 28, high: 43 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.foldNotes",
  "params": {
    "track": "drums",
    "clip": "nope",
    "low": 28,
    "high": 43
  }
}
```

```json
// error 1001
```

### clips.applyRhythm

Play a MIDI clip in the rhythm of another clip. The clip keeps its pitches where they sound and takes its note starts, lengths and velocities from the clip named in `rhythm`: these chords in that groove. The rhythm clip is read as it is heard (loops unrolled) and repeated end to end over this clip's length; its notes that start together count as one place, with the longest length and the loudest velocity among them. At each place the pitches sounding in this clip there are played; in a gap, those that started last before it. The rhythm clip can be on any track, so a drum clip gives its hits and a bass line its pushes, and it is not changed. One undo step. Refused when either clip has no notes or both names are the same clip.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `rhythm` | `{ track: TrackId; clip: ClipId; }` | yes | The clip whose rhythm to take. |

Result: `{ /** How many notes the clip holds now. */ notes: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A held third played where the other clip's kick falls (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.applyRhythm({ track: "drums", clip: "c1", rhythm: {track: "bells", clip: "c2"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.applyRhythm",
  "params": {
    "track": "drums",
    "clip": "c1",
    "rhythm": {
      "track": "bells",
      "clip": "c2"
    }
  }
}
```

```json
{
  "notes": 8,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.9
      },
      {
        "start": 0,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.9
      },
      {
        "start": 1.5,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.9
      },
      {
        "start": 1.5,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.9
      },
      {
        "start": 2,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.9
      },
      {
        "start": 2,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.9
      },
      {
        "start": 3.5,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.9
      },
      {
        "start": 3.5,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.9
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.applyRhythm({ track: "drums", clip: "nope", rhythm: {track: "drums", clip: "nope"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.applyRhythm",
  "params": {
    "track": "drums",
    "clip": "nope",
    "rhythm": {
      "track": "drums",
      "clip": "nope"
    }
  }
}
```

```json
// error 1001
```

### clips.describe

Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key. For a script or an agent that wants to know what a clip plays without reading every note. It looks at the notes as they are heard (a looped clip unrolled over its length) and returns how many there are, how many bars the clip lasts, the lowest and highest pitch, how many notes sound together at most (`voices`: 1 is a single line), and `grid`: the coarsest of 4, 2, 1, 0.5, 0.25 and 0.125 quarters that every note starts on, or null when the notes fit none of them (played freely, swung or in triplets). For a pitched part it adds the chords the clip plays in order (as `clocks.chordsFromClip` would write them), the key its notes point to (null when they are too few to tell) and `outsideKey`: the percent of its note time outside the key of the track's clock at the clip's start, null when the clock has no key. A clip on a drum track has `drums` true and leaves those three out (empty, null, null). `text` says the same in a sentence or two. Read-only; it never changes anything.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `{ notes: number; bars: number; /** The lowest pitch as a MIDI note number; null without notes. */ low: number | null; high: number | null; /** The most notes sounding at once. */ voices: number; /** In quarters: 0.25 is sixteenths. */ grid: number | null; drums: boolean; chords: string[]; /** Such as `A minor`. */ key: string | null; outsideKey: number | null; text: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, A tune with a bass note under it (after clips.addMidi):

```ts
await ms.clips.describe({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.describe",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "bars": 2,
  "chords": [],
  "drums": false,
  "grid": 0.5,
  "high": 69,
  "key": "A minor",
  "low": 45,
  "notes": 10,
  "outsideKey": null,
  "text": "drums: 10 notes over 2 bars, A2 to A4, up to 2 at once, starting on eighths. Its notes point to A minor.",
  "voices": 2
}
```

### clips.rotate

Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other. Every note (or each of `notes`) starts `by` quarters later, or earlier when `by` is negative, and a note pushed past the end of the clip's content (its loop, when it loops) comes round to the front. The pattern keeps its length and its notes while its downbeat moves: a hat pattern turned by a sixteenth, a riff that starts on its second beat. A note that would pass the end is cut there. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `by` | `number` | yes | Quarters to turn the notes by: positive is later, negative earlier. (≥ -256, ≤ 256) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved. */ moved: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A pattern turned one quarter later (after clips.addMidi):

```ts
await ms.clips.rotate({ track: "drums", clip: "c1", by: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.rotate",
  "params": {
    "track": "drums",
    "clip": "c1",
    "by": 1
  }
}
```

```json
{
  "moved": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 1,
        "length": 0.5,
        "pitch": 36,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 0.5,
        "pitch": 38,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.rotate({ track: "drums", clip: "nope", by: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.rotate",
  "params": {
    "track": "drums",
    "clip": "nope",
    "by": 1
  }
}
```

```json
// error 1001
```

### clips.fitToChords

Fit a MIDI clip's notes to the chords along its track's clock. Each note moves to the nearest tone of the chord in force where the note starts, on the clock the clip's track follows (ties go down; a slash chord's bass note counts as a tone). A melody or a bass line written over one progression is made to fit another this way. Notes before the first chord and under `N.C.` stay. The Scale MIDI effect does the same to notes as they are played; this writes it into the clip. One undo step. Refused when the clock has no chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A line over C then F (after clocks.writeChords, clips.addMidi):

```ts
await ms.clips.fitToChords({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.fitToChords",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 8,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 4,
        "length": 1,
        "pitch": 65,
        "velocity": 0.8
      },
      {
        "start": 5,
        "length": 1,
        "pitch": 65,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.fitToChords({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.fitToChords",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.turnChords

Chord inversion: turn the chords of a MIDI clip into their next shape up or down. In each chord (notes that start within an eighth of a quarter of one another, two or more of them), `up` lifts the lowest note by octaves until it sits on top, and `down` drops the highest note under the rest: the same chord in another shape, a little higher or lower. Call it again for the next inversion. `smooth` leads one chord into the next: each note of a chord goes to the octave nearest the middle of the chord before it (the first chord stays), so the chords sit close together. `open` spreads each chord of three or more pitches by dropping the second note from the top an octave (a drop 2 voicing), and `close` gathers each chord into the octave above its lowest note; neither moves a note onto a pitch the chord already holds. Single notes stay, and so does a note that would leave the MIDI range. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `direction` | `"up" \| "down" \| "smooth" \| "open" \| "close"` | no | `up`, `down`, `smooth`, `open` or `close`. Default `up`. (one of "up", "down", "smooth", "open", "close") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes moved: one for each chord with `up` and `down`. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, C major to its first inversion; the single note stays (after clips.addMidi):

```ts
await ms.clips.turnChords({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.turnChords",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 1,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 72,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 2,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 2,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 62,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.turnChords({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.turnChords",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.arpeggiate

Arpeggiate: play the chords of a MIDI clip one note at a time. Each chord (notes that start within an eighth of a quarter of one another, two or more pitches) is replaced by single notes, one every `step` quarters from the chord's start to where its longest note ends, going round the chord's pitches `up`, `down`, or up and back (`upDown`, the top and bottom not repeated). Each note takes the velocity of the chord's note of that pitch; note expression on the chord is dropped. Single notes stay, and so does a chord too short for two steps. The notes that stay come first in the clip's list, then the new ones in time order, so indices into the notes change. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `step` | `number` | no | Quarters from one note to the next. Default 0.5, an eighth note. (> 0, ≤ 64) |
| `order` | `"up" \| "down" \| "upDown"` | no | `up`, `down` or `upDown`. Default `up`. (one of "up", "down", "upDown") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many chords were arpeggiated. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, C major as eighth notes going up; the single note stays (after clips.addMidi):

```ts
await ms.clips.arpeggiate({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.arpeggiate",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 1,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 2,
        "length": 2,
        "pitch": 62,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 0.5,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 0.5,
        "pitch": 67,
        "velocity": 0.8
      },
      {
        "start": 1.5,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.arpeggiate({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.arpeggiate",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.harmonize

Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away. For each note a new note is added that starts and ends with it, a little softer. Thirds and sixths are counted in the key of the track's clock where the clip starts, so they are major or minor as the key asks and a note outside the key counts from the scale note nearest to it; they are refused when the clock has no key there. Octaves need no key. A note whose harmony would leave the MIDI range, or that already has a note there, gets none. The new notes follow the old ones in the clip's list, so indices of the old notes hold. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `interval` | `"thirdAbove" \| "thirdBelow" \| "sixthAbove" \| "sixthBelow" \| "octaveAbove" \| "octaveBelow"` | no | Default thirdAbove. (one of "thirdAbove", "thirdBelow", "sixthAbove", "sixthBelow", "octaveAbove", "octaveBelow") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes were added. */ added: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A melody doubled an octave above (after clips.addMidi):

```ts
await ms.clips.harmonize({ track: "drums", clip: "c1", interval: "octaveAbove" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.harmonize",
  "params": {
    "track": "drums",
    "clip": "c1",
    "interval": "octaveAbove"
  }
}
```

```json
{
  "added": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 62,
        "velocity": 0.8
      },
      {
        "start": 0,
        "length": 2,
        "pitch": 72,
        "velocity": 0.68
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 74,
        "velocity": 0.68
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.harmonize({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.harmonize",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.echo

Echo a MIDI clip's notes: each one again and again, softer every time. After each note (or each of `notes`) come `repeats` copies, `step` quarters apart, each `decay` times as loud as the one before, like a delay written into the notes so each echo can be moved or removed. A copy that would start at or after the end of the clip's content (the loop, when the clip loops) is left out, and so is one that would start where a note of its pitch already starts. The new notes follow the old ones in the list. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `step` | `number` | no | Quarters between a note and its echo, and between echoes. Default 0.5, an eighth. (≥ 0.015625, ≤ 16) |
| `repeats` | `number` | no | How many echoes each note gets. Default 3. (≥ 1, ≤ 16) |
| `decay` | `number` | no | Each echo's loudness as a share of the one before. Default 0.6. (≥ 0.1, ≤ 1) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes were added. */ added: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A note with two echoes a quarter apart (after clips.addMidi):

```ts
await ms.clips.echo({ track: "drums", clip: "c1", step: 1, repeats: 2, decay: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.echo",
  "params": {
    "track": "drums",
    "clip": "c1",
    "step": 1,
    "repeats": 2,
    "decay": 0.5
  }
}
```

```json
{
  "added": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.4
      },
      {
        "start": 2,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.2
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.echo({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.echo",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.setNoteLengths

Make a MIDI clip's notes shorter or longer, or all one length. Give `scale` to multiply each note's length (0.5 is staccato, 2 twice as long) or `length` to give every note that many quarters; exactly one of them. Starts stay where they are. Lengths are kept from 1/64 of a quarter up. One undo step ("Note lengths").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `scale` | `number` | no | How many times as long each note becomes. (> 0, ≤ 64) |
| `length` | `number` | no | The length for every note, in quarters. (> 0, ≤ 4096) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Staccato (after clips.addMidi):

```ts
await ms.clips.setNoteLengths({ track: "drums", clip: "c1", scale: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setNoteLengths",
  "params": {
    "track": "drums",
    "clip": "c1",
    "scale": 0.5
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 1,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Neither scale nor length is refused (after clips.addMidi):

```ts
await ms.clips.setNoteLengths({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setNoteLengths",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clips.setVelocities

Make a MIDI clip's notes louder or softer, or shape them into a crescendo. Without `from` and `to`, each note's velocity becomes velocity x `scale` + `offset`. With both, the notes go in a straight line from `from` at the first note to `to` at the last: a crescendo, its opposite, or one level for all when the two are equal. Velocities stay from 0.01 to 1. One undo step ("Velocity"). Returns how many notes changed and the clip. With `accent` the notes on the beat (or on the first beat of each bar, with `accentOn` `bar`) get louder and the rest a little softer, which gives a flat part a pulse.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `scale` | `number` | no | Multiply each velocity by this. Default 1. (≥ 0, ≤ 16) |
| `offset` | `number` | no | Then add this. Default 0. (≥ -1, ≤ 1) |
| `from` | `number` | no | The velocity of the first note, for a ramp. Needs to. (≥ 0, ≤ 1) |
| `to` | `number` | no | The velocity of the last note, for a ramp. Needs from. (≥ 0, ≤ 1) |
| `accent` | `number` | no | How much louder the notes on the beat become (0 to 1 of full velocity); every other note gets half of this softer. Applied after the scale, offset or ramp. (≥ 0, ≤ 1) |
| `accentOn` | `"beat" \| "bar"` | no | Which notes `accent` lifts: those on each `beat` (a quarter of the track's clock, the default) or only those on the first beat of each `bar`. (one of "beat", "bar") |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Half as hard (after clips.addMidi):

```ts
await ms.clips.setVelocities({ track: "drums", clip: "c1", scale: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setVelocities",
  "params": {
    "track": "drums",
    "clip": "c1",
    "scale": 0.5
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.4
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 64,
        "velocity": 0.4
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 67,
        "velocity": 0.4
      }
    ]
  }
}
```

Example, A crescendo (after clips.addMidi):

```ts
await ms.clips.setVelocities({ track: "drums", clip: "c1", from: 0.2, to: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setVelocities",
  "params": {
    "track": "drums",
    "clip": "c1",
    "from": 0.2,
    "to": 1
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.2
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 64,
        "velocity": 0.6
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 67,
        "velocity": 1
      }
    ]
  }
}
```

Example, Half a ramp (after clips.addMidi):

```ts
await ms.clips.setVelocities({ track: "drums", clip: "c1", from: 0.2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setVelocities",
  "params": {
    "track": "drums",
    "clip": "c1",
    "from": 0.2
  }
}
```

```json
// error 1004
```

### clips.scaleNotes

Play a MIDI clip's notes at half speed, double speed or anything between. Makes notes last factor times as long and sit factor times as far apart: 2 is half speed, 0.5 double speed. Without notes the whole clip is stretched (its notes, controller points, length, loop and offset), so it plays the same music in factor times the time; clips after it on the lane are not moved. With notes only those move, measured from the earliest of them, and the clip grows to the next quarter that holds them if they pass its end. One undo step ("Change speed").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `factor` | `number` | yes | How many times as long: 2 for half speed, 0.5 for double speed. From 1/16 to 16. (≥ 0.0625, ≤ 16) |
| `notes` | `number[]` | no | Indices into the clip's notes to work on. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Half speed (after clips.addMidi):

```ts
await ms.clips.scaleNotes({ track: "drums", clip: "c1", factor: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.scaleNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "factor": 2
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 8,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 2,
        "length": 2,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 4,
        "length": 4,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Double speed (after clips.addMidi):

```ts
await ms.clips.scaleNotes({ track: "drums", clip: "c1", factor: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.scaleNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "factor": 0.5
  }
}
```

```json
{
  "changed": 3,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 2,
    "notes": [
      {
        "start": 0,
        "length": 0.5,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 0.5,
        "length": 0.5,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 1,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, Stretch the last two notes (after clips.addMidi):

```ts
await ms.clips.scaleNotes({ track: "drums", clip: "c1", factor: 2, notes: [1, 2] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.scaleNotes",
  "params": {
    "track": "drums",
    "clip": "c1",
    "factor": 2,
    "notes": [
      1,
      2
    ]
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 7,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 1,
        "length": 2,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 3,
        "length": 4,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.double

Make a MIDI clip twice as long by writing what it plays a second time. Copies the clip's notes and controller points one content length later and doubles the clip, so it sounds the same as before, twice, and the second half is there to vary: a one-bar beat becomes a two-bar beat with a different ending. The content is the clip's loop when it loops (the loop doubles; the clip grows only when it showed exactly one pass), else the part the clip shows (the clip doubles). A clip after it on the lane is pushed along. A pattern clip is refused: double its text instead. One undo step ("Double clip").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `{ /** How many notes were added. */ added: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, One bar becomes two (after clips.addMidi):

```ts
await ms.clips.double({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.double",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "added": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 8,
    "notes": [
      {
        "start": 0,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 3,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 4,
        "length": 1,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 7,
        "length": 1,
        "pitch": 64,
        "velocity": 0.8
      }
    ]
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.double({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.double",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.humanize

Loosen the timing and velocity of a MIDI clip's notes. Moves each note's start a little earlier or later and its velocity a little up or down, by chance, so a line drawn on the grid sounds played. Starts never go below 0 and velocities stay from 0.05 to 1. Give `seed` to get the same result every time; without it every call differs. One undo step ("Humanize").

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `timing` | `number` | no | The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm. (≥ 0, ≤ 1) |
| `velocity` | `number` | no | The furthest a velocity moves, either way. (≥ 0, ≤ 1) |
| `seed` | `number` | no | A number that fixes the chance: the same seed on the same notes gives the same result. (≥ 0, ≤ 4294967295) |
| `notes` | `number[]` | no | Indices into the clip's notes to humanize. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes changed. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Loosen two hits (after clips.addMidi):

```ts
await ms.clips.humanize({ track: "drums", clip: "c1", seed: 7 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.humanize",
  "params": {
    "track": "drums",
    "clip": "c1",
    "seed": 7
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0.01,
        "length": 0.5,
        "pitch": 36,
        "velocity": 0.85
      },
      {
        "start": 1.01,
        "length": 0.5,
        "pitch": 38,
        "velocity": 0.82
      }
    ]
  }
}
```

### clips.strum

Strum the chords of a MIDI clip. Where two or more notes start together, each starts `step` quarters after the one below it (above it with `down`), the way a hand crosses the strings. The notes still end where they ended, and none is made shorter than `step`. Single notes are left alone. One undo step ("Strum"); nothing is recorded when there are no chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `step` | `number` | no | Quarters between one note of a chord and the next: 0.0625 is a sixty-fourth note. (> 0, ≤ 4) |
| `down` | `boolean` | no | Strum from the highest note down. |
| `notes` | `number[]` | no | Indices into the clip's notes to strum; only these count as chords. Leave out for every note. (each ≥ 0) |

Result: `{ /** How many notes now start later. */ changed: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Strum a C major chord (after clips.addMidi):

```ts
await ms.clips.strum({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.strum",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "changed": 2,
  "clip": {
    "id": "c1",
    "type": "midi",
    "name": "drums",
    "start": 0,
    "length": 4,
    "notes": [
      {
        "start": 0,
        "length": 2,
        "pitch": 60,
        "velocity": 0.8
      },
      {
        "start": 0.0625,
        "length": 1.9375,
        "pitch": 64,
        "velocity": 0.8
      },
      {
        "start": 0.125,
        "length": 1.875,
        "pitch": 67,
        "velocity": 0.8
      }
    ]
  }
}
```

### clips.move

Move a clip. A clip dropped inside an earlier clip on its lane lands at that clip's end. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `start` | `number` | yes | New start in quarters on the track's clock. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clips/move` with arguments `track`, `clip`, `start`

Sends: `clips.changed`

Example, Move to bar 2 (after clips.addMidi):

```ts
await ms.clips.move({ track: "drums", clip: "c1", start: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.move",
  "params": {
    "track": "drums",
    "clip": "c1",
    "start": 4
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 4,
  "length": 4,
  "notes": []
}
```

### clips.setLength

Change a MIDI clip's length. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `length` | `number` | yes | New length in quarters. (> 0, ≤ 100000) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clips/setLength` with arguments `track`, `clip`, `length`

Sends: `clips.changed`

Example, Make it two bars (after clips.addMidi):

```ts
await ms.clips.setLength({ track: "drums", clip: "c1", length: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setLength",
  "params": {
    "track": "drums",
    "clip": "c1",
    "length": 8
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 8,
  "notes": []
}
```

### clips.remove

Remove a clip.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `{ removed: ClipId; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clips/remove` with arguments `track`, `clip`

Sends: `clips.changed`

Example, Remove clip c1 (after clips.addMidi):

```ts
await ms.clips.remove({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.remove",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "removed": "c1"
}
```

### mixer.get

Get the groups, the mix outputs and the delay the mix adds.

No parameters.

Result: `MixerState`

OSC: `/signalbox/mixer/get`

Example, The default mix:

```ts
await ms.mixer.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.get",
  "params": {}
}
```

```json
{
  "latency": 0,
  "mixTarget": "out:1-2",
  "buses": [
    {
      "id": "main",
      "name": "Main",
      "output": "out:1-2",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "clock": "a",
      "peak": 0,
      "slots": [
        {
          "index": 0,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 1,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 2,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 3,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        }
      ]
    }
  ],
  "groups": [
    {
      "id": "main",
      "name": "Main",
      "kind": "sum",
      "link": false,
      "members": [
        "drums",
        "bells"
      ],
      "output": "out:1-2",
      "port": "",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "intensity": 1,
      "colour": 0,
      "holdsAudio": true,
      "holdsSignal": false,
      "clock": "a"
    }
  ]
}
```

### mixer.addBus

Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `name` | `string` | no | Display name. (up to 200 characters) |

Result: `Bus`

Errors: 1005 Limit reached (Too many clocks or tracks.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/addBus` with arguments `name`

Sends: `mixer.changed`

Example, Add a reverb bus:

```ts
await ms.mixer.addBus({ name: "Reverb" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addBus",
  "params": {
    "name": "Reverb"
  }
}
```

```json
{
  "id": "g1",
  "name": "Reverb",
  "output": "main",
  "gain": 1,
  "pan": 0,
  "muted": false,
  "clock": "a",
  "peak": 0,
  "slots": [
    {
      "index": 0,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    }
  ]
}
```

### mixer.removeBus

Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bus` | `BusId` | yes | The bus. (1 to 64 characters) |

Result: `MixerState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/removeBus` with arguments `bus`

Sends: `mixer.changed`

Example, Remove a bus (after mixer.addBus):

```ts
await ms.mixer.removeBus({ bus: "g1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeBus",
  "params": {
    "bus": "g1"
  }
}
```

```json
{
  "latency": 0,
  "mixTarget": "out:1-2",
  "buses": [
    {
      "id": "main",
      "name": "Main",
      "output": "out:1-2",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "clock": "a",
      "peak": 0,
      "slots": [
        {
          "index": 0,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 1,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 2,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 3,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        }
      ]
    }
  ],
  "groups": [
    {
      "id": "main",
      "name": "Main",
      "kind": "sum",
      "link": false,
      "members": [
        "drums",
        "bells"
      ],
      "output": "out:1-2",
      "port": "",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "intensity": 1,
      "colour": 0,
      "holdsAudio": true,
      "holdsSignal": false,
      "clock": "a"
    }
  ]
}
```

Example, An unknown group:

```ts
await ms.mixer.removeBus({ bus: "g9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeBus",
  "params": {
    "bus": "g9"
  }
}
```

```json
// error 1001
```

### mixer.updateBus

Change a bus's settings. Only the settings you pass change.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bus` | `BusId` | yes | The bus. (1 to 64 characters) |
| `name` | `string` | no | Display name. (1 to 200 characters) |
| `gain` | `number` | no | Linear gain, 1 for unity. (≥ 0, ≤ 4) |
| `pan` | `number` | no | -1 for left, 0 for centre, 1 for right. (≥ -1, ≤ 1) |
| `muted` | `boolean` | no | True to silence it. |
| `clock` | `ClockId` | no | The clock its automation follows. (1 to 64 characters) |

Result: `Bus`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/updateBus` with arguments `bus`, `gain`, `pan`, `muted`

Sends: `mixer.changed`

Example, Turn the main group down ("master" still names it):

```ts
await ms.mixer.updateBus({ bus: "master", gain: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.updateBus",
  "params": {
    "bus": "master",
    "gain": 0.5
  }
}
```

```json
{
  "id": "main",
  "name": "Main",
  "gain": 0.5,
  "pan": 0,
  "muted": false,
  "clock": "a",
  "peak": 0,
  "slots": [
    {
      "index": 0,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    }
  ],
  "output": "out:1-2"
}
```

### mixer.setBusSlot

Put an effect in one of a bus's insert slots, or empty it. Unlike track slots, bus effects load before the call returns. Faust needs the "faust" capability, plugins the "plugins" capability.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bus` | `BusId` | yes | The bus. (1 to 64 characters) |
| `slot` | `number` | yes | 0 and up, in order. A slot past the end of the chain grows it (to at most 127). (≥ 0, ≤ 127) |
| `kind` | `SlotKind` | yes | "faust", "plugin", "builtin", or "" to empty the slot. (one of "", "builtin", "faust", "plugin", "wasm", "clap", "drums", "rack") |
| `name` | `string` | no | A display name, or the built-in name. (up to 200 characters) |
| `code` | `string` | no | Faust source code, for kind faust. (up to 200000 characters) |
| `path` | `string` | no | A .dsp file on this computer, for kind faust. Only from programs on this computer. (up to 4096 characters) |
| `pluginId` | `string` | no | The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. (up to 1000 characters) |

Result: `Bus`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/setBusSlot` with arguments `bus`, `slot`, `kind`, `name`

Sends: `mixer.changed`

Example, Empty a slot:

```ts
await ms.mixer.setBusSlot({ bus: "master", slot: 0, kind: "" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setBusSlot",
  "params": {
    "bus": "master",
    "slot": 0,
    "kind": ""
  }
}
```

```json
{
  "id": "main",
  "name": "Main",
  "gain": 1,
  "pan": 0,
  "muted": false,
  "clock": "a",
  "peak": 0,
  "slots": [
    {
      "index": 0,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "error": ""
    }
  ],
  "output": "out:1-2"
}
```

### mixer.strip

Get the routing, sends and automation of a track, a bus or the master bus.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/strip` with arguments `strip`

Example, A track's routing:

```ts
await ms.mixer.strip({ strip: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.strip",
  "params": {
    "strip": "drums"
  }
}
```

```json
{
  "strip": "drums",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0
}
```

### mixer.setOutput

Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups. A group cannot go into itself or into a group inside it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `StripId` | yes | The track or group. (Called track for older clients; any strip id works.) (1 to 64 characters) |
| `bus` | `Output` | yes | Where it goes: a group id, out:1-2, out:3-4, ..., or none. (Called bus for older clients.) (1 to 64 characters) |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/setOutput` with arguments `track`, `bus`

Sends: `mixer.changed`

Example, Route the drums to a bus (after mixer.addBus):

```ts
await ms.mixer.setOutput({ track: "drums", bus: "g1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setOutput",
  "params": {
    "track": "drums",
    "bus": "g1"
  }
}
```

```json
{
  "strip": "drums",
  "output": "g1",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    false,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ]
}
```

Example, A click on its own outputs:

```ts
await ms.mixer.setOutput({ track: "bells", bus: "out:3-4" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setOutput",
  "params": {
    "track": "bells",
    "bus": "out:3-4"
  }
}
```

```json
{
  "strip": "bells",
  "output": "out:3-4",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    false,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ]
}
```

Example, A group cannot go into itself:

```ts
await ms.mixer.setOutput({ track: "main", bus: "main" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setOutput",
  "params": {
    "track": "main",
    "bus": "main"
  }
}
```

```json
// error 1004
```

### mixer.setMixTarget

Choose which pair of outputs is "the mix": what the loudness meter measures and what export renders as the mix.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `output` | `string` | yes | out:1-2, out:3-4, ... (1 to 16 characters) |

Result: `MixerState`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/setMixTarget` with arguments `output`

Sends: `mixer.changed`

Example, Measure outputs 3-4:

```ts
await ms.mixer.setMixTarget({ output: "out:3-4" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setMixTarget",
  "params": {
    "output": "out:3-4"
  }
}
```

```json
{
  "latency": 0,
  "mixTarget": "out:3-4",
  "buses": [
    {
      "id": "main",
      "name": "Main",
      "output": "out:1-2",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "clock": "a",
      "peak": 0,
      "slots": [
        {
          "index": 0,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 1,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 2,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 3,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        }
      ]
    }
  ],
  "groups": [
    {
      "id": "main",
      "name": "Main",
      "kind": "sum",
      "link": false,
      "members": [
        "drums",
        "bells"
      ],
      "output": "out:1-2",
      "port": "",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "intensity": 1,
      "colour": 0,
      "holdsAudio": true,
      "holdsSignal": false,
      "clock": "a"
    }
  ]
}
```

Example, Only output pairs:

```ts
await ms.mixer.setMixTarget({ output: "out:2-3" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setMixTarget",
  "params": {
    "output": "out:2-3"
  }
}
```

```json
// error 1004
```

### mixer.setSend

Set one of a track's four sends: a copy of its audio at some level to a bus.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | 0 to 3. (≥ 0, ≤ 3) |
| `bus` | `string` | yes | A sum group, or empty to turn the send off. (up to 64 characters) |
| `level` | `number` | no | Linear level, 1 for unity. (≥ 0, ≤ 4) |
| `preFader` | `boolean` | no | True to send before the track's gain, pan and mute. Default false. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/setSend` with arguments `track`, `index`, `bus`, `level`

Sends: `mixer.changed`

Example, Send the bells to the reverb (after mixer.addBus):

```ts
await ms.mixer.setSend({ track: "bells", index: 0, bus: "g1", level: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSend",
  "params": {
    "track": "bells",
    "index": 0,
    "bus": "g1",
    "level": 0.5
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "g1",
      "level": 0.5,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0
}
```

### mixer.setAutomation

Replace one automation lane of a track, a bus or the master bus. Values between points ramp (bent by a point's curve) unless a point has step true. Before the first point the lane holds the first value, after the last the last value. Positions are quarters on the strip's clock (a track's own clock, or the group's clock). Any control a strip shows can have a lane (see AutomationTarget).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `target` | `AutomationTarget` | yes | What the lane moves. (1 to 300 characters) |
| `points` | `AutomationPoint[]` | yes | The points, in any order. An empty list removes the lane. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, Fade the drums in over a bar:

```ts
await ms.mixer.setAutomation({ strip: "drums", target: "gain", points: [{quarter: 0, value: 0}, {quarter: 4, value: 1}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setAutomation",
  "params": {
    "strip": "drums",
    "target": "gain",
    "points": [
      {
        "quarter": 0,
        "value": 0
      },
      {
        "quarter": 4,
        "value": 1
      }
    ]
  }
}
```

```json
{
  "strip": "drums",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [
    {
      "target": "gain",
      "points": [
        {
          "quarter": 0,
          "value": 0,
          "step": false
        },
        {
          "quarter": 4,
          "value": 1,
          "step": false
        }
      ]
    }
  ],
  "latency": 0
}
```

Example, A send that does not exist on a bus is refused:

```ts
await ms.mixer.setAutomation({ strip: "master", target: "send:0", points: [{quarter: 0, value: 1}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setAutomation",
  "params": {
    "strip": "master",
    "target": "send:0",
    "points": [
      {
        "quarter": 0,
        "value": 1
      }
    ]
  }
}
```

```json
// error 1004
```

### mixer.setAutomationEnabled

Turn a strip's automation on or off.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `enabled` | `boolean` | yes | False to ignore the automation. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/setAutomationEnabled` with arguments `strip`, `enabled`

Sends: `mixer.changed`

Example, Ignore the drums' automation:

```ts
await ms.mixer.setAutomationEnabled({ strip: "drums", enabled: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setAutomationEnabled",
  "params": {
    "strip": "drums",
    "enabled": false
  }
}
```

```json
{
  "strip": "drums",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": false,
  "automation": [],
  "latency": 0
}
```

### mixer.parameters

List the parameters of the instrument or effect in a slot, with their values. Built-in instruments, Faust modules (their sliders, knobs and buttons) and plugins have parameters. An empty slot has none.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |

Result: `{ parameters: Parameter[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/parameters` with arguments `strip`, `slot`

Example, The bells' synth parameters:

```ts
await ms.mixer.parameters({ strip: "bells", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.parameters",
  "params": {
    "strip": "bells",
    "slot": 0
  }
}
```

```json
{
  "parameters": [
    {
      "slot": 0,
      "id": "tone",
      "name": "Tone",
      "min": 0,
      "max": 1,
      "default": 0.25,
      "value": 0.25
    },
    {
      "slot": 0,
      "id": "release",
      "name": "Release",
      "min": 0.01,
      "max": 2,
      "default": 0.12,
      "value": 0.12,
      "unit": "s",
      "mid": 0.15
    }
  ]
}
```

### mixer.readouts

Read what the instrument or effect in a slot shows: its meters and positions, now. Some devices show values that nobody sets: the Compressor's gain reduction, the Looper's place in its loop and the loop's length, the Tuner's note, cents and frequency. A Faust module gets one for every `hbargraph` or `vbargraph` it declares (a `[unit:dB]` in the label becomes the unit). Read it a few times a second to draw a meter. A device with nothing to show, and an empty slot, give an empty list. Plugins (AU, VST3, CLAP) have none.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |

Result: `{ readouts: Readout[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, The bells' synth shows nothing:

```ts
await ms.mixer.readouts({ strip: "bells", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.readouts",
  "params": {
    "strip": "bells",
    "slot": 0
  }
}
```

```json
{
  "readouts": []
}
```

### mixer.setParameter

Set a parameter of the instrument or effect in a slot. The value is kept with the project and set again when the slot reloads. An automation lane for the same parameter overrides it while automation is on.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `id` | `string` | yes | The parameter's id, from mixer.parameters. (1 to 200 characters) |
| `value` | `number` | yes | The new value, in the parameter's range. |

Result: `Parameter`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/setParameter` with arguments `strip`, `slot`, `id`, `value`

Sends: `mixer.changed`

Example, Brighten the bells:

```ts
await ms.mixer.setParameter({ strip: "bells", slot: 0, id: "tone", value: 0.8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setParameter",
  "params": {
    "strip": "bells",
    "slot": 0,
    "id": "tone",
    "value": 0.8
  }
}
```

```json
{
  "slot": 0,
  "id": "tone",
  "name": "Tone",
  "min": 0,
  "max": 1,
  "default": 0.25,
  "value": 0.8
}
```

Example, An unknown parameter is not found:

```ts
await ms.mixer.setParameter({ strip: "bells", slot: 0, id: "nope", value: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setParameter",
  "params": {
    "strip": "bells",
    "slot": 0,
    "id": "nope",
    "value": 1
  }
}
```

```json
// error 1001
```

### mixer.resetParameters

Put every parameter of the instrument or effect in a slot back to its default. All of the device's parameters return to the values it starts with, as one undo step. Automation lanes and pinned controls stay; a lane still overrides its parameter while automation is on. Returns the parameters as they now stand.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |

Result: `{ parameters: Parameter[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/resetParameters` with arguments `strip`, `slot`

Sends: `mixer.changed`

Example, Start the bells' synth over (after mixer.setParameter):

```ts
await ms.mixer.resetParameters({ strip: "bells", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.resetParameters",
  "params": {
    "strip": "bells",
    "slot": 0
  }
}
```

```json
{
  "parameters": [
    {
      "slot": 0,
      "id": "tone",
      "name": "Tone",
      "min": 0,
      "max": 1,
      "default": 0.25,
      "value": 0.25
    },
    {
      "slot": 0,
      "id": "release",
      "name": "Release",
      "min": 0.01,
      "max": 2,
      "default": 0.12,
      "value": 0.12,
      "unit": "s",
      "mid": 0.15
    }
  ]
}
```

### mixer.varyParameters

Move the knobs of the instrument or effect in a slot a random way from where they are. Each parameter moves by at most amount of its knob's travel, up or down, as one undo step: a small amount gives a variation of the sound, 1 a new one. Left alone: parameters that pick one of a few things (switches and lists), and the ones that set how loud the device is or how much of it is heard (volume, level, gain, output, mix), so the level never jumps. With a seed the same call moves them the same way. Returns how many moved and the parameters as they now stand.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `amount` | `number` | no | How far a knob may move, as a part of its travel. Default 0.15. (≥ 0, ≤ 1) |
| `seed` | `number` | no | Give one to get the same moves again; left out, every call differs. (≥ 0, ≤ 4294967295) |

Result: `{ /** How many parameters moved. */ changed: number; parameters: Parameter[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/varyParameters` with arguments `strip`, `slot`, `amount`

Sends: `mixer.changed`

Example, A variation of the bells' synth:

```ts
await ms.mixer.varyParameters({ strip: "bells", slot: 0, amount: 0.2, seed: 7 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.varyParameters",
  "params": {
    "strip": "bells",
    "slot": 0,
    "amount": 0.2,
    "seed": 7
  }
}
```

```json
{
  "changed": 2,
  "parameters": [
    {
      "slot": 0,
      "id": "tone",
      "name": "Tone",
      "min": 0,
      "max": 1,
      "default": 0.25,
      "value": 0.25
    },
    {
      "slot": 0,
      "id": "release",
      "name": "Release",
      "min": 0.01,
      "max": 2,
      "default": 0.12,
      "value": 0.12,
      "unit": "s",
      "mid": 0.15
    }
  ]
}
```

### mixer.presets

List the presets of the sound module in a slot. Presets are named sets of parameter values for a Faust or WebAssembly module. A module brings its own in a NAME.presets.json file beside it, and people save more with mixer.savePreset. A slot that holds something else (a built-in, a plugin, an empty slot) has none, and canSave is false for it. Sorted by name; a saved preset hides a module's preset of the same name.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |

Result: `{ presets: Preset[]; /** Whether mixer.savePreset works for this slot. */ canSave: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, A built-in synth has no presets:

```ts
await ms.mixer.presets({ strip: "bells", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.presets",
  "params": {
    "strip": "bells",
    "slot": 0
  }
}
```

```json
{
  "presets": [],
  "canSave": false
}
```

Example, No such slot:

```ts
await ms.mixer.presets({ strip: "bells", slot: 99 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.presets",
  "params": {
    "strip": "bells",
    "slot": 99
  }
}
```

```json
// error 1001
```

### mixer.applyPreset

Set a slot's parameters from one of its presets. Every parameter the preset names is set, and every other parameter of the module goes back to where the module starts, so a preset always gives the same sound. Values the module does not have are skipped. The whole change is one undo step. Read the new values with mixer.parameters. It can be called straight after slots.set, while the module is still loading: the values are kept with the slot and are there when the module arrives (`set` then counts the values kept). With amount under 1 the knobs go only part of the way, which makes a sound between the one you have and the preset; set then counts every parameter that was placed.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `name` | `string` | yes | The preset's name, from mixer.presets. (1 to 80 characters) |
| `amount` | `number` | no | How far to go, 0 to 1. Left out or 1: the preset itself. Less: every knob moves that part of its travel from where it is towards the preset (0.5 is halfway between the two sounds), and switches and lists change over from a half up. (≥ 0, ≤ 1) |

Result: `{ name: string; source: "module" | "user"; /** How many of the preset's values the module took. */ set: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/applyPreset` with arguments `strip`, `slot`, `name`

Sends: `mixer.changed`

Example, An unknown preset is not found:

```ts
await ms.mixer.applyPreset({ strip: "bells", slot: 0, name: "Glass" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.applyPreset",
  "params": {
    "strip": "bells",
    "slot": 0,
    "name": "Glass"
  }
}
```

```json
// error 1001
```

### mixer.stepPreset

Move a slot to the next or the previous of its presets. Applies the preset after the one the sound is on (see `current` in mixer.presets), or the one before it with by -1, going round at the ends of the list. With the knobs somewhere of their own it starts at the first preset, or at the last with by -1. One undo step, like mixer.applyPreset. Made for a button on a controller or a key: stepping through the presets of a sound while it plays. A slot without presets is not found.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `by` | `number` | no | 1 or left out: the next preset. -1: the previous one. Larger numbers skip that many. (≥ -64, ≤ 64) |

Result: `{ name: string; source: "module" | "user"; /** How many of the preset's values the module took. */ set: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/stepPreset` with arguments `strip`, `slot`, `by`

Sends: `mixer.changed`

Example, A built-in synth has no presets to step through:

```ts
await ms.mixer.stepPreset({ strip: "bells", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.stepPreset",
  "params": {
    "strip": "bells",
    "slot": 0
  }
}
```

```json
// error 1001
```

### mixer.savePreset

Save a slot's parameter values as a preset. Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/MODULE/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; a module's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `name` | `string` | yes | What to call the preset. (1 to 80 characters) |

Result: `{ name: string; source: "user"; /** The file it was written to. */ path: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1006 Failed (A file operation failed; the message says why.)

OSC: not available.

Example, A built-in synth takes no presets:

```ts
await ms.mixer.savePreset({ strip: "bells", slot: 0, name: "Glass" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.savePreset",
  "params": {
    "strip": "bells",
    "slot": 0,
    "name": "Glass"
  }
}
```

```json
// error 1004
```

### mixer.removePreset

Remove a preset someone saved. Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with a module stay; if a saved preset was hiding one of those, the module's own shows again.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a bus id or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot: 0 (instrument) and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |
| `name` | `string` | yes | The preset's name, from mixer.presets. (1 to 80 characters) |

Result: `{ /** The name of the preset that was removed. */ removed: string; /** Where its file is now. */ movedTo: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, An unknown preset is not found:

```ts
await ms.mixer.removePreset({ strip: "bells", slot: 0, name: "Glass" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removePreset",
  "params": {
    "strip": "bells",
    "slot": 0,
    "name": "Glass"
  }
}
```

```json
// error 1001
```

### export.start

Render the project to audio files: the mix, and optionally stems and chosen groups. Rendering happens offline, in the background, faster than real time, while you keep playing. It renders a copy of the project as it is when you call. export.progress reports progress and the files when it is done. Only from programs on this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `folder` | `string` | yes | Where the files go; created if needed. (1 to 4096 characters) |
| `name` | `string` | no | File name for the mix, without extension. Default "mix". Stems are named after it and the track or group. (1 to 200 characters) |
| `format` | `ExportFormat` | no | Default wav24. (one of "wav16", "wav24", "wav32f", "flac16", "flac24") |
| `mix` | `boolean` | no | Write the mix outputs (mixer.setMixTarget, default out:1-2). Default true. |
| `stems` | `boolean` | no | Write one file per track and group, lined up with the mix. A group that is the only thing reaching the mix outputs is the mix, so it gets no stem. Default false. |
| `groups` | `GroupId[]` | no | Groups to bounce, one file each, with or without stems. (each 1 to 64 characters) |
| `startSeconds` | `number` | no | Where to start. Default 0. (≥ 0) |
| `endSeconds` | `number` | no | Where to stop. Default: the end of the last clip plus the tail. (≥ 0) |
| `tailSeconds` | `number` | no | Extra time after the last clip, for reverb and delay tails. Default 2. (≥ 0, ≤ 60) |
| `normalize` | `number` | no | Peak for the mix in dBFS, 0 or lower (-1 is usual). One gain is worked out from the mix and used for every file, so stems still add up to it; the result's gainDb says what it was. Leave out to write the levels as they are. (≥ -60, ≤ 0) |
| `loudness` | `number` | no | Integrated loudness for the mix in LUFS (-14 suits most streaming services, -16 podcasts, -23 broadcast). The mix is measured whole (ITU-R BS.1770) and one gain is used for every file, held back where it would lift the mix's highest sample over -1 dBFS, or over `normalize` when that is given too; the result's gainDb says what it was and lufs where the mix ended up. Leave out to write the levels as they are. (≥ -40, ≤ -5) |

Result: `ExportStatus`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `export.progress`

Example, Export the mix and stems:

```ts
await ms.export.start({ folder: "{tmp}/bounce", stems: true, endSeconds: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "export.start",
  "params": {
    "folder": "{tmp}/bounce",
    "stems": true,
    "endSeconds": 1
  }
}
```

```json
{
  "running": true,
  "finished": false,
  "progress": 0,
  "error": "",
  "files": [],
  "seconds": 1,
  "gainDb": 0,
  "lufs": null,
  "peakDb": null
}
```

### export.measure

Render the mix and say how loud it is, without writing a file. How loud is the song? The project is rendered offline, in the background, as `export.start` renders it, the mix is measured whole and nothing is kept: when it has finished, `export.get` (and the last `export.progress` event) has `lufs`, the integrated loudness, and `peakDb`, the highest sample, with no `files`. Streaming services play music at about -14 LUFS and turn louder songs down, so a mix far under that has room and one far over it gains nothing. `export.start` reports the same two numbers for the file it writes, and its `loudness` sets the level by them. One job at a time: refused while an export, a measurement or a listen for levels is running. `export.cancel` stops it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `startSeconds` | `number` | no | Where to start. Default 0. (≥ 0) |
| `endSeconds` | `number` | no | Where to stop. Default: the end of the last clip plus the tail. (≥ 0) |
| `tailSeconds` | `number` | no | Extra time after the last clip, for reverb and delay tails. Default 2. (≥ 0, ≤ 60) |

Result: `ExportStatus`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `export.progress`

Example, Measure the first second:

```ts
await ms.export.measure({ endSeconds: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "export.measure",
  "params": {
    "endSeconds": 1
  }
}
```

```json
{
  "running": true,
  "finished": false,
  "progress": 0,
  "error": "",
  "files": [],
  "seconds": 1,
  "gainDb": 0,
  "lufs": null,
  "peakDb": null
}
```

### export.get

Get the progress of the current or last export.

No parameters.

Result: `ExportStatus`

OSC: `/signalbox/export/get`

Example, No export yet:

```ts
await ms.export.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "export.get",
  "params": {}
}
```

```json
{
  "running": false,
  "finished": false,
  "progress": 0,
  "error": "",
  "files": [],
  "seconds": 0,
  "gainDb": 0,
  "lufs": null,
  "peakDb": null
}
```

### export.cancel

Stop the export that is running. Nothing is written.

No parameters.

Result: `ExportStatus`

OSC: `/signalbox/export/cancel`

Sends: `export.progress`

Example, Cancel a long export (after export.start):

```ts
await ms.export.cancel();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "export.cancel",
  "params": {}
}
```

```json
{
  "running": false,
  "finished": true,
  "progress": 0,
  "error": "cancelled",
  "files": [],
  "seconds": 600,
  "gainDb": 0,
  "lufs": null,
  "peakDb": null
}
```

### project.history

List the undo history. Every edit made through the app, the API or a script is a named step. Opening or starting a project empties the history.

No parameters.

Result: `History`

OSC: not available.

Example, One clip added (after clips.addMidi):

```ts
await ms.project.history();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.history",
  "params": {}
}
```

```json
{
  "undo": [
    "Add clip"
  ],
  "redo": []
}
```

### project.undo

Undo the last step, or several. Takes back the newest steps of the history. Returns the history afterwards with `done`, the number of steps undone (0 when there was nothing to undo).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `steps` | `number` | no | How many steps. More than there are does them all. (≥ 1, ≤ 200) |

Result: `History`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `project.changed`, `tracks.changed`, `clips.changed`

Example, Take back adding a clip (after clips.addMidi):

```ts
await ms.project.undo();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.undo",
  "params": {}
}
```

```json
{
  "undo": [],
  "redo": [
    "Add clip"
  ],
  "done": 1
}
```

### project.redo

Redo what was undone, one step or several. Returns the history afterwards with `done`, the number of steps redone. A new edit after an undo empties the redo list.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `steps` | `number` | no | How many steps. More than there are does them all. (≥ 1, ≤ 200) |

Result: `History`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `project.changed`, `tracks.changed`, `clips.changed`

Example, Bring back an undone clip (after clips.addMidi, project.undo):

```ts
await ms.project.redo();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.redo",
  "params": {}
}
```

```json
{
  "undo": [
    "Add clip"
  ],
  "redo": [],
  "done": 1
}
```

### project.insertTime

Open a gap in the whole arrangement: everything from a moment on moves later. Makes room for a new section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Automation holds its value across the gap, and a loop that the moment falls inside grows by the length.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `at` | `number` | yes | Where the gap opens. (≥ 0, ≤ 1000000) |
| `length` | `number` | yes | How long the gap is, in seconds. (> 0, ≤ 1000000) |

Result: `{ /** Where the edit starts, in seconds. */ from: number; /** How many seconds were put in, taken out or repeated. */ length: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Two seconds of room after the first second (after clips.addMidi):

```ts
await ms.project.insertTime({ at: 1, length: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.insertTime",
  "params": {
    "at": 1,
    "length": 2
  }
}
```

```json
{
  "from": 1,
  "length": 2
}
```

Example, A gap of no length (after clips.addMidi):

```ts
await ms.project.insertTime({ at: 1, length: 1e-7 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.insertTime",
  "params": {
    "at": 1,
    "length": 1e-7
  }
}
```

```json
// error 1004
```

### project.deleteTime

Cut a stretch of time out of the whole arrangement and close the gap. Removes a section. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step. Clips, points, chords and key changes inside the stretch go, and so do markers inside it, with the cues that start at them. The chord and key that held at the end of the stretch hold from the cut on. A loop that lay inside the stretch is switched off.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `number` | yes | Where the stretch starts. (≥ 0, ≤ 1000000) |
| `to` | `number` | yes | Where it ends. After from. (≥ 0, ≤ 1000000) |

Result: `{ /** Where the edit starts, in seconds. */ from: number; /** How many seconds were put in, taken out or repeated. */ length: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Take out the second second (after clips.addMidi):

```ts
await ms.project.deleteTime({ from: 1, to: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.deleteTime",
  "params": {
    "from": 1,
    "to": 2
  }
}
```

```json
{
  "from": 1,
  "length": 1
}
```

Example, An end before the start (after clips.addMidi):

```ts
await ms.project.deleteTime({ from: 2, to: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.deleteTime",
  "params": {
    "from": 2,
    "to": 1
  }
}
```

```json
// error 1004
```

### project.duplicateTime

Repeat a stretch of time right after itself, on every track. Plays a section twice. Everything after the stretch moves later by its length, then the stretch is copied into the room: clips (with ids of their own; linked clips stay linked), automation, signal points, chords and key changes. Markers are not copied, and a loop around the stretch stays on the original. Times are seconds from the start of the timeline, so tracks on different clocks move together. A clip that an edge of the edit falls inside is cut there first. What moves: clips on every track, automation on every track and group, markers, the points and cues of signal tracks that do not loop, chords, key changes and the loop. Tempo and meter changes stay where they are, so with tempo changes after the edit a clip counted in beats can last a different time than before. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `number` | yes | Where the stretch starts. (≥ 0, ≤ 1000000) |
| `to` | `number` | yes | Where it ends. After from. (≥ 0, ≤ 1000000) |

Result: `{ /** Where the edit starts, in seconds. */ from: number; /** How many seconds were put in, taken out or repeated. */ length: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The first two seconds twice (after clips.addMidi):

```ts
await ms.project.duplicateTime({ from: 0, to: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.duplicateTime",
  "params": {
    "from": 0,
    "to": 2
  }
}
```

```json
{
  "from": 0,
  "length": 2
}
```

Example, An end before the start (after clips.addMidi):

```ts
await ms.project.duplicateTime({ from: 2, to: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.duplicateTime",
  "params": {
    "from": 2,
    "to": 1
  }
}
```

```json
// error 1004
```

### project.transpose

Move the whole song to another key. Every clock's key, key changes and chords move by `semitones`, and so do the notes of every MIDI clip on the tracks that play pitches: MIDI tracks with no drum rack in their slots. Name `tracks` to choose the tracks yourself. A pattern clip written in steps of the key (`s1 s3 s5`) follows the key; any other pattern clip becomes plain notes. A note that would leave the 128 MIDI notes stays where it is. Audio clips do not change. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `semitones` | `number` | yes | How far to move, up (positive) or down. Not 0. (≥ -24, ≤ 24) |
| `tracks` | `TrackId[]` | no | Move the notes on these tracks only. Default: every MIDI track without a drum rack. (each 1 to 64 characters) |

Result: `{ semitones: number; /** How many clips changed. */ clips: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Up a whole tone (after clips.addMidi):

```ts
await ms.project.transpose({ semitones: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.transpose",
  "params": {
    "semitones": 2
  }
}
```

```json
{
  "semitones": 2,
  "clips": 1
}
```

Example, Nowhere is refused:

```ts
await ms.project.transpose({ semitones: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.transpose",
  "params": {
    "semitones": 0
  }
}
```

```json
// error 1004
```

### project.humanize

Loosen the timing and velocities of every part, so a sketch sounds less like a machine. Parts written from the chords or drawn on the grid start exactly on time at the same few velocities. This moves the start of every note in every MIDI clip up to `timing` quarters early or late and its velocity up to `velocity` up or down, by chance, as `clips.humanize` does for one clip. Each clip gets its own chances, so parts written alike do not stay locked together; the same `seed` on the same song gives the same result. Linked clips share their notes, so one of each link is changed and the others follow; clips written as a pattern stay as written; audio clips do not change. Name `tracks` to loosen only some. One undo step; with no notes to change it returns zeros and takes none.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `timing` | `number` | no | The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm. (≥ 0, ≤ 0.25) |
| `velocity` | `number` | no | The furthest a velocity moves, either way. (≥ 0, ≤ 0.5) |
| `seed` | `number` | no | A number that fixes the chance: the same seed on the same notes gives the same result. (≥ 0, ≤ 4294967295) |
| `tracks` | `TrackId[]` | no | Loosen the clips on these tracks only. Default: every track. (each 1 to 64 characters) |

Result: `{ /** How many clips changed. */ clips: number; /** How many notes changed. */ notes: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Every part a little looser (after clips.addMidi):

```ts
await ms.project.humanize();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.humanize",
  "params": {}
}
```

```json
{
  "clips": 1,
  "notes": 4
}
```

Example, No change at all is refused:

```ts
await ms.project.humanize({ timing: 0, velocity: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.humanize",
  "params": {
    "timing": 0,
    "velocity": 0
  }
}
```

```json
// error 1004
```

### project.swing

Give every MIDI track the same swing, or make the whole song straight again. Swing only sounds right when the parts agree on it. This sets the swing of every MIDI and trigger track at once, as `tracks.update {swing, swingGrid}` does for one: every second step of `grid` quarters (0.5 eighths, 0.25 sixteenths) plays `swing` of a step late. 0 is straight, a third is triplet swing, 0.75 the most. Swing changes how the notes play, not the notes, so it can be changed or taken off again at any time. Name `tracks` to set only some (of any kind). One undo step; `tracks` in the result is how many changed, and when all were there already it is 0 and no undo step is taken.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `swing` | `number` | yes | How late every second step plays, as a share of a step. 0 is straight. (≥ 0, ≤ 0.75) |
| `grid` | `0.5 \| 0.25` | no | The step, in quarters: 0.5 for eighths, 0.25 for sixteenths. (one of 0.5, 0.25) |
| `tracks` | `TrackId[]` | no | Set the swing on these tracks only. Default: every MIDI and trigger track. (each 1 to 64 characters) |

Result: `{ swing: number; grid: number; /** How many tracks changed. */ tracks: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `track.changed`

Example, A light swing on every track:

```ts
await ms.project.swing({ swing: 0.25 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.swing",
  "params": {
    "swing": 0.25
  }
}
```

```json
{
  "swing": 0.25,
  "grid": 0.5,
  "tracks": 2
}
```

Example, An unknown track is refused:

```ts
await ms.project.swing({ swing: 0.25, grid: 0.25, tracks: ["nope"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.swing",
  "params": {
    "swing": 0.25,
    "grid": 0.25,
    "tracks": [
      "nope"
    ]
  }
}
```

```json
// error 1004
```

### project.get

Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `document` | `boolean` | no | True to include the full project document (the same JSON as project.json on disk). Default false. |

Result: `ProjectState`

OSC: not available.

Example, Read the project:

```ts
await ms.project.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.get",
  "params": {}
}
```

```json
{
  "path": "",
  "dirty": false,
  "sampleRate": 48000
}
```

### project.describe

Describe the whole project in a few lines of text. The first call for a script or an agent that has just connected and needs to know what it is looking at. `text` says, in plain lines: each clock with its tempo, meter and key; each track with its id, kind, instrument, effects and how many clips it holds; the song's sections on the first clock with their bars, chords and the tracks that play in each (as `markers.outline` gives them); and how long the song is. The numbers beside it are the counts and the length, for a quick check without reading the text. Read-only; it never changes anything. For the details behind a line use `tracks.get`, `clocks.get`, `markers.outline` and `clocks.chordNumerals`.

No parameters.

Result: `{ text: string; clocks: number; tracks: number; clips: number; /** Sections on the first clock. */ sections: number; /** The song's length in bars of the first clock; 0 with no clips. */ bars: number; seconds: number; }`

OSC: not available.

Example, A short song with one clip (after clocks.writeChords, clips.addMidi, markers.add, markers.add):

```ts
await ms.project.describe();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.describe",
  "params": {}
}
```

```json
{
  "bars": 4,
  "clips": 1,
  "clocks": 2,
  "seconds": 8,
  "sections": 2,
  "text": "Clock a: 120 BPM, 4/4, no key, 4 chords.\nClock b: 90 BPM, 7/8, no key.\nTracks:\n- drums (drums, midi, clock a): Click; 1 clip.\n- bells (bells, midi, clock b): Basic synth; 0 clips.\nSections on clock a:\nVerse: bars 1 to 2. C Am | F G. drums.\nChorus: bars 3 to 4. G | G. drums.\nThe song is 4 bars long (8 seconds).",
  "tracks": 2
}
```

### project.review

List what stands out in the project: silent parts, missing key or chords, notes outside the key. A second pair of ears for a script or an agent between edits. Each finding has a `kind`, a line of `text`, the ids it is about and the `method` that usually deals with it (null when there is none): `noInstrument` (a track has notes and nothing in its first slot), `mutedTrack` (a muted track holds clips), `emptyTracks` (tracks without clips beside tracks with them), `sameSound` (three or more tracks with notes still play the instrument every new track starts with; `tracks` names them and `tracks.instrumentsByName` gives each one that fits its name), `noKey` and `noChords` (a clock's pitched parts play and it has no key, or no chord, written), `outOfKey` (a pitched track spends a fifth or more of its notes' time outside the clock's key; `percent` says how much; not reported on clocks with key changes), `noBass` and `lowClash` (on a clock with three or more pitched parts, none of them plays mostly below C3, or two or more do; `tracks` names the ones that crowd the low end and `clips.foldNotes` moves one up), `noTune` (a clock with chords and three or more pitched parts has no part above the bass that moves one note at a time, and no audio clip that might be the singer; `clips.fromChords` with the part `melody` sketches one), `flatDynamics` (a track's sixteen or more notes, outside clips written as a pattern, all have one velocity; `clips.humanize` or `clips.setVelocities` gives them life), `noSections` (eight bars or more and no marker; `markers.fromClips` finds the sections where the tracks change and `markers.writeForm` writes them from text), `emptySection` (nothing plays in a section that is not the last) and `sameThroughout` (three or more sections with the same two or more tracks playing in each), which `markers.arrangeByName` deals with when a section is called Intro, Verse, Bridge, Outro or the like, and `markers.breakDown` section by section otherwise. `noFills` names a drum `track` that plays straight into two or more sections with no fill before any of them (no short clip ending on a marker, no beat with a fill written in); `markers.fillBefore` writes them. `abruptEnd` says a song of eight bars or more stops with two or more tracks playing to the last moment and nothing closing it (no clip named Ending, no fade to silence, no tempo change); `clips.addEnding` writes a held last chord, `markers.fadeOutEnding` a repeat that fades and `clocks.slowEnding` slows into the end. `abruptStart` says a song of sixteen bars or more with two or more sections opens with every part it has, three or more, and its first section is not called an intro; `markers.addIntro` puts the opening bars before it with the drums and the bass resting. `sameVerses` names the `marker` of a later section called Verse whose pitched parts play note for note what the first Verse plays; `markers.varyByName` turns its chords and sets the verses and the last chorus apart. `sameChords` names the `marker` of the first section called Chorus (or Refrain, or Hook) when it has, bar for bar, the chords of the first Verse and those chords move; `markers.setChords` gives that section a progression of its own and moves its parts onto it. `noBridge` says a song in a key has two or more sections called Verse and two or more called Chorus (or Refrain, or Hook) and none called a bridge, middle, break, solo, interlude or instrumental; it names the `marker` of the last chorus, and `markers.addBridge` puts a bridge before it. `evenSections` says three or more sections play equally hard although their names tell a verse or an intro from a chorus; `markers.dynamicsByName` sets them by name. `evenFaders` and `allCentre` say the mix has not been started: four or more tracks have clips and every fader is at one level, or every pan is in the middle; `tracks.roughLevels` and `tracks.spreadPans` give a first balance and a first stereo picture. `mixOver` says the mix went over full scale the last time it played: the mix meter's highest true peak since its reset (`peak`, dBTP, as `mixer.loudness` reports it) is above 0, so an export would clip; `tracks.levelByListening` sets the faders with room at the top, and `mixer.resetMeters` or a new project clears the reading. It is the one finding that depends on the song having been played. `beatOffMeter` names a drum `track` and the first `clip` on it that plays a stock beat counted another way than its bar (a beat in four in a bar of 6/8 or 3/4, the Waltz in a bar of four), which happens when a clock's meter is changed under a song; `clips.setPattern` writes a beat that fits (Waltz for 3/4, Five four for 5/4, Six eight for 6/8, Seven eight for 7/8, Slow blues for 12/8). `text` is the findings as a list, or "Nothing stands out.". They are things to look at, not errors: a blues is out of its key on purpose. Read-only; it never changes anything. See `project.describe` for what the project holds.

No parameters.

Result: `{ findings: Array<{ kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "sameSound" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "mixOver" | "beatOffMeter"; text: string; /** The method that usually deals with it. */ method: string | null; track?: TrackId; tracks?: TrackId[]; clock?: ClockId; marker?: string | null; percent?: number; /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */ peak?: number; /** The clip a finding is about (`beatOffMeter`). */ clip?: string; }>; text: string; }`

OSC: not available.

Example, Notes on a clock without key or chords (after clips.addMidi):

```ts
await ms.project.review();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.review",
  "params": {}
}
```

```json
{
  "findings": [
    {
      "kind": "emptyTracks",
      "method": "tracks.removeEmpty",
      "text": "bells has no clips.",
      "tracks": [
        "bells"
      ]
    },
    {
      "clock": "a",
      "kind": "noKey",
      "method": "clocks.keyFromParts",
      "text": "Clock a has no key, so the tools that follow the key have nothing to go by."
    },
    {
      "clock": "a",
      "kind": "noChords",
      "method": "clocks.chordsFromParts",
      "text": "Clock a has no chords written, though its parts play notes."
    }
  ],
  "text": "- bells has no clips.\n- Clock a has no key, so the tools that follow the key have nothing to go by.\n- Clock a has no chords written, though its parts play notes."
}
```

### project.finish

Give a sketched song its finishing touches in one step. Does what `project.review` would send a script to do, for the findings that have one plain answer, as a single undo step ("Finishing touches"). In this order, and each only when it is still to do: three or more parts that still play the instrument a new track starts with (`sameSound`) get instruments by their tracks' names (`tracks.instrumentsByName`, step `sounds`); when three or more tracks have clips and no track has an effect yet, the tracks whose names ask for one get a first effect chain (`tracks.effectsByName`, step `effects`); the verses and the last chorus are set apart (`markers.varyByName`); when the drums play straight into every section (`noFills`) a fill is written before each section and a crash where the drums start one (`markers.fillBefore`, `markers.crash`); a song that just stops (`abruptEnd`) gets a held last chord of two bars (`clips.addEnding`); the sections are levelled by their names (`markers.dynamicsByName`); and a mix nobody has started gets a first stereo picture and a first balance (`allCentre`: `tracks.spreadPans`; `evenFaders`: `tracks.roughLevels`). `steps` lists what was done, each with the method it stands for and a `count` (changes, clips, notes or tracks, as that method counts them); it is empty, and no undo step is taken, when there was nothing to do, so a second call changes nothing. `findings` and `text` are the review afterwards: what is left is for a person to decide (a tune to write, an empty track, notes that are all hit equally hard). It goes by names, notes and settings, not by listening. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `listen` | `boolean` | no | Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false. |

Result: `{ /** What was done, in order. */ steps: Array<{ step: "sounds" | "effects" | "setApart" | "fills" | "crashes" | "ending" | "dynamics" | "pans" | "levels"; /** The method that does this step on its own. */ method: string; /** How much it changed, as that method counts. */ count: number; }>; findings: Array<{ kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "sameSound" | "mixOver" | "beatOffMeter"; text: string; /** The method that usually deals with it. */ method: string | null; track?: TrackId; tracks?: TrackId[]; clock?: ClockId; marker?: string | null; percent?: number; /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */ peak?: number; /** The clip a finding is about (`beatOffMeter`). */ clip?: string; }>; text: string; /** A listen for the levels was started (`listen`): ask `tracks.listening` until it has finished. */ listening: boolean; }`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `track.changed`

Example, A song sketched from a chart gets fills, an ending, levels and a first mix (after project.new, clocks.setKey, clocks.writeChart, clips.partsFromChords, markers.arrangeByName):

```ts
await ms.project.finish();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.finish",
  "params": {}
}
```

```json
{
  "findings": [
    {
      "kind": "emptyTracks",
      "method": "tracks.removeEmpty",
      "text": "Vocal has no clips.",
      "tracks": [
        "t6"
      ]
    },
    {
      "clock": "A",
      "kind": "noTune",
      "method": "clips.fromChords",
      "text": "No part on clock A carries a tune: the parts above the bass play chords or long notes."
    },
    {
      "kind": "noBridge",
      "marker": "m5",
      "method": "markers.addBridge",
      "text": "The song has 2 verses and 2 choruses and no bridge, break or solo between them."
    }
  ],
  "listening": false,
  "steps": [
    {
      "count": 7,
      "method": "markers.varyByName",
      "step": "setApart"
    },
    {
      "count": 4,
      "method": "markers.fillBefore",
      "step": "fills"
    },
    {
      "count": 4,
      "method": "markers.crash",
      "step": "crashes"
    },
    {
      "count": 5,
      "method": "clips.addEnding",
      "step": "ending"
    },
    {
      "count": 337,
      "method": "markers.dynamicsByName",
      "step": "dynamics"
    },
    {
      "count": 2,
      "method": "tracks.spreadPans",
      "step": "pans"
    },
    {
      "count": 4,
      "method": "tracks.roughLevels",
      "step": "levels"
    }
  ],
  "text": "- Vocal has no clips.\n- No part on clock A carries a tune: the parts above the bass play chords or long notes.\n- The song has 2 verses and 2 choruses and no bridge, break or solo between them."
}
```

### project.fromChart

Sketch a whole song from a chord chart, on the tracks that are there. One call from a chart to something to listen to, as a single undo step ("Song from a chart"). The chart is written from the start of the clock with a marker for each section it names (`clocks.writeChart`: rows of chords, four bars to a line or with bar lines, and lines such as `Verse:` between them); every track gets a part from the chords, picked by the track's name, the drum track a beat (`clips.partsFromChords`); the parts sit out by section name, so the intro and the verses are thinner than the choruses (`markers.arrangeByName`); and the song gets its finishing touches (`project.finish`). `markers` are the sections, `parts` says which part each track got, `steps` what the finishing touches did, and `findings` and `text` are the review of the result: what is left is for a person, as a rule the tune. A first line such as `A Minor, 90 BPM, 3/4` (what `clocks.chordChart` writes at the top) sets the clock's key, tempo and meter as part of the same step, each only when the line gives it; without one, set the tempo and the key first (`clocks.setKey`; a chart written in Roman numerals needs a key). It is for a project whose tracks are still empty, such as a template just opened: refused when a track on the clock already has a clip, when no track there holds MIDI, or when the chart cannot be read. With `listen` the last step, the levels, is done by ear when it is needed: the other steps are made first, then `tracks.levelByListening` starts and `listening` is true; its faders arrive when the render ends, as an undo step of their own ("Levels by listening"), so `findings` may still name `evenFaders` until then. Without it, or while an export or another listen runs, the levels are the rough ones by name. With `band` an empty project needs no tracks of its own: when fewer than three tracks on the clock hold MIDI, Drums, Bass, Piano, Strings and Lead are added first (see the parameter) and `added` names them; undoing the song takes them away again. A chart whose first line gives no key, on a clock that has none, gets the key its chords point to (`clocks.keyFromChords`) before the parts are written.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `text` | `string` | yes | The chart, a row or a section name per line. A first line with the key, the tempo in BPM and the meter is honoured. (1 to 20000 characters) |
| `clock` | `ClockId` | no | The clock whose chords to write. Default: the first clock. (1 to 64 characters) |
| `listen` | `boolean` | no | Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false. |
| `band` | `boolean` | no | Bring the players too: when fewer than three tracks on the clock hold MIDI clips, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already) and given instruments by name (`tracks.instrumentsByName`) and, where a name asks for one, a first effect chain (`tracks.effectsByName`; `effects` lists them), all inside the same undo step. With three or more such tracks nothing is added. Default false. |
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | The feel of the sketch: the beat, what the chord player does and how the bass moves (`clips.partsFromChords` takes the same). Left out, it is the style the chart's meter asks for: `waltz` when its first line says 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, and `rock` for any other meter or none (the result's `style` says which). `rock` is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three (the Waltz beat, the chord on beats two and three, the root on one): a chart whose first line names no meter is read in 3/4, which the clock is set to. `sixeight` is the same for 6/8: the Six eight beat, the chord rolled in eighths and the root on one; `twelveeight` (the Slow blues beat) is the same for 12/8, `fivefour` (the Five four beat, chords short on every beat) for 5/4 and `seveneight` (the Seven eight beat, the chord rolled in eighths) for 7/8. With `swing` and `shuffle` the pitched tracks also get swung eighths (`project.swing`, a third of the way), since those beats already play them that way. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |

Result: `{ clock: ClockId; /** The markers made for the named sections, in order. Empty when the chart names none. */ markers: Marker[]; /** The part each track got. */ parts: Array<{ track: TrackId; part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats"; }>; /** The quarter of the clock where the chart ends. */ end: number; /** What was done, in order. */ steps: Array<{ step: "sounds" | "effects" | "setApart" | "fills" | "crashes" | "ending" | "dynamics" | "pans" | "levels"; /** The method that does this step on its own. */ method: string; /** How much it changed, as that method counts. */ count: number; }>; findings: Array<{ kind: "noInstrument" | "mutedTrack" | "emptyTracks" | "noKey" | "noChords" | "outOfKey" | "noBass" | "lowClash" | "noTune" | "flatDynamics" | "noSections" | "emptySection" | "sameThroughout" | "noFills" | "abruptEnd" | "abruptStart" | "sameVerses" | "sameChords" | "noBridge" | "evenSections" | "evenFaders" | "allCentre" | "sameSound" | "mixOver" | "beatOffMeter"; text: string; /** The method that usually deals with it. */ method: string | null; track?: TrackId; tracks?: TrackId[]; clock?: ClockId; marker?: string | null; percent?: number; /** With `mixOver`: the mix's highest true peak since the meter was reset, dBTP. */ peak?: number; /** The clip a finding is about (`beatOffMeter`). */ clip?: string; }>; text: string; /** A listen for the levels was started (`listen`): ask `tracks.listening` until it has finished. */ listening: boolean; /** The tracks `band` added, in order. Empty without it. */ added?: TrackId[]; /** The added tracks that also got a first effect chain by their names (`tracks.effectsByName`): the rack preset and its slot. Empty without `band`, and in a build without Faust. */ effects?: { id: TrackId; preset: string; slot: number; }[]; /** The style the song was sketched in: the one given, or the one the chart's meter asked for. */ style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `track.changed`, `markers.changed`, `clocks.changed`

Example, The band template plays a song of six sections (after project.new, clocks.setKey):

```ts
await ms.project.fromChart({ text: "Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.fromChart",
  "params": {
    "text": "Intro:\nG | C\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nVerse:\nG | Em | C | D\nChorus:\nC | D | G | Em\nOutro:\nC | G"
  }
}
```

```json
{
  "added": [],
  "clock": "A",
  "effects": [],
  "end": 80,
  "findings": [
    {
      "kind": "emptyTracks",
      "method": "tracks.removeEmpty",
      "text": "Vocal has no clips.",
      "tracks": [
        "t6"
      ]
    },
    {
      "clock": "A",
      "kind": "noTune",
      "method": "clips.fromChords",
      "text": "No part on clock A carries a tune: the parts above the bass play chords or long notes."
    },
    {
      "kind": "noBridge",
      "marker": "m5",
      "method": "markers.addBridge",
      "text": "The song has 2 verses and 2 choruses and no bridge, break or solo between them."
    }
  ],
  "listening": false,
  "markers": [
    {
      "colour": 0,
      "end": null,
      "id": "m1",
      "name": "Intro",
      "seconds": 0
    },
    {
      "colour": 1,
      "end": null,
      "id": "m2",
      "name": "Verse",
      "seconds": 4.363636363636363
    },
    {
      "colour": 2,
      "end": null,
      "id": "m3",
      "name": "Chorus",
      "seconds": 13.090909090909092
    },
    {
      "colour": 1,
      "end": null,
      "id": "m4",
      "name": "Verse",
      "seconds": 21.818181818181817
    },
    {
      "colour": 2,
      "end": null,
      "id": "m5",
      "name": "Chorus",
      "seconds": 30.545454545454547
    },
    {
      "colour": 3,
      "end": null,
      "id": "m6",
      "name": "Outro",
      "seconds": 39.27272727272727
    }
  ],
  "parts": [
    {
      "part": "chords",
      "track": "t4"
    },
    {
      "part": "strum",
      "track": "t3"
    },
    {
      "part": "line",
      "track": "t5"
    },
    {
      "part": "bassFifths",
      "track": "t2"
    },
    {
      "part": "beat",
      "track": "t1"
    }
  ],
  "steps": [
    {
      "count": 7,
      "method": "markers.varyByName",
      "step": "setApart"
    },
    {
      "count": 4,
      "method": "markers.fillBefore",
      "step": "fills"
    },
    {
      "count": 4,
      "method": "markers.crash",
      "step": "crashes"
    },
    {
      "count": 5,
      "method": "clips.addEnding",
      "step": "ending"
    },
    {
      "count": 337,
      "method": "markers.dynamicsByName",
      "step": "dynamics"
    },
    {
      "count": 2,
      "method": "tracks.spreadPans",
      "step": "pans"
    },
    {
      "count": 4,
      "method": "tracks.roughLevels",
      "step": "levels"
    }
  ],
  "style": "rock",
  "text": "- Vocal has no clips.\n- No part on clock A carries a tune: the parts above the bass play chords or long notes.\n- The song has 2 verses and 2 choruses and no bridge, break or solo between them."
}
```

Example, A chart with no chords is refused (after project.new, clocks.setKey):

```ts
await ms.project.fromChart({ text: "Verse:" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.fromChart",
  "params": {
    "text": "Verse:"
  }
}
```

```json
// error 1004
```

### project.stockChart

A chord chart to start a song from, in a style and a key. For the blank page: a chart with a progression the style is known for, ready to hand to `project.fromChart` (with the same `style`, and `band: true` on a new project) or `clocks.writeChart`. The first line gives the key, a tempo that suits the style and the meter (4/4, 3/4 for `waltz`, 6/8 for `sixeight`, 12/8 for `twelveeight`, 5/4 for `fivefour`, 7/8 for `seveneight`); then come Intro (four bars), Verse, Chorus, Verse, Chorus (eight bars each) and a two-bar Outro on the home chord. With `bridge` an eight-bar Bridge (vi IV ii V, or VI VII iv V in a minor key) and a third Chorus come before the Outro, as the app's Sketch a song from scratch has it; the twelve-bar blues styles have no bridge. `rock` is I V vi IV with a chorus on IV I V V, `ballad` I vi IV V, `reggae` I IV I V, `bossa` and `swing` turn through seventh chords (I vi7 ii7 V7), `motown` is I vi IV V, `shuffle` is a twelve-bar blues on seventh chords (so its verses and choruses are twelve bars), and `disco`, `house`, `hiphop`, `funk`, `reggaeton` and `trap` are in a minor key. `waltz` is I vi IV V in 3/4. `sixeight` is I iii IV V in 6/8. `twelveeight` is a slow twelve-bar blues in 12/8. `fivefour` is a minor vamp in 5/4 (i v7 i v7). `seveneight` is I IV V IV in 7/8. Each style has three progressions: `variation` 0 (the default) is the one named here, 1 and 2 are others in the same key, tempo and meter, and a number past the last starts over. Nothing in the project changes: the call only returns text, to use as it is or to edit first. The app has this on the timeline's menu of a project without clips as Sketch a song from scratch, which writes the chart in the key the clock has (or the style's own) and sketches the song from it; asking for the same feel again (after an undo) brings the style's next progression.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | The style whose progression and tempo to use. Default `rock`. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |
| `root` | `number` | no | The key's first note, 0 (C) to 11 (B). Left out: C for a style in a major key, A for one in a minor key. (≥ 0, ≤ 11) |
| `variation` | `number` | no | Which of the style's progressions, counted from 0. Past the last (`variations` in the result) it wraps. (≥ 0) |
| `bridge` | `boolean` | no | Add a Bridge and a third Chorus before the Outro; a twelve-bar blues (shuffle, twelveeight) gets a Solo over the verse's bars in the bridge's place. Default false. |

Result: `{ style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"; /** The chart: a first line with key, tempo and meter, then a section name or a row of four bars per line. */ text: string; /** The progression given, counted from 0. */ variation: number; /** How many progressions the style has. */ variations: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, A bossa nova in D:

```ts
await ms.project.stockChart({ style: "bossa", root: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.stockChart",
  "params": {
    "style": "bossa",
    "root": 2
  }
}
```

```json
{
  "style": "bossa",
  "text": "D Major, 132 BPM, 4/4\nIntro:\nDmaj7 | Bm7 | Em7 | A7\nVerse:\nDmaj7 | Bm7 | Em7 | A7\nDmaj7 | Bm7 | Em7 | A7\nChorus:\nGmaj7 | F#m7 | Em7 | A7\nGmaj7 | F#m7 | Em7 | A7\nVerse:\nDmaj7 | Bm7 | Em7 | A7\nDmaj7 | Bm7 | Em7 | A7\nChorus:\nGmaj7 | F#m7 | Em7 | A7\nGmaj7 | F#m7 | Em7 | A7\nOutro:\nDmaj7 | Dmaj7\n",
  "variation": 0,
  "variations": 3
}
```

### project.styles

The song styles, with what each one plays. Lists the styles that `project.fromChart`, `clips.partsFromChords`, `project.restyle`, `project.stockChart` and `markers.addBridge` take, in the order of the app's menus. Each row names the stock drum beat the style plays (`beat`), the part the chord player gets (`chords`) and the bass (`bass`), whether its eighths swing, how many beats its bar has (`beats`: 3 only fits a clock in 3/4, 5 only 5/4, 6 only 6/8, 7 only 7/8, 12 only 12/8, and 4 fits any other bar), and what the style's stock chart starts with: the tempo (`bpm`), the meter and whether it is in a minor key, with the number of progressions `project.stockChart` has for it (`charts`). Nothing in the project is read or changed.

No parameters.

Result: `{ styles: Array<{ id: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"; /** The stock drum beat's name. */ beat: string; /** The part the chord player gets, as `clips.fromChords` names it. */ chords: string; /** The bass part, as `clips.fromChords` names it. */ bass: string; swung: boolean; beats: 3 | 4 | 5 | 6 | 7 | 12; /** The tempo of the style's stock chart. */ bpm: number; /** The meter of the style's stock chart, like `4/4`. */ meter: string; /** The stock chart is in a minor key. */ minor: boolean; /** How many progressions `project.stockChart` has for the style. */ charts: number; }>; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, The styles:

```ts
await ms.project.styles();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.styles",
  "params": {}
}
```

```json
{
  "styles": [
    {
      "bass": "bassFifths",
      "beat": "Backbeat",
      "beats": 4,
      "bpm": 120,
      "charts": 3,
      "chords": "chords",
      "id": "rock",
      "meter": "4/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Half-time",
      "beats": 4,
      "bpm": 72,
      "charts": 3,
      "chords": "chords",
      "id": "ballad",
      "meter": "4/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bassOctaves",
      "beat": "Disco",
      "beats": 4,
      "bpm": 118,
      "charts": 3,
      "chords": "offbeat",
      "id": "disco",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "One drop",
      "beats": 4,
      "bpm": 76,
      "charts": 3,
      "chords": "offbeat",
      "id": "reggae",
      "meter": "4/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bassFifths",
      "beat": "Bossa nova",
      "beats": 4,
      "bpm": 132,
      "charts": 3,
      "chords": "stabs",
      "id": "bossa",
      "meter": "4/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bassWalk",
      "beat": "Ride swing",
      "beats": 4,
      "bpm": 140,
      "charts": 3,
      "chords": "stabs",
      "id": "swing",
      "meter": "4/4",
      "minor": false,
      "swung": true
    },
    {
      "bass": "bassOctaves",
      "beat": "Four on the floor",
      "beats": 4,
      "bpm": 124,
      "charts": 3,
      "chords": "offbeat",
      "id": "house",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Boom bap",
      "beats": 4,
      "bpm": 90,
      "charts": 3,
      "chords": "chords",
      "id": "hiphop",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bassWalk",
      "beat": "Shuffle",
      "beats": 4,
      "bpm": 100,
      "charts": 3,
      "chords": "stabs",
      "id": "shuffle",
      "meter": "4/4",
      "minor": false,
      "swung": true
    },
    {
      "bass": "bassFifths",
      "beat": "Motown",
      "beats": 4,
      "bpm": 112,
      "charts": 3,
      "chords": "stabs",
      "id": "motown",
      "meter": "4/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bassOctaves",
      "beat": "Funk",
      "beats": 4,
      "bpm": 104,
      "charts": 3,
      "chords": "stabs",
      "id": "funk",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Dembow",
      "beats": 4,
      "bpm": 92,
      "charts": 3,
      "chords": "offbeat",
      "id": "reggaeton",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Trap",
      "beats": 4,
      "bpm": 140,
      "charts": 3,
      "chords": "chords",
      "id": "trap",
      "meter": "4/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Waltz",
      "beats": 3,
      "bpm": 96,
      "charts": 3,
      "chords": "afterbeats",
      "id": "waltz",
      "meter": "3/4",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Six eight",
      "beats": 6,
      "bpm": 84,
      "charts": 3,
      "chords": "arpeggio",
      "id": "sixeight",
      "meter": "6/8",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Slow blues",
      "beats": 12,
      "bpm": 90,
      "charts": 3,
      "chords": "arpeggio",
      "id": "twelveeight",
      "meter": "12/8",
      "minor": false,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Five four",
      "beats": 5,
      "bpm": 152,
      "charts": 3,
      "chords": "stabs",
      "id": "fivefour",
      "meter": "5/4",
      "minor": true,
      "swung": false
    },
    {
      "bass": "bass",
      "beat": "Seven eight",
      "beats": 7,
      "bpm": 126,
      "charts": 3,
      "chords": "arpeggio",
      "id": "seveneight",
      "meter": "7/8",
      "minor": false,
      "swung": false
    }
  ]
}
```

### project.restyle

Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand. A song sketched as a rock song can be heard as a swing tune or a bossa nova without starting over. On the clock's tracks, every drum clip named for a stock beat a style uses (Backbeat, Half-time, Disco, One drop, Bossa nova, Ride swing, Four on the floor, Boom bap, Shuffle, Motown, Funk, Dembow, Trap and the beats of the styles in three, 6/8 and 12/8) gets the new style's beat, every clip named Chords gets the style's chord part and every clip named Bass line its bass, each from the chords under it and in its own place, so the sections, the rests and the clips' lengths stay as they are. A drum clip that was thinned to its kick and snare, or had its hats moved to the ride, is thinned or moved the same way again. Everything else is left: the tune, a strum, an arpeggio, fills, crashes, and pitched clips that are looped, linked or written as a pattern. Notes changed by hand in a clip named Chords or Bass line are replaced, and so are their dynamics (`markers.dynamicsByName` puts those back). Going to `swing` or `shuffle` gives the clock's pitched MIDI tracks that play straight swung eighths, a third of the way; leaving them for a straight style straightens the tracks swung that way (those tracks then send `track.changed` as well). With `tempo` the clock also takes the tempo the style's stock chart has (72 for a ballad, 140 for a trap beat; `project.styles` lists them), when the clock keeps one tempo of its own: a clock with tempo changes, a link or an outside sync keeps its tempo. The result then has `bpm`, the clock's tempo after the call, and `clocks.changed` is sent when it moved. One undo step ("Song style"), the tempo with it. `was` is the style the drums played before (null when no drum clip was named for a style's beat). Refused when the clock has no chords, when the style's meter is not the song's (`waltz` is for 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, the rest for any other meter), when the song already plays in that style, or when it has nothing a style decides. The app has this on the timeline's menu as Play the song as.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | yes | The style to play the song in, as on `clips.partsFromChords`. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |
| `clock` | `ClockId` | no | The clock whose song to change. Default: the first clock. (1 to 64 characters) |
| `tempo` | `boolean` | no | Also set the clock to the tempo of the style's stock chart. Default false. |

Result: `{ clock: ClockId; /** The style the song plays in now. */ style: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"; /** The style the drums played before, or null. */ was: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | null; /** The clips written again, with the part each now plays. */ clips: Array<{ track: TrackId; part: "beat" | "chords" | "offbeat" | "stabs" | "bass" | "bassFifths" | "bassOctaves" | "bassWalk" | "afterbeats"; clip: ClipId; }>; /** With `tempo`: the clock's tempo after the call. */ bpm?: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The same song as a disco track (after clocks.writeChords, clips.partsFromChords):

```ts
await ms.project.restyle({ style: "disco" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.restyle",
  "params": {
    "style": "disco"
  }
}
```

```json
{
  "clips": [
    {
      "clip": "c1",
      "part": "beat",
      "track": "drums"
    }
  ],
  "clock": "a",
  "style": "disco",
  "was": "rock"
}
```

Example, A song with nothing a style decides (after clocks.writeChords):

```ts
await ms.project.restyle({ style: "swing" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.restyle",
  "params": {
    "style": "swing"
  }
}
```

```json
// error 1004
```

### project.new

Start a new project: empty, or from a template. With no template: one clock, one audio track, one MIDI track. With `template`, a copy of that template (see project.templates); the new project is unsaved, so the template itself is never changed. Unsaved changes in the current project are lost.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `template` | `string` | no | A template's id from project.templates. Leave out for an empty project. (1 to 200 characters) |

Result: `ProjectState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1006 Failed (A file operation failed; the message says why.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `project.changed`, `tracks.changed`

Example, New project:

```ts
await ms.project.new();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.new",
  "params": {}
}
```

```json
{
  "path": "",
  "dirty": false,
  "sampleRate": 48000
}
```

Example, From the song starter:

```ts
await ms.project.new({ template: "song-starter" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.new",
  "params": {
    "template": "song-starter"
  }
}
```

```json
{
  "path": "",
  "dirty": false,
  "sampleRate": 48000
}
```

Example, An unknown template is not found:

```ts
await ms.project.new({ template: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.new",
  "params": {
    "template": "nope"
  }
}
```

```json
// error 1001
```

### project.templates

List the project templates. The built-in templates first, then the person's own by name. A person's template with a built-in's id stands in for it.

No parameters.

Result: `{ templates: Template[]; }`

OSC: not available.

Example, The built-in templates:

```ts
await ms.project.templates();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.templates",
  "params": {}
}
```

```json
{
  "templates": [
    {
      "id": "ambient",
      "name": "Ambient",
      "description": "Glass, air, a felt piano, chimes, weather and a drone, all feeding a long shimmer, at 72 BPM.",
      "builtin": true
    },
    {
      "id": "band",
      "name": "Band",
      "description": "Drums, bass guitar, electric guitar, piano and organ, a vocal track and a shared room, at 110 BPM.",
      "builtin": true
    },
    {
      "id": "demo",
      "name": "Demo song",
      "description": "A short finished lo-fi tune to play, pull apart and change: sixteen bars at 80 BPM.",
      "builtin": true
    },
    {
      "id": "electronic",
      "name": "Electronic",
      "description": "Drums, an 808 bass, a pluck with echoes, a pad, a lead and a riser, with a limiter on the way out, at 126 BPM.",
      "builtin": true
    },
    {
      "id": "lo-fi",
      "name": "Lo-fi",
      "description": "Dusty drums, upright bass, electric piano on tape, kalimba and nylon guitar, with vinyl on the way out, at 80 BPM.",
      "builtin": true
    },
    {
      "id": "orchestra",
      "name": "Orchestra sketch",
      "description": "Strings, a solo cello, pizzicato, flute, clarinet, horns, harp and timpani in one hall, at 96 BPM.",
      "builtin": true
    },
    {
      "id": "recording-session",
      "name": "Recording session",
      "description": "Four audio tracks, the metronome on and a one-bar count-in.",
      "builtin": true
    },
    {
      "id": "song-starter",
      "name": "Song starter",
      "description": "Drums, bass, keys and two audio tracks at 120 BPM.",
      "builtin": true
    }
  ]
}
```

### project.saveTemplate

Save the open project as a template. Writes a copy of the project, audio included, into the templates folder (~/.signalbox/templates). The open project stays the project it was: its folder and its unsaved state do not change. Only from programs on this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `name` | `string` | yes | The template's name. Letters, digits, spaces, - and _ are kept; anything else becomes _. (1 to 100 characters) |
| `replace` | `boolean` | no | Overwrite a template of the same name. |

Result: `Template`

Errors: 1006 Failed (A file operation failed; the message says why.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Example, Keep this setup:

```ts
await ms.project.saveTemplate({ name: "My band" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.saveTemplate",
  "params": {
    "name": "My band"
  }
}
```

```json
{
  "id": "My band",
  "name": "My band",
  "builtin": false
}
```

### project.save

Save the project to a folder on this computer. Only from programs on this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `folder` | `string` | yes | The project folder; created if needed. Holds project.json and an audio folder. (1 to 4096 characters) |

Result: `ProjectState`

Errors: 1006 Failed (A file operation failed; the message says why.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `project.changed`

Example, Save to a folder:

```ts
await ms.project.save({ folder: "{tmp}/my-song" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.save",
  "params": {
    "folder": "{tmp}/my-song"
  }
}
```

```json
{
  "path": "{tmp}/my-song",
  "dirty": false,
  "sampleRate": 48000
}
```

Example, A folder that cannot be written is refused:

```ts
await ms.project.save({ folder: "/proc/signalbox-cannot-write-here" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.save",
  "params": {
    "folder": "/proc/signalbox-cannot-write-here"
  }
}
```

```json
// error 1006
```

### project.open

Open a project folder, a project.json or a scene file from this computer. Only from programs on this computer. Unsaved changes in the current project are lost.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | yes | The folder or file. (1 to 4096 characters) |

Result: `ProjectState`

Errors: 1006 Failed (A file operation failed; the message says why.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `project.changed`, `tracks.changed`

Example, Open a saved project (after project.save):

```ts
await ms.project.open({ path: "{tmp}/my-song" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.open",
  "params": {
    "path": "{tmp}/my-song"
  }
}
```

```json
{
  "path": "{tmp}/my-song",
  "dirty": false,
  "sampleRate": 48000
}
```

Example, A missing project is refused:

```ts
await ms.project.open({ path: "/no/such/project" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.open",
  "params": {
    "path": "/no/such/project"
  }
}
```

```json
// error 1006
```

### theme.list

List the themes there are and which one is in use. Built-in themes first, then the user's themes folder (~/.signalbox/themes), then themes that extensions ship.

No parameters.

Result: `{ themes: ThemeSummary[]; active: ThemeId; }`

OSC: `/signalbox/theme/list`

Example, The built-in themes:

```ts
await ms.theme.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.list",
  "params": {}
}
```

```json
{
  "active": "dark",
  "themes": [
    {
      "id": "dark",
      "name": "Dark",
      "source": "built-in",
      "active": true,
      "dark": true
    },
    {
      "id": "flare",
      "name": "Flare",
      "source": "built-in",
      "active": false,
      "dark": true
    },
    {
      "id": "light",
      "name": "Light",
      "source": "built-in",
      "active": false,
      "dark": false
    }
  ]
}
```

### theme.get

Get a theme with every token filled in (the one in use when no id is given).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `ThemeId` | no | The theme; default the one in use. (1 to 200 characters) |

Result: `Theme`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/theme/get` with arguments `id`

Example, The light theme's accent colour:

```ts
await ms.theme.get({ id: "light" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.get",
  "params": {
    "id": "light"
  }
}
```

```json
{
  "id": "light",
  "name": "Light",
  "source": "built-in",
  "dark": false,
  "description": "Light panels for bright rooms.",
  "colors": {
    "accent": "#1f7ae0ff"
  },
  "fonts": {
    "family": ""
  },
  "metrics": {
    "radius": 4
  }
}
```

Example, An unknown theme is not found:

```ts
await ms.theme.get({ id: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.get",
  "params": {
    "id": "nope"
  }
}
```

```json
// error 1001
```

### theme.set

Switch to a theme. The app redraws at once and remembers the choice.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `ThemeId` | yes | The theme. (1 to 200 characters) |

Result: `Theme`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/theme/set` with arguments `id`

Sends: `theme.changed`

Example, Switch to the light theme:

```ts
await ms.theme.set({ id: "light" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.set",
  "params": {
    "id": "light"
  }
}
```

```json
{
  "id": "light",
  "name": "Light",
  "source": "built-in",
  "dark": false,
  "colors": {},
  "fonts": {},
  "metrics": {}
}
```

### theme.save

Save a theme to the user's themes folder, replacing one with the same id. The theme lists only the tokens it changes; the rest come from its base. Built-in and extension themes cannot be replaced: save under another id.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `theme` | `ThemeFile` | yes | The theme, as in a theme file. |
| `activate` | `boolean` | no | Also switch to it. |

Result: `Theme`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.)

OSC: not available.

Sends: `theme.changed`

Example, A dark theme with an orange accent:

```ts
await ms.theme.save({ theme: {id: "ember", name: "Ember", colors: {accent: "#ff7a1a", controlFill: "#ff7a1a"}}, activate: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.save",
  "params": {
    "theme": {
      "id": "ember",
      "name": "Ember",
      "colors": {
        "accent": "#ff7a1a",
        "controlFill": "#ff7a1a"
      }
    },
    "activate": true
  }
}
```

```json
{
  "id": "ember",
  "name": "Ember",
  "source": "user",
  "dark": true,
  "colors": {
    "accent": "#ff7a1aff",
    "panel": "#1f2125ff"
  },
  "fonts": {},
  "metrics": {}
}
```

Example, Unknown tokens are refused:

```ts
await ms.theme.save({ theme: {id: "oops", colors: {acent: "#ff0000"}} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.save",
  "params": {
    "theme": {
      "id": "oops",
      "colors": {
        "acent": "#ff0000"
      }
    }
  }
}
```

```json
// error 1004
```

### theme.remove

Remove a theme from the user's themes folder.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `ThemeId` | yes | The theme. (1 to 200 characters) |

Result: `{ removed: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/theme/remove` with arguments `id`

Sends: `theme.changed`

Example, Remove a saved theme (after theme.save):

```ts
await ms.theme.remove({ id: "ember" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.remove",
  "params": {
    "id": "ember"
  }
}
```

```json
{
  "removed": true
}
```

Example, Built-in themes stay:

```ts
await ms.theme.remove({ id: "dark" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.remove",
  "params": {
    "id": "dark"
  }
}
```

```json
// error 1004
```

### theme.tokens

List every token a theme can set, with its default and what it colours or sizes.

No parameters.

Result: `{ tokens: Array<{ group: "colors" | "fonts" | "metrics"; name: string; default: string | number; description: string; }>; }`

OSC: `/signalbox/theme/tokens`

Example, The first token:

```ts
await ms.theme.tokens();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.tokens",
  "params": {}
}
```

```json
{
  "tokens": [
    {
      "group": "colors",
      "name": "window",
      "default": "#16171a",
      "description": "Window background behind everything"
    }
  ]
}
```

### theme.check

Check a theme without saving it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `theme` | `Record<string, unknown>` | yes | The theme, as in a theme file. |

Result: `{ ok: boolean; problems: string[]; }`

OSC: not available.

Example, A misspelt token:

```ts
await ms.theme.check({ theme: {id: "oops", colors: {acent: "#ff0000"}} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "theme.check",
  "params": {
    "theme": {
      "id": "oops",
      "colors": {
        "acent": "#ff0000"
      }
    }
  }
}
```

```json
{
  "ok": false,
  "problems": [
    "Unknown token colors.acent (see theme.tokens)"
  ]
}
```

### layout.list

List the window layouts there are and which one is in use. Built-in layouts first, then the user's layouts folder (~/.signalbox/layouts), then layouts that extensions ship. modified is true when the layout in use has been changed since it was picked.

No parameters.

Result: `{ layouts: LayoutSummary[]; active: LayoutId; modified: boolean; }`

OSC: `/signalbox/layout/list`

Example, The built-in layouts:

```ts
await ms.layout.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.list",
  "params": {}
}
```

```json
{
  "active": "default",
  "modified": false,
  "layouts": [
    {
      "id": "compact",
      "name": "Compact tracks",
      "description": "",
      "source": "built-in"
    }
  ]
}
```

### layout.get

Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `LayoutId` | no | The layout; default the one in use. (1 to 200 characters) |

Result: `Layout`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/layout/get` with arguments `id`

Example, Where the mixer starts:

```ts
await ms.layout.get({ id: "default" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.get",
  "params": {
    "id": "default"
  }
}
```

```json
{
  "id": "default",
  "regions": {
    "bottom": {
      "views": [
        "mix",
        "devices",
        "editor"
      ]
    }
  },
  "floating": [],
  "tracks": {
    "header": "left"
  }
}
```

Example, An unknown layout is not found:

```ts
await ms.layout.get({ id: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.get",
  "params": {
    "id": "nope"
  }
}
```

```json
// error 1001
```

### layout.set

Switch to a layout. The window rearranges at once and remembers it. Layouts don't change the project, so this works in show-safe mode too.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `LayoutId` | yes | The layout. (1 to 200 characters) |

Result: `Layout`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/layout/set` with arguments `id`

Sends: `layout.changed`

Example, Switch to tracks with their headers on the right:

```ts
await ms.layout.set({ id: "headers-right" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.set",
  "params": {
    "id": "headers-right"
  }
}
```

```json
{
  "id": "headers-right",
  "regions": {},
  "floating": [],
  "tracks": {
    "header": "right"
  }
}
```

### layout.save

Save a layout to the user's layouts folder, replacing one with the same id. Regions and track settings a layout leaves out get their defaults. Built-in and extension layouts cannot be replaced: save under another id.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `layout` | `Record<string, unknown>` | yes | The layout, as in a layout file. |
| `activate` | `boolean` | no | Also switch to it. |

Result: `Layout`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.)

OSC: not available.

Sends: `layout.changed`

Example, The mixer in the right rail:

```ts
await ms.layout.save({ layout: {id: "mix-right", name: "Mix on the right", regions: {right: {open: true, size: 520, views: ["mix"], active: "mix"}}}, activate: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.save",
  "params": {
    "layout": {
      "id": "mix-right",
      "name": "Mix on the right",
      "regions": {
        "right": {
          "open": true,
          "size": 520,
          "views": [
            "mix"
          ],
          "active": "mix"
        }
      }
    },
    "activate": true
  }
}
```

```json
{
  "id": "mix-right",
  "regions": {
    "right": {
      "views": [
        "mix"
      ]
    },
    "bottom": {
      "open": false
    }
  },
  "floating": [],
  "tracks": {
    "height": 72
  }
}
```

Example, Unknown regions are refused:

```ts
await ms.layout.save({ layout: {id: "oops", regions: {top: {}}} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.save",
  "params": {
    "layout": {
      "id": "oops",
      "regions": {
        "top": {}
      }
    }
  }
}
```

```json
// error 1004
```

### layout.remove

Remove a layout from the user's layouts folder.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `LayoutId` | yes | The layout. (1 to 200 characters) |

Result: `{ removed: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/layout/remove` with arguments `id`

Sends: `layout.changed`

Example, Remove a saved layout (after layout.save):

```ts
await ms.layout.remove({ id: "mine" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.remove",
  "params": {
    "id": "mine"
  }
}
```

```json
{
  "removed": true
}
```

Example, Built-in layouts stay:

```ts
await ms.layout.remove({ id: "default" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.remove",
  "params": {
    "id": "default"
  }
}
```

```json
// error 1004
```

### layout.check

Check a layout without saving it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `layout` | `Record<string, unknown>` | yes | The layout, as in a layout file. |

Result: `{ ok: boolean; problems: string[]; }`

OSC: not available.

Example, A header on the wrong side:

```ts
await ms.layout.check({ layout: {id: "oops", tracks: {header: "top"}} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "layout.check",
  "params": {
    "layout": {
      "id": "oops",
      "tracks": {
        "header": "top"
      }
    }
  }
}
```

```json
{
  "ok": false,
  "problems": [
    "tracks.header must be \"left\" or \"right\""
  ]
}
```

### extensions.list

List installed extensions and whether each is running.

No parameters.

Result: `{ extensions: Extension[]; }`

OSC: not available.

Example, List extensions:

```ts
await ms.extensions.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.list",
  "params": {}
}
```

```json
{
  "extensions": []
}
```

### extensions.install

Install an extension from a folder on this computer and start it. Signalbox keeps a reference to the folder (it does not copy it), checks the manifest, starts the extension in its own process with a token limited to the permissions the manifest asks for, and restarts it if it exits. Installing an id that is already installed replaces it. Only from programs on this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | yes | The extension's folder, holding signalbox-extension.json. (1 to 4096 characters) |

Result: `Extension`

Errors: 1008 Invalid extension (The folder has no valid signalbox-extension.json; the message says what is wrong.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `extensions.changed`

Example, Install the step sequencer:

```ts
await ms.extensions.install({ path: "{repo}/extensions/step-sequencer" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.install",
  "params": {
    "path": "{repo}/extensions/step-sequencer"
  }
}
```

```json
{
  "id": "org.signalbox.step-sequencer",
  "name": "Step sequencer",
  "version": "0.1.0",
  "description": "A 16-step drum and note sequencer with its own panel.",
  "path": "{repo}/extensions/step-sequencer",
  "enabled": true,
  "state": "running",
  "restarts": 0,
  "permissions": [
    "transport",
    "clocks",
    "tracks",
    "clips",
    "slots"
  ],
  "panel": "/extensions/org.signalbox.step-sequencer/",
  "views": [
    {
      "id": "org.signalbox.step-sequencer/pattern",
      "title": "Step sequencer",
      "region": "bottom",
      "url": "/extensions/org.signalbox.step-sequencer/index.html"
    }
  ],
  "error": ""
}
```

Example, A folder without a manifest is refused:

```ts
await ms.extensions.install({ path: "/no/such/extension" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.install",
  "params": {
    "path": "/no/such/extension"
  }
}
```

```json
// error 1008
```

### extensions.uninstall

Stop and forget an extension. Its folder is left alone.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `extension` | `ExtensionId` | yes | The extension's id. (3 to 128 characters) |

Result: `{ removed: ExtensionId; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `extensions.changed`

Example, Uninstall the step sequencer (after extensions.install):

```ts
await ms.extensions.uninstall({ extension: "org.signalbox.step-sequencer" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.uninstall",
  "params": {
    "extension": "org.signalbox.step-sequencer"
  }
}
```

```json
{
  "removed": "org.signalbox.step-sequencer"
}
```

### extensions.setEnabled

Start or stop an extension, and remember the choice.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `extension` | `ExtensionId` | yes | The extension's id. (3 to 128 characters) |
| `enabled` | `boolean` | yes | True to run it. |

Result: `Extension`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `extensions.changed`

Example, Disable the step sequencer (after extensions.install):

```ts
await ms.extensions.setEnabled({ extension: "org.signalbox.step-sequencer", enabled: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.setEnabled",
  "params": {
    "extension": "org.signalbox.step-sequencer",
    "enabled": false
  }
}
```

```json
{
  "id": "org.signalbox.step-sequencer",
  "name": "Step sequencer",
  "version": "0.1.0",
  "description": "A 16-step drum and note sequencer with its own panel.",
  "path": "{repo}/extensions/step-sequencer",
  "enabled": false,
  "state": "stopped",
  "restarts": 0,
  "permissions": [
    "transport",
    "clocks",
    "tracks",
    "clips",
    "slots"
  ],
  "panel": "/extensions/org.signalbox.step-sequencer/",
  "views": [
    {
      "id": "org.signalbox.step-sequencer/pattern",
      "title": "Step sequencer",
      "region": "bottom",
      "url": "/extensions/org.signalbox.step-sequencer/index.html"
    }
  ],
  "error": ""
}
```

### extensions.restart

Restart an extension's process, picking up changed files. Extensions are also restarted on their own when a file in their folder changes (hot reload), and when they exit unexpectedly (with a growing delay if they keep crashing).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `extension` | `ExtensionId` | yes | The extension's id. (3 to 128 characters) |

Result: `Extension`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Sends: `extensions.changed`

Example, Restart the step sequencer (after extensions.install):

```ts
await ms.extensions.restart({ extension: "org.signalbox.step-sequencer" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.restart",
  "params": {
    "extension": "org.signalbox.step-sequencer"
  }
}
```

```json
{
  "id": "org.signalbox.step-sequencer",
  "name": "Step sequencer",
  "version": "0.1.0",
  "description": "A 16-step drum and note sequencer with its own panel.",
  "path": "{repo}/extensions/step-sequencer",
  "enabled": true,
  "state": "running",
  "restarts": 0,
  "permissions": [
    "transport",
    "clocks",
    "tracks",
    "clips",
    "slots"
  ],
  "panel": "/extensions/org.signalbox.step-sequencer/",
  "views": [
    {
      "id": "org.signalbox.step-sequencer/pattern",
      "title": "Step sequencer",
      "region": "bottom",
      "url": "/extensions/org.signalbox.step-sequencer/index.html"
    }
  ],
  "error": ""
}
```

### extensions.grant

Allow the permissions an extension has asked for since it was installed. Installing an extension allows what its manifest asks for at that moment. When a later version of the manifest asks for more, the extra permissions wait in Extension.pendingPermissions and the extension keeps running with what it had; calls that need a waiting permission fail with 1009. This allows them (all that wait, or only the ones listed) and restarts the extension. A permission the manifest stops asking for is forgotten, so asking again later waits again. It is a person's decision: a call from an extension is refused with 1009, whatever permissions it has. Only from this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `extension` | `ExtensionId` | yes | The extension's id. (3 to 128 characters) |
| `permissions` | `Permission[]` | no | Which waiting permissions to allow. Left out: all of them. (each one of "transport", "clocks", "tracks", "clips", "slots", "mixer", "export", "project", "extensions", "signals", "show", "theme", "layout", "samples") |

Result: `Extension`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1009 Not permitted (This extension's manifest does not ask for the permission the method needs.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `extensions.changed`

Example, Nothing waiting: the extension is returned as it is (after extensions.install):

```ts
await ms.extensions.grant({ extension: "org.signalbox.step-sequencer" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.grant",
  "params": {
    "extension": "org.signalbox.step-sequencer"
  }
}
```

```json
{
  "id": "org.signalbox.step-sequencer",
  "name": "Step sequencer",
  "version": "0.1.0",
  "description": "A 16-step drum and note sequencer with its own panel.",
  "path": "{repo}/extensions/step-sequencer",
  "enabled": true,
  "state": "running",
  "restarts": 0,
  "permissions": [
    "transport",
    "clocks",
    "tracks",
    "clips",
    "slots"
  ],
  "panel": "/extensions/org.signalbox.step-sequencer/",
  "views": [
    {
      "id": "org.signalbox.step-sequencer/pattern",
      "title": "Step sequencer",
      "region": "bottom",
      "url": "/extensions/org.signalbox.step-sequencer/index.html"
    }
  ],
  "error": "",
  "pendingPermissions": []
}
```

Example, A permission it does not ask for (after extensions.install):

```ts
await ms.extensions.grant({ extension: "org.signalbox.step-sequencer", permissions: ["mixer"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.grant",
  "params": {
    "extension": "org.signalbox.step-sequencer",
    "permissions": [
      "mixer"
    ]
  }
}
```

```json
// error 1004
```

### extensions.logs

Read the last lines an extension printed, and Signalbox's notes about it. Signalbox keeps the last 500 lines for each installed extension (stdout, stderr and host notes such as started, reloaded or exited), oldest first, so you can see why an extension failed without having been subscribed to extensions.log at the time. The lines are kept in memory only and start empty when Signalbox starts.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `extension` | `ExtensionId` | yes | The extension's id. (3 to 128 characters) |
| `lines` | `number` | no | How many of the most recent lines to return (default 100). (≥ 1, ≤ 500) |

Result: `{ extension: ExtensionId; lines: ExtensionLogLine[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Why did the step sequencer stop? (after extensions.install):

```ts
await ms.extensions.logs({ extension: "org.signalbox.step-sequencer", lines: 20 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "extensions.logs",
  "params": {
    "extension": "org.signalbox.step-sequencer",
    "lines": 20
  }
}
```

```json
{
  "extension": "org.signalbox.step-sequencer",
  "lines": [
    {
      "stream": "host",
      "line": "started",
      "atMs": 1765310400000
    }
  ]
}
```

### events.subscribe

Start receiving events. Adds the named events to this connection's subscriptions. The server then sends a notification whose method is the event name each time the event happens. Over OSC this method is not available.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `events` | `EventName[]` | yes | Event names, from the Events section. (at least 1 item, each one of "transport.changed", "clocks.tick", "clocks.changed", "tracks.changed", "track.changed", "clips.changed", "slot.changed", "mixer.changed", "export.progress", "tracks.listening", "project.changed", "recording.finished", "session.error", "extensions.changed", "extensions.log", "ports.frame", "show.changed", "bus.message", "theme.changed", "layout.changed", "markers.changed", "performance.dropout", "samples.changed", "samples.fetchRequested", "cues.changed", "cues.state", "drums.pads") |

Result: `Subscriptions`

OSC: not available.

Example, Follow the clocks:

```ts
await ms.events.subscribe({ events: ["clocks.tick", "transport.changed"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "events.subscribe",
  "params": {
    "events": [
      "clocks.tick",
      "transport.changed"
    ]
  }
}
```

```json
{
  "events": [
    "clocks.tick",
    "transport.changed"
  ]
}
```

### events.unsubscribe

Stop receiving events.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `events` | `EventName[]` | yes | Event names to drop. (at least 1 item, each one of "transport.changed", "clocks.tick", "clocks.changed", "tracks.changed", "track.changed", "clips.changed", "slot.changed", "mixer.changed", "export.progress", "tracks.listening", "project.changed", "recording.finished", "session.error", "extensions.changed", "extensions.log", "ports.frame", "show.changed", "bus.message", "theme.changed", "layout.changed", "markers.changed", "performance.dropout", "samples.changed", "samples.fetchRequested", "cues.changed", "cues.state", "drums.pads") |

Result: `Subscriptions`

OSC: not available.

Example, Drop clock ticks:

```ts
await ms.events.unsubscribe({ events: ["clocks.tick"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "events.unsubscribe",
  "params": {
    "events": [
      "clocks.tick"
    ]
  }
}
```

```json
{
  "events": []
}
```

### sync.get

Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.

No parameters.

Result: `SyncState`

OSC: not available.

Example, Read the sync settings:

```ts
await ms.sync.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "sync.get",
  "params": {}
}
```

```json
{
  "midiClockOut": "",
  "midiClockIn": "",
  "link": "",
  "linkAvailable": false,
  "linkPeers": 0,
  "midiClockInBpm": 0,
  "timecodeFps": 0,
  "timecodeOffsetSeconds": 0,
  "timecodeIn": false,
  "ltcInput": 0,
  "timecodeInHeard": null,
  "timecodeInFps": 0
}
```

### sync.set

Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `midiClockOut` | `string` | no | Clock to send as MIDI clock. |
| `midiClockIn` | `string` | no | Clock to follow incoming MIDI clock. |
| `link` | `string` | no | Clock to follow Ableton Link. |
| `timecodeFps` | `0 \| 24 \| 25 \| 30` | no | Send MIDI timecode for the timeline at this many frames a second; 0 turns it off. (one of 0, 24, 25, 30) |
| `timecodeOffsetSeconds` | `number` | no | The time of day at the start of the timeline, in seconds (3600 for 01:00:00:00). (≥ 0, < 86400) |
| `timecodeIn` | `boolean` | no | Follow incoming MIDI timecode with the transport. |
| `ltcInput` | `number` | no | Follow timecode arriving as audio (LTC) on this hardware input, 1 for the first; 0 turns it off. (≥ 0, ≤ 64) |

Result: `SyncState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Send clock A as MIDI clock:

```ts
await ms.sync.set({ midiClockOut: "a" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "sync.set",
  "params": {
    "midiClockOut": "a"
  }
}
```

```json
{
  "midiClockOut": "a",
  "midiClockIn": "",
  "link": "",
  "linkAvailable": false,
  "linkPeers": 0,
  "midiClockInBpm": 0,
  "timecodeFps": 0,
  "timecodeOffsetSeconds": 0,
  "timecodeIn": false,
  "ltcInput": 0,
  "timecodeInHeard": null,
  "timecodeInFps": 0
}
```

Example, Send timecode at 25 frames a second, with the timeline starting at one hour:

```ts
await ms.sync.set({ timecodeFps: 25, timecodeOffsetSeconds: 3600 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "sync.set",
  "params": {
    "timecodeFps": 25,
    "timecodeOffsetSeconds": 3600
  }
}
```

```json
{
  "midiClockOut": "",
  "midiClockIn": "",
  "link": "",
  "linkAvailable": false,
  "linkPeers": 0,
  "midiClockInBpm": 0,
  "timecodeFps": 25,
  "timecodeOffsetSeconds": 3600,
  "timecodeIn": false,
  "ltcInput": 0,
  "timecodeInHeard": null,
  "timecodeInFps": 0
}
```

Example, Follow incoming MIDI timecode:

```ts
await ms.sync.set({ timecodeIn: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "sync.set",
  "params": {
    "timecodeIn": true
  }
}
```

```json
{
  "midiClockOut": "",
  "midiClockIn": "",
  "link": "",
  "linkAvailable": false,
  "linkPeers": 0,
  "midiClockInBpm": 0,
  "timecodeFps": 0,
  "timecodeOffsetSeconds": 0,
  "timecodeIn": true,
  "ltcInput": 0,
  "timecodeInHeard": null,
  "timecodeInFps": 0
}
```

Example, Follow timecode as audio (LTC) on the second input:

```ts
await ms.sync.set({ ltcInput: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "sync.set",
  "params": {
    "ltcInput": 2
  }
}
```

```json
{
  "midiClockOut": "",
  "midiClockIn": "",
  "link": "",
  "linkAvailable": false,
  "linkPeers": 0,
  "midiClockInBpm": 0,
  "timecodeFps": 0,
  "timecodeOffsetSeconds": 0,
  "timecodeIn": false,
  "ltcInput": 2,
  "timecodeInHeard": null,
  "timecodeInFps": 0
}
```

### clips.trim

Trim a clip to a new start and end. Positions are quarters on the track's clock. The sound stays where it was in time: trimming the front cuts it away instead of sliding it. A start moved earlier stops at the end of the clip before it on the lane. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `start` | `number` | yes | The new start, in quarters on the track's clock. (≥ 0) |
| `end` | `number` | yes | The new end, in quarters on the track's clock. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Keep the middle of a MIDI clip (after clips.addMidi):

```ts
await ms.clips.trim({ track: "bells", clip: "c1", start: 1, end: 3 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.trim",
  "params": {
    "track": "bells",
    "clip": "c1",
    "start": 1,
    "end": 3
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 1,
  "length": 2,
  "notes": [],
  "offset": 1
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.trim({ track: "bells", clip: "nope", start: 0, end: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.trim",
  "params": {
    "track": "bells",
    "clip": "nope",
    "start": 0,
    "end": 1
  }
}
```

```json
// error 1001
```

### clips.split

Split a clip in two. The left piece keeps the clip's id. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `at` | `number` | yes | Where to cut, in quarters on the track's clock. Must be inside the clip. (≥ 0) |

Result: `{ /** The pieces, left to right. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Cut a four-quarter clip in the middle (after clips.addMidi):

```ts
await ms.clips.split({ track: "bells", clip: "c1", at: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.split",
  "params": {
    "track": "bells",
    "clip": "c1",
    "at": 2
  }
}
```

```json
{
  "clips": [
    {
      "id": "c1",
      "type": "midi",
      "name": "",
      "start": 0,
      "length": 2,
      "notes": []
    },
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "start": 2,
      "length": 2,
      "notes": [],
      "offset": 2
    }
  ]
}
```

Example, A cut outside the clip is refused (after clips.addMidi):

```ts
await ms.clips.split({ track: "bells", clip: "c1", at: 9 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.split",
  "params": {
    "track": "bells",
    "clip": "c1",
    "at": 9
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.split({ track: "bells", clip: "nope", at: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.split",
  "params": {
    "track": "bells",
    "clip": "nope",
    "at": 1
  }
}
```

```json
// error 1001
```

### clips.arrange

Put clips of one track in a new order. The clips play in the order they are named, across the stretch they occupy now: the first starts where the earliest of them starts, each follows the one before, and the gaps between them stay where they were. Use it after `clips.slice` to rearrange a part bar by bar. The clips must be on one lane with no other clip of that lane among them. Automation does not move. One undo step; nothing is recorded when they are already in that order.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clips` | `ClipId[]` | yes | The clips, in the order they should play. (at least 2 items, each 1 to 64 characters) |

Result: `{ /** The clips as they are now, in the new order. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Swap two clips (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.arrange({ track: "bells", clips: ["c2", "c1"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.arrange",
  "params": {
    "track": "bells",
    "clips": [
      "c2",
      "c1"
    ]
  }
}
```

```json
{
  "clips": [
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "start": 0,
      "length": 2,
      "notes": []
    },
    {
      "id": "c1",
      "type": "midi",
      "name": "",
      "start": 2,
      "length": 4,
      "notes": []
    }
  ]
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.arrange({ track: "bells", clips: ["nope", "c1"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.arrange",
  "params": {
    "track": "bells",
    "clips": [
      "nope",
      "c1"
    ]
  }
}
```

```json
// error 1001
```

### clips.splitAt

Split clips at moments in time, across tracks. Cuts each clip at each time (seconds from the start of the timeline) that falls inside it, so clips on tracks with different clocks are cut at the same moment. Name the clips, or tracks to cut every clip on them. The left piece of each cut keeps the clip's id. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `at` | `number[]` | yes | Where to cut, in seconds from the start of the timeline. Times outside a clip leave it alone. (at least 1 item, each ≥ 0) |
| `clips` | `{ track: TrackId; clip: ClipId; }[]` | no | The clips to cut. |
| `tracks` | `TrackId[]` | no | Cut every clip on these tracks. (each 1 to 64 characters) |

Result: `{ /** The new right-hand pieces, one per cut. */ pieces: { track: TrackId; clip: ClipId; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Cut a track's clips at one second (after clips.addMidi):

```ts
await ms.clips.splitAt({ at: [1], tracks: ["bells"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.splitAt",
  "params": {
    "at": [
      1
    ],
    "tracks": [
      "bells"
    ]
  }
}
```

```json
{
  "pieces": [
    {
      "track": "bells",
      "clip": "c2"
    }
  ]
}
```

Example, Naming neither clips nor tracks is refused:

```ts
await ms.clips.splitAt({ at: [1] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.splitAt",
  "params": {
    "at": [
      1
    ]
  }
}
```

```json
// error 1004
```

### clips.crop

Crop clips to a stretch of time, across tracks. Trims each clip to the part of it between two times (seconds from the start of the timeline), so clips on tracks with different clocks are cropped to the same stretch. What is left stays where it was. A clip wholly outside the stretch, or wholly inside it, is left alone. Name the clips, or tracks to crop every clip on them. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `number` | yes | Where the stretch starts, in seconds from the start of the timeline. (≥ 0) |
| `to` | `number` | yes | Where it ends, in seconds. After `from`. (≥ 0) |
| `clips` | `{ track: TrackId; clip: ClipId; }[]` | no | The clips to crop. |
| `tracks` | `TrackId[]` | no | Crop every clip on these tracks. (each 1 to 64 characters) |

Result: `{ /** The clips that were trimmed, as they are now. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Keep the second beat of a one-bar clip (after clips.addMidi):

```ts
await ms.clips.crop({ from: 0.5, to: 1, tracks: ["drums"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.crop",
  "params": {
    "from": 0.5,
    "to": 1,
    "tracks": [
      "drums"
    ]
  }
}
```

```json
{
  "clips": [
    {
      "id": "c1",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 1,
      "length": 1,
      "notes": [],
      "offset": 1
    }
  ]
}
```

Example, Naming neither clips nor tracks is refused:

```ts
await ms.clips.crop({ from: 0, to: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.crop",
  "params": {
    "from": 0,
    "to": 1
  }
}
```

```json
// error 1004
```

### clips.clear

Empty a stretch of time on some tracks or on all of them, leaving a gap. Clips are cut at the edges of the stretch and the pieces inside are removed. Nothing moves, so what comes after stays in time: use it to drop the drums for two bars or to make a break. It is the opposite of `clips.crop`, and unlike `project.deleteTime` it closes no gap and leaves automation, markers and chords alone. With no `tracks`, every track is cleared. One undo step; nothing is recorded when the stretch is already empty.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `number` | yes | Where the stretch starts, in seconds from the start of the timeline. (≥ 0) |
| `to` | `number` | yes | Where it ends, in seconds. After `from`. (≥ 0) |
| `tracks` | `TrackId[]` | no | Clear these tracks only. Default: every track. (each 1 to 64 characters) |

Result: `{ /** How many clips or pieces of clips were removed. */ removed: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Take the second beat out of a one-bar clip (after clips.addMidi):

```ts
await ms.clips.clear({ from: 0.5, to: 1, tracks: ["drums"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.clear",
  "params": {
    "from": 0.5,
    "to": 1,
    "tracks": [
      "drums"
    ]
  }
}
```

```json
{
  "removed": 1
}
```

Example, An end before the start is refused:

```ts
await ms.clips.clear({ from: 2, to: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.clear",
  "params": {
    "from": 2,
    "to": 1
  }
}
```

```json
// error 1004
```

### clips.link

Link clips so they share their content. Linked MIDI clips hold one set of notes, controller points and loop length between them: an edit to any of them, by any method, is an edit to all, on any track. Each keeps its own place, length, offset, name and mute. Audio clips that play the same file link too: they share their gain and gain envelope, and each keeps its own trim, fades, speed and warp markers. A link holds MIDI clips or audio clips, not both. The first clip listed gives its content to the others. If one of the clips is already linked, the rest join its link. Copies and split pieces of a linked clip stay linked; an audio clip that is reversed leaves its link. Linked clips carry the same `link` id in `state.get`. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clips` | `{ track: TrackId; clip: ClipId; }[]` | yes | Two or more MIDI clips, or two or more audio clips of one file. The first one's content becomes everyone's. (at least 2 items) |

Result: `{ /** The id the linked clips now share. */ link: string; /** Every clip in the link, including ones that were in it before. */ clips: { track: TrackId; clip: ClipId; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Make the second clip a linked copy of the first (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.link({ clips: [{track: "bells", clip: "c1"}, {track: "bells", clip: "c2"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.link",
  "params": {
    "clips": [
      {
        "track": "bells",
        "clip": "c1"
      },
      {
        "track": "bells",
        "clip": "c2"
      }
    ]
  }
}
```

```json
{
  "link": "k1",
  "clips": [
    {
      "track": "bells",
      "clip": "c1"
    },
    {
      "track": "bells",
      "clip": "c2"
    }
  ]
}
```

Example, One clip is not enough (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.link({ clips: [{track: "bells", clip: "c1"}, {track: "bells", clip: "c1"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.link",
  "params": {
    "clips": [
      {
        "track": "bells",
        "clip": "c1"
      },
      {
        "track": "bells",
        "clip": "c1"
      }
    ]
  }
}
```

```json
// error 1004
```

### clips.unlink

Unlink clips so each keeps its own content. Each listed clip leaves its link with the notes (or, for an audio clip, the gain and envelope) it has now and is edited on its own from here on. When that leaves one clip in a link, it is unlinked too. Clips that are not linked are left alone. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clips` | `{ track: TrackId; clip: ClipId; }[]` | yes | The clips to unlink. (at least 1 item) |

Result: `{ /** How many of the listed clips were linked. */ unlinked: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Example, A clip that is not linked is left alone (after clips.addMidi):

```ts
await ms.clips.unlink({ clips: [{track: "bells", clip: "c1"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.unlink",
  "params": {
    "clips": [
      {
        "track": "bells",
        "clip": "c1"
      }
    ]
  }
}
```

```json
{
  "unlinked": 0
}
```

### clips.capture

Make a clip of what was just played, without having recorded it. Every MIDI track remembers what it heard while it was not recording: its MIDI input while it is monitored, and notes played with tracks.playNote. This makes a MIDI clip of the last phrase (everything since the last silence of ten seconds, locate, or start or stop of the transport) on one track, or on every track that heard something, and forgets it. Played while the transport ran, the notes land where they sounded and the clip starts on the bar line before them. Played with the transport stopped, the first note starts the clip at the bar the playhead is in and the rest follow at the clock's tempo. Controllers and each note's own expression (MPE) come along. The clip goes on a lane of its own where it would cover another. One undo step. Error 1004 when nothing was played.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | no | The track to capture on. Left out: every track that heard something. (1 to 64 characters) |

Result: `{ /** The clips made, one a track. */ clips: { track: TrackId; clip: ClipId; }[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/clips/capture`

Sends: `clips.changed`

Example, Keep the note just played (after tracks.playNote, tracks.playNote):

```ts
await ms.clips.capture({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.capture",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "clips": [
    {
      "track": "bells",
      "clip": "c1"
    }
  ]
}
```

Example, Nothing was played:

```ts
await ms.clips.capture();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.capture",
  "params": {}
}
```

```json
// error 1004
```

### clips.join

Join clips on a track into one. Makes one clip from the first start to the last end that sounds like the clips did. MIDI clips merge their notes and controllers as heard (windows, loops and cut notes applied). Audio clips are rendered, with their gain, envelopes and fades, to a new file; gaps become silence and overlaps mix. The clips must be of one type; muted takes are refused. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clips` | `ClipId[]` | yes | The clips to join, at least two. (at least 2 items, each 1 to 64 characters) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Join two MIDI clips with a gap between them (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.join({ track: "bells", clips: ["c1", "c2"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.join",
  "params": {
    "track": "bells",
    "clips": [
      "c1",
      "c2"
    ]
  }
}
```

```json
{
  "id": "c3",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 8,
  "notes": []
}
```

Example, An unknown clip is not found (after clips.addMidi):

```ts
await ms.clips.join({ track: "bells", clips: ["c1", "nope"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.join",
  "params": {
    "track": "bells",
    "clips": [
      "c1",
      "nope"
    ]
  }
}
```

```json
// error 1001
```

### clips.duplicate

Copy a clip to another place on its track. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `start` | `number` | yes | Where the copy starts, in quarters on the track's clock. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Copy a clip to quarter 8 (after clips.addMidi):

```ts
await ms.clips.duplicate({ track: "bells", clip: "c1", start: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.duplicate",
  "params": {
    "track": "bells",
    "clip": "c1",
    "start": 8
  }
}
```

```json
{
  "id": "c2",
  "type": "midi",
  "name": "",
  "start": 8,
  "length": 4,
  "notes": []
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.duplicate({ track: "bells", clip: "nope", start: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.duplicate",
  "params": {
    "track": "bells",
    "clip": "nope",
    "start": 0
  }
}
```

```json
// error 1001
```

### clips.repeat

Repeat a clip: copies one after another from its end, a number of them or up to a time. Puts copies of the clip on its track, the first starting where the clip ends and each next one where the last ends, like Duplicate after done several times. With `times`, that many copies; a clip already there is pushed along, as with any clip put on top of another. With `until` or `toEnd`, as many copies as it takes to reach that time (256 at most), the last one cut short to end there; the next clip on the clip's lane is a wall, and the copies stop at it. Give at most one of `times`, `until` and `toEnd`. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `times` | `number` | no | How many copies. 1 when `until` and `toEnd` are left out too. (≥ 1, ≤ 64) |
| `until` | `number` | no | Fill up to this time, in seconds from the timeline start. (≥ 0) |
| `toEnd` | `boolean` | no | Fill up to where the last clip of the project ends. |

Result: `{ /** The copies, in order. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Three more of a one-bar clip (after clips.addMidi):

```ts
await ms.clips.repeat({ track: "drums", clip: "c1", times: 3 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.repeat",
  "params": {
    "track": "drums",
    "clip": "c1",
    "times": 3
  }
}
```

```json
{
  "clips": [
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 4,
      "length": 4,
      "notes": []
    },
    {
      "id": "c3",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 8,
      "length": 4,
      "notes": []
    },
    {
      "id": "c4",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 12,
      "length": 4,
      "notes": []
    }
  ]
}
```

Example, Fill three and a half bars after a one-bar clip (after clips.addMidi):

```ts
await ms.clips.repeat({ track: "drums", clip: "c1", until: 9 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.repeat",
  "params": {
    "track": "drums",
    "clip": "c1",
    "until": 9
  }
}
```

```json
{
  "clips": [
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 4,
      "length": 4,
      "notes": []
    },
    {
      "id": "c3",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 8,
      "length": 4,
      "notes": []
    },
    {
      "id": "c4",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 12,
      "length": 4,
      "notes": []
    },
    {
      "id": "c5",
      "type": "midi",
      "name": "",
      "muted": false,
      "lane": 0,
      "start": 16,
      "length": 2,
      "notes": []
    }
  ]
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.repeat({ track: "drums", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.repeat",
  "params": {
    "track": "drums",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.setLoop

Loop the start of a clip's content. Content [0, loop) repeats for as long as the clip lasts. MIDI clips and audio clips that follow the tempo. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `loop` | `number` | yes | Loop length in quarters; 0 turns looping off. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Loop the first bar (after clips.addMidi):

```ts
await ms.clips.setLoop({ track: "bells", clip: "c1", loop: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setLoop",
  "params": {
    "track": "bells",
    "clip": "c1",
    "loop": 1
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 4,
  "notes": [],
  "loop": 1
}
```

Example, An audio clip at its own speed cannot loop (after clips.addAudio):

```ts
await ms.clips.setLoop({ track: "bells", clip: "c1", loop: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setLoop",
  "params": {
    "track": "bells",
    "clip": "c1",
    "loop": 1
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.setLoop({ track: "bells", clip: "nope", loop: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setLoop",
  "params": {
    "track": "bells",
    "clip": "nope",
    "loop": 1
  }
}
```

```json
// error 1001
```

### clips.setPattern

Write a MIDI clip as a text pattern. Turns a line of mini-notation, as live coders write it, into the clip's notes: `bd*2 [~ sn] hh*4`, `c4 e4 <g4 b4>`, `[c4,e4,g4] ~ c4'min7`, `bd(3,8) hh?`, `{bd sn hh}%4`. The text describes one cycle and its steps share the cycle equally. Words are drum names (bd, sn, hh, oh, cp, rim, lt, mt, ht, cr, rd, cb), note names (c4 is note 60; no octave means 4) note numbers, or steps of the clock's key (`s1 s3 s5`; `s1'` is the key's own chord on that step, `s5'7` its seventh; C major with no key). Patterns in steps are read again when the key changes. `~` is a rest, `[a b]` fits several steps into one, `a,b` plays together, `<a b>` takes turns each cycle, `a|b` takes one of them each cycle by chance (fixed when the text is read; eight cycles are written), `a*2` plays twice as fast, `a/2` half as fast, `a(3,8)` spreads 3 hits over 8 steps, `a?` plays half the time, `a^` is an accent and `a^0.4` a velocity, `a@3` lasts three steps, `a!3` repeats, `_` holds the step before. The clip's notes are replaced and it loops over as many cycles as the pattern needs to come round (at most 64). The clip keeps the text until its notes are edited another way. An empty pattern turns it back into an ordinary clip and keeps the notes. Runs when called, as an edit: nothing is evaluated while audio plays. Undoable. A pattern that cannot be read is error 1004 with `data.at`, the character it went wrong at.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `pattern` | `string` | yes | The pattern text; empty to make the clip an ordinary one again. (up to 2000 characters) |
| `cycle` | `number` | no | Quarters one cycle lasts. Left out: what the clip had before, or one bar of the track's clock. (> 0, ≤ 1024) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Kick and snare, turn about, over four quarters (after clips.addMidi):

```ts
await ms.clips.setPattern({ track: "bells", clip: "c1", pattern: "bd sn bd sn", cycle: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setPattern",
  "params": {
    "track": "bells",
    "clip": "c1",
    "pattern": "bd sn bd sn",
    "cycle": 4
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 4,
  "notes": [
    {
      "start": 0,
      "length": 1,
      "pitch": 36,
      "velocity": 0.8
    },
    {
      "start": 1,
      "length": 1,
      "pitch": 38,
      "velocity": 0.8
    },
    {
      "start": 2,
      "length": 1,
      "pitch": 36,
      "velocity": 0.8
    },
    {
      "start": 3,
      "length": 1,
      "pitch": 38,
      "velocity": 0.8
    }
  ],
  "loop": 4,
  "pattern": {
    "text": "bd sn bd sn",
    "cycle": 4
  }
}
```

Example, A pattern that cannot be read (after clips.addMidi):

```ts
await ms.clips.setPattern({ track: "bells", clip: "c1", pattern: "bd [sn" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setPattern",
  "params": {
    "track": "bells",
    "clip": "c1",
    "pattern": "bd [sn"
  }
}
```

```json
// error 1004
```

### clips.setFades

Set an audio clip's fade-in and fade-out. Equal-power fades, in seconds. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `fadeIn` | `number` | no | Fade-in in seconds. (≥ 0) |
| `fadeOut` | `number` | no | Fade-out in seconds. (≥ 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Fade a sample in and out (after clips.addAudio):

```ts
await ms.clips.setFades({ track: "bells", clip: "c1", fadeIn: 0.01, fadeOut: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setFades",
  "params": {
    "track": "bells",
    "clip": "c1",
    "fadeIn": 0.01,
    "fadeOut": 0.5
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "fadeIn": 0.01,
  "fadeOut": 0.5
}
```

Example, MIDI clips have no fades (after clips.addMidi):

```ts
await ms.clips.setFades({ track: "bells", clip: "c1", fadeIn: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setFades",
  "params": {
    "track": "bells",
    "clip": "c1",
    "fadeIn": 1
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.setFades({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setFades",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.crossfade

Crossfade an audio clip into the clip that follows it. For an audio clip that plays at its own speed, with another audio clip starting exactly where it ends on the same lane (the two halves of a split, for example). The clip plays `seconds` more of its source past its end while it fades out, and the next clip fades in over the same time, both equal power, so the level holds across the join. The length is shortened to the source left after the clip's end and to the next clip's length. 0 removes the crossfade. It goes away by itself when an edit parts the two clips. Clips that follow the tempo are refused for now. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The earlier clip's id. (1 to 64 characters) |
| `seconds` | `number` | no | Crossfade length in seconds. 0 removes it. (≥ 0, ≤ 60) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Smooth a cut (after clips.addAudio, clips.split):

```ts
await ms.clips.crossfade({ track: "bells", clip: "c1", seconds: 0.05 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.crossfade",
  "params": {
    "track": "bells",
    "clip": "c1",
    "seconds": 0.05
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "crossfade": 0.05
}
```

Example, Nothing follows the clip (after clips.addAudio):

```ts
await ms.clips.crossfade({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.crossfade",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clips.setWarp

Set an audio clip's warp markers. Replaces all of the clip's warp markers; an empty list removes them. Each marker pins a moment of the audio file to a content quarter, and the audio between two markers is stretched evenly, so a late hit can be pulled onto the beat without cutting the clip. Before the first marker and after the last the clip runs at its source tempo. A clip playing at its own speed starts following the tempo (sounding the same at today's tempo). Refused when two markers cross, lie outside the file, or stretch the audio by more than 8 times. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `markers` | `WarpMarker[]` | yes | The markers, in any order. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Play the first half second over a whole quarter (after clips.addAudio):

```ts
await ms.clips.setWarp({ track: "bells", clip: "c1", markers: [{quarter: 0, time: 0}, {quarter: 1, time: 0.25}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setWarp",
  "params": {
    "track": "bells",
    "clip": "c1",
    "markers": [
      {
        "quarter": 0,
        "time": 0
      },
      {
        "quarter": 1,
        "time": 0.25
      }
    ]
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "warp": [
    {
      "quarter": 0,
      "time": 0
    },
    {
      "quarter": 1,
      "time": 0.25
    }
  ]
}
```

Example, Markers cannot cross (after clips.addAudio):

```ts
await ms.clips.setWarp({ track: "bells", clip: "c1", markers: [{quarter: 0, time: 0.5}, {quarter: 1, time: 0.25}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setWarp",
  "params": {
    "track": "bells",
    "clip": "c1",
    "markers": [
      {
        "quarter": 0,
        "time": 0.5
      },
      {
        "quarter": 1,
        "time": 0.25
      }
    ]
  }
}
```

```json
// error 1004
```

### clips.warpToGrid

Quantize audio: pull the hits of an audio clip onto the grid. Finds where sounds start in the clip (as clips.transients does), puts a warp marker on each, and moves each toward the nearest grid line of the timeline. The clip's ends stay where they are. Replaces the clip's warp markers; a clip at its own speed starts following the tempo. Hits that would need an extreme stretch are left alone. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `grid` | `number` | no | Quarters between grid lines (0.25 = sixteenths). (> 0, ≤ 64) |
| `strength` | `number` | no | How far each hit moves toward its line, 0 to 1. (≥ 0, ≤ 1) |
| `sensitivity` | `number` | no | 0 finds only strong hits, 1 soft attacks too. (≥ 0, ≤ 1) |

Result: `{ /** How many hits moved. */ moved: number; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A single bell has no hits to move (after clips.addAudio):

```ts
await ms.clips.warpToGrid({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.warpToGrid",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.warpToGrid({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.warpToGrid",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.setGain

Set a clip's gain. Audio clips. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `gain` | `number` | yes | Linear gain, 0 to 8 (1 leaves the sound as it is). (≥ 0, ≤ 8) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Halve a sample's level (after clips.addAudio):

```ts
await ms.clips.setGain({ track: "bells", clip: "c1", gain: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setGain",
  "params": {
    "track": "bells",
    "clip": "c1",
    "gain": 0.5
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "gain": 0.5
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.setGain({ track: "bells", clip: "nope", gain: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setGain",
  "params": {
    "track": "bells",
    "clip": "nope",
    "gain": 1
  }
}
```

```json
// error 1001
```

### clips.setFollowTempo

Make an audio clip follow the track's tempo, or play at its own speed. Following the tempo time-stretches the sound (pitch stays). The clip then has a length, offset and loop in quarters like a MIDI clip. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `on` | `boolean` | yes | true to follow the tempo, false for the source's own speed. |
| `bpm` | `number` | no | The tempo the source was played at. Left out: the tempo at the clip now, so nothing changes until the tempo does. (> 0) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A sample recorded at 100 bpm (after clips.addAudio):

```ts
await ms.clips.setFollowTempo({ track: "bells", clip: "c1", on: true, bpm: 100 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setFollowTempo",
  "params": {
    "track": "bells",
    "clip": "c1",
    "on": true,
    "bpm": 100
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "followTempo": {
    "bpm": 100
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.setFollowTempo({ track: "bells", clip: "nope", on: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setFollowTempo",
  "params": {
    "track": "bells",
    "clip": "nope",
    "on": true
  }
}
```

```json
// error 1001
```

### clips.rename

Rename a clip. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `name` | `string` | yes | The new name. (up to 200 characters) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Name a clip (after clips.addMidi):

```ts
await ms.clips.rename({ track: "bells", clip: "c1", name: "Verse" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.rename",
  "params": {
    "track": "bells",
    "clip": "c1",
    "name": "Verse"
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "Verse",
  "start": 0,
  "length": 4,
  "notes": []
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.rename({ track: "bells", clip: "nope", name: "x" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.rename",
  "params": {
    "track": "bells",
    "clip": "nope",
    "name": "x"
  }
}
```

```json
// error 1001
```

### clips.setMuted

Mute or unmute a clip. A muted clip stays where it is but isn't heard, like an unused take. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `muted` | `boolean` | yes | True to silence the clip. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Mute a clip (after clips.addMidi):

```ts
await ms.clips.setMuted({ track: "bells", clip: "c1", muted: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setMuted",
  "params": {
    "track": "bells",
    "clip": "c1",
    "muted": true
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "muted": true,
  "lane": 0,
  "start": 0,
  "length": 4,
  "notes": []
}
```

### clips.setColour

Give a clip a colour of its own. A clip is drawn in its track's colour until it has one of its own: one of the theme's six, 0 to 5, the ones clocks, groups and markers use. -1 takes it away. Handy for marking sections or takes. Copies and pieces split from the clip keep it. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `colour` | `number` | yes | 0 to 5 for one of the theme's six colours, -1 for the track's colour again. (≥ -1, ≤ 5) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Colour a clip (after clips.addMidi):

```ts
await ms.clips.setColour({ track: "bells", clip: "c1", colour: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setColour",
  "params": {
    "track": "bells",
    "clip": "c1",
    "colour": 2
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "muted": false,
  "lane": 0,
  "colour": 2,
  "start": 0,
  "length": 4,
  "notes": []
}
```

### clips.setLane

Move a clip to another lane. Lanes are rows within one track, so takes can sit above each other. Muting decides what is heard. Clips on one lane never overlap: if the edit would make them, the clip that starts later moves later and the ones after it ripple along, in the same undo step. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `lane` | `number` | yes | 0 for the first lane. (≥ 0, ≤ 63) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Put a clip on the second lane (after clips.addMidi):

```ts
await ms.clips.setLane({ track: "bells", clip: "c1", lane: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setLane",
  "params": {
    "track": "bells",
    "clip": "c1",
    "lane": 1
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "muted": false,
  "lane": 1,
  "start": 0,
  "length": 4,
  "notes": []
}
```

### clips.comp

Choose which take is heard over a range (comping). Makes the clip the one heard from start to end. Other clips of the same type (audio or MIDI) that overlap the range are split at its edges and their pieces inside are muted; the chosen clip is split the same way and its piece inside is unmuted. Leave out start and end for the whole clip. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `start` | `number` | no | Quarters on the track's clock. Left out: the clip's start. (≥ 0) |
| `end` | `number` | no | Quarters on the track's clock. Left out: the clip's end. (≥ 0) |

Result: `{ /** The piece of the chosen clip now heard over the range. */ clip: Clip; /** Every clip on the track after the edit. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Use the second take for quarters 1 to 3 (after clips.addMidi, clips.addMidi):

```ts
await ms.clips.comp({ track: "bells", clip: "c2", start: 1, end: 3 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.comp",
  "params": {
    "track": "bells",
    "clip": "c2",
    "start": 1,
    "end": 3
  }
}
```

```json
{
  "clip": {
    "id": "c4",
    "type": "midi",
    "name": "",
    "muted": false,
    "lane": 0,
    "start": 1,
    "length": 2,
    "notes": [],
    "offset": 1
  },
  "clips": []
}
```

### clips.setEnvelope

Replace an audio clip's gain envelope. Points are placed by source time, so the shape stays on the sound when the clip is trimmed, split or stretched. An empty list makes the clip flat again. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `envelope` | `GainPoint[]` | yes | The new points, in any order. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Duck the tail of a sample (after clips.addAudio):

```ts
await ms.clips.setEnvelope({ track: "bells", clip: "c1", envelope: [{at: 0.5, gain: 1}, {at: 0, gain: 1}, {at: 1, gain: 0.25}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setEnvelope",
  "params": {
    "track": "bells",
    "clip": "c1",
    "envelope": [
      {
        "at": 0.5,
        "gain": 1
      },
      {
        "at": 0,
        "gain": 1
      },
      {
        "at": 1,
        "gain": 0.25
      }
    ]
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "envelope": [
    {
      "at": 0,
      "gain": 1
    },
    {
      "at": 0.5,
      "gain": 1
    },
    {
      "at": 1,
      "gain": 0.25
    }
  ]
}
```

Example, MIDI clips have no envelope (after clips.addMidi):

```ts
await ms.clips.setEnvelope({ track: "bells", clip: "c1", envelope: [] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setEnvelope",
  "params": {
    "track": "bells",
    "clip": "c1",
    "envelope": []
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.setEnvelope({ track: "bells", clip: "nope", envelope: [] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setEnvelope",
  "params": {
    "track": "bells",
    "clip": "nope",
    "envelope": []
  }
}
```

```json
// error 1001
```

### clips.reverse

Play an audio clip backwards. Writes a reversed copy of the source next to the project's audio and points the clip at it; the same stretch of sound plays in the same place, back to front. The envelope is mirrored with it. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Reverse a sample (after clips.addAudio):

```ts
await ms.clips.reverse({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.reverse",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "source": {
    "offset": 0,
    "frames": 76800,
    "length": 76800,
    "sampleRate": 48000,
    "channels": 2
  }
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.reverse({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.reverse",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.normalize

Set an audio clip's gain so its loudest moment reaches a level. Measures the loudest sample the clip plays (after its envelope) and sets the clip gain. The audio file is not changed. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `peak` | `number` | no | The level to reach, in dBFS. (≥ -60, ≤ 6) |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Normalize to -1 dBFS (after clips.addAudio):

```ts
await ms.clips.normalize({ track: "bells", clip: "c1", peak: -1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.normalize",
  "params": {
    "track": "bells",
    "clip": "c1",
    "peak": -1
  }
}
```

```json
{
  "id": "c1",
  "type": "audio",
  "name": "",
  "start": 0,
  "length": 0,
  "notes": [],
  "gain": 1
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.normalize({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.normalize",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.transients

Find where sounds start inside an audio clip. Drum hits, plucks and note attacks, as quarters on the track's clock, at least 50 ms apart. Nothing within 10 ms of the clip start is listed. Nothing changes; use clips.slice to cut there.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `sensitivity` | `number` | no | 0 finds only strong hits, 1 soft attacks too. (≥ 0, ≤ 1) |

Result: `{ /** Quarters on the track's clock, in order. */ transients: number[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, A single bell has no cut points after its start (after clips.addAudio):

```ts
await ms.clips.transients({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transients",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
{
  "transients": []
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.transients({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.transients",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.toMidi

Write the notes heard in an audio clip as a MIDI clip. Listens to an audio clip and adds a MIDI clip with what it hears, at the same place and of the same length. Mode melody follows one note at a time (a voice, a bass, a lead; about 40 Hz to 1500 Hz; chords are not understood). Mode expressive is melody that also gives each note the pitch movement heard inside it (vibrato, a scoop, drift) as the note's own bend, as an MPE controller would have played it, and joins two notes connected by a slide into one bent note. Mode drums turns each hit into a kick (note 36), snare (38) or closed hi-hat (42) by where its energy sits, an open hi-hat (46) or crash cymbal (49) when a bright hit rings on, or a low, mid or high tom (45, 47, 50) when it rings at a clear pitch. The notes go on toTrack, or on a new track when it is left out: a MIDI track for a melody (expressive too), a trigger track with the Drum Machine for drums. The audio clip stays as it is. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `mode` | `"melody" \| "expressive" \| "drums"` | no | melody (one note at a time), expressive (melody with each note's pitch movement as its own bend) or drums. (one of "melody", "expressive", "drums") |
| `toTrack` | `TrackId` | no | A track that holds notes, to put the clip on. Left out: a new track. (1 to 64 characters) |
| `sensitivity` | `number` | no | 0 keeps only clear, loud notes and strong hits; 1 takes quiet ones too. (≥ 0, ≤ 1) |

Result: `{ /** The track the MIDI clip is on. */ track: TrackId; clip: Clip; /** How many notes were written. */ notes: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `tracks.changed`

Example, Turn a bell sample into its note on a new track (after clips.addAudio):

```ts
await ms.clips.toMidi({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.toMidi",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
{
  "track": "t3",
  "clip": {
    "id": "c2",
    "type": "midi",
    "name": "bell-c4",
    "start": 0,
    "length": 2.4,
    "lane": 0,
    "muted": false,
    "notes": [
      {
        "start": 0,
        "length": 2.34375,
        "pitch": 60,
        "velocity": 1
      }
    ]
  },
  "notes": 1
}
```

Example, A MIDI clip has no audio to listen to (after clips.addMidi):

```ts
await ms.clips.toMidi({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.toMidi",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clips.toTracksByPitch

Put each pitch of a MIDI clip on a track of its own. For every pitch in the clip a copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track and the note (`Drums C1`), the highest pitch on top. Each gets a clip in the same place holding that pitch's notes as they are heard (loops unrolled). The clip itself stays where it is, so mute or remove it once the new tracks play. Use it to give the kick, the snare and the hats of one drum clip their own tracks and strips. Refused when the clip's notes are all of one pitch or of more than 16. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |

Result: `{ /** The new tracks, from the top: the highest pitch first. */ tracks: TrackId[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`, `clips.changed`

Example, A kick and a snare each get a track (after clips.addMidi):

```ts
await ms.clips.toTracksByPitch({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.toTracksByPitch",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "tracks": [
    "t4",
    "t3"
  ]
}
```

Example, One pitch is nothing to split (after clips.addMidi):

```ts
await ms.clips.toTracksByPitch({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.toTracksByPitch",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clips.callAndAnswer

Split a part into a call and an answer on two tracks. A copy of the clip's track is made right below it, with its sounds, settings and mix strip and without its clips, named after the track (`Lead answer`). The two then trade phrases of `bars` bars, counted from the clip's start: the clip keeps what it plays in the first, third and fifth phrase, and the new track gets a clip in the same place with the phrases between. Both hold the notes as they were heard (loops unrolled; a linked clip is unlinked and a clip written as a pattern becomes plain notes). Give the new track another instrument, an octave (`tracks.transpose`) or a place in the stereo field and one line becomes a conversation. Refused when `bars` is not 1, 2 or 4 or when one side would be left with no notes. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `bars` | `1 \| 2 \| 4` | no | How long each phrase is: 1 (the default), 2 or 4 bars. (one of 1, 2, 4) |

Result: `{ /** The new track, which plays the answers. */ track: TrackId; /** Its clip. */ clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`, `clips.changed`

Example, Two bars become a bar each (after clips.addMidi):

```ts
await ms.clips.callAndAnswer({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.callAndAnswer",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
{
  "clip": {
    "id": "c2",
    "lane": 0,
    "length": 8,
    "muted": false,
    "name": "drums answer",
    "notes": [
      {
        "length": 0.5,
        "pitch": 64,
        "start": 4,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 65,
        "start": 5,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 66,
        "start": 6,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 67,
        "start": 7,
        "velocity": 0.8
      }
    ],
    "start": 0,
    "type": "midi"
  },
  "track": "t3"
}
```

Example, One bar is nothing to trade (after clips.addMidi):

```ts
await ms.clips.callAndAnswer({ track: "drums", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.callAndAnswer",
  "params": {
    "track": "drums",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

### clips.fromLooper

Keep a Looper's loop as an audio clip. Writes what the built-in Looper in a track's slot holds to a WAV file in the project's audio folder and adds it as an audio clip: on toTrack, or on the looper's own track when that is an audio track, or else on a new audio track beside it. The clip starts at start, or at the bar line at or before the playhead, is as long as the loop and follows the tempo from the tempo it was looped at. The looper keeps its loop and goes on playing; stop or clear it yourself (its mode and clear parameters). Refused while the loop's first pass is still being recorded. One undo step. See docs/LOOPER.md.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | yes | The slot the Looper is in (1 and up). (≥ 0, ≤ 127) |
| `toTrack` | `TrackId` | no | An audio track to put the clip on. Left out: the looper's track if it is an audio track, else a new audio track. (1 to 64 characters) |
| `start` | `number` | no | Where the clip starts, in quarters on the track's clock. Left out: the bar line at or before the playhead. (≥ 0) |

Result: `{ /** The track the clip is on. */ track: TrackId; clip: Clip; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `tracks.changed`

Example, A slot without a Looper has no loop to keep:

```ts
await ms.clips.fromLooper({ track: "bells", slot: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.fromLooper",
  "params": {
    "track": "bells",
    "slot": 1
  }
}
```

```json
// error 1004
```

### clips.slice

Cut a clip into pieces. Splits at each position in `at` that is inside the clip. With `bars`, at each bar line inside it, following meter changes. With `every`, every so many quarters, counted from the bar line before the clip so the cuts sit on the grid (`1` is quarter notes, `0.5` eighths). With none of them, at the transients clips.transients finds. Give at most one of `at`, `bars` and `every`. The pieces come back left to right and the first keeps the clip's id. One undo step for the whole slice. Use the grid to rearrange a part bar by bar or to chop a loop into steps.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `at` | `number[]` | no | Where to cut, in quarters on the track's clock. Positions outside the clip are skipped. |
| `bars` | `boolean` | no | True to cut at every bar line inside the clip. |
| `every` | `number` | no | Cut every so many quarters, on the grid. (> 0) |
| `sensitivity` | `number` | no | Without `at`: how readily transients are found, 0 to 1. (≥ 0, ≤ 1) |

Result: `{ /** The pieces, left to right. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Cut a clip into quarters (after clips.addMidi):

```ts
await ms.clips.slice({ track: "bells", clip: "c1", at: [3, 1, 2, 7] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.slice",
  "params": {
    "track": "bells",
    "clip": "c1",
    "at": [
      3,
      1,
      2,
      7
    ]
  }
}
```

```json
{
  "clips": [
    {
      "id": "c1",
      "type": "midi",
      "name": "",
      "start": 0,
      "length": 1,
      "notes": []
    },
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "start": 1,
      "length": 1,
      "notes": [],
      "offset": 1
    },
    {
      "id": "c3",
      "type": "midi",
      "name": "",
      "start": 2,
      "length": 1,
      "notes": [],
      "offset": 2
    },
    {
      "id": "c4",
      "type": "midi",
      "name": "",
      "start": 3,
      "length": 1,
      "notes": [],
      "offset": 3
    }
  ]
}
```

Example, Two bars become two clips (after clips.addMidi):

```ts
await ms.clips.slice({ track: "drums", clip: "c1", bars: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.slice",
  "params": {
    "track": "drums",
    "clip": "c1",
    "bars": true
  }
}
```

```json
{
  "clips": [
    {
      "id": "c1",
      "type": "midi",
      "name": "",
      "start": 0,
      "length": 4,
      "notes": []
    },
    {
      "id": "c2",
      "type": "midi",
      "name": "",
      "start": 4,
      "length": 4,
      "notes": [],
      "offset": 4
    }
  ]
}
```

Example, A clip inside one bar has no bar line to cut at (after clips.addMidi):

```ts
await ms.clips.slice({ track: "drums", clip: "c1", bars: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.slice",
  "params": {
    "track": "drums",
    "clip": "c1",
    "bars": true
  }
}
```

```json
// error 1004
```

Example, No position inside the clip is refused (after clips.addMidi):

```ts
await ms.clips.slice({ track: "bells", clip: "c1", at: [9] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.slice",
  "params": {
    "track": "bells",
    "clip": "c1",
    "at": [
      9
    ]
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.slice({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.slice",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### clips.peaks

Read an audio clip's waveform for drawing. The lowest and highest sample of each of `points` equal pieces of the source (all channels together). Nothing changes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `points` | `number` | no | How many pieces. (≥ 1, ≤ 8192) |
| `from` | `number` | no | First source frame. Default: the start of the source. (≥ 0) |
| `to` | `number` | no | Source frame to stop before. Default: the end of the source. (≥ 0) |

Result: `{ from: number; to: number; min: number[]; max: number[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Four points of a bell (after clips.addAudio):

```ts
await ms.clips.peaks({ track: "bells", clip: "c1", points: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.peaks",
  "params": {
    "track": "bells",
    "clip": "c1",
    "points": 4
  }
}
```

```json
{
  "from": 0,
  "to": 76800,
  "min": [
    0,
    0,
    0,
    0
  ],
  "max": [
    0,
    0,
    0,
    0
  ]
}
```

Example, MIDI clips have no waveform (after clips.addMidi):

```ts
await ms.clips.peaks({ track: "bells", clip: "c1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.peaks",
  "params": {
    "track": "bells",
    "clip": "c1"
  }
}
```

```json
// error 1004
```

Example, An unknown clip is not found:

```ts
await ms.clips.peaks({ track: "bells", clip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.peaks",
  "params": {
    "track": "bells",
    "clip": "nope"
  }
}
```

```json
// error 1001
```

### ports.register

Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time. For drivers such as DMX lighting. The port goes away when this connection closes. Registering an id again from the same connection updates it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `string` | yes | The port's id, unique in this session. (1 to 100 characters) |
| `name` | `string` | no | A display name. Default: the id. (up to 200 characters) |
| `rateHz` | `number` | no | Default 40. (≥ 1, ≤ 1000) |
| `latencyMs` | `number` | no | Default 0. (≥ 0, ≤ 2000) |
| `leadMs` | `number` | no | Default 120. (≥ 10, ≤ 2000) |
| `mirror` | `string` | no | Receive the frames of the tracks routed to this other port as well, e.g. a visualizer next to a driver. |

Result: `Port`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Register a DMX port:

```ts
await ms.ports.register({ id: "dmx", name: "DMX" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "ports.register",
  "params": {
    "id": "dmx",
    "name": "DMX"
  }
}
```

```json
{
  "id": "dmx",
  "name": "DMX",
  "rateHz": 40,
  "latencyMs": 0,
  "leadMs": 120,
  "mirror": ""
}
```

### ports.unregister

Remove an output port this connection registered.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `string` | yes | The port's id. |

Result: `{ removed: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Remove the DMX port (after ports.register):

```ts
await ms.ports.unregister({ id: "dmx" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "ports.unregister",
  "params": {
    "id": "dmx"
  }
}
```

```json
{
  "removed": "dmx"
}
```

### ports.list

List the output ports registered now.

No parameters.

Result: `{ ports: Port[]; }`

OSC: not available.

Example, No ports yet:

```ts
await ms.ports.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "ports.list",
  "params": {}
}
```

```json
{
  "ports": []
}
```

### signals.registerType

Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add. Goes away when this connection closes; tracks already made from it stay.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `string` | yes | The type's id; use your extension id as a prefix, e.g. org.example.dmx/light. (1 to 200 characters) |
| `name` | `string` | yes | A display name, also the base of new tracks' names. (up to 200 characters) |
| `port` | `string` | no | Port for new tracks. |
| `loop` | `number` | no | Loop length for new tracks in quarters; 0 for none. (≥ 0) |
| `lanes` | `SignalLane[]` | yes | Template lanes for new tracks. |
| `controls` | `unknown[]` | no | Mixer controls for tracks of this type, kept as declared. |

Result: `TrackType`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Offer a one-channel light:

```ts
await ms.signals.registerType({ id: "org.example/light", name: "Light", port: "dmx", lanes: [{id: "dim", name: "Dimmer", min: 0, max: 255, address: "1/1"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "signals.registerType",
  "params": {
    "id": "org.example/light",
    "name": "Light",
    "port": "dmx",
    "lanes": [
      {
        "id": "dim",
        "name": "Dimmer",
        "min": 0,
        "max": 255,
        "address": "1/1"
      }
    ]
  }
}
```

```json
{
  "id": "org.example/light",
  "name": "Light",
  "port": "dmx",
  "loop": 0,
  "lanes": [
    {
      "id": "dim",
      "name": "Dimmer",
      "kind": "curve",
      "min": 0,
      "max": 255,
      "default": 0,
      "address": "1/1",
      "points": [],
      "cues": []
    }
  ]
}
```

### signals.listTypes

List the signal track types offered now.

No parameters.

Result: `{ types: TrackType[]; }`

OSC: not available.

Example, No types yet:

```ts
await ms.signals.listTypes();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "signals.listTypes",
  "params": {}
}
```

```json
{
  "types": []
}
```

### signals.get

A signal track's lanes, loop and port.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | A signal track's id. (1 to 64 characters) |

Result: `SignalTrack`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Read a new signal track (after tracks.add):

```ts
await ms.signals.get({ track: "t3" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "signals.get",
  "params": {
    "track": "t3"
  }
}
```

```json
{
  "type": "",
  "port": "",
  "loop": 0,
  "lanes": [
    {
      "id": "value",
      "name": "Value",
      "kind": "curve",
      "min": 0,
      "max": 1,
      "default": 0,
      "address": "",
      "points": [],
      "cues": []
    }
  ]
}
```

### signals.set

Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | A signal track's id. (1 to 64 characters) |
| `port` | `string` | no | Output port id; "" for none. |
| `loop` | `number` | no | Repeat every this many quarters; 0 plays once. (≥ 0) |
| `lanes` | `SignalLane[]` | no | Every lane, replacing the current ones. |

Result: `SignalTrack`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Loop a 7/8 bar on the DMX port (after tracks.add):

```ts
await ms.signals.set({ track: "t3", port: "dmx", loop: 3.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "signals.set",
  "params": {
    "track": "t3",
    "port": "dmx",
    "loop": 3.5
  }
}
```

```json
{
  "type": "",
  "port": "dmx",
  "loop": 3.5,
  "lanes": [
    {
      "id": "value",
      "name": "Value",
      "kind": "curve",
      "min": 0,
      "max": 1,
      "default": 0,
      "address": "",
      "points": [],
      "cues": []
    }
  ]
}
```

### signals.setLane

Add or replace one lane of a signal track (matched by id). One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | A signal track's id. (1 to 64 characters) |
| `lane` | `SignalLane` | yes | The lane; an existing lane with the same id is replaced. |

Result: `SignalLane`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Fade up over a bar (after tracks.add):

```ts
await ms.signals.setLane({ track: "t3", lane: {id: "value", points: [{quarter: 0, value: 0}, {quarter: 4, value: 1}]} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "signals.setLane",
  "params": {
    "track": "t3",
    "lane": {
      "id": "value",
      "points": [
        {
          "quarter": 0,
          "value": 0
        },
        {
          "quarter": 4,
          "value": 1
        }
      ]
    }
  }
}
```

```json
{
  "id": "value",
  "name": "value",
  "kind": "curve",
  "min": 0,
  "max": 1,
  "default": 0,
  "address": "",
  "points": [
    {
      "quarter": 0,
      "value": 0
    },
    {
      "quarter": 4,
      "value": 1
    }
  ],
  "cues": []
}
```

### project.preload

Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once. Reads the project file, its audio clips and its Faust modules and plugins (in the background; show.get says when they are ready). Only one project is preloaded at a time: preloading another replaces it, and opening a different project drops it. If the file changes before it opens, it is read again. Only from programs on this computer.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | yes | The folder or file, as for project.open. (1 to 4096 characters) |

Result: `PreloadState`

Errors: 1006 Failed (A file operation failed; the message says why.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `show.changed`

Example, Preload the next song (after project.save):

```ts
await ms.project.preload({ path: "{tmp}/next-song" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.preload",
  "params": {
    "path": "{tmp}/next-song"
  }
}
```

```json
{
  "path": "{tmp}/next-song",
  "ready": true,
  "slots": 0,
  "slotsReady": 0,
  "audioFiles": 0,
  "errors": []
}
```

Example, A missing project:

```ts
await ms.project.preload({ path: "{tmp}/no-such-song" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "project.preload",
  "params": {
    "path": "{tmp}/no-such-song"
  }
}
```

```json
// error 1006
```

### show.get

Performance mode: whether show-safe is on, and the preloaded next project.

No parameters.

Result: `ShowState`

OSC: not available.

Example, Read the show state:

```ts
await ms.show.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "show.get",
  "params": {}
}
```

```json
{
  "safe": false,
  "preload": null
}
```

### show.set

Turn show-safe mode on or off. While it is on, methods that change the project's structure (adding or removing tracks, clips, buses and slots, changing meters and links, installing extensions, starting an export) are refused with error 1010, from the API and in the app. Playing, stopping, tempo, mixing, muting and opening projects still work. It is not saved in the project.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `safe` | `boolean` | yes | True to lock structural edits. |

Result: `ShowState`

OSC: `/signalbox/show/set` with arguments `safe`

Sends: `show.changed`

Example, Lock the show:

```ts
await ms.show.set({ safe: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "show.set",
  "params": {
    "safe": true
  }
}
```

```json
{
  "safe": true,
  "preload": null
}
```

### bus.post

Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk. Messages are not stored: only connections subscribed at the time get them, the sender included. Keep them small (64 KB at most).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `topic` | `string` | yes | What the message is about; use your extension id, or id/something. (1 to 200 characters) |
| `data` | `unknown` | no | Anything JSON. |

Result: `{ /** How many connections it went to. */ delivered: number; }`

OSC: not available.

Sends: `bus.message`

Example, Ask a setlist for its state:

```ts
await ms.bus.post({ topic: "org.example.demo", data: {want: "state"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "bus.post",
  "params": {
    "topic": "org.example.demo",
    "data": {
      "want": "state"
    }
  }
}
```

```json
{
  "delivered": 1
}
```

### clips.setControls

Replace a MIDI clip's controller points: CCs, pitch bend and pressure. Each point sends one MIDI message when the clip plays it (at the same moment, before any note that starts there). Loops and offsets apply as for notes. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `clip` | `ClipId` | yes | The clip's id. (1 to 64 characters) |
| `controls` | `ControllerPoint[]` | yes | The new points, in any order. |

Result: `Clip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A mod wheel swell (after clips.addMidi):

```ts
await ms.clips.setControls({ track: "bells", clip: "c1", controls: [{start: 0, cc: 1, value: 0}, {start: 2, cc: 1, value: 1}, {start: 1, cc: 128, value: 0.5}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setControls",
  "params": {
    "track": "bells",
    "clip": "c1",
    "controls": [
      {
        "start": 0,
        "cc": 1,
        "value": 0
      },
      {
        "start": 2,
        "cc": 1,
        "value": 1
      },
      {
        "start": 1,
        "cc": 128,
        "value": 0.5
      }
    ]
  }
}
```

```json
{
  "id": "c1",
  "type": "midi",
  "name": "",
  "start": 0,
  "length": 4,
  "notes": [],
  "controls": [
    {
      "start": 0,
      "cc": 1,
      "value": 0
    },
    {
      "start": 1,
      "cc": 128,
      "value": 0.5
    },
    {
      "start": 2,
      "cc": 1,
      "value": 1
    }
  ]
}
```

Example, An unknown clip is not found:

```ts
await ms.clips.setControls({ track: "bells", clip: "nope", controls: [] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "clips.setControls",
  "params": {
    "track": "bells",
    "clip": "nope",
    "controls": []
  }
}
```

```json
// error 1001
```

### markers.list

List the markers, in time order.

No parameters.

Result: `MarkerList`

OSC: not available.

Example, No markers yet:

```ts
await ms.markers.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.list",
  "params": {}
}
```

```json
{
  "markers": []
}
```

### markers.add

Add a marker at a time on the timeline. Undoable. Without a name it gets the next free letter (A, B, ...). A marker is also a cue: it joins the cue list, after the cue of the marker before it in time.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `seconds` | `number` | yes | Seconds from the start. (≥ 0) |
| `name` | `string` | no | Shown in the markers lane. (1 to 200 characters) |
| `colour` | `number \| null` | no | Index into the theme's clock colours; null or left out for the default. (≥ 0, ≤ 63) |
| `end` | `number \| null` | no | Its end marker, in seconds, after the marker (its section and cue end there); left out for none. (≥ 0) |

Result: `Marker`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, Mark the chorus:

```ts
await ms.markers.add({ seconds: 32, name: "Chorus" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.add",
  "params": {
    "seconds": 32,
    "name": "Chorus"
  }
}
```

```json
{
  "id": "m1",
  "name": "Chorus",
  "seconds": 32,
  "colour": null,
  "end": null
}
```

Example, Unnamed markers get letters:

```ts
await ms.markers.add({ seconds: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.add",
  "params": {
    "seconds": 8
  }
}
```

```json
{
  "id": "m1",
  "name": "A",
  "seconds": 8,
  "colour": null,
  "end": null
}
```

### markers.writeForm

Lay a song's form out as markers, written as text. Takes the sections of a song with their lengths in bars, such as `Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4`, and puts a marker at the start of each, counted in bars of the clock from the bar line at or after `at`, plus one named End where the last section ends. Sections are separated by `|`, commas or line breaks; a section with no number gets eight bars; `Verse x8` and `Verse: 8 bars` read the same as `Verse 8`. Sections of the same name share a colour. Markers that were inside the stretch go. The sections can then be selected, duplicated, moved and deleted by their markers (`markers.duplicateSection` and the others). One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `text` | `string` | yes | The sections, for example `Intro 4 | Verse 8 | Chorus 8`. (1 to 4000 characters) |
| `clock` | `ClockId` | no | The clock whose bars are counted. The first clock when left out. (1 to 64 characters) |
| `at` | `number` | no | Seconds from the start where the form begins; it starts on the bar line at or after this. Default 0. (≥ 0) |
| `replace` | `boolean` | no | `true` also removes the markers after the end of the form, so a changed form replaces the old one whole. Default `false`: only markers inside the stretch the form covers go. |

Result: `{ clock: ClockId; /** The new markers in order, the End marker last. */ markers: Marker[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, A short song at 120 BPM in 4/4:

```ts
await ms.markers.writeForm({ text: "Intro 2 | Verse 4 | Chorus 4 | Verse 4" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.writeForm",
  "params": {
    "text": "Intro 2 | Verse 4 | Chorus 4 | Verse 4"
  }
}
```

```json
{
  "clock": "a",
  "markers": [
    {
      "id": "m1",
      "name": "Intro",
      "seconds": 0,
      "colour": 0,
      "end": null
    },
    {
      "id": "m2",
      "name": "Verse",
      "seconds": 4,
      "colour": 1,
      "end": null
    },
    {
      "id": "m3",
      "name": "Chorus",
      "seconds": 12,
      "colour": 2,
      "end": null
    },
    {
      "id": "m4",
      "name": "Verse",
      "seconds": 20,
      "colour": 1,
      "end": null
    },
    {
      "id": "m5",
      "name": "End",
      "seconds": 28,
      "colour": null,
      "end": null
    }
  ]
}
```

Example, Text with no section in it is refused:

```ts
await ms.markers.writeForm({ text: " | " });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.writeForm",
  "params": {
    "text": " | "
  }
}
```

```json
// error 1004
```

### markers.fromClips

Mark the sections of a song arranged without markers, from where the playing tracks change. For a song that was built by arranging clips and never given markers. Bar by bar of the clock, the tracks with a clip that is not muted are taken, and a marker goes on each bar line where that set of tracks differs from the bar before: where the drums come in, where the lead drops out. Stretches with the same tracks playing get the same letter and colour (A, B, A, C), so a returning verse shows as one; a stretch where nothing plays gets no marker. The letters are names to replace (`markers.update`, or `markers.writeForm` with `replace`), and from there every section tool works. One undo step. Refused when the song already has markers, when it holds no clips, or when the same tracks play from start to end.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose bars are counted. The first clock when left out. (1 to 64 characters) |

Result: `{ clock: ClockId; /** The new markers in order. */ markers: Marker[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, The bells come in at bar 3 (after tracks.add, clips.addMidi, clips.addMidi):

```ts
await ms.markers.fromClips();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fromClips",
  "params": {}
}
```

```json
{
  "clock": "a",
  "markers": [
    {
      "id": "m1",
      "name": "A",
      "seconds": 0,
      "colour": 0,
      "end": null
    },
    {
      "id": "m2",
      "name": "B",
      "seconds": 4,
      "colour": 1,
      "end": null
    }
  ]
}
```

Example, A song with nothing on it is refused:

```ts
await ms.markers.fromClips();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fromClips",
  "params": {}
}
```

```json
// error 1004
```

### markers.nameByParts

Name sections that only have letters, from how many tracks play in each. The step after `markers.fromClips`, or for markers dropped in without names: a section whose name is a single letter, `Section 3` or `Marker 2` gets a name from how full it is on the clock. The sections with the most tracks playing become `Chorus`, thinner ones `Verse`, a thinner first section `Intro`, a thinner last one `Outro`, and a section in the middle with half the tracks or fewer, after a chorus, `Breakdown`. A marker with a name somebody chose keeps it, and markers of one name share a colour. It is a first guess to correct with `markers.update`; the names then steer `markers.arrangeByName`, `markers.fillSections` and the chord chart. One undo step. Refused when there are fewer than two sections, when every section already has a name, or when as many tracks play in every section.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose bars are counted. The first clock when left out. (1 to 64 characters) |

Result: `{ clock: ClockId; /** The markers that were renamed, in order. */ markers: Marker[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, The drums alone, then everyone (after tracks.add, clips.addMidi, clips.addMidi, markers.fromClips):

```ts
await ms.markers.nameByParts();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.nameByParts",
  "params": {}
}
```

```json
{
  "clock": "a",
  "markers": [
    {
      "colour": 0,
      "end": null,
      "id": "m1",
      "name": "Intro",
      "seconds": 0
    },
    {
      "colour": 2,
      "end": null,
      "id": "m2",
      "name": "Chorus",
      "seconds": 4
    }
  ]
}
```

Example, A song without sections is refused:

```ts
await ms.markers.nameByParts();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.nameByParts",
  "params": {}
}
```

```json
// error 1004
```

### markers.form

Read the song's sections back as text. The markers as a form, `Intro 4 | Verse 8 | Chorus 8`: each marker's name and how many bars of the clock lie between it and the next marker (to the nearest bar, one at least). A last marker named `End` closes the form and is not a section; without one, the last section runs to the end of the last clip, and has no number when nothing follows its marker. Change the text and hand it to `markers.writeForm` with `at` to lay the song out again. Changes nothing. `text` is empty when the project has no markers.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose bars are counted. The first clock when left out. (1 to 64 characters) |

Result: `{ clock: ClockId; /** The form, sections separated by ` | `. */ text: string; /** Where the first marker is, in seconds; 0 when there are none. */ at: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Two sections and an End marker at 120 BPM in 4/4 (after markers.add, markers.add, markers.add):

```ts
await ms.markers.form();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.form",
  "params": {}
}
```

```json
{
  "clock": "a",
  "text": "Verse 4 | Chorus 8",
  "at": 2
}
```

### markers.outline

Read the song as sections: where each is, its chords and which tracks play in it. The whole arrangement in one read, for an agent (or a script) to take in before changing anything. Each marker starts a section that runs to the next marker, to its own end marker, or to the end of the last clip; what lies before the first marker is a section without a marker, and a song without markers is one section. Every section has its place in seconds, its first bar (counted from 1) and its length in bars of the clock, the chords sounding in it written bar by bar (`Am F | C G`, at most 64 bars; a bar without a new chord repeats the one still sounding; empty without chords) and the ids of the tracks that sound in it: those with a clip there that is not muted. `text` says the same in one line a section. Changes nothing. `style` names the feel the song is played in when its drums play one of the styles' stock beats, so a part added later (`markers.addBridge`, `clips.partsFromChords` with the same `style`) can match.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | no | The clock whose bars and chords to read. Default: the first clock. (1 to 64 characters) |

Result: `{ clock: ClockId; sections: Array<{ /** The marker the section starts at; null for what lies before the first marker. */ marker: MarkerId | null; /** The marker's name; empty without a marker. */ name: string; /** Where it starts, in seconds. */ from: number; /** Where it ends, in seconds. */ to: number; /** Its first bar, counted from 1. */ bar: number; /** How many bars it touches. */ bars: number; /** The chords in it, bar by bar. */ chords: string; /** The tracks that sound in it. */ tracks: TrackId[]; /** How hard it is played: the mean velocity of the notes that start in it, to three places. Left out when no note does. Compare the sections to see whether the verses sit under the choruses (`markers.dynamicsByName`). */ level?: number; }>; /** The outline as text, one line a section. */ text: string; /** The style the song is played in, told by its drums: the one whose stock beat names a drum clip on the clock (see `clips.partsFromChords`). Left out when no drum clip is named for a style's beat. `project.restyle` changes it. */ style?: "rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, A verse and a chorus (after clocks.writeChords, clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.outline();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.outline",
  "params": {}
}
```

```json
{
  "clock": "a",
  "sections": [
    {
      "bar": 1,
      "bars": 2,
      "chords": "C Am | F G",
      "from": 0,
      "marker": "m1",
      "name": "Verse",
      "to": 4,
      "tracks": [
        "drums"
      ]
    },
    {
      "bar": 3,
      "bars": 2,
      "chords": "G | G",
      "from": 4,
      "marker": "m2",
      "name": "Chorus",
      "to": 8,
      "tracks": [
        "drums"
      ]
    }
  ],
  "text": "Verse: bars 1 to 2. C Am | F G. drums.\nChorus: bars 3 to 4. G | G. drums."
}
```

### markers.update

Rename, move or recolour a marker. Undoable. Only the fields given change. Moving a marker moves its end marker with it, unless end is given too.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker. (1 to 64 characters) |
| `name` | `string` | no | New name. (1 to 200 characters) |
| `seconds` | `number` | no | New time, seconds from the start. (≥ 0) |
| `colour` | `number \| null` | no | Index into the theme's clock colours; null for the default. (≥ 0, ≤ 63) |
| `end` | `number \| null` | no | Its end marker, in seconds, after the marker; null removes it. Left out on update, the end moves with the marker. (≥ 0) |

Result: `Marker`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, Move a marker (after markers.add):

```ts
await ms.markers.update({ id: "m1", seconds: 40 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.update",
  "params": {
    "id": "m1",
    "seconds": 40
  }
}
```

```json
{
  "id": "m1",
  "name": "Chorus",
  "seconds": 40,
  "colour": null,
  "end": null
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.update({ id: "nope", name: "x" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.update",
  "params": {
    "id": "nope",
    "name": "x"
  }
}
```

```json
// error 1001
```

### markers.remove

Remove a marker. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker. (1 to 64 characters) |

Result: `{ removed: MarkerId; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`

Example, Remove a marker (after markers.add):

```ts
await ms.markers.remove({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.remove",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "removed": "m1"
}
```

### markers.duplicateSection

Play a section twice: the stretch from a marker to the next one. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section is repeated right after itself on every track, as `project.duplicateTime` does over that stretch (see it for what moves), and the copy gets a marker of its own with the section's name and colour. One undo step. Refused when nothing comes after the marker.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |

Result: `{ marker: Marker; /** Where the section starts, in seconds. */ from: number; /** How long the section is, in seconds. */ length: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, The verse twice (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.duplicateSection({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.duplicateSection",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "marker": {
    "id": "m3",
    "name": "Verse",
    "seconds": 4,
    "colour": null,
    "end": null
  },
  "from": 2,
  "length": 2
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.duplicateSection({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.duplicateSection",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.fillSections

Copy a section's clips over every other section of the same name. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. Every other section whose marker has the same name is cleared and gets copies of this section's clips, each as far into its section as the original is into this one: write the verse once, then fill every Verse with it. A section shorter than this one gets as much as fits, the last clip cut at its end; a longer one is left empty after the copies. Clips that cross this section's edges are cut there first. Markers, chords, tempo and meter stay as they are, and automation is copied with the clips when automation follows clips. One undo step. Refused when the marker has no name or no other section carries it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |

Result: `{ /** How many other sections were filled. */ sections: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Every verse like the first (after clips.addMidi, clips.addMidi, markers.add, markers.add, markers.add):

```ts
await ms.markers.fillSections({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fillSections",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "sections": 1,
  "marker": {
    "id": "m1",
    "name": "Verse",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.fillSections({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fillSections",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.transposeSection

Move one section up or down by semitones: its notes and its chords. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The notes of the MIDI clips in it move by `semitones` on every MIDI track without a drum machine, and so do the chords over it on every clock: the last chorus a tone higher in one call. Clips that cross the section's edges are cut there, a linked clip in the section becomes its own, and the chord lane gets a chord at each edge where one is needed so the chords outside read as before. Keys and key changes stay unless `key` is true; audio clips are not changed. One undo step. Refused when the marker starts no section. With `toEnd` the move does not stop at the section's end: every clip, chord and (with `key`) key change from the marker to the end of the song moves, and nothing is put back afterwards. That is the lift into a last chorus that stays up; in the app it is From here to the end on the same menu. With `tracks` only those tracks' notes move and the chords and keys stay where they are, whatever `key` says: one part an octave higher for the last chorus. A track with a drum machine is refused there.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `semitones` | `number` | yes | How far to move, -24 to 24, not 0. (≥ -24, ≤ 24) |
| `key` | `boolean` | no | Move the key too over the section, on every clock that has one: a key change at the section's start and one back at its end (the clock's own key when the section starts the song). The app's menu does. Default false. |
| `toEnd` | `boolean` | no | Move everything from the marker to the end of the song, not only its section. Default false. |
| `tracks` | `TrackId[]` | no | Move only these tracks' notes, and leave the chords and keys alone. Left out: every pitched MIDI track, and the chords. (at least 1 item, each 1 to 64 characters) |

Result: `{ /** How many clips had notes moved. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The second half of a clip up a tone (after clips.addMidi, markers.add):

```ts
await ms.markers.transposeSection({ id: "m1", semitones: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.transposeSection",
  "params": {
    "id": "m1",
    "semitones": 2
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "id": "m1",
    "name": "Chorus",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.transposeSection({ id: "m9", semitones: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.transposeSection",
  "params": {
    "id": "m9",
    "semitones": 2
  }
}
```

```json
// error 1001
```

### markers.fadeSection

Fade the song out, or in, over a section. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The fade is written as volume automation on everything that reaches the mix outputs directly: the groups sent there and any track sent straight there. `out` falls from the level at the section's start to silence at its end; `in` rises from silence to the level at its end. The ramp falls fast and eases, which sounds even. Volume automation outside the section reads as before, except that a fade out of the last section stays silent after it, so reverb tails do not come back. The points are ordinary automation: edit them in the lanes or with mixer.setAutomation. One undo step. Refused when the marker starts no section.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `direction` | `"out" \| "in"` | no | Default out. (one of "out", "in") |

Result: `{ /** How many groups and tracks got the fade. */ strips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, Fade out from the chorus to the end (after clips.addMidi, markers.add):

```ts
await ms.markers.fadeSection({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fadeSection",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "strips": 1,
  "marker": {
    "id": "m1",
    "name": "Chorus",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.fadeSection({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fadeSection",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.fadeOutEnding

End the song the way records do: the last section once more, fading out. Finds the last section that holds clips, plays it once more straight after itself (as `markers.duplicateSection` does, with a marker of the same name) and fades the repeat out on every strip that reaches the mix outputs (as `markers.fadeSection` does). One undo step. It returns the repeat's marker and how many strips got the fade. In the app it is End the song on a repeat that fades out on the timeline's menu. Refused when the song has no markers, when no section holds clips, or when nothing reaches the outputs.

No parameters.

Result: `{ /** How many groups and tracks got the fade. */ strips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`, `mixer.changed`

Example, The chorus once more, fading (after clips.addMidi, markers.add):

```ts
await ms.markers.fadeOutEnding();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fadeOutEnding",
  "params": {}
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m2",
    "name": "Chorus",
    "seconds": 4
  },
  "strips": 1
}
```

Example, A song without markers is refused:

```ts
await ms.markers.fadeOutEnding();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fadeOutEnding",
  "params": {}
}
```

```json
// error 1004
```

### markers.repeatLifted

Play the last chorus once more, a step higher. The oldest trick for a last chorus: play it again and take the song up. The section at `id` (left out: the last section whose name starts with Chorus, Refrain or Hook and that holds clips) is played once more right after itself, as `markers.duplicateSection` does, and everything from the repeat to the end of the song moves up by `semitones`: the notes on every pitched track, the chords, and the key where a clock has one, as `markers.transposeSection` does with `key` and `toEnd`. What follows the chorus, an outro for instance, moves later and stays in the new key. Drum tracks and audio clips are repeated but not transposed. One undo step. The app has this on the timeline's menu as Repeat the last chorus. Refused when no section is named for a chorus and no `id` is given, when the marker starts no section, or when the section holds no clips.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | no | The marker of the section to repeat. Left out: the last section named Chorus, Refrain or Hook. (1 to 64 characters) |
| `semitones` | `number` | no | How far up the repeat and what follows go. Default 2, a whole tone. (≥ 1, ≤ 4) |

Result: `{ /** How many clips were transposed. */ clips: number; /** The repeat's marker. */ marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`

Example, The chorus once more, a tone up (after clips.addMidi, markers.add, clocks.setChords):

```ts
await ms.markers.repeatLifted();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.repeatLifted",
  "params": {}
}
```

```json
{
  "clips": 1,
  "marker": {
    "colour": null,
    "end": null,
    "id": "m2",
    "name": "Chorus",
    "seconds": 4
  }
}
```

Example, Without a section named for a chorus it is refused:

```ts
await ms.markers.repeatLifted();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.repeatLifted",
  "params": {}
}
```

```json
// error 1004
```

### markers.addIntro

Add an intro made of the song's opening bars. A song that starts at full strength gets a way in: its first `bars` (of the first clock) are played once more before it under a new marker named Intro, and in that copy the drum tracks and the lowest pitched part rest (their clips there are muted, as `markers.muteTrack` does), so the band comes in where the song used to start. Chords, key changes, automation and everything after move later with the song. The marker the song started with moves to where it now starts; a song without one gets a marker named Section there. Nothing is muted when that would leave the intro silent. One undo step. Refused when nothing plays in those bars or the song already starts with a section named Intro.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bars` | `number` | no | How many bars the intro takes. Default 4. (≥ 1, ≤ 16) |

Result: `{ marker: Marker; /** The tracks that rest in the intro. */ out: TrackId[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`

Example, Two bars of intro without the drums (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.addIntro({ bars: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addIntro",
  "params": {
    "bars": 2
  }
}
```

```json
{
  "marker": {
    "colour": 0,
    "end": null,
    "id": "m2",
    "name": "Intro",
    "seconds": 0
  },
  "out": [
    "t3"
  ]
}
```

Example, A song that already starts with an intro is left alone (after markers.add):

```ts
await ms.markers.addIntro();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addIntro",
  "params": {}
}
```

```json
// error 1004
```

### markers.addBridge

Add a bridge before the last chorus: new bars, chords of the key and a part on every track. A song of verses and choruses wants to go somewhere else once before the end. This opens an empty section of `bars` bars named Bridge before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as `markers.insertSection` does, so everything from there on moves later. It then writes four chords of the key over it on the first clock, each for a quarter of the bridge, that leave home and end on the chord that leads back: `vi | IV | ii | V` in a major key, `VI | VII | iv | V` in a minor one (`chords` returns them as written, to read or to change with `clocks.writeChords`). Last, every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them and is empty when no track could take one. One undo step. `markers.arrangeByName` afterwards lets the drums and the lead sit out of it, and `markers.dynamicsByName` brings it down. The app has this on the timeline's menu as Add a bridge before the last chorus. Refused when no section is named for a chorus and no `before` is given, when the first clock has no key at the marker, or when the key's scale has no such chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `before` | `MarkerId` | no | The marker the bridge leads into. Left out: the last marker named Chorus, Refrain or Hook. (1 to 64 characters) |
| `bars` | `4 \| 8 \| 16` | no | How long the bridge is. Default 8. (one of 4, 8, 16) |
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | The feel the bridge's parts are played in, as on `clips.partsFromChords`. Left out, the bridge is played the way the song's drums already play: a song sketched as a swing tune (`project.fromChart` with `style: swing`) has a drum clip named Ride swing, so its bridge gets the ride, a chord on every beat and a walking bass too. A song whose drum clips carry no stock beat's name gets `rock`. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |

Result: `{ /** The bridge's marker. */ marker: Marker; /** The chords written, bar by bar, by their places in the key. */ chords: string; /** What was written, one entry per track. */ clips: Array<{ track: TrackId; part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats"; clip: Clip; }>; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`, `clocks.changed`

Example, Four bars before the chorus (after clocks.setKey, clips.addMidi, markers.add):

```ts
await ms.markers.addBridge({ bars: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addBridge",
  "params": {
    "bars": 4
  }
}
```

```json
{
  "chords": "vi | IV | ii | V",
  "clips": [
    {
      "clip": {
        "id": "c2",
        "lane": 0,
        "length": 16,
        "loop": 4,
        "muted": false,
        "name": "Backbeat",
        "notes": [
          {
            "length": 1,
            "pitch": 36,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3.5,
            "velocity": 0.8
          }
        ],
        "pattern": {
          "cycle": 4,
          "text": "bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"
        },
        "start": 8,
        "type": "midi"
      },
      "part": "beat",
      "track": "drums"
    }
  ],
  "marker": {
    "colour": null,
    "end": null,
    "id": "m2",
    "name": "Bridge",
    "seconds": 4
  }
}
```

Example, Without a section named for a chorus it is refused:

```ts
await ms.markers.addBridge();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addBridge",
  "params": {}
}
```

```json
// error 1004
```

### markers.addPreChorus

Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track. A verse that runs straight into its chorus gives the chorus nothing to arrive from. This opens an empty section of `bars` bars named Pre-chorus before every marker whose name starts with Chorus, Refrain or Hook, as `markers.insertSection` does, so everything from each one on moves later. A chorus at the very start of the song, one that follows another chorus, and one that already has a section whose name starts with Pre before it are left alone. Each pre-chorus gets chords of the key on the first clock that climb to the chord leading into the chorus, one a bar: `ii | IV | V | V` in a major key and `iv | VI | VII | V` in a minor one, or `IV | V` and `VI | V` for two bars (`chords` returns them as written). Then every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for; `clips` lists them in song order. One undo step. `markers.buildInto` on a chorus afterwards makes the last bar swell. The app has this on the timeline's menu as Add a pre-chorus before each chorus. Refused when no section is named for a chorus, when none of them can take a pre-chorus, when the first clock has no key there, or when the key's scale has no such chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `bars` | `2 \| 4` | no | How long each pre-chorus is. Default 4. (one of 2, 4) |
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | The feel the parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |

Result: `{ /** The chords of the first pre-chorus, bar by bar, by their places in the key. */ chords: string; /** What was written, one entry per track. */ clips: Array<{ track: TrackId; part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats"; clip: Clip; }>; /** The new markers, in song order. */ markers: Marker[]; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`, `clocks.changed`

Example, Two bars into the chorus (after clocks.setKey, clips.addMidi, markers.add):

```ts
await ms.markers.addPreChorus({ bars: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addPreChorus",
  "params": {
    "bars": 2
  }
}
```

```json
{
  "chords": "IV | V",
  "clips": [
    {
      "clip": {
        "id": "c2",
        "lane": 0,
        "length": 8,
        "loop": 4,
        "muted": false,
        "name": "Backbeat",
        "notes": [
          {
            "length": 1,
            "pitch": 36,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3.5,
            "velocity": 0.8
          }
        ],
        "pattern": {
          "cycle": 4,
          "text": "bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"
        },
        "start": 8,
        "type": "midi"
      },
      "part": "beat",
      "track": "drums"
    }
  ],
  "markers": [
    {
      "colour": null,
      "end": null,
      "id": "m2",
      "name": "Pre-chorus",
      "seconds": 4
    }
  ]
}
```

### markers.addSolo

Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead. An instrumental turn before the song's last chorus. This opens an empty section named Solo before the marker `before` (left out: the last marker whose name starts with Chorus, Refrain or Hook), as long as the first section whose name starts with Verse, as `markers.insertSection` does, so everything from there on moves later. It writes that verse's chords over it bar for bar (`chords` returns them by name), and every track gets a part from those chords, as `clips.partsFromChords` does, in the song's own style or the `style` asked for. The track that would play the verse's tune again gets another tune instead (the `melody` part's `variation` 5), in a clip named Solo, so the solo is new over harmony the listener already knows. `clips` lists what was written. One undo step. The app has this on the timeline's menu as Add a solo before the last chorus. Refused when no section is named for a verse, when none is named for a chorus and no `before` is given, or when the first verse has no chord at the start of one of its bars.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `before` | `MarkerId` | no | The marker the solo leads into. Left out: the last marker named Chorus, Refrain or Hook. (1 to 64 characters) |
| `style` | `"rock" \| "ballad" \| "disco" \| "reggae" \| "bossa" \| "swing" \| "house" \| "hiphop" \| "shuffle" \| "motown" \| "funk" \| "reggaeton" \| "trap" \| "waltz" \| "sixeight" \| "twelveeight" \| "fivefour" \| "seveneight"` | no | The feel the solo's parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`. (one of "rock", "ballad", "disco", "reggae", "bossa", "swing", "house", "hiphop", "shuffle", "motown", "funk", "reggaeton", "trap", "waltz", "sixeight", "twelveeight", "fivefour", "seveneight") |

Result: `{ /** The solo's marker. */ marker: Marker; /** The chords written, bar by bar, by name. */ chords: string; /** What was written, one entry per track. */ clips: Array<{ track: TrackId; part: "chords" | "arpeggio" | "melody" | "strum" | "line" | "bassFifths" | "beat" | "offbeat" | "stabs" | "bass" | "bassOctaves" | "bassWalk" | "afterbeats"; clip: Clip; }>; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`, `markers.changed`, `clocks.changed`

Example, A solo over the verse's two bars (after clocks.writeChords, markers.add, markers.add):

```ts
await ms.markers.addSolo();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.addSolo",
  "params": {}
}
```

```json
{
  "chords": "C | F",
  "clips": [
    {
      "clip": {
        "id": "c1",
        "lane": 0,
        "length": 8,
        "loop": 4,
        "muted": false,
        "name": "Backbeat",
        "notes": [
          {
            "length": 1,
            "pitch": 36,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 0.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 1.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 36,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 2.5,
            "velocity": 0.8
          },
          {
            "length": 1,
            "pitch": 38,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3,
            "velocity": 0.8
          },
          {
            "length": 0.5,
            "pitch": 42,
            "start": 3.5,
            "velocity": 0.8
          }
        ],
        "pattern": {
          "cycle": 4,
          "text": "bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"
        },
        "start": 8,
        "type": "midi"
      },
      "part": "beat",
      "track": "drums"
    }
  ],
  "marker": {
    "colour": null,
    "end": null,
    "id": "m3",
    "name": "Solo",
    "seconds": 4
  }
}
```

### markers.solo

A track plays a solo in one section. What the track plays in the section is cut out at the section's edges and replaced by a tune over the section's chords, busier than the melody sketch's and in eighth notes, in a clip named Solo; everything outside the section stays as it is. With no `track` the one whose name says it carries the tune (lead, melody, solo, flute, vocal, voice) is taken, else the track that sits highest in the section. `variation` picks among eight tunes, so another call with another number gives another solo. `markers.addSolo` opens a new section for one instead, and `project.fromChart` does this for every section a chart calls Solo. Another track that was carrying a tune in the section (a clip named Melody or Solo) rests there, its clips muted as `markers.muteTrack` does; `rests` lists those tracks. One undo step. Refused when the marker starts no section, when no track that plays notes is there to take it, when the track has a clip in the section that is not MIDI, or when no chord sounds in the section.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `track` | `TrackId` | no | The track that plays the solo. Left out: the track named for the tune, else the highest part in the section. (1 to 64 characters) |
| `variation` | `number` | no | Which of the eight tunes, 0 to 7. 5 when left out (the melody sketch uses 0). (≥ 0, ≤ 7) |

Result: `{ /** The track that got the solo. */ track: TrackId; clip: Clip; marker: Marker; /** The tracks that were carrying a tune in the section and rest there now. */ rests: TrackId[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The first track takes a solo over the verse (after clocks.writeChords, markers.add, markers.add):

```ts
await ms.markers.solo({ id: "m1", track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.solo",
  "params": {
    "id": "m1",
    "track": "drums"
  }
}
```

```json
{
  "clip": {
    "id": "c1",
    "lane": 0,
    "length": 8,
    "muted": false,
    "name": "Solo",
    "notes": [
      {
        "length": 0.4375,
        "pitch": 76,
        "start": 0,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 72,
        "start": 0.5,
        "velocity": 0.65
      },
      {
        "length": 0.9375,
        "pitch": 72,
        "start": 1,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 67,
        "start": 2,
        "velocity": 0.65
      },
      {
        "length": 0.5,
        "pitch": 72,
        "start": 2.5,
        "velocity": 0.65
      },
      {
        "length": 0.4375,
        "pitch": 72,
        "start": 3,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 67,
        "start": 3.5,
        "velocity": 0.65
      },
      {
        "length": 0.4375,
        "pitch": 69,
        "start": 4,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 72,
        "start": 4.5,
        "velocity": 0.65
      },
      {
        "length": 0.5,
        "pitch": 77,
        "start": 5,
        "velocity": 0.65
      },
      {
        "length": 0.5,
        "pitch": 81,
        "start": 5.5,
        "velocity": 0.65
      },
      {
        "length": 0.4375,
        "pitch": 84,
        "start": 6,
        "velocity": 0.8
      },
      {
        "length": 0.5,
        "pitch": 84,
        "start": 6.5,
        "velocity": 0.65
      },
      {
        "length": 0.9375,
        "pitch": 84,
        "start": 7,
        "velocity": 0.8
      }
    ],
    "start": 0,
    "type": "midi"
  },
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Verse",
    "seconds": 0
  },
  "rests": [],
  "track": "drums"
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.solo({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.solo",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.muteTrack

Silence one track over a section, or bring it back: drop the drums in the intro. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The track's clips that cross the section's edges are cut there, and its clips inside the section are muted (or, with `muted: false`, unmuted). The rest of the track plays as before, and nothing is removed, so the part can come back. One undo step; none when the clips were already so. Refused when the marker starts no section.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `track` | `TrackId` | yes | The track to silence in the section. (1 to 64 characters) |
| `muted` | `boolean` | no | false brings the track back in the section. Default true. |

Result: `{ /** How many clips were muted or unmuted. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, No drums in the chorus (after clips.addMidi, markers.add):

```ts
await ms.markers.muteTrack({ id: "m1", track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.muteTrack",
  "params": {
    "id": "m1",
    "track": "drums"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "id": "m1",
    "name": "Chorus",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.muteTrack({ id: "m9", track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.muteTrack",
  "params": {
    "id": "m9",
    "track": "drums"
  }
}
```

```json
// error 1001
```

### markers.breakDown

Thin a section to its drums, its drums and bass, or everything but the drums, in one step. A breakdown, a drum intro or a verse without the kit, set up with one call instead of one `markers.muteTrack` a track. `keep` says which parts go on playing in the section: `drums` (trigger tracks and tracks with a Drum Machine), `rhythm` (the drums and the bass, which is the MIDI track with the lowest notes there, as `markers.sketchSong` tells it), `noDrums` (every part but the drums) or `all` (every track plays again). The other tracks' clips are cut at the section's edges and the pieces inside are muted; clips of the kept tracks that were muted there come back. Nothing is removed. One undo step; none when the section is already so. Refused when the marker starts no section, when `drums` or `rhythm` is asked and no drum track plays there, or when nothing would be left playing.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `keep` | `"drums" \| "rhythm" \| "noDrums" \| "all"` | yes | Which parts go on playing. (one of "drums", "rhythm", "noDrums", "all") |

Result: `{ /** How many clips were muted or unmuted. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The chorus without its drums (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.breakDown({ id: "m1", keep: "noDrums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.breakDown",
  "params": {
    "id": "m1",
    "keep": "noDrums"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "id": "m1",
    "name": "Chorus",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.breakDown({ id: "m9", keep: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.breakDown",
  "params": {
    "id": "m9",
    "keep": "drums"
  }
}
```

```json
// error 1001
```

### markers.stagger

Bring a section's tracks in one by one, or take them out one by one. An intro or an outro in one call. The tracks playing in the section are put in order: the drums, then the bass (the MIDI track with the lowest notes there), then the rest from the top. The section's bars of the first clock are shared out evenly, a whole number of bars a step. With `in` the first track plays from the start and each next one is silent until its step; with `out` the last in that order leaves first and the first plays to the end. Clips are cut at those bar lines and the pieces are muted, as `markers.muteTrack` does; nothing is removed, so `markers.breakDown` with `all` brings every part back. One undo step. Refused when the marker starts no section, when fewer than two tracks play in it or when it is shorter than two bars.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `direction` | `"in" \| "out"` | no | `in` (the default) or `out`. (one of "in", "out") |

Result: `{ /** How many pieces were muted. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The other part waits two bars for the kit (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.stagger({ id: "m1", direction: "in" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.stagger",
  "params": {
    "id": "m1",
    "direction": "in"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Intro",
    "seconds": 0
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.stagger({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.stagger",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.drumFeel

Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride. A half-time chorus or a double-time last verse without rewriting the beat. On each drum track (trigger tracks and tracks with a Drum Machine) the clips are cut at the section's edges, and what they play inside it is changed: `half` spreads it over twice the time, so the first half of each clip fills the clip and the backbeat lands half as often; `double` plays it twice, each time in half the time. A clip written as a pattern keeps its text and gets a cycle twice or half as long; other clips are unlinked and become plain notes. `simple` thins the drums instead: only the kick, rim, snare and clap (notes 35 to 40) and a crash (49, 57) stay, the hats, rides and toms go, and a clip written as a pattern becomes plain notes; a clip that would fall silent or has nothing to lose is left alone, and `clips` is 0 with no undo step when that is all of them. `ride` moves the closed and pedal hi-hats (notes 42 and 44) to the ride cymbal (51) and leaves the rest, which lifts a chorus the way a drummer's right hand does; `clips` is 0 with no undo step when no hi-hat plays there. Both pass over a fill (a clip of a bar or less that runs up to the section's end) and a clip named Crash, so fills and crashes written before stay as they are. The tempo, the other tracks and the drums outside the section stay as they are. One undo step. Refused when the marker starts no section or no drum clip plays in it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `feel` | `"half" \| "double" \| "simple" \| "ride"` | no | `half` (the default), `double`, `simple` or `ride`. (one of "half", "double", "simple", "ride") |

Result: `{ /** How many drum clips were changed. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The chorus in half time (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.drumFeel({ id: "m1", feel: "half" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.drumFeel",
  "params": {
    "id": "m1",
    "feel": "half"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "id": "m1",
    "name": "Chorus",
    "seconds": 2,
    "colour": null,
    "end": null
  }
}
```

Example, A verse with only the kick and snare (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.drumFeel({ id: "m1", feel: "simple" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.drumFeel",
  "params": {
    "id": "m1",
    "feel": "simple"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Chorus",
    "seconds": 2
  }
}
```

Example, A chorus with the hats on the ride (after tracks.add, clips.addMidi, clips.addMidi, markers.add):

```ts
await ms.markers.drumFeel({ id: "m1", feel: "ride" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.drumFeel",
  "params": {
    "id": "m1",
    "feel": "ride"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Chorus",
    "seconds": 2
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.drumFeel({ id: "m9", feel: "half" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.drumFeel",
  "params": {
    "id": "m9",
    "feel": "half"
  }
}
```

```json
// error 1001
```

### markers.removeSection

Take a section out: the stretch from a marker to the next one, with the marker. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The stretch is taken out on every track and what came after moves earlier, as `project.deleteTime` does over that stretch (see it for what moves). The section's marker goes with it. One undo step. Refused when nothing comes after the marker.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |

Result: `{ removed: MarkerId; /** Where the section started, in seconds. */ from: number; /** How long the section was, in seconds. */ length: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, Take the verse out (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.removeSection({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.removeSection",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "removed": "m1",
  "from": 2,
  "length": 2
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.removeSection({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.removeSection",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.moveSection

Swap a section with the one after or before it. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. The section changes places with the one after it (`later`) or before it (`earlier`), on every track, with its clips, automation, chords and key changes; what lies outside the two sections stays where it is. Both markers keep their ids; the clips of the section that ends up later are copies with new ids. One undo step. Refused when there is no section on that side.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `direction` | `"later" \| "earlier"` | no | Which neighbour to swap with. Default `later`. (one of "later", "earlier") |

Result: `{ /** The marker, where its section starts now. */ marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, Put the verse after the chorus (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.moveSection({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.moveSection",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "marker": {
    "id": "m1",
    "seconds": 6,
    "name": "Verse",
    "colour": null,
    "end": null
  }
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.moveSection({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.moveSection",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.resizeSection

Make a section twice or half as long. A section runs from the marker to the next marker in time, or to the end of the last clip when the marker is the last. `double` repeats everything in the section straight after it, on every track, with its clips, automation, chords and key changes, and the section's marker stays, so the section is twice as long. `half` takes the second half out; the cut sits on the bar line of the first clock nearest the middle. What comes after the section moves later or earlier. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `length` | `"double" \| "half"` | no | `double` (the default) or `half`. (one of "double", "half") |

Result: `{ /** The section's marker. */ marker: Marker; /** Where the section starts, in seconds. */ from: number; /** How long the section is now, in seconds. */ length: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, Play the verse twice (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.resizeSection({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.resizeSection",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "marker": {
    "id": "m1",
    "seconds": 2,
    "name": "Verse",
    "colour": null,
    "end": null
  },
  "from": 2,
  "length": 4
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.resizeSection({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.resizeSection",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.insertSection

Open an empty section before a marker. Everything from the marker on moves later by `bars` bars of the first clock, on every track, with clips, automation, chords, key changes and the markers after it, and a new marker starts the gap. Use it to make room for a bridge or a longer intro, then fill it. Tempo and meter changes stay where they are, as with `project.insertTime`. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `before` | `MarkerId` | yes | The marker the new section goes in front of. (1 to 64 characters) |
| `bars` | `number` | no | How long the new section is. Default 4. (≥ 1, ≤ 64) |
| `name` | `string` | no | The new marker's name. Default `Section`. (up to 200 characters) |

Result: `{ /** The new marker. */ marker: Marker; /** Where the section starts, in seconds. */ from: number; /** How long the new section is, in seconds. */ length: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, Two bars for a bridge before the chorus (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.insertSection({ before: "m2", bars: 2, name: "Bridge" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.insertSection",
  "params": {
    "before": "m2",
    "bars": 2,
    "name": "Bridge"
  }
}
```

```json
{
  "marker": {
    "id": "m3",
    "seconds": 4,
    "name": "Bridge",
    "colour": null,
    "end": null
  },
  "from": 4,
  "length": 4
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.insertSection({ before: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.insertSection",
  "params": {
    "before": "m9"
  }
}
```

```json
// error 1001
```

### markers.breakBefore

Silence the last beat or bar before a marker, so its section lands harder. A break is the oldest trick for making a chorus hit: everything stops just before it. This clears the last bar (or, with `length` `beat`, the last beat) of the first clock before the marker. With `length` `stop` the last bar keeps its first beat and the rest of it is cleared, so everyone lands on beat one together and then leaves a gap (the undo step is then named "Stop before a section"). `tracks` picks what stops: `all` (the default), `drums` (only trigger tracks and tracks with the Drum Machine, so the band plays on without them) or `others` (everything but the drums, which play the bar alone). Clips are cut at the edges and what lies inside is removed, as `clips.clear` does, so reverb and delay tails still ring into the gap; automation and the marker stay. One undo step. `removed` is how many clips or pieces went: 0 when nothing played there, and then no undo step is taken.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the break leads into. (1 to 64 characters) |
| `length` | `"beat" \| "bar" \| "stop"` | no | How much goes silent: the last `bar`, the last `beat`, or with `stop` the last bar after its first beat. Default bar. (one of "beat", "bar", "stop") |
| `tracks` | `"all" \| "drums" \| "others"` | no | What stops. Default all. (one of "all", "drums", "others") |

Result: `{ removed: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A bar of silence before the chorus (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.breakBefore({ id: "m2" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.breakBefore",
  "params": {
    "id": "m2"
  }
}
```

```json
{
  "removed": 1,
  "marker": {
    "id": "m2",
    "seconds": 4,
    "name": "Chorus",
    "colour": null,
    "end": null
  }
}
```

Example, A stop: beat one, then silence, before the chorus (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.breakBefore({ id: "m2", length: "stop" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.breakBefore",
  "params": {
    "id": "m2",
    "length": "stop"
  }
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m2",
    "name": "Chorus",
    "seconds": 4
  },
  "removed": 1
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.breakBefore({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.breakBefore",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.fillBefore

Write a drum fill into the bar before a marker, or before every marker. The drummer's way of announcing a section: the bar that ends at the marker, on a drum track, is replaced by a one-bar fill written as a pattern clip, so it can be edited as text afterwards (`clips.setPattern`). With no `id` every marker that is not at the start gets one and the fills take turns, so no two sections in a row start alike. A break or a stop is left alone then: where the drums were cut off within the two bars before a marker and none of their clips reaches its last beat (`markers.breakBefore` leaves it so), no fill is written, and `clips` can be empty; name the marker to write one there anyway. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. What the track held in that bar is cleared first, as `tracks.clearTime` does; other tracks are untouched. One undo step. The app has this on a marker's menu as Add a drum fill before this section. Refused when there is no drum track, when `track` is not one, or when no marker has a bar before it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | no | The marker the fill leads into. Left out: every marker after the start. (1 to 64 characters) |
| `track` | `TrackId` | no | The drum track. Left out: the first trigger track or track with the Drum Machine. (1 to 64 characters) |
| `fill` | `"snareRoll" \| "tomRun" \| "buildUp" \| "lastBeat"` | no | Which fill. Left out: they take turns in this order. (one of "snareRoll", "tomRun", "buildUp", "lastBeat") |

Result: `{ /** The drum track the fills went on. */ track: TrackId; /** The fills, one pattern clip each, in order. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A tom run into the chorus (after tracks.add, clips.addMidi, markers.add):

```ts
await ms.markers.fillBefore({ id: "m1", fill: "tomRun" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fillBefore",
  "params": {
    "id": "m1",
    "fill": "tomRun"
  }
}
```

```json
{
  "clips": [
    {
      "id": "c4",
      "lane": 0,
      "length": 4,
      "loop": 4,
      "muted": false,
      "name": "Kit",
      "notes": [
        {
          "length": 1,
          "pitch": 36,
          "start": 0,
          "velocity": 0.8
        },
        {
          "length": 0.3333333333333333,
          "pitch": 42,
          "start": 0,
          "velocity": 0.8
        },
        {
          "length": 0.3333333333333333,
          "pitch": 42,
          "start": 0.3333333333333333,
          "velocity": 0.8
        },
        {
          "length": 0.33333333333333337,
          "pitch": 42,
          "start": 0.6666666666666666,
          "velocity": 0.8
        },
        {
          "length": 0.33333333333333326,
          "pitch": 42,
          "start": 1,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 50,
          "start": 2,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 50,
          "start": 2.25,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 47,
          "start": 2.5,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 47,
          "start": 2.75,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 45,
          "start": 3,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 45,
          "start": 3.25,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 45,
          "start": 3.5,
          "velocity": 0.8
        },
        {
          "length": 0.25,
          "pitch": 45,
          "start": 3.75,
          "velocity": 0.8
        }
      ],
      "pattern": {
        "cycle": 4,
        "text": "bd ~ ~ ~, hh*4 ~ ~, ~ ~ [ht ht mt mt] [lt lt lt lt]"
      },
      "start": 4,
      "type": "midi"
    }
  ],
  "track": "t3"
}
```

Example, Without a drum track it is refused (after markers.add):

```ts
await ms.markers.fillBefore();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.fillBefore",
  "params": {}
}
```

```json
// error 1004
```

### markers.crash

Put a crash cymbal on the first beat of a section, or of every section. The other half of announcing a section: after the fill, the crash. On a drum track the first beat after the marker gets a crash cymbal (note 49), and what the drums already played in that beat stays under it, in a one-beat clip named Crash; the rest of the track is untouched. With no `id` every marker gets one where the drums come in on that beat, so an intro without drums stays quiet, and a section that already starts with a crash is left alone: `clips` is then empty, `track` null and nothing changes. `track` is a trigger track or one with the Drum Machine; left out, the first such track is taken. One undo step. The app has this on a marker's menu as A crash cymbal on. Refused when there is no drum track, when `track` is not one, or when the one section named by `id` already starts with a crash. `markers.fillBefore` writes the fill that leads into it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | no | The marker whose section starts with the crash. Left out: every marker where the drums play on the first beat. (1 to 64 characters) |
| `track` | `TrackId` | no | The drum track. Left out: the first trigger track or track with the Drum Machine. (1 to 64 characters) |

Result: `{ /** The drum track the crashes went on; null when none was written. */ track: string | null; /** The one-beat clips written, in order. */ clips: Clip[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A crash where the chorus starts (after tracks.add, clips.addMidi, markers.add):

```ts
await ms.markers.crash({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.crash",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "clips": [
    {
      "id": "c4",
      "lane": 0,
      "length": 1,
      "muted": false,
      "name": "Crash",
      "notes": [
        {
          "length": 0.5,
          "pitch": 36,
          "start": 0,
          "velocity": 0.7
        },
        {
          "length": 1,
          "pitch": 49,
          "start": 0,
          "velocity": 0.8
        }
      ],
      "start": 8,
      "type": "midi"
    }
  ],
  "track": "t3"
}
```

Example, Without a drum track it is refused (after markers.add):

```ts
await ms.markers.crash();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.crash",
  "params": {}
}
```

```json
// error 1004
```

### markers.turnaround

Turn the bar before a section to the chord that pulls into it. The harmony's way of setting a section up. The last bar of the first clock before the marker gets the dominant seventh of the chord the section starts on (the chord sounding at the marker, or on a clock without chords the tonic of the key there): G7 before a chorus that starts on C. Chords that were written inside that bar are replaced, the section's first chord is written at the marker when none starts there, and with `fit` (the default) the pitched parts playing in that bar have their notes moved onto the new chord, as `clocks.fitParts` does. One undo step. Refused when the marker is at the start, when the clock has neither chords nor a key, or when the bar already holds that dominant in any colour (G13 or G7b9 before C is left as it is).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `fit` | `boolean` | no | Move the notes the parts play in that bar onto the new chord. Default true. |

Result: `{ /** The chord written, by name. */ chord: string; /** Where it starts, in quarters of the clock. */ at: number; /** How many notes were moved onto it. */ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, G7 before a chorus on C (after clocks.writeChords, markers.add):

```ts
await ms.markers.turnaround({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.turnaround",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "at": 4,
  "chord": "G7",
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Chorus",
    "seconds": 4
  },
  "notes": 0
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.turnaround({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.turnaround",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.setChords

Give one section other chords, and move its parts onto them. Try a different progression under a chorus without touching the rest of the song. `chords` is written bar by bar, separated by `|`, by name (`C G | Am | F`) or by their place in the key at the marker (`I | V | vi | IV`, as `clocks.writeChords` reads them). It is repeated to fill the section's bars on the first clock and cut where the section ends, replacing the chords that were there; the chords before and after stay. With `fit` (the default) the notes the pitched parts play in the section are moved onto the new chords, as `clocks.fitParts` does, so the bass, the chords and the tune follow; drums are left. One undo step ("Section chords"). `chords` in the result is every bar as written. The app has this on a marker's menu as Other chords for this section, with progressions of the key to pick from. Refused when the marker starts no section, the section is shorter than a bar, or the text is not chords (places in a key need a key).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `chords` | `string` | yes | The progression, bar by bar. It repeats until the section is full. (1 to 2000 characters) |
| `fit` | `boolean` | no | Move the notes the pitched parts play in the section onto the new chords. Default true. |

Result: `{ /** Every bar of the section as written. */ chords: string; /** How many notes were moved onto the new chords. */ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clocks.changed`

Example, A chorus on IV I V vi (after clocks.setKey, clocks.writeChords, clips.addMidi, markers.add):

```ts
await ms.markers.setChords({ id: "m1", chords: "IV | I | V | vi" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.setChords",
  "params": {
    "id": "m1",
    "chords": "IV | I | V | vi"
  }
}
```

```json
{
  "chords": "IV | I | V | vi",
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Chorus",
    "seconds": 8
  },
  "notes": 0
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.setChords({ id: "m9", chords: "C" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.setChords",
  "params": {
    "id": "m9",
    "chords": "C"
  }
}
```

```json
// error 1001
```

### markers.pickup

Lead one track into a section: three notes that walk up to its first note there. A pickup is the few notes a player adds before the bar line so a section does not start cold. The track gets three eighth notes in the last beat and a half before the marker, walking up the scale into the first note it plays in the section (the top note when it starts on a chord; the note must start within the section's first bar). The scale is the key at the marker, or on a clock without a key the major or minor scale of the chord sounding there. What the track played in that beat and a half is cut away, and the notes go in a new clip named "Pickup", a little softer than the note they lead to. One undo step. Refused for a track that is not a pitched MIDI track, when the track plays nothing in the section's first bar, when there is no room before the marker, and when the clock has neither a key nor chords.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `track` | `TrackId` | yes | The pitched MIDI track that plays the pickup. (1 to 64 characters) |

Result: `{ track: TrackId; /** The new clip with the three notes. */ clip: Clip; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, Walk up to the chorus's first note (after clocks.setKey, clips.addMidi, markers.add):

```ts
await ms.markers.pickup({ id: "m1", track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.pickup",
  "params": {
    "id": "m1",
    "track": "drums"
  }
}
```

```json
{
  "clip": {
    "id": "c2",
    "lane": 0,
    "length": 1.5,
    "muted": false,
    "name": "Pickup",
    "notes": [
      {
        "length": 0.5,
        "pitch": 62,
        "start": 0,
        "velocity": 0.56
      },
      {
        "length": 0.5,
        "pitch": 64,
        "start": 0.5,
        "velocity": 0.64
      },
      {
        "length": 0.5,
        "pitch": 65,
        "start": 1,
        "velocity": 0.72
      }
    ],
    "start": 2.5,
    "type": "midi"
  },
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Chorus",
    "seconds": 2
  },
  "track": "drums"
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.pickup({ id: "m9", track: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.pickup",
  "params": {
    "id": "m9",
    "track": "drums"
  }
}
```

```json
// error 1001
```

### markers.buildInto

Make the bars before a marker grow louder, so its section arrives on a build. The opposite of a break: the music swells into the section. The notes in the last `bars` bars (1 to 4, default 1) of the first clock before the marker get louder as the marker comes closer, from 55 percent of their velocity at the start of the stretch to 110 percent just before the marker. MIDI clips there are cut at the stretch's edges and a linked piece is unlinked, so the same clip elsewhere stays as it was; clips written as a pattern and audio clips are left alone. One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. Calling it again deepens the build.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the build leads into. (1 to 64 characters) |
| `bars` | `number` | no | How many bars the build takes. Default 1. (≥ 1, ≤ 4) |

Result: `{ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The bar before the chorus grows louder (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.buildInto({ id: "m2" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.buildInto",
  "params": {
    "id": "m2"
  }
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m2",
    "name": "Chorus",
    "seconds": 4
  },
  "notes": 8
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.buildInto({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.buildInto",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.scaleVelocities

Make a whole section play softer or louder. Dynamics by section: a verse that sits under its chorus, a last chorus that lifts. Every note in the section (from the marker to the next one, or to the end of the last clip) has its velocity multiplied by `factor`, kept between 0.02 and 1: 0.8 is a little softer, 0.6 much softer, 1.25 louder. MIDI clips are cut at the section's edges and a linked piece is unlinked, so the same clip in another section stays as it was; clips written as a pattern and audio clips are left alone (for those, use `markers.fadeSection` or a gain lane). One undo step. `notes` is how many notes changed: 0 when no notes play there, and then no undo step is taken. For a swell over a bar or two, see `markers.buildInto`.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `factor` | `number` | yes | What each velocity is multiplied by: under 1 softer, over 1 louder. (≥ 0.25, ≤ 2) |

Result: `{ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The verse plays softer (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.scaleVelocities({ id: "m1", factor: 0.8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.scaleVelocities",
  "params": {
    "id": "m1",
    "factor": 0.8
  }
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Verse",
    "seconds": 2
  },
  "notes": 8
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.scaleVelocities({ id: "m9", factor: 0.8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.scaleVelocities",
  "params": {
    "id": "m9",
    "factor": 0.8
  }
}
```

```json
// error 1001
```

### markers.doubleOctave

Double a section's parts an octave up. A chorus that should sound bigger than the verse before it, without adding a track: every note the chosen parts play in the section gets a copy an octave above, at four fifths of its velocity. A note that already has its octave above at the same moment, or is itself the upper note of such a pair, is left alone, so calling again adds nothing. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many were added: 0 when there was nothing to double, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `tracks` | `TrackId[]` | no | Only these tracks are doubled. Left out, every pitched MIDI track whose notes in the section average C3 (48) or higher, so the bass stays single. (at least 1 item, each 1 to 64 characters) |

Result: `{ /** How many notes were added. */ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The verse's notes get their octave above (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.doubleOctave({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.doubleOctave",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Verse",
    "seconds": 2
  },
  "notes": 8
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.doubleOctave({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.doubleOctave",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.swapParts

Two tracks trade what they play in one section. The keys take the guitar's line for the bridge and the guitar takes the keys' part: both tracks' clips are cut at the section's edges and the pieces inside change tracks, while everything outside the section stays where it is. A track with nothing in the section simply receives the other one's part. `tracks.swapClips` does the same over the whole song. One undo step. `clips` is how many clips changed tracks. Refused when the marker starts no section, when the tracks do not hold MIDI or follow different clocks, when one is a drum track and the other plays notes, or when neither has a clip in the section.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `track` | `TrackId` | yes | One of the two tracks. (1 to 64 characters) |
| `with` | `TrackId` | yes | The track it trades with. (1 to 64 characters) |

Result: `{ /** How many clips changed tracks. */ clips: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, A new keys track takes the first track's line for the verse (after tracks.add, clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.swapParts({ id: "m1", track: "drums", with: "t3" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.swapParts",
  "params": {
    "id": "m1",
    "track": "drums",
    "with": "t3"
  }
}
```

```json
{
  "clips": 1,
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Verse",
    "seconds": 2
  }
}
```

Example, An unknown marker is not found (after tracks.add):

```ts
await ms.markers.swapParts({ id: "m9", track: "drums", with: "t3" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.swapParts",
  "params": {
    "id": "m9",
    "track": "drums",
    "with": "t3"
  }
}
```

```json
// error 1001
```

### markers.turnChords

Play a section's chords in another shape. A second verse that should not sound like the first, with the harmony unchanged: the chords the chosen parts play in the section are turned as `clips.turnChords` does. `up` and `down` move each chord one inversion (the lowest note goes up an octave, or the highest comes down), `open` spreads each chord by dropping its second note from the top an octave, `close` brings each back within an octave, and `smooth` moves each chord the least from the one before it. Single notes are not chords and stay, so a bass line or a melody is untouched. Clips are cut at the section's edges and unlinked; clips written as a pattern and looped clips stay as they are. One undo step. `notes` is how many moved: 0 when no chord plays in the section, and then no undo step is taken. Refused when the marker starts no section or a named track is a drum track or holds no MIDI.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `direction` | `"up" \| "down" \| "smooth" \| "open" \| "close"` | no | `up`, `down`, `smooth`, `open` or `close`. Default `up`. (one of "up", "down", "smooth", "open", "close") |
| `tracks` | `TrackId[]` | no | Only these tracks. Left out, every pitched MIDI track. (at least 1 item, each 1 to 64 characters) |

Result: `{ /** How many notes moved. */ notes: number; marker: Marker; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The verse's chord one inversion higher (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.turnChords({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.turnChords",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "marker": {
    "colour": null,
    "end": null,
    "id": "m1",
    "name": "Verse",
    "seconds": 2
  },
  "notes": 1
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.turnChords({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.turnChords",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.sketchSong

Turn one section into the sketch of a whole song. Start from a loop with every part playing, marked as a section. Five copies follow it and the six sections are named Intro, Verse, Chorus, Breakdown, Chorus and Outro, with parts sitting out: no drums and no bass in the intro, no lead in the verse, no drums and no lead in the breakdown, no drums in the outro. A part sits out by having its clips in that section muted, the way `markers.muteTrack` does it, so `markers.muteTrack` brings it back or sends another out. Drums are trigger tracks and tracks with a Drum Machine; the bass is the MIDI track with the lowest notes and the lead the one with the highest, when enough other parts remain. A section is never left silent. That is the form `song`. `long` gives eight sections (Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro; the bridge plays without drums or lead) and `dance` seven (Intro, Build, Drop, Break, Build, Drop, Outro), where the bass waits for each drop, the lead joins in the builds and the break has no drums. What came after the section moves later. Refused when fewer than two tracks have clips in the section. One undo step. With `sections` the layout is your own: one copy of the section per name, in order (`["Intro", "Verse", "Pre-chorus", "Chorus", "Solo", "Chorus", "Outro"]`), with parts sitting out by the word each name starts with (Intro, Verse, Breakdown, Bridge, Break, Build, Pre, Outro, Ending, as `markers.arrangeByName` reads them); any other name, such as Chorus or Solo, keeps every part, and sections of one name share a colour. When the clock has a key and the section has chords, a section named Pre-chorus takes chords that climb to the one leading home (ii, IV, V, V in a major key) and a Bridge the bridge's (vi, IV, ii, V), with the parts moved onto them as `markers.setChords` does, and in a section named Solo the lead plays a tune of its own as `markers.solo` writes it; the stock forms follow the same rule. In the app this is A form of your own on the same menu.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `MarkerId` | yes | The marker the section starts at. (1 to 64 characters) |
| `form` | `"song" \| "long" \| "dance"` | no | The layout of the song. Default song. (one of "song", "long", "dance") |
| `sections` | `string[]` | no | A layout of your own in place of `form`: the names of the sections in order, 2 to 24 of them. Parts sit out by the word each name starts with, as `markers.arrangeByName` reads them. (at least 2 items, each 1 to 60 characters) |

Result: `{ /** The sections' markers, in order. */ markers: Marker[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `markers.changed`, `clips.changed`

Example, A loop becomes six sections (after clips.addMidi, tracks.add, clips.addMidi, markers.add):

```ts
await ms.markers.sketchSong({ id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.sketchSong",
  "params": {
    "id": "m1"
  }
}
```

```json
{
  "markers": [
    {
      "id": "m1",
      "seconds": 0,
      "name": "Intro",
      "colour": 0,
      "end": null
    },
    {
      "id": "m6",
      "seconds": 2,
      "name": "Verse",
      "colour": 1,
      "end": null
    },
    {
      "id": "m5",
      "seconds": 4,
      "name": "Chorus",
      "colour": 2,
      "end": null
    },
    {
      "id": "m4",
      "seconds": 6,
      "name": "Breakdown",
      "colour": 3,
      "end": null
    },
    {
      "id": "m3",
      "seconds": 8,
      "name": "Chorus",
      "colour": 2,
      "end": null
    },
    {
      "id": "m2",
      "seconds": 10,
      "name": "Outro",
      "colour": 0,
      "end": null
    }
  ]
}
```

Example, An unknown marker is not found:

```ts
await ms.markers.sketchSong({ id: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.sketchSong",
  "params": {
    "id": "m9"
  }
}
```

```json
// error 1001
```

### markers.arrangeByName

Let parts sit out in each section by what the section is called. For a song whose parts all play from start to end (a chart written with `clocks.writeChart` and a part on every track from `clips.partsFromChords`): the sections' names say who sits out where, as `markers.sketchSong` arranges its sections. A section whose marker's name starts with one of these words, in any case, loses parts: Intro has no drums and no bass; Verse has no lead; Breakdown, Bridge and Break have no drums and no lead; Build and Pre (as in Pre-chorus) have no bass; Outro and Ending have no drums. Chorus, Hook, Drop, Refrain and names it does not know keep everything. The parts are told over the whole song: the drum tracks, the pitched MIDI track with the lowest notes (a mean under C3) as the bass, and the one with the highest as the lead, when a third pitched part is left to carry a verse. A part's clips are cut at the section's edges and muted there, as `markers.muteTrack` does, so nothing is removed. Parts are only taken out, never brought back, and a section is never left silent, so calling it again changes nothing. One undo step; none when nothing changes. Refused with 1004 when no marker with a name starts a section or fewer than two tracks play.

No parameters.

Result: `{ /** How many clips or pieces were muted. */ clips: number; /** The sections that changed, in song order. */ sections: { marker: MarkerId; name: string; /** The tracks that now sit out in the section. */ out: TrackId[]; }[]; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The bass waits for the chorus (after tracks.add, clips.addMidi, clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.arrangeByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.arrangeByName",
  "params": {}
}
```

```json
{
  "clips": 1,
  "sections": [
    {
      "marker": "m1",
      "name": "Intro",
      "out": [
        "drums"
      ]
    }
  ]
}
```

Example, A song without sections is refused:

```ts
await ms.markers.arrangeByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.arrangeByName",
  "params": {}
}
```

```json
// error 1004
```

### markers.dynamicsByName

Set how hard each section plays by what the section is called. A song whose every section is played at one strength sounds flat however it is arranged. This reads the section names (the word each starts with, in any case) and sets the note velocities to match: the choruses are the measure, as is any section whose name says nothing (a Chorus, Refrain, Hook or Drop is never changed), a Pre-chorus or Build plays at 0.9 of them, a Verse at 0.82, a Bridge at 0.78, an Intro, Outro or Ending at 0.75 and a Breakdown or Break at 0.72. Each such section's notes are scaled by one `gain`, so the accents inside it keep their shape, as `markers.scaleVelocities` does for one section. A section already within a few percent of its level is left alone, so calling it again changes nothing: `notes` is then 0 and no undo step is made. Only plain notes move: clips written as a pattern stay as they are, and so do audio clips. One undo step. The app has this on the timeline's menu as Play the sections softer or louder by their names. Refused when no section name has a level below the chorus's, or when no section at full level holds notes to measure against. `markers.arrangeByName` is the companion that lets parts sit out.

No parameters.

Result: `{ /** How many notes changed. */ notes: number; /** The sections that changed, in song order. */ sections: { marker: MarkerId; name: string; /** What the section's velocities were multiplied by. */ gain: number; }[]; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The verse comes down under the chorus (after clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.dynamicsByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.dynamicsByName",
  "params": {}
}
```

```json
{
  "notes": 1,
  "sections": [
    {
      "gain": 0.82,
      "marker": "m1",
      "name": "Verse"
    }
  ]
}
```

Example, A song without sections is refused:

```ts
await ms.markers.dynamicsByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.dynamicsByName",
  "params": {}
}
```

```json
// error 1004
```

### markers.varyByName

Set the verses and the last chorus apart by their names. Parts written from a chart play every verse alike and every chorus alike. This uses the section tools in one step, going by the names of the markers: every section named Verse has its drums thinned to the kick and snare (`simpleDrums`, as `markers.drumFeel` with `simple`); a later Verse whose pitched parts play note for note what the first Verse plays has its chords turned an inversion higher (`turnedChords`, as `markers.turnChords`); every section named Chorus, Refrain or Hook has its hi-hats moved to the ride cymbal (`rideCymbal`, as `markers.drumFeel` with `ride`); and when two or more sections are so named, the last of them gets a stop in the bar before it (`stop`, as `markers.breakBefore` with `stop`) and its parts doubled an octave up (`doubled`, as `markers.doubleOctave`). `sections` lists each change made, in order. Calling it again finds nothing left to do: `sections` is then empty and no undo step is taken. One undo step otherwise. Refused when no section is named for a verse or a chorus.

No parameters.

Result: `{ /** The changes made, one row each. */ sections: Array<{ marker: MarkerId; /** The section's name. */ name: string; change: "simpleDrums" | "turnedChords" | "rideCymbal" | "stop" | "doubled"; }>; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `clips.changed`

Example, The verse's drums come down to the kick and snare (after tracks.add, clips.addMidi, markers.add, markers.add):

```ts
await ms.markers.varyByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.varyByName",
  "params": {}
}
```

```json
{
  "sections": [
    {
      "change": "simpleDrums",
      "marker": "m1",
      "name": "Verse"
    }
  ]
}
```

Example, A song without a verse or a chorus is refused:

```ts
await ms.markers.varyByName();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "markers.varyByName",
  "params": {}
}
```

```json
// error 1004
```

### mixer.controls

List a strip's controls: its faders, knobs and toggles, with their units and values. Audio and MIDI tracks have gain (dB), pan, mute, solo and a knob per send in use; buses and master gain, pan and mute; VCA groups gain and mute. An extension's track kind declares its own list, and any parameter can be pinned.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/controls` with arguments `strip`

Example, A synth track's controls:

```ts
await ms.mixer.controls({ strip: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.controls",
  "params": {
    "strip": "bells"
  }
}
```

```json
{
  "strip": "bells",
  "controls": [
    {
      "id": "gain",
      "label": "Volume",
      "kind": "fader",
      "unit": "dB",
      "min": 0,
      "max": 4,
      "default": 0.8,
      "target": "gain",
      "main": true,
      "value": 0.8,
      "automated": false,
      "source": "built-in",
      "learned": "",
      "mid": 1
    },
    {
      "id": "pan",
      "label": "Pan",
      "kind": "knob",
      "unit": "",
      "min": -1,
      "max": 1,
      "default": 0,
      "target": "pan",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "mute",
      "label": "Mute",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "mute",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "solo",
      "label": "Solo",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "solo",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    }
  ]
}
```

Example, An unknown strip is not found:

```ts
await ms.mixer.controls({ strip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.controls",
  "params": {
    "strip": "nope"
  }
}
```

```json
// error 1001
```

### mixer.setControl

Move a control. Follows link groups; undoable; values outside the range are clamped.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |
| `control` | `string` | yes | The control's id, from mixer.controls. (1 to 200 characters) |
| `value` | `number` | yes | The new value, in the control's range (toggles: min or max). |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/setControl` with arguments `strip`, `control`, `value`

Sends: `mixer.changed`

Example, Pull the bells down to half:

```ts
await ms.mixer.setControl({ strip: "bells", control: "gain", value: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setControl",
  "params": {
    "strip": "bells",
    "control": "gain",
    "value": 0.5
  }
}
```

```json
{
  "strip": "bells",
  "controls": [
    {
      "id": "gain",
      "label": "Volume",
      "kind": "fader",
      "unit": "dB",
      "min": 0,
      "max": 4,
      "default": 0.8,
      "target": "gain",
      "main": true,
      "value": 0.5,
      "automated": false,
      "source": "built-in",
      "learned": "",
      "mid": 1
    },
    {
      "id": "pan",
      "label": "Pan",
      "kind": "knob",
      "unit": "",
      "min": -1,
      "max": 1,
      "default": 0,
      "target": "pan",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "mute",
      "label": "Mute",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "mute",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "solo",
      "label": "Solo",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "solo",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    }
  ]
}
```

Example, An unknown control is not found:

```ts
await ms.mixer.setControl({ strip: "bells", control: "wobble", value: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setControl",
  "params": {
    "strip": "bells",
    "control": "wobble",
    "value": 1
  }
}
```

```json
// error 1001
```

### mixer.pinControl

Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |
| `control` | `ControlSpec` | yes | The control. |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, Put the synth's tone on the strip:

```ts
await ms.mixer.pinControl({ strip: "bells", control: {target: "param:0:tone"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.pinControl",
  "params": {
    "strip": "bells",
    "control": {
      "target": "param:0:tone"
    }
  }
}
```

```json
{
  "strip": "bells",
  "controls": [
    {
      "id": "gain",
      "label": "Volume",
      "kind": "fader",
      "unit": "dB",
      "min": 0,
      "max": 4,
      "default": 0.8,
      "target": "gain",
      "main": true,
      "value": 0.8,
      "automated": false,
      "source": "built-in",
      "learned": "",
      "mid": 1
    },
    {
      "id": "pan",
      "label": "Pan",
      "kind": "knob",
      "unit": "",
      "min": -1,
      "max": 1,
      "default": 0,
      "target": "pan",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "mute",
      "label": "Mute",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "mute",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "solo",
      "label": "Solo",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "solo",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "param:0:tone",
      "label": "Tone",
      "kind": "knob",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0.25,
      "target": "param:0:tone",
      "main": false,
      "value": 0.25,
      "automated": false,
      "source": "pinned",
      "learned": ""
    }
  ]
}
```

Example, A parameter that isn't there:

```ts
await ms.mixer.pinControl({ strip: "bells", control: {target: "param:0:nope"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.pinControl",
  "params": {
    "strip": "bells",
    "control": {
      "target": "param:0:nope"
    }
  }
}
```

```json
// error 1004
```

### mixer.unpinControl

Remove a pinned control.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |
| `control` | `string` | yes | The control's id, from mixer.controls. (1 to 200 characters) |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/unpinControl` with arguments `strip`, `control`

Sends: `mixer.changed`

Example, Take the tone knob off again (after mixer.pinControl):

```ts
await ms.mixer.unpinControl({ strip: "bells", control: "param:0:tone" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.unpinControl",
  "params": {
    "strip": "bells",
    "control": "param:0:tone"
  }
}
```

```json
{
  "strip": "bells",
  "controls": [
    {
      "id": "gain",
      "label": "Volume",
      "kind": "fader",
      "unit": "dB",
      "min": 0,
      "max": 4,
      "default": 0.8,
      "target": "gain",
      "main": true,
      "value": 0.8,
      "automated": false,
      "source": "built-in",
      "learned": "",
      "mid": 1
    },
    {
      "id": "pan",
      "label": "Pan",
      "kind": "knob",
      "unit": "",
      "min": -1,
      "max": 1,
      "default": 0,
      "target": "pan",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "mute",
      "label": "Mute",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "mute",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    },
    {
      "id": "solo",
      "label": "Solo",
      "kind": "toggle",
      "unit": "",
      "min": 0,
      "max": 1,
      "default": 0,
      "target": "solo",
      "main": false,
      "value": 0,
      "automated": false,
      "source": "built-in",
      "learned": ""
    }
  ]
}
```

### mixer.declareControls

Give a track its own controls, replacing the built-in ones: what an extension's track kind uses. Values of port: and value: targets are kept with the project and handed to the extension that owns the port. Not undoable; the declaring extension sets them again when it starts.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |
| `controls` | `ControlSpec[]` | yes | The controls, first fader is the main one unless one says main. |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, A light: intensity in percent:

```ts
await ms.mixer.declareControls({ strip: "bells", controls: [{id: "intensity", label: "Intensity", kind: "fader", unit: "%", min: 0, max: 100, target: "port:dmx:1"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.declareControls",
  "params": {
    "strip": "bells",
    "controls": [
      {
        "id": "intensity",
        "label": "Intensity",
        "kind": "fader",
        "unit": "%",
        "min": 0,
        "max": 100,
        "target": "port:dmx:1"
      }
    ]
  }
}
```

```json
{
  "strip": "bells",
  "controls": [
    {
      "id": "intensity",
      "label": "Intensity",
      "kind": "fader",
      "unit": "%",
      "min": 0,
      "max": 100,
      "default": 0,
      "target": "port:dmx:1",
      "main": true,
      "value": 0,
      "automated": false,
      "source": "declared",
      "learned": ""
    }
  ]
}
```

### mixer.groups

List every group, parents before their children.

No parameters.

Result: `{ groups: Group[]; }`

OSC: `/signalbox/mixer/groups`

Example, A new project's Main group:

```ts
await ms.mixer.groups();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.groups",
  "params": {}
}
```

```json
{
  "groups": [
    {
      "id": "main",
      "name": "Main",
      "kind": "sum",
      "link": false,
      "members": [
        "drums",
        "bells"
      ],
      "output": "out:1-2",
      "port": "",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "intensity": 1,
      "colour": 0,
      "holdsAudio": true,
      "holdsSignal": false,
      "clock": "a"
    }
  ]
}
```

### mixer.addGroup

Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `name` | `string` | no | Shown on its strip. (up to 200 characters) |
| `kind` | `"sum" \| "vca" \| "link"` | no | sum (default): the children's audio runs through the group's effects and fader. vca: no audio of its own; its fader scales the children. link: a vca group with link on, so the children move together. (one of "sum", "vca", "link") |
| `members` | `StripId[]` | no | Tracks and groups to put in it. (each 1 to 64 characters) |

Result: `Group`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, A drum group:

```ts
await ms.mixer.addGroup({ name: "Drums", members: ["drums", "bells"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addGroup",
  "params": {
    "name": "Drums",
    "members": [
      "drums",
      "bells"
    ]
  }
}
```

```json
{
  "id": "g1",
  "name": "Drums",
  "kind": "sum",
  "link": false,
  "members": [
    "drums",
    "bells"
  ],
  "output": "main",
  "port": "",
  "gain": 1,
  "pan": 0,
  "muted": false,
  "intensity": 1,
  "colour": 0,
  "holdsAudio": true,
  "holdsSignal": false,
  "clock": "a"
}
```

Example, A VCA for the band:

```ts
await ms.mixer.addGroup({ name: "Band", kind: "vca", members: ["drums"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addGroup",
  "params": {
    "name": "Band",
    "kind": "vca",
    "members": [
      "drums"
    ]
  }
}
```

```json
{
  "id": "g1",
  "name": "Band",
  "kind": "vca",
  "link": false,
  "members": [
    "drums"
  ],
  "output": "main",
  "port": "",
  "gain": 1,
  "pan": 0,
  "muted": false,
  "intensity": 1,
  "colour": 0,
  "holdsAudio": true,
  "holdsSignal": false,
  "clock": "a"
}
```

Example, Members must exist:

```ts
await ms.mixer.addGroup({ members: ["nope"] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addGroup",
  "params": {
    "members": [
      "nope"
    ]
  }
}
```

```json
// error 1004
```

### mixer.updateGroup

Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour. Members not listed move out to where the group goes; listed ones move in.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `group` | `GroupId` | yes | The group. (1 to 64 characters) |
| `name` | `string` | no | New name. (up to 200 characters) |
| `members` | `StripId[]` | no | Its children: listed strips move in, others move out to where the group goes. (each 1 to 64 characters) |
| `gain` | `number` | no | Fader, linear 0 to 4. (≥ 0, ≤ 4) |
| `muted` | `boolean` | no | Mute the group (and so everything inside). |
| `colour` | `number` | no | 0 to 5. (≥ 0, ≤ 5) |
| `kind` | `"sum" \| "vca"` | no | sum or vca. (one of "sum", "vca") |
| `link` | `boolean` | no | Children move together. |
| `output` | `Output` | no | Where it goes. (1 to 64 characters) |
| `port` | `string` | no | Signal port for signal tracks inside that have none; empty for none. (up to 200 characters) |
| `pan` | `number` | no | -1 to 1 (sum groups). (≥ -1, ≤ 1) |
| `intensity` | `number` | no | 0 to 1: scales the level lanes of signal tracks inside. (≥ 0, ≤ 1) |

Result: `Group`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, Pull a group down (after mixer.addGroup):

```ts
await ms.mixer.updateGroup({ group: "g1", gain: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.updateGroup",
  "params": {
    "group": "g1",
    "gain": 0.5
  }
}
```

```json
{
  "id": "g1",
  "name": "Group 1",
  "kind": "sum",
  "link": false,
  "members": [
    "drums"
  ],
  "output": "main",
  "port": "",
  "gain": 0.5,
  "pan": 0,
  "muted": false,
  "intensity": 1,
  "colour": 0,
  "holdsAudio": true,
  "holdsSignal": false,
  "clock": "a"
}
```

Example, An unknown group:

```ts
await ms.mixer.updateGroup({ group: "g9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.updateGroup",
  "params": {
    "group": "g9"
  }
}
```

```json
// error 1001
```

Example, A group cannot go into itself:

```ts
await ms.mixer.updateGroup({ group: "main", output: "main" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.updateGroup",
  "params": {
    "group": "main",
    "output": "main"
  }
}
```

```json
// error 1004
```

### mixer.duplicateGroup

Make a second copy of a group with everything inside it. The copy holds a copy of every track in the group, with its clips, sounds, settings, sends and automation, and of every group nested in it. It goes where the original goes. Names get the next free number (`Drums 2`), and the copied tracks sit after the group's last track. Clips are copies with ids of their own. One undo step. Use it to try another arrangement of a whole section of the band, or to layer a second set of the same parts.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `group` | `GroupId` | yes | The group. (1 to 64 characters) |
| `clips` | `boolean` | no | False for the same tracks with no clips. Default true. |

Result: `Group`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1005 Limit reached (Too many clocks or tracks.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/duplicateGroup` with arguments `group`

Sends: `mixer.changed`

Example, A second drum group (after mixer.addGroup):

```ts
await ms.mixer.duplicateGroup({ group: "g1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.duplicateGroup",
  "params": {
    "group": "g1"
  }
}
```

```json
{
  "id": "g2",
  "name": "Drums 2",
  "kind": "sum",
  "link": false,
  "members": [
    "t3"
  ],
  "output": "main",
  "port": "",
  "gain": 1,
  "pan": 0,
  "muted": false,
  "intensity": 1,
  "colour": 0,
  "holdsAudio": true,
  "holdsSignal": false,
  "clock": "a"
}
```

Example, An unknown group is not found:

```ts
await ms.mixer.duplicateGroup({ group: "g9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.duplicateGroup",
  "params": {
    "group": "g9"
  }
}
```

```json
// error 1001
```

### mixer.removeGroup

Remove a group: its children move to where it went; sends to it turn off.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `group` | `GroupId` | yes | The group. (1 to 64 characters) |

Result: `{ removed: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/removeGroup` with arguments `group`

Sends: `mixer.changed`

Example, Remove a group (after mixer.addGroup):

```ts
await ms.mixer.removeGroup({ group: "g1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeGroup",
  "params": {
    "group": "g1"
  }
}
```

```json
{
  "removed": true
}
```

### mixer.learn

Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | no | The strip; leave out to cancel learning. (1 to 64 characters) |
| `control` | `string` | no | The control's id, from mixer.controls. (1 to 200 characters) |

Result: `{ learning: boolean; strip?: StripId; control?: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/learn` with arguments `strip`, `control`

Sends: `mixer.changed`

Example, Learn the bells' fader:

```ts
await ms.mixer.learn({ strip: "bells", control: "gain" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.learn",
  "params": {
    "strip": "bells",
    "control": "gain"
  }
}
```

```json
{
  "learning": true,
  "strip": "bells",
  "control": "gain"
}
```

### mixer.oscControl

Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn. OSC learn. Any OSC message Signalbox receives at an address that is not one of its own (so not under `/signalbox/`) arrives here with its first number as the value: a fader on a phone or tablet layout sends `/1/fader1 0.5`, say. While a control is waiting to learn (`mixer.learn`, or MIDI learn in the app) the address becomes its source, in place of any MIDI controller it had. After that a value from 0 to 1 moves the control over its whole range, and a toggle is on from 0.5 up. Learned addresses are saved with the project, show as `osc /1/fader1` in `mixer.controls`, and `mixer.unlearn` forgets them. Call this method directly to move learned controls from an extension.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `address` | `string` | yes | The OSC address, starting with a slash. (2 to 200 characters) |
| `value` | `number` | no | Where the fader is, from 0 to 1. A button sends 1 for down and 0 for up. (≥ 0, ≤ 1) |

Result: `{ address: string; /** A control was waiting and now follows this address. */ learned: boolean; /** A control that follows this address moved. */ moved: boolean; }`

OSC: not available.

Example, A fader nothing has learned yet:

```ts
await ms.mixer.oscControl({ address: "/1/fader1", value: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.oscControl",
  "params": {
    "address": "/1/fader1",
    "value": 0.5
  }
}
```

```json
{
  "address": "/1/fader1",
  "learned": false,
  "moved": false
}
```

### mixer.unlearn

Forget the MIDI control learned for a control.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The strip. (1 to 64 characters) |
| `control` | `string` | yes | The control's id, from mixer.controls. (1 to 200 characters) |

Result: `StripControls`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/unlearn` with arguments `strip`, `control`

Sends: `mixer.changed`

Example, Nothing learned:

```ts
await ms.mixer.unlearn({ strip: "bells", control: "gain" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.unlearn",
  "params": {
    "strip": "bells",
    "control": "gain"
  }
}
```

```json
// error 1001
```

### mixer.meters

Read every strip's meters, each sum group's loudness and the mix outputs' loudness. Poll it 10 to 30 times a second for a live display. Levels are dBFS; loudness is LUFS. Sum groups carry a loudness object (vca groups have no audio of their own); loudness is the mix outputs'.

No parameters.

Result: `Meters`

OSC: `/signalbox/mixer/meters`

Example, Meters before playing:

```ts
await ms.mixer.meters();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.meters",
  "params": {}
}
```

```json
{
  "strips": [
    {
      "strip": "drums",
      "peak": [
        -144,
        -144
      ],
      "rms": [
        -144,
        -144
      ],
      "clipped": false
    }
  ],
  "loudness": {
    "momentary": -144,
    "shortTerm": -144,
    "integrated": -144,
    "maxMomentary": -144,
    "maxShortTerm": -144,
    "range": 0,
    "maxPeak": -144,
    "truePeak": -144,
    "maxTruePeak": -144,
    "correlation": 0,
    "width": 0,
    "balance": 0
  }
}
```

### mixer.resetMeters

Clear the clip lights and start the loudness measurements again: every one, or one strip's.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | no | Only this one: "mix" for the mix outputs, or a sum group's id. Leave out for every meter. (1 to 64 characters) |

Result: `{ reset: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/resetMeters` with arguments `strip`

Example, Start measuring again:

```ts
await ms.mixer.resetMeters();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.resetMeters",
  "params": {}
}
```

```json
{
  "reset": true
}
```

Example, No such group:

```ts
await ms.mixer.resetMeters({ strip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.resetMeters",
  "params": {
    "strip": "nope"
  }
}
```

```json
// error 1001
```

### mixer.loudness

Read the full loudness meter of the mix outputs or of a sum group. Integrated loudness, loudness range and the maxima count from the last mixer.resetMeters for that strip (or for every strip). Tracks and vca groups have no loudness meter.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | no | "mix" (the default) for the mix outputs, or a sum group's id ("master" is the main group). (1 to 64 characters) |

Result: `{ /** "mix" or the group's id. */ strip: string; loudness: LoudnessMeter; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/loudness` with arguments `strip`

Example, The main group before playing:

```ts
await ms.mixer.loudness({ strip: "main" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.loudness",
  "params": {
    "strip": "main"
  }
}
```

```json
{
  "strip": "main",
  "loudness": {
    "momentary": -144,
    "shortTerm": -144,
    "integrated": -144,
    "maxMomentary": -144,
    "maxShortTerm": -144,
    "range": 0,
    "maxPeak": -144,
    "truePeak": -144,
    "maxTruePeak": -144,
    "correlation": 0,
    "width": 0,
    "balance": 0
  }
}
```

Example, A track has no loudness meter:

```ts
await ms.mixer.loudness({ strip: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.loudness",
  "params": {
    "strip": "drums"
  }
}
```

```json
// error 1001
```

### mixer.spectrum

Read the spectrum of the mix outputs, a sum group or a track, now. How much of each pitch range is in the signal over the last 4096 samples (85 ms at 48 kHz): one level per band, in dBFS, with the bands spaced evenly in pitch from 20 Hz to 20 kHz. Each band reads its strongest frequency, so a full-scale sine reads 0 and silence -120. Read it a few times a second to draw an analyzer. A track's spectrum is taken after its effects and before its fader, so it does not move with the volume. Vca groups have no spectrum.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | no | "mix" (the default) for the mix outputs, a sum group's id or a track's id. (1 to 64 characters) |
| `bands` | `number` | no | How many bands, 8 to 256 (other values are brought into that range). |

Result: `{ /** "mix" or the group's id. */ strip: string; /** The engine's sample rate, Hz. */ sampleRate: number; /** The centre of each band, Hz, low to high. */ frequencies: number[]; /** The level of each band, dBFS (-120 for nothing). */ levels: number[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Eight bands of the main group before playing:

```ts
await ms.mixer.spectrum({ strip: "main", bands: 8 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.spectrum",
  "params": {
    "strip": "main",
    "bands": 8
  }
}
```

```json
{
  "strip": "main",
  "sampleRate": 48000,
  "frequencies": [
    30.8,
    73,
    173.2,
    410.7,
    973.9,
    2309.6,
    5476.8,
    12987.6
  ],
  "levels": [
    -120,
    -120,
    -120,
    -120,
    -120,
    -120,
    -120,
    -120
  ]
}
```

Example, A strip that is not there has no spectrum:

```ts
await ms.mixer.spectrum({ strip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.spectrum",
  "params": {
    "strip": "nope"
  }
}
```

```json
// error 1001
```

### mixer.setSlotBypass

Bypass a slot, or bring it back. A bypassed effect passes its input through and is not run; a bypassed instrument goes silent. The change glides over about 10 ms. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track, bus or "master". (1 to 64 characters) |
| `slot` | `number` | yes | Track slots 0 (instrument) and up, bus slots 0 and up. (≥ 0, ≤ 127) |
| `bypass` | `boolean` | yes | True to bypass. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/setSlotBypass` with arguments `strip`, `slot`, `bypass`

Sends: `mixer.changed`

Example, Bypass the bells' instrument:

```ts
await ms.mixer.setSlotBypass({ strip: "bells", slot: 0, bypass: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotBypass",
  "params": {
    "strip": "bells",
    "slot": 0,
    "bypass": true
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    true,
    false,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ]
}
```

Example, A slot that isn't there:

```ts
await ms.mixer.setSlotBypass({ strip: "master", slot: 4, bypass: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotBypass",
  "params": {
    "strip": "master",
    "slot": 4,
    "bypass": true
  }
}
```

```json
// error 1004
```

### mixer.setSlotMix

Set how much of a slot's effect to hear (wet/dry). Glides over about 10 ms. Has no effect on an instrument slot. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track, bus or "master". (1 to 64 characters) |
| `slot` | `number` | yes | Track slots 0 (instrument) and up, bus slots 0 and up. (≥ 0, ≤ 127) |
| `mix` | `number` | yes | 0 (dry: the effect's input) to 1 (wet: its output, the default). (≥ 0, ≤ 1) |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/setSlotMix` with arguments `strip`, `slot`, `mix`

Sends: `mixer.changed`

Example, Half wet on the first insert:

```ts
await ms.mixer.setSlotMix({ strip: "bells", slot: 1, mix: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotMix",
  "params": {
    "strip": "bells",
    "slot": 1,
    "mix": 0.5
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    false,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    0.5,
    1,
    1,
    1
  ]
}
```

Example, An unknown strip is not found:

```ts
await ms.mixer.setSlotMix({ strip: "nope", slot: 1, mix: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotMix",
  "params": {
    "strip": "nope",
    "slot": 1,
    "mix": 0.5
  }
}
```

```json
// error 1001
```

### mixer.setSlotSidechain

Make a slot's effect listen to another track or to an audio input (sidechain). Connects the key input of the device in a slot (a compressor, a gate, any effect that takes a key) to a track: the device then reacts to that track's signal instead of its own, so a bass can duck under a kick or music under a voice. The key is the source track after its own effects and before its fader, so a muted track still works as a key. An empty source disconnects it. Strip.slotTakesSidechain says which slots hold a device that listens to a key; the setting is kept on any slot. A source is a track, a group that sums its tracks, or a hardware audio input written `in:1` up to `in:32`. A group keys with everything inside it after the group's own effects and before its fader (all the drums at once); a track hears a group one audio block late, a few milliseconds. What comes in on an input keys the device directly, with no track needed, so a talk microphone can duck the music (an input the audio device does not have is silence). A VCA group has no audio and is refused; removing a group disconnects what listened to it. A track cannot listen to itself, and a loop of tracks listening to each other is refused. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track, bus or "master". (1 to 64 characters) |
| `slot` | `number` | yes | Track slots 0 (instrument) and up, bus slots 0 and up. (≥ 0, ≤ 127) |
| `source` | `string` | yes | The id of the track to listen to, "in:N" for audio input N, or "" for none. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/setSlotSidechain` with arguments `strip`, `slot`, `source`

Sends: `mixer.changed`

Example, The bells' first insert listens to the drums:

```ts
await ms.mixer.setSlotSidechain({ strip: "bells", slot: 1, source: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotSidechain",
  "params": {
    "strip": "bells",
    "slot": 1,
    "source": "drums"
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    false,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ],
  "slotSidechain": [
    "",
    "drums",
    "",
    "",
    ""
  ],
  "slotTakesSidechain": [
    false,
    false,
    false,
    false,
    false
  ]
}
```

Example, An unknown strip is not found:

```ts
await ms.mixer.setSlotSidechain({ strip: "nope", slot: 1, source: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotSidechain",
  "params": {
    "strip": "nope",
    "slot": 1,
    "source": "drums"
  }
}
```

```json
// error 1001
```

Example, A track cannot listen to itself:

```ts
await ms.mixer.setSlotSidechain({ strip: "bells", slot: 1, source: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setSlotSidechain",
  "params": {
    "strip": "bells",
    "slot": 1,
    "source": "bells"
  }
}
```

```json
// error 1004
```

### mixer.moveSlot

Move an effect to another position in a strip's chain. Track inserts are slots 1 and up (the instrument in slot 0 stays put); bus and master slots are 0 and up. Bypass, mix, parameter values, automation and pinned controls move with their effect. The effects that move are reloaded. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track, bus or "master". (1 to 64 characters) |
| `from` | `number` | yes | The slot to move. (≥ 0, ≤ 127) |
| `to` | `number` | yes | Where it goes; the slots between shift over. (≥ 0, ≤ 127) |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/moveSlot` with arguments `strip`, `from`, `to`

Sends: `mixer.changed`

Example, Move the first insert to the end (after mixer.setSlotBypass):

```ts
await ms.mixer.moveSlot({ strip: "bells", from: 1, to: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.moveSlot",
  "params": {
    "strip": "bells",
    "from": 1,
    "to": 4
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    false,
    false,
    false,
    true
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ]
}
```

Example, The instrument stays first:

```ts
await ms.mixer.moveSlot({ strip: "bells", from: 0, to: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.moveSlot",
  "params": {
    "strip": "bells",
    "from": 0,
    "to": 2
  }
}
```

```json
// error 1004
```

### mixer.removeSlot

Take a slot out of a strip's effect chain. The slots after it shift down one, with their bypass, mix, parameter values, automation and pinned controls; automation and controls of the removed effect go with it. Those effects keep running without a reload. A chain never gets shorter than the default (track slots 0 to 4, bus slots 0 to 3): an empty slot is added at the end instead. The instrument (track slot 0) can only be emptied with slots.set. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track, bus or "master". (1 to 64 characters) |
| `slot` | `number` | yes | The slot to take out: 1 and up on tracks, 0 and up on buses. (≥ 0, ≤ 127) |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/mixer/removeSlot` with arguments `strip`, `slot`

Sends: `mixer.changed`

Example, Remove the first insert (after mixer.setSlotBypass):

```ts
await ms.mixer.removeSlot({ strip: "bells", slot: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeSlot",
  "params": {
    "strip": "bells",
    "slot": 1
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "slotBypass": [
    false,
    true,
    false,
    false,
    false
  ],
  "slotMix": [
    1,
    1,
    1,
    1,
    1
  ]
}
```

### mixer.modulatorTypes

List the modulator types and the settings each has. The same types run inside racks (racks.set) and on strips (mixer.setModulators).

No parameters.

Result: `{ types: ModulatorType[]; }`

OSC: not available.

Example, The types:

```ts
await ms.mixer.modulatorTypes();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.modulatorTypes",
  "params": {}
}
```

```json
{
  "types": [
    {
      "type": "lfo",
      "name": "LFO",
      "settings": [
        {
          "id": "on",
          "name": "On",
          "min": 0,
          "max": 1,
          "default": 1
        }
      ]
    }
  ]
}
```

### mixer.modulators

Read the modulators of a track or group. Modulators move a strip's gain, pan, sends and any parameter of its devices by themselves: an LFO on a filter cutoff, an envelope from the notes on a plugin's drive, a follower that ducks one track under another, a light show's curve lane opening a reverb send. They run with the audio, once per block, and add to the hand-set or automated value without changing it. See docs/MODULATION.md.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/modulators` with arguments `strip`

Example, A track with none:

```ts
await ms.mixer.modulators({ strip: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.modulators",
  "params": {
    "strip": "bells"
  }
}
```

```json
{
  "strip": "bells",
  "modulators": []
}
```

Example, An unknown strip is not found:

```ts
await ms.mixer.modulators({ strip: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.modulators",
  "params": {
    "strip": "nope"
  }
}
```

```json
// error 1001
```

### mixer.setModulators

Replace the modulators of a track or group. Sets the whole list (at most 16). A modulator without an id is new and gets one. Settings a type does not have are dropped and the rest kept in range; routes with amount 0 are dropped. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `modulators` | `Array<{ /** "m1", "m2", ...; never reused on the strip. Leave it out of mixer.setModulators for a new modulator. */ id?: string; /** lfo: a repeating shape. random: a new value every cycle. steps: a step sequencer on the strip's clock. envelope: attack, decay, sustain, release from the track's notes. follower: the level of a track or group. signal: a 0 to 1 input, set by hand or following a signal track's curve lane. */ type: "lfo" \| "random" \| "steps" \| "envelope" \| "follower" \| "signal"; /** Shown in place of the type and number. */ name?: string; /** steps: how many. */ steps?: number; /** Settings that differ from their defaults, by id; mixer.modulatorTypes lists each type's settings with ranges and defaults. Every type has on (0 or 1) and depth (0 to 1). */ settings?: Record<string, unknown>; /** follower: the id of the track or group it listens to ("" or left out: its own strip). signal: "TRACK:LANE", a curve lane of a signal track to follow (left out: the value setting). */ source?: string; /** What it moves. One route per target. */ routes?: ModulatorRoute[]; }>` | yes | The modulators, in order. |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `mixer.changed`

Example, A slow LFO on the pan and an envelope on the gain:

```ts
await ms.mixer.setModulators({ strip: "bells", modulators: [{type: "lfo", settings: {sync: 0, rate: 0.5}, routes: [{target: "pan", amount: 0.6}]}, {type: "envelope", routes: [{target: "gain", amount: 0.5}]}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setModulators",
  "params": {
    "strip": "bells",
    "modulators": [
      {
        "type": "lfo",
        "settings": {
          "sync": 0,
          "rate": 0.5
        },
        "routes": [
          {
            "target": "pan",
            "amount": 0.6
          }
        ]
      },
      {
        "type": "envelope",
        "routes": [
          {
            "target": "gain",
            "amount": 0.5
          }
        ]
      }
    ]
  }
}
```

```json
{
  "strip": "bells",
  "modulators": [
    {
      "id": "m1",
      "type": "lfo",
      "settings": {
        "rate": 0.5,
        "sync": 0
      },
      "routes": [
        {
          "target": "pan",
          "amount": 0.6
        }
      ],
      "now": 0
    },
    {
      "id": "m2",
      "type": "envelope",
      "settings": {},
      "routes": [
        {
          "target": "gain",
          "amount": 0.5
        }
      ],
      "now": 0
    }
  ]
}
```

Example, A follower needs a strip that exists:

```ts
await ms.mixer.setModulators({ strip: "bells", modulators: [{type: "follower", source: "nobody"}] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setModulators",
  "params": {
    "strip": "bells",
    "modulators": [
      {
        "type": "follower",
        "source": "nobody"
      }
    ]
  }
}
```

```json
// error 1004
```

Example, An unknown strip is not found:

```ts
await ms.mixer.setModulators({ strip: "nope", modulators: [] });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setModulators",
  "params": {
    "strip": "nope",
    "modulators": []
  }
}
```

```json
// error 1001
```

### mixer.addModulator

Add a modulator to a track or group. Adds one with default settings and no routes; point it at something with mixer.routeModulator. The result's id is the new modulator's. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `type` | `string` | yes | lfo, random, steps, envelope, follower or signal. |
| `name` | `string` | no | A name to show. |
| `source` | `string` | no | follower: the track or group to listen to. signal: "TRACK:LANE" to follow. |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/addModulator` with arguments `strip`, `type`

Sends: `mixer.changed`

Example, An LFO on the bells:

```ts
await ms.mixer.addModulator({ strip: "bells", type: "lfo" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addModulator",
  "params": {
    "strip": "bells",
    "type": "lfo"
  }
}
```

```json
{
  "strip": "bells",
  "id": "m1",
  "modulators": [
    {
      "id": "m1",
      "type": "lfo",
      "settings": {},
      "routes": [],
      "now": 0
    }
  ]
}
```

Example, A follower that listens to the drums:

```ts
await ms.mixer.addModulator({ strip: "bells", type: "follower", source: "drums" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addModulator",
  "params": {
    "strip": "bells",
    "type": "follower",
    "source": "drums"
  }
}
```

```json
{
  "strip": "bells",
  "id": "m1",
  "modulators": [
    {
      "id": "m1",
      "type": "follower",
      "settings": {},
      "source": "drums",
      "routes": [],
      "now": 0
    }
  ]
}
```

Example, An unknown type is refused:

```ts
await ms.mixer.addModulator({ strip: "bells", type: "wobble" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.addModulator",
  "params": {
    "strip": "bells",
    "type": "wobble"
  }
}
```

```json
// error 1004
```

### mixer.removeModulator

Remove a modulator. What it moved goes back to where each control sits. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `id` | `string` | yes | The modulator's id, as in mixer.modulators. |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/removeModulator` with arguments `strip`, `id`

Sends: `mixer.changed`

Example, Remove the LFO (after mixer.addModulator):

```ts
await ms.mixer.removeModulator({ strip: "bells", id: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeModulator",
  "params": {
    "strip": "bells",
    "id": "m1"
  }
}
```

```json
{
  "strip": "bells",
  "modulators": []
}
```

Example, An unknown modulator is refused:

```ts
await ms.mixer.removeModulator({ strip: "bells", id: "m7" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.removeModulator",
  "params": {
    "strip": "bells",
    "id": "m7"
  }
}
```

```json
// error 1004
```

### mixer.setModulatorSetting

Change one setting of a modulator. Like turning a device's knob: takes effect at once and is not an undo step of its own. mixer.modulatorTypes lists the settings.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `id` | `string` | yes | The modulator's id, as in mixer.modulators. |
| `setting` | `string` | yes | The setting's id: on, depth, rate, division, shape, s1... |
| `value` | `number` | yes | Kept within the setting's range. |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/setModulatorSetting` with arguments `strip`, `id`, `setting`, `value`

Sends: `mixer.changed`

Example, Two cycles a second (after mixer.addModulator):

```ts
await ms.mixer.setModulatorSetting({ strip: "bells", id: "m1", setting: "rate", value: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setModulatorSetting",
  "params": {
    "strip": "bells",
    "id": "m1",
    "setting": "rate",
    "value": 2
  }
}
```

```json
{
  "strip": "bells",
  "modulators": [
    {
      "id": "m1",
      "type": "lfo",
      "settings": {
        "rate": 2
      },
      "routes": [],
      "now": 0
    }
  ]
}
```

Example, A setting the type does not have is refused (after mixer.addModulator):

```ts
await ms.mixer.setModulatorSetting({ strip: "bells", id: "m1", setting: "attack", value: 5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setModulatorSetting",
  "params": {
    "strip": "bells",
    "id": "m1",
    "setting": "attack",
    "value": 5
  }
}
```

```json
// error 1004
```

### mixer.routeModulator

Point a modulator at a control, or change how far it moves it. Adds or changes the route from a modulator to a target with an amount from -1 to 1; amount 0 takes the route away. A parameter target must exist on the strip now. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `id` | `string` | yes | The modulator's id, as in mixer.modulators. |
| `target` | `string` | yes | gain, pan, send:N, param:SLOT:ID or intensity:GROUP. |
| `amount` | `number` | yes | -1 to 1; 0 removes the route. (≥ -1, ≤ 1) |

Result: `Modulators`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/mixer/routeModulator` with arguments `strip`, `id`, `target`, `amount`

Sends: `mixer.changed`

Example, The LFO moves the pan (after mixer.addModulator):

```ts
await ms.mixer.routeModulator({ strip: "bells", id: "m1", target: "pan", amount: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.routeModulator",
  "params": {
    "strip": "bells",
    "id": "m1",
    "target": "pan",
    "amount": 0.5
  }
}
```

```json
{
  "strip": "bells",
  "modulators": [
    {
      "id": "m1",
      "type": "lfo",
      "settings": {},
      "routes": [
        {
          "target": "pan",
          "amount": 0.5
        }
      ],
      "now": 0
    }
  ]
}
```

Example, Mute cannot be modulated (after mixer.addModulator):

```ts
await ms.mixer.routeModulator({ strip: "bells", id: "m1", target: "mute", amount: 0.5 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.routeModulator",
  "params": {
    "strip": "bells",
    "id": "m1",
    "target": "mute",
    "amount": 0.5
  }
}
```

```json
// error 1004
```

### kinds.list

List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions. A kind says what a track holds and how it is edited; it is not the place for a sound (see kinds.register). Turned-off kinds are listed with enabled false.

No parameters.

Result: `{ kinds: TrackKindInfo[]; }`

OSC: not available.

Example, The bundled kinds:

```ts
await ms.kinds.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.list",
  "params": {}
}
```

```json
{
  "kinds": [
    {
      "id": "audio",
      "name": "Audio",
      "description": "Records and plays audio clips. Listens to the first audio input.",
      "holds": [
        "audio"
      ],
      "inputs": {
        "audio": true,
        "midi": false
      },
      "monitor": "auto",
      "gain": 0.8,
      "player": "stretch",
      "slots": [],
      "signal": null,
      "editor": "audio",
      "lane": "waveform",
      "colour": "",
      "controls": [],
      "owner": "bundled",
      "folder": "",
      "enabled": true,
      "replaces": false
    }
  ]
}
```

### kinds.get

One track kind.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `kind` | `TrackKind` | yes | The kind's id. (1 to 200 characters) |

Result: `TrackKindInfo`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, The audio kind:

```ts
await ms.kinds.get({ kind: "audio" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.get",
  "params": {
    "kind": "audio"
  }
}
```

```json
{
  "id": "audio",
  "name": "Audio",
  "description": "Records and plays audio clips. Listens to the first audio input.",
  "holds": [
    "audio"
  ],
  "inputs": {
    "audio": true,
    "midi": false
  },
  "monitor": "auto",
  "gain": 0.8,
  "player": "stretch",
  "slots": [],
  "signal": null,
  "editor": "audio",
  "lane": "waveform",
  "colour": "",
  "controls": [],
  "owner": "bundled",
  "folder": "",
  "enabled": true,
  "replaces": false
}
```

### kinds.register

Offer a track kind, or replace one with the same id while this connection is open. Only for a new sort of content or a new way to edit it (a motor axis, a lighting fixture, clips with their own editor). A kind that holds what a bundled kind holds and opens the same editor is refused with error 1004 and a message saying what it is instead: a sound that shapes audio is an audio effect, a sound played by notes is an instrument and something that changes notes is a MIDI effect; each is a Faust or WebAssembly module that loads on any track (slots.set, midifx.add). docs/EXTENDING.md has the whole decision guide. Goes away when this connection closes; tracks already made from it stay, with everything they hold. A kind with an id that is taken (even audio or midi) covers it until then. Slot files must be absolute paths and follow slots.set's rules; a kind folder (~/.signalbox/kinds) is the way to ship files with a kind.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `kind` | `TrackKindPackage` | yes | The kind, as in a package's signalbox-kind.json. |

Result: `TrackKindInfo`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`

Example, Offer a motor axis track:

```ts
await ms.kinds.register({ kind: {id: "org.example.axis", name: "Motor axis", holds: ["signal"], signal: {type: "", port: "", loop: 0, lanes: [{id: "position", name: "Position", max: 1, address: "/axis/position"}]}, colour: "#0d9488"} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.register",
  "params": {
    "kind": {
      "id": "org.example.axis",
      "name": "Motor axis",
      "holds": [
        "signal"
      ],
      "signal": {
        "type": "",
        "port": "",
        "loop": 0,
        "lanes": [
          {
            "id": "position",
            "name": "Position",
            "max": 1,
            "address": "/axis/position"
          }
        ]
      },
      "colour": "#0d9488"
    }
  }
}
```

```json
{
  "colour": "#0d9488",
  "controls": [],
  "description": "",
  "editor": "",
  "enabled": true,
  "folder": "",
  "gain": 0.8,
  "holds": [
    "signal"
  ],
  "id": "org.example.axis",
  "inputs": {
    "audio": false,
    "midi": false
  },
  "lane": "",
  "midiEffects": false,
  "monitor": "auto",
  "name": "Motor axis",
  "owner": "client",
  "player": "stretch",
  "replaces": false,
  "signal": {
    "lanes": [
      {
        "address": "/axis/position",
        "cues": [],
        "default": 0,
        "id": "position",
        "kind": "curve",
        "max": 1,
        "min": 0,
        "name": "Position",
        "points": []
      }
    ],
    "loop": 0,
    "port": "",
    "type": ""
  },
  "slots": []
}
```

### kinds.unregister

Take back a track kind this connection registered.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `kind` | `TrackKind` | yes | The kind's id. (1 to 200 characters) |

Result: `{ removed: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`

Example, Take back the motor axis kind (after kinds.register):

```ts
await ms.kinds.unregister({ kind: "org.example.axis" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.unregister",
  "params": {
    "kind": "org.example.axis"
  }
}
```

```json
{
  "removed": "org.example.axis"
}
```

### kinds.setEnabled

Turn a track kind on or off, and remember the choice. A kind that is off is not offered by Add track or tracks.add. Tracks that already use it keep working. Bundled kinds can be turned off too.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `kind` | `TrackKind` | yes | The kind's id. (1 to 200 characters) |
| `enabled` | `boolean` | yes | True to offer it. |

Result: `TrackKindInfo`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `tracks.changed`

Example, Turn off signal tracks:

```ts
await ms.kinds.setEnabled({ kind: "signal", enabled: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.setEnabled",
  "params": {
    "kind": "signal",
    "enabled": false
  }
}
```

```json
{
  "id": "signal",
  "name": "Audio",
  "description": "Records and plays audio clips. Listens to the first audio input.",
  "holds": [
    "audio"
  ],
  "inputs": {
    "audio": true,
    "midi": false
  },
  "monitor": "auto",
  "gain": 0.8,
  "player": "stretch",
  "slots": [],
  "signal": null,
  "editor": "audio",
  "lane": "waveform",
  "colour": "",
  "controls": [],
  "owner": "bundled",
  "folder": "",
  "enabled": false,
  "replaces": false
}
```

### kinds.reload

Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package. Packages that could not be read, and packages that are not a track kind at all (a bundled kind with an effect or instrument loaded), are listed in errors with what to do instead.

No parameters.

Result: `{ /** The folder read, empty when there is none. */ folder: string; kinds: TrackKindInfo[]; /** Packages that could not be read, and why. */ errors: string[]; }`

Errors: 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `tracks.changed`

Example, Nothing in the folder yet:

```ts
await ms.kinds.reload();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "kinds.reload",
  "params": {}
}
```

```json
{
  "folder": "{tmp}/kinds",
  "kinds": [
    {
      "id": "audio",
      "name": "Audio",
      "description": "Records and plays audio clips. Listens to the first audio input.",
      "holds": [
        "audio"
      ],
      "inputs": {
        "audio": true,
        "midi": false
      },
      "monitor": "auto",
      "gain": 0.8,
      "player": "stretch",
      "slots": [],
      "signal": null,
      "editor": "audio",
      "lane": "waveform",
      "colour": "",
      "controls": [],
      "owner": "bundled",
      "folder": "",
      "enabled": true,
      "replaces": false
    }
  ],
  "errors": []
}
```

### library.list

List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts. One list for Settings > Extensions, with what each item adds, where it came from, whether it is on and what can be done with it. Extensions come first, then the rest; things an extension registered (track types, outputs, themes) appear both under the extension's adds and as items of their own with from set.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `type` | `"extension" \| "kind" \| "signal-type" \| "module" \| "theme" \| "layout"` | no | Only items of this type. (one of "extension", "kind", "signal-type", "module", "theme", "layout") |

Result: `{ items: LibraryItem[]; /** The user's folders for each, empty when there is none. */ folders: { kinds: string; modules: string; themes: string; layouts: string; }; }`

Errors: 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Example, The track kinds:

```ts
await ms.library.list({ type: "kind" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "library.list",
  "params": {
    "type": "kind"
  }
}
```

```json
{
  "items": [
    {
      "id": "kind:audio",
      "type": "kind",
      "name": "Audio",
      "description": "Records and plays audio clips. Listens to the first audio input.",
      "version": "",
      "source": "built-in",
      "from": "",
      "fromName": "",
      "path": "",
      "enabled": true,
      "active": false,
      "status": "on",
      "problem": "",
      "inUse": 0,
      "can": {
        "toggle": true,
        "reload": false,
        "reveal": false,
        "remove": false,
        "use": false
      },
      "adds": [
        {
          "type": "track kind",
          "name": "Audio track",
          "detail": "holds audio clips"
        }
      ],
      "permissions": [],
      "hardware": []
    }
  ],
  "folders": {
    "kinds": "{tmp}/kinds",
    "modules": "{tmp}/modules",
    "themes": "{tmp}/themes",
    "layouts": "{tmp}/layouts"
  }
}
```

### library.setEnabled

Turn an extension, track kind or sound module on or off, and remember the choice. Extensions start or stop; kinds and modules stop being offered in menus. Tracks and slots that already use them keep working. Things an extension registered go with the extension: turn the extension off instead. Turning an extension on or off, or restarting it, sends extensions.changed instead.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `item` | `LibraryItemId` | yes | The item's id from library.list. (3 to ∞ characters) |
| `enabled` | `boolean` | yes | True to turn it on. |

Result: `{ item: LibraryItem | null; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `tracks.changed`

Example, Turn off the signal track kind:

```ts
await ms.library.setEnabled({ item: "kind:signal", enabled: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "library.setEnabled",
  "params": {
    "item": "kind:signal",
    "enabled": false
  }
}
```

```json
{
  "item": {
    "id": "kind:signal",
    "type": "kind",
    "name": "Signal",
    "description": "Records and plays audio clips. Listens to the first audio input.",
    "version": "",
    "source": "built-in",
    "from": "",
    "fromName": "",
    "path": "",
    "enabled": false,
    "active": false,
    "status": "off",
    "problem": "",
    "inUse": 0,
    "can": {
      "toggle": true,
      "reload": false,
      "reveal": false,
      "remove": false,
      "use": false
    },
    "adds": [
      {
        "type": "track kind",
        "name": "Audio track",
        "detail": "holds audio clips"
      }
    ],
    "permissions": [],
    "hardware": []
  }
}
```

### library.reload

Read an item's files again: restart an extension, or read the kinds folder again. Without item, reads the user's folders again (track kinds; themes, layouts and modules are read again on every look anyway). Turning an extension on or off, or restarting it, sends extensions.changed instead.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `item` | `LibraryItemId` | no | The item's id from library.list; leave out for every folder. (3 to ∞ characters) |

Result: `{ item: LibraryItem | null; /** Packages that could not be read, and why. */ errors: string[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `tracks.changed`

Example, Read every folder again:

```ts
await ms.library.reload();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "library.reload",
  "params": {}
}
```

```json
{
  "item": null,
  "errors": []
}
```

### library.remove

Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders. Extensions are stopped and forgotten; their folder stays. Kind packages and module files move to ~/.signalbox/removed (movedTo says where), so they can be put back. Built-in items and things an extension registered can't be removed; turn them or the extension off instead.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `item` | `LibraryItemId` | yes | The item's id from library.list. (3 to ∞ characters) |

Result: `{ removed: LibraryItemId; /** Where the files went, or empty. */ movedTo: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `tracks.changed`

Example, Built-ins stay:

```ts
await ms.library.remove({ item: "kind:audio" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "library.remove",
  "params": {
    "item": "kind:audio"
  }
}
```

```json
// error 1004
```

### performance.get

Read the CPU load, late audio callbacks and dropouts, overall and per track. Find what is heavy before it clicks: each track's share of the audio callback, the worst moment since the last reset, and how many callbacks ran late. Poll it once or twice a second for a meter, or wait for performance.dropout.

No parameters.

Result: `Performance`

OSC: `/signalbox/performance/get`

Example, Read the load:

```ts
await ms.performance.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "performance.get",
  "params": {}
}
```

```json
{
  "sampleRate": 48000,
  "blockSize": 256,
  "load": 0,
  "peakLoad": 0,
  "blocks": 0,
  "lateBlocks": 0,
  "dropouts": -1,
  "tracks": [
    {
      "track": "bells",
      "load": 0,
      "peakLoad": 0
    }
  ]
}
```

### performance.reset

Start the peaks and the late and dropout counts again.

No parameters.

Result: `Performance`

OSC: `/signalbox/performance/reset`

Example, Start counting again:

```ts
await ms.performance.reset();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "performance.reset",
  "params": {}
}
```

```json
{
  "sampleRate": 48000,
  "blockSize": 256,
  "load": 0,
  "peakLoad": 0,
  "blocks": 0,
  "lateBlocks": 0,
  "dropouts": -1,
  "tracks": [
    {
      "track": "bells",
      "load": 0,
      "peakLoad": 0
    }
  ]
}
```

### samples.roots

List the library folders and how the scan is going. Library folders are the user's sample folders; everything under them is indexed in the background.

No parameters.

Result: `SampleRoots`

OSC: not available.

Example, A new library:

```ts
await ms.samples.roots();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.roots",
  "params": {}
}
```

```json
{
  "roots": [],
  "scan": {
    "scanning": false,
    "folder": "",
    "seen": 0,
    "analysed": 0,
    "samples": 0
  }
}
```

### samples.addRoot

Add a sample folder to the library and scan it. Scanning runs in the background (samples.changed reports progress). A folder inside one already in the library is refused; a parent of folders in the library takes their place.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | yes | The folder. (1 to ∞ characters) |

Result: `SampleRoots`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `samples.changed`

Example, Add a folder:

```ts
await ms.samples.addRoot({ path: "{repo}/tests/references" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.addRoot",
  "params": {
    "path": "{repo}/tests/references"
  }
}
```

```json
{
  "roots": [
    {
      "path": "{repo}/tests/references",
      "name": "references",
      "samples": 0,
      "exists": true
    }
  ],
  "scan": {
    "scanning": false,
    "folder": "",
    "seen": 0,
    "analysed": 0,
    "samples": 0
  }
}
```

Example, Not a folder:

```ts
await ms.samples.addRoot({ path: "{tmp}/nothing-here" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.addRoot",
  "params": {
    "path": "{tmp}/nothing-here"
  }
}
```

```json
// error 1004
```

### samples.removeRoot

Take a folder out of the library. Its samples leave the index; tags and favorites are kept and come back if the folder is added again. No files are touched.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | yes | The folder, as samples.roots lists it. (1 to ∞ characters) |

Result: `SampleRoots`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `samples.changed`

Example, Not in the library:

```ts
await ms.samples.removeRoot({ path: "{tmp}" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.removeRoot",
  "params": {
    "path": "{tmp}"
  }
}
```

```json
// error 1001
```

### samples.scan

Look for new, changed and deleted files in the library folders. Returns at once; only new or changed files are analysed again.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `string` | no | One library folder; left out, all of them. |

Result: `SampleScan`

OSC: not available.

Sends: `samples.changed`

Example, Nothing to scan:

```ts
await ms.samples.scan();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.scan",
  "params": {}
}
```

```json
{
  "scanning": false,
  "folder": "",
  "seen": 0,
  "analysed": 0,
  "samples": 0
}
```

### samples.sources

Folders where sample apps keep their downloads, found on this computer or not. Today this knows where Splice puts sounds (its desktop app and plugin, and its Ableton Live integration). Add one with samples.addRoot: files are indexed where they are, and each pack shows up as a collection.

No parameters.

Result: `{ sources: { /** splice or splice-ableton. */ id: string; name: string; path: string; /** The folder is there. */ exists: boolean; /** It is in the library already (itself or a folder above it). */ added: boolean; }[]; }`

OSC: not available.

Example, What is known:

```ts
await ms.samples.sources();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.sources",
  "params": {}
}
```

```json
{
  "sources": [
    {
      "id": "splice",
      "name": "Splice",
      "path": "/Users/me/Splice/sounds",
      "exists": true,
      "added": false
    }
  ]
}
```

### samples.addRemote

List samples that are kept somewhere else and not on this computer yet. For extensions that mirror the library to a store (see extensions/library-sync). Each sample is listed and searched like any other, marked away, until samples.fetch brings its file to path. Paths that already have a file, or are in the library from a scan, are left alone. Called by an extension, the samples belong to it; otherwise to provider.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `samples` | `RemoteSample[]` | yes | Up to 2000 per call. |
| `provider` | `string` | no | Who fetches them, when the caller is not an extension. (up to 200 characters) |

Result: `{ /** How many are now listed as away. */ listed: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Sends: `samples.changed`

Example, One kick that is still in the store:

```ts
await ms.samples.addRemote({ samples: [{path: "{tmp}/cloud/kick.wav", bytes: 88244, seconds: 0.5, sampleRate: 44100, channels: 2, type: "one-shot", category: "kick"}], provider: "org.example.store" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.addRemote",
  "params": {
    "samples": [
      {
        "path": "{tmp}/cloud/kick.wav",
        "bytes": 88244,
        "seconds": 0.5,
        "sampleRate": 44100,
        "channels": 2,
        "type": "one-shot",
        "category": "kick"
      }
    ],
    "provider": "org.example.store"
  }
}
```

```json
{
  "listed": 1
}
```

### samples.removeRemote

Forget away samples. Only samples that are still away, and only the caller's own (an extension's, or provider's). Files that have arrived stay.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `paths` | `SamplePath[]` | no | Which; left out, all of them. (each 1 to 4096 characters) |
| `provider` | `string` | no | Whose, when the caller is not an extension. (up to 200 characters) |

Result: `{ removed: number; }`

OSC: not available.

Sends: `samples.changed`

Example, Forget everything from one store (after samples.addRemote):

```ts
await ms.samples.removeRemote({ provider: "org.example.store" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.removeRemote",
  "params": {
    "provider": "org.example.store"
  }
}
```

```json
{
  "removed": 1
}
```

### samples.fetch

Ask for an away sample's file. Returns at once. Whoever listed the sample hears samples.fetchRequested, downloads the file to its path and calls samples.arrived; samples.changed follows and the sample is no longer away.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `SamplePath` | yes | An away sample. (1 to 4096 characters) |

Result: `Sample`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Sends: `samples.fetchRequested`, `samples.changed`

Example, Fetch the kick (after samples.addRemote):

```ts
await ms.samples.fetch({ path: "{tmp}/cloud/kick.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.fetch",
  "params": {
    "path": "{tmp}/cloud/kick.wav"
  }
}
```

```json
{
  "path": "{tmp}/cloud/kick.wav",
  "name": "kick",
  "format": "wav",
  "root": "",
  "folder": "cloud",
  "bytes": 88244,
  "seconds": 0.5,
  "sampleRate": 44100,
  "channels": 2,
  "bpm": null,
  "bpmFrom": "",
  "key": null,
  "keyFrom": "",
  "type": "one-shot",
  "category": "kick",
  "peak": 0,
  "loudness": 0,
  "overview": [],
  "favorite": false,
  "tags": [],
  "collections": [],
  "uses": 0,
  "lastUsed": 0,
  "error": "",
  "pack": "",
  "away": true,
  "fetching": true,
  "provider": "org.example.store"
}
```

Example, Not an away sample:

```ts
await ms.samples.fetch({ path: "/no/such/file.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.fetch",
  "params": {
    "path": "/no/such/file.wav"
  }
}
```

```json
// error 1001
```

### samples.arrived

Say that a file is now at its path (or could not be fetched). The file is analysed at once and becomes an ordinary sample; a preview that was waiting for it starts. With error, the sample stays away and shows the reason. Also takes in any new sample file without waiting for a scan.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `SamplePath` | yes | The file. (1 to 4096 characters) |
| `error` | `string` | no | Why the fetch failed, in words for a person. (up to 500 characters) |

Result: `Sample`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `samples.changed`

Example, No file there:

```ts
await ms.samples.arrived({ path: "/no/such/file.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.arrived",
  "params": {
    "path": "/no/such/file.wav"
  }
}
```

```json
// error 1001
```

### samples.search

Find samples by words, type, tempo, key, tags and more. Every word must appear in the name, folders, category, tags, collections or key; a word starting with - must not. With a tempo range, samples without a tempo are left out.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `text` | `string` | no | Words to look for. (up to 500 characters) |
| `type` | `"loop" \| "one-shot" \| ""` | no | Only loops or only one-shots. (one of "loop", "one-shot", "") |
| `category` | `string` | no | Only this category (see Sample.category). |
| `bpmMin` | `number` | no | Slowest tempo. (≥ 0) |
| `bpmMax` | `number` | no | Fastest tempo. (≥ 0) |
| `key` | `string` | no | Only this key (C, F#m, Bb minor ...). (up to 20 characters) |
| `keyRelative` | `boolean` | no | Also the relative major or minor (Am with C). |
| `favorites` | `boolean` | no | Only favorites. |
| `tag` | `string` | no | Only samples with this tag. |
| `collection` | `string` | no | Only samples in this collection. |
| `root` | `string` | no | Only under this library folder. |
| `where` | `"here" \| "away"` | no | here: only files on this computer; away: only samples not downloaded yet. Left out, both. (one of "here", "away") |
| `maxSeconds` | `number` | no | Only samples this short or shorter. (≥ 0) |
| `sort` | `"name" \| "bpm" \| "key" \| "length" \| "recent" \| "added"` | no | Order: name (default), bpm, key, length, recent (last used first), added (newest file first). (one of "name", "bpm", "key", "length", "recent", "added") |
| `offset` | `number` | no | Skip this many (paging). (≥ 0) |
| `limit` | `number` | no | At most this many (default 100). (≥ 1, ≤ 1000) |

Result: `{ /** How many match, before offset and limit. */ total: number; samples: Sample[]; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, An empty library:

```ts
await ms.samples.search({ text: "kick", type: "one-shot" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.search",
  "params": {
    "text": "kick",
    "type": "one-shot"
  }
}
```

```json
{
  "total": 0,
  "samples": []
}
```

### samples.get

One sample's details.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `SamplePath` | yes | The file. (1 to 4096 characters) |

Result: `Sample`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, Not in the library:

```ts
await ms.samples.get({ path: "/no/such/file.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.get",
  "params": {
    "path": "/no/such/file.wav"
  }
}
```

```json
// error 1001
```

### samples.update

Favorite, tag or file a sample, or correct its tempo, key, type or category. Only the fields given change. tags and collections replace the lists. null puts tempo, key, type or category back to what analysis found. A file outside the library can be tagged from this computer too; it is analysed on the spot.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `SamplePath` | yes | The file. (1 to 4096 characters) |
| `favorite` | `boolean` | no | Star it. |
| `tags` | `string[]` | no | Its tags, all of them. (each up to 100 characters) |
| `collections` | `string[]` | no | The collections it is in, all of them. (each up to 100 characters) |
| `bpm` | `number \| null` | no | Its tempo; 0 for none; null: back to the detected one. (≥ 0, ≤ 999) |
| `key` | `string \| null` | no | Its key; empty for none; null: back to the detected one. (up to 20 characters) |
| `type` | `SampleType \| null` | no | Loop or one-shot; null: back to the detected one. |
| `category` | `string \| null` | no | Its category; null: back to the detected one. (up to 50 characters) |

Result: `Sample`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Sends: `samples.changed`

Example, Not a file:

```ts
await ms.samples.update({ path: "{tmp}/none.wav", favorite: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.update",
  "params": {
    "path": "{tmp}/none.wav",
    "favorite": true
  }
}
```

```json
// error 1001
```

### samples.facets

What the library holds: counts by category, key, tag and collection. Useful for filter menus.

No parameters.

Result: `{ total: number; loops: number; oneShots: number; favorites: number; categories: { name: string; count: number; }[]; keys: { name: string; count: number; }[]; tags: { name: string; count: number; }[]; collections: { name: string; count: number; }[]; /** Samples not on this computer yet. */ away: number; }`

OSC: not available.

Example, An empty library:

```ts
await ms.samples.facets();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.facets",
  "params": {}
}
```

```json
{
  "total": 0,
  "loops": 0,
  "oneShots": 0,
  "favorites": 0,
  "categories": [],
  "keys": [],
  "tags": [],
  "collections": [],
  "away": 0
}
```

### samples.renameCollection

Rename a collection, or remove it (empty name) from every sample.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `string` | yes | The collection. (1 to ∞ characters) |
| `to` | `string` | yes | Its new name; empty removes it. |

Result: `{ /** Samples changed. */ changed: number; }`

OSC: not available.

Sends: `samples.changed`

Example, No such collection:

```ts
await ms.samples.renameCollection({ from: "Old", to: "New" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.renameCollection",
  "params": {
    "from": "Old",
    "to": "New"
  }
}
```

```json
{
  "changed": 0
}
```

### samples.preview

Audition a sample on the main outputs, transport running or not. Starting another sample replaces the one playing. With sync, a sample with a tempo is stretched to the project tempo (pitch kept) and, when the transport runs, starts in time with the beat. An away sample is fetched first (fetching is true in the reply) and plays when it arrives.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `path` | `SamplePath` | yes | Any audio file on this computer. (1 to 4096 characters) |
| `sync` | `boolean` | no | Follow the project tempo. |
| `loop` | `boolean` | no | Repeat until stopped. |
| `gain` | `number` | no | Level, default 0.7. (≥ 0, ≤ 2) |
| `start` | `number` | no | Start this many seconds in. (≥ 0) |

Result: `SamplePreview`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.)

OSC: not available.

Example, No such file:

```ts
await ms.samples.preview({ path: "{tmp}/none.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.preview",
  "params": {
    "path": "{tmp}/none.wav"
  }
}
```

```json
// error 1001
```

### samples.stopPreview

Stop auditioning.

No parameters.

Result: `SamplePreview`

OSC: not available.

Example, Stop:

```ts
await ms.samples.stopPreview();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.stopPreview",
  "params": {}
}
```

```json
{
  "playing": false,
  "path": "",
  "seconds": 0,
  "length": 0,
  "speed": 1,
  "loop": false,
  "fetching": false
}
```

### samples.previewState

What is being auditioned, and where it is.

No parameters.

Result: `SamplePreview`

OSC: not available.

Example, Nothing playing:

```ts
await ms.samples.previewState();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.previewState",
  "params": {}
}
```

```json
{
  "playing": false,
  "path": "",
  "seconds": 0,
  "length": 0,
  "speed": 1,
  "loop": false,
  "fetching": false
}
```

### samples.missing

Audio files the open project uses that can't be found, with library files of the same name. Clips whose file is missing play silence until relinked; saving keeps the path they expect.

No parameters.

Result: `{ files: { file: string; clips: { track: TrackId; clip: ClipId; }[]; /** Library files with the same name, the likeliest first. */ candidates: string[]; }[]; }`

OSC: not available.

Example, Nothing missing:

```ts
await ms.samples.missing();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.missing",
  "params": {}
}
```

```json
{
  "files": []
}
```

### samples.relink

Point every clip that uses a missing (or any) file at another WAV file. Each clip keeps where it starts and which part of the source it plays. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `from` | `string` | yes | The file the clips use now. (1 to ∞ characters) |
| `to` | `string` | yes | The WAV file to use instead. (1 to ∞ characters) |

Result: `{ /** Clips changed. */ clips: number; }`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `track.changed`

Example, No clip uses it:

```ts
await ms.samples.relink({ from: "{tmp}/a.wav", to: "{tmp}/b.wav" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.relink",
  "params": {
    "from": "{tmp}/a.wav",
    "to": "{tmp}/b.wav"
  }
}
```

```json
// error 1004
```

### samples.relinkFound

Relink every missing file that the library has a likely match for. A match is a library file with the same name (the same size wins). Undoable, one step per file. Each relinked track sends track.changed.

No parameters.

Result: `{ /** Files relinked. */ relinked: number; /** Files still missing. */ remaining: number; }`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Example, Nothing missing:

```ts
await ms.samples.relinkFound();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "samples.relinkFound",
  "params": {}
}
```

```json
{
  "relinked": 0,
  "remaining": 0
}
```

### tracks.setMidiOutput

Send a track's MIDI to an external synth or another program. The track's notes and controllers (from its clips and the live input it monitors) go to the named MIDI output as well as to its instrument, sample-accurate within each audio block. Empty its instrument slot to hear only the external synth. A note-off goes out only for a note that was sent, and changing or clearing the output ends notes left sounding on the old one. The host opens the output by name; when no output has that name nothing is sent. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `device` | `string \| null` | yes | The MIDI output's name, or null to stop sending. |
| `channel` | `number` | no | 1-16 to put everything on one channel; 0 (the default) keeps each message's own. (≥ 0, ≤ 16) |

Result: `Track`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `track.changed`

Example, Play the bells on an external synth, channel 2:

```ts
await ms.tracks.setMidiOutput({ track: "bells", device: "IAC Driver Bus 1", channel: 2 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.setMidiOutput",
  "params": {
    "track": "bells",
    "device": "IAC Driver Bus 1",
    "channel": 2
  }
}
```

```json
{
  "id": "bells",
  "name": "bells",
  "kind": "midi",
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": false,
  "solo": false,
  "armed": false,
  "monitor": "auto",
  "input": {
    "left": -1,
    "right": -1,
    "midi": false
  },
  "clips": [],
  "slots": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "synth",
      "loaded": "synth",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 1,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 2,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 3,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    },
    {
      "index": 4,
      "kind": "",
      "name": "",
      "loaded": "",
      "loading": false,
      "error": "",
      "bypassedForCpu": false
    }
  ],
  "midiOutput": {
    "device": "IAC Driver Bus 1",
    "channel": 2
  }
}
```

### tracks.playNote

Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents. The note goes to the track's MIDI effects and instrument at once, whether or not the track is armed. Velocity 0 releases it, so send one call to press and one to let go. While the transport is recording on an armed track the note goes into the take; otherwise it is remembered and clips.capture can make a clip of it afterwards. For pads of a drum rack by pad number, see drums.hit.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `note` | `number` | yes | MIDI note number; 60 is middle C. (≥ 0, ≤ 127) |
| `velocity` | `number` | no | How hard, 0 to 1. 0 releases the note. Default 0.8. (≥ 0, ≤ 1) |
| `channel` | `number` | no | MIDI channel, 1 to 16. Default 1. (≥ 1, ≤ 16) |

Result: `{ /** The note played. */ note: number; /** True when pressed, false when released. */ on: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/tracks/playNote` with arguments `track`, `note`, `velocity`

Example, Press middle C:

```ts
await ms.tracks.playNote({ track: "bells", note: 60, velocity: 0.9 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.playNote",
  "params": {
    "track": "bells",
    "note": 60,
    "velocity": 0.9
  }
}
```

```json
{
  "note": 60,
  "on": true
}
```

Example, Let it go:

```ts
await ms.tracks.playNote({ track: "bells", note: 60, velocity: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "tracks.playNote",
  "params": {
    "track": "bells",
    "note": 60,
    "velocity": 0
  }
}
```

```json
{
  "note": 60,
  "on": false
}
```

### racks.get

Read the rack in a slot: its chains, devices, zones and macros. Load a new rack with slots.set kind "rack" (name "audio" or "instrument"), or wrap what a slot holds with racks.group. Its knobs are ordinary parameters of the slot: see mixer.parameters.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `slot` | `number` | yes | The slot that holds the rack. (≥ 0, ≤ 127) |

Result: `Rack`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/racks/get` with arguments `strip`, `slot`

Example, Read a new audio rack (after slots.set):

```ts
await ms.racks.get({ strip: "drums", slot: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "racks.get",
  "params": {
    "strip": "drums",
    "slot": 1
  }
}
```

```json
{
  "type": "audio",
  "nextId": 2,
  "chains": [
    {
      "id": "c1",
      "name": "Chain 1",
      "devices": []
    }
  ],
  "macros": [
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {}
  ],
  "errors": {}
}
```

### racks.set

Change a rack: add or remove chains and devices, set zones, map macros, add modulators. Send the whole rack back with your changes. Devices whose id and source stay the same keep running (with their sound and settings); new ones load now, removed ones stop. Give new chains, devices and modulators new ids (c, d and m followed by a number, see nextId). A macro moves each mapped device parameter from min (macro at 0) to max (macro at 1). One undo step. Modulators move macros by themselves; their settings are parameters (see Rack).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `slot` | `number` | yes | The slot that holds the rack. (≥ 0, ≤ 127) |
| `rack` | `Rack` | yes | The rack as racks.get gives it (errors and now are ignored). |

Result: `Rack`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `slot.changed`

Example, A dry chain and a wet chain picked by the chain selector (after slots.set):

```ts
await ms.racks.set({ strip: "drums", slot: 1, rack: {type: "audio", chains: [{id: "c1", name: "Dry", devices: []}, {id: "c2", name: "Wet", select: [64, 127], devices: []}], macros: [{name: "Space"}]} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "racks.set",
  "params": {
    "strip": "drums",
    "slot": 1,
    "rack": {
      "type": "audio",
      "chains": [
        {
          "id": "c1",
          "name": "Dry",
          "devices": []
        },
        {
          "id": "c2",
          "name": "Wet",
          "select": [
            64,
            127
          ],
          "devices": []
        }
      ],
      "macros": [
        {
          "name": "Space"
        }
      ]
    }
  }
}
```

```json
{
  "type": "audio",
  "nextId": 3,
  "chains": [
    {
      "id": "c1",
      "name": "Dry",
      "devices": []
    },
    {
      "id": "c2",
      "name": "Wet",
      "select": [
        64,
        127
      ],
      "devices": []
    }
  ],
  "macros": [
    {
      "name": "Space"
    }
  ],
  "errors": {}
}
```

### racks.group

Put what a slot holds into a new rack, as its first chain. The device keeps its settings, parameter values, automation and controls (their targets move from param:SLOT:ID to param:SLOT:dN.ID). An instrument slot becomes an instrument rack, an effect an audio rack. One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | The track or group. (1 to 64 characters) |
| `slot` | `number` | yes | The slot that holds the rack. (≥ 0, ≤ 127) |

Result: `Rack`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/racks/group` with arguments `strip`, `slot`

Sends: `slot.changed`

Example, Wrap the synth in an instrument rack (after slots.set):

```ts
await ms.racks.group({ strip: "drums", slot: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "racks.group",
  "params": {
    "strip": "drums",
    "slot": 0
  }
}
```

```json
{
  "type": "instrument",
  "nextId": 3,
  "chains": [
    {
      "id": "c1",
      "name": "Chain 1",
      "devices": [
        {
          "id": "d2",
          "spec": {
            "kind": "builtin",
            "name": "synth"
          }
        }
      ]
    }
  ],
  "macros": [
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {}
  ],
  "errors": {}
}
```

### racks.presets

List the rack presets that come with Signalbox. Ready-made racks with their macros named and mapped: audio effect racks Space (an echo into a reverb), Glue (a compressor and an EQ for a group or the mix), Crunch (an amp into a bit crusher), Low end (a compressor into a bass enhancer for a bass part), Room (a short reverb for a piano or a guitar) and Wide beside dry (the sound as it is beside a chorused copy), and instrument racks Piano and strings (two layers), Bass under keys (an upright bass below middle C, an electric piano above) and Choir and bells (two layers). Each has its `name`, a `description` of what the macros do, its `type` and the whole `rack`. To load one, make a rack with `slots.set` (kind `rack`, name `audio` or `instrument` to match the `type`) and send the preset's `rack` to `racks.set`; the macros are then the slot's parameters `macro1`, `macro2` and so on (`mixer.parameters`). In the app they are at the top of the rack presets in the slot menus, above the ones saved with Save rack as preset. A preset whose devices are not installed is left out of the list.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `type` | `"audio" \| "instrument"` | no | Only presets of this type. Default: both. (one of "audio", "instrument") |

Result: `{ presets: Array<{ name: string; description: string; type: "audio" | "instrument"; rack: Rack; }>; }`

OSC: not available.

Example, The audio racks:

```ts
await ms.racks.presets({ type: "audio" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "racks.presets",
  "params": {
    "type": "audio"
  }
}
```

```json
{
  "presets": [
    {
      "description": "An amp with a bit crusher after it. Drive pushes the amp, Dirt lowers the bits, Bright opens the top.",
      "name": "Crunch",
      "rack": {
        "chains": [
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/amp.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/crush.dsp"
                }
              }
            ],
            "id": "c1",
            "name": "Crunch"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d1",
                "max": 0.9,
                "min": 0.15,
                "param": "gain"
              },
              {
                "device": "d1",
                "max": -9,
                "min": 0,
                "param": "level"
              }
            ],
            "name": "Drive"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.7,
                "min": 0,
                "param": "mix"
              },
              {
                "device": "d2",
                "max": 5,
                "min": 12,
                "param": "bits"
              }
            ],
            "name": "Dirt"
          },
          {
            "maps": [
              {
                "device": "d1",
                "max": 0.85,
                "min": 0.3,
                "param": "treble"
              },
              {
                "device": "d1",
                "max": 0.7,
                "min": 0.1,
                "param": "presence"
              }
            ],
            "name": "Bright"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    },
    {
      "description": "A compressor and an EQ for a group or the mix. Squeeze presses harder, Air and Weight lift the top and the bottom.",
      "name": "Glue",
      "rack": {
        "chains": [
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/compressor.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/eq.dsp"
                }
              }
            ],
            "id": "c1",
            "name": "Glue"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d1",
                "max": -30,
                "min": -6,
                "param": "threshold"
              },
              {
                "device": "d1",
                "max": 8,
                "min": 0,
                "param": "makeup"
              }
            ],
            "name": "Squeeze"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 6,
                "min": 0,
                "param": "high gain"
              }
            ],
            "name": "Air"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 6,
                "min": 0,
                "param": "low gain"
              }
            ],
            "name": "Weight"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    },
    {
      "description": "A compressor into a bass enhancer for a bass part. Tight evens the notes out, Growl adds harmonics a small speaker can play, Depth brings up the bottom octave.",
      "name": "Low end",
      "rack": {
        "chains": [
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/compressor.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/bassenhancer.dsp"
                }
              }
            ],
            "id": "c1",
            "name": "Low end"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d1",
                "max": -28,
                "min": -8,
                "param": "threshold"
              },
              {
                "device": "d1",
                "max": 6,
                "min": 0,
                "param": "makeup"
              }
            ],
            "name": "Tight"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.9,
                "min": 0.1,
                "param": "drive"
              }
            ],
            "name": "Growl"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.8,
                "min": 0.1,
                "param": "amount"
              }
            ],
            "name": "Depth"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    },
    {
      "description": "A short reverb with the mud taken out below it, for a piano or a guitar. Amount brings the room up, Size makes it larger, Warmth darkens its tail.",
      "name": "Room",
      "rack": {
        "chains": [
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/eq.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/reverb.dsp"
                }
              }
            ],
            "id": "c1",
            "name": "Room"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.4,
                "min": 0.04,
                "param": "mix"
              }
            ],
            "name": "Amount"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 2.4,
                "min": 0.4,
                "param": "decay"
              },
              {
                "device": "d2",
                "max": 45,
                "min": 20,
                "param": "predelay"
              }
            ],
            "name": "Size"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 3000,
                "min": 12000,
                "param": "damping"
              },
              {
                "device": "d1",
                "max": 140,
                "min": 60,
                "param": "low cut"
              }
            ],
            "name": "Warmth"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    },
    {
      "description": "An echo into a reverb. Space opens the room, Echo brings the repeats up.",
      "name": "Space",
      "rack": {
        "chains": [
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/delay.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/reverb.dsp"
                }
              }
            ],
            "id": "c1",
            "name": "Space"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.6,
                "min": 0.05,
                "param": "mix"
              },
              {
                "device": "d2",
                "max": 5,
                "min": 0.8,
                "param": "decay"
              }
            ],
            "name": "Space"
          },
          {
            "maps": [
              {
                "device": "d1",
                "max": 0.5,
                "min": 0,
                "param": "mix"
              },
              {
                "device": "d1",
                "max": 0.7,
                "min": 0.2,
                "param": "feedback"
              }
            ],
            "name": "Echo"
          },
          {
            "maps": [
              {
                "device": "d1",
                "max": 12000,
                "min": 1500,
                "param": "tone"
              },
              {
                "device": "d2",
                "max": 14000,
                "min": 2500,
                "param": "damping"
              }
            ],
            "name": "Tone"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    },
    {
      "description": "The sound as it is beside a chorused copy with its own reverb. Width brings the second chain up.",
      "name": "Wide beside dry",
      "rack": {
        "chains": [
          {
            "devices": [],
            "id": "c1",
            "name": "Dry"
          },
          {
            "devices": [
              {
                "id": "d1",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/chorus.dsp"
                }
              },
              {
                "id": "d2",
                "spec": {
                  "kind": "faust",
                  "path": "/home/claude/mainspring/modules/effects/reverb.dsp"
                }
              }
            ],
            "id": "c2",
            "name": "Wide"
          }
        ],
        "macros": [
          {
            "maps": [
              {
                "device": "d1",
                "max": 0.9,
                "min": 0.2,
                "param": "depth"
              },
              {
                "device": "d1",
                "max": 1,
                "min": 0.5,
                "param": "spread"
              }
            ],
            "name": "Width"
          },
          {
            "maps": [
              {
                "device": "d2",
                "max": 0.5,
                "min": 0,
                "param": "mix"
              }
            ],
            "name": "Room"
          }
        ],
        "type": "audio"
      },
      "type": "audio"
    }
  ]
}
```

### midifx.list

The MIDI effects on a track, in the order notes meet them. MIDI effects sit in front of the instrument and change notes as they pass: clip notes, live playing and the track's pattern alike. What comes out of the last one is what the instrument, the inserts and the track's MIDI output get. Recordings keep what was played in, before the effects.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |

Result: `MidiEffectList`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/midifx/list` with arguments `track`

Example, The bells start with none:

```ts
await ms.midifx.list({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.list",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "effects": []
}
```

### midifx.add

Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect. Built-ins load at once; modules and plugins load in the background (loading is true until they are ready; track.changed says when). Something that is not a MIDI effect stays in its place with an error and passes notes through. Use midifx.catalog for what is installed.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | no | Where in the chain, from 0; leave it out to add at the end. (≥ 0, ≤ 63) |
| `kind` | `"builtin" \| "wasm" \| "plugin"` | yes | What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only). (one of "builtin", "wasm", "plugin") |
| `name` | `string` | no | Built-in effect name, or a display name for a WebAssembly module. (up to 200 characters) |
| `code` | `string` | no | The module's bytes in base64, for kind wasm. (up to 1000000 characters) |
| `path` | `string` | no | A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer. (up to 4096 characters) |
| `pluginId` | `string` | no | The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. (up to 1000 characters) |
| `sandbox` | `boolean` | no | For plugins: run it in its own process (see slots.set). |

Result: `MidiEffect`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/midifx/add` with arguments `track`, `kind`, `name`

Sends: `track.changed`

Example, Arpeggiate the bells:

```ts
await ms.midifx.add({ track: "bells", kind: "builtin", name: "arpeggiator" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.add",
  "params": {
    "track": "bells",
    "kind": "builtin",
    "name": "arpeggiator"
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "arpeggiator",
  "loaded": "Arpeggiator",
  "loading": false,
  "error": "",
  "bypass": false,
  "params": [
    {
      "id": "pattern",
      "name": "Pattern",
      "min": 0,
      "max": 8,
      "default": 0,
      "value": 0,
      "choices": [
        "Up",
        "Down",
        "Up and down",
        "Random",
        "As played",
        "Converge",
        "Diverge",
        "Thumb",
        "Chord"
      ]
    },
    {
      "id": "rate",
      "name": "Rate",
      "min": 0,
      "max": 9,
      "default": 3,
      "value": 3,
      "choices": [
        "1/4",
        "1/8",
        "1/8 triplet",
        "1/16",
        "1/16 triplet",
        "1/32",
        "1/2",
        "1/8 dotted",
        "1/16 dotted",
        "1/32 triplet"
      ]
    },
    {
      "id": "octaves",
      "name": "Octaves",
      "min": 1,
      "max": 4,
      "default": 1,
      "value": 1
    },
    {
      "id": "gate",
      "name": "Gate",
      "min": 0.05,
      "max": 1,
      "default": 0.5,
      "value": 0.5
    },
    {
      "id": "latch",
      "name": "Latch",
      "min": 0,
      "max": 1,
      "default": 0,
      "value": 0,
      "choices": [
        "Off",
        "On"
      ]
    },
    {
      "id": "swing",
      "name": "Swing",
      "min": 0,
      "max": 0.75,
      "default": 0,
      "value": 0
    }
  ]
}
```

Example, A built-in needs a known name:

```ts
await ms.midifx.add({ track: "bells", kind: "builtin", name: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.add",
  "params": {
    "track": "bells",
    "kind": "builtin",
    "name": "nope"
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "nope",
  "loaded": "",
  "loading": false,
  "error": "no built-in instrument or MIDI effect called 'nope'",
  "bypass": false,
  "params": []
}
```

Example, A Wasm MIDI effect from a file:

```ts
await ms.midifx.add({ track: "bells", kind: "wasm", path: "{repo}/extensions/midi-effects-pack/modules/transpose.wasm" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.add",
  "params": {
    "track": "bells",
    "kind": "wasm",
    "path": "{repo}/extensions/midi-effects-pack/modules/transpose.wasm"
  }
}
```

```json
{
  "index": 0,
  "kind": "wasm",
  "name": "",
  "loaded": "",
  "loading": true,
  "error": "",
  "bypass": false,
  "params": []
}
```

### midifx.set

Replace the MIDI effect in one place of a track's chain. Keeps its place and bypass; parameter values start again from the new effect's defaults.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `kind` | `"builtin" \| "wasm" \| "plugin"` | yes | What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only). (one of "builtin", "wasm", "plugin") |
| `name` | `string` | no | Built-in effect name, or a display name for a WebAssembly module. (up to 200 characters) |
| `code` | `string` | no | The module's bytes in base64, for kind wasm. (up to 1000000 characters) |
| `path` | `string` | no | A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer. (up to 4096 characters) |
| `pluginId` | `string` | no | The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded. (up to 1000 characters) |
| `sandbox` | `boolean` | no | For plugins: run it in its own process (see slots.set). |

Result: `MidiEffect`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1007 Only from this computer (File access is only allowed to programs on the same computer as Signalbox.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/midifx/set` with arguments `track`, `index`, `kind`, `name`

Sends: `track.changed`

Example, Swap the arpeggiator for a chord (after midifx.add):

```ts
await ms.midifx.set({ track: "bells", index: 0, kind: "builtin", name: "chord" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.set",
  "params": {
    "track": "bells",
    "index": 0,
    "kind": "builtin",
    "name": "chord"
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "chord",
  "loaded": "Chord",
  "loading": false,
  "error": "",
  "bypass": false,
  "params": [
    {
      "id": "shape",
      "name": "Shape",
      "min": 0,
      "max": 13,
      "default": 2,
      "value": 2,
      "choices": [
        "Octave",
        "Fifth",
        "Major",
        "Minor",
        "Sus2",
        "Sus4",
        "Major 7",
        "Minor 7",
        "Dominant 7",
        "Diminished",
        "Augmented",
        "Fifth and octave",
        "Triad in the key",
        "Seventh in the key"
      ]
    },
    {
      "id": "inversion",
      "name": "Inversion",
      "min": 0,
      "max": 3,
      "default": 0,
      "value": 0,
      "choices": [
        "Root position",
        "First",
        "Second",
        "Third"
      ]
    }
  ]
}
```

Example, Nothing there to replace:

```ts
await ms.midifx.set({ track: "bells", index: 3, kind: "builtin", name: "chord" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.set",
  "params": {
    "track": "bells",
    "index": 3,
    "kind": "builtin",
    "name": "chord"
  }
}
```

```json
// error 1001
```

### midifx.remove

Take a MIDI effect out of a track's chain. Notes it was playing stop.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |

Result: `MidiEffectList`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/midifx/remove` with arguments `track`, `index`

Sends: `track.changed`

Example, Remove the arpeggiator (after midifx.add):

```ts
await ms.midifx.remove({ track: "bells", index: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.remove",
  "params": {
    "track": "bells",
    "index": 0
  }
}
```

```json
{
  "effects": []
}
```

### midifx.move

Move a MIDI effect to another place in the chain. The effects between shift over. Order matters: a scale before an arpeggiator corrects the held notes, after it corrects each step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `from` | `number` | yes | Its place now. (≥ 0, ≤ 63) |
| `to` | `number` | yes | Its new place. (≥ 0, ≤ 63) |

Result: `MidiEffectList`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: `/signalbox/midifx/move` with arguments `track`, `from`, `to`

Sends: `track.changed`

Example, Put the chord first (after midifx.add, midifx.add):

```ts
await ms.midifx.move({ track: "bells", from: 1, to: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.move",
  "params": {
    "track": "bells",
    "from": 1,
    "to": 0
  }
}
```

```json
{
  "effects": [
    {
      "index": 0,
      "kind": "builtin",
      "name": "chord",
      "loaded": "Chord",
      "loading": false,
      "error": "",
      "bypass": false,
      "params": [
        {
          "id": "shape",
          "name": "Shape",
          "min": 0,
          "max": 13,
          "default": 2,
          "value": 2,
          "choices": [
            "Octave",
            "Fifth",
            "Major",
            "Minor",
            "Sus2",
            "Sus4",
            "Major 7",
            "Minor 7",
            "Dominant 7",
            "Diminished",
            "Augmented",
            "Fifth and octave",
            "Triad in the key",
            "Seventh in the key"
          ]
        },
        {
          "id": "inversion",
          "name": "Inversion",
          "min": 0,
          "max": 3,
          "default": 0,
          "value": 0,
          "choices": [
            "Root position",
            "First",
            "Second",
            "Third"
          ]
        }
      ]
    },
    {
      "index": 1,
      "kind": "builtin",
      "name": "arpeggiator",
      "loaded": "Arpeggiator",
      "loading": false,
      "error": "",
      "bypass": false,
      "params": [
        {
          "id": "pattern",
          "name": "Pattern",
          "min": 0,
          "max": 8,
          "default": 0,
          "value": 0,
          "choices": [
            "Up",
            "Down",
            "Up and down",
            "Random",
            "As played",
            "Converge",
            "Diverge",
            "Thumb",
            "Chord"
          ]
        },
        {
          "id": "rate",
          "name": "Rate",
          "min": 0,
          "max": 5,
          "default": 3,
          "value": 3,
          "choices": [
            "1/4",
            "1/8",
            "1/8 triplet",
            "1/16",
            "1/16 triplet",
            "1/32"
          ]
        },
        {
          "id": "octaves",
          "name": "Octaves",
          "min": 1,
          "max": 4,
          "default": 1,
          "value": 1
        },
        {
          "id": "gate",
          "name": "Gate",
          "min": 0.05,
          "max": 1,
          "default": 0.5,
          "value": 0.5
        },
        {
          "id": "latch",
          "name": "Latch",
          "min": 0,
          "max": 1,
          "default": 0,
          "value": 0,
          "choices": [
            "Off",
            "On"
          ]
        }
      ]
    }
  ]
}
```

### midifx.setBypass

Turn a MIDI effect off (notes pass through) or back on. Safe during a show. Notes it was playing stop when it changes.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `bypass` | `boolean` | yes | True passes notes through untouched. |

Result: `MidiEffect`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/midifx/setBypass` with arguments `track`, `index`, `bypass`

Sends: `track.changed`

Example, Bypass the arpeggiator (after midifx.add):

```ts
await ms.midifx.setBypass({ track: "bells", index: 0, bypass: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.setBypass",
  "params": {
    "track": "bells",
    "index": 0,
    "bypass": true
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "arpeggiator",
  "loaded": "Arpeggiator",
  "loading": false,
  "error": "",
  "bypass": true,
  "params": [
    {
      "id": "pattern",
      "name": "Pattern",
      "min": 0,
      "max": 8,
      "default": 0,
      "value": 0,
      "choices": [
        "Up",
        "Down",
        "Up and down",
        "Random",
        "As played",
        "Converge",
        "Diverge",
        "Thumb",
        "Chord"
      ]
    },
    {
      "id": "rate",
      "name": "Rate",
      "min": 0,
      "max": 5,
      "default": 3,
      "value": 3,
      "choices": [
        "1/4",
        "1/8",
        "1/8 triplet",
        "1/16",
        "1/16 triplet",
        "1/32"
      ]
    },
    {
      "id": "octaves",
      "name": "Octaves",
      "min": 1,
      "max": 4,
      "default": 1,
      "value": 1
    },
    {
      "id": "gate",
      "name": "Gate",
      "min": 0.05,
      "max": 1,
      "default": 0.5,
      "value": 0.5
    },
    {
      "id": "latch",
      "name": "Latch",
      "min": 0,
      "max": 1,
      "default": 0,
      "value": 0,
      "choices": [
        "Off",
        "On"
      ]
    }
  ]
}
```

### midifx.setParameter

Set a parameter of a MIDI effect. The value is clamped to the parameter's range (list parameters round to a whole number) and kept with the project. Safe during a show.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `id` | `string` | yes | The parameter's id, from midifx.list. (1 to 200 characters) |
| `value` | `number` | yes | The new value, in the parameter's range. |

Result: `MidiEffect`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/midifx/setParameter` with arguments `track`, `index`, `id`, `value`

Sends: `track.changed`

Example, Arpeggiate in eighths (after midifx.add):

```ts
await ms.midifx.setParameter({ track: "bells", index: 0, id: "rate", value: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.setParameter",
  "params": {
    "track": "bells",
    "index": 0,
    "id": "rate",
    "value": 1
  }
}
```

```json
{
  "index": 0,
  "kind": "builtin",
  "name": "arpeggiator",
  "loaded": "Arpeggiator",
  "loading": false,
  "error": "",
  "bypass": false,
  "params": [
    {
      "id": "pattern",
      "name": "Pattern",
      "min": 0,
      "max": 8,
      "default": 0,
      "value": 0,
      "choices": [
        "Up",
        "Down",
        "Up and down",
        "Random",
        "As played",
        "Converge",
        "Diverge",
        "Thumb",
        "Chord"
      ]
    },
    {
      "id": "rate",
      "name": "Rate",
      "min": 0,
      "max": 5,
      "default": 3,
      "value": 1,
      "choices": [
        "1/4",
        "1/8",
        "1/8 triplet",
        "1/16",
        "1/16 triplet",
        "1/32"
      ]
    },
    {
      "id": "octaves",
      "name": "Octaves",
      "min": 1,
      "max": 4,
      "default": 1,
      "value": 1
    },
    {
      "id": "gate",
      "name": "Gate",
      "min": 0.05,
      "max": 1,
      "default": 0.5,
      "value": 0.5
    },
    {
      "id": "latch",
      "name": "Latch",
      "min": 0,
      "max": 1,
      "default": 0,
      "value": 0,
      "choices": [
        "Off",
        "On"
      ]
    }
  ]
}
```

Example, An unknown parameter is not found (after midifx.add):

```ts
await ms.midifx.setParameter({ track: "bells", index: 0, id: "nope", value: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.setParameter",
  "params": {
    "track": "bells",
    "index": 0,
    "id": "nope",
    "value": 1
  }
}
```

```json
// error 1001
```

### midifx.presets

List the presets of a MIDI effect. Presets are named sets of parameter values. A WebAssembly MIDI effect brings its own in a NAME.presets.json file beside it, the built-in effects (arpeggiator, chord, scale, note-length) come with theirs, and people save more with midifx.savePreset. A plugin has none here, and canSave is false for it. Sorted by name; a saved preset hides an effect's own preset of the same name. `current` marks the preset the effect's parameters sit on.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |

Result: `{ presets: Preset[]; /** Whether midifx.savePreset works for this effect. */ canSave: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: not available.

Example, No such effect:

```ts
await ms.midifx.presets({ track: "bells", index: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.presets",
  "params": {
    "track": "bells",
    "index": 0
  }
}
```

```json
// error 1001
```

### midifx.applyPreset

Set a MIDI effect's parameters to a preset. Every parameter the preset names goes to its value and the others go back to how they start, in one undo step. A value for a parameter the effect does not have is skipped; `set` counts the ones that were set.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `name` | `string` | yes | The preset's name, from midifx.presets. (1 to 80 characters) |

Result: `{ name: string; source: "module" | "user"; /** How many of the preset's values the module took. */ set: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/midifx/applyPreset` with arguments `track`, `index`, `name`

Sends: `track.changed`

Example, An unknown preset is not found (after midifx.add):

```ts
await ms.midifx.applyPreset({ track: "bells", index: 0, name: "No such preset" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.applyPreset",
  "params": {
    "track": "bells",
    "index": 0,
    "name": "No such preset"
  }
}
```

```json
// error 1001
```

### midifx.savePreset

Save a MIDI effect's parameter values as a preset. Writes the current value of every parameter to a file in the presets folder of this computer (~/.signalbox/presets/midi-effects/EFFECT/NAME.json), where every project finds it. Saving under a name that exists replaces that preset; an effect's own presets are never changed, a saved one of the same name is shown instead. The name is also the file's name, so it cannot hold / \ : * ? " < > |. Plugins keep their own presets and cannot be saved here.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `name` | `string` | yes | What to call the preset. (1 to 80 characters) |

Result: `{ name: string; source: "user"; /** The file it was written to. */ path: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1003 Capability unavailable (This server was built without the capability the call needs.); 1006 Failed (A file operation failed; the message says why.)

OSC: not available.

Example, A name that cannot be a file's name (after midifx.add):

```ts
await ms.midifx.savePreset({ track: "bells", index: 0, name: "a/b" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.savePreset",
  "params": {
    "track": "bells",
    "index": 0,
    "name": "a/b"
  }
}
```

```json
// error 1004
```

### midifx.removePreset

Remove a MIDI effect preset someone saved. Moves the preset's file to ~/.signalbox/removed, so a slip can be undone by moving it back. Presets that came with an effect stay; if a saved preset was hiding one of those, the effect's own shows again.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `index` | `number` | yes | The effect's place in the chain, from 0. (≥ 0, ≤ 63) |
| `name` | `string` | yes | The preset's name, from midifx.presets. (1 to 80 characters) |

Result: `{ /** The name of the preset that was removed. */ removed: string; /** Where its file is now. */ movedTo: string; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, An unknown preset is not found (after midifx.add):

```ts
await ms.midifx.removePreset({ track: "bells", index: 0, name: "No such preset" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.removePreset",
  "params": {
    "track": "bells",
    "index": 0,
    "name": "No such preset"
  }
}
```

```json
// error 1001
```

### midifx.catalog

What can go in a MIDI-effect chain on this computer. The built-in effects, then the WebAssembly MIDI effects that are turned on in Settings > Extensions (from the modules folders and from extensions such as the MIDI effects pack). Plugins are listed by the desktop app's plugin browser.

No parameters.

Result: `{ effects: MidiEffectChoice[]; }`

OSC: `/signalbox/midifx/catalog`

Example, The built-in arpeggiator comes first:

```ts
await ms.midifx.catalog();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "midifx.catalog",
  "params": {}
}
```

```json
{
  "effects": [
    {
      "kind": "builtin",
      "name": "arpeggiator",
      "title": "Arpeggiator",
      "description": "Plays held notes one at a time in a pattern, synced to the track's clock.",
      "source": "built-in",
      "path": "",
      "from": ""
    }
  ]
}
```

### mixer.setAutomationMode

Choose how a strip uses its automation: off, read, touch, latch or write. Recordings in progress on the strip end where they are. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a group id or "master". (1 to 64 characters) |
| `mode` | `AutomationMode` | yes | The mode. (one of "off", "read", "touch", "latch", "write") |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/setAutomationMode` with arguments `strip`, `mode`

Sends: `mixer.changed`

Example, Record the bells' fader by touch:

```ts
await ms.mixer.setAutomationMode({ strip: "bells", mode: "touch" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setAutomationMode",
  "params": {
    "strip": "bells",
    "mode": "touch"
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0,
  "automationMode": "touch"
}
```

### mixer.reenableAutomation

Let lanes overridden by hand play again. One lane (strip and target), every lane of a strip (strip only) or every lane of every strip (no params).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | no | A track id, a group id or "master". Leave out for every strip. (1 to 64 characters) |
| `target` | `AutomationTarget` | no | One lane's target. Leave out for every lane of the strip. (1 to 300 characters) |

Result: `{ /** False when nothing was overridden. */ reenabled: boolean; }`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/reenableAutomation`

Sends: `mixer.changed`

Example, Hand the bells' fader back to its lane (after mixer.setAutomation, mixer.setControl):

```ts
await ms.mixer.reenableAutomation();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.reenableAutomation",
  "params": {}
}
```

```json
{
  "reenabled": true
}
```

### mixer.touchControl

Hold or let go of a control, for touch and latch recording. A surface with touch-sensitive faders calls this when a fader is grabbed (down true) and released (false). Without it a control counts as held while it keeps moving and as let go after half a second without a change.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a group id or "master". (1 to 64 characters) |
| `target` | `AutomationTarget` | yes | The control's target. (1 to 300 characters) |
| `down` | `boolean` | yes | True when grabbed, false when let go. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/signalbox/mixer/touchControl` with arguments `strip`, `target`, `down`

Example, Grab the bells' fader:

```ts
await ms.mixer.touchControl({ strip: "bells", target: "gain", down: true });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.touchControl",
  "params": {
    "strip": "bells",
    "target": "gain",
    "down": true
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0
}
```

### mixer.shiftAutomation

Move or copy every lane's points in a range of a strip. Points from `from` up to `to` (quarters on the strip's clock) move by `delta` quarters, replacing what was at the destination; with copy true the originals stay. Lanes with no point in the range are left alone. One undo step. clips.move and clips.duplicate do this themselves when automationFollowsClips is on.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `strip` | `StripId` | yes | A track id, a group id or "master". (1 to 64 characters) |
| `from` | `number` | yes | Start of the range, in quarters. (≥ 0) |
| `to` | `number` | yes | End of the range, in quarters (after from). (≥ 0) |
| `delta` | `number` | yes | Quarters to move by (negative: earlier). |
| `copy` | `boolean` | no | True to keep the originals. Default false. |

Result: `Strip`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `mixer.changed`

Example, Move the bells' automation in the first bar a bar later (after mixer.setAutomation):

```ts
await ms.mixer.shiftAutomation({ strip: "bells", from: 0, to: 4, delta: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.shiftAutomation",
  "params": {
    "strip": "bells",
    "from": 0,
    "to": 4,
    "delta": 4
  }
}
```

```json
{
  "strip": "bells",
  "output": "main",
  "sends": [
    {
      "index": 0,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 1,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 2,
      "bus": "",
      "level": 0,
      "preFader": false
    },
    {
      "index": 3,
      "bus": "",
      "level": 0,
      "preFader": false
    }
  ],
  "automationEnabled": true,
  "automation": [],
  "latency": 0
}
```

### mixer.setAutomationFollowsClips

Choose whether moving or duplicating a clip takes the automation under it along. Saved with the project. On by default.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `on` | `boolean` | yes | True to move automation with clips. |

Result: `MixerState`

OSC: `/signalbox/mixer/setAutomationFollowsClips` with arguments `on`

Sends: `mixer.changed`

Example, Keep automation where it is when clips move:

```ts
await ms.mixer.setAutomationFollowsClips({ on: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "mixer.setAutomationFollowsClips",
  "params": {
    "on": false
  }
}
```

```json
{
  "latency": 0,
  "mixTarget": "out:1-2",
  "buses": [
    {
      "id": "main",
      "name": "Main",
      "output": "out:1-2",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "clock": "a",
      "peak": 0,
      "slots": [
        {
          "index": 0,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 1,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 2,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 3,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        }
      ]
    }
  ],
  "groups": [
    {
      "id": "main",
      "name": "Main",
      "kind": "sum",
      "link": false,
      "members": [
        "drums",
        "bells"
      ],
      "output": "out:1-2",
      "port": "",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "intensity": 1,
      "colour": 0,
      "holdsAudio": true,
      "holdsSignal": false,
      "clock": "a"
    }
  ],
  "automationFollowsClips": false
}
```

### transport.setQuantize

Set launch quantize: when locates, Stop and cue jumps happen while playing. Saved with the project. See LaunchQuantize.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `quantize` | `LaunchQuantize` | yes | none, 1/4, 1/2, 1bar, 2bars, 4bars or 8bars. (one of "none", "1/4", "1/2", "1bar", "2bars", "4bars", "8bars") |

Result: `TransportState`

OSC: `/signalbox/transport/setQuantize` with arguments `quantize`

Sends: `transport.changed`

Example, Jumps wait for the next bar:

```ts
await ms.transport.setQuantize({ quantize: "1bar" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "transport.setQuantize",
  "params": {
    "quantize": "1bar"
  }
}
```

```json
{
  "playing": false,
  "recording": false,
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0,
  "loop": {
    "enabled": false,
    "startSeconds": 0,
    "endSeconds": 0
  },
  "quantize": "1bar",
  "pending": null
}
```

### cues.list

The cue list, in play order, and where the playhead is in it.

No parameters.

Result: `CueList`

OSC: not available.

Example, No cues yet:

```ts
await ms.cues.list();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.list",
  "params": {}
}
```

```json
{
  "cues": [],
  "state": {
    "current": null,
    "queued": null,
    "queuedWhen": null,
    "waitLeft": null,
    "playing": false,
    "positionSeconds": 0,
    "startSeconds": null,
    "endSeconds": null
  }
}
```

### cues.add

Add another cue for a marker (to play its section again). Undoable. Every marker already has a cue of its own (adding a marker adds it), so this adds a repeat. It ends at the next marker in time unless given an end, and goes on to the next cue unless given another follow action.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `marker` | `MarkerId` | yes | The marker it starts at. (1 to 64 characters) |
| `index` | `number` | no | Where in the list (0 is first); left out to add it at the end. (≥ 0) |
| `follow` | `CueFollow` | no | What happens at its end. (one of "next", "stop", "wait", "loop") |
| `wait` | `number` | no | Seconds before the next cue plays, for follow wait (up to an hour). (≥ 0, ≤ 3600) |
| `end` | `string \| null` | no | The marker it ends at; null or left out for the next marker in time. (up to 64 characters) |
| `name` | `string \| null` | no | Its own name; null or left out to use the marker's. (1 to 200 characters) |
| `skip` | `boolean` | no | Skip it: it stays in the list, but Go and follow actions pass over it. |
| `loopFrom` | `number \| null` | no | For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue. (≥ 0, ≤ 9999) |
| `loopTo` | `number \| null` | no | For follow loop: the last bar to vamp, included; at or after loopFrom. (≥ 0, ≤ 9999) |

Result: `Cue`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `cues.changed`

Example, Cue the verse (after markers.add, markers.add):

```ts
await ms.cues.add({ marker: "m1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.add",
  "params": {
    "marker": "m1"
  }
}
```

```json
{
  "id": "q1",
  "marker": "m1",
  "end": null,
  "name": null,
  "title": "Verse",
  "follow": "next",
  "wait": 0,
  "skip": false,
  "loopFrom": null,
  "loopTo": null,
  "startSeconds": 8,
  "endSeconds": 24
}
```

Example, Vamp the chorus (after markers.add, markers.add):

```ts
await ms.cues.add({ marker: "m2", follow: "loop" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.add",
  "params": {
    "marker": "m2",
    "follow": "loop"
  }
}
```

```json
{
  "id": "q1",
  "marker": "m2",
  "end": null,
  "name": null,
  "title": "Chorus",
  "follow": "loop",
  "wait": 0,
  "skip": false,
  "loopFrom": null,
  "loopTo": null,
  "startSeconds": 24,
  "endSeconds": null
}
```

Example, An unknown marker is not found:

```ts
await ms.cues.add({ marker: "m9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.add",
  "params": {
    "marker": "m9"
  }
}
```

```json
// error 1001
```

### cues.update

Change a cue's marker, end, name, follow action, wait or skip. Undoable. Only the fields given change. A marker left with no cue gets a fresh one, after the cue of the marker before it in time.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `CueId` | yes | The cue. (1 to 64 characters) |
| `marker` | `MarkerId` | no | The marker it starts at. (1 to 64 characters) |
| `follow` | `CueFollow` | no | What happens at its end. (one of "next", "stop", "wait", "loop") |
| `wait` | `number` | no | Seconds before the next cue plays, for follow wait (up to an hour). (≥ 0, ≤ 3600) |
| `end` | `string \| null` | no | The marker it ends at; null or left out for the next marker in time. (up to 64 characters) |
| `name` | `string \| null` | no | Its own name; null or left out to use the marker's. (1 to 200 characters) |
| `skip` | `boolean` | no | Skip it: it stays in the list, but Go and follow actions pass over it. |
| `loopFrom` | `number \| null` | no | For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue. (≥ 0, ≤ 9999) |
| `loopTo` | `number \| null` | no | For follow loop: the last bar to vamp, included; at or after loopFrom. (≥ 0, ≤ 9999) |

Result: `Cue`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `cues.changed`

Example, Stop after the verse, wait 4 seconds, then play on (after markers.add, markers.add, cues.add):

```ts
await ms.cues.update({ id: "q1", follow: "wait", wait: 4 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.update",
  "params": {
    "id": "q1",
    "follow": "wait",
    "wait": 4
  }
}
```

```json
{
  "id": "q1",
  "marker": "m1",
  "end": null,
  "name": null,
  "title": "Verse",
  "follow": "wait",
  "wait": 4,
  "skip": false,
  "loopFrom": null,
  "loopTo": null,
  "startSeconds": 8,
  "endSeconds": 24
}
```

Example, An unknown cue is not found:

```ts
await ms.cues.update({ id: "q9", follow: "stop" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.update",
  "params": {
    "id": "q9",
    "follow": "stop"
  }
}
```

```json
// error 1001
```

### cues.remove

Remove a cue (its marker stays). Undoable. Removing a marker's last cue removes the marker too, since a marker and its cue are one thing; use skip to leave a section out without removing it.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `CueId` | yes | The cue. (1 to 64 characters) |

Result: `{ removed: CueId; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `cues.changed`

Example, Remove a cue (after markers.add, markers.add, cues.add):

```ts
await ms.cues.remove({ id: "q1" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.remove",
  "params": {
    "id": "q1"
  }
}
```

```json
{
  "removed": "q1"
}
```

### cues.move

Move a cue to another place in the play order. Undoable.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `id` | `CueId` | yes | The cue. (1 to 64 characters) |
| `index` | `number` | yes | Its new place (0 is first). (≥ 0) |

Result: `CueList`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `cues.changed`

Example, Play the chorus first (after markers.add, markers.add, cues.fromMarkers):

```ts
await ms.cues.move({ id: "q2", index: 0 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.move",
  "params": {
    "id": "q2",
    "index": 0
  }
}
```

```json
{
  "cues": [
    {
      "id": "q2",
      "marker": "m2",
      "end": null,
      "name": null,
      "title": "Chorus",
      "follow": "next",
      "wait": 0,
      "skip": false,
      "loopFrom": null,
      "loopTo": null,
      "startSeconds": 24,
      "endSeconds": null
    },
    {
      "id": "q1",
      "marker": "m1",
      "end": null,
      "name": null,
      "title": "Verse",
      "follow": "next",
      "wait": 0,
      "skip": false,
      "loopFrom": null,
      "loopTo": null,
      "startSeconds": 8,
      "endSeconds": 24
    }
  ],
  "state": {
    "current": null,
    "queued": null,
    "queuedWhen": null,
    "waitLeft": null,
    "playing": false,
    "positionSeconds": 0,
    "startSeconds": null,
    "endSeconds": null
  }
}
```

### cues.fromMarkers

Put the cue list in timeline order. Undoable. One cue per marker in time order, each keeping the follow action, wait and skip of that marker's first cue; repeats are dropped.

No parameters.

Result: `CueList`

Errors: 1010 Show-safe mode is on (Structural edits are refused while show-safe mode is on; turn it off with show.set.)

OSC: not available.

Sends: `cues.changed`

Example, Cue every marker (after markers.add, markers.add):

```ts
await ms.cues.fromMarkers();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.fromMarkers",
  "params": {}
}
```

```json
{
  "cues": [
    {
      "id": "q1",
      "marker": "m1",
      "end": null,
      "name": null,
      "title": "Verse",
      "follow": "next",
      "wait": 0,
      "skip": false,
      "loopFrom": null,
      "loopTo": null,
      "startSeconds": 8,
      "endSeconds": 24
    },
    {
      "id": "q2",
      "marker": "m2",
      "end": null,
      "name": null,
      "title": "Chorus",
      "follow": "next",
      "wait": 0,
      "skip": false,
      "loopFrom": null,
      "loopTo": null,
      "startSeconds": 24,
      "endSeconds": null
    }
  ],
  "state": {
    "current": null,
    "queued": null,
    "queuedWhen": null,
    "waitLeft": null,
    "playing": false,
    "positionSeconds": 0,
    "startSeconds": null,
    "endSeconds": null
  }
}
```

### cues.get

Where the playhead is in the cue list.

No parameters.

Result: `CueState`

OSC: not available.

Example, Outside every cue:

```ts
await ms.cues.get();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.get",
  "params": {}
}
```

```json
{
  "current": null,
  "queued": null,
  "queuedWhen": null,
  "waitLeft": null,
  "playing": false,
  "positionSeconds": 0,
  "startSeconds": null,
  "endSeconds": null
}
```

### cues.go

Go: the one button for playing a cue list. Stopped, it plays the current cue (or the first). While a wait counts down, it plays the next cue now. While playing, it queues the next cue for the end of this one, which also ends a loop and skips a stop.

No parameters.

Result: `CueState`

Errors: 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/cues/go`

Sends: `cues.state`, `transport.changed`

Example, Go from the top (after markers.add, markers.add, cues.fromMarkers):

```ts
await ms.cues.go();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.go",
  "params": {}
}
```

```json
{
  "current": "q1",
  "queued": null,
  "queuedWhen": null,
  "waitLeft": null,
  "playing": true,
  "positionSeconds": 8,
  "startSeconds": 8,
  "endSeconds": 24
}
```

Example, An empty list can't go:

```ts
await ms.cues.go();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.go",
  "params": {}
}
```

```json
// error 1004
```

### cues.jump

Go to a cue: now, at the next bar, or at the end of the cue playing. While stopped it goes there at once, and plays if play is true (otherwise it stands ready there for Go). A queued jump can be dropped with cues.cancel.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `cue` | `CueId` | yes | The cue. (1 to 64 characters) |
| `when` | `"now" \| "bar" \| "end"` | no | now (the default), bar (the next bar line of the first clock) or end (of the cue playing). (one of "now", "bar", "end") |
| `play` | `boolean` | no | Start playing when stopped (default true). |

Result: `CueState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/cues/jump` with arguments `cue`, `when`

Sends: `cues.state`, `transport.changed`

Example, Stand ready at the chorus (after markers.add, markers.add, cues.fromMarkers):

```ts
await ms.cues.jump({ cue: "q2", play: false });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.jump",
  "params": {
    "cue": "q2",
    "play": false
  }
}
```

```json
{
  "current": "q2",
  "queued": null,
  "queuedWhen": null,
  "waitLeft": null,
  "playing": false,
  "positionSeconds": 24,
  "startSeconds": 24,
  "endSeconds": null
}
```

Example, An unknown cue is not found:

```ts
await ms.cues.jump({ cue: "q9" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.jump",
  "params": {
    "cue": "q9"
  }
}
```

```json
// error 1001
```

### cues.cancel

Drop a queued jump and stop a wait from playing.

No parameters.

Result: `CueState`

OSC: `/signalbox/cues/cancel`

Example, Nothing to cancel:

```ts
await ms.cues.cancel();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "cues.cancel",
  "params": {}
}
```

```json
{
  "current": null,
  "queued": null,
  "queuedWhen": null,
  "waitLeft": null,
  "playing": false,
  "positionSeconds": 0,
  "startSeconds": null,
  "endSeconds": null
}
```

### drums.get

A drum rack's kit: its pads, what each plays, how it sounds and what it is doing. Drum machine tracks hold a drum rack with synthesized drums, drum rack tracks one with pads for samples; any track can hold one (slots.set kind drums). Each pad has a note, a name, a colour, a source and its sound values. light, hits and playing say what it is doing now, for pad controller lights.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | no | The slot holding the drum rack; leave out for the track's first. (≥ 0, ≤ 127) |

Result: `DrumKit`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/drums/get` with arguments `track`, `slot`

Example, The kick is pad 0, bottom-left (after slots.set):

```ts
await ms.drums.get({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.get",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "track": "bells",
  "slot": 0,
  "name": "Boom",
  "banks": 1,
  "volume": 0,
  "pads": [
    {
      "index": 0,
      "bank": 0,
      "row": 0,
      "column": 0,
      "note": 36,
      "label": "Kick",
      "shade": "#e11d48",
      "source": "synth",
      "model": "kick",
      "character": "analog",
      "light": "ready",
      "hits": 0,
      "playing": 0
    }
  ]
}
```

Example, A track without a drum rack:

```ts
await ms.drums.get({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.get",
  "params": {
    "track": "bells"
  }
}
```

```json
// error 1001
```

### drums.set

Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own. Give one of preset (a kit from drums.catalog), folder (a folder of WAV files: one per pad, by the note in its name such as "36 kick.wav", else in name order) or kit (pads as drums.get gives them). A drum rack already in the slot stays loaded, so sounds ringing go on; with none there, one is put in. Sound values set by hand stay unless reset is true (presets and folders always start fresh). One undo step.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | no | The slot holding the drum rack; leave out for the track's first. (≥ 0, ≤ 127) |
| `preset` | `string` | no | A built-in kit's id. (up to 40 characters) |
| `folder` | `string` | no | A folder of WAV files on this computer (local only). (up to 4096 characters) |
| `kit` | `{ name?: string; banks?: number; volume?: number; pads?: DrumPadChange[]; }` | no | The kit: name, banks (1-8), volume and pads. |
| `reset` | `boolean` | no | Drop sound values set by hand, so the kit's own play. |

Result: `DrumKit`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/drums/set` with arguments `track`, `preset`

Sends: `slot.changed`

Example, Load the punchy kit (after slots.set):

```ts
await ms.drums.set({ track: "bells", preset: "punch" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.set",
  "params": {
    "track": "bells",
    "preset": "punch"
  }
}
```

```json
{
  "track": "bells",
  "slot": 0,
  "name": "Punch",
  "banks": 1,
  "volume": 0,
  "pads": [
    {
      "index": 0,
      "bank": 0,
      "row": 0,
      "column": 0,
      "note": 36,
      "label": "Kick",
      "shade": "#e11d48",
      "source": "synth",
      "model": "kick",
      "character": "punch",
      "light": "ready",
      "hits": 0,
      "playing": 0
    }
  ]
}
```

Example, Two banks of empty pads:

```ts
await ms.drums.set({ track: "bells", kit: {name: "Mine", banks: 2} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.set",
  "params": {
    "track": "bells",
    "kit": {
      "name": "Mine",
      "banks": 2
    }
  }
}
```

```json
{
  "track": "bells",
  "slot": 0,
  "name": "Mine",
  "banks": 2,
  "volume": 0,
  "pads": []
}
```

Example, An unknown kit:

```ts
await ms.drums.set({ track: "bells", preset: "nope" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.set",
  "params": {
    "track": "bells",
    "preset": "nope"
  }
}
```

```json
// error 1004
```

### drums.setPad

Change one pad: what it plays, its note, name, colour, choke group or sound. Leave out what stays. Sound values (tune ... start) are the slot's parameters, so they change like mixer.setParameter (and stop automation of them from playing until re-enabled, as any hand move does). Giving a source of sample with a path, or of synth with a model, starts the pad from that voice's own sound unless sound values are given too. A path is local only. effects replaces the pad's own effect chain; each effect passes the same checks as slots.set.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | no | The slot holding the drum rack; leave out for the track's first. (≥ 0, ≤ 127) |
| `pad` | `number` | yes | The pad's index from 0. (≥ 0, ≤ 127) |
| `change` | `DrumPadChange` | yes | What to change. |

Result: `DrumPad`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: not available.

Example, Rename the clap and put it in choke group 2 (after slots.set):

```ts
await ms.drums.setPad({ track: "bells", pad: 3, change: {name: "Big clap", choke: 2} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.setPad",
  "params": {
    "track": "bells",
    "pad": 3,
    "change": {
      "name": "Big clap",
      "choke": 2
    }
  }
}
```

```json
{
  "index": 3,
  "bank": 0,
  "row": 0,
  "column": 3,
  "note": 39,
  "label": "Big clap",
  "name": "Big clap",
  "shade": "#eab308",
  "source": "synth",
  "model": "clap",
  "choke": 2,
  "light": "ready",
  "hits": 0,
  "playing": 0
}
```

Example, Tune the kick down (after slots.set):

```ts
await ms.drums.setPad({ track: "bells", pad: 0, change: {tune: -3} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.setPad",
  "params": {
    "track": "bells",
    "pad": 0,
    "change": {
      "tune": -3
    }
  }
}
```

```json
{
  "index": 0,
  "bank": 0,
  "row": 0,
  "column": 0,
  "note": 36,
  "label": "Kick",
  "shade": "#e11d48",
  "source": "synth",
  "model": "kick",
  "character": "analog",
  "light": "ready",
  "hits": 0,
  "playing": 0,
  "tune": -3
}
```

Example, Put a tuner on the kick alone (after slots.set):

```ts
await ms.drums.setPad({ track: "bells", pad: 0, change: {effects: [{kind: "builtin", name: "tuner"}]} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.setPad",
  "params": {
    "track": "bells",
    "pad": 0,
    "change": {
      "effects": [
        {
          "kind": "builtin",
          "name": "tuner"
        }
      ]
    }
  }
}
```

```json
{
  "index": 0,
  "bank": 0,
  "row": 0,
  "column": 0,
  "note": 36,
  "label": "Kick",
  "shade": "#e11d48",
  "source": "synth",
  "model": "kick",
  "character": "analog",
  "light": "ready",
  "hits": 0,
  "playing": 0,
  "effects": [
    {
      "kind": "builtin",
      "name": "tuner"
    }
  ]
}
```

Example, No pad 40 in one bank (after slots.set):

```ts
await ms.drums.setPad({ track: "bells", pad: 40, change: {tune: 1} });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.setPad",
  "params": {
    "track": "bells",
    "pad": 40,
    "change": {
      "tune": 1
    }
  }
}
```

```json
// error 1001
```

### drums.hit

Play a pad now, as if it was struck: for pad controllers, phones and panels. Give pad (its index) or note. Velocity 0 releases a gate pad. Hits play at once and are not recorded; to record, send notes to the track's MIDI input instead.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `pad` | `number` | no | The pad's index from 0. (≥ 0, ≤ 127) |
| `velocity` | `number` | no | How hard, 0 to 1 (default 0.8); 0 releases. (≥ 0, ≤ 1) |
| `note` | `number` | no | Play the pad on this note instead of naming the pad. (≥ 0, ≤ 127) |
| `slot` | `number` | no | The slot holding the drum rack; leave out for the track's first. (≥ 0, ≤ 127) |

Result: `{ /** The pad played. */ pad: number; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/drums/hit` with arguments `track`, `pad`, `velocity`

Example, Hit the snare (after slots.set):

```ts
await ms.drums.hit({ track: "bells", pad: 2, velocity: 1 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.hit",
  "params": {
    "track": "bells",
    "pad": 2,
    "velocity": 1
  }
}
```

```json
{
  "pad": 2
}
```

Example, Hit whatever is on note 42 (after slots.set):

```ts
await ms.drums.hit({ track: "bells", note: 42 });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.hit",
  "params": {
    "track": "bells",
    "note": 42
  }
}
```

```json
{
  "pad": 4
}
```

### drums.lights

What every pad of a drum rack is doing, small enough to poll for controller lights. The same as drums.pads events, for one rack, on demand.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `slot` | `number` | no | The slot holding the drum rack; leave out for the track's first. (≥ 0, ≤ 127) |

Result: `{ track: TrackId; slot: number; pads: DrumPadLight[]; }`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1004 Invalid value (A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read.)

OSC: `/signalbox/drums/lights` with arguments `track`, `slot`

Example, All ready (after slots.set):

```ts
await ms.drums.lights({ track: "bells" });
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.lights",
  "params": {
    "track": "bells"
  }
}
```

```json
{
  "track": "bells",
  "slot": 0,
  "pads": [
    {
      "index": 0,
      "light": "ready",
      "hits": 0,
      "playing": 0,
      "shade": "#e11d48"
    }
  ]
}
```

### drums.catalog

The drum voices, characters and built-in kits a drum rack offers. Voices are synthesized: each has a General MIDI note it starts on and a colour.

No parameters.

Result: `{ voices: { id: string; name: string; note: number; colour: string; }[]; characters: string[]; kits: { id: string; name: string; description: string; }[]; }`

OSC: `/signalbox/drums/catalog`

Example, Kick first:

```ts
await ms.drums.catalog();
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "drums.catalog",
  "params": {}
}
```

```json
{
  "voices": [
    {
      "id": "kick",
      "name": "Kick",
      "note": 36,
      "colour": "#e11d48"
    }
  ],
  "characters": [
    "analog",
    "punch",
    "tight",
    "digital",
    "vintage"
  ],
  "kits": [
    {
      "id": "boom",
      "name": "Boom",
      "description": ""
    }
  ]
}
```

## Events

### transport.changed

The transport started, stopped, started or stopped recording, moved, or its loop changed.

Data: `TransportState`

```json
{
  "jsonrpc": "2.0",
  "method": "transport.changed",
  "params": {
    "playing": true,
    "recording": false,
    "sampleRate": 48000,
    "positionSamples": 0,
    "positionSeconds": 0,
    "loop": {
      "enabled": false,
      "startSeconds": 0,
      "endSeconds": 0
    }
  }
}
```

### clocks.tick

Where every clock is now. About 20 times a second while playing, and once on stop.

Data: `ClockTick`

```json
{
  "jsonrpc": "2.0",
  "method": "clocks.tick",
  "params": {
    "positionSamples": 96000,
    "clocks": [
      {
        "id": "a",
        "bpm": 120,
        "quarter": 4,
        "bar": 2,
        "beat": 1
      },
      {
        "id": "b",
        "bpm": 90,
        "quarter": 3,
        "bar": 1,
        "beat": 7
      }
    ]
  }
}
```

### clocks.changed

A clock's tempo, meter or link changed, from the API or the app.

Data: `ClockState`

```json
{
  "jsonrpc": "2.0",
  "method": "clocks.changed",
  "params": {
    "id": "a",
    "bpm": 132,
    "meter": {
      "numerator": 4,
      "denominator": 4
    },
    "link": null,
    "quarter": 0,
    "bar": 1,
    "beat": 1
  }
}
```

### tracks.changed

Tracks were added, removed or reordered.

Data: `TrackList`

```json
{
  "jsonrpc": "2.0",
  "method": "tracks.changed",
  "params": {
    "tracks": [
      {
        "id": "drums",
        "name": "drums",
        "kind": "midi",
        "clock": "a",
        "gain": 0.8,
        "pan": 0,
        "muted": false,
        "solo": false,
        "armed": false
      }
    ]
  }
}
```

### track.changed

A track's settings changed, from the API or the app.

Data: `Track`

```json
{
  "jsonrpc": "2.0",
  "method": "track.changed",
  "params": {
    "id": "bells",
    "name": "bells",
    "kind": "midi",
    "clock": "b",
    "gain": 0.8,
    "pan": 0,
    "muted": true,
    "solo": false,
    "armed": false,
    "monitor": "auto",
    "input": {
      "left": -1,
      "right": -1,
      "midi": false
    },
    "clips": [],
    "slots": [
      {
        "index": 0,
        "kind": "builtin",
        "name": "synth",
        "loaded": "synth",
        "loading": false,
        "error": "",
        "bypassedForCpu": false
      },
      {
        "index": 1,
        "kind": "",
        "name": "",
        "loaded": "",
        "loading": false,
        "error": "",
        "bypassedForCpu": false
      },
      {
        "index": 2,
        "kind": "",
        "name": "",
        "loaded": "",
        "loading": false,
        "error": "",
        "bypassedForCpu": false
      },
      {
        "index": 3,
        "kind": "",
        "name": "",
        "loaded": "",
        "loading": false,
        "error": "",
        "bypassedForCpu": false
      },
      {
        "index": 4,
        "kind": "",
        "name": "",
        "loaded": "",
        "loading": false,
        "error": "",
        "bypassedForCpu": false
      }
    ]
  }
}
```

### clips.changed

A track's clips changed.

Data: `{ track: TrackId; clips: Clip[]; }`

```json
{
  "jsonrpc": "2.0",
  "method": "clips.changed",
  "params": {
    "track": "drums",
    "clips": [
      {
        "id": "c1",
        "type": "midi",
        "name": "",
        "start": 0,
        "length": 4,
        "notes": [
          {
            "start": 0,
            "length": 0.5,
            "pitch": 60,
            "velocity": 0.8
          }
        ]
      }
    ]
  }
}
```

### slot.changed

A slot finished loading, was emptied, or was bypassed for CPU.

Data: `SlotState`

```json
{
  "jsonrpc": "2.0",
  "method": "slot.changed",
  "params": {
    "track": "drums",
    "index": 0,
    "kind": "builtin",
    "name": "synth",
    "loaded": "synth",
    "loading": false,
    "error": "",
    "bypassedForCpu": false
  }
}
```

### mixer.changed

A group, a strip's routing, automation or controls, or a parameter changed, from the API or the app. When the mix outputs change, strip is "mix".

Data: `{ /** The track or group that changed, or "mix" for the mix outputs. */ strip: string; /** True when a group was removed. */ removed?: boolean; bus?: Bus; routing?: Strip; group?: Group; }`

```json
{
  "jsonrpc": "2.0",
  "method": "mixer.changed",
  "params": {
    "strip": "g1",
    "bus": {
      "id": "g1",
      "name": "Reverb",
      "gain": 1,
      "pan": 0,
      "muted": false,
      "clock": "a",
      "peak": 0,
      "slots": [
        {
          "index": 0,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 1,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 2,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        },
        {
          "index": 3,
          "kind": "",
          "name": "",
          "loaded": "",
          "error": ""
        }
      ],
      "output": "main"
    },
    "routing": {
      "strip": "g1",
      "output": "main",
      "sends": [],
      "automationEnabled": true,
      "automation": [],
      "latency": 0
    }
  }
}
```

### export.progress

An export started, moved on (about 10 times a second), finished, failed or was cancelled.

Data: `ExportStatus`

```json
{
  "jsonrpc": "2.0",
  "method": "export.progress",
  "params": {
    "running": false,
    "finished": true,
    "progress": 1,
    "error": "",
    "files": [
      "/Users/me/bounce/mix.wav"
    ],
    "seconds": 12.5,
    "gainDb": 0,
    "lufs": null,
    "peakDb": null
  }
}
```

### tracks.listening

A listen for levels (`tracks.levelByListening`) started or ended; when it ended, `tracks` says what was heard and where each fader went.

Data: `ListenStatus`

```json
{
  "jsonrpc": "2.0",
  "method": "tracks.listening",
  "params": {
    "running": false,
    "finished": true,
    "progress": 1,
    "error": "",
    "tracks": [
      {
        "id": "t3",
        "role": "lead",
        "loudness": -31.2,
        "gain": 0.8,
        "changed": true
      }
    ]
  }
}
```

### project.changed

A project was opened, created or saved, or got unsaved changes.

Data: `ProjectState`

```json
{
  "jsonrpc": "2.0",
  "method": "project.changed",
  "params": {
    "path": "",
    "dirty": true,
    "sampleRate": 48000
  }
}
```

### recording.finished

A recording pass ended and its clips are on their tracks.

Data: `{ tracks: TrackId[]; }`

```json
{
  "jsonrpc": "2.0",
  "method": "recording.finished",
  "params": {
    "tracks": [
      "t1"
    ]
  }
}
```

### session.error

Something failed in the background, such as a slot that could not load.

Data: `{ message: string; track?: TrackId; slot?: number; }`

```json
{
  "jsonrpc": "2.0",
  "method": "session.error",
  "params": {
    "message": "Faust: 1 : ERROR : syntax error",
    "track": "drums",
    "slot": 1
  }
}
```

### extensions.changed

An extension was installed, removed, started, stopped, crashed or restarted.

Data: `Extension`

```json
{
  "jsonrpc": "2.0",
  "method": "extensions.changed",
  "params": {
    "id": "org.signalbox.step-sequencer",
    "name": "Step sequencer",
    "version": "0.1.0",
    "description": "A 16-step drum and note sequencer with its own panel.",
    "path": "/Users/me/signalbox/extensions/step-sequencer",
    "enabled": true,
    "state": "running",
    "restarts": 0,
    "permissions": [
      "transport",
      "clocks",
      "tracks",
      "clips",
      "slots"
    ],
    "panel": "/extensions/org.signalbox.step-sequencer/",
    "views": [
      {
        "id": "org.signalbox.step-sequencer/pattern",
        "title": "Step sequencer",
        "region": "bottom",
        "url": "/extensions/org.signalbox.step-sequencer/index.html"
      }
    ],
    "error": ""
  }
}
```

### extensions.log

A line an extension printed (stdout or stderr), or a note from Signalbox about it (host).

Data: `{ extension: ExtensionId; /** host: a line from Signalbox about the extension (started, reloaded, exited). */ stream: "stdout" | "stderr" | "host"; line: string; }`

```json
{
  "jsonrpc": "2.0",
  "method": "extensions.log",
  "params": {
    "extension": "org.signalbox.step-sequencer",
    "stream": "stdout",
    "line": "Step sequencer ready on track t3"
  }
}
```

### ports.frame

What an output port should show at atMs: every lane routed to it and the cues since the last frame. Sent only to the connection that registered the port, without subscribing.

Data: `PortFrame`

```json
{
  "jsonrpc": "2.0",
  "method": "ports.frame",
  "params": {
    "port": "dmx",
    "atMs": 1765300000000,
    "sendAtMs": 1765300000000,
    "playing": true,
    "values": [
      {
        "track": "t1",
        "lane": "dim",
        "address": "1/1",
        "value": 127.5
      }
    ],
    "cues": []
  }
}
```

### show.changed

Show-safe was turned on or off, or the preloaded project changed or finished loading.

Data: `ShowState`

```json
{
  "jsonrpc": "2.0",
  "method": "show.changed",
  "params": {
    "safe": true,
    "preload": {
      "path": "/Users/me/Songs/Second",
      "ready": true,
      "slots": 2,
      "slotsReady": 2,
      "audioFiles": 5,
      "errors": []
    }
  }
}
```

### bus.message

A message someone sent with bus.post.

Data: `BusMessage`

```json
{
  "jsonrpc": "2.0",
  "method": "bus.message",
  "params": {
    "topic": "org.signalbox.setlist",
    "data": {
      "song": 2
    }
  }
}
```

### theme.changed

The theme in use changed: switched, or its file was edited. Also sent when themes were added or removed.

Data: `{ active: ThemeId; }`

```json
{
  "jsonrpc": "2.0",
  "method": "theme.changed",
  "params": {
    "active": "light"
  }
}
```

### layout.changed

The window layout in use changed: switched, saved, removed, or rearranged by the user.

Data: `{ active: LayoutId; }`

```json
{
  "jsonrpc": "2.0",
  "method": "layout.changed",
  "params": {
    "active": "studio"
  }
}
```

### markers.changed

Markers were added, removed, renamed or moved, from the API, the app or an undo.

Data: `MarkerList`

```json
{
  "jsonrpc": "2.0",
  "method": "markers.changed",
  "params": {
    "markers": [
      {
        "id": "m1",
        "name": "Verse",
        "seconds": 0,
        "colour": null,
        "end": null
      },
      {
        "id": "m2",
        "name": "Chorus",
        "seconds": 32,
        "colour": 2,
        "end": null
      }
    ]
  }
}
```

### performance.dropout

The audio ran late or the device dropped out. Sent at most once a second while it keeps happening.

Data: `Performance`

```json
{
  "jsonrpc": "2.0",
  "method": "performance.dropout",
  "params": {
    "sampleRate": 48000,
    "blockSize": 256,
    "load": 0.93,
    "peakLoad": 1.4,
    "blocks": 18000,
    "lateBlocks": 3,
    "dropouts": 1,
    "tracks": [
      {
        "track": "bells",
        "load": 0.8,
        "peakLoad": 1.3
      }
    ]
  }
}
```

### samples.changed

The sample library changed: a scan made progress or finished, or a sample was tagged, starred or corrected. At most a few times a second.

Data: `SampleScan`

```json
{
  "jsonrpc": "2.0",
  "method": "samples.changed",
  "params": {
    "scanning": true,
    "folder": "/Users/me/Samples",
    "seen": 420,
    "analysed": 37,
    "samples": 1520
  }
}
```

### samples.fetchRequested

Someone asked for an away sample (samples.fetch, or a preview of it). The extension named in provider downloads the file to path and calls samples.arrived.

Data: `{ path: string; provider: string; }`

```json
{
  "jsonrpc": "2.0",
  "method": "samples.fetchRequested",
  "params": {
    "path": "/Users/me/Splice/sounds/packs/Lo-Fi Keys/kick.wav",
    "provider": "org.signalbox.library-sync"
  }
}
```

### cues.changed

The cue list changed: a cue was added, removed, moved or changed, or a marker it uses moved.

Data: `CueList`

```json
{
  "jsonrpc": "2.0",
  "method": "cues.changed",
  "params": {
    "cues": [
      {
        "id": "q1",
        "marker": "m1",
        "end": null,
        "name": null,
        "title": "Verse",
        "follow": "next",
        "wait": 0,
        "skip": false,
        "loopFrom": null,
        "loopTo": null,
        "startSeconds": 8,
        "endSeconds": 24
      }
    ],
    "state": {
      "current": null,
      "queued": null,
      "queuedWhen": null,
      "waitLeft": null,
      "playing": false,
      "positionSeconds": 0,
      "startSeconds": null,
      "endSeconds": null
    }
  }
}
```

### cues.state

The current cue, a queued jump or a wait changed: a cue started, stopped, or is counting down.

Data: `CueState`

```json
{
  "jsonrpc": "2.0",
  "method": "cues.state",
  "params": {
    "current": "q1",
    "queued": null,
    "queuedWhen": null,
    "waitLeft": null,
    "playing": true,
    "positionSeconds": 8,
    "startSeconds": 8,
    "endSeconds": 24
  }
}
```

### drums.pads

Pads of a drum rack started or stopped sounding: for lights on pad controllers. Sent at most about 20 times a second, only to subscribers.

Data: `{ track: TrackId; slot: number; /** Only the pads that changed. */ pads: DrumPadLight[]; }`

```json
{
  "jsonrpc": "2.0",
  "method": "drums.pads",
  "params": {
    "track": "beat",
    "slot": 0,
    "pads": [
      {
        "index": 2,
        "light": "playing",
        "hits": 5,
        "playing": 1,
        "shade": "#f97316"
      }
    ]
  }
}
```

## Types

### ClockId

A clock's id, such as "a".

```ts
type ClockId = string;
```

### TrackId

A track's id, such as "drums".

```ts
type TrackId = string;
```

### Bpm

Tempo in quarter notes per minute.

```ts
type Bpm = number;
```

### EventName

```ts
type EventName = "transport.changed" | "clocks.tick" | "clocks.changed" | "tracks.changed" | "track.changed" | "clips.changed" | "slot.changed" | "mixer.changed" | "export.progress" | "tracks.listening" | "project.changed" | "recording.finished" | "session.error" | "extensions.changed" | "extensions.log" | "ports.frame" | "show.changed" | "bus.message" | "theme.changed" | "layout.changed" | "markers.changed" | "performance.dropout" | "samples.changed" | "samples.fetchRequested" | "cues.changed" | "cues.state" | "drums.pads";
```

### Hello

```ts
type Hello = {
  app: "Signalbox";
  appVersion: string;
  /** This schema's info.version. */
  apiVersion: string;
  /** The engine's sample rate in Hz. */
  sampleRate: number;
  /** Optional features this server has: "faust" (live-coded Faust in slots) and "plugins" (VST3, Audio Unit and scanned CLAP plugins, in the desktop app), "wasm" (WebAssembly modules) and "clap" (CLAP plugins by file path). */
  capabilities: string[];
  /** True when you connected from the same computer, so file methods (project.save, project.open, clips.addAudio, Faust from a path) are allowed. */
  local: boolean;
  /** The extension this connection belongs to, or null. */
  extension: null | ExtensionId;
  /** What this connection may call, or null for everything. */
  permissions: null | Permission[];
};
```

### TransportState

```ts
type TransportState = {
  playing: boolean;
  recording: boolean;
  sampleRate: number;
  /** The playhead, in samples from the start of the timeline. */
  positionSamples: number;
  positionSeconds: number;
  loop: {
    enabled: boolean;
    startSeconds: number;
    endSeconds: number;
  };
  quantize?: LaunchQuantize;
  /** A quantized locate or stop waiting for its moment; null when none. */
  pending?: {
    kind: "locate" | "stop";
    /** When it happens (timeline seconds). */
    atSeconds: number;
    /** Where a locate goes. */
    targetSeconds: number | null;
  } | null;
  /** Punch in and out: with it on, Record only records between the two points. */
  punch?: {
    enabled: boolean;
    inSeconds: number;
    outSeconds: number;
  };
  /** Bars clicked before a recording that starts from stopped; 0 for none. */
  countInBars?: number;
  /** A click on every beat of a clock while playing (outputs 1-2 and the first clock unless `click` says otherwise; never exported). */
  metronome?: boolean;
  /** Record was pressed and has not started yet: it is counting in, or playing up to the punch-in point. */
  recordWaiting?: boolean;
  /** Seconds of count-in left; 0 when not counting in. */
  countInLeftSeconds?: number;
  /** Where the metronome and the count-in click, when it is not outputs 1-2 at full level on the first clock. */
  click?: {
    /** The left output of the pair the click goes to: 1 is outputs 1-2, 3 is outputs 3-4. */
    output: number;
    /** The click's level in dB. */
    levelDb: number;
    /** The clock the metronome follows. Left out: the first clock. */
    clock?: ClockId;
  };
};
```

### Meter

```ts
type Meter = {
  numerator: number;
  denominator: 1 | 2 | 4 | 8 | 16 | 32;
};
```

### ClockLink

```ts
type ClockLink = {
  parent: ClockId;
  ratio: number;
};
```

### ClockState

```ts
type ClockState = {
  id: ClockId;
  /** The tempo in effect, following links. */
  bpm: number;
  meter: Meter;
  /** null for a free clock. A new link shows here once it takes effect, at the parent's next bar line. */
  link: null | ClockLink;
  /** Position in quarters from the clock's start. */
  quarter: number;
  /** Bar number, counted from 1 in the current meter. */
  bar: number;
  /** Beat within the bar, counted from 1 in the meter's beat unit. */
  beat: number;
  /** Present when the tempo changes along the clock: every tempo, the base first. */
  tempos?: TempoChange[];
  /** Present when the meter changes along the clock: every meter, the base first. */
  meters?: MeterChange[];
  /** Present when the clock has a key. */
  key?: ClockKey;
  /** Present when the clock has chords along it: every chord, in order. */
  chords?: ChordChange[];
  /** Key changes after the start, in order. Present only when there are any. */
  keyChanges?: KeyChange[];
  /** Present when the clock has a tuning other than twelve equal steps at A = 440 Hz. */
  tuning?: ClockTuning;
};
```

### ClockPosition

```ts
type ClockPosition = {
  id: ClockId;
  bpm: number;
  quarter: number;
  bar: number;
  beat: number;
};
```

### ClockTick

```ts
type ClockTick = {
  positionSamples: number;
  clocks: ClockPosition[];
};
```

### Subscriptions

```ts
type Subscriptions = {
  /** Every event this connection is now subscribed to. */
  events: EventName[];
};
```

### ClipId

A clip's id, unique within the project.

```ts
type ClipId = string;
```

### TrackKind

A track kind's id (letters, digits and . - _ /). Bundled: audio (records and plays audio), midi (notes into an instrument) and signal (curve and cue lanes for an output port such as lights). Kind packages and extensions add more.

```ts
type TrackKind = string;
```

### MonitorMode

When a track's input is heard: never, while armed, or always.

```ts
type MonitorMode = "off" | "auto" | "on";
```

### ClipPlayer

How a track plays audio clips that follow the tempo. stretch keeps their pitch while the tempo moves (the time stretcher). varispeed plays them faster or slower like tape, so pitch follows speed; on a varispeed track new audio clips follow the tempo from the start. Clips at their own speed play the same either way.

```ts
type ClipPlayer = "stretch" | "varispeed";
```

### SlotKind

```ts
type SlotKind = "" | "builtin" | "faust" | "plugin" | "wasm" | "clap" | "drums" | "rack";
```

### TrackSummary

```ts
type TrackSummary = {
  id: TrackId;
  name: string;
  kind: TrackKind;
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
  solo: boolean;
  armed: boolean;
  /** The track's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the track has its kind's colour. */
  colour?: number;
};
```

### Track

```ts
type Track = {
  id: TrackId;
  name: string;
  kind: TrackKind;
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
  solo: boolean;
  armed: boolean;
  /** The track's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the track has its kind's colour. */
  colour?: number;
  monitor: MonitorMode;
  player?: ClipPlayer;
  input: {
    /** Audio input channel from 0, -1 for none. */
    left: number;
    /** Second channel, -1 for mono. */
    right: number;
    /** Takes notes from the MIDI inputs. */
    midi: boolean;
  };
  clips: Clip[];
  /** The instrument slot, then the inserts. 5 slots unless the chain was grown or shrunk; there can be up to 128. */
  slots: SlotState[];
  signal?: SignalTrack;
  /** How front ends show it, from its kind (or worked out from what it holds when the kind is not installed). */
  look?: {
    kindName: string;
    holds: string[];
    editor: string;
    lane: string;
    colour: string;
  };
  freeze?: TrackFreeze;
  /** Swing on the track's MIDI (see tracks.update). Present only when the track swings. */
  swing?: number;
  /** The step swing works on, in quarters (0.5 or 0.25). Present only when the track swings. */
  swingGrid?: number;
  midiOutput?: MidiOutput;
  /** The MIDI-effect chain in front of the instrument. Present when the track's kind offers one (kinds that hold MIDI do, unless they say "midiEffects": false). */
  midiEffects?: MidiEffect[];
  /** MPE bend range in semitones (see tracks.update). Present only when it is not 48. */
  mpeBendRange?: number;
};
```

### SlotState

```ts
type SlotState = {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of the processor now running, empty while loading or empty. */
  loaded: string;
  loading: boolean;
  /** Why the last load failed, or empty. */
  error: string;
  /** True when the processor ran too slowly and is bypassed until it is replaced. */
  bypassedForCpu: boolean;
  /** The track, in slot.changed events. */
  track?: TrackId;
  /** A plugin running in its own process (see slots.set). */
  sandbox?: boolean;
};
```

### Note

```ts
type Note = {
  /** Quarters from the clip start. */
  start: number;
  /** Quarters. */
  length: number;
  /** MIDI note number; 60 is middle C. */
  pitch: number;
  /** 0 to 1. Default 0.8. */
  velocity?: number;
  /** How likely the note is to play each time it comes round (drum machine probability). Default 1, always. */
  chance?: number;
  /** The note's own expression (MPE): values move in a straight line between points of the same type and hold after the last. A clip with any plays every note on a MIDI channel of its own (2 to 16), so each bends by itself. Left out for a plain note. */
  expression?: NoteExpressionPoint[];
};
```

### Clip

```ts
type Clip = {
  id: ClipId;
  type: "midi" | "audio";
  name: string;
  /** A muted clip stays on the track but isn't heard: an unused take. */
  muted?: boolean;
  /** The row front ends draw it in, 0 the first. Clips on different lanes may overlap; recording over a clip puts the new take on a lane of its own. */
  lane?: number;
  /** The clip's own colour, one of the theme's six (the ones clocks, groups and markers use). Left out when the clip is drawn in its track's colour. */
  colour?: number;
  /** Quarters on the track's clock. */
  start: number;
  /** Quarters. For audio clips, the length at the clock's current tempo. */
  length: number;
  /** Empty for audio clips. */
  notes: Note[];
  /** Audio clips: the source file. */
  file?: string;
  /** MIDI clips: controller points (CC, pitch bend, pressure), by time. Left out when there are none. */
  controls?: ControllerPoint[];
  /** MIDI clips and audio clips that follow the tempo: the content quarter heard at the clip start. Left out when 0. */
  offset?: number;
  /** MIDI clips and audio clips that follow the tempo: content [0, loop) repeats for the clip's length. Left out when off. */
  loop?: number;
  /** Audio clips: linear gain. */
  gain?: number;
  /** Audio clips: fade-in in seconds. Left out when 0. */
  fadeIn?: number;
  /** Audio clips: fade-out in seconds. Left out when 0. */
  fadeOut?: number;
  /** Audio clips that follow the track's tempo (time-stretched). Left out when the clip plays at the source's own speed. */
  followTempo?: {
    /** The tempo the source was played at. */
    bpm: number;
  };
  /** Audio clips: the gain envelope, by source time. Left out when flat. */
  envelope?: GainPoint[];
  source?: ClipSource;
  /** Audio clips: seconds of crossfade into the clip that follows on the lane (clips.crossfade). Left out when 0. */
  crossfade?: number;
  /** Tempo-following audio clips: warp markers (clips.setWarp), in order. Left out when there are none. */
  warp?: WarpMarker[];
  /** Clips with the same link share their content (see clips.link): notes, controller points and loop length for MIDI clips, gain and gain envelope for audio clips. Left out for a clip on its own. */
  link?: string;
  /** Set on a MIDI clip written as a text pattern (see clips.setPattern): its notes come from the text. Left out for a clip whose notes were drawn, recorded or edited by hand. */
  pattern?: ClipPattern;
};
```

### ProjectState

```ts
type ProjectState = {
  /** The project folder, empty if never saved. */
  path: string;
  /** True when there are unsaved changes. */
  dirty: boolean;
  sampleRate: number;
  /** The project document, when asked for. */
  document?: Record<string, unknown>;
};
```

### TrackList

```ts
type TrackList = {
  tracks: TrackSummary[];
};
```

### ExtensionId

Reverse-domain id such as org.example.my-extension: lowercase letters, digits, dots and hyphens.

```ts
type ExtensionId = string;
```

### Permission

A namespace of methods an extension may call. session.* and events.* are always allowed; project includes file access only for extensions, which run on this computer.

```ts
type Permission = "transport" | "clocks" | "tracks" | "clips" | "slots" | "mixer" | "export" | "project" | "extensions" | "signals" | "show" | "theme" | "layout" | "samples";
```

### Extension

```ts
type Extension = {
  id: ExtensionId;
  name: string;
  version: string;
  description: string;
  /** The folder it was installed from. */
  path: string;
  enabled: boolean;
  /** waiting: it crashed and will be restarted after a delay. */
  state: "starting" | "running" | "stopped" | "crashed" | "waiting";
  /** Restarts since it was installed or enabled. */
  restarts: number;
  /** What its manifest asks for. */
  permissions: Permission[];
  /** Asked for by the manifest since the install and not allowed yet (see extensions.grant). The extension runs without them. */
  pendingPermissions?: Permission[];
  /** What it has done with its permissions: the permissions it has called on at least once since it was installed. One that never shows up here is one it asks for and has not needed so far. Kept across restarts; a permission the manifest stops asking for is dropped. */
  usedPermissions?: Permission[];
  /** What it has done with its permissions: calls refused with 1009 because the permission was not allowed, counted by permission and method since the extension was last allowed something or the app started. At most 24 different ones are kept. */
  refusedCalls?: RefusedCall[];
  /** URL path of its panel page, or empty if it has none. */
  panel: string;
  /** Pages of its panel that the app shows as views in its side rails, bottom dock or a floating panel (manifest "views"). */
  views: ExtensionView[];
  /** Why it last failed, or empty. */
  error: string;
  /** Devices it works with, from its manifest ("ENTTEC DMX USB Pro"). */
  hardware?: string[];
  /** How to use it, in a few plain sentences (manifest "usage"), or empty. */
  usage?: string;
  /** The last thing it printed since it last started, else the host's latest line about it, else null. */
  lastLine?: ExtensionLogLine | null;
};
```

### ExtensionView

```ts
type ExtensionView = {
  /** The view's id in the app: <extension id>/<view id>. Layouts place it by this id. */
  id: string;
  title: string;
  /** Where it opens until a layout or the user moves it. */
  region: "left" | "right" | "bottom" | "floating";
  /** URL path of the page, under the extension's panel. */
  url: string;
  /** Its icon on the rails' icon strips: a built-in icon name (mixer, devices, editor, library, log, settings, phone, show, ...). Empty draws the first letter of the title. */
  icon?: string;
};
```

### BusId

A group with its own audio (a sum group): "main" in new projects, b1.. in old ones, g1.. for groups added since. "master" still names the main group (the first one going straight to the mix outputs).

```ts
type BusId = string;
```

### StripId

A track id or a group id. "master" names the main group.

```ts
type StripId = string;
```

### BusSlot

```ts
type BusSlot = {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of what is running in the slot, or empty. */
  loaded: string;
  error: string;
};
```

### Bus

The audio side of a sum group.

```ts
type Bus = {
  id: BusId;
  name: string;
  /** Linear gain, 1 for unity. */
  gain: number;
  pan: number;
  muted: boolean;
  /** The clock its automation and tempo-synced effects follow. */
  clock: string;
  /** Recent peak level of its output, linear. */
  peak?: number;
  /** Four insert effects, in order. */
  slots: BusSlot[];
  output: Output;
};
```

### MixerState

```ts
type MixerState = {
  /** Samples between the timeline and the outputs, added by delay compensation. Every output pair is lined up with the others. */
  latency: number;
  /** The groups that sum audio (mode sum), in order. */
  buses: Bus[];
  /** The output pair that is "the mix": the loudness meter measures it and export renders it as the mix. Default out:1-2. */
  mixTarget: string;
  /** Every group, parents before their children. */
  groups: Group[];
  /** Whether moving or duplicating a clip takes the automation under it along. Default true. */
  automationFollowsClips?: boolean;
  /** Whether any strip has a lane overridden by hand (see mixer.reenableAutomation). */
  automationOverridden?: boolean;
};
```

### Send

```ts
type Send = {
  index: number;
  /** The bus it feeds, or empty when the send is off. */
  bus: string;
  level: number;
  /** True to send before the track's gain, pan and mute. */
  preFader: boolean;
};
```

### AutomationPoint

```ts
type AutomationPoint = {
  /** Where, in quarter notes on the strip's clock. */
  quarter: number;
  /** Gain is linear (0 to 4), pan -1 to 1, mute 0 or 1, send level 0 to 4, parameters in their own range; intensity, mix and bypass 0 to 1; values and ports in their control's range. */
  value: number;
  /** True to hold this value until the next point instead of ramping to it. Default false. */
  step?: boolean;
  /** Bend of the ramp to the next point: 0 (the default) is a straight line, above 0 starts slowly and speeds up, below 0 starts fast and eases in. */
  curve?: number;
};
```

### AutomationTarget

What a lane moves: gain, pan, mute, send:N (a send's level), param:SLOT:ID (a parameter of the processor in a slot, by its id; see mixer.parameters), played with the audio; or intensity (groups), mix:SLOT, bypass:SLOT, midifx:INDEX:ID (a parameter of a MIDI effect in a track's chain, by its place and the parameter's id; see midifx.list), mod:ID:SETTING (a setting of one of the strip's own modulators, such as mod:m1:rate; see mixer.modulators), port:PORT:NAME or value:NAME (any control a strip shows, see mixer.controls), set as the playhead moves (about 50 times a second).

```ts
type AutomationTarget = string;
```

### AutomationLane

```ts
type AutomationLane = {
  target: AutomationTarget;
  points: AutomationPoint[];
};
```

### Strip

```ts
type Strip = {
  strip: StripId;
  output: Output;
  /** Four sends on tracks; none on groups. */
  sends: Send[];
  /** False when the mode is off (its automation is ignored). */
  automationEnabled: boolean;
  automation: AutomationLane[];
  /** Samples of delay its own effects add. */
  latency: number;
  /** Per slot (a track's slot 0 is its instrument): bypassed. A bypassed effect passes audio through; a bypassed instrument is silent. */
  slotBypass?: boolean[];
  /** Per slot: wet/dry mix, 0 dry to 1 wet (the default). */
  slotMix?: number[];
  /** Per slot: the id of the track whose signal the device listens to (its sidechain key), "" for none. See mixer.setSlotSidechain. */
  slotSidechain?: string[];
  /** Per slot: true when the device loaded there listens to a sidechain key (a Faust effect with more than two inputs, a plugin with a sidechain bus, a rack holding one). */
  slotTakesSidechain?: boolean[];
  automationMode?: AutomationMode;
  /** Targets whose lane was overridden by moving the control by hand; they hold the hand-set value until mixer.reenableAutomation. */
  overridden?: string[];
  /** Targets recording now (touch, latch or write while playing). */
  recording?: string[];
};
```

### Parameter

```ts
type Parameter = {
  slot: number;
  /** Stable between loads of the same instrument or effect. */
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  /** For a parameter that picks one of a few things: the names of values 0, 1, 2 ... Show it as a list, not a knob. */
  choices?: string[];
  /** What the number is in (Hz, dB, ms ...), when the module says. The value is already in this unit: -18 with unit dB is -18 dB. */
  unit?: string;
  /** The value to put at the middle of a knob, for a range heard as ratios (a frequency from 20 to 20000 Hz has 632 here). Left out when steps are even. */
  mid?: number;
  /** The value in the device's own words, when it has them: a hosted plugin's own text for the value ("-6.0 dB", "1/8 dotted"). Only from mixer.parameters. */
  text?: string;
};
```

### ExportFormat

WAV at 16 or 24 bit or 32-bit float, or FLAC at 16 or 24 bit. 16-bit output is dithered.

```ts
type ExportFormat = "wav16" | "wav24" | "wav32f" | "flac16" | "flac24";
```

### ExportStatus

```ts
type ExportStatus = {
  running: boolean;
  /** The last export ended, successfully or not. */
  finished: boolean;
  progress: number;
  /** Why the last export failed, or empty. */
  error: string;
  /** The files written, the mix first. */
  files: string[];
  /** Length of the audio being written. */
  seconds: number;
  /** What normalize or loudness turned every file up (or down) by, in dB, once the export has finished. 0 without them. */
  gainDb: number;
  /** The mix's integrated loudness in LUFS (ITU-R BS.1770) as written, after any normalize or loudness gain, once the export or the measurement has finished; null before that and for a silent mix. */
  lufs: number | null;
  /** The mix's highest sample in dBFS as written, once the export or the measurement has finished; null before that and for a silent mix. */
  peakDb: number | null;
};
```

### SyncState

Which clocks send and follow outside clocks, and the timecode sent for the timeline. These are studio settings: they stay when another project opens and are not saved in projects.

```ts
type SyncState = {
  /** Clock whose MIDI clock (24 ticks per quarter, Start, Stop, Song Position) goes to the MIDI clock output device chosen in the app; "" for none. */
  midiClockOut: string;
  /** Clock that follows MIDI clock arriving on any enabled MIDI input (tempo, phase and transport); "" for none. */
  midiClockIn: string;
  /** Clock that follows the Ableton Link session (tempo, phase within its bar, start and stop); "" when not on Link. */
  link: string;
  /** Whether this host has Ableton Link (the desktop app does; the headless signalboxd does not). */
  linkAvailable: boolean;
  /** Other apps in the Link session. */
  linkPeers: number;
  /** Tempo of the MIDI clock arriving now; 0 when none arrives. */
  midiClockInBpm: number;
  /** MIDI timecode (MTC) sent for the timeline to the same output device as MIDI clock: frames a second, or 0 when off. No drop frame. */
  timecodeFps: 0 | 24 | 25 | 30;
  /** The time of day at the start of the timeline, in seconds: 3600 makes the timeline start at 01:00:00:00. */
  timecodeOffsetSeconds: number;
  /** The transport follows MIDI timecode arriving on any MIDI input: it plays from where the sender is, jumps when it is more than two frames away, pauses when the timecode stops and goes where a full-frame message says. timecodeOffsetSeconds is the time of day at the start of the timeline for both directions. */
  timecodeIn: boolean;
  /** The hardware audio input on which timecode as audio (LTC) is followed, 1 for the first; 0 when off. The transport follows it the way it follows MIDI timecode: it plays once two frames in a row agree, jumps when more than two frames away and pauses when the timecode stops. Any rate (24, 25, 29.97 drop, 30) is read from the signal. See docs/SYNC.md. */
  ltcInput: number;
  /** The timecode last heard while following (MIDI timecode or LTC), as hh:mm:ss:ff (hh:mm:ss;ff for drop frame). Null when none has arrived or following is off. */
  timecodeInHeard: string | null;
  /** The rate of the timecode heard: 24, 25, 29.97 (drop frame) or 30. 0 when none. */
  timecodeInFps: number;
};
```

### SignalPoint

```ts
type SignalPoint = {
  /** Position in quarter notes on the track's clock (within the loop, if the track loops). */
  quarter: number;
  value: number;
  /** Hold this value until the next point instead of ramping to it. */
  step?: boolean;
};
```

### SignalCue

```ts
type SignalCue = {
  quarter: number;
  name: string;
  /** Anything; passed to the port with the cue. */
  data?: unknown;
};
```

### SignalLane

One lane of a signal track: a curve (a value over time) or cues (moments). The core does not interpret address; the port does.

```ts
type SignalLane = {
  id: string;
  name?: string;
  kind?: "curve" | "cues";
  min?: number;
  max?: number;
  default?: number;
  /** Where the port sends this lane, e.g. "1/12" for DMX universe 1, channel 12. */
  address?: string;
  points?: SignalPoint[];
  cues?: SignalCue[];
  /** A level, such as a dimmer: the intensity of the groups the track sits in scales it toward min. Default false. */
  level?: boolean;
};
```

### SignalTrack

```ts
type SignalTrack = {
  /** The track type it was made from; "" for a plain signal track. */
  type: string;
  /** Output port id; "" for none. */
  port: string;
  /** Lanes repeat every this many quarters; 0 plays once. */
  loop: number;
  lanes: SignalLane[];
  /** The track type's mixer controls, kept as declared. */
  controls?: unknown[];
};
```

### Port

```ts
type Port = {
  id: string;
  name: string;
  /** Frames per second. */
  rateHz: number;
  /** How long the device takes to show a frame; frames say to send this much earlier. */
  latencyMs: number;
  /** How far ahead frames are computed and delivered. */
  leadMs: number;
  /** Another port whose tracks this one also receives (a preview or a logger); "" for none. */
  mirror: string;
};
```

### TrackType

```ts
type TrackType = {
  id: string;
  name: string;
  port: string;
  loop: number;
  lanes: SignalLane[];
  /** Mixer controls for tracks of this type (see the mixer docs). */
  controls?: unknown[];
};
```

### PortFrame

```ts
type PortFrame = {
  port: string;
  /** Unix time in ms when the frame should be seen or heard (Date.now() clock). */
  atMs: number;
  /** atMs minus the port's latency: when to send it to the device. */
  sendAtMs: number;
  playing: boolean;
  values: {
    track: string;
    lane: string;
    address: string;
    value: number;
  }[];
  cues: {
    track: string;
    lane: string;
    address: string;
    name: string;
    quarter: number;
    data?: unknown;
  }[];
};
```

### PreloadState

The next project, read ahead of time by project.preload.

```ts
type PreloadState = {
  /** The project folder (or file). */
  path: string;
  /** Every Faust module and plugin has loaded (or failed). */
  ready: boolean;
  /** Modules and plugins that load in the background. */
  slots: number;
  slotsReady: number;
  /** Audio clips read into memory. */
  audioFiles: number;
  /** Slots that could not load; they will be tried again when the project opens. */
  errors: string[];
};
```

### ShowState

Performance mode: show-safe and the preloaded next project.

```ts
type ShowState = {
  /** Structural edits are refused (error 1010) so nothing can be changed by accident during a show. Transport, tempo, mixing and opening projects still work. */
  safe: boolean;
  /** The preloaded next project, or null. */
  preload: PreloadState | null;
};
```

### BusMessage

A message on the message bus.

```ts
type BusMessage = {
  /** Usually an extension id, so a panel and its process can talk. */
  topic: string;
  /** Anything JSON. */
  data: unknown;
};
```

### ThemeId

A theme id: dark, light, flare, a user theme's id, or <extension id>/<theme id>.

```ts
type ThemeId = string;
```

### Theme

A theme with every token filled in. Colours are #RRGGBBAA.

```ts
type Theme = {
  id: ThemeId;
  name: string;
  /** built-in, user, or extension:<id>. */
  source: string;
  /** True for dark themes (light text on dark panels). */
  dark: boolean;
  author?: string;
  description?: string;
  colors: Record<string, unknown>;
  fonts: Record<string, unknown>;
  metrics: Record<string, unknown>;
};
```

### ThemeFile

A theme as written in a file: only the tokens it changes. See theme.tokens for every token, and docs/THEMES.md.

```ts
type ThemeFile = {
  /** Lower-case letters, digits and dashes. */
  id: string;
  name?: string;
  /** The theme it starts from (default dark). */
  base?: string;
  dark?: boolean;
  author?: string;
  description?: string;
  colors?: Record<string, unknown>;
  fonts?: Record<string, unknown>;
  metrics?: Record<string, unknown>;
};
```

### ThemeSummary

```ts
type ThemeSummary = {
  id: ThemeId;
  name: string;
  source: string;
  active: boolean;
  dark: boolean;
  /** Why the theme can't be used (a broken file). */
  error?: string;
};
```

### ControlSpec

A control to add to a strip. Only target is needed for a parameter or a readout: range and label come from it.

```ts
type ControlSpec = {
  /** Unique on the strip; default the target. */
  id?: string;
  label?: string;
  /** meter is for a readout:SLOT:ID target and is set for you: it shows a value and cannot be moved. A meter's value is in the readout's own unit (its dB is already dB, not a gain). */
  kind?: "fader" | "knob" | "toggle" | "meter";
  /** dB (the value is a linear gain, shown in dB, unless plain is true), %, Hz, rpm, ... or empty. */
  unit?: string;
  /** With unit dB: the value already is the number of dB (a compressor's threshold), not a linear gain. Set for you when a pinned parameter is in dB. */
  plain?: boolean;
  min?: number;
  max?: number;
  default?: number;
  /** The value at the middle of the travel, for skewed ranges. */
  mid?: number;
  /** What it moves: gain, pan, mute, solo, send:N, param:SLOT:ID, midifx:INDEX:ID (a parameter of the MIDI effect at that place in the track's chain; it follows the effect when the chain changes), mod:ID:SETTING (a setting of one of the strip's own modulators, such as an LFO's rate: mod:m1:rate; it goes when the modulator is removed), bypass:SLOT, mix:SLOT, port:PORT:NAME (an extension's output port) or value:NAME (a value kept for the strip). readout:SLOT:ID shows one of the readouts of the device in that slot (see mixer.readouts) as a meter on the strip, for example a compressor's gain reduction; label, unit and range come from the readout. */
  target: string;
  /** The strip's main fader. */
  main?: boolean;
};
```

### Control

A fader, knob, toggle or meter on a mixer strip. A meter shows what a device reads; mixer.setControl refuses it.

```ts
type Control = {
  id: string;
  label: string;
  kind: "fader" | "knob" | "toggle" | "meter";
  unit: string;
  min: number;
  max: number;
  default: number;
  mid?: number;
  target: string;
  main: boolean;
  /** Now, after automation. */
  value: number;
  /** Automation is moving it. */
  automated: boolean;
  source: "built-in" | "pinned" | "declared" | "kind";
  /** The MIDI control that moves it (ch1 cc7), or empty. */
  learned: string;
};
```

### StripControls

```ts
type StripControls = {
  strip: StripId;
  controls: Control[];
};
```

### GroupId

A group id: "main", g1, g2, ... (b1.. for buses of old projects). "master" names the main group.

```ts
type GroupId = string;
```

### Group

A group holds tracks and other groups; groups nest and the tree is the routing: a track or group sits in the group its output goes to. There is no required master: new projects start with one group, Main, going to out:1-2, and any group or track can go to its own outputs. kind sum runs the children's audio through the group's effects and fader; kind vca has no audio of its own, its fader scales the children and their audio goes on to where the group goes. link moves the children's faders (by the same dB), mutes and solos together. Groups holding signal tracks (lights) have an intensity that scales their level lanes; mute sends their defaults.

```ts
type Group = {
  id: GroupId;
  name: string;
  kind: "sum" | "vca";
  /** Its children, tracks then groups. */
  members: StripId[];
  /** Linear, 1 for unity. A sum group's fader, or a vca group's scale on its children. */
  gain: number;
  muted: boolean;
  /** Which of the theme's six clock colours marks it. */
  colour: number;
  link: boolean;
  output: Output;
  /** Signal port used by signal tracks inside that have none of their own. Empty for none. */
  port: string;
  pan: number;
  /** Scales the level lanes (dimmers) of signal tracks inside. */
  intensity: number;
  /** Something inside makes sound. */
  holdsAudio: boolean;
  /** Something inside is a signal track. */
  holdsSignal: boolean;
  /** The clock its automation and tempo-synced effects follow. */
  clock: string;
};
```

### Meters

```ts
type Meters = {
  strips: {
    strip: StripId;
    /** Left and right peak in dBFS, held and falling (-144: silence). */
    peak: number[];
    /** Left and right RMS over about 300 ms, dBFS. */
    rms: number[];
    /** Went over 0 dBFS since mixer.resetMeters. */
    clipped: boolean;
    loudness?: LoudnessMeter;
  }[];
  loudness: LoudnessMeter;
};
```

### ControllerPoint

One controller message in a MIDI clip. The value holds until the next point for the same controller.

```ts
type ControllerPoint = {
  /** Quarters from the clip start. */
  start: number;
  /** 0 to 127: a MIDI control change (1 is the mod wheel, 64 sustain, 74 brightness). 128: pitch bend. 129: channel pressure. */
  cc: number;
  /** 0 to 1. For pitch bend 0.5 is the middle (no bend). */
  value: number;
};
```

### GainPoint

A point of an audio clip's gain envelope. The gain moves in a straight line between points; before the first and after the last point the nearest one holds.

```ts
type GainPoint = {
  /** Seconds into the source audio (not the clip), so the envelope stays with the sound when the clip is trimmed, split or stretched. */
  at: number;
  /** Linear gain: 1 leaves the sound as it is, 0.5 is about -6 dB, 0 is silent. */
  gain: number;
};
```

### ClipSource

Where an audio clip's sound comes from in its file.

```ts
type ClipSource = {
  /** The first source frame the clip plays. */
  offset: number;
  /** Frames played, for clips at the source's own speed. */
  frames: number;
  /** Frames in the whole source. */
  length: number;
  sampleRate: number;
  channels: number;
};
```

### TrackKindSlot

```ts
type TrackKindSlot = {
  /** 0 the instrument slot, 1 and up the inserts. */
  slot: number;
  /** builtin, faust, wasm or plugin, as slots.set. */
  kind: string;
  name?: string;
  /** A file; relative paths are inside the kind's folder. */
  path?: string;
  code?: string;
  pluginId?: string;
};
```

### TrackKindPackage

A track kind as written in a package's signalbox-kind.json. Unknown keys are ignored. A kind is for a new sort of content or a new editor; an instrument, an effect or a MIDI effect is a module that loads on any track, and a kind that only adds one to a bundled kind is refused (docs/EXTENDING.md).

```ts
type TrackKindPackage = {
  id: TrackKind;
  /** Display name, also the base of new tracks' names ("Motor axis 1"). */
  name?: string;
  /** One sentence for menus. */
  description?: string;
  /** What its tracks hold: audio and midi clips, or signal lanes (not both). */
  holds?: Array<"audio" | "midi" | "signal">;
  inputs?: {
    /** New tracks listen to the first audio input. */
    audio?: boolean;
    /** New tracks take notes from every MIDI input. */
    midi?: boolean;
  };
  monitor?: MonitorMode;
  /** Starting fader, linear (default 0.8). */
  gain?: number;
  player?: ClipPlayer;
  /** What new tracks start with in their slots. Starting slots alone do not make a kind: the instrument or effect itself is a module. */
  slots?: TrackKindSlot[];
  /** For kinds that hold signal: the lanes, port and loop new tracks start with. */
  signal?: SignalTrack | null;
  /** What opens on a clip or lane: piano-roll, audio, signal-lanes, none, or panel:<extension id>. */
  editor?: string;
  /** How the arrange lane is drawn: notes, waveform, signal or blocks. */
  lane?: string;
  /** #rrggbb, or empty for the theme's colour. */
  colour?: string;
  /** The mixer strip's controls, as mixer.declareControls takes them; empty for the standard set. */
  controls?: unknown[];
  /** Whether its tracks have a MIDI-effect chain (true or false), or the MIDI effects new tracks start with, in order (which also turns the chain on). Defaults to on for kinds that hold MIDI. */
  midiEffects?: boolean | TrackKindSlotFx[];
};
```

### TrackKindInfo

```ts
type TrackKindInfo = {
  id: TrackKind;
  /** Display name, also the base of new tracks' names ("Tape 1"). */
  name: string;
  /** One sentence for menus. */
  description: string;
  /** What its tracks hold: audio and midi clips, or signal lanes (not both). */
  holds: Array<"audio" | "midi" | "signal">;
  inputs: {
    /** New tracks listen to the first audio input. */
    audio?: boolean;
    /** New tracks take notes from every MIDI input. */
    midi?: boolean;
  };
  monitor: MonitorMode;
  /** Starting fader, linear (default 0.8). */
  gain: number;
  player: ClipPlayer;
  /** What new tracks start with in their slots. */
  slots: TrackKindSlot[];
  /** For kinds that hold signal: the lanes, port and loop new tracks start with. */
  signal: SignalTrack | null;
  /** What opens on a clip or lane: piano-roll, audio, signal-lanes, none, or panel:<extension id>. */
  editor: string;
  /** How the arrange lane is drawn: notes, waveform, signal or blocks. */
  lane: string;
  /** #rrggbb, or empty for the theme's colour. */
  colour: string;
  /** The mixer strip's controls, as mixer.declareControls takes them; empty for the standard set. */
  controls: unknown[];
  /** bundled, folder, client (registered over the API) or the extension's id. */
  owner: string;
  /** The package folder, or empty. */
  folder: string;
  /** Offered by Add track and tracks.add. Tracks of a kind that is off keep working. */
  enabled: boolean;
  /** It covers another kind with the same id (such as a bundled one), which comes back when it goes. */
  replaces: boolean;
  /** Whether its tracks have a MIDI-effect chain (true or false), or the MIDI effects new tracks start with, in order (which also turns the chain on). Defaults to on for kinds that hold MIDI. */
  midiEffects?: boolean | TrackKindSlotFx[];
};
```

### Output

Where a strip goes: a group id, a pair of outputs ("out:1-2", "out:3-4", ... up to out:31-32), or "none". "master" names the main group.

```ts
type Output = string;
```

### LayoutId

A layout id: default, mixing, studio, stage, compact, headers-right, tall, a user layout's id, or <extension id>/<layout id>.

```ts
type LayoutId = string;
```

### LayoutSummary

```ts
type LayoutSummary = {
  id: LayoutId;
  name: string;
  description: string;
  /** built-in, user or extension:<id>. */
  source: string;
  /** Why the layout can't be used (a broken file). */
  error?: string;
};
```

### Layout

Where the window's views go and how track headers look. See docs/LAYOUTS.md.

```ts
type Layout = {
  id: string;
  name?: string;
  description?: string;
  /** left, right and bottom: {open, size, views, active}. */
  regions: Record<string, unknown>;
  /** Floating views: {view, open, x, y, w, h}. */
  floating: Record<string, unknown>[];
  /** Track headers: {header, width, height, elements}. */
  tracks: Record<string, unknown>;
};
```

### LibraryItemId

<type>:<id>, as library.list gives it: extension:org.signalbox.dmx, kind:audio, signal-type:dmx-rgb, module:built-in/effects/reverb.dsp, theme:dark, layout:studio.

```ts
type LibraryItemId = string;
```

### LibraryAdd

One thing an item adds to Signalbox.

```ts
type LibraryAdd = {
  /** track kind, track type, instrument, effect, mixer controls, panel, view, output, hardware, theme or layout. */
  type: string;
  name: string;
  /** A few words more, or empty. */
  detail: string;
};
```

### LibraryItem

One thing installed on this computer, described for people who don't write code.

```ts
type LibraryItem = {
  id: LibraryItemId;
  /** extension: a program that adds features; kind: a kind of track; signal-type: a ready-made signal track (lights, motors) an extension offers; module: a Faust or WebAssembly instrument or effect; theme: colours and fonts; layout: an arrangement of the window. */
  type: "extension" | "kind" | "signal-type" | "module" | "theme" | "layout";
  name: string;
  /** One plain sentence on what it is. */
  description: string;
  /** For a sound module that names one (`declare category "Dynamics";` in a Faust file): the kind of effect or instrument it is. Menus and the Library group and find modules by it. */
  category?: string;
  /** Extensions only; empty otherwise. */
  version: string;
  /** Where it came from: it ships with Signalbox, it is in one of the user's folders (or an installed extension), an extension registered it, or another API client registered it. */
  source: "built-in" | "user" | "extension" | "client";
  /** The extension it came with, or empty. */
  from: string;
  /** That extension's name, or empty. */
  fromName: string;
  /** Its folder or file on this computer, or empty when it has none (built-ins, registered ones). */
  path: string;
  enabled: boolean;
  /** Themes and layouts: the one in use. */
  active: boolean;
  /** on, off, in use, error, or an extension's state (running, starting, waiting, crashed, stopped). */
  status: string;
  /** What is wrong, or empty. */
  problem: string;
  /** How many tracks (kinds) or slots (modules) of the open project use it. */
  inUse: number;
  /** What can be done with it: library.setEnabled, library.reload, show its folder, library.remove, and switch to it (theme.set / layout.set). */
  can: {
    toggle: boolean;
    reload: boolean;
    reveal: boolean;
    remove: boolean;
    use: boolean;
  };
  adds: LibraryAdd[];
  /** Extensions: what it may do. */
  permissions: Permission[];
  /** Extensions: permissions asked for since the install and not allowed yet (see extensions.grant). */
  pendingPermissions?: Permission[];
  /** Extensions: the permissions it has called on at least once since it was installed. One that never shows up here is one it asks for and has not needed so far. Kept across restarts; a permission the manifest stops asking for is dropped. */
  usedPermissions?: Permission[];
  /** Extensions: calls refused with 1009 because the permission was not allowed, counted by permission and method since the extension was last allowed something or the app started. At most 24 different ones are kept. */
  refusedCalls?: RefusedCall[];
  /** Devices it works with: an extension's, from its manifest, and the same list on the track types and kinds it registered. */
  hardware: string[];
  /** Extensions: how to use it, from its manifest. */
  usage?: string;
  /** Extensions: the last thing it printed since it last started, else the host's latest line about it. */
  lastLine?: ExtensionLogLine | null;
};
```

### MarkerId

A marker's id, such as m1.

```ts
type MarkerId = string;
```

### Marker

A named place on the timeline, in seconds from the start (the same on every clock). It can have an end marker that closes its section; without one, its section runs to the next marker.

```ts
type Marker = {
  id: MarkerId;
  name: string;
  seconds: number;
  /** Index into the theme's clock colours; null for the default. */
  colour: number | null;
  /** Its end marker, in seconds: its section and cue end here instead of at the next marker. Null for none (a classic marker that runs to the next one). */
  end: number | null;
};
```

### MarkerList

```ts
type MarkerList = {
  markers: Marker[];
};
```

### Performance

How hard the audio callback is working. Loads are fractions of the time one block of audio lasts: 0.25 means a quarter of it, and above 1 the audio can't keep up.

```ts
type Performance = {
  sampleRate: number;
  /** Frames in the last audio callback. */
  blockSize: number;
  /** Whole callback, smoothed over about a tenth of a second. */
  load: number;
  /** The worst single callback since the last reset. */
  peakLoad: number;
  /** Callbacks since the last reset. */
  blocks: number;
  /** Callbacks that took longer than the audio they made: each one can be heard as a click. */
  lateBlocks: number;
  /** Dropouts the audio device reported since the last reset, -1 when it doesn't report them (or no device is open). */
  dropouts: number;
  /** Each track's own work (clips, instrument and inserts), heaviest first. */
  tracks: {
    track: TrackId;
    /** Smoothed. */
    load: number;
    /** Worst block since the last reset. */
    peakLoad: number;
  }[];
};
```

### TrackFreeze

Present when the track is frozen or rendering. A frozen track plays a render of itself in place of its instrument and inserts, which stay loaded so unfreezing is instant.

```ts
type TrackFreeze = {
  /** The track plays its render. */
  frozen: boolean;
  /** Its clips or slots changed since it was frozen: freeze it again to hear them. */
  stale: boolean;
  /** Progress of a freeze or bounce being rendered, or null. */
  rendering: number | null;
};
```

### TempoChange

A tempo from a quarter on. With ramp, the tempo moves in a straight line (per quarter) to the next change's tempo.

```ts
type TempoChange = {
  /** Quarter on the clock where this tempo starts. */
  at: number;
  bpm: number;
  ramp?: boolean;
};
```

### MeterChange

A meter from the start of a bar on.

```ts
type MeterChange = {
  /** Bar where this meter starts, counted from 1. */
  bar: number;
  numerator: number;
  denominator: 1 | 2 | 4 | 8 | 16 | 32;
};
```

### SamplePath

A sample file's absolute path on the computer running Signalbox.

```ts
type SamplePath = string;
```

### SampleType

A loop repeats in time with a tempo; a one-shot is a single sound (a hit, a note, an effect).

```ts
type SampleType = "loop" | "one-shot";
```

### Sample

A sample in the library: what analysis found, with the user's corrections, tags and favorites applied.

```ts
type Sample = {
  path: SamplePath;
  /** File name without the extension. */
  name: string;
  /** wav, aiff, flac, ogg or mp3. */
  format: string;
  /** The library folder it was found under; empty for a file tagged from elsewhere. */
  root: string;
  /** Folders between the library folder and the file, separated by /. */
  folder: string;
  seconds: number;
  sampleRate: number;
  channels: number;
  /** Tempo, null when it has none (most one-shots). */
  bpm: number | null;
  /** Where the tempo came from: the file or folder name, listening to it, or the user. */
  bpmFrom: "name" | "audio" | "user" | "";
  /** Musical key such as C, F#m (sharps, m for minor); null when unknown. */
  key: string | null;
  keyFrom: "name" | "audio" | "user" | "";
  type: SampleType;
  /** kick, snare, clap, hihat, cymbal, tom, percussion, drums, bass, vocal, fx, pad, guitar, keys, strings, brass, synth, or empty. */
  category: string;
  /** Highest sample, 1 = full scale. */
  peak: number;
  /** RMS of the loudest 400 ms, 1 = full scale. */
  loudness: number;
  /** The waveform's outline: 96 peaks from start to end, 255 = full scale. */
  overview: number[];
  favorite: boolean;
  tags: string[];
  collections: string[];
  /** How often it was dragged into a project or loaded into a sampler. */
  uses: number;
  /** When it was last used, seconds since 1970; 0 = never. */
  lastUsed: number;
  /** Why it could not be read, or empty. */
  error: string;
  /** The sample pack it came in: the folder after one named packs, which is how Splice lays out its downloads. Empty when there is none. A pack is also listed in collections. */
  pack: string;
  /** True when the file is not on this computer yet: it is kept in a store an extension mirrors the library to. samples.fetch (or samples.preview) brings it down. */
  away: boolean;
  /** True between samples.fetch and the file's arrival. */
  fetching: boolean;
  /** For an away sample, who can fetch it: an extension's id. Empty otherwise. */
  provider: string;
  /** The file's size. */
  bytes: number;
};
```

### SampleScan

```ts
type SampleScan = {
  scanning: boolean;
  /** The library folder being scanned now. */
  folder: string;
  /** Files looked at in this scan. */
  seen: number;
  /** Of those, the new or changed ones that were analysed. */
  analysed: number;
  /** Samples in the library. */
  samples: number;
};
```

### SampleRoots

```ts
type SampleRoots = {
  roots: {
    path: string;
    name: string;
    samples: number;
    /** False when the folder is gone (an unplugged drive). */
    exists: boolean;
  }[];
  scan: SampleScan;
};
```

### SamplePreview

```ts
type SamplePreview = {
  playing: boolean;
  path: string;
  /** Where it is in the sample. */
  seconds: number;
  length: number;
  /** 1 = the sample's own tempo; tempo sync stretches it to the project's. */
  speed: number;
  loop: boolean;
  /** True when the sample asked for is away and is being fetched; it plays when it arrives. */
  fetching: boolean;
};
```

### MidiOutput

Where a track also sends its MIDI: its clip notes and controllers and the live input it monitors.

```ts
type MidiOutput = {
  /** The MIDI output's name, as the computer shows it (for example "IAC Driver Bus 1"). */
  device: string;
  /** 1-16 puts every message on that channel; 0 keeps each message's own. */
  channel: number;
};
```

### ExtensionLogLine

```ts
type ExtensionLogLine = {
  stream: "stdout" | "stderr" | "host";
  line: string;
  /** When the line arrived, in milliseconds since the Unix epoch. */
  atMs: number;
};
```

### Rack

A rack: chains of devices side by side in one slot (slot kind "rack", its spec in the slot's code). An audio rack gives every chain the slot's input and adds their outputs; an instrument rack sends each note to the chains whose key and velocity zones take it. Everything playable is a parameter of the slot: macro1..macroN (0..1), select (chain selector 0..127), <chain>.vol (0..2), <chain>.pan, <chain>.on, <device>.on, <device>.<param id> and <modulator>.<setting>, so mixer.setParameter, automation and MIDI learn work on them. Modulators (LFO, random, steps, envelope, follower, signal) move macros by themselves on top of where the knobs sit.

```ts
type Rack = {
  type: "audio" | "instrument";
  /** Next free number for new chain (c), device (d) and modulator (m) ids. */
  nextId?: number;
  chains: {
    /** Like c1. Stays the same for the chain's life. */
    id: string;
    name?: string;
    /** Lowest and highest note this chain plays (instrument racks). Default [0, 127]. */
    keys?: number[];
    /** Velocities this chain plays (instrument racks). Default [1, 127]. */
    velocities?: number[];
    /** Chain selector values that turn this chain on. Default [0, 127]. */
    select?: number[];
    devices?: {
      /** Like d2. Stays the same for the device's life; devices keep running while ids stay. */
      id: string;
      /** What to load, as for slots.set: kind (builtin, faust, wasm, plugin), name, code, path, pluginId, sandbox, state. */
      spec: {
        kind: string;
      };
    }[];
  }[];
  macros: {
    name?: string;
    maps?: {
      device: string;
      param: string;
      /** The parameter's value at macro 0. */
      min?: number;
      /** The parameter's value at macro 1. */
      max?: number;
    }[];
  }[];
  /** Modulators that move macros by themselves. Each adds its output times amount to the macros it targets. Their settings are parameters <id>.<setting> (all: on, depth; lfo: shape, sync, rate, division, phase; random: sync, rate, division, smooth; steps: division, glide, s1..sN; envelope: attack, decay, sustain, release in ms; follower: attack, release, gain; signal: value, smooth). A signal modulator's value is a plain 0..1 input, so automation, signal lanes, MIDI learn, OSC and extensions can all drive macros through it. */
  modulators?: Array<{
    /** Like m1. Stays the same for the modulator's life. */
    id: string;
    /** lfo: a wave, free in Hz or locked to the track's own clock. random: sample and hold, smoothable. steps: a step sequencer on the clock. envelope: opens on the notes the rack hears. follower: follows the audio level. signal: a 0..1 input anything can set. */
    type: "lfo" | "random" | "steps" | "envelope" | "follower" | "signal";
    name?: string;
    /** Steps: how many (default 8). */
    steps?: number;
    targets?: {
      /** Which macro, 1 for macro1. */
      macro: number;
      /** How far it moves the macro: output times amount (default 0.5). */
      amount?: number;
    }[];
  }>;
  /** Devices that failed to load, by id, with why. Read only. */
  errors?: Record<string, unknown>;
  /** Read only: where each macro is now with its modulation (0..1), and each modulator's output (lfo and random -1..1, the others 0..1). */
  now?: {
    macros?: number[];
    modulators?: number[];
  };
};
```

### MidiEffectParam

```ts
type MidiEffectParam = {
  /** Stable between loads of the same effect. */
  id: string;
  name: string;
  min: number;
  max: number;
  default: number;
  value: number;
  /** For list parameters (an arpeggiator's pattern): the names of values 0, 1, 2 ... */
  choices?: string[];
  /** What the number is in (ms, %, st ...), when the effect says. The value is already in this unit. */
  unit?: string;
  /** The value to put at the middle of a knob, when the effect asks for one. Left out when steps are even. */
  mid?: number;
};
```

### MidiEffect

One effect in a track's MIDI-effect chain, which changes notes on their way to the instrument (clips, live playing and the pattern alike). Index 0 is the first the notes meet.

```ts
type MidiEffect = {
  index: number;
  kind: SlotKind;
  name: string;
  /** The name of the effect now running, empty while loading. */
  loaded: string;
  loading: boolean;
  /** Why the last load failed (or why it is not a MIDI effect), or empty. The place stays and passes notes through. */
  error: string;
  /** Notes pass through untouched. */
  bypass: boolean;
  params: MidiEffectParam[];
  /** A plugin running in its own process. */
  sandbox?: boolean;
};
```

### MidiEffectList

```ts
type MidiEffectList = {
  effects: MidiEffect[];
};
```

### MidiEffectChoice

Something that can go in a MIDI-effect chain: pass kind, name and path to midifx.add.

```ts
type MidiEffectChoice = {
  kind: "builtin" | "wasm";
  /** For builtin, the name midifx.add takes; for wasm, the module's name. */
  name: string;
  title: string;
  description: string;
  source: "built-in" | "user" | "extension";
  /** The module file (wasm), else empty. */
  path: string;
  /** The extension it came with, or empty. */
  from: string;
};
```

### TrackKindSlotFx

```ts
type TrackKindSlotFx = {
  /** builtin, wasm or plugin, as midifx.add. */
  kind: string;
  name?: string;
  /** A file; relative paths are inside the kind's folder. */
  path?: string;
  code?: string;
  pluginId?: string;
};
```

### AutomationMode

How a strip uses its automation. off: lanes are kept but ignored. read: lanes play; moving an automated control by hand overrides its lane until mixer.reenableAutomation. touch: while playing, a control moved by hand records over its lane until let go (mixer.touchControl, or half a second without a change), then glides back. latch: like touch but keeps recording the last value until stop. write: records every automated control from play to stop, then switches to latch. Show-safe never records.

```ts
type AutomationMode = "off" | "read" | "touch" | "latch" | "write";
```

### CueId

A cue's id, such as "q1".

```ts
type CueId = string;
```

### CueFollow

What happens when a cue's end is reached: next plays the next cue in the list (straight on when it starts there, otherwise a jump on the exact sample); stop stops, ready at the next cue; wait stops, then plays the next cue after the cue's wait; loop plays the cue again until Go or a jump (a vamp), or with loopFrom and loopTo only those bars of it.

```ts
type CueFollow = "next" | "stop" | "wait" | "loop";
```

### Cue

A cue in the cue list: it plays from its marker to its end, then does its follow action. The list's order is the play order. Markers and cues are one thing: every marker has at least one cue (markers.add adds it, in time order), and more cues for one marker play its section again.

```ts
type Cue = {
  id: CueId;
  marker: MarkerId;
  /** The marker it ends at; null for the next marker in time. */
  end: string | null;
  /** Its own name; null to use the marker's. */
  name: string | null;
  /** What to show: its own name, or else its marker's. */
  title: string;
  follow: CueFollow;
  /** Seconds to wait before playing the next cue, for follow wait. */
  wait: number;
  /** Skipped: it stays in the list, but Go and follow actions pass over it. */
  skip: boolean;
  /** For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock; null loops the whole cue. */
  loopFrom: number | null;
  /** For follow loop: the last bar to vamp (included). The cue plays from its start to the end of this bar, then repeats loopFrom..loopTo until Go. */
  loopTo: number | null;
  /** Where it starts; null when its marker is gone. */
  startSeconds: number | null;
  /** Where it ends; null when nothing comes after it (it plays on). */
  endSeconds: number | null;
};
```

### CueState

Where the playhead is in the cue list.

```ts
type CueState = {
  /** The cue playing, or ready to play when stopped; null outside every cue. */
  current: string | null;
  /** A cue waiting to be jumped to. */
  queued: string | null;
  /** When the queued jump happens: at the next bar or at the end of the current cue. */
  queuedWhen: "bar" | "end" | null;
  /** Seconds until a wait plays the next cue; null when not waiting. */
  waitLeft: number | null;
  playing: boolean;
  positionSeconds: number;
  /** The current cue's start. */
  startSeconds: number | null;
  /** The current cue's end; null when it has none. */
  endSeconds: number | null;
};
```

### CueList

```ts
type CueList = {
  cues: Cue[];
  state: CueState;
};
```

### LaunchQuantize

Launch quantize: while playing, a locate (a click in the ruler), Stop and a cue jump "now" wait for the next line of this grid on the first clock (a quarter note, a half note, or 1, 2, 4 or 8 bars), or for the end of the cue or loop pass playing if that comes first. A locate's target is pulled back to the start of its grid step so playback stays in time. A second Stop while one waits stops at once; starting from stopped is never delayed.

```ts
type LaunchQuantize = "none" | "1/4" | "1/2" | "1bar" | "2bars" | "4bars" | "8bars";
```

### DrumPad

One pad of a drum rack. Pads are laid out 4 by 4 in banks of 16, like a hardware drum machine: pad 0 bottom-left, 3 bottom-right, 12 top-left. The sound values (tune ... start) are the slot's parameters p<N>.<name>, N = index + 1, so they automate and MIDI-learn like any parameter.

```ts
type DrumPad = {
  /** The pad's number from 0: 16 to a bank, bank A first. */
  index: number;
  /** Its bank, 0 for A. */
  bank: number;
  /** Its row in the 4 by 4 grid, 0 at the bottom (as on hardware pads). */
  row: number;
  /** Its column, 0 on the left. */
  column: number;
  /** What to show on it: its name, or the voice's or file's. */
  label: string;
  /** The colour to show: its colour, or one that suits the voice. */
  shade: string;
  /** The MIDI note that plays the pad. */
  note: number;
  /** Its name; empty shows the voice's or file's name. */
  name?: string;
  /** #rrggbb; empty picks the voice's colour. */
  colour?: string;
  /** What the pad plays. */
  source: "empty" | "synth" | "sample";
  /** Synth pads: the drum voice (see drums.catalog). */
  model?: string;
  /** Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box. */
  character?: "analog" | "punch" | "tight" | "digital" | "vintage";
  /** Sample pads: a WAV file on this computer. */
  path?: string;
  /** Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none. */
  choke?: number;
  /** oneshot rings out; gate stops at note off (samples). */
  mode?: "oneshot" | "gate";
  /** A muted pad does not play. */
  mute?: boolean;
  /** Semitones up or down. For noisy drums it moves the filters. */
  tune?: number;
  /** How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner. */
  decay?: number;
  /** Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above. */
  tone?: number;
  /** The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack. */
  snap?: number;
  /** Noise mixed into the sound (snares: more snares, less drum). */
  noise?: number;
  /** Saturation, from clean to crunchy. */
  drive?: number;
  /** -1 left, 0 centre, 1 right. */
  pan?: number;
  /** Level in dB. */
  level?: number;
  /** How much how hard a pad is hit counts: 0 always full, 1 fully by velocity. */
  velocity?: number;
  /** Samples: where playing starts, as a fraction of the file. */
  start?: number;
  /** Why its sample does not play, or which of its effects did not load and why; empty when fine. */
  error?: string;
  /** The pad's state for a light on a pad controller: empty (off), ready (dim in its colour), playing (bright), muted, error. */
  light: "empty" | "ready" | "playing" | "muted" | "error";
  /** Counts every hit since the rack loaded: a change means it was hit. */
  hits: number;
  /** Sounds of this pad ringing now. */
  playing: number;
  /** Effects only this pad's sound goes through, in order, before it joins the other pads. Left out when it has none. The parameters of effect K (from 1) on pad N (from 1) are the slot's parameters "pN.fxK.<id>": read them with mixer.parameters, set them with mixer.setParameter. */
  effects?: PadEffect[];
};
```

### DrumKit

A drum rack: the instrument of drum machine and drum rack tracks (slot kind drums). Its kit is saved with the project; files of it (format signalbox-drums) are presets.

```ts
type DrumKit = {
  track: TrackId;
  slot: number;
  name: string;
  /** Banks of 16 pads. */
  banks: number;
  /** The rack's volume in dB. */
  volume: number;
  pads: DrumPad[];
};
```

### DrumPadChange

Pad settings to change; leave out what stays.

```ts
type DrumPadChange = {
  /** The MIDI note that plays the pad. */
  note?: number;
  /** Its name; empty shows the voice's or file's name. */
  name?: string;
  /** #rrggbb; empty picks the voice's colour. */
  colour?: string;
  /** What the pad plays. */
  source?: "empty" | "synth" | "sample";
  /** Synth pads: the drum voice (see drums.catalog). */
  model?: string;
  /** Synth pads: the voice's flavour, modeled on classic machines. analog: deep, boomy early-80s analog; punch: harder, brighter late-80s analog; tight: a small snappy analog box; digital: early sampled drums with an 8-bit edge; vintage: a 1970s preset rhythm box. */
  character?: "analog" | "punch" | "tight" | "digital" | "vintage";
  /** Sample pads: a WAV file on this computer. */
  path?: string;
  /** Choke group: pads in the same group (1-16) cut each other off, like open and closed hats. 0 for none. */
  choke?: number;
  /** oneshot rings out; gate stops at note off (samples). */
  mode?: "oneshot" | "gate";
  /** A muted pad does not play. */
  mute?: boolean;
  /** Semitones up or down. For noisy drums it moves the filters. */
  tune?: number;
  /** How long it rings. Synth voices: 0.5 is the voice's own length, 0 very short, 1 about four times longer. Samples: 1 plays to the end, lower fades out sooner. */
  decay?: number;
  /** Dark (0) to bright (1). Samples: a low-pass below 0.5, a high-pass above. */
  tone?: number;
  /** The attack: a kick's click, a snare's crack. Samples: above 0.5 a louder transient, below a softer attack. */
  snap?: number;
  /** Noise mixed into the sound (snares: more snares, less drum). */
  noise?: number;
  /** Saturation, from clean to crunchy. */
  drive?: number;
  /** -1 left, 0 centre, 1 right. */
  pan?: number;
  /** Level in dB. */
  level?: number;
  /** How much how hard a pad is hit counts: 0 always full, 1 fully by velocity. */
  velocity?: number;
  /** Samples: where playing starts, as a fraction of the file. */
  start?: number;
  /** The pad's own effects, in order; this list replaces the one it has ([] takes them all away). An effect that stays in the list is kept loaded with its values. See docs/DRUMS.md. */
  effects?: PadEffect[];
};
```

### DrumPadLight

```ts
type DrumPadLight = {
  /** The pad's number from 0: 16 to a bank, bank A first. */
  index: number;
  /** The pad's state for a light on a pad controller: empty (off), ready (dim in its colour), playing (bright), muted, error. */
  light: "empty" | "ready" | "playing" | "muted" | "error";
  /** Counts every hit since the rack loaded: a change means it was hit. */
  hits: number;
  /** Sounds of this pad ringing now. */
  playing: number;
  /** The colour to show: its colour, or one that suits the voice. */
  shade: string;
};
```

### LoudnessMeter

EBU R128 loudness, true peak and stereo image of the mix outputs or of a sum group. LUFS and dB values are -144 until there is a measurement.

```ts
type LoudnessMeter = {
  /** Loudness over the last 400 ms, LUFS. */
  momentary: number;
  /** Loudness over the last 3 s, LUFS. */
  shortTerm: number;
  /** Gated loudness since the reset (BS.1770-4), LUFS. */
  integrated: number;
  /** Highest momentary loudness since the reset, LUFS. */
  maxMomentary: number;
  /** Highest short-term loudness since the reset, LUFS. */
  maxShortTerm: number;
  /** Loudness range (LRA, EBU Tech 3342) since the reset, LU. */
  range: number;
  /** Highest sample peak since the reset, dBFS. */
  maxPeak: number;
  /** True peak now, held and falling about 20 dB a second, dBTP. */
  truePeak: number;
  /** Highest true peak since the reset (4x oversampled below 96 kHz), dBTP. */
  maxTruePeak: number;
  /** Phase correlation over 400 ms: 1 the same on both sides, 0 unrelated, -1 opposite (0 when silent). */
  correlation: number;
  /** Share of the energy that is side rather than mid: 0 mono, 0.5 unrelated sides, 1 opposite phase. */
  width: number;
  /** Left level minus right level over 400 ms, dB. */
  balance: number;
};
```

### WarpMarker

A warp marker: pins a moment of an audio file to a content quarter of a tempo-following clip.

```ts
type WarpMarker = {
  /** Content quarter the moment plays at (quarter 0 of the content is the clip's start when its offset is 0). */
  quarter: number;
  /** The moment, in seconds into the audio file. */
  time: number;
};
```

### History

The undo history: the name of each step ("Move clip", "Quantize" ...). Up to 200 steps are kept.

```ts
type History = {
  /** The steps that can be undone, oldest first. The last one is what project.undo takes back. */
  undo: string[];
  /** What was undone, the next step to redo first. */
  redo: string[];
  /** After project.undo or project.redo: how many steps were done. */
  done?: number;
};
```

### Template

A project template: a project to start a new one from.

```ts
type Template = {
  /** What project.new takes. */
  id: string;
  name: string;
  /** One line on what it holds. Built-in templates have one. */
  description?: string;
  /** True for the ones that come with Signalbox; false for the person's own, which are project folders in the templates folder. */
  builtin: boolean;
};
```

### ModulatorRoute

```ts
type ModulatorRoute = {
  /** What it moves: "gain", "pan", "send:N" (N 0 to 3, tracks only), "param:SLOT:ID" (a parameter of the device in a slot, as in mixer.parameters) or "intensity:GROUP" (the intensity of a group of lights or other signal tracks, from a modulator on any track or sum group: sound-reactive lights). */
  target: string;
  /** How far, -1 to 1. Gain and sends are scaled by 1 + output x amount; pan is shifted by output x amount; a parameter is shifted by output x amount x its range. */
  amount: number;
};
```

### Modulator

A modulator on a track or group: a slow signal that moves controls by itself, on top of where each control sits or its automation.

```ts
type Modulator = {
  /** "m1", "m2", ...; never reused on the strip. Leave it out of mixer.setModulators for a new modulator. */
  id: string;
  /** lfo: a repeating shape. random: a new value every cycle. steps: a step sequencer on the strip's clock. envelope: attack, decay, sustain, release from the track's notes. follower: the level of a track or group. signal: a 0 to 1 input, set by hand or following a signal track's curve lane. */
  type: "lfo" | "random" | "steps" | "envelope" | "follower" | "signal";
  /** Shown in place of the type and number. */
  name?: string;
  /** steps: how many. */
  steps?: number;
  /** Settings that differ from their defaults, by id; mixer.modulatorTypes lists each type's settings with ranges and defaults. Every type has on (0 or 1) and depth (0 to 1). */
  settings: Record<string, unknown>;
  /** follower: the id of the track or group it listens to ("" or left out: its own strip). signal: "TRACK:LANE", a curve lane of a signal track to follow (left out: the value setting). */
  source?: string;
  /** What it moves. One route per target. */
  routes: ModulatorRoute[];
  /** Its output now: lfo and random -1 to 1, the others 0 to 1. */
  now?: number;
};
```

### Modulators

```ts
type Modulators = {
  strip: StripId;
  modulators: Modulator[];
  /** mixer.addModulator: the id of the new modulator. */
  id?: string;
};
```

### ModulatorType

```ts
type ModulatorType = {
  type: string;
  name: string;
  settings: {
    id: string;
    name: string;
    min: number;
    max: number;
    default: number;
    /** For a setting that picks one of a few things: their names, for values 0, 1, 2... */
    choices?: string[];
    /** What the number is in (Hz, ms), when it has a unit. */
    unit?: string;
    /** The value to put at the middle of a knob, for a setting heard as ratios (a rate, a time). Left out when steps are even. */
    mid?: number;
  }[];
};
```

### ScaleId

A scale Signalbox knows by name.

```ts
type ScaleId = "major" | "minor" | "dorian" | "phrygian" | "lydian" | "mixolydian" | "harmonicMinor" | "majorPentatonic" | "minorPentatonic" | "blues" | "wholeTone" | "chromatic" | "melodicMinor" | "locrian";
```

### ClockKey

```ts
type ClockKey = {
  /** The root note: 0 is C, 11 is B. */
  root: number;
  scale: ScaleId;
  /** The key as people say it, for example "D Minor". */
  name: string;
};
```

### ChordType

A chord by name. `none` is a stretch with no chord.

```ts
type ChordType = "maj" | "min" | "dim" | "aug" | "sus2" | "sus4" | "6" | "m6" | "7" | "maj7" | "m7" | "m7b5" | "dim7" | "9" | "maj9" | "m9" | "add9" | "7sus4" | "11" | "m11" | "13" | "69" | "7b9" | "7#9" | "7#11" | "7b13" | "7b5" | "7#5" | "none";
```

### ChordChange

```ts
type ChordChange = {
  /** Where the chord starts, in quarters from the clock's start. It lasts until the next one. */
  at: number;
  /** The root note: 0 is C, 11 is B. */
  root: number;
  type: ChordType;
  /** The chord as written on a chart, for example "F#m7" or "C/E". Given in results; ignored in requests. */
  name?: string;
  /** For a slash chord, the note under the chord when it is not the root: 0 is C, 11 is B ("C/E" has 4). It counts as a chord tone. Left out, or -1, for none. */
  bass?: number;
};
```

### NoteExpressionPoint

```ts
type NoteExpressionPoint = {
  /** Quarters from the note's start. */
  at: number;
  /** `bend` is the note's pitch bend, `pressure` how hard it is pressed, `timbre` its brightness (MIDI CC 74). */
  type: "bend" | "pressure" | "timbre";
  /** Bend: semitones, -48 to 48. Pressure: 0 to 1. Timbre: 0 to 1, 0.5 in the middle. */
  value: number;
};
```

### ClipPattern

```ts
type ClipPattern = {
  /** The pattern as written, in mini-notation (see docs/PATTERNS.md). */
  text: string;
  /** Quarters one cycle of the pattern lasts. */
  cycle: number;
};
```

### Readout

A value a device shows: a meter or a position.

```ts
type Readout = {
  slot: number;
  /** Stable between loads of the same device, for example "gain reduction". */
  id: string;
  name: string;
  min: number;
  max: number;
  /** What it reads now. */
  value: number;
  /** "dB", "s" and so on; left out when the value has no unit. */
  unit?: string;
  /** For a readout that says one of a list of things (the Tuner's note): the text for the value now, such as "A4", or "-" for none. Left out for plain numbers. */
  text?: string;
};
```

### RefusedCall

A method an extension called without the permission it needs.

```ts
type RefusedCall = {
  permission: Permission;
  /** The API method it called. */
  method: string;
  /** How many times. */
  calls: number;
};
```

### KeyChange

A change of key along a clock: from `at` on, this key holds until the next change.

```ts
type KeyChange = {
  /** Where it takes over, in quarters from the clock's start. */
  at: number;
  /** The root note: 0 is C up to 11 for B. Left out when there is no key from here. */
  root?: number;
  scale?: ScaleId;
  /** The key as people say it, such as "D Major". In results only. */
  name?: string;
};
```

### ClockTuning

The tuning notes on a clock play in.

```ts
type ClockTuning = {
  /** The preset's id, when the tuning is one of clocks.tunings. */
  id?: string;
  /** The preset's name, a Scala file's description, or the name given with the cents. */
  name: string;
  /** The key that keeps its usual pitch. */
  root: number;
  /** The steps of one period above the root; the last is the period. Empty when only concert pitch is changed. */
  cents: number[];
  /** Concert pitch: what the A above middle C sounds at, in Hz (440 unless changed). */
  a4: number;
  /** The keyboard map, when the tuning has one: the note of the scale each key of a round plays, from the root, with -1 for a silent key. */
  keys?: number[];
  /** How many notes of the scale higher each round of `keys` starts. Present with `keys`. */
  keysOctave?: number;
  /** The lowest key that plays. Present with `lastKey` when the tuning leaves keys at either end silent. */
  firstKey?: number;
  /** The highest key that plays. */
  lastKey?: number;
};
```

### PadEffect

An audio effect on one drum pad: what slots.set would load into an insert slot.

```ts
type PadEffect = {
  /** As for slots.set. Only audio effects go on a pad. */
  kind: "builtin" | "faust" | "plugin" | "wasm" | "clap" | "rack";
  /** Built-in name, or a display name for Faust code or a WebAssembly module. */
  name?: string;
  /** Faust source code, a WebAssembly module in base64, or a rack's JSON. */
  code?: string;
  /** A .dsp, .wasm or .clap file. Only from programs on this computer. */
  path?: string;
  /** The plugin's identifier, for kind plugin or clap. */
  pluginId?: string;
  /** For plugins: run it in its own process. */
  sandbox?: boolean;
};
```

### Preset

A named set of parameter values for a sound module.

```ts
type Preset = {
  /** The preset's name, as shown in menus. */
  name: string;
  /** "module": it came with the module (the NAME.presets.json file beside it). "user": someone saved it on this computer. */
  source: "module" | "user";
  /** Only from mixer.presets, and only when true: the slot's parameters are where this preset puts them, so this is the preset the sound is on. Turning any knob clears it. */
  current?: boolean;
};
```

### RemoteSample

A sample kept somewhere else, with what is known about it, so it can be listed and searched before its file is on this computer.

```ts
type RemoteSample = {
  path: SamplePath;
  bytes?: number;
  seconds?: number;
  sampleRate?: number;
  channels?: number;
  bpm?: number | null;
  key?: string | null;
  type?: SampleType;
  category?: string;
  peak?: number;
  loudness?: number;
  /** The waveform, as samples.get returns it. */
  overview?: number[];
};
```

### ListenStatus

Where a listen for levels stands (`tracks.levelByListening`).

```ts
type ListenStatus = {
  running: boolean;
  /** The last listen ended, with levels or an error. */
  finished: boolean;
  progress: number;
  /** Empty unless the listen ended without a balance. */
  error: string;
  /** Filled when finished: every track that was heard, in track order. */
  tracks: Array<{
    id: TrackId;
    role: "drums" | "bass" | "lead" | "support";
    /** How loud the track is before its fader while it plays, in dB (RMS). */
    loudness: number;
    /** Where its fader was put, after any `trim`. */
    gain: number;
    /** Whether that moved the fader. */
    changed: boolean;
  }>;
  /** How far every fader came down, in dB, so that the parts together stay under -1 dB at their loudest moment. 0 when there was room already. */
  trim?: number;
  /** The mix's loudest moment at the new faders, in dB, estimated from each track's peaks block by block (sounds that do not move together add by the root of the sum of their squares). -144 until a listen has measured something. */
  peak?: number;
};
```

## Error codes

| Code | Name | Meaning |
|---|---|---|
| 1001 | NotFound | Not found: Names the clock or track that does not exist. |
| 1002 | InvalidLink | Invalid link: The link would make a clock follow itself, directly or through other clocks. |
| 1003 | Unavailable | Capability unavailable: This server was built without the capability the call needs. |
| 1004 | InvalidValue | Invalid value: A value is allowed by its type but not by the current state, such as a loop that ends before it starts or a file that cannot be read. |
| 1005 | Limit | Limit reached: Too many clocks or tracks. |
| 1006 | Failed | Failed: A file operation failed; the message says why. |
| 1007 | LocalOnly | Only from this computer: File access is only allowed to programs on the same computer as Signalbox. |
| 1008 | InvalidExtension | Invalid extension: The folder has no valid signalbox-extension.json; the message says what is wrong. |
| 1009 | Forbidden | Not permitted: This extension's manifest does not ask for the permission the method needs. |
| 1010 | ShowLocked | Show-safe mode is on: Structural edits are refused while show-safe mode is on; turn it off with show.set. |
