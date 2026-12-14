// Signalbox Body
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Puts a sound inside something: the box of a guitar, a violin, a cello,
// the soundboard of a piano, a drum shell, a tin can or a cardboard box.
// Every hollow thing rings at a handful of pitches of its own, and those
// are what make a string sound like an instrument and not like a wire. A
// plain synth or a pickup recorded straight in gets wood around it; a
// drum loop played through a tin can is a different thing altogether.
//
//   body     what the sound is put inside
//   size     how big it is: smaller rings higher
//   ring     how long its pitches ring on
//   amount   0 the sound as it came, 1 only what comes out of the body

declare name "Body";
declare category "EQ and filter";
declare description "Puts a sound inside a guitar, violin, cello, piano, drum shell, tin can or cardboard box by ringing at the pitches that body has";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

body   = nentry("[1]body [style:menu{'Guitar':0;'Violin':1;'Cello':2;'Piano':3;'Drum shell':4;'Tin can':5;'Cardboard box':6}]", 0, 0, 6, 1);
size   = hslider("[2]size", 1, 0.5, 2, 0.01);
ring   = hslider("[3]ring", 0.5, 0, 1, 0.01);
amount = hslider("[4]amount", 0.6, 0, 1, 0.01) : glide(0.02);

// One of seven numbers, by the body chosen.
of(a, b, c, d, e, f, g) = ba.selectn(7, body, a, b, c, d, e, f, g);

// Where each body rings, in Hz at size 1, lowest first; how sharply
// (sharper rings longer); and where its top falls away.
at(0) = of( 100,  280,   95,   60, 180,  800,  150);
at(1) = of( 200,  460,  175,  110, 330, 1500,  260);
at(2) = of( 280,  550,  220,  180, 470, 2300,  380);
at(3) = of( 420,  700,  350,  300, 610, 3400,  700);
at(4) = of( 560, 1100,  500,  520, 900, 5200, 1200);
sharp = of(   9,   12,   12,    5,  22,   28,  3.5) * (0.4 + 1.6 * ring);
roof  = of(5000, 8000, 5000, 6000, 7000, 12000, 2500);

// One side through the body: five rings and a little of the sound itself,
// with the top taken off. (The settings are read once a block, not glided.)
inside = _ <: par(i, 5, one(i)), *(0.25) :> fi.lowpass(1, min(roof / size, ma.SR * 0.45))
with {
    one(i) = fi.resonbp(max(20, min(at(i) / size, ma.SR * 0.4)), sharp, level(i));
    // The low rings are the loudest. A ring twice as sharp would be twice as
    // loud at its own pitch, so it is turned down to stand only a little
    // taller: `ring` changes how long it rings, not how loud the body is.
    level(i) = (1 - 0.12 * i) * 2.2 * pow(sharp / 10, 0.3) / max(sharp, 1);
};

process = side, side
with {
    side = _ <: *(1 - amount), (inside : *(amount)) :> _;
};
