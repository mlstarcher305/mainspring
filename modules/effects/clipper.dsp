// Signalbox Clipper
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Cuts the tops off peaks. A limiter turns the whole sound down for a
// moment when a peak comes; a clipper leaves everything alone except the
// peak itself, which it flattens. On drums that is often the better trade:
// the hit loses a tip nobody hears, nothing pumps, and the track can go
// louder. It adds no delay. Pushed hard it is a distortion.
//
//   gain     turns the sound up into the clipper
//   ceiling  the level nothing gets past
//   soft     0 cuts flat at the ceiling; higher starts rounding the peak off below it
//   level    turns the result up or down afterwards
//   listen   On plays only what is being cut off, to set it by ear

declare name "Clipper";
declare category "Dynamics";
declare description "Cuts the tops off peaks so drums and whole mixes can go louder with no pumping and no delay";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

gain    = hslider("[1]gain [unit:dB]", 0, 0, 24, 0.1) : ba.db2linear : glide(0.02);
ceiling = hslider("[2]ceiling [unit:dB]", -3, -24, 0, 0.1) : ba.db2linear : glide(0.02);
soft    = hslider("[3]soft", 0.3, 0, 1, 0.01) : glide(0.02);
level   = hslider("[4]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);
listen  = nentry("[5]listen [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// One sample, cut. Below the knee it passes as it is; from the knee up it
// bends over and never reaches past the ceiling. With `soft` at 0 the knee
// is the ceiling itself, which is a flat cut.
cut(x) = ma.signum(x) * ceiling * select2(u > knee, u, knee + room * ma.tanh((u - knee) / room))
with {
    u = abs(x) / ceiling;
    knee = 1 - 0.8 * soft;
    room = max(1 - knee, 0.000001);
};

process = side, side
with {
    side = *(gain) <: cut, _ : out;
    out(done, pushed) = select2(listen > 0.5, done, pushed - done) * level;
};
