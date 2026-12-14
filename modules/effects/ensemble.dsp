// Signalbox Ensemble
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The chorus of a 1970s string machine, the thing that turns one plain
// sawtooth into a whole string section. Three copies of the sound go
// through short delays that move a third of a cycle apart from each other,
// and each delay is moved by two cycles at once: a slow one that drifts
// and a fast one that shimmers. Because the three are spread evenly the
// wobble of any one is hidden by the other two, so it sounds thick and not
// seasick. Put it after Strings, Supersaw, Organ or an electric piano.
//
//   drift     how far the slow cycle moves the copies
//   shimmer   how far the fast cycle moves them
//   speed     how fast both cycles go; 1 is the classic setting
//   width     0 = the same on both sides, 1 = the copies spread left and right
//   mix       0 = the original only, 1 = the copies only, as on a string machine

declare name "Ensemble";
declare category "Modulation";
declare description "The three-voice chorus of a 1970s string machine: a slow drift and a fast shimmer on three copies a third of a cycle apart, thick and wide";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

drift   = hslider("[1]drift", 0.6, 0, 1, 0.01) : glide(0.05);
shimmer = hslider("[2]shimmer", 0.5, 0, 1, 0.01) : glide(0.05);
speed   = hslider("[3]speed", 1, 0.25, 4, 0.01) : glide(0.05);
width   = hslider("[4]width", 1, 0, 1, 0.01) : glide(0.05);
mix     = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

// The two cycles, counted once and read by each copy at its own point.
counter(hz) = (+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ _;
slow = counter(0.63 * speed);
fast = counter(6.1 * speed);

// A copy: about 9 ms late, moved up to 2.4 ms either way by the slow cycle
// and a tenth of that by the fast one, which at ten times the speed bends
// the pitch as far.
copy(at) = de.fdelay(2048, (0.009 + 0.0024 * drift * sin(2 * ma.PI * (slow + at)) + 0.00024 * shimmer * sin(2 * ma.PI * (fast + at))) * ma.SR);

// The copies are made from both sides together and dealt out again: the
// first to the left, the third to the right, the second to both. With
// width 0 every copy goes to both.
process(l, r) = l * (1 - mix) + left * mix, r * (1 - mix) + right * mix
with {
    in = (l + r) * 0.5;
    a = in : copy(0);
    b = in : copy(1 / 3);
    c = in : copy(2 / 3);
    all = (a + b + c) * 0.577;
    left = all * (1 - width) + (a + 0.7 * b) * 0.82 * width;
    right = all * (1 - width) + (c + 0.7 * b) * 0.82 * width;
};
