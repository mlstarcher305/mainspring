# Sync: Ableton Link, MIDI clock in and out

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
const s = await sb.sync.get();  // { midiClockOut, midiClockIn, link, linkAvailable, linkPeers, midiClockInBpm }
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
