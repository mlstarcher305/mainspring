# Spike report: M0 to M3

This is the one-page summary for the spike review gate. Every automated done test in the milestone plan passes
in CI on Linux and macOS. The parts that need real hardware and ears (the one-hour soak and the listening
demos) are waiting on you; the steps are in [RUNNING-ON-MAC.md](RUNNING-ON-MAC.md).

## Results

| Milestone | Done test from the plan | Result |
| --- | --- | --- |
| M0 Foundations | CI green; a deliberately broken engine fails a render test | Passes. CI builds the engine with a one-sample timing error and requires the timing and render tests to fail. |
| M1 Two clocks | Offline render puts every note on the sample the clock math predicts | Passes. Click positions are checked against hand-worked sample numbers for 120 BPM 4/4, 90 BPM 7/8, two mid-beat tempo changes, a link at 3:4 and a parent tempo change after the link. Renders are identical at block sizes from 17 to 4096 samples. |
| M1 | One-hour live run with zero buffer underruns | **Needs your Mac.** The app counts macOS dropouts and its own late buffers and logs them every minute. |
| M2 Plugins follow their track | Every plugin receives its own track's tempo | Passes. The same tempo-synced delay on two tracks echoes exactly 12000 samples (an eighth at 120 BPM) and 16000 samples (an eighth at 90 BPM) after each click, and was told 120 and 90 BPM in every block. |
| M2 | A plugin that crashes during scanning is blocked without the app going down | Passes. Each plugin is opened in a separate helper process; the crash test plugin aborts that process and lands on the block list. |
| M3 Hot-swapped module | 100 scripted hot swaps during playback with zero underruns | Passes. 100 Faust modules compiled and swapped while a real-time paced audio thread runs: 0 late blocks, no clicks (largest sample-to-sample step equals the input sine's own). |
| M3 | A too-slow module is bypassed within one audio block | Passes. A module taking about 16 ms for a 2.7 ms block is bypassed from the next block, after which the slot costs nothing. |

## What was hard, and what is not proven yet

- **Crash-safe scanning only covers crashes while a plugin file is opened.** A plugin that scans cleanly but
  crashes later, when it is created or while it plays, still takes the app down, because plugins run inside the
  app. Running plugins out of process is already in M11; it could move earlier if your own plugins misbehave.
- **The CPU budget acts after the fact.** It measures each block and bypasses a module that ran too long. It
  cannot stop a module stuck in an endless loop. Faust code cannot loop forever, so this matters for later
  WebAssembly or extension code, where a hard time limit will be needed.
- **Faust uses its interpreter, not a native compiler.** This needs no extra installs and compiles a small
  effect in about 20 ms, but the code runs slower than native code. Heavy modules will hit the CPU budget sooner.
  LLVM-based compilation or WebAssembly can replace it later without changing anything above it.
- **Hardware is untested.** I built and tested everything on Linux and on GitHub's macOS machines, but nothing
  has played through a real Mac audio interface yet, and Audio Unit plugins are only built, not tested.
- **Plugins hear tempo once per audio block.** Tempo changes themselves land on the exact sample, but a plugin
  learns about a change at the start of its next block (a few milliseconds). That is how every DAW works today;
  smooth tempo ramps would need more.

## Where the plan changed

- **"Lock B to A at 3:2."** Links take any ratio. B at 90 BPM against A at 120 BPM is a 3:4 link; 3:2 would put
  B at 180 BPM. Both are in the app's menu. When a link starts, B waits for A's next bar line and jumps to the
  start of its own bar, so both restart a bar together. Whether a link should instead wait for B's own bar
  line, or keep B's position and only change its speed, is a musical choice worth your ear.
- **Meter changes are not yet tied to bar lines.** Bars are counted from the start, so changing a meter mid-bar
  moves the bar lines. Changes should take effect at the next bar line; that is a small change for M4.
- **The engine has no JUCE in it.** JUCE is used only by the app, for audio devices, plugin hosting and windows.
  The engine and its tests build in about a minute on their own, which keeps the core easy to test and reuse.

## Decision for you at the gate

If the demos sound right to you and the soak test shows no dropouts, I would continue with M4 (the recorder)
on this engine as it stands.
