# DMX lights

Plays signal tracks on DMX lights. The process registers the output port
`dmx` and four light types (Dimmer, RGB, RGBW, Dimmer + RGB), then sends each
frame to Art-Net and/or an ENTTEC DMX USB Pro at the moment Signalbox stamps
on it, so the lights line up with what you hear.

The panel (Extensions > DMX lights > Open panel, or
`/extensions/org.signalbox.dmx/`) has:

- a **preview** of every light and of a whole universe, drawn from the same
  frames the driver sends (the panel registers its own port with
  `mirror: "dmx"`),
- **add light** buttons that patch each new light to the next free channels,
  and a universe/start channel per light,
- a **curve editor** for each channel: tap to add a point, drag to move,
  double-tap to delete, "hold" for steps instead of ramps, and the loop length,
- two **patterns**: a chase across all lights that follows the clock's meter
  (seven steps on a 7/8 clock) and a downbeat flash.

## Settings

`config.json` beside the manifest, or `~/.signalbox/dmx.json` (kept when you
reinstall). All optional:

```json
{
  "rateHz": 40,
  "latencyMs": 0,
  "outputs": [
    { "type": "artnet", "host": "2.255.255.255", "port": 6454, "universeBase": 0 },
    { "type": "usbpro", "device": "/dev/cu.usbserial-EN123456", "universe": 1 }
  ]
}
```

- Universe numbers in Signalbox start at 1. Art-Net sends universe 1 as port
  address `universeBase` (0 by default), universe 2 as `universeBase + 1`, and so on.
- With no settings it broadcasts Art-Net to `255.255.255.255`.
- `latencyMs` is how long your fixtures take to show a frame; frames go out
  that much earlier.

## Timing

Every 30 seconds the log shows how far each frame's send time was from the
time Signalbox asked for (p50, p95 and worst). The milestone bar is within
25 ms; the test checks it on every CI run.

## Hardware notes

- **Art-Net**: any Art-Net node, or software such as QLC+ in Art-Net input
  mode for a look without lights.
- **ENTTEC DMX USB Pro** and compatible widgets (label 6 framing) work through
  the serial device. On a Mac it is `/dev/cu.usbserial-*`.
- **ENTTEC DMXIS** is not a USB Pro: it uses its own protocol, and whether it
  can be driven this way is not checked yet. Until it is, use an Art-Net node
  or a USB Pro compatible widget.
