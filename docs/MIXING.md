# Mixing and exporting (M8)

Every track goes through a **strip** on its way to the speakers: its slots (instrument, then up to four
effects), then its fader (gain), pan and mute, then its **output**: the master bus, or a bus.

- **Buses** mix several tracks and run up to four effects of their own (Faust, plugins), then go to the
  master bus. The master bus has four effect slots too. Make one with **Add bus** in the Mixer window or
  `mixer.addBus`.
- **Sends** copy a track's audio to a bus at a level, after the fader (default) or before it (`preFader`).
  Each track has four. Typical use: one reverb or echo bus that several tracks send a little of.
- **Solo** works as before: when any track is soloed, only soloed tracks play (buses keep running, so a
  soloed track's reverb tail still sounds).

## Automation

Any strip (track, bus or master) can have automation lanes. A lane moves one thing over time:

| target | what it moves | values |
| --- | --- | --- |
| `gain` | the fader | linear, 0 to 4 (1 is unity, 0.5 is about -6 dB) |
| `pan` | the pan | -1 left to 1 right |
| `mute` | mute | 0 or 1 (0.5 and up is muted) |
| `send:N` | send N's level (tracks) | 0 to 4 |
| `param:SLOT:ID` | a parameter of the instrument or effect in a slot | the parameter's own range |

Points are placed in **quarter notes on the strip's own clock**: a track's lane follows that track's clock,
so a fade on a 7/8 track at 90 BPM stays on its bars when you change the tempo. A bus follows the clock you
give it (`mixer.updateBus` with `clock`). Between points the value ramps in a straight line; a point with
`step: true` jumps and holds. Before the first point the lane holds the first value, after the last the last.

While a strip's automation is on (the **auto** button, or `mixer.setAutomationEnabled`), lanes override the
fader, pan and parameter settings. Turn it off to go back to the fixed settings without losing the lanes.
In this release automation is written through the API (or a script or extension); the Mixer window shows
automated controls in green and moves them as it plays.

## Parameters

`mixer.parameters` lists what can be changed in a slot. Built-in synth: `tone` and `release`. Faust modules:
every `hslider`, `vslider`, `nentry`, `button` and `checkbox`, by its label (except clock-fed controls tagged
`[mainspring:...]` and an instrument's `freq`/`gain`/`gate`). Plugins: all of their parameters, normalised
0 to 1, by the plugin's own parameter id. `mixer.setParameter` sets one and the project keeps the value.

## Delay compensation

Some plugins (look-ahead limiters, linear-phase EQs) delay the audio they process and report how much.
Mainspring delays everything else by the same amount, so every track, send and bus still lines up at the
master output. It is automatic. `mixer.get` reports the total in `latency` (samples), and each strip shows its
own delay in the Mixer window. Faust and built-in modules add none.

## Export

The **Export...** button in the Mixer window, or `export.start`, renders the project offline (faster than real
time, in the background, while you keep working) to:

- the **mix**: what the master bus plays, and/or
- **stems**: one file per track and per bus, lined up sample for sample with the mix, so they add up to it.

Formats: WAV 16-bit (dithered), 24-bit, or 32-bit float; FLAC 16 (dithered) or 24-bit. By default it runs from
the start to the end of the last clip plus two seconds of tail; `startSeconds`, `endSeconds` and
`tailSeconds` change that. Progress arrives as `export.progress` events. Files are named after the project
(or `name`), and stems add the track or bus name: `My song.wav`, `My song - Bass.wav`.

## From the API

```js
const echo = await ms.mixer.addBus({ name: 'Echo' });
await ms.mixer.setBusSlot({ bus: echo.id, slot: 0, kind: 'faust', path: '/path/to/modules/effects/delay.dsp' });
await ms.mixer.setSend({ track: 't2', index: 0, bus: echo.id, level: 0.5 });
await ms.mixer.setAutomation({ strip: 't2', target: 'gain',
  points: [{ quarter: 0, value: 0 }, { quarter: 8, value: 1 }] });
await ms.export.start({ folder: '/tmp/bounce', stems: true, format: 'flac24' });
```

The full list is in the API reference under `mixer.*` and `export.*`. Extensions need the `mixer` permission
for `mixer.*` and `export` for `export.*` (exports also need to run on the same computer).

## Not yet

Automation drawing in the arrange view, plugin settings saved with the project, ducking/sidechain, groups
(VCA), and per-bus delay compensation display in the arrange view.
