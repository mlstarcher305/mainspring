// Signalbox Dynamic EQ
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An EQ band that only moves when there is something there to move. An
// ordinary cut at 3 kHz dulls a voice all the time to tame the few words
// that are harsh; this one listens to the band, leaves it alone while it is
// quiet and turns it down as it gets loud. Turned the other way it lifts a
// band only when the playing is strong there, so a kick's thump grows with
// the hard hits. Both sides move together.
//
//   frequency  the middle of the band
//   sharp      how narrow the band is
//   threshold  how loud the band must be before anything happens
//   amount     the most the band is moved: under 0 cuts it, over 0 lifts it.
//              It gets there when the band is 12 dB over the threshold
//   attack     how fast the band moves when it gets loud
//   release    how fast it comes back
//   listen     Everything, or The band by itself to find the place

declare name "Dynamic EQ";
declare category "EQ and filter";
declare description "An EQ band that only moves when that part of the sound is loud: tames a harsh note or a boom when it happens and leaves the rest alone";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

frequency = hslider("[1]frequency [unit:Hz] [scale:log]", 3000, 30, 16000, 1) : glide(0.02);
sharp     = hslider("[2]sharp", 2, 0.5, 10, 0.01) : glide(0.02);
threshold = hslider("[3]threshold [unit:dB]", -30, -70, 0, 0.1);
amount    = hslider("[4]amount [unit:dB]", -6, -18, 18, 0.1);
attack    = hslider("[5]attack [unit:ms]", 5, 0.1, 100, 0.1) * 0.001;
release   = hslider("[6]release [unit:ms]", 120, 5, 2000, 1) * 0.001;
listen    = nentry("[7]listen [style:menu{'Everything':0;'The band':1}]", 0, 0, 1, 1);
moved     = hbargraph("[8]moved [unit:dB]", -18, 18);

// The band by itself, as loud in its middle as it is in the sound.
hz = min(frequency, ma.SR * 0.45);
band = fi.resonbp(hz, sharp, 1 / sharp);

// How far over the threshold the band is, as 0 to 1 over 12 dB.
over(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.0005, 0.02) : max(0.000001) : ba.linear2db
           : -(threshold) : /(12) : max(0) : min(1) : si.onePoleSwitching(attack, release);

process(l, r) = out(l, bl), out(r, br)
with {
    bl = band(l);
    br = band(r);
    by = amount * over(bl, br);
    more = ba.db2linear(by) - 1 : attach(_, by : moved);
    out(x, b) = select2(listen > 0.5, x + b * more, b);
};
