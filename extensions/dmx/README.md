# DMX lights

Plays signal tracks on DMX lights. The process registers the output port
`dmx` and its light types (Dimmer, RGB, RGBW, Dimmer + RGB, Dimmer + RGB +
strobe, RGBAW + UV, and any fixtures you describe in the settings), then sends
each frame to Art-Net, sACN (E1.31) and/or an ENTTEC DMX USB Pro at the moment
Signalbox stamps on it, so the lights line up with what you hear.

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
    { "type": "sacn", "universeBase": 1 },
    { "type": "usbpro", "device": "/dev/cu.usbserial-EN123456", "universe": 1 }
  ],
  "fixtures": [
    { "id": "mini-spot", "name": "Mini spot", "channels": ["Pan", "Tilt", "Dimmer", "Strobe", { "name": "Gobo", "default": 0 }] }
  ]
}
```

- **sACN** multicasts each universe to its own group (239.255.x.x, port 5568), which is how most sACN
  nodes and desks expect it. Give `host` to send to one node instead. Signalbox universe 1 goes out as
  sACN universe `universeBase` (1 by default; sACN has no universe 0). `priority` is 100 unless set.
- **Fixtures** are light types of your own. List the channels in the order the fixture's manual gives
  them; each becomes a lane with that name. A channel is a name, or `{ "name", "default", "level" }`:
  `default` is the value it rests at (Pan and Tilt rest at 128 unless you say otherwise), and `level`
  says whether a group's intensity scales it (a Dimmer channel does; with no dimmer the colour channels
  do). After a restart of the extension the fixture is in Add Track and in the panel's add buttons. A
  fixture that cannot be used is skipped and the log says why.

- Universe numbers in Signalbox start at 1. Art-Net sends universe 1 as port
  address `universeBase` (0 by default), universe 2 as `universeBase + 1`, and so on.
- With no settings it broadcasts Art-Net to `255.255.255.255`.
- `latencyMs` is how long your fixtures take to show a frame; frames go out
  that much earlier.

## Lights that follow the sound

Put the light tracks in a group, then add a modulator to the track that makes the sound and route it to
that group's intensity (Devices view, right-click the chain, Add Modulator, **+**, Intensity of). A follower
makes the rig move with the level of the drums; an LFO makes it pulse in time. See
[docs/MODULATION.md](../../docs/MODULATION.md#lights-that-move-with-the-sound).

## Timing

Every 30 seconds the log shows how far each frame's send time was from the
time Signalbox asked for (p50, p95 and worst). The milestone bar is within
25 ms; the test checks it on every CI run.

## Hardware notes

- **sACN**: any E1.31 node or desk, or software such as QLC+ or sACNView.
- **Art-Net**: any Art-Net node, or software such as QLC+ in Art-Net input
  mode for a look without lights.
- **ENTTEC DMX USB Pro** and compatible widgets (label 6 framing) work through
  the serial device. On a Mac it is `/dev/cu.usbserial-*`.
- **ENTTEC DMXIS** is not a USB Pro: it uses its own protocol, and whether it
  can be driven this way is not checked yet. Until it is, use an Art-Net node
  or a USB Pro compatible widget.
