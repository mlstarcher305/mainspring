<!-- Generated from api/mainspring.openrpc.json by tools/apigen (gen-docs.mjs). Do not edit: change the schema and run npm run generate. -->

# Mainspring API 0.1.0

Control Mainspring from outside the app. Every call is JSON-RPC 2.0 over a WebSocket at ws://<host>:7400/api, and most calls can also be sent as OSC messages over UDP to port 7401. This file is the single source of truth: the server validates every request against it, and the TypeScript SDK, the reference docs and the contract tests are generated from it.

Machine-readable schema: [`mainspring.openrpc.json`](mainspring.openrpc.json) (OpenRPC 1.3). A running Mainspring also serves it at `/api/schema`.

## Clocks

A clock maps the engine's sample timeline onto musical time. Every track follows exactly one clock, and any number of clocks run at once, each with its own tempo and meter. A clock is either free (it owns its tempo) or linked to another clock at a tempo ratio, in which case it follows that clock's tempo changes exactly. Positions are measured in quarter notes ('quarters') from the clock's start, so a bar of 7/8 is 3.5 quarters long. Bars and beats are counted from 1.

## Tracks

A track plays its content through an instrument slot and insert slots, and is told about time only by its own clock. Tracks are identified by a string id that is unique in the project.

## Connecting and pairing

The server listens on the computer itself only (127.0.0.1) unless 'Allow other devices' is switched on. Programs on the same computer connect without a token. Other devices, and web pages served from anywhere other than Mainspring itself, must pass the pairing token as a query parameter: ws://<host>:7400/api?token=<token>. The app shows the token and a ready-made link for your phone. Over OSC, send /mainspring/pair with the token once from each device; the server then accepts OSC from that address until it restarts.

## Events

Call events.subscribe with the names of the events you want. The server then sends JSON-RPC notifications (messages with a method and params but no id) whose method is the event name. clocks.tick arrives about 20 times a second while the transport plays, and once when it stops.

## OSC

A method's OSC address is /mainspring/ followed by its name with dots turned into slashes, for example /mainspring/clocks/setTempo. Arguments are the method's parameters in the order its 'OSC arguments' line lists them; ints and floats are interchangeable, and an OSC nil skips an optional parameter (so /mainspring/tracks/update "bells" nil nil 1 mutes a track without touching its gain or pan). Methods without parameters ignore a single argument of 0, so a button in a phone OSC app that sends 1 on press and 0 on release triggers once. OSC calls get no reply; use the WebSocket for results.

## Errors

Errors use JSON-RPC error objects. -32700 means the message was not JSON, -32600 that it was not a JSON-RPC request, -32601 an unknown method, -32602 parameters that do not match this schema (error.data.path names the offending parameter), and -32603 an internal error. Mainspring's own errors start at 1000 and are listed under each method.

## Methods

### session.hello

Identify the server and list what it can do. Call this first. It reports the app and API versions, the engine's sample rate, and optional capabilities such as 'faust' (live-coded Faust modules).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `client` | `string` | no | A short name for your program, shown in Mainspring's log. (up to 80 characters) |

Result: `Hello`

OSC: `/mainspring/session/hello`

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
  "app": "Mainspring",
  "appVersion": "0.1.0",
  "apiVersion": "0.1.0",
  "sampleRate": 48000,
  "capabilities": []
}
```

### transport.play

Start playback. Starts every clock from its current position. Calling it while already playing does nothing.

No parameters.

Result: `TransportState`

OSC: `/mainspring/transport/play`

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
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0
}
```

### transport.stop

Stop playback and return to the start. Stops the transport, silences held notes and moves every clock back to quarter 0.

No parameters.

Result: `TransportState`

OSC: `/mainspring/transport/stop`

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
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0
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
  "sampleRate": 48000,
  "positionSamples": 0,
  "positionSeconds": 0
}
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

### clocks.setTempo

Change a clock's tempo. The change applies within one audio block and keeps the clock's position continuous. Setting the tempo of a linked clock unlinks it first. Clocks linked to this one follow the new tempo.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock's id. (1 to 64 characters) |
| `bpm` | `Bpm` | yes | Quarter notes per minute. (≥ 1, ≤ 999) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/mainspring/clocks/setTempo` with arguments `clock`, `bpm`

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

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/mainspring/clocks/setMeter` with arguments `clock`, `numerator`, `denominator`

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

### clocks.link

Make a clock follow another clock's tempo at a ratio. From the parent's next bar line, this clock's tempo is the parent's tempo times the ratio, and it stays in a fixed phase with the parent. At that moment this clock jumps forward to its own next bar line so both start a bar together. The result describes the clock as it is now; the link shows once it has taken effect (use clocks.changed or clocks.get to see it).

