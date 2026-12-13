// Signalbox Multiband
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Three compressors, one each for the lows, the middle and the top. The sound
// is split at two frequencies, each part is evened out on its own, and the
// parts are added back together. A loud kick then turns down only the lows
// and leaves the voice alone; a harsh top is tamed without dulling the rest.
// With every threshold at 0 and the gains at 0 the sound passes unchanged in
// level at every pitch.
//
//   low split, high split   where the three parts meet
//   low/mid/high threshold  the level above which that part is turned down
//   ratio                   how hard: above the threshold, `ratio` dB in is 1 dB out
//   attack, release         how fast every part reacts
//   low/mid/high gain       each part's level afterwards
//   mix                     1 = compressed, 0 = untouched
//
// The splits do not glide: turning one while sound plays can tick.

declare name "Multiband";
declare category "Dynamics";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

lowSplit  = hslider("[01]low split [unit:Hz] [scale:log]", 200, 60, 1000, 1);
highSplit = hslider("[02]high split [unit:Hz] [scale:log]", 3000, 1200, 12000, 1);
lowThr    = hslider("[03]low threshold [unit:dB]", -24, -60, 0, 0.1);
midThr    = hslider("[04]mid threshold [unit:dB]", -24, -60, 0, 0.1);
highThr   = hslider("[05]high threshold [unit:dB]", -24, -60, 0, 0.1);
ratio     = hslider("[06]ratio", 3, 1, 10, 0.1);
attack    = hslider("[07]attack [unit:ms]", 15, 0.1, 200, 0.1) / 1000;
release   = hslider("[08]release [unit:ms]", 150, 5, 2000, 1) / 1000;
lowGain   = hslider("[09]low gain [unit:dB]", 0, -12, 12, 0.1) : glide(0.02);
midGain   = hslider("[10]mid gain [unit:dB]", 0, -12, 12, 0.1) : glide(0.02);
highGain  = hslider("[11]high gain [unit:dB]", 0, -12, 12, 0.1) : glide(0.02);
mix       = hslider("[12]mix", 1, 0, 1, 0.01) : glide(0.02);

// The three parts of one side. The lows also pass through both halves of the
// upper split, which changes nothing but their timing, so that all three
// line up and add back to the original level at every pitch.
split = _ <: (fi.lowpassLR4(lowSplit) <: fi.lowpassLR4(highSplit), fi.highpassLR4(highSplit) :> _),
             (fi.highpassLR4(lowSplit) <: fi.lowpassLR4(highSplit), fi.highpassLR4(highSplit));

// How far a part at level `x` dB is turned down, with a knee of 6 dB.
knee = 6;
reductionDb(thr, x) = select3(region, 0, softPart, hardPart)
with {
    over = x - thr;
    region = (over > -knee / 2) + (over > knee / 2);
    slope = 1 - 1 / ratio;
    softPart = slope * (over + knee / 2) ^ 2 / (2 * knee);
    hardPart = slope * over;
};
coef(t) = exp(-1 / (max(t, 0.0001) * ma.SR));
smooth(target) = target : (follow ~ _)
with {
    follow(prev, x) = select2(x > prev, coef(release), coef(attack)) : \(c).(c * prev + (1 - c) * x);
};
// One part of both sides: the louder side sets how far both are turned down.
squeeze(thr, l, r) = max(abs(l), abs(r)) : max(1e-6) : ba.linear2db : reductionDb(thr) : smooth : *(-1);

process(l, r) = out(l, ll, lm, lh), out(r, rl, rm, rh)
with {
    ll = l : split : _, !, !;
    lm = l : split : !, _, !;
    lh = l : split : !, !, _;
    rl = r : split : _, !, !;
    rm = r : split : !, _, !;
    rh = r : split : !, !, _;
    gl = squeeze(lowThr, ll, rl) : hbargraph("[13]low reduction [unit:dB]", -30, 0) : +(lowGain) : ba.db2linear;
    gm = squeeze(midThr, lm, rm) : hbargraph("[14]mid reduction [unit:dB]", -30, 0) : +(midGain) : ba.db2linear;
    gh = squeeze(highThr, lh, rh) : hbargraph("[15]high reduction [unit:dB]", -30, 0) : +(highGain) : ba.db2linear;
    // The untouched sound for the mix is the three parts added back, so it
    // lines up in time with the compressed one.
    out(x, a, b, c) = (a * gl + b * gm + c * gh) * mix + (a + b + c) * (1 - mix);
};
