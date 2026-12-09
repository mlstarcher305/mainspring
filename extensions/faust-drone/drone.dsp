// A slow, detuned two-oscillator drone voice. Signalbox plays it as a
// polyphonic instrument: it reads freq, gain and gate for each held note.
// Edit and save: the extension reloads it into the track while it plays.
// SPDX-License-Identifier: MIT
declare options "[midi:on][nvoices:8]";
import("stdfaust.lib");

freq = hslider("freq", 110, 20, 2000, 0.01);
gain = hslider("gain", 0.5, 0, 1, 0.01);
gate = button("gate");
detune = hslider("detune [unit:Hz]", 0.35, 0, 3, 0.01);
bright = hslider("bright [unit:Hz]", 900, 100, 5000, 1);

env = en.asr(2.5, 1, 4, gate);
voice = (os.sawtooth(freq) + os.sawtooth(freq + detune) + 0.5 * os.square(freq / 2)) : fi.lowpass(2, bright);
process = voice * env * gain * 0.12 <: _, _;
