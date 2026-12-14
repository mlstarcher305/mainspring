// Signalbox Mandolin
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Strings in pairs, picked hard. Every key plays two strings tuned almost
// alike, and the small difference between them is the shimmer of a
// mandolin, a bouzouki or a twelve-string. A note that is short is one
// stroke of the pick; hold a key and the pick starts going back and forth
// on it, the tremolo that lets these instruments sing a long note. Up to 8
// notes at once.
//
//   bright    how bright the pick is; harder notes are brighter
//   ring      how long a stroke rings, in seconds
//   pair      how far apart the two strings of a pair are tuned, in cents
//   tremolo   how many strokes a second on a held key; 0 is one stroke and no more
//   wait      how long a key is held before the tremolo starts
//   body      how much of the small wooden box there is
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Mandolin";
declare category "Plucked";
declare description "Strings in pairs, picked hard: mandolin, bouzouki and twelve-string, with a tremolo that starts by itself on held notes";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up picks that note brighter.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bright  = hslider("[1]bright", 0.7, 0, 1, 0.01);
ring    = hslider("[2]ring [unit:s]", 2.5, 0.1, 10, 0.01);
pair    = hslider("[3]pair [unit:cent]", 5, 0, 25, 0.1);
tremolo = hslider("[4]tremolo [unit:Hz]", 12, 0, 20, 0.1);
wait    = hslider("[5]wait [unit:s]", 0.3, 0, 2, 0.01);
body    = hslider("[6]body", 0.5, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.2, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The strokes: one as the key goes down, and once the key has been held
// for `wait`, one more every so often for as long as it stays down.
down = gate > gate';
heldFor = (+(1 / ma.SR) : *(gate)) ~ _;
going = gate * (tremolo > 0) * (heldFor > wait);
count = (+(tremolo / ma.SR) : \(x).(x - (x >= 1))) ~ *(going);
stroke = down + going * (count < count') : min(1);
since = (+(1 / ma.SR) : *(1 - stroke)) ~ _;
been = gate : max ~ _;
picking = (since < 0.002) * been;

hard = max(0, min(1, bright + timbre));

// One string of the pair: each stroke is a swing's worth of noise, with
// the notch of a pick near the bridge, into a string that goes round and
// round losing a little each trip.
string(n, cents) = pluck : loop
with {
    f = max(20, min(freq, ma.SR * 0.2)) * pow(2, cents / 1200);
    swing = ma.SR / f;
    lasts = select2(gate, release, ring * pow(2, 0 - log(f / 440) / log(2) / 3)) : max(0.01);
    keep = pow(0.001, 1 / (f * lasts)) : min(0.9999);
    blend = 0.12;
    trip = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);
    top = f * (2 + 22 * hard * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
    made = sqrt(6000 / top) : max(0.7) : min(4);
    pluck = no.noises(2, n) * en.ar(0.0005, 1 / f + 0.001, picking) : fi.lowpass(1, top) : *(made)
          <: _, de.fdelay(8192, 0.12 * swing) : -;
    loop = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _;
};

process = (string(0, 0 - pair * 0.5) + string(1, pair * 0.5)) * gain * 0.4;

// Runs once after all voices are mixed: the box (small, so it rings higher
// than a guitar's), the volume and a soft ceiling so chords never hard-clip.
effect = box : *(volume) : ma.tanh <: _, _
with {
    box = fi.peak_eq(body * 8, 290, 110) : fi.peak_eq(body * 6, 620, 200);
};
