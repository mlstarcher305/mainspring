// Signalbox Simple Synth
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A classic subtractive synth: two oscillators, a resonant low-pass filter
// with its own envelope, and an amplitude envelope. Up to 8 notes at once.
//
// Play it from a MIDI track. Every hslider below is a parameter: the first
// number is the value it starts at, then min, max and step. To change the
// sound today, edit a starting value and save; Signalbox reloads the file
// while it plays. Later a parameter panel and the public API will move the
// same sliders live.

declare name "Simple Synth";
declare category "Synth";
declare options "[midi:on][nvoices:8]";   // 8 voices, played by MIDI notes

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);   // note pitch in Hz
gain = hslider("gain", 0.8, 0, 1, 0.01);        // note velocity, 0 to 1
gate = button("gate");                          // 1 while the key is held

// ---- Set by each note's own expression, from an MPE controller or the note
// lanes of a clip. Pressure is 0 until a key is pressed harder; timbre rests
// at 0.5. Both open or close the filter for that note alone.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;   // -0.5 to 0.5

// ---- Oscillators ----
// shape: 0 = sawtooth (bright, buzzy), 1 = square (hollow, woody).
shape  = hslider("[1]shape", 0, 0, 1, 0.01);
// The second oscillator is detuned by this many cents for a thicker sound.
detune = hslider("[2]detune [unit:cents]", 7, 0, 50, 0.1);
// A sine one octave below the note, for weight.
sub    = hslider("[3]sub", 0.3, 0, 1, 0.01);

osc(f) = os.sawtooth(f) * (1 - shape) + os.square(f) * shape;
f2 = freq * ba.semi2ratio(detune / 100);
oscillators = (osc(freq) + osc(f2)) * 0.5 + os.osc(freq / 2) * sub;

// ---- Filter ----
cutoff    = hslider("[4]cutoff [unit:Hz] [scale:log]", 1200, 40, 16000, 1);
resonance = hslider("[5]resonance", 2, 0.7, 12, 0.01);   // Q: higher = sharper peak
// How far the filter envelope opens the filter, in octaves above the cutoff.
envAmount = hslider("[6]filter env [unit:octaves]", 2.5, 0, 6, 0.01);

// ---- Envelopes (times in seconds, sustain 0 to 1) ----
attack  = hslider("[7]attack [unit:s]",  0.005, 0.001, 4, 0.001);
decay   = hslider("[8]decay [unit:s]",   0.3,   0.001, 4, 0.001);
sustain = hslider("[9]sustain",          0.6,   0, 1, 0.01);
release = hslider("[10]release [unit:s]", 0.4,  0.001, 8, 0.001);

volume = hslider("[11]volume [unit:dB]", -12, -60, 6, 0.1) : ba.db2linear : glide(0.02);

ampEnv    = en.adsr(attack, decay, sustain, release, gate);
filterEnv = en.adsr(attack, decay * 1.5, sustain * 0.5, release, gate);

// The filter's cutoff follows the envelope, capped safely below Nyquist.
fc = max(20, min(cutoff * pow(2, envAmount * filterEnv + pressure * 2 + timbre * 4), ma.SR * 0.45));

process = oscillators : fi.resonlp(fc, resonance, 1) : *(ampEnv * gain * volume);

// Runs once after all voices are mixed: a gentle soft clip so stacked
// chords never hard-clip the track.
effect = ma.tanh;
