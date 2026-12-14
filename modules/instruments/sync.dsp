// Signalbox Sync
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The tearing, vocal lead of oscillator sync. A second oscillator runs
// faster than the note and is thrown back to its start every time the note's
// own cycle comes round, so the pitch you hear stays the note while the
// second oscillator's speed only changes the colour: sweep it and a peak
// moves up and down through the sound like a mouth opening. An envelope
// sweeps it at the start of each note, a slow wobble can sway it, and
// pressing harder pushes it higher. Up to 6 notes.
//
//   pitch    how much faster the second oscillator runs, in octaves above the note
//   motion   how far each note starts above (or below) that, in octaves
//   settle   how long the sweep takes to arrive
//   edge     the second oscillator's wave: 0 = sine (round), 1 = sawtooth (rasping)
//   smooth   fades the second oscillator out toward the end of each cycle,
//            so the throw back to the start is not a jump: 0 = raw, 1 = smooth
//   wobble   how far a slow wobble sways the second oscillator
//   rate     how fast the wobble is
//   attack, decay, sustain, release   the loudness envelope
//   volume   output level in dB

declare name "Sync";
declare category "Synth";
declare description "Oscillator sync: a tearing, vocal lead whose colour sweeps while the pitch stays put, at the start of each note, with a wobble or under your fingers";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up pushes that note's second oscillator higher.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pitch   = hslider("[01]pitch [unit:oct]", 1.3, 0, 4, 0.01) : glide(0.02);
motion  = hslider("[02]motion [unit:oct]", 1.2, -3, 3, 0.01);
settle  = hslider("[03]settle [unit:s]", 0.6, 0.01, 8, 0.01);
edge    = hslider("[04]edge", 0.3, 0, 1, 0.01) : glide(0.02);
smooth  = hslider("[05]smooth", 0.7, 0, 1, 0.01) : glide(0.02);
wobble  = hslider("[06]wobble", 0, 0, 1, 0.01);
rate    = hslider("[07]rate [unit:Hz] [scale:log]", 0.5, 0.02, 12, 0.01);
attack  = hslider("[08]attack [unit:s]", 0.005, 0.001, 4, 0.001);
decay   = hslider("[09]decay [unit:s]", 0.8, 0.01, 12, 0.01);
sustain = hslider("[10]sustain", 0.8, 0, 1, 0.01);
release = hslider("[11]release [unit:s]", 0.2, 0.01, 8, 0.01);
volume  = hslider("[12]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
f = max(20, min(freq, ma.SR * 0.2));

// The note's own cycle, 0 to 1, started afresh by each key.
cycle = ((+(f / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
sway = (+(rate / ma.SR) : \(x).(x - (x >= 1))) ~ _ : *(2 * ma.PI) : sin;

// How many times faster the second oscillator runs, never past what can be heard.
above = pitch + motion * en.adsre(0.001, settle, 0, settle, gate) + wobble * sway + pressure * 1.5 + timbre * 2;
times = pow(2, above : max(0) : min(5)) : min(ma.SR * 0.4 / f) : max(1);

// The second oscillator has no clock of its own: it is the note's cycle
// run `times` as fast, so it starts again whenever the cycle does.
along = cycle * times;
second = sin(2 * ma.PI * along) * (1 - edge) + (2 * (along - int(along)) - 1) * edge * 0.8;
voice = second * (1 - smooth * cycle) : fi.dcblocker;

process = voice * en.adsre(attack, decay, sustain, release, gate) * (0.4 + 0.6 * gain) * 1.0;

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
