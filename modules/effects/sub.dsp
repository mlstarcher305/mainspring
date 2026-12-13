// Signalbox Sub
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Adds the octave below. It follows the lowest note of what comes in and
// makes a round tone one octave under it, and another two octaves under,
// each as loud as the playing. A bass gets weight, a guitar gets a bass
// player, a kick gets a floor. It follows one note at a time and only
// notes under `range`, so the top of a chord is left alone.
//
//   sub     how loud the tone one octave below is
//   deep    how loud the tone two octaves below is
//   tone    how round the added tones are: low is a pure hum, high has an edge
//   range   the highest note that is followed
//   dry     how loud the sound as it came is

declare name "Sub";
declare category "Pitch and voice";
declare description "Octaver: adds a round tone one and two octaves below the note being played, for weight under a bass, a guitar or a kick";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

sub   = hslider("[1]sub", 0.7, 0, 1, 0.01) : glide(0.02);
deep  = hslider("[2]deep", 0, 0, 1, 0.01) : glide(0.02);
tone  = hslider("[3]tone [unit:Hz] [scale:log]", 150, 40, 800, 1) : glide(0.05);
range = hslider("[4]range [unit:Hz] [scale:log]", 300, 60, 1000, 1) : glide(0.05);
dry   = hslider("[5]dry", 1, 0, 1, 0.01) : glide(0.02);

// The added tones. What is under `range` is followed: every time it
// crosses zero going up a switch flips, which makes a square wave at half
// the pitch, and a second switch flips with the first for half of that.
// The squares are made as loud as the playing and rounded off.
under(x) = (one * sub + two * deep) * level : fi.lowpass(2, tone)
with {
    low = x : fi.highpass(1, 20) : fi.lowpass(4, range);
    level = an.amp_follower_ar(0.005, 0.06, low);
    up = (low' <= 0) & (low > 0) & (level > 0.002);
    flip(tick) = loop ~ _ with { loop(s) = select2(tick, s, 1 - s); };
    a = flip(up);
    b = flip(a > a');
    one = 2 * a - 1;
    two = 2 * b - 1;
};

process(l, r) = l * dry + added, r * dry + added
with {
    added = under((l + r) * 0.5);
};
