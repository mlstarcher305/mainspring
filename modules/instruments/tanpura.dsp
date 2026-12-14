// Signalbox Tanpura
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The drone behind Indian classical music: four long strings plucked one
// after another, over and over, for as long as a key is held. The key
// played is the home note. The first string is the fifth below it (or the
// fourth, or the seventh), the next two are the home note itself, a hair
// apart so that they shimmer, and the last is an octave below. A curved
// bridge with a thread under each string makes them buzz and bloom into a
// cloud of rising overtones. Plays well under Sitar and Hand Drum's tabla.
// Up to 2 at once.
//
//   first     what the first string is tuned to: the fifth, the fourth or the seventh
//   pace      how long between one pluck and the next
//   buzz      how much the bridge makes the strings buzz and bloom
//   bright    how hard the strings are plucked: soft and round to clear
//   ring      how long a string rings
//   release   how long the strings take to die away when the key comes up
//   volume    output level in dB

declare name "Tanpura";
declare category "Plucked";
declare description "The drone of Indian classical music: four buzzing strings plucked in turn for as long as a key is held, tuned around the note played";
declare options "[midi:on][nvoices:2]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 261.63, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

first   = nentry("[1]first [style:menu{'Fifth (Pa)':0;'Fourth (Ma)':1;'Seventh (Ni)':2}]", 0, 0, 2, 1);
pace    = hslider("[2]pace [unit:s]", 0.9, 0.25, 3, 0.01);
buzz    = hslider("[3]buzz", 0.8, 0, 1, 0.01);
bright  = hslider("[4]bright", 0.5, 0, 1, 0.01);
ring    = hslider("[5]ring [unit:s]", 7, 1, 15, 0.01);
release = hslider("[6]release [unit:s]", 2, 0.05, 8, 0.01);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

home = max(40, min(freq, 2000));

// Which string's turn it is, 0 to 3: the cycle starts with the key and
// takes four paces.
struck = gate > gate';
cycle = (+(1 / (4 * pace * ma.SR)) : \(x).(x - (x >= 1)) : *(1 - struck)) ~ _;
turn = int(cycle * 4);

// One string at `hz`, plucked whenever its turn comes while the key is held.
string(k, hz) = pluck : ((+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _) : bridge
with {
    swing = ma.SR / hz;
    blend = 0.3;
    lasts = select2(gate, release, ring) : max(0.01);
    keep = pow(0.001, 1 / (hz * lasts)) : min(0.9999);
    trip = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);
    // A finger rolls off the string: one swing's worth of soft noise.
    top = hz * (2 + 12 * bright * (0.4 + 0.6 * gain)) : min(ma.SR * 0.45);
    pluck = no.noises(4, k) * en.ar(0.001, 1 / hz + 0.002, gate * (turn == k)) : fi.lowpass(2, top)
          : *(sqrt(4000 / top) : max(0.7) : min(4)) : *(0.4 + 0.6 * gain);
    // The bridge: on each swing the string grazes the curve, and the tip of
    // the swing is knocked flat. How high it has to swing to touch goes by
    // how big its swings are now, so it buzzes all the way down as it dies,
    // and the place it touches wanders slowly, which is what makes the
    // overtones rise and fall in a tanpura's drone.
    bridge(x) = x + buzz * 3 * (knocked - (knocked : si.smooth(ba.tau2pole(0.05))))
    with {
        wander = 0.5 + 0.5 * os.osc(0.23 + 0.07 * k);
        touches = (x : an.amp_follower_ar(0.0005, 0.08)) * (0.25 + 0.5 * wander);
        knocked = max(0, x - touches);
    };
};

low = home * ba.selectn(3, first, 0.75, 2 / 3, 15 / 16);
process = (string(0, low) + string(1, home) + string(2, home * 1.0012) + string(3, home / 2)) * 0.8;

// Runs once after all voices are mixed: the gourd, the volume, and a soft ceiling.
effect = fi.dcblockerat(25) : fi.peak_eq(4, 170, 90) : fi.peak_eq(2, 480, 200) : *(volume) : ma.tanh <: _, _;
