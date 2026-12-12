# Looper

The Looper is a built-in audio effect for live looping. It records what passes through it into a loop,
plays the loop round and lets you layer more on top. It sits in an effect slot like any other effect, on
an audio track (loop a guitar or a voice), after an instrument (loop a synth) or on a group (loop
everything in it).

Kind: an audio effect built into the engine. It is real-time code, so it is not an extension.

## Adding one

- App: `+ effect` on a mixer strip or in Devices, then Looper. It is also in the Library under
  Effects > Built in.
- API: `slots.set { "track": "t1", "slot": 1, "kind": "builtin", "name": "looper" }`.
- Command line: `signalbox slots set t1 1 builtin --name looper`.

## Controls

Every control is a parameter, so each one can be automated, set through the API and tied to a
controller with MIDI learn (right-click the control). A foot switch on Mode is the usual setup.

| Control | Id | Values | What it does |
| --- | --- | --- | --- |
| Mode | `mode` | 0 Stop, 1 Rec, 2 Play, 3 Dub | Stop is silent and keeps the loop. Rec starts a new loop from what comes in. Play plays the loop round. Dub plays it and adds what comes in. Dub with no loop yet records. |
| Bars | `length` | 0 Free, then 1, 2, 4, 8, 16 bars | Free: the loop is as long as the recording. A number: the loop is that many bars of the track's clock, and recording wraps round inside it. |
| Sync | `sync` | 0 Off, 1 Bar | Bar: while the transport runs, a change of Mode waits for the next bar line of the track's clock, so a free loop comes out a whole number of bars long. With the transport stopped, changes happen at once. |
| Feedback | `feedback` | 0 to 1 | How much of the old loop stays on each round while in Dub. 1 keeps it all; lower lets old layers fade. |
| Loop level | `level` | -60 to 6 dB | How loud the loop plays. |
| Input | `input` | 0 Off, 1 On | Whether the live signal passes through. Turn it off when the looper sits on a send. |
| Clear | `clear` | 0 Keep, 1 Clear | Going to Clear throws the loop away. Set it back to Keep before clearing again. |
| Last dub | `undo` | 0 Keep, 1 Undo | Going to Undo takes out everything added since Dub was last switched on. Back to Keep puts it in again, until you dub something new. |
| Direction | `direction` | 0 Forward, 1 Reverse | Reverse plays the loop backwards from where it is. |
| Speed | `speed` | 0 Normal, 1 Half | Half plays the loop at half speed, an octave down and twice as long. |

**Backwards and half speed.** Direction and Speed take effect at once, in Play and in Dub, and can be
combined. A dub is written the way the loop is running: play over a reversed loop, switch back to
Forward, and what you added is the part that now sounds backwards; dub at half speed, go back to Normal,
and the new layer is an octave up and twice as fast. Recording the first pass is always forwards at
normal speed. The last dub can be undone whichever way it was made. With Sync on, a loop at half speed
still lasts a whole number of bars.

**Taking a dub back.** Each time you switch to Dub, the looper keeps the loop as it was. If the new layer
was a mistake, set Last dub to Undo (a second foot switch on it works well): the loop is back to how it
was before that dub, on the next block and without a gap. Undo goes back one dub. While you are still in
Dub, undoing drops the layer so far and what you play next is a new one. A new recording or Clear
forgets the kept loop.

The card also shows three readouts: **Position**, a bar that runs through the loop as it plays,
**Length**, the loop's length in seconds, and **Dub**, which says whether there is a last dub to undo.

A typical pass with Sync on and the transport playing: choose Rec during the bar before you start, play
for some bars, choose Dub or Play during your last bar. The loop closes on the bar line.

## What to know

- The loop plays whether or not the transport runs. Stop and locate leave it alone.
- The loop holds up to two minutes and lives in memory only. It is not saved with the project, and it
  is lost when the audio device's sample rate changes. To keep a loop, turn it into a clip (below).
- A loop made at one tempo does not follow later tempo changes.
- Each Looper sets aside room for two copies of a two-minute stereo loop (the loop and the one from
  before the last dub), about 90 MB at 48 kHz, whether or not it is used.
- The loop's ends fade for 3 ms so the loop point does not click.

## Keeping a loop

Open the Looper's menu on its device card and choose **Keep the loop as a clip**. The loop is written
to an audio file in the project's audio folder and placed as a clip at the bar the playhead is in: on
the looper's own track when that is an audio track, otherwise on a new audio track next to it. The clip
is as long as the loop and follows the tempo from then on. The looper keeps playing its loop, so set it
to Stop or Clear once the clip plays, or you hear both. It is one undo step, and it is not offered
while the first pass is still being recorded.

## For agents

Set parameters with the same calls as any device parameter (`mixer.setParameter`, see the API
reference). The parameter says what was asked for; with Sync on, the change takes effect at the next
bar line. `clips.fromLooper { track, slot, toTrack?, start? }` keeps the loop as an audio clip and
returns the clip, whose length tells you how long the loop is. Setting `undo` to 1 takes the last dub out and 0 puts it back; with nothing to undo it does
nothing. `mixer.readouts { strip, slot }` gives
`position` (0 to 1 through the loop), `length` (seconds, 0 while there is no loop) and `dub` (0 nothing to
undo, 1 a dub that can be undone, 2 one that was undone and can come back), without making a clip.
