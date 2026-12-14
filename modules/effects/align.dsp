// Signalbox Align
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Lines one recording up with another. Two microphones on one instrument
// hear it at slightly different times: the one further away is late, and
// mixed together the two thin each other out. Put this on the nearer one
// and delay it until they agree (a millisecond for every 34 cm between
// them), and flip it over if one of them was pointing the other way, as
// under a snare. Each side can also be moved by itself, which nudges a
// sound left or right without changing its level.
//
//   delay     how late the whole sound is made, in milliseconds
//   fine      a few more samples on top, for the last little bit
//   left      extra delay for the left side only
//   right     extra delay for the right side only
//   flip      turns the sound upside down

declare name "Align";
declare category "Utility";
declare description "Lines one recording up with another: delays a track by milliseconds and samples, each side by itself if wanted, and flips it over";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

delay = hslider("[1]delay [unit:ms]", 0, 0, 100, 0.01) : glide(0.05);
fine  = hslider("[2]fine [unit:samples]", 0, 0, 64, 1) : glide(0.05);
left  = hslider("[3]left [unit:ms]", 0, 0, 20, 0.01) : glide(0.05);
right = hslider("[4]right [unit:ms]", 0, 0, 20, 0.01) : glide(0.05);
flip  = nentry("[5]flip [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// Enough room for 120 ms and 64 samples at up to 192 kHz. At no delay the
// sound passes as it came.
late(extra) = de.fdelay(32768, min(32000, (delay + extra) * 0.001 * ma.SR + fine)) : *(1 - 2 * flip);

process = late(left), late(right);
