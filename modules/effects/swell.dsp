// Signalbox Swell
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Takes the start off every note and fades it in, as a guitarist does with
// a volume pedal or the little finger on the volume knob. Plucked and struck
// sounds lose their attack and come up like bowed strings. A new note is
// noticed when the playing starts after a gap, or jumps up in level while
// the last note is still ringing.
//
//   attack     how long each note takes to come up, in milliseconds
//   threshold  how loud the playing must be to count as a note
//   retrigger  how big a jump in level counts as a new note over a ringing one (0 = never)
//   depth      how far down a note starts: 1 = from silence

declare name "Swell";
declare category "Dynamics";
declare description "Fades in every note, like riding a volume pedal: plucked and struck sounds lose their attack and come up like bowed strings";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

attack    = hslider("[1]attack [unit:ms]", 250, 10, 3000, 1);
threshold = hslider("[2]threshold [unit:dB]", -45, -70, -10, 0.1) : ba.db2linear;
retrigger = hslider("[3]retrigger", 0.6, 0, 1, 0.01);
depth     = hslider("[4]depth", 1, 0, 1, 0.01) : glide(0.02);

// How far a note has come up, 0 to 1, from the playing itself.
rise(l, r) = climb ~ _
with {
    loud = max(abs(l), abs(r));
    quick = loud : an.amp_follower_ar(0.0005, 0.02);
    slow = loud : an.amp_follower_ar(0.03, 0.2);
    // Playing: on above the threshold, off again under half of it.
    playing = (\(was).((quick > threshold) | (was & (quick > threshold * 0.5)))) ~ _;
    // A jump: the level now is well over what it has been lately.
    over = quick > slow * (1.5 + 6 * (1 - retrigger)) + threshold;
    jump = (retrigger > 0) & over & (1 - over');
    step = 1 / (attack * 0.001 * ma.SR);
    climb(was) = select2(playing & (1 - jump), 0, min(1, was + step));
};

// A gentle start to the fade, and a couple of milliseconds of smoothing so
// dropping back to the bottom never clicks.
level(l, r) = 1 - depth * (1 - up * up) : si.smooth(ba.tau2pole(0.002))
with {
    up = rise(l, r);
};

process(l, r) = l * g, r * g
with {
    g = level(l, r);
};
