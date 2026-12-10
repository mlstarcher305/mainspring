# Performance mode (M10)

Playing a set live needs three things the studio does not: the next song
ready before you need it, nothing changing by accident, and controls you
can hit from across the stage. Signalbox gives the first two in the core and
the third in the **Setlist** extension (`extensions/setlist`).

## Preloading the next song

`project.preload {path}` reads a project while the current one keeps
playing: the project file, every audio clip, and every Faust module and
plugin (those load in the background on the same worker as usual). When
`project.open` is then called with the same path, nothing is read from disk
and the slots are installed from the preload, so the change is immediate.

- One project is preloaded at a time. Preloading another replaces it;
  opening a different project drops it.
- If the project file changes after the preload, `project.open` reads it
  again (the preload is only used when the file is unchanged).
- `show.get` and the `show.changed` event report progress:
  `preload: {path, ready, slots, slotsReady, audioFiles, errors}`.
- Plugins whose loader must run on the app's main thread (some Audio Units)
  load during the `project.preload` call itself, not in the background.
- Audio read for a preload that is never opened is released at the next
  open or preload.

## Show-safe

`show.set {safe: true}` locks the project's structure. While it is on, the
API refuses these with error 1010, and the app keeps its editors read-only:

- tracks: add, remove, move, inputs; slots; every clip edit
- clocks: add, meter, link, unlink; signal lanes
- mixer: buses, bus slots, slot order, outputs, automation lanes, pinned and
  declared controls, groups, MIDI learn
- new project, extension install/uninstall/enable, export

Still allowed: play, stop, locate, loop, tempo, mute, solo, faders, sends,
parameters and strip controls, slot bypass and mix, group levels, meters, recording, saving, and `project.open`/`project.preload` (so a
setlist can change songs). Methods that are locked say "refused in show-safe
mode" in the [API reference](api/reference.md). Show-safe is not saved in the
project; it lasts until it is turned off or Signalbox quits.

### In the app

The **Show** button in the toolbar turns show-safe on and off (so does
`show.set` from the API, and the button follows it). While it is on, the
button reads **SHOW** and the window gets a frame in the theme's `show`
colour. What stays live: play, stop, record, loop, tempo, every fader, pan,
mute, solo, knob and effect on/off or wet/dry, and opening projects. What is
locked:

- New Project, undo, redo and adding tracks (the toolbar's + and the Track menu; Cmd-Z does nothing);
- in the tracks: moving, trimming, deleting or editing clips (clicking only
  selects), a track's clock, input, instrument, name and removal;
- clock meters, links and tempo changes (the BPM itself stays live);
- the piano roll and audio editor (an open one closes);
- in the mix view: + Bus, + Group, Export, routing, sends, slots, the strip
  name menu, MIDI learn and pins;
- in Devices: loading, clearing and reordering devices, MIDI learn and pins.

## CPU load and dropouts

`performance.get` (or `signalbox performance get`) says how hard the audio callback is working, so you can
find what is heavy before it clicks in front of an audience:

- `load` and `peakLoad`: the share of each block's time the callback used, smoothed and worst since the
  last reset. 1 means all of it; above 1 the audio can't keep up.
- `lateBlocks`: callbacks that took longer than the audio they made. Each one can be heard as a click.
- `dropouts`: the audio device's own dropout count (-1 when the device doesn't report one).
- `tracks`: each track's own work (clips, instrument and inserts), heaviest first, so a heavy plugin or
  Faust module shows up by name of its track.

`performance.reset` starts the peaks and counts again, for example at the top of a soundcheck. The
`performance.dropout` event comes at most once a second while callbacks run late or the device drops out,
so an extension or agent can warn you without polling.

## Freezing and bouncing tracks

A track whose instrument or effects cost a lot of CPU can be **frozen**: Signalbox renders it offline,
faster than real time and without touching the live engine, from its start to `tail` seconds (default 2)
past its last clip, before its fader and pan. From then on the track plays that render, and its instrument,
inserts and inputs stop running. They stay loaded, so unfreezing is instant, and the fader, pan, sends and
routing keep working on the frozen sound. Edits to a frozen track's clips or slots are kept, and its
`freeze.stale` flag says that the render no longer matches them; freeze it again to hear them.

**Bounce in place** renders the same way, then puts the render on a new audio track right after the source,
with the same fader, pan and output, and mutes the source. A frozen track hears no input, so it cannot be armed for recording. Both are one undo step, and renders are written
to the project's `audio` folder (a scratch folder until the project is saved).

```js
await sb.tracks.freeze({ track: "pads", tail: 4 });   // returns at once
// watch track.changed: freeze.rendering goes 0..1, then freeze.frozen is true
await sb.tracks.unfreeze({ track: "pads" });          // also stops a render in progress
await sb.tracks.bounce({ track: "pads" });
```

Signal tracks make no audio, so they cannot be frozen. A track that only drones (no clips) takes
`seconds` for the length to render.

## The Setlist extension

Install it like any extension (`node tools/signalbox-ext.mjs install
extensions/setlist`) and open its panel: **Settings > Extensions** > Setlist > Panel, or
`/extensions/org.signalbox.setlist/` on a phone or tablet through the pairing
link.

- Add songs by their project folder on the Signalbox computer; reorder and
  remove them (hidden while show-safe is on).
- Tap a song to open it. The one after it starts preloading straight away and
  shows **ready** once everything has loaded.
- **Next song** stops the transport (unless `stopBeforeChange` is false in
  its config.json), opens the next song and preloads the one after.
- Keys: Space plays and stops, Right arrow or Page Down goes to the next song
  (what most Bluetooth page-turner pedals send), Left arrow or Page Up goes back.
- The setlist is kept in `~/.signalbox/setlist.json`.

The panel talks to the extension's process over the message bus, because only
a program on the Signalbox computer may open files. A phone panel therefore
works as long as the extension is running.

## Done test (M10)

Play a three-song set from the Setlist panel with show-safe on, changing
songs with the pedal or the Next button, and listen for dropouts. The
automated part (`extensions/setlist/setlist.test.mjs`) opens three songs in
order, checks the second came from the preload, and checks show-safe
refuses an edit.
