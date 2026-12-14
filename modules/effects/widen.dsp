// Signalbox Widen
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes a narrow sound wide. A copy of the middle, a few milliseconds
// late, is added to one side and taken from the other, so the ears hear
// the sound spread out between the speakers. Because what one side gains
// the other loses, the two sides added together are exactly the sound that
// came in: on a phone or a club system that plays in mono nothing is lost
// and nothing is coloured. The bottom can be left in the middle, where
// bass belongs.
//
//   amount   how wide: 0 leaves the sound as it is
//   size     how late the copy is; longer is roomier, shorter is tighter
//   bass     below this pitch the sound stays in the middle

declare name "Widen";
declare category "Utility";
declare description "Makes a narrow sound wide in a way that vanishes in mono: both sides added together are exactly what came in, and the bass can stay in the middle";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

amount = hslider("[1]amount", 0.5, 0, 1, 0.01) : glide(0.02);
size   = hslider("[2]size [unit:ms]", 12, 3, 30, 0.1) : glide(0.1);
bass   = hslider("[3]bass [unit:Hz] [scale:log]", 150, 20, 600, 1) : glide(0.02);

// What is added to the left and taken from the right: the middle of the
// sound without its bottom, late by `size`.
copy(l, r) = (l + r) * 0.5 : fi.highpass(2, bass) : de.fdelay(8192, size * 0.001 * ma.SR : min(8000)) : *(amount);

process(l, r) = l + copy(l, r), r - copy(l, r);
