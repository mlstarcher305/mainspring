// Signalbox Vibrato
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes the pitch rise and fall, as a singer's or a violinist's does. Unlike
// a chorus there is no dry sound underneath: the whole sound moves. With
// `onset` the vibrato waits until a note has been held a while and then
// grows, the way players add it to long notes and leave short ones plain.
//
//   depth   how far the pitch moves each way, in cents (100 is a semitone)
//   rate    how many times a second
//   onset   how long a note is held before the vibrato comes in; 0 = always on
//   spread  how far apart in the cycle the two sides are, for width

declare name "Vibrato";
declare category "Modulation";
declare description "The pitch rises and falls, like a singer's or a violinist's: the whole sound moves, and it can wait for long notes";
declare latency_sec "0.0215";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

depth  = hslider("[1]depth [unit:cents]", 25, 0, 100, 0.1) : glide(0.05);
rate   = hslider("[2]rate [unit:Hz]", 5.5, 0.5, 12, 0.01) : glide(0.05);
onset  = hslider("[3]onset [unit:s]", 0, 0, 2, 0.01);
spread = hslider("[4]spread", 0, 0, 1, 0.01) : glide(0.02);

// How long the sound has been going, in seconds: it starts counting when
// the level comes up and goes back to nothing when it has died away.
held(l, r) = (+(1 / ma.SR) : *(playing)) ~ _
with {
    level = max(abs(l), abs(r)) : an.amp_follower_ar(0.002, 0.03);
    playing = (\(was).((level > 0.01) | (was & (level > 0.003)))) ~ _;
};

// How much of the vibrato there is: all of it with no onset, otherwise
// none until the note has been held that long, then growing over a quarter
// of a second.
grown(l, r) = select2(onset > 0, 1, (held(l, r) - onset) / 0.25 : max(0) : min(1)) : si.smooth(ba.tau2pole(0.02));

// A delay that swings back and forth bends the pitch by how fast it is
// changing. For the pitch to move `depth` cents each way at `rate` times a
// second, the delay swings this many seconds each way (never more than 20
// milliseconds).
reach(amount) = (pow(2, depth * amount / 1200) - 1) / (2 * ma.PI * rate) : min(0.02);
turn = os.phasor(1, rate);
bent(offset, amount) = de.fdelay4(8192, (middle + reach(amount) * sin(2 * ma.PI * (turn + offset))) * ma.SR : min(8000))
with {
    middle = 0.0215;
};

process(l, r) = l : bent(0, amount), (r : bent(0.25 * spread, amount))
with {
    amount = grown(l, r);
};
