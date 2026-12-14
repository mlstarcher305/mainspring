// Signalbox Expander
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Turns quiet sound down, more the quieter it is. A gate is either open or
// shut, and on a voice or a guitar the shutting can be heard; an expander
// leans on the quiet parts instead, so the breath between words, the spill
// in a drum microphone and the hiss under a held note sink away and the
// playing itself is not touched. Both sides move together.
//
//   threshold  sound louder than this passes as it is
//   ratio      how hard quieter sound is pushed down: at 2, every dB under
//              the threshold becomes two; 1 does nothing
//   range      the most it ever turns the sound down
//   attack     how fast it lets the sound back up
//   release    how fast it turns the sound down

declare name "Expander";
declare category "Dynamics";
declare description "Turns quiet sound down, more the quieter it is: breaths, spill and hiss sink away without the on and off of a gate";

import("stdfaust.lib");

threshold = hslider("[1]threshold [unit:dB]", -40, -80, 0, 0.1);
ratio     = hslider("[2]ratio", 2, 1, 8, 0.1);
range     = hslider("[3]range [unit:dB]", 40, 0, 80, 0.1);
attack    = hslider("[4]attack [unit:ms]", 2, 0.1, 100, 0.1) * 0.001;
release   = hslider("[5]release [unit:ms]", 150, 5, 2000, 1) * 0.001;
turned    = hbargraph("[6]turned down [unit:dB]", 0, 80);

// How loud it is now, in dB: the louder side, followed quickly up and a
// little slower down so one cycle of a low note does not count as a gap.
loudness(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.0005, 0.02) : max(0.000001) : ba.linear2db;

// How far to turn it, in dB at or under 0, moved there at the two speeds.
turn(l, r) = loudness(l, r) : -(threshold) : *(ratio - 1) : min(0) : max(0 - range) : si.onePoleSwitching(attack, release);

process(l, r) = l * g, r * g
with {
    by = turn(l, r);
    g = ba.db2linear(by) : attach(_, (0 - by) : turned);
};