| Parameter | Type | Required | Description |
|---|---|---|---|
| `clock` | `ClockId` | yes | The clock that will follow. (1 to 64 characters) |
| `parent` | `ClockId` | yes | The clock to follow. It must not be the same clock or one that already follows this clock. (1 to 64 characters) |
| `ratio` | `number` | yes | This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2. (> 0, ≤ 16) |

Result: `ClockState`

Errors: 1001 Not found (Names the clock or track that does not exist.); 1002 Invalid link (The link would make a clock follow itself, directly or through other clocks.)

OSC: `/mainspring/clocks/link` with arguments `clock`, `parent`, `ratio`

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
  "link": null,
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

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/mainspring/clocks/unlink` with arguments `clock`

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

List every track.

No parameters.

Result: `{ tracks: TrackState[]; }`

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
      "clock": "a",
      "gain": 0.8,
      "pan": 0,
      "muted": false
    },
    {
      "id": "bells",
      "clock": "b",
      "gain": 0.8,
      "pan": 0,
      "muted": false
    }
  ]
}
```

### tracks.update

Change a track's gain, pan or mute. Only the properties you pass change.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `track` | `TrackId` | yes | The track's id. (1 to 64 characters) |
| `gain` | `number` | no | Linear gain, 1 for unity. (≥ 0, ≤ 4) |
| `pan` | `number` | no | -1 for left, 0 for centre, 1 for right. (≥ -1, ≤ 1) |
| `muted` | `boolean` | no | True to silence the track. |

Result: `TrackState`

Errors: 1001 Not found (Names the clock or track that does not exist.)

OSC: `/mainspring/tracks/update` with arguments `track`, `gain`, `pan`, `muted`

Sends: `tracks.changed`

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
  "clock": "b",
  "gain": 0.8,
  "pan": 0,
  "muted": true
}
```

### events.subscribe

Start receiving events. Adds the named events to this connection's subscriptions. The server then sends a notification whose method is the event name each time the event happens. Over OSC this method is not available.

| Parameter | Type | Required | Description |
|---|---|---|---|
| `events` | `EventName[]` | yes | Event names, from the Events section. (at least 1 item, each one of "transport.changed", "clocks.tick", "clocks.changed", "tracks.changed") |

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
| `events` | `EventName[]` | yes | Event names to drop. (at least 1 item, each one of "transport.changed", "clocks.tick", "clocks.changed", "tracks.changed") |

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

## Events

### transport.changed

The transport started or stopped.

Data: `TransportState`

```json
{
  "jsonrpc": "2.0",
  "method": "transport.changed",
  "params": {
    "playing": true,
    "sampleRate": 48000,
    "positionSamples": 0,
    "positionSeconds": 0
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

A track's properties changed, from the API or the app.

Data: `TrackState`

```json
{
  "jsonrpc": "2.0",
  "method": "tracks.changed",
  "params": {
    "id": "bells",
    "clock": "b",
    "gain": 0.8,
    "pan": 0,
    "muted": true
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
type EventName = "transport.changed" | "clocks.tick" | "clocks.changed" | "tracks.changed";
```

### Hello

```ts
type Hello = {
  app: "Mainspring";
  appVersion: string;
  /** This schema's info.version. */
  apiVersion: string;
  /** The engine's sample rate in Hz. */
  sampleRate: number;
  /** Optional features this server has, such as "faust". */
  capabilities: string[];
};
```

### TransportState

```ts
type TransportState = {
  playing: boolean;
  sampleRate: number;
  /** Samples since playback started. */
  positionSamples: number;
  positionSeconds: number;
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
  /** null for a free clock. */
  link: null | ClockLink;
  /** Position in quarters from the clock's start. */
  quarter: number;
  /** Bar number, counted from 1 in the current meter. */
  bar: number;
  /** Beat within the bar, counted from 1 in the meter's beat unit. */
  beat: number;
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

### TrackState

```ts
type TrackState = {
  id: TrackId;
  /** The clock this track follows. */
  clock: ClockId;
  gain: number;
  pan: number;
  muted: boolean;
};
```

### Subscriptions

```ts
type Subscriptions = {
  /** Every event this connection is now subscribed to. */
  events: EventName[];
};
```

## Error codes

| Code | Name | Meaning |
|---|---|---|
| 1001 | NotFound | Not found: Names the clock or track that does not exist. |
| 1002 | InvalidLink | Invalid link: The link would make a clock follow itself, directly or through other clocks. |
| 1003 | Unavailable | Capability unavailable: This server was built without the capability the call needs. |
