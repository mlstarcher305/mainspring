// Signalbox Frequency Shifter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Moves every pitch in the sound up or down by the same number of Hz. That
// is not the same as transposing: a note and its overtones stop being whole
// multiples of each other, so a small shift makes a slow, hollow beating
// and a large one turns a chord into a bell or a clang. With feedback the
// shifted sound is shifted again and again, and climbs or falls like a
// barber's pole.
//
//   shift      how many Hz everything moves; negative is down
//   fine       a small extra shift, for slow beating
//   feedback   how much of the shifted sound goes round and is shifted again
//   spread     0 = both sides the same, 1 = the right side goes the other way
//   mix        how much of the shifted sound against the sound that came in

declare name "Frequency Shifter";
declare category "Pitch and voice";
declare description "Moves every pitch up or down by the same number of Hz, so harmonies turn hollow, beating or bell-like, with feedback that climbs or falls";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

shift    = hslider("[1]shift [unit:Hz]", 0, -1000, 1000, 1) : glide(0.03);
fine     = hslider("[2]fine [unit:Hz]", 0, -10, 10, 0.01) : glide(0.03);
feedback = hslider("[3]feedback", 0, 0, 0.9, 0.01) : glide(0.03);
spread   = hslider("[4]spread", 0, 0, 1, 0.01) : glide(0.03);
mix      = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.03);

// Two chains of all-pass sections whose outputs are a quarter turn apart
// at every pitch from about 20 Hz to nearly half the sample rate (Olli
// Niemitalo's coefficients). Turning that pair by a steady angle moves
// every pitch by the same amount, with nothing left where the sound was.
section(c) = fi.tf2(c * c, 0, -1, 0, 0 - c * c);
ahead  = section(0.6923878) : section(0.9360654322959) : section(0.9882295226860) : section(0.9987488452737) : mem;
behind = section(0.4021921162426) : section(0.8561710882420) : section(0.9722909545651) : section(0.9952884791278);

// The angle goes round `hz` times a second, backwards when hz is negative.
turn(hz) = (+(hz / ma.SR) : ma.frac) ~ _;

moved(hz, x) = (x : ahead) * cos(2 * ma.PI * turn(hz)) + (x : behind) * sin(2 * ma.PI * turn(hz));

side(hz, x) = x * (1 - mix) + wet * mix
with {
    wet = (+(x) : moved(hz)) ~ *(feedback);
};

process = side(shift + fine), side((shift + fine) * (1 - 2 * spread));
