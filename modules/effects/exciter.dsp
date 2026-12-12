// Signalbox Exciter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Adds air and presence that an EQ cannot, because it was never recorded:
// the top of the sound is taken aside, pushed until it grows new overtones
// above itself, and a little of only those is added back. A dull voice or
// an old sample opens up; too much is harsh, so start low.
//
//   frequency  only what is above this is used to make overtones
//   drive      how hard that part is pushed: more drive, more overtones
//   amount     how much of the new overtones is added
//   listen     On plays only what is being added, to set it by ear

declare name "Exciter";
declare category "EQ and filter";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

frequency = hslider("[1]frequency [unit:Hz] [scale:log]", 3000, 1000, 10000, 1) : glide(0.05);
drive     = hslider("[2]drive", 0.5, 0, 1, 0.01) : glide(0.02);
amount    = hslider("[3]amount", 0.3, 0, 1, 0.01) : glide(0.02);
listen    = nentry("[4]listen [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// What is added for one side. The bend is lopsided, so the overtones start
// an octave up (a smooth, even bend would only give the harsher odd ones),
// and the second filter keeps the new overtones and drops what made them.
added = fi.highpass(2, frequency) : *(push) : bend : fi.highpass(4, frequency * 2) : *(amount * 1.2 / sqrt(push))
with {
    push = 1 + drive * 7;
    bend(x) = ma.tanh(x + 0.6 * abs(x));
};

process = side, side
with {
    side = _ <: _, added : out;
    out(dry, extra) = select2(listen > 0.5, dry + extra, extra);
};
