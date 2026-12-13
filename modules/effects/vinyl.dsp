// Signalbox Vinyl
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes a track sound as if it is playing from a record: crackle and the odd
// pop, hiss, a narrower sound as the record wears, and the slow rise and
// fall in pitch of a disc that is not quite flat. The crackle and hiss are
// there whether or not anything is playing, as on a real turntable, so put
// it on the track or group it belongs to and turn `mix` or the device off
// when the needle should lift.
//
//   crackle   how many ticks and pops there are, and how loud
//   hiss      how much surface noise there is
//   wear      how much top and bottom the record has lost
//   warp      how far the pitch sways once per turn of the record
//   speed     how fast the record turns: 33, 45 or 78 turns a minute
//   mix       0 is the sound as it came, 1 the record

declare name "Vinyl";
declare category "Distortion";
declare description "An old record: crackle and pops, hiss, a worn, narrow sound and the slow pitch sway of a warped disc, for lo-fi";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

crackle = hslider("[1]crackle", 0.3, 0, 1, 0.01) : glide(0.05);
hiss    = hslider("[2]hiss", 0.2, 0, 1, 0.01) : glide(0.05);
wear    = hslider("[3]wear", 0.3, 0, 1, 0.01) : glide(0.05);
warp    = hslider("[4]warp", 0.2, 0, 1, 0.01) : glide(0.05);
speed   = nentry("[5]speed [style:menu{'33':0;'45':1;'78':2}]", 0, 0, 2, 1);
mix     = hslider("[6]mix", 1, 0, 1, 0.01) : glide(0.02);

turns = ba.selectn(3, speed, 33.333, 45, 78) / 60;

// Six noises that have nothing to do with each other.
n(i) = no.noises(6, i);
// Now and then one sample of noise gets through: `often` times a second.
tick(i, often) = n(i) * (abs(n(i)) > 1 - often / ma.SR);

// Small ticks, many and bright; pops, few and dull. A little of each is
// only on one side, as dust is.
ticks(i) = tick(i, 2 + crackle * 60) : fi.lowpass(1, 7000) : *(0.5);
pops(i)  = tick(i, 0.2 + crackle * 2.5) : fi.lowpass(2, 900) : *(2.5);
dust(a, b) = (ticks(a) + pops(b)) * crackle;

surface(i) = n(i) * hiss * 0.012 : fi.highpass(1, 1200) : fi.lowpass(1, 9000);
// The turntable's own low rumble comes up with the hiss.
rumble = n(4) * hiss * 0.02 : fi.lowpass(2, 45);

// The pitch sways once a turn: a short delay that grows and shrinks.
sway = (0.004 + warp * 0.0025 * os.osc(turns)) * ma.SR;
warped = de.fdelay(2048, sway);
// A worn record: less top, less bottom, and a little grit.
low  = 20 + wear * 230;
high = 16000 * pow(0.2, wear);
worn = warped : fi.highpass(1, low) : fi.lowpass(2, min(high, ma.SR * 0.45)) : (\(x).(ma.tanh(x * k) / k)) with { k = 1 + wear * 1.5; };

record(l, r) = (l : worn) + dust(0, 2) + dust(1, 3) * 0.3 + surface(4) + rumble,
               (r : worn) + dust(0, 2) + dust(1, 3) * -0.3 + surface(5) + rumble;

process = _, _ <: (record, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
