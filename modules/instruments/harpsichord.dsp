// Signalbox Harpsichord
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Strings plucked by quills from a keyboard. Every key plucks up to two
// strings: one at the pitch of the key and one an octave above it, the two
// sets a harpsichord player pulls in and out with stops. A key plucks as
// hard however it is pressed, as on the real thing, unless `touch` is
// turned up. The lute stop lays felt on the strings for a short, dry,
// plucky sound, and when a key comes up its damper falls back with a small
// knock. Up to 12 notes at once.
//
//   eight     how loud the strings at the pitch of the key are (the 8 foot set)
//   four      how loud the strings an octave above are (the 4 foot set)
//   lute      felt on the strings: shorter and duller
//   bright    how sharp the quills are
//   decay     how long a middle C rings, in seconds
//   touch     how much a harder press plays louder: 0 not at all, as on a harpsichord
//   knock     how loud the damper is when a key comes up
//   volume    output level in dB

declare name "Harpsichord";
declare category "Keys";
declare description "Quill-plucked strings from a keyboard, with an octave set, a lute stop and the knock of the dampers";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

eight  = hslider("[1]eight", 1, 0, 1, 0.01) : glide(0.02);
four   = hslider("[2]four", 0.5, 0, 1, 0.01) : glide(0.02);
lute   = hslider("[3]lute", 0, 0, 1, 0.01);
bright = hslider("[4]bright", 0.7, 0, 1, 0.01);
decay  = hslider("[5]decay [unit:s]", 3, 0.2, 10, 0.01);
touch  = hslider("[6]touch", 0, 0, 1, 0.01);
knock  = hslider("[7]knock", 0.3, 0, 1, 0.01);
volume = hslider("[8]volume [unit:dB]", -8, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// How hard the quill plucks: the same for every press at `touch` 0.
pluck = 0.8 * (1 - touch) + gain * touch;

// One string at `hz`, plucked by its own quill `n`: a burst of noise as long as one swing, plucked near
// the end so it is thin and bright, going round a delay one swing long.
// Each trip takes a little of the top and a little of the level, set so the
// note has faded to a thousandth after `decay` seconds at middle C, in less
// the higher the string, much less under the felt, and at once when the
// damper falls.
string(n, hz) = struck : (+ : de.fdelay4(4096, max(2, swing - 1 - blend)) : trip) ~ _
with {
    f = max(20, min(hz, ma.SR * 0.2));
    swing = ma.SR / f;
    blend = 0.5 * max(0, min(1, 0.12 + 0.6 * lute));
    lasts = select2(gate, 0.06, decay * (1 - 0.9 * lute) * pow(2, 0 - log(f / 261.63) / log(2) / 3)) : max(0.01);
    keep = pow(0.001, 1 / (f * lasts)) : min(0.9999);
    trip = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);
    top = f * (3 + 26 * bright) * (1 - 0.6 * lute) : min(ma.SR * 0.45);
    made = sqrt(6000 / top) : max(0.7) : min(4);
    struck = no.noises(3, n) * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(1, top) : *(made)
             <: _, de.fdelay(4096, 0.07 * swing) : -;
};

// The damper falling back when the key comes up: a short dull knock, only
// once the key has been down.
damper = no.noises(3, 2) * en.ar(0.0005, 0.012, (1 - gate) * been) : fi.lowpass(2, 900) : *(knock * 0.5)
with {
    been = gate : max ~ _;
};

process = (string(0, freq) * eight + string(1, freq * 2) * four * 0.7) * pluck + damper;

// Runs once after all voices are mixed: the soundboard, the volume, and a
// soft ceiling so big chords never hard-clip.
effect = board : *(volume) : ma.tanh <: _, _
with {
    board = fi.peak_eq(4, 240, 120) : fi.peak_eq(3, 2600, 1500) : fi.highpass(1, 60);
};
