// Signalbox Mid Side
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Splits a stereo sound into its middle (what the two sides share: usually
// the voice, the bass, the kick) and its sides (what differs between them:
// the room, the width), and lets you set each by itself. Turn the middle
// down to bring out the room, clear the lows out of the sides so the bass
// sits still, add air to the sides only, or listen to one alone to hear
// what is there.
//
//   mid            level of the middle in dB
//   side           level of the sides in dB
//   side low cut   takes the lows out of the sides below this pitch; 20 = off
//   side air       lifts or lowers the top of the sides, in dB
//   listen         the whole sound, only the middle, or only the sides

declare name "Mid Side";
declare category "Utility";
declare description "Sets the middle and the sides of a stereo sound apart: their levels, the lows and the air of the sides, and a listen to either alone";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

mid    = hslider("[1]mid [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);
side   = hslider("[2]side [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);
lowCut = hslider("[3]side low cut [unit:Hz] [scale:log]", 20, 20, 1000, 1);
air    = hslider("[4]side air [unit:dB]", 0, -12, 12, 0.1);
listen = nentry("[5]listen [style:menu{'Everything':0;'Middle':1;'Sides':2}]", 0, 0, 2, 1);

// At 20 the low cut is out of the way altogether, and so is the air at 0,
// so nothing is changed until a knob is turned.
cut(x) = select2(lowCut > 20.5, x, x : fi.highpass(2, lowCut));
lift(x) = select2(abs(air) > 0.05, x, x : fi.high_shelf(air, 6000));
sides = cut : lift : *(side);

process(l, r) = out
with {
    m = (l + r) * 0.5 * mid;
    s = (l - r) * 0.5 : sides;
    // Alone, the sides are heard the same in both ears.
    out = ba.selectn(3, listen, m + s, m, s), ba.selectn(3, listen, m - s, m, s);
};
