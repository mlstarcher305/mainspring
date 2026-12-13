// Signalbox Chorus
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes one voice sound like several. Each side gets two copies of the
// sound through short delays (about 12 ms) that slowly get longer and
// shorter, so the copies drift a little out of tune with the original.
//
//   rate    how fast the delays move
//   depth   how far they move (more = a wider detune)
//   spread  how differently the left and right sides move (0 = mono)
//   mix     0 = the original only, 1 = the copies only

declare name "Chorus";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

rate   = hslider("[1]rate [unit:Hz]", 0.8, 0.05, 8, 0.01) : glide(0.05);
depth  = hslider("[2]depth", 0.5, 0, 1, 0.01) : glide(0.05);
spread = hslider("[3]spread", 1, 0, 1, 0.01) : glide(0.05);
mix    = hslider("[4]mix", 0.5, 0, 1, 0.01) : glide(0.02);

// One slow cycle shared by every copy; each copy reads it at its own point.
cycle = os.phasor(1, rate);
lfo(offset) = sin(2 * ma.PI * (cycle + offset));

// A copy: 12 ms late, moving up to 6 ms either way.
copy(offset) = de.fdelay(8192, (0.012 + 0.006 * depth * lfo(offset)) * ma.SR);

side(offset) = _ <: _, (copy(offset), copy(offset + 0.33) :> *(0.5)) : mixed
with {
    mixed(dry, wet) = dry * (1 - mix) + wet * mix;
};

process = side(0), side(0.25 * spread);
