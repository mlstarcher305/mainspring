// Signalbox Utility
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The small jobs of a mix in one place: level, balance, how wide the stereo
// picture is, mono for the lows, and fixes for a recording whose sides are
// the wrong way round or out of phase.
//
//   gain        level in dB
//   balance     -1 = only the left side, 0 = both, 1 = only the right
//   width       0 = mono, 1 = as it came, 2 = twice as wide
//   mono below  the lows under this pitch are made mono (0 = off)
//   flip left   1 = turns the left side upside down
//   flip right  1 = turns the right side upside down
//   swap        1 = left and right change places

declare name "Utility";
declare category "Utility";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

gain      = hslider("[1]gain [unit:dB]", 0, -60, 24, 0.1) : ba.db2linear : glide(0.02);
balance   = hslider("[2]balance", 0, -1, 1, 0.01) : glide(0.02);
width     = hslider("[3]width", 1, 0, 2, 0.01) : glide(0.02);
monoBelow = hslider("[4]mono below [unit:Hz]", 0, 0, 500, 1);
flipLeft  = nentry("[5]flip left [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
flipRight = nentry("[6]flip right [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
swap      = nentry("[7]swap [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);

// 1 or -1, moved over a few milliseconds so a flip does not click.
sign(flip) = 1 - 2 * flip : glide(0.005);
flips(l, r) = l * sign(flipLeft), r * sign(flipRight);

swapped(l, r) = l * (1 - s) + r * s, r * (1 - s) + l * s
with {
    s = swap : glide(0.005);
};

// What the sides share (mid) and where they differ (side). Width scales the
// difference; "mono below" takes the difference out of the lows.
spread(l, r) = mid + side, mid - side
with {
    mid = (l + r) * 0.5;
    apart = (l - r) * 0.5 * width;
    side = select2(monoBelow >= 1, apart, apart : fi.highpass(2, max(monoBelow, 10)));
};

// Turning towards one side only turns the other down.
levels(l, r) = l * min(1, 1 - balance) * gain, r * min(1, 1 + balance) * gain;

process = flips : swapped : spread : levels;
