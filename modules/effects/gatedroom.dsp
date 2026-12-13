// Signalbox Gated Room
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The big drum sound of the 1980s: a loud room that is cut off before it
// can ring out. Every hit opens a gate on the room's sound; the room roars
// for as long as `hold` says and is then shut, so the drums are huge and the
// gaps between them stay clean. Made for snares and toms, and good on
// anything short and loud.
//
//   threshold  how loud the playing must be to open the gate
//   hold       how long the room is heard after the playing drops under the threshold
//   fade       how fast the gate shuts
//   size       how big and dense the room is
//   tone       how bright the room is
//   mix        0 = only the playing, 1 = only the room

declare name "Gated Room";
declare category "Delay and reverb";
declare description "Gated reverb: every hit opens a big room that is cut off a moment later, the 1980s drum sound";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

threshold = hslider("[1]threshold [unit:dB]", -30, -60, 0, 0.1) : ba.db2linear;
hold      = hslider("[2]hold [unit:ms]", 180, 20, 1000, 1);
fade      = hslider("[3]fade [unit:ms]", 25, 2, 400, 1);
size      = hslider("[4]size", 0.6, 0, 1, 0.01);
tone      = hslider("[5]tone [unit:Hz] [scale:log]", 7000, 1500, 18000, 1);
mix       = hslider("[6]mix", 0.35, 0, 1, 0.01) : glide(0.02);

// The room rings far longer than the gate is ever open, so what is heard
// through the gate is a steady roar and not a tail.
room = re.zita_rev1_stereo(10, 200, min(tone, ma.SR * 0.45), ring * 1.2, ring, 192000)
with {
    ring = 1.2 + 4 * size;
};

// The gate, from the playing itself. While the playing is over the
// threshold a count is kept full; under it, the count runs down, and the
// gate is open for as long as there is any count left. It opens in a
// millisecond and shuts over `fade`.
gate(l, r) = open : shape
with {
    loud = max(abs(l), abs(r)) : an.amp_follower_ar(0.0005, 0.005);
    full = hold * 0.001 * ma.SR;
    count = (\(left).(select2(loud > threshold, max(0, left - 1), full))) ~ _;
    open = count > 0;
    shape = (\(was, to).(was + (to - was) * select2(to > was, down, up))) ~ _
    with {
        up = 1 - exp(0 - 1 / (0.001 * ma.SR));
        down = 1 - exp(0 - 3 / (fade * 0.001 * ma.SR));
    };
};

process = _, _ <: room, gate, _, _ : (\(wl, wr, g, l, r).(l * (1 - mix) + wl * 1.5 * g * mix, r * (1 - mix) + wr * 1.5 * g * mix));
