// Signalbox DJ Filter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One knob, as on a DJ mixer. In the middle the sound passes untouched.
// Turned left it closes down from the top, until only the bass is left;
// turned right it clears out from the bottom, until only the fizz is
// left. Made to be moved while the music plays: put it on a group, learn
// the knob to a controller, and sweep into and out of a section.
//
//   sweep       left of the middle takes the highs away, right of it the lows; the middle is off
//   resonance   how much the filter rings at the place it is, which makes the sweep whistle

declare name "DJ Filter";
declare category "Performance";
declare description "One knob as on a DJ mixer: left takes the highs away, right takes the lows away, and the middle leaves the sound alone";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

sweep     = hslider("[1]sweep", 0, -1, 1, 0.001) : glide(0.03);
resonance = hslider("[2]resonance", 0.3, 0, 1, 0.01) : glide(0.02);

// A small stretch around the middle is off; from its edge the filter comes
// in over a little more travel, so nothing jumps as the knob leaves the middle.
turned = abs(sweep);
travel = max(0, turned - 0.03) / 0.97;
in = min(1, max(0, turned - 0.03) / 0.04);

// Equal turns of the knob are equal musical distances. Left: from 20 kHz
// down to 80 Hz. Right: from 20 Hz up to 8 kHz.
top = 20000 * pow(80 / 20000, travel) : min(ma.SR * 0.45);
bottom = 20 * pow(8000 / 20, travel) : min(ma.SR * 0.45);
q = 0.7 + resonance * resonance * 7;

side(x) = x * (1 - in) + select2(sweep > 0, x : fi.resonlp(top, q, 1), x : fi.resonhp(bottom, q, 1)) * in;
process = side, side;
