// Signalbox Compressor
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Turns loud parts down so the level is more even. When the signal goes
// above `threshold`, every extra `ratio` dB in becomes 1 dB out. `attack`
// and `release` set how fast it reacts. Both channels share one detector
// so the stereo image stays put.
//
// Sidechain: the detector listens to inputs 3 and 4, the key. With no key
// connected Signalbox feeds the track's own audio there, so it is an
// ordinary compressor. Pick another track as the key (the key menu on the
// device) and this track is turned down whenever that one plays: a bass that
// ducks under the kick, music that ducks under a voice.
//
// Written out step by step (rather than using a library compressor) so
// it is easy to read and change.

declare name "Compressor";
declare category "Dynamics";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

threshold = hslider("[1]threshold [unit:dB]", -18, -60, 0, 0.1);
ratio     = hslider("[2]ratio", 4, 1, 20, 0.1);           // 1 = no compression
// The knee softens the corner at the threshold, in dB on each side.
knee      = hslider("[3]knee [unit:dB]", 6, 0, 24, 0.1);
attack    = hslider("[4]attack [unit:ms]", 10, 0.1, 200, 0.1) / 1000;
release   = hslider("[5]release [unit:ms]", 120, 5, 2000, 1) / 1000;
// Turns the result back up to make up for the level the compressor took away.
makeup    = hslider("[6]makeup [unit:dB]", 0, 0, 24, 0.1) : glide(0.02);
// 1 = fully compressed, 0 = untouched (parallel compression in between).
mix       = hslider("[7]mix", 1, 0, 1, 0.01) : glide(0.02);

// 1. Detector: the louder of the two channels, in dB.
levelDb(l, r) = max(abs(l), abs(r)) : max(1e-6) : ba.linear2db;

// 2. Gain computer: how many dB to turn down for a given level (static
//    curve with a soft knee, from the standard textbook formula).
reductionDb(x) = select3(region, 0, softPart, hardPart)
with {
    over = x - threshold;
    region = (over > -knee / 2) + (over > knee / 2);  // 0 below, 1 in knee, 2 above
    slope = 1 - 1 / ratio;
    softPart = slope * (over + knee / 2) ^ 2 / (2 * max(knee, 0.001));
    hardPart = slope * over;
};

// 3. Smoothing: the reduction rises with the attack time and falls with the
//    release time (a one-pole filter whose speed depends on direction).
coef(t) = exp(-1 / (max(t, 0.0001) * ma.SR));
smooth(target) = target : (follow ~ _)
with {
    follow(prev, x) = select2(x > prev, coef(release), coef(attack)) : \(c).(c * prev + (1 - c) * x);
};

// How much the gain is reduced right now, in dB. The device card shows it as a meter.
gainDb(l, r) = levelDb(l, r) : reductionDb : smooth : *(-1)
             : hbargraph("[8]gain reduction [unit:dB]", -40, 0);

process(l, r, keyL, keyR) = l * wet + l * (1 - mix), r * wet + r * (1 - mix)
with {
    wet = gainDb(keyL, keyR) + makeup : ba.db2linear : *(mix);
};
