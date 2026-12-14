// Signalbox Phaser
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A sweeping, hollow sound. The signal goes through six all-pass stages,
// which leave the level alone but shift the timing of some pitches; added
// back to the original, those pitches cancel and leave notches. A slow cycle
// moves the notches up and down.
//
//   rate      how fast the notches sweep
//   depth     how far they sweep, up to two octaves either way
//   centre    the pitch they sweep around
//   feedback  sends the result back in for sharper, ringing notches
//   spread    how far the right side trails the left (0 = mono)
//   mix       0 = the original only, 1 = the deepest notches

declare name "Phaser";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

rate     = hslider("[1]rate [unit:Hz]", 0.4, 0.02, 8, 0.01) : glide(0.05);
depth    = hslider("[2]depth", 0.6, 0, 1, 0.01) : glide(0.05);
centre   = hslider("[3]centre [unit:Hz] [scale:log]", 800, 200, 4000, 1) : glide(0.05);
feedback = hslider("[4]feedback", 0.4, 0, 0.9, 0.01) : glide(0.02);
spread   = hslider("[5]spread", 0.5, 0, 1, 0.01) : glide(0.05);
mix      = hslider("[6]mix", 1, 0, 1, 0.01) : glide(0.02);

cycle = os.phasor(1, rate);
lfo(offset) = sin(2 * ma.PI * (cycle + offset));

// Where the stages turn, in Hz, kept inside what the sample rate can hold.
turn(offset) = centre * pow(2, 2 * depth * lfo(offset)) : max(20) : min(ma.SR * 0.45);

// A first-order all-pass that turns at `f`.
stage(offset) = fi.tf1(a, 1, a)
with {
    t = tan(ma.PI * turn(offset) / ma.SR);
    a = (t - 1) / (t + 1);
};

shifted(offset) = (+ : seq(i, 6, stage(offset))) ~ *(feedback);

side(offset) = _ <: _, shifted(offset) : mixed
with {
    // Equal parts original and shifted give the deepest notches.
    mixed(dry, wet) = (dry * (1 - mix * 0.5) + wet * mix * 0.5) * (1 + 0.45 * mix);
};

process = side(0), side(0.25 * spread);
