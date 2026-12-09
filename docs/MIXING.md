# Mixing and exporting (M8)

Every track goes through a **strip** on its way to the speakers: its slots (instrument, then up to four
effects), then its fader (gain), pan and mute, then its **output**: the master bus, or a bus.

- **Buses** mix several tracks and run up to four effects of their own (Faust, plugins), then go to the
  master bus. The master bus has four effect slots too. Make one with **+ Bus** in the mix view or
  `mixer.addBus`.
- **Sends** copy a track's audio to a bus at a level, after the fader (default) or before it (`preFader`).
  Each track has four. Typical use: one reverb or echo bus that several tracks send a little of.
- **Solo** works as before: when any track is soloed, only soloed tracks play (buses keep running, so a
  soloed track's reverb tail still sounds).

## The mix view

Press **M** (or the **Mix** tab under the tracks) to open the mix view. It is docked under the arrange view;
drag the tab bar to make it taller and double-click the bar to fold it back to the log. Tracks and buses
scroll; VCA strips and the master stay on the right.

Each strip shows, from the top: its clock (the colour bar and badge) and groups, its slots (click one to
load or clear it), **Sends** (pick buses, pre or post fader) and **auto** (play its automation), then its
knobs, its main fader with a peak/RMS meter, its buttons, and its output. Click a strip's name for its
menu: groups, a knob for any plugin or Faust parameter, plugin editors. The header has **+ Bus**,
**+ Group**, export, and the master's loudness (momentary, short-term and integrated LUFS, and the highest
peak); click the loudness to start measuring again and to clear the clip lights.

## The device chain

Press **D**, the **Devices** tab, a track's **FX** button or "Show devices" in a strip's menu to see one
strip's chain: a card per slot, in the order the audio flows (a track's instrument first). Each card has:

- **on/off**: bypass. A bypassed effect passes its input through untouched and is not run; a bypassed
  instrument is silent. `mixer.setSlotBypass`.
- **Mix**: wet/dry, from 0 (only the effect's input) to 100% (only its output, the default).
  `mixer.setSlotMix`.
- A knob for every parameter the module offers, so a Faust module gets a panel from its sliders with no UI
  code. Right-click a knob to put it on the mix strip or to MIDI-learn it.

Drag a card by its name onto another slot to move it (`mixer.moveSlot`). Its bypass, mix, parameter
values, automation and pinned controls go with it; the effects that move are reloaded. Bypass and mix are
controls too (`bypass:SLOT`, `mix:SLOT`), so they can be pinned to a strip and learned. All of these are
undoable and saved with the project.

## Controls: what a strip shows

A strip draws whatever **controls** the session lists for it (`mixer.controls`). Each control has a kind
(`fader`, `knob` or `toggle`), a unit, a range, a default and a **target**, the thing it moves:

| target | moves |
|---|---|
| `gain`, `pan`, `mute`, `solo` | the strip's own fader, pan, mute, solo |
| `send:N` | the level of send N (0..3) |
| `param:SLOT:ID` | a parameter of the processor in a slot |
| `bypass:SLOT`, `mix:SLOT` | a slot's bypass and wet/dry mix |
| `port:PORT:NAME`, `value:NAME` | something an extension's track kind owns |

Audio and MIDI tracks start with a gain fader in dB, pan, mute, solo and a knob per send in use. Buses and
master have the same without solo and sends, and a VCA has its fader and mute.

Not every track is about decibels. A track kind from an extension (lights, motors) **declares** its own
list with `mixer.declareControls`, which replaces the built-in one: a main fader for intensity in %, a knob
for speed in rpm, a button for strobe. Anyone can also **pin** extra controls (`mixer.pinControl`, or
"Add a knob for a parameter" in the strip's menu), for example a synth's cutoff.

Every control change goes through undo, can be automated by its target, and is themed. Right-click any
knob, fader or button for **MIDI learn**: move a knob on a MIDI controller and it moves that control from
then on (`mixer.learn` does the same from the API). Learned controls are saved with the project.

## Groups and VCAs

- A **VCA** group has its own strip with a fader and mute. Its fader scales every member's level and its
  mute mutes them, while each member keeps its own fader.
- A **link** group has no strip. Moving one member's fader moves the others by the same number of dB, and
  mute and solo follow too.

Make groups with **+ Group**, or from a strip's menu (Groups > New VCA with this strip), or
`mixer.addGroup`. Change members with `mixer.updateGroup` or the menus.

## Meters and loudness

`mixer.meters` gives every strip's peak (held, falling 20 dB a second) and RMS (about 300 ms) per channel
in dBFS, and whether it clipped. The master's loudness follows ITU-R BS.1770 / EBU R128: momentary (400 ms),
short-term (3 s) and gated integrated LUFS. `mixer.resetMeters` clears clip lights and starts loudness
again.

## Automation

Any strip (track, bus or master) can have automation lanes. A lane moves one thing over time:

| target | what it moves | values |
| --- | --- | --- |
| `gain` | the fader | linear, 0 to 4 (1 is unity, 0.5 is about -6 dB) |
| `pan` | the pan | -1 left to 1 right |
| `mute` | mute | 0 or 1 (above 0.5 is muted) |
| `send:N` | send N's level (tracks) | 0 to 4 |
| `param:SLOT:ID` | a parameter of the instrument or effect in a slot | the parameter's own range |

Points are placed in **quarter notes on the strip's own clock**: a track's lane follows that track's clock,
so a fade on a 7/8 track at 90 BPM stays on its bars when you change the tempo. A bus follows the clock you
give it (`mixer.updateBus` with `clock`). Between points the value ramps in a straight line; a point with
`step: true` jumps and holds. Before the first point the lane holds the first value, after the last the last.

While a strip's automation is on (the **auto** button, or `mixer.setAutomationEnabled`), lanes override the
fader, pan and parameter settings. Turn it off to go back to the fixed settings without losing the lanes.
In this release automation is written through the API (or a script or extension); the mix view shows
automated controls in green and moves them as it plays.

## Parameters

`mixer.parameters` lists what can be changed in a slot. Built-in synth: `tone` and `release`. Faust modules:
every `hslider`, `vslider`, `nentry`, `button` and `checkbox`, by its label (except clock-fed controls tagged
`[signalbox:...]` and an instrument's `freq`/`gain`/`gate`). Plugins: all of their parameters, normalised
0 to 1, by the plugin's own parameter id. `mixer.setParameter` sets one and the project keeps the value.

## Delay compensation

Some plugins (look-ahead limiters, linear-phase EQs) delay the audio they process and report how much.
Signalbox delays everything else by the same amount, so every track, send and bus still lines up at the
master output. It is automatic. `mixer.get` reports the total in `latency` (samples), and each strip shows its
own delay in the mix view. Faust and built-in modules add none.

## Export

The **Export...** button in the mix view, or `export.start`, renders the project offline (faster than real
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
await ms.mixer.addGroup({ name: 'Drums', kind: 'vca', members: ['t1', 't2'] });
await ms.mixer.pinControl({ strip: 't2', control: { target: 'param:0:tone' } });
await ms.mixer.setControl({ strip: 't2', control: 'param:0:tone', value: 0.3 });
await ms.export.start({ folder: '/tmp/bounce', stems: true, format: 'flac24' });
```

The full list is in the API reference under `mixer.*` and `export.*`. Extensions need the `mixer` permission
for `mixer.*` and `export` for `export.*` (exports also need to run on the same computer).

## Not yet

Automation drawing in the arrange view, plugin settings saved with the project, ducking/sidechain, OSC
learn, and per-bus delay compensation display in the arrange view.
