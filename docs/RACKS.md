# Racks

A rack is a slot that holds other devices. Its chains run side by side
(audio effect racks) or are chosen by key and velocity (instrument racks),
and its macro knobs each move any number of the devices' parameters at once.

## In the app

- Load one from a slot's menu: **Audio Effect Rack** (insert slots and
  group slots) or **Instrument Rack** (the instrument slot).
- **Group into rack** puts what a slot already holds into a new rack, with
  its settings, automation, MIDI learn and mix-strip controls kept.
- On the Devices view a rack's card shows its macros. Open it (the
  expand button, or double-click it) to see its chains on the left and the
  chosen chain's devices on the right.
- Chains: click one to see its devices; the bar is its volume; the power
  button turns it off; double-click renames it; right-click for key,
  velocity and chain-select zones, duplicate and remove. **+ Chain** adds
  one and **+** adds a device to the chosen chain.
- Macros: right-click a device's knob and pick **Map to macro**. Right-click
  a macro to rename it, set the range of each thing it moves, or remove a
  mapping. A label lights up when a macro moves that knob.
- **Save rack as preset...** in the slot menu writes the rack, with each
  device's settings, to `~/.signalbox/racks/<name>.json`. Saved racks are
  listed under **rack presets** in the slot menus.

## Parameters

A rack's parameters can be automated, MIDI-learned and put on the mix strip
like any other device's, as `param:SLOT:ID`:

| id | what |
| --- | --- |
| `macro1` .. `macro16` | the macros, 0..1 |
| `select` | the chain selector, 0..127 |
| `c1.vol`, `c1.pan`, `c1.on` | a chain's volume (0..2), pan and on/off |
| `d1.on` | a device's on/off |
| `d1.<param>` | a device's own parameters |

## API

`racks.get`, `racks.set` and `racks.group` (see [api](api/)). A rack is a
slot of kind `rack` whose `code` holds the rack's JSON; `slots.set` with
kind `rack`, name `audio` or `instrument` and no code loads an empty one.
`racks.set` takes the whole rack back: devices whose id and source stay the
same keep running, new ones load, removed ones stop. One undo step each.

## MIDI effects in the Devices view

On a MIDI track the Devices view starts with the track's MIDI effects
(arpeggiator, chord, scale, note length, Wasm MIDI effects, plugins that
play MIDI), in the order the notes meet them, then the instrument. **+ MIDI
FX** adds one; each card's menu replaces, moves or removes it. Choice
parameters (an arpeggiator's pattern) show as drop-downs. See
[MIDI-EFFECTS.md](MIDI-EFFECTS.md).
