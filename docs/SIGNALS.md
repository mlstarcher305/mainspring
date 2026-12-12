# Signals, ports and signal tracks (M9)

Audio and MIDI are two kinds of signal. Signalbox also carries others, such as
light levels, motor positions and show cues, through the same clocks. The core
knows nothing about lights or motors: an extension does.

- A **signal track** follows a clock like any track. It holds **lanes**:
  - a **curve** lane is a value over time (points that ramp, or hold with `step`),
  - a **cues** lane is a list of moments, each with a name and any data.
  A track can **loop** its lanes every N quarters, so a 7/8 chase is a 3.5
  quarter loop on a 7/8 clock.
- An **output port** is registered by an extension (a DMX driver, a serial
  motor controller, an OSC bridge). Signal tracks route to a port by id. Each
  lane has an `address`, text that only the port understands (`"1/12"` could be
  DMX universe 1, channel 12). A track with no port of its own uses the port of
  the nearest group it sits in.
- **Groups** hold signal tracks just as they hold audio tracks (see
  MIXING.md). A group's **intensity** scales every curve lane marked
  `"level": true` (a dimmer) toward the lane's minimum, leaving pan, tilt and
  colour lanes alone, and muting a group sends its tracks' defaults.
- A **track type** is a template an extension offers ("RGB light", "Stepper
  axis"): its lanes, its port, its loop and its mixer controls. It is a preset
  of the `signal` [track kind](TRACK-KINDS.md); a whole new kind of track is a
  kind package instead ([EXTENDING.md](EXTENDING.md) says when each fits). It shows up in **+ > Signal track** in the app and in
  `tracks.add {kind: "signal", type}`.

Ports and track types exist while their extension is connected and are not saved.
Signal tracks are saved in the project (`"kind": "signal"`, with a `"signal"`
object; see project-format.md) and every edit is one undo step.

## Frames: scheduled ahead, stamped with when they should show

A port receives a `ports.frame` event about `rateHz` times a second (default 40,
DMX's usual rate). No `events.subscribe` is needed; frames go only to the
connection that registered the port.

```json
{ "port": "dmx", "atMs": 1765300000123.4, "sendAtMs": 1765300000113.4, "playing": true,
  "values": [ { "track": "t3", "lane": "red", "address": "1/1", "value": 255 } ],
  "cues":   [ { "track": "t3", "lane": "cues", "address": "", "name": "flash", "quarter": 8, "data": {"colour": "red"} } ] }
```

- `atMs` is Unix time in milliseconds (the `Date.now()` clock) when the frame
  should be seen: it is lined up with what you **hear**, output latency included.
- `sendAtMs` is `atMs` minus the port's `latencyMs`: send it to the device then.
- Frames arrive up to `leadMs` (default 120 ms) early, so a driver queues them
  and sends each at `sendAtMs`. That absorbs the jitter of the message thread
  and the network.
- `values` lists every curve lane routed to the port, every frame (a muted track
  sends each lane's default). `cues` lists the cues passed since the previous
  frame, only while playing forward; a jump or stop starts over without firing.
- While stopped, frames keep coming with the values at the playhead, so lights
  hold their look.

## The calls

| Call | What it does |
|---|---|
| `ports.register {id, name?, rateHz?, latencyMs?, leadMs?, mirror?}` | Start receiving frames for a port (with `mirror`, also those of another port's tracks, for a preview) |
| `ports.unregister {id}`, `ports.list` | |
| `signals.registerType {id, name, port?, loop?, lanes, controls?}` | Offer a kind of signal track |
| `signals.listTypes` | |
| `tracks.add {kind: "signal", type?, name?, clock?}` | Make a signal track (from a type, or with one curve lane `value`) |
| `signals.get {track}` | Its port, loop and lanes |
| `signals.set {track, port?, loop?, lanes?}` | Change them (lanes all at once) |
| `signals.setLane {track, lane}` | Add or replace one lane by id |

All need the `signals` permission. The exact shapes are in the [API reference](api/reference.md).

## Writing a driver

```js
import { connect } from "@signalbox/sdk";
const sb = await connect();
await sb.ports.register({ id: "dmx", name: "DMX", rateHz: 40, latencyMs: 5 });
await sb.signals.registerType({ id: "org.example.dmx/rgb", name: "RGB light", port: "dmx",
  lanes: [ { id: "r", max: 255, address: "1/1" }, { id: "g", max: 255, address: "1/2" }, { id: "b", max: 255, address: "1/3" } ] });
sb.on("ports.frame", (f) => {
  setTimeout(() => sendToDevice(f.values), Math.max(0, f.sendAtMs - Date.now()));
});
```

`extensions/dmx` is the full example: an Art-Net driver with a light
visualizer and a curve editor in its panel.
`extensions/osc-out` is a smaller one for anything that speaks OSC: each
lane's address is an OSC path (`/robot/arm/x`), curves go out as float
messages when they change and cues as messages carrying their data. Point its
`config.json` `targets` at TouchDesigner, Max, Pure Data, QLab or a
microcontroller.
`extensions/serial-out` sends the same curves and cues to a USB serial device
(an Arduino, a motor or relay controller) as lines of text such as `servo 90`
and `scene go 3`; its README has a sketch that reads them.
