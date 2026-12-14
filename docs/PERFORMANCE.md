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

## The cue list

A cue list plays a song (or a whole show on one timeline) as a series of sections, in any order, with a
decision at the end of each. Every cue starts at a marker and runs to the marker's end marker when it has one
([TIME-EDITS.md](TIME-EDITS.md)), else to the next marker in time, or to a marker you choose. When the playhead reaches a cue's end, its **follow action** decides what happens.

**Markers and cues are one thing.** Adding a marker anywhere (double-click the markers lane, right-click the
ruler or a lane and choose Add marker here, `markers.add`, a song form) adds its cue to the list, after the cue
of the marker before it in time. Removing a marker removes its cues, and removing a marker's only cue from the
list removes the marker. A marker can have more cues than one: those are repeats, to play its section again
somewhere else in the list. To leave a section out of tonight's show without deleting it, **skip** its cue:
it stays in the list, dimmed, and Go and follow actions pass over it. Projects saved before this get a cue for
every marker that had none when they open.

| Follow | At the end of the cue |
| --- | --- |
| **Next** | Plays the next cue in the list. When that cue starts right where this one ends, playback just carries on; otherwise it jumps there on the exact sample, with no gap. |
| **Stop** | Stops, parked at the start of the next cue. **Go** plays it. |
| **Wait** | Stops like Stop, then plays the next cue by itself after the cue's wait (in seconds). |
| **Loop** | Plays the cue again, and again, until **Go** (a vamp). Go then lets it finish the pass and go on. |
| **Loop bars** | Plays the cue up to the end of its bar *to*, then repeats bars *from* to *to* until **Go** (a vamp on its ending). Bars count from 1, the bar the marker is in, on the first clock; the app suggests the cue's last bar. Go lets the pass finish, then goes on. The API calls it `follow: "loop"` with `loopFrom` and `loopTo`. |

The last cue in the list stops at its end (unless nothing comes after it, in which case it plays on). Because
cues are stretches of the timeline, they drive everything on it: audio, MIDI, and signal tracks for lights and
other gear.

**Go** is the one button a show needs. Stopped, it plays the cue that is ready (the first one, or the one a
Stop parked at). During a wait, it plays at once. While playing, it queues the next cue for the end of the
current one, which also ends a loop or skips a Stop. Stopping during a wait only cancels the wait.

**Jumps** go to any cue: **now**, at the **next bar** of the first clock, or at the **end** of the cue
playing. A queued jump shows in the list and on the stage view until it happens; Cancel (or Escape in the
cue list) drops it. Jumps work while stopped too: they go there at once, and either play or stand ready.

The engine follows the list itself, in the audio thread, so cue ends, jumps at a bar, loops and the start
after a wait land on the sample whatever the computer is doing. Moving a marker moves the cues that use it.

### In the app

**View > Cues** (Q) opens the cue list in the right rail:

- **GO** (or the G key anywhere, Return in the cue list) and **Stop**; **Cancel** appears while a jump is
  queued or a wait counts down.
- Above the list: the cue now, the time left in it, a progress bar, and what comes next.
- **+ Cue** adds a new cue (a marker) at the playhead, plays a section again (a repeat), or puts the list
  back in timeline order (one cue per marker; repeats go).
- Click a cue to make it next: stopped, the playhead goes to its marker and **Go** plays from there;
  playing, it is queued for the end of the cue playing. Double-click a cue to jump there and play now.
- Each row shows its number and name, and under them **Then:** with a drop-down for its follow action
  (Play next, Stop, Wait N seconds, Loop the cue, Loop bars). Drag a row to reorder.
  Right-click for jumps at the next bar or at the end of the cue, "stand ready here", Skip, Rename (renames
  the marker), where it ends, and removing it.
- In the markers lane, a marker whose cue does something other than go on shows a tag (Stop, Wait, Loop,
  Skip), and its right-click menu has **When this cue ends**.
- While show-safe is on, the list can't be edited, but Go, Stop and jumps stay live.

**View > Stage View** opens the same state in big type for a second screen or across the room: the cue
now (or NEXT IN with a wait counting down), the time left, a progress bar, what happens at its end, and a
big GO button.

