// Signalbox Bass Enhancer
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes bass heard on speakers that cannot play it. The bottom of the sound
// is taken aside, pushed until it grows overtones above itself, and those
// are added back. A phone or a laptop cannot move enough air for a 50 Hz
// note, but it plays that note's overtones at 100 and 150 Hz, and the ear
// fills in the note under them. On big speakers the same overtones make a
// bass line easier to follow. The real bottom can be left in, turned down,
// or taken out to save headroom.
//
//   frequency  only what is below this is used to make overtones
//   drive      how hard that part is pushed: more drive, more overtones
//   amount     how much of the new overtones is added
//   low        how much of the real bottom stays: 1 all of it, 0 none
//   listen     On plays only what is being added, to set it by ear

declare name "Bass Enhancer";
declare category "EQ and filter";
declare description "Adds overtones above the bass so it is heard on small speakers that cannot play the bottom itself";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

frequency = hslider("[1]frequency [unit:Hz] [scale:log]", 90, 40, 250, 1) : glide(0.05);
drive     = hslider("[2]drive", 0.5, 0, 1, 0.01) : glide(0.02);
amount    = hslider("[3]amount", 0.4, 0, 1, 0.01) : glide(0.02);
low       = hslider("[4]low", 1, 0, 1, 0.01) : glide(0.02);
listen    = nentry("[5]listen [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// The bottom of one side.
bottom = fi.lowpass(2, frequency);

// What is added for one side. The bend is lopsided however hard it is
// pushed, so there is an overtone an octave up as well as the one above it
// (an even bend would skip every other one). The filters after it drop the note that made the overtones
// and the fizz far above them, and keep the few that carry the pitch.
added = bottom : *(push) : bend : fi.highpass(4, frequency) : fi.lowpass(2, frequency * 6) : *(amount * 1.6 / sqrt(push))
with {
    push = 1.5 + drive * 8;
    bend(x) = (ma.tanh(x) <: _, (_ <: *) : _, *(0.6) : +) * 0.7;
};

process = side, side
with {
    // The sound with its bottom, without it, or anywhere between.
    kept = _ <: *(low), (fi.highpass(4, frequency) : *(1 - low)) : +;
    side = _ <: kept, added : out;
    out(dry, extra) = select2(listen > 0.5, dry + extra, extra);
};
