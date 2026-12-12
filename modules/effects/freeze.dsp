// Signalbox Freeze
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Holds the last moment of sound for as long as you like. While `freeze` is
// off it only listens. Turn it on and the last `length` of what it heard
// goes round and round, in two overlapping grains so there is no seam: a
// chord becomes a pad, a word becomes a drone, and you can play over it.
// Put `freeze` on a controller button or an automation lane.
//
//   freeze  1 = hold what was just heard, 0 = let go
//   length  how much of the sound is held; short buzzes, long keeps the movement
//   fade    how long the held sound takes to come in and to go
//   live    how loud the live sound stays while frozen (0 = only the held sound)
//   level   how loud the held sound is

declare name "Freeze";
declare category "Performance";

import("stdfaust.lib");

freeze = nentry("[1]freeze [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
length = hslider("[2]length [unit:ms]", 300, 50, 1000, 1) * 0.001;
fade   = hslider("[3]fade [unit:ms]", 100, 5, 5000, 1) * 0.001;
live   = hslider("[4]live", 1, 0, 1, 0.01) : si.smoo;
level  = hslider("[5]level [unit:dB]", 0, -24, 6, 0.1) : ba.db2linear : si.smoo;

// Room for a second of sound at any sample rate up to 192 kHz.
size = 262144;

// How much of the held sound is heard, 0 to 1: a straight ramp that takes
// `fade` seconds each way.
amount = (\(was).(was + max(0 - step, min(step, (freeze > 0.5) - was)))) ~ _
with {
    step = 1 / (fade * ma.SR);
};

// Recording stops while anything of the held sound can still be heard, so
// the fade out is of the same sound that was frozen.
holding = (freeze > 0.5) | (amount > 0);

// Where the next sample is written. It stands still while holding.
head = (+(1 - holding) : %(size)) ~ _;

// The held stretch in samples, and where one grain is in it (0 to 1). The
// other grain is always half a stretch away.
stretch = int(length * ma.SR) : min(size / 2) : max(64);
place = os.phasor(1, 1 / length);

// One grain of one side. Each side keeps a recording of itself; while
// holding, what comes in is written to a spare place at the end instead.
// A grain is silent where it jumps back and loudest in the middle, and two
// of them half a stretch apart keep the same loudness all the way round.
grain(p, x) = rwtable(size + 1, 0.0, select2(holding, head, size), x, at) * sin(ma.PI * p)
with {
    at = (head - stretch + int(p * stretch) + size) % size;
};

held(x) = grain(place, x) + grain(ma.frac(place + 0.5), x);

side(x) = x * (1 - amount * (1 - live)) + held(x) * amount * level;

process = side, side;
