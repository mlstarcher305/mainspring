# Running Mainspring on your Mac

This build covers milestones M0 to M4. Since M4 it opens as a small recorder: you add your own tracks, record
audio and MIDI, arrange clips and save projects. Each section below is one milestone's demo. If something sounds
or feels wrong, note it down; that counts as a failed milestone whatever the automated tests say.

Keys: **space** plays and stops, **R** records, **Cmd-S** saves, **Delete** removes the selected clip.

## 1. Get the build

1. Open the [Actions tab](https://github.com/mlstarcher305/mainspring/actions/workflows/ci.yml) and click the
   newest green run on `main` (or on the pull request you are testing).
2. Scroll to **Artifacts** at the bottom and download **Mainspring-macOS**. Unzip it. You get a `Mainspring`
   folder with the app, a test plugin in two formats, and an `examples` folder.
3. The app is not signed with an Apple developer account, so macOS blocks it the first time. Double-click
   `Mainspring.app`, dismiss the warning, then open **System Settings > Privacy & Security**, scroll down and
   click **Open Anyway**. You only do this once per download. (Terminal alternative:
   `xattr -dr com.apple.quarantine ~/Downloads/Mainspring`.)

The build runs on Apple Silicon and Intel Macs with macOS 12 or newer.

## 2. M0: sound comes out

1. Click **Audio settings** and pick your audio interface as the output.
2. Tick **Test tone**. You should hear a steady 440 Hz tone. Untick it.

## 3. M1: two clocks

Choose **Demos > Two clocks**. It opens a scene with **clock A** at 120 BPM in 4/4 and **clock B** at 90 BPM in
7/8. A's tracks (a click and a bass line) sit to the left, B's (a click and an arpeggio) to the right. Each
track's lane draws its own clock's bar lines, so you can see the two grids drift apart and meet again.

1. Press **Play**. You hear two independent grooves. Their bar lines (the higher clicks) meet every 14 seconds.
2. Change A's tempo with its slider. Only A changes.
3. Set B's link menu to **linked to A** with ratio **3:4**. On A's next bar line, B jumps to the start of its
   own bar and from then on runs at exactly three quarters of A's tempo (90 BPM when A is at 120). Now move A's
   tempo: B follows it. Try **3:2** for B at one and a half times A.
4. Change a meter (for example B to 5/8) and listen to the click pattern change.
5. **Soak test (the M1 done test on real hardware):** set your interface's buffer size to what you normally
   record with, press Play and leave it for an hour. The status line counts **dropouts** (reported by macOS) and
   **late buffers** (our own audio code taking longer than the buffer allows). Both should stay at 0. A line is
   written every minute to the session log; its path is shown in the log panel when the app starts (normally
   `~/Library/Logs/Mainspring/`).

## 4. M2: plugins follow their own track's tempo

1. Click **Scan plugins**. Plugins are opened in a separate helper process, so a plugin that crashes is
   blocked instead of taking Mainspring down. The log shows progress and lists anything blocked. The test
   plugin in the download folder is found automatically because it sits next to the app; your installed
   plugins are scanned too. With a large collection the first scan takes a few minutes; after that only new or
   changed plugins are scanned.
2. In the two-clocks demo, on **A-click** choose **FX > Slot 1 > Plugin effects > Mainspring Sync Delay**. Do
   the same on **B-click**.
3. The echoes land an eighth note after each click, at each track's own tempo (120 BPM on A, 90 BPM on B).
   Click **Edit** on the track to open the plugin and raise its mix to hear the echoes clearly.
4. Try one of your own tempo-synced effects (a synced delay, a tremolo or filter LFO) on a B track and change
   B's tempo or link. Instrument plugins replace a MIDI track's sound: pick them with the track's instrument
   button (it says **synth** at first) under **Plugin instruments**.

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
   with "Audio:" shows how much latency Mainspring takes off recordings.
2. **Record audio.** On **Audio 1** choose the input your mic or instrument is on (**In 1**, or **In 1+2** for
   stereo). Click **R** to arm it: with **Hear: auto** you now hear the input. Press **Record** (or R), play
   for a bit, press **Stop**. A green clip with the waveform appears where you played. Stop takes you back to
   where you started; press Play to hear it.
3. **Timing check.** **Add track > Click track** adds a metronome on clock A. Play along with it (clap, or tap
   your instrument) while recording on Audio 1, then mute the click and play it back: your hits should sit on
   the beat lines. If everything is consistently early or late, tell me roughly how much.
4. **Record MIDI.** Plug in a MIDI keyboard before starting Mainspring (it listens to every MIDI input). On
   **MIDI 1** (input **MIDI: all devices**), arm and play: you hear the synth. Record, and a blue clip with your
   notes appears, placed on that track's own clock.
5. **Tracks on different clocks.** **Add track > New clock** makes clock B. Set its tempo and meter in its strip,
   add a MIDI track and pick **B** in its clock menu. Its lane shows B's bar lines. Record on it while A's
   tracks play.
6. **Arrange.** Drag clips along their lane (they snap to the track's beats; hold Alt to move freely).
   Right-click a clip to delete it. Click a lane or the ruler to move the playhead. Drag in the ruler to set a
   loop range and press **Loop**. Cmd-scroll zooms.
7. **Save and open.** **Save** asks for a name and makes a `Name.mainspring` folder in `Music/Mainspring`
   with `project.json` and an `audio` folder holding every recording. Quit, start again, **Open...** that
   folder: everything comes back, including Faust files and plugins in slots. Closing with unsaved changes asks
   first. See [project-format.md](project-format.md) for what is inside.

Things M4 does not do yet: undo, editing notes inside a MIDI clip, trimming or splitting clips, recording while
looping (the loop is ignored while recording), tempo changes inside a project timeline, and audio files at a
different sample rate from your interface (they play at the wrong speed).

## 7. Starter instruments and effects

The `modules` folder in the download has a synth, a sampler, an EQ, a compressor, a tempo-synced delay and a
reverb, written in Faust. Load an effect with **FX > Slot N > Faust file...**. Load the synth or sampler with a MIDI track's instrument button > **Faust file...** (or any FX slot: an instrument always goes to the instrument slot), arm the track and play your MIDI keyboard. `modules/README.md` (also
[faust-modules.md](faust-modules.md)) lists each one's parameters and what to try first, and
`modules/renders` has a short recording of each.

## What to send back

For M4: did recordings line up with what you heard, and roughly how far off if not? Did anything glitch when
adding or removing tracks while playing? Anything that surprised you, sounded wrong, glitched or was confusing, plus the dropout and late-buffer counts
from the soak test and your Mac model and audio interface. A few lines are enough.
