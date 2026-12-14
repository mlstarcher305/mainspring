# Control surface

A web page for running Signalbox from a tablet or phone at a gig or a rehearsal: mix levels, mutes and
solos, the cue list with a Go button, looper modes, the transport and each clock's tempo. It is built on
the public API like any other client, so it is also a worked example of a mixing surface.

Kind: a view outside the app (a web page that calls the API). It adds nothing to the engine.

## Opening it

1. In Signalbox, open Settings > Remote control and allow other devices. The page then lists a
   "Control surface for a tablet" link.
2. On the tablet (same network), open that link. The phone remote page also has a "Control surface"
   link at the bottom.
3. Add it to the home screen to run it full screen. The token is remembered.

On the computer itself, `http://127.0.0.1:7400/surface/` works with no token.

## What is on it

| Part | What it does |
| --- | --- |
| Top bar | Play, Stop, Rec (records on armed tracks), Click (the metronome), the first clock's bar and beat, the time. |
| Mix | One column per track, then one per group. Drag up or down anywhere in the column to change the level, double-tap for 0 dB, or tap the number and type one (`-6`, `-inf`). M mutes, S solos. The meter shows the peak and outlines red after a clip. |
| Cues | The cue list. GO plays the next cue, as in the app; tapping a cue jumps to it with the launch quantize the project uses; Cancel drops a queued jump or a wait. |
| Loopers | Every [Looper](LOOPER.md) in the project with its four modes as large buttons, a bar that runs through the loop with the loop's length beside it, Reverse and Half speed switches, Undo last dub (which turns into "Put the dub back" after an undo) and Clear. |
| Tuner | Every [Tuner](TUNER.md) in the project: the note in large letters, a needle for the cents either side of the middle, the frequency, and a Mute button for tuning silently. The note turns green within 5 cents. |
| Clocks | Each clock's tempo, one BPM per tap. A clock with [chords](CHORDS.md) or a [key](KEYS.md) also shows the chord playing in large letters, the chord after it with the beats until it arrives, and the key in force. |

Levels are decibel numbers here too, from -60 (shown as -inf, silent) to +12 dB.

Several surfaces can be open at once (front of house and monitors, say). Each one follows changes made
on the others and in the app. A level you are holding stays under your finger until you let go.

## For makers and agents

The page is two files in `web/remote/surface/`: `index.html` (the page) and `surface.js` (what it reads
and sets, with no browser code in it). `surface.js` is the part to copy:

- `harmonyAt(clock, quarter)` gives the key, the chord playing and the next chord at a place on a clock.
- `readSurface(ms)` reads tracks, groups, transport, clocks, cues, loopers and tuners in one go.
- `readReadouts(ms, device)` reads what a looper or tuner shows now, by readout id; `undoLastDub(ms, looper,
  dub)` takes a looper's last dub out or puts it back, whichever side its control was left on;
  `setLooperPlayback(ms, looper, "reverse" | "half", on)` switches its direction or speed.
- `audioBlocks(ms, count)` waits until the engine has run that many more audio blocks. A device sees only
  the latest value of a control at each block, so use it between two changes to the same control when the
  device has to notice both.
- `setLevel(ms, strip, db)` and `setMuted(ms, strip, muted)` work on tracks and groups alike.
- `latestOnly(send)` is the pattern for anything dragged: one call in flight per control, and only the
  newest value waits.

Calls it uses: `tracks.list`, `tracks.get`, `tracks.update`, `mixer.get`, `mixer.updateGroup`,
`mixer.meters` (polled ten times a second while the Mix tab shows), `mixer.readouts` (the same while
the Loopers or Tuner tab shows), `mixer.parameters`,
`mixer.setParameter`, `cues.list`, `cues.go`, `cues.jump`, `cues.cancel`, `clocks.list`,
`clocks.setTempo`, `transport.*`. Events: `transport.changed`, `clocks.tick`, `track.changed`,
`tracks.changed`, `mixer.changed`, `slot.changed`, `cues.changed`, `cues.state`, `clocks.changed`,
`project.changed`.

Not there yet: pan and sends, console scene recall, per-user layouts, signal tracks (lights).

Tests: `tests/extensions/surface.test.mjs`.
