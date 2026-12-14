// Signalbox Pulse
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The warm polysynth of the early eighties: a pulse wave whose width a slow
// wobble keeps moving, so one oscillator sounds like several drifting past
// each other, with a square an octave below, one low-pass filter and a
// chorus that spreads it across both sides. Soft pads, string machines,
// round basses and hollow leads. Up to 8 notes.
//
//   width      how wide the pulse is: 0.5 = square (hollow), narrow = thin and reedy
//   sweep      how far the wobble moves the width
//   rate       how fast the wobble is
//   sub        the square an octave below
//   cutoff     where the filter starts to take the top off
//   resonance  how much the filter rings at that point
//   envelope   how far each note opens the filter, in octaves
//   attack, decay, sustain, release   the envelope, for loudness and the filter both
//   chorus     Off, I (slow and wide) or II (faster and deeper)
//   volume     output level in dB

declare name "Pulse";
declare category "Synth";
declare description "A warm polysynth of the early eighties: a pulse wave whose width keeps moving, a square below, one filter and a chorus, for soft pads, string machines and round basses";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up opens that note's filter.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

width     = hslider("[01]width", 0.5, 0.05, 0.95, 0.01) : glide(0.02);
sweep     = hslider("[02]sweep", 0.5, 0, 1, 0.01);
rate      = hslider("[03]rate [unit:Hz] [scale:log]", 0.7, 0.02, 12, 0.01);
sub       = hslider("[04]sub", 0.3, 0, 1, 0.01) : glide(0.02);
cutoff    = hslider("[05]cutoff [unit:Hz] [scale:log]", 2500, 40, 18000, 1) : glide(0.02);
resonance = hslider("[06]resonance", 0.15, 0, 1, 0.01) : glide(0.03);
envelope  = hslider("[07]envelope [unit:oct]", 1.5, 0, 6, 0.01);
attack    = hslider("[08]attack [unit:s]", 0.02, 0.001, 4, 0.001);
decay     = hslider("[09]decay [unit:s]", 0.8, 0.01, 12, 0.01);
sustain   = hslider("[10]sustain", 0.7, 0, 1, 0.01);
release   = hslider("[11]release [unit:s]", 0.5, 0.01, 8, 0.01);
chorus    = nentry("[12]chorus [style:menu{'Off':0;'I':1;'II':2}]", 1, 0, 2, 1);
volume    = hslider("[13]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.2));
step = f / ma.SR;
wrap(x) = x - (x >= 1);
turn = (+(step) : wrap) ~ _;

// Rounds off a jump in a wave over the two samples either side of it, so
// the edges of the pulse do not ring at pitches that are not in the note.
// `t` is how far past the jump the wave is, 0 to 1 of a cycle; `dt` one step.
eased(t, dt) = select2(t < dt, select2(t > 1 - dt, 0, late * late + 2 * late + 1), 2 * early - early * early - 1)
with {
    early = t / dt;
    late = (t - 1) / dt;
};

// The wobble is a triangle, the same for every note, as one slow dial would be.
wobble = (+(rate / ma.SR) : wrap) ~ _ : \(x).(4 * abs(x - 0.5) - 1);
wide = width + sweep * 0.4 * wobble : max(0.05) : min(0.95);

pulse = (turn < wide) * 2 - 1 + eased(turn, step) - eased(wrap(turn + 1 - wide), step) - (2 * wide - 1);
half = (+(step / 2) : wrap) ~ _;
below = (half < 0.5) * 2 - 1 + eased(half, step / 2) - eased(wrap(half + 0.5), step / 2);

env = en.adsre(attack, decay, sustain, release, gate);
corner = cutoff * pow(2, envelope * env + pressure * 2 + timbre * 3) : max(30) : min(ma.SR * 0.45);
q = 0.7 + resonance * 9;
process = (pulse + below * sub) : fi.resonlp(corner, q, 1) : *(env * (0.4 + 0.6 * gain) * 0.3);

// Runs once after all voices are mixed: a chorus of two short delays that
// move against each other, one for each side, then the volume and a soft
// ceiling so big chords never hard-clip the track.
slow = (+(select2(chorus > 1.5, 0.5, 0.83) / ma.SR) : wrap) ~ _ : \(x).(4 * abs(x - 0.5) - 1) : si.smooth(0.999);
deep = select2(chorus > 1.5, 0.0018, 0.0026);
moved(x, way) = de.fdelay(1024, (0.0045 + way * deep * slow) * ma.SR, x);
wet = (chorus > 0.5) : si.smooth(0.999);
effect = _ <: (\(x).(x * (1 - 0.3 * wet) + moved(x, 1) * 0.7 * wet)), (\(x).(x * (1 - 0.3 * wet) + moved(x, -1) * 0.7 * wet))
       : *(volume), *(volume) : ma.tanh, ma.tanh;
