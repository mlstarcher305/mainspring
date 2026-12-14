// Signalbox Pizzicato
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Orchestral strings plucked with the finger: the short, round "plink" of
// violins, the "pom" of cellos and basses. Each key is a string on the body
// of the instrument you choose, and a second player can pluck along, a
// touch late and a touch out of tune, which is what makes a section sound
// like a section. Hard notes can snap the string back against the
// fingerboard. Up to 8 notes at once.
//
//   body      whose body the strings sit on: violins, violas, cellos or basses
//   ring      how long a note rings, in seconds; pizzicato is short
//   bright    how bright the pluck is; harder notes are brighter
//   section   how much of a second player there is
//   apart     how far out of tune the second player is, in cents
//   loose     how late the second player is, in milliseconds
//   snap      how much hard notes slap the fingerboard
//   release   how fast a finger stops the string when the key comes up
//   volume    output level in dB

declare name "Pizzicato";
declare category "Plucked";
declare description "Orchestral strings plucked with the finger, on the body of violins, violas, cellos or basses, with a second player a touch late and out of tune";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up plucks that note brighter.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

body    = nentry("[1]body [style:menu{'Violins':0;'Violas':1;'Cellos':2;'Basses':3}]", 0, 0, 3, 1);
ring    = hslider("[2]ring [unit:s]", 0.7, 0.1, 5, 0.01);
bright  = hslider("[3]bright", 0.45, 0, 1, 0.01);
section = hslider("[4]section", 0.7, 0, 1, 0.01);
apart   = hslider("[5]apart [unit:cent]", 7, 0, 30, 0.1);
loose   = hslider("[6]loose [unit:ms]", 12, 0, 40, 0.1);
snap    = hslider("[7]snap", 0, 0, 1, 0.01);
release = hslider("[8]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume  = hslider("[9]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

hard = max(0, min(1, bright + timbre));

// One player: a pluck of noise as long as one swing of the string, with
// the notch of a finger a fifth of the way along, into a string that goes
// round and round losing a little each trip. The flesh of a finger is
// soft, so the top is lower than a pick's would be.
player(n, cents) = pluck : string
with {
    f = max(20, min(freq, ma.SR * 0.2)) * pow(2, cents / 1200);
    swing = ma.SR / f;
    lasts = select2(gate, release, ring * pow(2, 0 - log(f / 261.63) / log(2) / 3)) : max(0.01);
    keep = pow(0.001, 1 / (f * lasts)) : min(0.9999);
    blend = 0.22;
    trip = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);
    top = f * (1.2 + 12 * hard * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
    made = sqrt(4000 / top) : max(0.7) : min(4);
    pluck = no.noises(3, n) * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(1, top) : *(made)
          <: _, de.fdelay(8192, 0.2 * swing) : -;
    string = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _;
};

// The second player hears the first and is a moment behind.
second = player(1, apart) : de.delay(2048, int(loose * 0.001 * ma.SR)) : *(section);

// The snap: the string let go from so far that it hits the wood. Only hard
// notes do it.
slap = no.noises(3, 2) * en.ar(0.0002, 0.007, gate) : fi.highpass(1, 1800) : *(snap * max(0, gain - 0.5) * 3);

process = (player(0, 0) + second + slap) * gain * 0.6;

// Runs once after all voices are mixed: the body (the same few rings on
// every note, lower for the bigger instruments), the volume and a soft
// ceiling so chords never hard-clip.
effect = wood : *(volume) : ma.tanh <: _, _
with {
    size = ba.selectn(4, body, 1, 0.75, 0.42, 0.21);
    ringing(hz, sharp, level) = fi.resonbp(min(hz, ma.SR * 0.4), sharp, level / sharp);
    wood = _ <: *(0.5), ringing(280 * size, 5, 1.2), ringing(460 * size, 6, 1.0), ringing(700 * size, 5, 0.7) :> _;
};
