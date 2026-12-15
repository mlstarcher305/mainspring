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
- What the devices inside show (a compressor's gain reduction, a looper's place in its loop) is drawn on
  the rack's card after the macros, named by device ("Compressor: Gain reduction"), and listed by
  `mixer.readouts` as `DEVICE.ID`. Any of them can be put on the mix strip as a meter
  (see [Readouts](MIXING.md#readouts)).
- Macros: right-click a device's knob and pick **Map to macro**. Right-click
  a macro to rename it, set the range of each thing it moves, or remove a
  mapping. A label lights up when a macro moves that knob.
- **Save rack as preset...** in the slot menu writes the rack, with each
  device's settings, to `~/.signalbox/racks/<name>.json`. Saved racks are
  listed under **rack presets** in the slot menus.
- Nine racks come with Signalbox, at the top of the same list, each with its macros named and mapped:
  **Space** (an echo into a reverb: Space, Echo, Tone), **Glue** (a compressor and an EQ for a group or
  the mix: Squeeze, Air, Weight), **Crunch** (an amp into a bit crusher: Drive, Dirt, Bright), **Low end** (a compressor into a bass
  enhancer for a bass part: Tight, Growl, Depth), **Room** (a short reverb for a piano or a guitar: Amount,
  Size, Warmth) and **Wide
  beside dry** (the sound as it is beside a chorused copy with its own reverb: Width, Room) for effect
  slots, and for the instrument slot **Piano and strings** (two layers: Strings, Slow, Bright), **Bass
  under keys** (an upright bass below middle C and an electric piano from there up: Growl, Bell, Tremolo)
  and **Choir and bells** (two layers: Bells, Vowel, Shimmer). They are
  files in the repository's `racks/` folder; a pull request that adds one there adds it for everyone.

## Open-ended chains

A chain has no fixed length. The Devices view shows only what is loaded
(and a MIDI track's instrument); empty places show nothing. Drag a plugin,
sound, MIDI effect or rack from the Library (or double-click it there):

- anywhere on the chain that isn't a card: it goes where it belongs. MIDI
  effects join the end of the MIDI-effect chain, an instrument replaces the
  instrument, an audio effect goes after the last device. If it can't go
  on this track (an instrument or MIDI effect on an audio track or a
  group), the log says why and nothing changes;
- onto the left or right edge of a card (an accent line shows where): it
  goes in between, and the devices after it move along one;
- onto the middle of a card: it replaces that device.

Right-click the chain (between or after the cards) to add a MIDI effect,
change the instrument, add an audio effect or paste.

Dragging a card (anywhere but on a control) works the same way; hold Alt
while dropping to copy it instead.

Click a card to select it: Shift-click selects a run, Cmd-click (Ctrl on
Linux and Windows) adds or takes away one, Cmd-A selects them all and Esc
or a click between cards clears it. Then:

- drag one of them to move them all, keeping their order;
- **Delete** or **Backspace** removes them (an instrument empties);
- **Cmd-C** / **Cmd-V** copy and paste them, with their settings, after the
  last selected device (or on the end), on this strip or another one;
- **Cmd-D** duplicates them right after.

Each of these is one undo step, and parameter values, automation and
controls follow the devices that move. MIDI-effect cards select, move,
copy and delete the same way, and inside a rack a device tile can be
dragged to another place in its chain or clicked and deleted. Engine:
`Session::reorderSlots`, `copyDevice` / `pasteDevice` (a `DeviceCopy`) and
`copyMidiEffect` / `pasteMidiEffect`. Mixer strips list only the
loaded slots too, with **+ effect** after the last one, and a Library item
dropped on a strip goes in the first gap or on the end.

## Modulators

Modulators move a rack's macros by themselves. Open the rack and switch
the list to **Modulators**, press **+ Modulator**, and pick one:

| type | what it does |
| --- | --- |
| LFO | a wave (sine, triangle, saws, square), free in Hz or locked to the track's own clock |
| Random | a new value each step (free or on the clock); Smooth glides between them |
| Steps | a step sequencer on the track's clock (1 to 32 steps); drag the bars |
| Envelope | attack, decay, sustain, release, opened by the notes the rack hears |
| Follower | follows how loud the audio is (the rack's input, or an instrument rack's output) |
| Signal | a plain 0..1 input: automate it, draw it in a signal lane, MIDI-learn it, send it over OSC or set it from an extension |

Under **Moves**, press **+** to pick a macro and turn the amount knob
(-1..1) for how far it moves it; right-click an amount to stop. Each
modulator adds its output times the amount (times its Depth) to where the
macro knob sits, so you can still turn the knob by hand. A thin bar under a
modulated macro shows where it is now. Modulators run once per audio block.

A modulator's settings are rack parameters too, so they can be automated,
MIDI-learned and turned in Show mode (adding or removing modulators is
locked there, like the rest of the rack's structure).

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
| `m1.on`, `m1.depth`, `m1.rate`, ... | a modulator's settings (see the Rack schema for each type's list) |

## API

`racks.get`, `racks.set`, `racks.group` and `racks.presets` (see [api](api/)). `racks.presets {type?}` lists
the racks that come with Signalbox, each with a `description` of its macros and the whole `rack`: make a
rack with `slots.set` and send that `rack` to `racks.set` to load one. `tracks.effectsByName` loads them on dry tracks by the tracks' names (see [context menus](CONTEXT-MENUS.md)). A rack is a
slot of kind `rack` whose `code` holds the rack's JSON; `slots.set` with
kind `rack`, name `audio` or `instrument` and no code loads an empty one.
`racks.set` takes the whole rack back: devices whose id and source stay the
same keep running, new ones load, removed ones stop. One undo step each.

## MIDI effects in the Devices view

On a MIDI track the Devices view starts with the track's MIDI effects
(arpeggiator, chord, scale, note length, Wasm MIDI effects, plugins that
play MIDI), in the order the notes meet them, then the instrument. Drop one
from Library > Effects > MIDI effects, or right-click the chain > Add MIDI
Effect; each card's menu replaces, moves or removes it. Choice
parameters (an arpeggiator's pattern) show as drop-downs. See
[MIDI-EFFECTS.md](MIDI-EFFECTS.md).

Modulators also work outside racks, on any track or group, where they move volume, pan, sends and device parameters directly: see [MODULATION.md](MODULATION.md).
