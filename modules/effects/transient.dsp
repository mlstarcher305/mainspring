// Signalbox Transient Shaper
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Changes the start and the tail of each hit separately. More attack makes
// drums punch through; less softens them. More sustain brings up the ring
// and the room; less tightens a boomy drum. Unlike a compressor it has no
// threshold: it works the same on quiet and loud hits.
//
//   attack   how much louder (or quieter) the start of each hit is, in dB
//   sustain  how much louder (or quieter) the tail of each hit is, in dB
//   gain     output level in dB

declare name "Transient Shaper";
declare category "Dynamics";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

attack  = hslider("[1]attack [unit:dB]", 0, -15, 15, 0.1) : glide(0.02);
sustain = hslider("[2]sustain [unit:dB]", 0, -15, 15, 0.1) : glide(0.02);
gain    = hslider("[3]gain [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);

process(l, r) = l * g, r * g
with {
    level = max(abs(l), abs(r));
    // Three followers of the same level. During a hit's start the quick one
    // is ahead of the one that rises slowly; during its tail the one that
    // falls slowly is ahead of the quick one.
    quick  = level : an.amp_follower_ar(0.001, 0.06);
    rising = level : an.amp_follower_ar(0.04, 0.06);
    linger = level : an.amp_follower_ar(0.001, 0.6);
    least = 1e-5;
    // Each is 0 to 1: how much of the moment is start, how much is tail.
    start = (quick - rising) / max(quick, least) : max(0) : min(1);
    tail  = (linger - quick) / max(linger, least) : max(0) : min(1);
    g = ba.db2linear(attack * start + sustain * tail) * gain : si.smooth(ba.tau2pole(0.002));
};
