// Signalbox Dehum
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Takes mains hum out of a recording: the low drone from a guitar pickup,
// a ground loop or a cheap power supply. Hum sits at the pitch of the
// mains (50 Hz in most of the world, 60 Hz in the Americas) and at whole
// multiples of it, so it can be cut out with very narrow notches that
// leave the music between them alone.
//
//   mains      50 or 60 Hz
//   tune       a little above or below, for a recording that runs off speed
//   notches    how many multiples are cut: 1 is the hum alone, 8 reaches the buzz above it
//   narrow     how narrow each cut is: narrower takes less of the music but needs `tune` to be right

declare name "Dehum";
declare category "Utility";
declare description "Takes 50 or 60 Hz mains hum and the buzz above it out of a recording with narrow notches that leave the music alone";

import("stdfaust.lib");

mains   = nentry("[1]mains [style:menu{'50 Hz':0;'60 Hz':1}]", 0, 0, 1, 1);
tune    = hslider("[2]tune [unit:Hz]", 0, -2, 2, 0.01);
notches = hslider("[3]notches", 4, 1, 8, 1);
narrow  = hslider("[4]narrow", 0.5, 0, 1, 0.01);

hum = select2(mains, 50, 60) + tune;

// One notch, so many Hz wide whatever its pitch: 12 Hz at its widest, 1 Hz
// at its narrowest. The notches above `notches` pass the sound itself.
// (The settings are read once a block, not glided: sixteen notches that
// work their numbers out again for every sample cost more than twice as
// much.)
cut(n, x) = select2(n <= notches, x, x : fi.notchw(12 * pow(0.08, narrow), hum * n));

side = seq(n, 8, cut(n + 1));

process = side, side;
