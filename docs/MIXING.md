# Mixing and exporting (M8)

Every track goes through a **strip** on its way to the speakers: its slots (instrument, then as many
effects as you like), then its fader (gain), pan and mute, then its **output**: a group, a pair of outputs, or nowhere.

- **Groups** hold tracks and other groups, and groups nest. The tree is the routing: a track or group sits
  in the group its output goes to. A group runs up to four effects of its own (Faust, plugins), then its
  fader, and goes to its own output: another group, or a pair of outputs (`out:1-2`, `out:3-4`, ...).
- **There is no built-in master.** A new project starts with one group, **Main**, going to outputs 1-2, and
  new tracks go into it, so it works like a master fader. Nothing requires it: a playback rig can have
  sibling groups such as Click (to outputs 3-4), Tracks (1-2) and Lights, each with its own fader and
  outputs, and a track can go straight to outputs with no group at all. The API still accepts `master` as a
  name for Main (the first group going straight to the mix outputs).
- **Sends** copy a track's audio into a group at a level, after the fader (default) or before it
  (`preFader`). Each track has four. Typical use: one reverb group that several tracks send a little of.
- **Solo** works as before: when any track is soloed, only soloed tracks play (groups keep running, so a
  soloed track's reverb tail still sounds).

## The mix view

Press **M** (or the **Mix** tab under the tracks) to open the mix view. It is docked under the arrange view;
drag the tab bar to make it taller and double-click the bar to fold it back to the log. Strips follow the
group tree: what is inside a group sits just left of the group's strip, and the group's **hide** button
folds it away. Groups going straight to outputs (Main) stay pinned on the right.

Each strip shows, from the top: its **input** (a track: what it records and hears, the same choice as in the
track header; a sum group shows its loudness there instead), its slots (click one to load or clear it),
**Sends** (pick buses, pre or post fader) and **auto** (play its automation), then **pan** as a slider across
the strip (it fills from the centre; double-click centres it), any pinned knobs, then the **fader** and the
peak/RMS meter side by side, filling the height that is left, the volume as a **dB number** under them, its
buttons, its **output**, and at the bottom its **name** over its colour bar. The fader moves on the meter's
own scale (-60 dB at the bottom is -inf, +6 at the top), so 0 dB on the fader sits level with 0 on the meter;
drag it, or drag or type the number, which also reads out where the fader is (and is how to go above +6 dB,
up to the gain's limit). The output is the strip's one destination: a group (listed under **Groups**), a
pair of outputs (**Outputs**) or None. Being in a group and going to it are the same thing, so the output is
the only place a strip shows the group it is in. Click a strip's name for its menu: move it into a group,
make a new group or VCA around it, switch a group between sum, VCA and link, ungroup, a knob for any plugin or
Faust parameter, plugin editors.

There is no header row: the mix view is all strips. A sum group's loudness badge shows its short-term (and,
when the strip is wide, integrated) loudness; click it for the full meter. On a group going to the mix
outputs (Main, in a new project) the click opens the meter for the mix outputs: momentary, short-term and
integrated LUFS and true peak. Right-click the empty space beside the strips for **New empty group** (for
example a reverb return), **Mix outputs** and **Ungroup**. Export is **File > Export Mix** (see below);
normalizing one clip is in an audio clip's right-click menu and in the audio editor's.

**Strips line up.** Every strip in the view is the same height and reserves the same rows: an instrument
row (blank on audio tracks and groups when any MIDI track shows one), as many insert rows as the longest
chain, the same number of knob and button rows, a top row for inputs and group loudness, and the same space for a
latency readout. A strip with a shorter chain shows its **+ effect** after its last effect and empty slot
rows below it; click an empty row, or drop an effect or plugin on it, to add after the last effect. So the
fader and meter are always the same size, and pan, the dB number, M/S and the output sit at the same height
on every strip. A sum group's loudness badge and the latency readout sit above the fader, so M/S stay right
above the output. The rows are worked out in `app/Source/StripRows.h` (`alignRows`), tested in `tests/strip_rows_tests.cpp`.

## The device chain

Press **D**, the **Devices** tab, a track's **FX** button or "Show devices" in a strip's menu to see one
strip's chain: a card per slot, in the order the audio flows (a track's instrument first). Each card has:

