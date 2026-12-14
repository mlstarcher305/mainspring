// Signalbox Voice Strip
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// What a recorded voice usually needs, in the order it needs it, with one
// knob for each. Rumble is cut, the body and the presence are set, harsh
// "s" sounds are held down, the level is evened out so quiet words are
// heard and loud ones do not jump, and a little air goes on top. It works
// on spoken word and on singing, and on any one-voice instrument.
//
//   low cut    takes away rumble, pops and handling noise below this
//   body       the warmth of the voice, around 220 Hz, up or down
//   presence   how forward the words are, around 3.5 kHz, up or down
//   de-ess     how firmly harsh "s" and "t" sounds are held down
//   squeeze    how much the level is evened out; quiet words come up with it
//   air        a lift at the very top
//   level      output level in dB

declare name "Voice Strip";
declare category "Dynamics";
declare description "What a recorded voice needs, one knob each: low cut, body, presence, de-ess, a squeeze that evens out the level, and air";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

lowCut   = hslider("[1]low cut [unit:Hz] [scale:log]", 80, 20, 300, 1) : glide(0.02);
body     = hslider("[2]body [unit:dB]", 0, -9, 9, 0.1) : glide(0.02);
presence = hslider("[3]presence [unit:dB]", 0, -9, 9, 0.1) : glide(0.02);
deEss    = hslider("[4]de-ess", 0.3, 0, 1, 0.01) : glide(0.02);
squeeze  = hslider("[5]squeeze", 0.4, 0, 1, 0.01) : glide(0.02);
air      = hslider("[6]air [unit:dB]", 0, 0, 9, 0.1) : glide(0.02);
level    = hslider("[7]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);

// Each stage is left out altogether when its knob is at rest, so with
// everything at rest the sound is what came in.
rumble(x) = select2(lowCut > 20.5, x, x : fi.highpass(2, lowCut));
warmth = fi.peak_eq(body, 220, 180);
forward = fi.peak_eq(presence, 3500, 3000);
top(x) = select2(air > 0.05, x, x : fi.high_shelf(air, 9000));

process(l, r) = one(l), one(r)
with {
    shaped(x) = x : rumble : warmth : forward;
    sl = shaped(l);
    sr = shaped(r);

    // De-ess: how loud the top of the voice is (above 5.5 kHz) is measured,
    // and the louder it is the further a shelf over that top is pulled
    // down, up to 20 dB. Both sides share it.
    heard(x) = x : fi.highpass(2, 5500) : abs;
    sharp = max(heard(sl), heard(sr)) : an.amp_follower_ar(0.001, 0.05);
    cut = 20 * deEss * sharp / (sharp + 0.1);
    tamed(x) = select2(deEss > 0.005, x, x : fi.high_shelf(0 - cut, 5000));

    // Squeeze: one knob lowers the level it starts at and raises how hard
    // it holds, and turns the result up by about half of what it took.
    tl = tamed(sl);
    tr = tamed(sr);
    loud = max(abs(tl), abs(tr)) : an.amp_follower_ar(0.005, 0.15) : max(1e-5) : ba.linear2db;
    start = 0 - 30 * squeeze;
    hold = 1 - 1 / (1 + 3 * squeeze);
    g = ba.db2linear((0 - max(0, loud - start)) * hold - start * hold * 0.5);

    one(x) = x : shaped : tamed : *(g) : top : *(level);
};
