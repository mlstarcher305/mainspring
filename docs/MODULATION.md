# Modulation

A modulator is a slow signal that moves controls by itself. Put one on a track or a group and point it at
the strip's volume, pan, a send, or any parameter of any device on the strip: an LFO on a filter cutoff, an
envelope from the notes on a plugin's drive, a follower that ducks the bass under the kick, a light show's
dimmer curve opening a reverb send.

Modulation adds to where a control sits. The knob (or its automation lane) stays where you put it and the
modulator moves the sound around that value, so taking the modulator away puts everything back.

## The types

| Type | What it puts out | Range |
| --- | --- | --- |
| `lfo` | A repeating shape (sine, triangle, saw up, saw down, square), free in Hz or locked to the strip's clock | -1 to 1 |
| `random` | A new random value every cycle, with optional smoothing | -1 to 1 |
| `steps` | A step sequencer of 1 to 32 steps on the strip's clock | 0 to 1 |
| `envelope` | Attack, decay, sustain and release, started by the notes the track plays | 0 to 1 |
| `follower` | The level of some audio: its own strip, or another track or group | 0 to 1 |
| `signal` | A plain input: its Value knob, or a curve lane of a signal track | 0 to 1 |

Every type has `on` and `depth` (0 to 1, scales everything it moves). `mixer.modulatorTypes` lists each
type's other settings with ranges and defaults. These are the same six types that move a rack's macros
([RACKS.md](RACKS.md)); the code is shared (`engine/include/signalbox/Modulator.h`).

A modulator locked to tempo follows its strip's own clock, so two tracks on different clocks can each have
an LFO in time with their own bars.

## What a modulator moves

Each route has a target and an amount from -1 to 1.

| Target | Effect of output x depth x amount |
| --- | --- |
| `gain` | Scales the volume: level x (1 + sum), never below silence. Amount -1 with a follower is a full duck |
| `pan` | Shifts the pan, kept within left and right |
| `send:N` (tracks) | Scales send N (0 to 3) the same way as gain |
| `param:SLOT:ID` | Shifts the parameter by that share of its range, kept within its range |

Several modulators can move the same target; their effects add up. A parameter that is also automated moves
around its lane's value. Mute, solo and bypass cannot be modulated.

Modulators run with the audio, once per block (about every 5 ms at a 256 sample buffer), in the engine.
Nothing about them runs in an extension.

## In the app

- Right-click a strip's chain in the Devices view and pick **Add Modulator**. A **Modulators** card appears
  after the last device, listing the strip's modulators with a small meter of what each puts out now.
- Click one to see its settings. **+** beside Moves picks what it moves (Volume, Pan, a send, or a parameter
  of a device on the strip); the knob that appears is the amount. Right-click an amount to stop.
- A follower has a **Hears** menu (its own strip, or another track or group). A signal modulator has a
  **Follows** menu listing the curve lanes of the project's signal tracks.
- The power button turns a modulator off without losing its routes; the x removes it.

Adding, removing and routing are undo steps. Turning a setting is like turning a device's knob: it takes
effect at once and is not a step of its own.

## API

| Method | What it does |
| --- | --- |
| `mixer.modulatorTypes` | The types and their settings |
| `mixer.modulators {strip}` | A strip's modulators, each with `now`, its output at this moment |
| `mixer.addModulator {strip, type, name?, source?}` | Adds one; the result's `id` is the new modulator's |
| `mixer.routeModulator {strip, id, target, amount}` | Adds or changes a route; amount 0 removes it |
| `mixer.setModulatorSetting {strip, id, setting, value}` | Changes one setting |
| `mixer.removeModulator {strip, id}` | Removes one |
| `mixer.setModulators {strip, modulators}` | Replaces the whole list in one step |

```sh
signalbox mixer add-modulator t2 lfo                      # -> m1
signalbox mixer set-modulator-setting t2 m1 division 5     # eighth notes
signalbox mixer route-modulator t2 m1 param:0:tone 0.4
signalbox mixer add-modulator t2 follower --source t1      # the bass listens to the drums
signalbox mixer route-modulator t2 m2 gain -0.8            # and ducks under them
```

```js
const { id } = await sb.mixer.addModulator({ strip: "t3", type: "signal", source: "t7:dimmer" });
await sb.mixer.routeModulator({ strip: "t3", id, target: "send:0", amount: 1 });
```

Ids (`m1`, `m2`, ...) are per strip and never reused. A strip takes up to 16 modulators.

## In the project file

Each strip's entry under `mixer` may hold `"modulators"`:

```json
"modulators": [
  { "id": "m1", "type": "lfo", "settings": { "sync": 0, "rate": 0.5 },
    "routes": [ { "target": "pan", "amount": 0.6 } ] },
  { "id": "m2", "type": "follower", "source": "t1",
    "routes": [ { "target": "gain", "amount": -0.8 } ] }
]
```

`settings` holds only what differs from the defaults. Routes follow their device when it moves in the chain
and go when it is removed. When the track a follower hears or a signal modulator follows is removed, the
modulator is switched off and its source cleared.

## Limits for now

- Control rate, one value per block: fine for sweeps and ducking, too slow for audio-rate effects.
- A follower hears the block before the one playing, and a key from another track is not delay-compensated.
- A modulator's own settings cannot be automated or modulated yet. Rack modulators can (their settings are
  rack parameters).
- Message-rate targets (slot mix, bypass, group intensity, extension controls) cannot be modulated.
