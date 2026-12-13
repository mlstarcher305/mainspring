// Signalbox Doubler
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes one take sound like it was sung or played twice more. Two copies
// follow the original a few hundredths of a second late, one to each side,
// and each wanders a little in time and pitch the way a second take does,
// never in a regular cycle. Thickens a voice or a guitar and makes it wide.
//
//   delay    how far behind the first copy is, in milliseconds (the second is a third later)
//   drift    how much the copies wander in time and pitch
//   spread   0 = both copies in the middle, 1 = one hard left and one hard right
//   tone     takes the top off the copies so the original stays in front
//   level    how loud the copies are next to the original

declare name "Doubler";
declare category "Modulation";
declare description "Double tracking: two copies follow a few hundredths of a second behind, one to each side, wandering in time and pitch like second takes";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

delay  = hslider("[1]delay [unit:ms]", 22, 5, 80, 0.1) : glide(0.05);
drift  = hslider("[2]drift", 0.4, 0, 1, 0.01) : glide(0.05);
spread = hslider("[3]spread", 1, 0, 1, 0.01) : glide(0.02);
tone   = hslider("[4]tone [unit:Hz] [scale:log]", 9000, 1000, 18000, 1) : glide(0.02);
level  = hslider("[5]level", 0.7, 0, 1, 0.01) : glide(0.02);

// A slow wander between -1 and 1 that does not repeat for minutes: three
// slow cycles whose lengths have nothing to do with each other.
wander(n) = (os.oscp(0.23 + 0.07 * n, n) + 0.6 * os.oscp(0.61 + 0.11 * n, 2 * n) + 0.4 * os.oscp(1.37 - 0.2 * n, 3 * n)) / 2;

// One copy: late by its delay, moving up to 4 ms either way, a little duller.
take(n) = de.fdelay(16384, late * ma.SR) : fi.lowpass(1, min(tone, ma.SR * 0.45))
with {
    late = delay * (1 + 0.37 * n) * 0.001 + 0.004 * drift * wander(n) : max(0.001);
};

// The first copy is made from the left side and goes left, the second from
// the right and goes right; with less spread each leans to the middle.
process(l, r) = l + level * (a * near + b * far), r + level * (b * near + a * far)
with {
    a = l : take(0);
    b = r : take(1);
    near = 0.5 + 0.5 * spread;
    far = 0.5 - 0.5 * spread;
};
