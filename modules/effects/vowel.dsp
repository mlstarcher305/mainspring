// Signalbox Vowel
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A filter shaped like a mouth. The sound passes through three resonances
// placed where a mouth puts them for "ah", "eh", "ee", "oh" or "oo", so a
// synth or a guitar seems to say the vowel. Move between vowels by hand, in
// time with the track's own clock, or by how loud the playing is, and it
// talks: the sound of a talk box.
//
//   vowel      which vowel: 0 ah, 0.25 eh, 0.5 ee, 0.75 oh, 1 oo
//   move       how far a cycle carries the vowel to either side
//   sync, division, rate   how long a cycle is: on the track's clock, or free
//   follow     louder playing moves the vowel: over 0 towards oo, under 0 towards ah
//   size       how big the mouth is: under 0 larger and darker, over 0 smaller and brighter
//   sharpness  how narrow the resonances are: low is a gentle colour, high a clear voice
//   mix        0 is the sound as it came, 1 only the vowel

declare name "Vowel";
declare category "EQ and filter";
declare description "Filter shaped like a mouth: the sound says ah, eh, ee, oh or oo, and talks when the vowel moves with the clock or the playing";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

vowel     = hslider("[1]vowel", 0, 0, 1, 0.001) : glide(0.03);
move      = hslider("[2]move", 0, 0, 1, 0.01) : glide(0.05);
sync      = nentry("[3]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division  = nentry("[4]division [style:menu{'4 bars':0;'2 bars':1;'Bar':2;'Half':3;'Quarter':4;'Eighth':5}]", 2, 0, 5, 1);
freeHz    = hslider("[5]rate [unit:Hz]", 0.5, 0.02, 10, 0.01);
follow    = hslider("[6]follow", 0, -1, 1, 0.01) : glide(0.05);
size      = hslider("[7]size", 0, -1, 1, 0.01) : glide(0.05);
sharpness = hslider("[8]sharpness", 0.5, 0, 1, 0.01) : glide(0.05);
mix       = hslider("[9]mix", 1, 0, 1, 0.01) : glide(0.02);

quarters = ba.selectn(6, division, 16, 8, 4, 2, 1, 0.5);
syncedHz = max(bpm, 1) / 60 / quarters;

// Where in the cycle we are, 0 to 1. Synced, it goes by where the track's
// clock is, so the cycle sits on the beat wherever playback starts. The
// clock's position arrives once a block: the cycle runs on at the tempo by
// itself and is only put right when it is more than a hundredth of a cycle
// from where the clock says.
cycle = turn ~ _
with {
    step = select2(sync, freeHz, syncedHz) / ma.SR;
    turn(was) = select2(sync * (beat != beat') * (apart > 0.01), was + step, there) : ma.frac
    with {
        there = beat / quarters;
        apart = abs(ma.frac(there - was - step + 0.5) - 0.5);
    };
};

// Where between the five vowels the mouth is, 0 to 4, for a given loudness.
place(loud) = vowel + move * 0.5 * sin(2 * ma.PI * cycle) + follow * loud : max(0) : min(1) : *(4) : glide(0.01);

scale = pow(2, size * 0.3);
top = ma.SR * 0.45;
q = 3 + sharpness * 14;
// fi.resonbp is as loud as its sharpness at its centre, so divide by it.
ring(f) = fi.resonbp(min(f * scale, top), q, 1) / q;

mouth(p) = _ <: ring(of(700, 480, 280, 450, 310)),
                ring(of(1150, 1750, 2250, 820, 870)) * of(0.6, 0.5, 0.6, 0.5, 0.35),
                ring(of(2600, 2500, 3000, 2700, 2250)) * of(0.35, 0.3, 0.4, 0.15, 0.1) :> *(1.95)
with {
    share(k) = max(0, 1 - abs(p - k));
    of(a, e, i, o, u) = a * share(0) + e * share(1) + i * share(2) + o * share(3) + u * share(4);
};

// How loud the playing is, 0 to 1, from both sides together.
loudness(l, r) = (abs(l) + abs(r)) * 0.5 : an.amp_follower_ar(0.01, 0.15) : *(3) : min(1);

process(l, r) = side(l), side(r)
with {
    p = place(loudness(l, r));
    side(x) = x * (1 - mix) + (x : mouth(p) : ma.tanh) * mix;
};