- **on/off**: bypass. A bypassed effect passes its input through untouched and is not run; a bypassed
  instrument is silent. `mixer.setSlotBypass`.
- **Mix**: wet/dry, from 0 (only the effect's input) to 100% (only its output, the default).
  `mixer.setSlotMix`.
- A knob for every parameter the module offers, so a Faust module gets a panel from its sliders with no UI
  code. Right-click a knob to put it on the mix strip or to MIDI-learn it, or pick **Type a value...** to
  set it exactly: the box opens with the value as the knob shows it (`1.20 kHz`, `-18.0 dB`, `35% wet`) and
  takes a number with or without its unit. A value outside the knob's range stops at the end of the range.
  A hosted plugin's knobs show values in the plugin's own words (`-6.0 dB`, `1/8 dotted`), which
  `mixer.parameters` returns as `text`; plugins run in the sandbox do not say, and show the plain number.

- **Readouts**: what the device shows but nobody sets, drawn as a small bar in a knob's place after the
  knobs: the Compressor's gain reduction in dB, the Looper's place in its loop and the loop's length. See
  [Readouts](#readouts).

- **Sidechain** (the arrow-into-a-box button, on devices that take one): the track this device listens
  to. See [Sidechain](#sidechain).

Drag a card by its name onto another slot to move it (`mixer.moveSlot`). Its bypass, mix, parameter
values, automation and pinned controls go with it; the effects that move are reloaded. Bypass and mix are
controls too (`bypass:SLOT`, `mix:SLOT`), so they can be pinned to a strip and learned. All of these are
undoable and saved with the project.

**Chains have no fixed length.** A track starts with its instrument and four empty insert slots, a group
or bus with four. Loading into a slot past the end (`slots.set`, `mixer.setBusSlot`) grows the chain, up
to 128 slots. `mixer.removeSlot` takes one out: the effects after it shift down and keep running without a
reload, carrying their parameters, automation and controls, and a chain never drops below its starting
length. The engine builds each new chain off the audio thread and swaps it in between blocks, and the old
one is freed once the audio thread has moved on, so adding or removing effects never interrupts playback.

## Sidechain

A sidechain makes an effect react to **another track's** signal instead of the one passing through it: a
bass that dips whenever the kick hits, music that drops under a voice, a gate on a pad that opens with the
hi-hat. The signal it listens to is called the key.

Load the **Compressor** on the track you want turned down, click the sidechain button on its card and pick
the track to listen to. Set the threshold so the gain-reduction meter moves when the key plays. "Its own
track" disconnects the key and the device goes back to listening to itself.

- The key is the source track **after its own effects and before its fader**. Mute the source, or pull its
  fader all the way down, and it still keys: a silent "ghost" kick can pump a whole mix.
- Any track that makes or holds sound can be a key. Devices on groups can listen to a track too.
- A **group** can be a key: choose it under "A group" in the same menu, or give its id from the API. The
  device hears everything inside the group, after the group's own effects and before its fader, so one
  Compressor can duck a pad under all the drums at once. Only groups that sum their tracks have audio to
  offer; a VCA group is refused. Tracks render before groups are mixed, so a track hears a group one
  audio block late (about 5 ms at 256 samples and 48 kHz). That is fine for ducking; for a key that has
  to be exact to the sample, listen to a track.
- An **audio input** can be a key as well: choose it under "An audio input" in the same menu (`in:1`,
  `in:2`, ... from the API). The device hears what comes in on that input directly, so no track is
  needed. A Compressor on the Main group listening to the talk microphone's input turns the music down
  whenever someone speaks. An input the audio device does not have is silence.
- The source always renders first, so the device hears the very same block of audio, with no delay,
  wherever the two tracks sit in the track list. A track cannot listen to itself, and a loop (A listens to
  B, B listens to A) is refused.
- Removing the source track or group disconnects whatever listened to it. The setting stays with its slot when
  devices are reordered, and is saved and undoable.
- Latency that other plugins add to the listening track is not applied to the key.

Which devices take a key:

| Device | How |
| --- | --- |
| The built-in Compressor | Always: its detector reads the key |
| Your own Faust effect | Give `process` more than two inputs: inputs 3 and 4 are the key (`process(l, r, keyL, keyR) = ...`). With no key connected they carry the track's own audio, so the module still works alone |
| AU and VST3 plugins | Plugins with a sidechain input bus get the key there (not when run sandboxed in their own process). Turn on "external sidechain" in the plugin if it has such a switch |
| Racks | A rack takes a key when a device inside it does; every such device hears the same key |

From the API: `mixer.setSlotSidechain` with `{ strip, slot, source }` (a track id, a group id, or `in:N` for an input); `mixer.strip` reports `slotSidechain`
(the source per slot) and `slotTakesSidechain` (whether the device there listens to one).

```js
await ms.slots.set({ track: 'bass', slot: 1, kind: 'faust', path: '/path/to/modules/effects/compressor.dsp' });
await ms.mixer.setSlotSidechain({ strip: 'bass', slot: 1, source: 'kick' });
```

## Controls: what a strip shows

A strip draws whatever **controls** the session lists for it (`mixer.controls`). Each control has a kind
(`fader`, `knob` or `toggle`), a unit, a range, a default and a **target**, the thing it moves:

| target | moves |
|---|---|
| `gain`, `pan`, `mute`, `solo` | the strip's own fader, pan, mute, solo |
| `intensity` | a group's intensity, which scales the level lanes of signal tracks inside it |
| `send:N` | the level of send N (0..3) |
| `param:SLOT:ID` | a parameter of the processor in a slot |
| `bypass:SLOT`, `mix:SLOT` | a slot's bypass and wet/dry mix |
| `port:PORT:NAME`, `value:NAME` | something an extension's track kind owns |

Audio and MIDI tracks start with a gain fader in dB, pan, mute, solo and a knob per send in use. A group
shows what its contents need: sum groups have a fader, pan and mute, VCA groups a fader and mute, and a
group holding signal tracks (lights) an **Intensity** in % (its main fader when it holds nothing else).

Not every track is about decibels. A track kind from an extension (lights, motors) **declares** its own
list with `mixer.declareControls`, which replaces the built-in one: a main fader for intensity in %, a knob
for speed in rpm, a button for strobe. Anyone can also **pin** extra controls (`mixer.pinControl`, or
"Add a knob for a parameter" in the strip's menu), for example a synth's cutoff. What a device shows can
be pinned too: "Add a meter for a readout" in the same menu (or a `readout:SLOT:ID` target) puts a bar on
the strip, so a compressor's gain reduction or a looper's place in its loop is in view while you mix. A
meter only shows: it cannot be moved, automated or learned.

Every control change goes through undo, can be automated by its target, and is themed. Right-click any
knob, fader or button for **MIDI learn**: move a knob on a MIDI controller and it moves that control from
then on (`mixer.learn` does the same from the API). Learned controls are saved with the project.
The same menu has **Type a value...** on every knob of a strip, of a device card and of a device inside a
rack: `30 L` for a pan, `-6 dB` for a send, `2 kHz` for a cutoff. A pinned parameter that is in dB (a
compressor's threshold) shows and takes that number of dB; over the API its control has `unit: "dB"` and
`plain: true`, which tells it apart from a gain, whose value is linear and only shown in dB.

A MIDI controller hears back as well. When something else moves a learned control (the mouse, automation,
undo, another controller), Signalbox sends the same control change, on the same channel, with the
control's place from 0 to 127 to the MIDI output that has the controller's name. Motor faders move, LED
rings follow and a lit button goes dark when its mute is switched off on screen. Nothing needs setting up:
a controller is any MIDI input that has sent a control change since Signalbox started. A fader that is
being moved by hand is left alone until 0.4 s after its last message, and a controller with no output of
the same name is simply not told. (This lives in the app; `signalboxd` has no MIDI devices.)

The same menu item learns from **OSC**. While a control waits, the first OSC message that arrives on
Signalbox's OSC port at an address Signalbox does not know (anything outside `/signalbox/...`, for example
`/1/fader1` from TouchOSC or a hardware desk) is learned instead of a MIDI knob. From then on that address
moves the control: its first number is read as 0 to 1 across the control's range, and a button switches on
from 0.5. The menu then shows `osc /1/fader1` as what the control follows. An address nothing has learned
is ignored. Programs that are not sending real OSC can pass the same thing with
`mixer.oscControl {address, value}`, which answers whether the address was just learned or moved a control.

A learned address also hears back. When something else moves the control (the mouse, automation, undo,
another controller), Signalbox sends the same address with the control's place from 0 to 1 to every
controller that has sent it a fader or button, at the address and port the controller sent from, so a
touch-screen fader or a motor fader stays where the control really is. A controller's own moves are not
echoed back to it. Right after learning, the controller is told where the control stands.

Many controller apps listen on a port of their own (TouchOSC's "receive port") and send from another. Such
a controller says where it listens by sending `/signalbox/reply PORT` once (an integer; `0` goes back to
the port it sends from). Signalbox then answers that address on that port, and the app's log says so. The
app remembers it between runs (in `~/.signalbox/osc-controllers.json`), so the controller says it once;
`signalboxd` remembers when started with `--osc-state FILE`.

## Groups

A group has one of two modes, and can link what is inside it:

- **Sum** (the default): the children's audio runs through the group's own effects and fader, then on to
  the group's output.
- **VCA**: the group has no audio of its own. Its fader scales every child's level and its mute mutes them,
  while each child keeps its own fader; their audio goes on to wherever the group goes.
- **Link** (with either mode): moving one child's fader moves the others by the same number of dB, and mute
  and solo follow too.

Groups are media-agnostic. A group holding signal tracks (a rig of lights) gets an **Intensity** control
that scales every lane marked as a level (`"level": true`, such as a dimmer) toward its minimum, leaving
pan, tilt and colour alone; muting it sends the tracks' default values. A group can name a signal `port`
(`mixer.updateGroup`), used by signal tracks inside it that have none of their own.

Make groups with **+ Group**, from a strip's menu ("New group around this strip", "New VCA around this
strip"), or with `mixer.addGroup` (a new group goes where its members went, and they move into it). Move a
strip with its output, its menu, or `mixer.setOutput`. **Ungroup** (`mixer.removeGroup`) moves the children
to where the group went. A group cannot go into itself or into a group inside it.

**Duplicate group**, on a group row's menu in the arrange view (or `mixer.duplicateGroup`), makes a second
copy of the group with everything inside it: its tracks with their clips, sounds, settings, sends and
automation, and any groups nested in it. The copy goes where the original goes, names get the next free
number ("Drums 2"), and it is one step to undo. **Duplicate group without clips** (`clips: false`) gives
the same tracks, empty. The engine function is `Session::duplicateGroup`.

Projects from before nested groups open unchanged in sound: the master becomes Main, buses become groups in
Main, and VCA and link groups become VCA groups holding their old members.

## A first stereo picture

A sketch with every part in the middle sounds crowded. **Pan the tracks apart**, on a track header's menu,
places every track at once: drum tracks, the bass (a track named for one, or a MIDI track whose notes lie
low) and tracks named Kick, Snare, Lead, Vox, Vocal or Voice go to the middle, and the others go left and
right turn about, the first ones nearest the middle (with an odd number, the first stays in it). It is one undo step and a place to start from; move any
pan slider afterwards.

```js
await sb.tracks.spreadPans({});                                   // every track, outermost at 0.6
await sb.tracks.spreadPans({ tracks: ['keys', 'guitar'], width: 1 });   // two tracks hard left and right
```

`tracks.spreadPans {tracks?, width?}` returns the tracks whose pan changed; an empty list means they were
already there. It refuses (1004) when fewer than two tracks are left for the sides.

## A first balance

The same sketch has every fader where it started, so the pad is as loud as the drums. **Set rough levels by
part**, under Pan the tracks apart on a track header's menu, moves the faders by what each track is: drum
tracks stay at the front (0.8), the bass (a track named Bass or Sub, or a MIDI track whose notes lie low)
and the tune (a track named Lead, Vox, Vocal, Voice, Melody or Solo) sit just under them (0.7), and every
other track that has clips steps back (0.5). Tracks without clips and signal tracks are left alone. It is
one undo step. It goes by names and notes and does not listen to anything, so treat it as the place to
start mixing from; an export with Normalize ([Export](#export)) is still the way to check a level.

```js
const { tracks } = await sb.tracks.roughLevels({});   // [{ id, role: 'bass', gain: 0.7 }, ...]
await sb.tracks.roughLevels({ tracks: ['keys', 'pad'] });
```

`tracks.roughLevels {tracks?}` returns the tracks whose gain changed, each with its `role` (`drums`, `bass`,
`lead` or `support`); an empty list means they were already there. It refuses (1004) when fewer than two
tracks have clips.

### By ear

**Set levels by listening**, the next item on the same menu, aims at the same balance and gets there by
hearing the song. Signalbox renders it in the background, without a sound and faster than it plays, and
measures how loud each track is before its fader over the stretches where it plays. When the render ends
the faders move, in one undo step: a part ends up in front or further back by its role, as above, however
loud or quiet its instrument happens to be. The track that needs the most fader goes to 0.8 and the
others come down under it. Then it leaves room at the top: where the parts together would pass -1 dB at
their loudest moment, every fader comes down by the same amount, so the balance holds and the mix does
not clip. Muted tracks, tracks that never sound, signal tracks and tracks without clips
are left alone, and a solo does not get in the way. Listening to the same song again moves nothing.

A song with a long quiet intro tells less about the balance than its fullest section does. **Set levels by
listening to this section**, on a marker's menu, hears that section alone (to its end marker, the next
marker or the end of the song): it is quicker, and the tracks that play there are balanced as they sound
in it. A track with no clip in the section keeps its fader. Over the API it is the same call with the
marker: `sb.tracks.levelByListening({ marker: chorus.id })`.

```js
await sb.tracks.levelByListening({});                 // { running: true, ... } at once
let heard;
do { heard = await sb.tracks.listening({}); } while (!heard.finished);
console.log(heard.tracks);   // [{ id, role: 'lead', loudness: -31.2, gain: 0.8, changed: true }, ...]
```

`tracks.levelByListening {tracks?}` starts the listen and returns its state; `tracks.listening {}` gives
the progress and, once `finished`, every track that was heard with its `role`, its `loudness` in dB
before the fader, the `gain` its fader was put at and whether that `changed` it, plus `trim` (how many dB
every fader came down for headroom, 0 when there was room) and `peak` (the estimated loudest moment of the
mix at the new faders, in dB). `track.changed` is sent
for each fader that moves, and the event `tracks.listening` carries the same state when a listen starts
and when it ends, so a client that subscribes need not ask. It refuses (1004) when fewer than two tracks have clips and while an export or
another listen runs; a listen that hears fewer than two tracks ends with an `error` and moves nothing.
`project.finish {listen: true}` and `project.fromChart {listen: true}` end with this listen in place of
the rough levels.
For agents: use this one once the tracks have their instruments, and `tracks.roughLevels` when there is
nothing to hear yet.

## Meters and loudness

`mixer.meters` gives every strip's peak (held, falling 20 dB a second) and RMS (about 300 ms) per channel
in dBFS, and whether it clipped. Loudness is measured on the **mix outputs** (outputs 1-2 unless you
choose others under Groups > Mix outputs, or `mixer.setMixTarget`) and follows ITU-R BS.1770 / EBU R128: momentary (400 ms),
short-term (3 s) and gated integrated LUFS.

Every **sum group** has the same loudness meter on its own post-fader signal (what it sends on), so you
can see how loud the drums, the band or a stem is while the mix plays. VCA groups have no audio of their
own, so they have none. Each meter measures:

| Reading | What it is |
|---|---|
| Momentary, short-term | Loudness over the last 400 ms and 3 s, LUFS, and the highest of each since the reset |
| Integrated | Gated loudness since the reset (BS.1770-4), LUFS |
| Range (LRA) | Loudness range, EBU Tech 3342: the spread of short-term loudness, 10th to 95th percentile, LU |
| True peak | 4x oversampled below 96 kHz (2x below 192 kHz), dBTP: now (held, falling) and the highest |
| Sample peak | The highest sample, dBFS |
| Correlation | Over 400 ms: +1 the same on both sides, 0 unrelated, -1 opposite (trouble in mono) |
| Width | Share of the energy that is side rather than mid: 0 mono, 0.5 unrelated, 1 opposite |
| Balance | Left level minus right level, dB |

`mixer.loudness` reads one meter in full (`strip`: `"mix"`, the default, or a group id), and
`mixer.meters` adds a `loudness` object to each sum group's entry. `mixer.resetMeters` clears clip lights
and starts every loudness measurement again; with `strip` it starts only that one.

In the app, **View > Loudness** (Cmd-Shift-L) opens the full meter in the right rail: choose the mix or a
group, pick a target (streaming -14, Apple and podcasts -16, EBU R128 -23, ATSC -24, loud masters -9, or
none), and see momentary, short-term and true peak against it, the integrated loudness and range, phase
correlation, width and balance, and the last minute of short-term loudness. **Reset** starts that meter
again. A meter costs about 0.2 % of one core, run on the audio thread without allocating.

### Spectrum

Kind: core change (an addition to the Loudness view and one API method).

When the Loudness view is tall enough, its lower part shows the **spectrum** of the same signal: how much
of each pitch range is sounding now, from 20 Hz on the left to 20 kHz on the right (lines at 100 Hz, 1 kHz
and 10 kHz), with level in dBFS from 0 at the top to -90 at the bottom. Peaks fall back slowly so a short
hit can be read. Choose the mix or a sum group at the top of the view, as for loudness. The same menu
lists every track, marked "(spectrum)": a track has no loudness meter, so the spectrum fills the view. A
track's spectrum is taken after its effects and before its fader, so it stays put when you turn the track
down. It is there to
answer questions like where two instruments collide, how much sub a master carries, or where a ring sits.

`mixer.spectrum` reads the same picture: `strip` (`"mix"`, a sum group's id or a track's id) and `bands` (8 to 256,
default 64). It answers with the centre `frequencies` in Hz and the `levels` in dBFS, each band reading
the strongest frequency inside it over the last 4096 samples (85 ms at 48 kHz). A full-scale sine reads 0
and silence reads -120. Read it a few times a second to draw an analyzer of your own in an extension
panel or on a web page.

```sh
signalbox mixer spectrum                 # the mix, 64 bands
signalbox mixer spectrum --strip main --bands 12
```

The audio thread only keeps the newest samples; the transform runs when someone asks, so a spectrum that
nobody looks at costs a copy. Vca groups have no spectrum. Below about 60 Hz the bands are closer together than the transform can separate, so the low
end is a smooth curve and not separate peaks.

## Automation

Any strip (track or group) can have automation lanes. A lane moves one thing over time:

| target | what it moves | values |
| --- | --- | --- |
| `gain` | the fader | linear, 0 to 4 (1 is unity, 0.5 is about -6 dB) |
| `pan` | the pan | -1 left to 1 right |
| `mute` | mute | 0 or 1 (above 0.5 is muted) |
| `send:N` | send N's level (tracks) | 0 to 4 |
| `param:SLOT:ID` | a parameter of the instrument or effect in a slot | the parameter's own range |

Points are placed in **quarter notes on the strip's own clock**: a track's lane follows that track's clock,
so a fade on a 7/8 track at 90 BPM stays on its bars when you change the tempo. A group follows the clock
you give it (`mixer.updateBus` with `clock`). Between points the value ramps in a straight line; a point with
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

## Readouts

Some devices have values to look at as well as values to set. `mixer.readouts { strip, slot }` lists them
with what each reads now: `id`, `name`, `min`, `max`, `value` and a `unit` when there is one ("dB", "s").
The device card draws each as a bar and re-reads it about 15 times a second; a readout whose range ends at
zero (gain reduction, -40 to 0 dB) grows from the right, as a gain reduction meter does, and one that
runs the same distance either side of zero (cents) grows from the middle. A readout that says one of a
list of things (the Tuner's note) also has `text`, and the card shows that in place of a bar.

| Device | Readouts |
| --- | --- |
| Compressor | `gain reduction`, -40 to 0 dB |
| Looper | `position` (0 to 1 through the loop), `length` (seconds; 0 with no loop), `dub` ("-", "Can undo" or "Undone") |
| [Tuner](TUNER.md) | `note` (a name, in `text`), `cents` (-50 to 50), `frequency` (Hz) |
| Any Faust module | one for each `hbargraph` or `vbargraph`, by its label, with the unit from `[unit:...]` |
| A [rack](RACKS.md) | every readout of the devices inside it, in chain and device order, as `DEVICE.ID` (`d2.gain reduction`) and named "Compressor: Gain reduction" |

Readouts are not parameters: they cannot be set or automated, and reading them is not an edit. One can
be pinned to its strip as a meter (`mixer.pinControl` with the target `readout:SLOT:ID`; see
above, "Controls: what a strip shows"): the pin is saved with the project and follows the slot when slots move, and `mixer.controls`
then gives its value with the strip's other controls, in the readout's own unit. A device with none gives an empty list, and so do plugins (AU, VST3 and CLAP) for now.
For device authors: a processor returns its list from `Processor::readouts()` and each value from
`readout(index)`, which may be called on any thread while audio runs. `ReadoutInfo::names` gives the
texts for a readout of the list kind.

## Delay compensation

Some plugins (look-ahead limiters, linear-phase EQs) delay the audio they process and report how much.
Signalbox delays everything else by the same amount, so every track, send and group still lines up, and
every output pair lines up with the others (a click on outputs 3-4 stays in time with tracks on 1-2). It is
automatic. `mixer.get` reports the total in `latency` (samples), and each strip shows its
own delay in the mix view. Faust and built-in modules add none.

## Export

**File > Export Mix...** (or a marker's **Export this section...**, or `export.start`) renders the project offline (faster than real
time, in the background, while you keep working) to:

- the **mix**: what reaches the mix outputs, and/or
- **stems**: one file per track and per group, lined up sample for sample with the mix (a group that is the
  only thing reaching the mix outputs is the mix itself, so it gets no stem), and/or
- **groups**: chosen groups, one file each (the **Bounce** ticks in the export panel, or `groups` in `export.start`).

In the app, File > Export Mix opens the export panel: the format, **Stems**, **Only the loop** (or only the
section, from a marker), **Normalize**, **To streaming loudness** and a **Bounce** tick per sum group, then **Export...** asks for the
mix's file name; stems and bounced groups go in the same folder. The format starts at the default chosen in
**Settings > Audio & MIDI > Export format**; Stems, Normalize and To streaming loudness start as they were last time (kept in
`export.json` in Signalbox's app data folder). While an export runs, File > Export Mix cancels it.

Formats: WAV 16-bit (dithered), 24-bit, or 32-bit float; FLAC 16 (dithered) or 24-bit. By default it runs from
the start to the end of the last clip plus two seconds of tail; `startSeconds`, `endSeconds` and
`tailSeconds` change that. In the app, tick **Only the loop** to render just the stretch
between the loop's ends (it does not matter whether looping is on): one section of the song, or a loop to use
elsewhere. Progress arrives as `export.progress` events. Files are named after the project
(or `name`), and stems add the track or group name: `My song.wav`, `My song - Bass.wav`.

**Normalize** (the tick in the export panel, or `normalize` in
`export.start`, a peak in dBFS such as `-1`) turns the files up or down after rendering so that the mix peaks
at that level. The app uses -1 dBFS. One gain is measured on the mix and used for every file, so stems and
bounced groups still add up to the mix. The status line and `gainDb` in the export status say how much it
was. It is a plain level change measured on sample peaks: it does not limit or compress, and a silent mix is
left alone.

**To streaming loudness** (the tick under it, or `loudness` in `export.start`, a level in LUFS from -40 to
-5) sets the level by how loud the mix is over its whole length instead of by its highest sample. The mix is
measured the way streaming services measure it (integrated loudness, ITU-R BS.1770), and one gain brings it to
the target: -14 LUFS in the app, which is where most services play music; -16 suits a podcast and -23
broadcast. The gain stops where the mix's highest sample would pass -1 dBFS (or the `normalize` peak when
both are given), so a quiet song with sharp peaks can end up under the target: `lufs` in the export status
and the line in the log say where it landed, and `gainDb` what the change was. Like Normalize it is one plain
level change for every file. A limiter on the mix group is the way to get a song with high peaks louder.

Every export says how loud its mix came out: the log line in the app ends with the integrated loudness and
the peak ("-15.2 LUFS, peak -1.0 dBFS"), and the export status has them as `lufs` and `peakDb`. To ask
without writing a file, `export.measure {startSeconds?, endSeconds?, tailSeconds?}` renders the mix in the
background the same way, measures it and keeps nothing; poll `export.get` until it has finished and read the
two numbers there. That is the check for an agent to make before it calls a mix done.

## From the API

```js
const echo = await ms.mixer.addBus({ name: 'Echo' });
await ms.mixer.setBusSlot({ bus: echo.id, slot: 0, kind: 'faust', path: '/path/to/modules/effects/delay.dsp' });
await ms.mixer.setSend({ track: 't2', index: 0, bus: echo.id, level: 0.5 });
await ms.mixer.setAutomation({ strip: 't2', target: 'gain',
  points: [{ quarter: 0, value: 0 }, { quarter: 8, value: 1 }] });
await ms.mixer.addGroup({ name: 'Drums', members: ['t1', 't2'] });       // a sum group in Main
const click = await ms.mixer.addGroup({ name: 'Click', members: ['t3'] });
await ms.mixer.setOutput({ track: click.id, bus: 'out:3-4' });           // its own outputs
await ms.mixer.pinControl({ strip: 't2', control: { target: 'param:0:tone' } });
await ms.mixer.setControl({ strip: 't2', control: 'param:0:tone', value: 0.3 });
await ms.export.start({ folder: '/tmp/bounce', stems: true, format: 'flac24' });
```

The full list is in the API reference under `mixer.*` and `export.*`. Extensions need the `mixer` permission
for `mixer.*` and `export` for `export.*` (exports also need to run on the same computer).

## Not yet

Per-bus delay compensation display in the arrange view.
