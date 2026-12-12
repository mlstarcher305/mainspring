// Signalbox Ring Mod
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Multiplies the sound by a sine wave. As a ring modulator every pitch in
// the sound comes out twice, moved up and moved down by `frequency`: bells,
// robots, clang. As a frequency shifter every pitch moves one way only, by
// the same number of Hz, so the harmonics drift out of tune with each other:
// small shifts shimmer and beat, large ones turn a chord into metal.
//
//   mode       0 = ring modulator, 1 = shift up, 2 = shift down
//   frequency  the sine wave's pitch; under 20 Hz a ring modulator is a tremolo
//   spread     moves the right side's sine away from the left's, for width
//   mix        0 = the original only, 1 = the changed sound only

declare name "Ring Mod";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

mode      = nentry("[1]mode [style:menu{'Ring':0;'Shift up':1;'Shift down':2}]", 0, 0, 2, 1);
frequency = hslider("[2]frequency [unit:Hz] [scale:log]", 200, 0.1, 5000, 0.1) : glide(0.03);
spread    = hslider("[3]spread", 0, 0, 1, 0.01) : glide(0.03);
mix       = hslider("[4]mix", 1, 0, 1, 0.01) : glide(0.02);

// Two copies of the sound a quarter of a cycle apart at every pitch, made
// with two chains of all-pass filters (Olli Niemitalo's coefficients). A
// shifter needs both; a ring modulator only the first.
section(a, x) = loop ~ mem
with {
    loop(back) = a * a * (x + back) - x@2;
};
ahead  = section(0.6923878) : section(0.9360654322959) : section(0.9882295226860) : section(0.9987488452737) : mem;
behind = section(0.4021921162426) : section(0.8561710882420) : section(0.9722909545651) : section(0.9952884791278);

// One side: `hz` is this side's sine.
side(hz, x) = x * (1 - mix) + changed * mix
with {
    phase = os.phasor(1, hz);
    cosine = cos(2 * ma.PI * phase);
    sine = sin(2 * ma.PI * phase);
    i = x : ahead;
    q = x : behind;
    ring = x * cosine;
    up = i * cosine + q * sine;
    down = i * cosine - q * sine;
    changed = ring, up, down : ba.selectn(3, mode);
};

// The right side's sine sits up to a fifth of the frequency above the left's.
process = side(frequency), side(frequency * (1 + spread * 0.2));
