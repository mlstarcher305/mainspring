// Signalbox Tilt
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One knob for brighter or darker. The sound is tipped like a seesaw around
// the pivot: turning up lifts everything above it and lowers everything
// below by the same number of dB, turning down does the opposite, and the
// pivot itself stays as loud as it was. Quicker than an EQ when a sound is
// right but sits too dull or too thin in the mix.
//
//   tilt    how many dB the top goes up and the bottom down; negative is darker
//   pivot   the pitch that stays as it is

declare name "Tilt";
declare category "EQ and filter";
declare description "One knob for brighter or darker: tips the sound around a pivot, the top up and the bottom down by the same amount or the other way";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

tilt  = hslider("[1]tilt [unit:dB]", 0, -12, 12, 0.1) : glide(0.02);
pivot = hslider("[2]pivot [unit:Hz] [scale:log]", 700, 200, 3000, 1) : glide(0.02);

// The sound is split in two with a gentle slope, the two halves are turned
// up and down, and they are added again. The split sits at the pivot times
// the gain, which is where the two halves together come out as loud as
// they went in at the pivot.
side(x) = low * (1 / gain) + (x - low) * gain
with {
    gain = ba.db2linear(tilt);
    low = x : fi.lowpass(1, pivot * gain : max(20) : min(ma.SR * 0.45));
};

process = side, side;