### From the API, OSC and other devices

`cues.list`, `cues.add` (a repeat), `cues.update` (including `skip`), `cues.move`, `cues.remove` and
`cues.fromMarkers` (back to timeline order) edit the list
(refused in show-safe mode); `cues.go`, `cues.jump {cue, when, play}`, `cues.cancel` and `cues.get` run it.
Events: `cues.changed` when the list changes, `cues.state` when the current cue, a queued jump or a wait
changes. Over OSC (UDP 7401) a foot switch, a MIDI-to-OSC bridge or a console can send:

```
/signalbox/cues/go
/signalbox/cues/jump  q3 bar
/signalbox/cues/cancel
```

```js
await sb.markers.add({ seconds: 0, name: "Verse" });   // its cue joins the list
await sb.cues.update({ id: "q2", follow: "loop" });      // vamp the chorus until Go
await sb.cues.update({ id: "q3", follow: "wait", wait: 4 });
await sb.cues.go();
sb.on("cues.state", (s) => console.log(s.current, s.queued, s.waitLeft));
```

An extension can react to `cues.state` to fire lighting looks, video or anything else as each cue starts.

## Launch quantize

With launch quantize on, changes made while playing wait for the next beat or bar line, so the music stays
in time (Ableton calls this global quantization). Pick it with the **Q** button in the toolbar, or
`transport.setQuantize`: off, a 1/4 note, a 1/2 note, or 1, 2, 4 or 8 bars. It is saved with the project.

- **A click in the ruler** (any locate) waits for the next line, then jumps. The place it jumps to is pulled
  back to the start of its own bar (or note, or group of bars), so you land on a downbeat: with 1 bar, clicking
  anywhere in bar 9 while bar 4 plays comes in at the top of bar 9 when bar 4 ends.
- **Stop** waits for the next line. Press it again to stop at once.
- **Cue jumps "now"** wait for the next line too.
- Playing from stopped starts at once.
- The ruler shows what is waiting: a dashed orange line with a flag where a jump will land and "jump in 1.6 s",
  and a thin line where it happens (or "stop in ..."). `transport.get` and `transport.changed` carry it as
  `pending`. Cancel in the cue list (or `cues.cancel`) drops it.

The grid is the **first clock's** (the top clock row). Other clocks keep their own tempo; after the jump
every clock is placed where it belongs at the new position, as with any locate. When a vamp or the loop
would come round before the next grid line (a 4-bar grid over a 1-bar vamp), the end of the vamp or loop
pass counts as the line, since the timeline never reaches the grid line from inside it.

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
- The pencil on a song opens its show settings:
  - **Notes for the stage**: shown large under the song's name while it is up (a capo, a count-in, a lyric cue).
  - **Length**: where the song ends, as `3:45`. Left empty, a marker called `End` in the project says
    where it ends. With either, the panel shows time gone and time left, and the header shows how long
    the rest of the set runs.
  - **When it ends**: stop and wait (the default), open the next song, or play the next song straight
    on. The ending needs a length or an `End` marker; the transport stops there.
  - **Skip tonight**: the song stays in the list, struck through, and Next and Previous pass over it.
- The setlist is kept in `~/.signalbox/setlist.json`. A song there looks like
  `{"path": "...", "title": "Opener", "notes": "Capo 2", "length": 215, "then": "play", "skip": true}`;
  everything after the title is optional, and `then` is `"next"` or `"play"`.

For agents and other panels: post `{ "cmd": "edit", "index": 0, "changes": { "notes": "...", "length":
215, "then": "play", "skip": false } }` on the bus topic `org.signalbox.setlist`. The state the process
posts carries `ends` (seconds, or null) and `position` for the song that is open.

The panel talks to the extension's process over the message bus, because only
a program on the Signalbox computer may open files. A phone panel therefore
works as long as the extension is running.

## Done test (M10)

Play a three-song set from the Setlist panel with show-safe on, changing
songs with the pedal or the Next button, and listen for dropouts. The
automated part (`extensions/setlist/setlist.test.mjs`) opens three songs in
order, checks the second came from the preload, and checks show-safe
refuses an edit.
