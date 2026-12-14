// Signalbox Dehiss
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Takes tape hiss, amp hiss and preamp noise down. Hiss is steady and
// quiet, and it is only heard when nothing louder is playing up where it
// lives, so this closes a filter over the top of the sound whenever the top
// has nothing but hiss in it and opens it the moment a cymbal, a consonant
// or a pick comes along. It listens to both sides together and moves them
// together.
//
//   threshold  a top quieter than this is taken to be hiss
//   amount     how much of the hiss is taken out
//   down to    how far down the filter comes when it closes
//   release    how fast the filter closes again after a sound
//   listen     On plays only what is being taken out, to set it by ear

declare name "Dehiss";
declare category "Utility";
declare description "Takes tape and amp hiss down by closing a filter over the top whenever there is nothing but hiss up there";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

threshold = hslider("[1]threshold [unit:dB]", -50, -80, -20, 0.1);
amount    = hslider("[2]amount", 0.8, 0, 1, 0.01) : glide(0.02);
downTo    = hslider("[3]down to [unit:Hz] [scale:log]", 2500, 500, 8000, 1);
release   = hslider("[4]release [unit:ms]", 120, 20, 1000, 1) / 1000;
listen    = nentry("[5]listen [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

top = min(18000, ma.SR * 0.4);

// How open the filter is, 0 to 1: shut while the top of the sound is under
// the threshold, wide open once it is 12 dB over.
open(l, r) = (l + r) * 0.5 : fi.highpass(2, 3500) : an.amp_follower_ar(0.002, release)
           : max(0.000001) : ba.linear2db : -(threshold) : /(12) : max(0) : min(1);

// Where the filter sits for that: from `down to` up to the top, in equal
// steps of pitch.
place(o) = downTo * pow(top / max(downTo, 1), o) : si.smooth(0.995);

// Two gentle low-passes in a row at `hz`, which may move every sample.
closed(hz) = pole : pole
with {
    c = exp(0 - 2 * ma.PI * hz / ma.SR);
    pole = *(1 - c) : + ~ *(c);
};

process(l, r) = side(l), side(r)
with {
    hz = place(open(l, r));
    side(x) = select2(listen > 0.5, x - taken, taken)
    with {
        taken = (x - closed(hz, x)) * amount;
    };
};
