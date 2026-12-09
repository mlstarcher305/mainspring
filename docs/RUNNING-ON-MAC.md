# Running Mainspring on your Mac

This is the spike build (milestones M0 to M3). It is a test bench, not a usable DAW yet: a plain window with
two clocks, four tracks and a log. Each section below is one milestone's demo. If something sounds or feels
wrong, note it down; that counts as a failed milestone whatever the automated tests say.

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

The window opens with a built-in scene: **clock A** at 120 BPM in 4/4 and **clock B** at 90 BPM in 7/8.
A's tracks (a click and a bass line) sit to the left, B's (a click and an arpeggio) to the right.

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
2. On **A-click** choose **Plugin... > Effects > Mainspring Sync Delay**. Do the same on **B-click**.
3. The status next to each track says what tempo its plugin hears: 120 BPM on A, 90 BPM on B. The echoes land
   an eighth note after each click, at each track's own tempo. Click **Edit** to open the plugin and raise its
   mix to hear the echoes clearly.
4. Try one of your own tempo-synced effects (a synced delay, a tremolo or filter LFO) on a B track and change
   B's tempo or link. Instrument plugins can replace a track's built-in sound: pick them under **Instruments**.

## 5. M3: live-coded audio with Faust

[Faust](https://faust.grame.fr) is a small language for writing audio effects and instruments.

1. On **A-bass** click **Faust...** and choose `examples/faust/lowpass.dsp`.
2. Open the same file in a text editor (TextEdit in plain text mode, or VS Code). Change `cutoff = 800;` to
   `300`, save, and listen: the bass gets darker within about half a second, without stopping or clicking.
   Change it to `3000` and save again.
3. Try `wobble.dsp` (a tremolo) and `drone.dsp` (a sound source rather than an effect).
4. Load `broken.dsp`: the log shows the compiler error and the previous module keeps playing. Fix the typo it
   describes, save, and it goes live.
5. Load `too-slow.dsp`: it is deliberately far too heavy. The track's status shows it was bypassed, and the
   music keeps playing.

## 6. Starter instruments and effects

The `modules` folder in the download has a synth, a sampler, an EQ, a compressor, a tempo-synced delay and a
reverb, written in Faust. Load them with **Faust...** like the examples above. `modules/README.md` (also
[faust-modules.md](faust-modules.md)) lists each one's parameters and what to try first, and
`modules/renders` has a short recording of each.

## What to send back

Anything that surprised you, sounded wrong, glitched or was confusing, plus the dropout and late-buffer counts
from the soak test and your Mac model and audio interface. A few lines are enough.
