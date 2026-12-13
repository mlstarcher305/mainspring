// Signalbox Waves
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One oscillator whose wave can be anywhere on a line from a sine through a
// triangle, a sawtooth and a square to a thin pulse, and can move along that
// line while a note sounds: pushed by an envelope at the start of each note,
// swayed by a slow wobble, or by how hard a key is pressed. The sound of
// wavetable synths: glassy pads that open up, basses that snarl and settle.
// Up to 8 notes.
//
//   shape    where on the line the wave is: 0 sine, 0.25 triangle, 0.5 sawtooth, 0.75 square, 1 thin pulse
//   motion   how far each note starts from there (up or down the line) before it settles
//   settle   how long that takes
//   wobble   how far a slow sway moves the wave
//   rate     how fast the sway is
//   sub      a sine an octave below
//   attack, decay, sustain, release   the loudness of each note
//   volume   output level in dB

declare name "Waves";
declare category "Synth";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up moves that note along the line.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

shape   = hslider("[01]shape", 0.3, 0, 1, 0.001) : glide(0.02);
motion  = hslider("[02]motion", 0.3, -1, 1, 0.01);
settle  = hslider("[03]settle [unit:s]", 1.5, 0.01, 12, 0.01);
wobble  = hslider("[04]wobble", 0.1, 0, 1, 0.01);
rate    = hslider("[05]rate [unit:Hz] [scale:log]", 0.3, 0.02, 12, 0.01);
sub     = hslider("[06]sub", 0, 0, 1, 0.01);
attack  = hslider("[07]attack [unit:s]", 0.01, 0.001, 4, 0.001);
decay   = hslider("[08]decay [unit:s]", 1, 0.01, 12, 0.01);
sustain = hslider("[09]sustain", 0.8, 0, 1, 0.01);
release = hslider("[10]release [unit:s]", 0.4, 0.01, 8, 0.01);
volume  = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// Where on the line this note's wave is right now, 0 to 4: one step per wave.
place = shape + motion * en.adsre(0.001, settle, 0, settle, gate) + wobble * 0.5 * os.osc(rate)
        + pressure * 0.4 + timbre * 0.5 : max(0) : min(1) : *(4);

f = min(freq, ma.SR * 0.45);
// How much of wave number k is heard: all of it at its own place, none a step away.
share(k) = max(0, 1 - abs(place - k));
// The waves, each about as loud as the others to the ear.
line = os.osc(f) * share(0) + os.triangle(f) * 1.2 * share(1) + os.sawtooth(f) * 0.8 * share(2)
     + os.square(f) * 0.6 * share(3) + (os.pulsetrain(f, 0.12) + 0.76) * 0.7 * share(4);

process = (line + os.osc(f / 2) * sub) * en.adsre(attack, decay, sustain, release, gate) * (0.4 + 0.6 * gain) * 0.35;

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
