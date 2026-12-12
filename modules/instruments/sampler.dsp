// Signalbox Simple Sampler
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plays a WAV file at the pitch of each MIDI note. The note named by `root`
// plays the file at its original speed; an octave up plays it twice as fast.
// Up to 8 notes at once.
//
// To use your own sound, put a WAV file (mono or stereo; 16-bit, 24-bit or
// 32-bit float) next to this file and change the name in the soundfile line
// below, or give a full path such as '/Users/me/Samples/snare.wav'. Then set
// `root` to the note the sample was recorded at.

declare name "Simple Sampler";
declare category "Sampler";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note ----
freq = hslider("freq", 261.63, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- The sample ----
// The default is a short synthesized bell at middle C (MIDI note 60),
// in Signalbox's modules/samples folder.
sample = soundfile("sample [url:{'bell-c4.wav'}]", 2);   // 2 = stereo out

// The MIDI note the sample sounds at when played at normal speed.
root   = hslider("[1]root note", 60, 0, 127, 1);
tune   = hslider("[2]tune [unit:cents]", 0, -100, 100, 1);
// 1 = play to the end even after the key is released (drums, one-shots).
// 0 = fade out with `release` when the key is released.
oneShot = checkbox("[3]one shot");
// Where in the file to start, as a fraction of its length.
start  = hslider("[4]start", 0, 0, 0.99, 0.001);
attack  = hslider("[5]attack [unit:s]", 0.002, 0.001, 2, 0.001);
release = hslider("[6]release [unit:s]", 0.3, 0.005, 8, 0.001);
volume  = hslider("[7]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// What the soundfile tells us: its length in frames and its sample rate.
length = 0, 0 : sample : _, !, !, !;
fileRate = 0, 0 : sample : !, _, !, !;

// Playback speed: pitch ratio from the root note, corrected for the file's
// own sample rate.
speed = freq / ba.midikey2hz(root) * ba.semi2ratio(tune / 100) * fileRate / ma.SR;

// A new note restarts the read position. `+ ~ *(1 - trig)` is a running sum
// that resets to zero on the sample where the note starts.
trig = gate > gate';
position = (speed : + ~ *(1 - trig)) - speed + start * length;

// Read two neighbouring frames and blend between them (linear interpolation).
// Both channels come out; a mono file plays the same sound on both.
frame(i) = 0, min(int(i), length - 1) : sample : !, !, _, _;
blend(a, b, a2, b2, t) = a + (a2 - a) * t, b + (b2 - b) * t;
playing = position < length - 1;
read = (frame(position), frame(position + 1), ma.frac(position)) : blend;

// In one-shot mode the envelope stays open until the sample ends.
envGate = select2(oneShot, gate, playing);
env = en.asr(attack, 1, release, envGate) * playing;

process = read : par(i, 2, *(env * gain * volume));
