// Signalbox Gate
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Shuts the sound off while it is quieter than the threshold: hiss between
// phrases, the ring of a drum, the hum of an amplifier. Both sides open and
// close together.
//
//   threshold  the gate opens when the sound is louder than this
//   range      how far a shut gate turns the sound down (-80 = silence)
//   attack     how fast it opens
//   hold       how long it stays open after the sound drops under the threshold
//   release    how fast it closes after that

declare name "Gate";
declare category "Dynamics";

import("stdfaust.lib");

threshold = hslider("[1]threshold [unit:dB]", -40, -80, 0, 0.1);
range     = hslider("[2]range [unit:dB]", -80, -80, 0, 0.1);
attack    = hslider("[3]attack [unit:ms]", 1, 0.1, 50, 0.1) * 0.001;
hold      = hslider("[4]hold [unit:ms]", 50, 0, 500, 1) * 0.001;
release   = hslider("[5]release [unit:ms]", 120, 5, 2000, 1) * 0.001;

// How loud it is now: the louder side, followed quickly up and a little slower down.
loudness(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.0005, 0.01);

// 1 while the sound is over the threshold. It closes 3 dB under where it
// opens, so a sound sitting on the threshold does not chatter.
over(x) = decide ~ _
with {
    on = ba.db2linear(threshold);
    decide(was) = x > select2(was > 0.5, on, on * 0.708);
};

// Stays 1 for `hold` seconds after its input drops to 0. It counts down
// from the hold time, so a gate that has not opened yet starts shut.
held(o) = (left ~ _) > 0.5
with {
    left(c) = select2(o > 0.5, max(c - 1, 0), hold * ma.SR + 1);
};

// A shut gate lets `range` through; at the bottom of the range, nothing.
shut = select2(range <= -79.9, ba.db2linear(range), 0);
gain(l, r) = loudness(l, r) : over : held : si.onePoleSwitching(attack, release) : *(1 - shut) : +(shut);

process(l, r) = l * g, r * g
with {
    g = gain(l, r);
};
