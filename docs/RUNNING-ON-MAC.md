# Running Signalbox on your Mac

This build covers milestones M0 to M4. Since M4 it opens as a small recorder: you add your own tracks, record
audio and MIDI, arrange clips and save projects. Each section below is one milestone's demo. If something sounds
or feels wrong, note it down; that counts as a failed milestone whatever the automated tests say.

Keys: **space** plays and stops, **R** records, **Cmd-S** saves, **Delete** removes the selected clip.

## 1. Get the build

1. Open the [Actions tab](https://github.com/mlstarcher305/signalbox/actions/workflows/ci.yml) and click the
   newest green run on `main` (or on the pull request you are testing).
2. Scroll to **Artifacts** at the bottom and download **Signalbox-macOS**. Unzip it. You get a `Signalbox`
   folder with the app, a test plugin in two formats, and an `examples` folder.
3. The app is not signed with an Apple developer account, so macOS blocks it the first time. Double-click
   `Signalbox.app`, dismiss the warning, then open **System Settings > Privacy & Security**, scroll down and
   click **Open Anyway**. You only do this once per download. (Terminal alternative:
   `xattr -dr com.apple.quarantine ~/Downloads/Signalbox`.)

The build runs on Apple Silicon and Intel Macs with macOS 12 or newer.

## Finding your way around

The toolbar keeps what you use while playing: **+** (add a track or clock), undo and redo, the transport
(stop, play, record, loop), the play position, **Sync**, then on the right **Show** (show-safe), the **Mix**
and **Devices** views, the **Log** and **Settings**. Hover any icon for what it does. Everything else is in
the menu bar (File, Edit, Track, Transport, View) and in **Settings** (Cmd-comma): Audio & MIDI, Plugins,
Extensions, Appearance (themes) and Remote control (your phone).

| Keys | Does |
| --- | --- |
| Space | Play / stop |
| R | Record on armed tracks |
| Cmd-L | Loop on or off; with a range dragged across the lanes, loop that range |
| M / D | Mix view / Devices view under the tracks |
| Cmd-Alt-L | The log, in a floating panel (drag it by its title, resize from the corner) |
| Cmd-comma | Settings |
| Cmd-T / Shift-Cmd-T | New audio track / new MIDI track |
| Cmd-Z / Shift-Cmd-Z | Undo / redo |

**Loops.** Drag in the top half of the ruler (the strip with bar numbers) to set a loop; it snaps to the beats
of the selected track's clock (hold Alt to place it freely). Drag its edges to change it, drag its middle to
move it, click it to switch it on or off. Or drag across empty lanes to select a range and press Cmd-L.

**Tempo.** Drag a clock's BPM up or down: it moves in whole BPM. Hold Cmd while dragging for hundredths.
Double-click it to type a value.

The log is hidden at first. The toolbar shows each new message for a few seconds, and the log button gets a
red dot when something went wrong; click it (or the message) to open the log.

## 2. M0: sound comes out

1. Open **Settings** (Cmd-comma) > **Audio & MIDI** and pick your audio interface as the output.
2. Tick **Play a test tone**. You should hear a steady 440 Hz tone. Untick it.

## 3. M1: two clocks

Choose **File > Open Demo: Two Clocks**. It opens a scene with **clock A** at 120 BPM in 4/4 and **clock B** at 90 BPM in
7/8. A's tracks (a click and a bass line) sit to the left, B's (a click and an arpeggio) to the right. Each
track's lane draws its own clock's bar lines, so you can see the two grids drift apart and meet again.

1. Press **Play**. You hear two independent grooves. Their bar lines (the higher clicks) meet every 14 seconds.
2. Change A's tempo by dragging its BPM. Only A changes.
3. Set B's link menu to **linked to A** with ratio **3:4**. On A's next bar line, B jumps to the start of its
   own bar and from then on runs at exactly three quarters of A's tempo (90 BPM when A is at 120). Now move A's
   tempo: B follows it. Try **3:2** for B at one and a half times A.
4. Change a meter (for example B to 5/8) and listen to the click pattern change.
5. **Soak test (the M1 done test on real hardware):** set your interface's buffer size to what you normally
   record with, press Play and leave it for an hour. Hover the CPU readout in the toolbar: it counts
   **dropouts** (reported by macOS) and **late buffers** (our own audio code taking longer than the buffer
   allows). Both should stay at 0. A line is written every minute to the session log; its path is the first
   line of the log (View > Log) when the app starts (normally
   `~/Library/Logs/Signalbox/`).

## 4. M2: plugins follow their own track's tempo

1. Open **Settings > Plugins** and click **Scan for plugins**. Plugins are opened in a separate helper
   process, so a plugin that crashes is blocked instead of taking Signalbox down. The page shows progress,
   lists what was found and names anything blocked. The test
   plugin in the download folder is found automatically because it sits next to the app; your installed
   plugins are scanned too. With a large collection the first scan takes a few minutes; after that only new or
   changed plugins are scanned.
2. In the two-clocks demo, on **A-click** choose **FX > Slot 1 > AU, VST3 and CLAP > Signalbox Sync Delay**. Do
   the same on **B-click**.
3. The echoes land an eighth note after each click, at each track's own tempo (120 BPM on A, 90 BPM on B).
   Click **Edit** on the track to open the plugin and raise its mix to hear the echoes clearly.
4. Try one of your own tempo-synced effects (a synced delay, a tremolo or filter LFO) on a B track and change
   B's tempo or link. Instrument plugins replace a MIDI track's sound: pick them with the track's instrument
   button (it says **synth** at first) under **AU, VST3 and CLAP**.
5. Crash-safe plugins: in the same menu, **Run in its own process (crash-safe)** moves a loaded plugin into a
   helper process, keeping its settings. If it crashes there, only that slot stops (an effect passes audio
   through, an instrument goes quiet) and the rest keeps playing; choose the plugin again to restart it. A
   block the plugin answers too late is skipped instead of holding up every track. Its editor opens as the
   helper's own window. From code: `slots.set` with `"sandbox": true`.

## 5. M3: live-coded audio with Faust

[Faust](https://faust.grame.fr) is a small language for writing audio effects and instruments.

1. In the two-clocks demo, on **A-bass** choose **FX > Slot 2 > Faust file...** and pick
   `examples/faust/lowpass.dsp`.
2. Open the same file in a text editor (TextEdit in plain text mode, or VS Code). Change `cutoff = 800;` to
   `300`, save, and listen: the bass gets darker within about half a second, without stopping or clicking.
   Change it to `3000` and save again.
3. Try `wobble.dsp` (a tremolo) and `drone.dsp` (a sound source rather than an effect).
4. Load `broken.dsp`: the log shows the compiler error and the previous module keeps playing. Fix the typo it
   describes, save, and it goes live.
5. Load `too-slow.dsp`: it is deliberately far too heavy. The track's lane says it was bypassed, and the
   music keeps playing.

## 6. M4: a recorder

**New** gives you an empty project with one clock, an audio track and a MIDI track.

1. **Audio settings**: pick your interface for input and output and turn on the inputs you use. (macOS asks
   once for permission to use the microphone; say yes, or recording stays silent.) The log line that starts
   with "Audio:" shows how much latency Signalbox takes off recordings.
2. **Record audio.** On **Audio 1** choose the input your mic or instrument is on (**In 1**, or **In 1+2** for
   stereo). Click **R** to arm it: with **Hear: auto** you now hear the input. Press **Record** (or R), play
   for a bit, press **Stop**. A green clip with the waveform appears where you played. Stop takes you back to
   where you started; press Play to hear it.
3. **Timing check.** **+ > Click track** adds a metronome on clock A. Play along with it (clap, or tap
   your instrument) while recording on Audio 1, then mute the click and play it back: your hits should sit on
   the beat lines. If everything is consistently early or late, tell me roughly how much.
4. **Record MIDI.** Plug in a MIDI keyboard before starting Signalbox (it listens to every MIDI input). On
   **MIDI 1** (input **MIDI: all devices**), arm and play: you hear the synth. Record, and a blue clip with your
   notes appears, placed on that track's own clock.
5. **Tracks on different clocks.** **+ > New clock** makes clock B. Set its tempo and meter in its strip,
   add a MIDI track and pick **B** in its clock menu. Its lane shows B's bar lines. Record on it while A's
   tracks play.
6. **Arrange.** Drag clips along their lane (they snap to the track's beats; hold Alt to move freely).
   Right-click a clip to delete it. Click a lane or the ruler to move the playhead. Drag in the ruler to set a
   loop range and press **Loop**. Cmd-scroll, Option-scroll, a pinch, or the wheel over the ruler zooms around the pointer (see [ZOOM.md](ZOOM.md)).
7. **Save and open.** **Save** asks for a name and makes a `Name.signalbox` folder in `Music/Signalbox`
   with `project.json` and an `audio` folder holding every recording. Quit, start again, **Open...** that
   folder: everything comes back, including Faust files and plugins in slots. Closing with unsaved changes asks
   first. See [project-format.md](project-format.md) for what is inside.

Recording with the loop on records one take per pass (see
[Takes and comping](TRACK-KINDS.md#takes-and-comping)). Audio files at a different sample rate from your
interface play at their own pitch and length (read at the ratio of the rates). Undo, note editing, clip editing and
tempo changes came in M7, below.

## 7. Starter instruments and effects

The `modules` folder in the download has a synth, a sampler, an EQ, a compressor, a tempo-synced delay and a
reverb, written in Faust. Load an effect with **FX > Slot N > Faust file...**. Load the synth or sampler with a MIDI track's instrument button > **Faust file...** (or any FX slot: an instrument always goes to the instrument slot), arm the track and play your MIDI keyboard. `modules/README.md` (also
[faust-modules.md](faust-modules.md)) lists each one's parameters and what to try first, and
`modules/renders` has a short recording of each.

## 8. M7: arrange and edit

1. **Undo.** Everything you change in a project can be undone with **Undo** or Cmd-Z, and redone with
   Shift-Cmd-Z: moves, trims, notes, tempo, tracks added or deleted, recordings. A whole drag is one step.
2. **Notes.** Double-click a MIDI clip (or right-click > **Edit notes...**). The piano roll opens under the
   tracks. Double-click to add a note, double-click a note to delete it, drag to move it, drag its right end
   to make it longer, drag on empty space to select several, drag in the velocity strip at the bottom to make
   notes louder or softer. **Grid** sets the step; hold Alt to place off the grid. Arrow keys move the
   selection (Shift-Up/Down: an octave), Cmd-D repeats it after itself, Delete removes it. Play while you edit:
   the red line shows where the clip is.
3. **Clips.** Select a clip and drag either end to trim it (the music stays where it is in time). Cmd-E splits
   the selected clip at the playhead; Cmd-D puts a copy right after it. Right-click for **Loop its first bar**
   (MIDI): the first bar repeats for as long as you drag the clip out. On an audio clip, drag the dots at its
   top corners for fades.
4. **Audio that follows the tempo.** Record something along with the click (or drag an audio clip in from a
   project), then right-click it > **Follow the track's tempo**. Now change the clock's tempo: the clip gets
   longer or shorter and stays on the beat, at the same pitch. If the audio was played at another tempo, set it
   with **Source tempo...**. A tempo-following clip can loop too.
5. **Tempo and meter changes.** In a clock's strip, click **Changes...**. **+ Tempo change** adds a new tempo
   four bars after the last; click a number to type a bar, beat or BPM. Tick **ramp** on a point to glide from
   it to the next one (an accelerando). **+ Meter change** starts a new meter at a bar (try 7/8). The lanes on
   that clock redraw their bars, and the click track follows. Try it with two clocks: one speeding up while
   the other holds steady.

## 9. Mix view, devices, themes and the deeper piano roll

1. **Mix view.** Press **M** (or the **Mix** tab under the tracks). Each strip shows its clock colour, its
   slots, **Sends**, knobs, a fader with a peak/RMS meter, mute/solo and its output. VCAs and Master stay on
   the right; the master's loudness (LUFS) is in the header, click it to reset. Drag the tab bar to make the
   dock taller.
2. **Groups.** Click a strip's name > **Groups > New VCA with this strip**, then add more strips from their
   own name menus. Move the VCA fader: the members follow while their own faders stay put. Try a **link**
   group too: moving one fader moves the others by the same amount.
3. **MIDI learn.** Right-click any fader, knob or button > **MIDI learn**, then move a knob on your MIDI
   controller. It now moves that control.
4. **Devices.** Press **D** (or a track's **FX** button). Every effect has a card with on/off, a **Mix**
   knob (wet/dry) and a knob for each of its parameters: load `modules/effects/delay.dsp` and its panel
   appears without any UI code. Drag a card by its name onto another slot to reorder the chain.
5. **Piano roll.** In the lane at the bottom, pick **Mod wheel** or **Pitch bend** and drag to draw
   (right-drag erases). Choose a scale (for example C Major): rows outside it are shaded and new notes land on
   it. **Tools** has quantize, humanize, legato, fit to scale, chords, strum and glide. Notes from the track's other clips
   show faintly; double-click one to edit that clip.
6. **Themes.** **Settings > Appearance** switches between Dark, Light and Flare; **New theme from this one...**
   copies the current one into `~/.signalbox/themes`, and saving the file there restyles the app live.

## 10. The audio editor

1. Record something, or drag in a drum loop, then **double-click the audio clip** (or right-click it >
   **Edit audio...**). The editor opens under the tracks and shows the whole file; the part the clip plays is
   bright, the rest is dimmed. **+**, **-** and **Fit** zoom (Cmd + wheel too).
2. **Envelope.** The yellow line is the clip's gain. Drag the line to add a point and shape it, drag a point
   to move it (hold Shift to snap back to 0 dB), double-click or right-click a point to delete it. Play: the
   level follows the line, and the clip in the arrange view shows it too. Undo takes back a whole drag.
3. **Hits and slicing.** Turn on **Hits**: blue markers show where drum hits start. Move the slider to find
   more or fewer. **Slice** cuts the clip at every marker in one undo step, and each piece can then be moved.
4. **Tools.** **Reverse** (writes a reversed copy of the file and plays it back to front), **Normalize to**
   0/-1/-3/-6 dBFS (only the clip gain changes), envelope fade in/out, short fades, and tempo following.

## What to send back

For the audio editor: do the hit markers land on the hits in your own loops, and does reverse sound
right? For the mix view and devices: is the strip layout readable at your screen size, and does MIDI learn work
with your controller? For M7: did tempo-following audio sound clean (any warble, clicks at loop points, smeared drums)? Did a
ramp feel smooth? Is the piano roll comfortable? For M4: did recordings line up with what you heard, and
roughly how far off if not? Did anything glitch when
adding or removing tracks while playing? Anything that surprised you, sounded wrong, glitched or was confusing, plus the dropout and late-buffer counts
from the soak test and your Mac model and audio interface. A few lines are enough.
