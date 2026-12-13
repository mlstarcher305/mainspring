// Signalbox Flanger
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The jet-plane sweep. A copy of the sound a few milliseconds late is added
// to the original, which cancels a comb of evenly spaced pitches; a slow
// cycle moves the delay, and the comb slides up and down.
//
//   rate      how fast the comb sweeps
//   depth     how far the delay swings
//   delay     the shortest delay; shorter sweeps higher
//   feedback  sends the result back in: a ringing, metallic sweep. Negative
//             values ring on the pitches in between
//   spread    how far the right side trails the left (0 = mono)
//   mix       0 = the original only, 1 = the deepest comb

declare name "Flanger";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

rate     = hslider("[1]rate [unit:Hz]", 0.25, 0.02, 8, 0.01) : glide(0.05);
depth    = hslider("[2]depth", 0.7, 0, 1, 0.01) : glide(0.05);
delay    = hslider("[3]delay [unit:ms]", 0.5, 0.1, 5, 0.01) : glide(0.05);
feedback = hslider("[4]feedback", 0.5, -0.95, 0.95, 0.01) : glide(0.02);
spread   = hslider("[5]spread", 0.5, 0, 1, 0.01) : glide(0.05);
mix      = hslider("[6]mix", 1, 0, 1, 0.01) : glide(0.02);

cycle = os.phasor(1, rate);

// The delay in samples: from `delay` up to 6 ms more at full depth.
late(offset) = (delay + 6 * depth * (0.5 - 0.5 * cos(2 * ma.PI * (cycle + offset)))) * 0.001 * ma.SR;

// The soft ceiling keeps a ringing feedback from running away.
swept(offset) = (+ : de.fdelay(1024, late(offset))) ~ (*(feedback) : ma.tanh);

side(offset) = _ <: _, swept(offset) : mixed
with {
    // Equal parts original and delayed give the deepest comb.
    mixed(dry, wet) = dry * (1 - mix * 0.5) + wet * mix * 0.5;
};

process = side(0), side(0.25 * spread);
