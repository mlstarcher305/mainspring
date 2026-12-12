# Sync: Ableton Link, MIDI clock in and out, MIDI timecode in and out

Signalbox can line one of its clocks up with the outside world. Each kind of sync
picks a clock; the other clocks keep their own tempo, or link to that clock at a
ratio as usual. These are studio settings: they stay when you open another
project and are not saved in projects. The app keeps them in `~/.signalbox/sync.json`.

Open the **Sync** button in the toolbar.

## Ableton Link

**Sync > Ableton Link > Clock A** joins the Link session on your network.

- Alone on the network, the session takes clock A's tempo. With other apps
  already playing, clock A takes theirs.
- Tempo changes go both ways: change clock A's tempo here and the others follow.
- Phase is matched within clock A's bar (its meter is the Link quantum), so bar
  lines land together.
- Start and stop are shared. Press Play here and Link apps start; start
  another app and Signalbox starts.

Link shares one tempo for the whole session, so only one clock can follow it.

## MIDI clock in

**Sync > Follow MIDI clock in > Clock A** makes clock A follow MIDI clock arriving
on any MIDI input (all inputs are listened to; see Audio settings).

- Tempo comes from the tick spacing, averaged over a quarter note.
- Phase stays locked to the tick count: Signalbox bends its tempo by up to 5%
  to close any gap, so it does not drift.
- Start plays from the top, Stop pauses where it is, Continue picks up, and
  Song Position Pointer moves the playhead.
- The Sync menu shows the tempo it hears.

## MIDI clock out

**Sync > Send MIDI clock** has two parts: the clock to send, and the device to
send it to.

- 24 ticks per quarter note, each on the exact sample the clock puts it, sent
  ahead and time-stamped so the output's latency is taken into account.
- Play sends Song Position and Start (or Continue when not at the top). Stop
  sends Stop. A jump (locate, loop) sends Stop, the new position and Continue.
- Tempo changes and ramps on the clock are followed tick by tick.

## MIDI timecode out

**Sync > Send MIDI timecode** sends the timeline's position as MIDI timecode (MTC), so a lighting desk,
a video player or another DAW can chase Signalbox. Timecode is about seconds, so it follows the
transport and no clock in particular.

- Choose 24, 25 or 30 frames a second to turn it on. There is no drop-frame (29.97) rate yet.
- **Timeline starts at** sets the time of day at the start of the timeline: 00:00:00:00, 01:00:00:00
  (the usual choice for shows, so a pre-roll never goes below zero) or 10:00:00:00. The API takes any
  start under 24 hours.
- It goes to the same device as MIDI clock out; the submenu lists the devices too.
- While playing, a quarter-frame message goes out four times a frame, each on the sample it falls on.
  When playback starts, when the playhead jumps (locate, loop, cue) and when it is moved while
  stopped, a full-frame message says the new place at once, so receivers follow a locate without
  waiting for playback.
- It is left out of exports and bounces.

## MIDI timecode in

**Sync > Follow MIDI timecode in > Follow with the transport** makes Signalbox chase timecode arriving
on any MIDI input, so a lighting desk, a video player or another DAW can run the show and Signalbox
plays along.

- When timecode starts running, Signalbox plays from the sender's place. It needs one whole timecode
  first, which takes two frames (about 80 ms).
- While both play, Signalbox leaves its own playback alone as long as it is within two frames of the
  sender. Further away than that (the sender jumped, or the two have drifted over a long run) it jumps
  to the sender's place.
- When the timecode stops, Signalbox pauses within a tenth of a second. A full-frame message (the
  sender was moved while stopped) moves the playhead there.
- **Timeline starts at** is the same setting as for sending: the time of day at the start of the
  timeline. Timecode from before that is ignored.
- 24, 25, 30 and 29.97 drop-frame timecode are all read; the rate comes with the timecode.
- The Sync menu shows the timecode arriving and its rate.
- With MIDI clock in on as well, timecode decides where the playhead is and whether it plays, and MIDI
  clock only sets the tempo of its clock.

