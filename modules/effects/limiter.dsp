// Signalbox Limiter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stops the level going over a ceiling, so a mix can be made louder without
// clipping. Put it last on a group. It looks 5 ms ahead: the sound is
// delayed by that much while the detector hears it early, so the gain is
// already down when a peak arrives (Signalbox makes up for the delay).
//
//   gain     turns the sound up into the limiter
//   ceiling  the level nothing gets past
//   release  how fast the gain comes back after a peak

declare name "Limiter";
declare category "Dynamics";
// Tells Signalbox how late the output is, so other tracks are lined up with it.
declare latency_sec "0.005";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

gain    = hslider("[1]gain [unit:dB]", 0, 0, 24, 0.1) : ba.db2linear : glide(0.02);
ceiling = hslider("[2]ceiling [unit:dB]", -1, -12, 0, 0.1) : ba.db2linear : glide(0.02);
release = hslider("[3]release [unit:ms]", 80, 5, 1000, 1) / 1000;

ahead = 0.005;                       // seconds the detector is ahead of the sound
lookahead = de.delay(1024, int(ahead * ma.SR + 0.5) : min(1023));

// The level of the louder side, rising within a millisecond and falling
// with the release time.
level(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.001, release);

// How much to turn down so that level lands on the ceiling (never up).
turnDown(lev) = min(1, ceiling / max(lev, 0.000001));

limit(l, r) = (l : lookahead) * g, (r : lookahead) * g
with {
    g = turnDown(level(l, r));
};

// What the smoothing lets through for a moment is cut flat at the ceiling.
cut = max(0 - ceiling) : min(ceiling);

process = *(gain), *(gain) : limit : cut, cut;
