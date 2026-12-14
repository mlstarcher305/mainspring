// Signalbox Mix Bus
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The last thing on a whole song. Put it on the Main group, after
// everything else, and it does the four things a finished mix usually
// wants: a little glue so the parts move together, a tip of the whole
// tone brighter or darker, a wider or narrower picture, and loudness, by
// pushing the mix up against a ceiling it can never go over.
//
//   glue      how much the whole mix is held together; quiet passages come up with it
//   tone      tips the whole mix darker (negative) or brighter, up to 6 dB at the ends
//   width     0 = mono, 1 = as it is, more = wider
//   loud      how many dB the mix is pushed up against the ceiling
//   ceiling   the level nothing goes over
//   release   how fast the ceiling lets go after a peak

declare name "Mix Bus";
declare category "Dynamics";
declare description "The last thing on a whole song: glue, a tip of the tone, width, and loudness pushed up against a ceiling nothing goes over";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

glue    = hslider("[1]glue", 0.3, 0, 1, 0.01) : glide(0.02);
tone    = hslider("[2]tone", 0, -1, 1, 0.01) : glide(0.02);
width   = hslider("[3]width", 1, 0, 1.5, 0.01) : glide(0.02);
loud    = hslider("[4]loud [unit:dB]", 0, 0, 12, 0.1) : glide(0.02);
ceiling = hslider("[5]ceiling [unit:dB]", -1, -6, 0, 0.1) : ba.db2linear : glide(0.02);
release = hslider("[6]release [unit:ms]", 120, 20, 500, 1) : glide(0.02);

// Tone: the mix is split in two with a gentle slope around 700 Hz, the two
// halves are turned up and down, and they are added again (as in Tilt).
// At 0 it is left out.
tipped(x) = select2(abs(tone) > 0.005, x, low / g + (x - low) * g)
with {
    g = ba.db2linear(tone * 6);
    low = x : fi.lowpass(1, 700 * g);
};

process(l, r) = out(wl), out(wr)
with {
    tl = tipped(l);
    tr = tipped(r);

    // Glue: a slow, gentle hold on both sides together. It lets the start
    // of each hit through (30 ms) and lets go over about a third of a
    // second, and is turned up by half of what it takes.
    level = max(abs(tl), abs(tr)) : an.amp_follower_ar(0.03, 0.3) : max(1e-5) : ba.linear2db;
    start = 0 - 26 * glue;
    hold = 1 - 1 / (1 + 1.5 * glue);
    held = ba.db2linear((0 - max(0, level - start)) * hold - start * hold * 0.5);
    gl = tl * held;
    gr = tr * held;

    // Width: what the two sides share stays, what they do not is turned
    // up or down.
    mid = (gl + gr) * 0.5;
    side = (gl - gr) * 0.5 * width;
    push = ba.db2linear(loud);
    wl = (mid + side) * push;
    wr = (mid - side) * push;

    // The ceiling: the loudest of the two sides is followed, at once on
    // the way up and slowly on the way down, and both are turned down by
    // however much that is over. Because the follower is never under the
    // sound, the sound is never over the ceiling.
    drop = exp(0 - 1 / (release * 0.001 * ma.SR));
    over = max(abs(wl), abs(wr)) : (\(was, now).(max(now, was * drop))) ~ _;
    g = min(1, ceiling / max(over, 1e-9));
    out(x) = x * g;
};