Pressing Stop here while timecode keeps running does not hold: Signalbox starts again with the next
timecode. Turn following off to work on your own. Over the API this is `sync.set` with
`timecodeIn: true`; `sync.get` reports `timecodeInHeard` and `timecodeInFps`.

## Timecode as audio (LTC)

Some lighting desks, video players and recorders take timecode as an audio signal on a cable instead of
MIDI. **Timecode (LTC)** is a built-in effect that makes that signal:

1. Add an audio track, and in its effects choose **Built in > Timecode (LTC)**.
2. Route the track (or a group holding only it) to the output the timecode cable is on, away from the
   speakers: it is a loud buzz.
3. Set **Frames** (24, 25 or 30), **Starts at** (00h, 01h or 10h: the time of day at the start of the
   timeline) and **Level** (-12 dB to start with; readers like a strong signal).

While the transport plays it sends the timeline's time, each frame starting on the exact sample the
timeline reaches it, and it follows jumps and loops. Stopped, it is silent, which readers take as
"stopped". Over the API it is a slot like any other: `slots.set` with `kind: "builtin"`,
`name: "ltc"`. There is no drop-frame rate when sending.

### Following LTC

Signalbox also follows LTC that arrives on an input of the audio interface, from a tape machine, a
video deck, a lighting desk or another computer: **Sync > Follow timecode on an audio input (LTC)** and
pick the input the cable is on. **Timeline starts at** in the same menu says which time of day is the
start of the timeline (it is shared with MIDI timecode).

It behaves like MIDI timecode in. The transport starts once two frames in a row agree (about a tenth of
a second), on the sample the timecode says; it jumps when it is more than two frames away, and pauses
when the timecode has been silent for a tenth of a second. The rate is read from the signal: 24, 25,
30 and 29.97 drop frame all work, at any level from a few millivolts up and either polarity. Timecode
running backwards or far off speed (shuttling tape) is ignored until it plays normally again. As with
MIDI timecode, it jumps into place instead of bending its speed to a drifting sender, so both ends
should run from the same word clock for long takes. While it is on, MIDI clock in only sets the tempo.

No track is needed for this and the input does not have to be record-armed. Over the API:
`sync.set { ltcInput: 2 }` (0 turns it off); `sync.get` reports `timecodeInHeard` and `timecodeInFps`
for whichever timecode is followed.

## MIDI out per track

Any track can send the MIDI it plays to an outside synth or drum machine: `tracks.setMidiOutput` with a
device name (as the app lists MIDI outputs) and an optional channel (1-16 forces it, 0 keeps the clip's
channels). `device: null` stops it. Notes still go to the track's own instrument too, so leave the
instrument slot empty for a track that only drives hardware. Changing or clearing the output sends
note-offs for notes it was holding, so nothing hangs. The engine timestamps each message with its sample
in the block; the app opens the named devices and sends them.

```js
await sb.tracks.setMidiOutput({ track: "bells", device: "IAC Driver Bus 1", channel: 2 });
```

## From the API

`sync.get` and `sync.set` (permission `clocks`):

```js
await sb.sync.set({ midiClockOut: "A", link: "" });
const s = await sb.sync.get();  // { midiClockOut, midiClockIn, link, linkAvailable, linkPeers, midiClockInBpm,
                                //   timecodeFps, timecodeOffsetSeconds, timecodeIn, ltcInput,
                                //   timecodeInHeard, timecodeInFps }
await sb.sync.set({ timecodeFps: 25, timecodeOffsetSeconds: 3600 });  // MTC at 25 fps from 01:00:00:00
```

The headless `signalboxd` has no Link (`linkAvailable` is false) and no MIDI
devices, but its settings work the same way.

## Try it

1. Open Ableton Live (or any Link app, such as a phone metronome) on the same
   network. In Signalbox choose Sync > Ableton Link > Clock A.
2. Press Play in either app: both start together and their bar lines match.
3. Change the tempo in Live: clock A follows within a beat.
4. For MIDI clock out, choose Sync > Send MIDI clock > Clock A and a device
   (a drum machine, or the IAC Driver into another app). Press Play: the
   device starts in time.
