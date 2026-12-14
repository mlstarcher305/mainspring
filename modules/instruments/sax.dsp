// Signalbox Sax
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A saxophone: a reed buzzing into a brass cone. The reed gives a rich,
// edgy tone with every partial in it, and the horn's body puts its own
// stamp on that, lower for a big horn and higher for a small one. A player
// scoops up into a note, lets a vibrato come in on long ones, and growls
// when blowing hard. Up to 4 notes at once.
//
//   horn      which sax: soprano, alto, tenor or baritone
//   bright    how hard the reed is driven: mellow to edgy
//   breath    how much air is heard along with the note
//   growl     a rough flutter in the tone, stronger on hard notes
//   scoop     how far under the pitch each note starts before it slides up
//   vibrato   how deep the vibrato on a held note is
//   wait      how long a note is held before the vibrato comes in
//   attack    how fast a note starts
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Sax";
declare category "Wind";
declare description "A saxophone, soprano to baritone: an edgy reed tone that scoops into notes, growls when blown hard and takes a vibrato on long ones";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder blows harder (louder,
// rougher, deeper vibrato); sliding up brightens the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

horn    = nentry("[1]horn [style:menu{'Soprano':0;'Alto':1;'Tenor':2;'Baritone':3}]", 1, 0, 3, 1);
bright  = hslider("[2]bright", 0.5, 0, 1, 0.01);
breath  = hslider("[3]breath", 0.25, 0, 1, 0.01);
growl   = hslider("[4]growl", 0.15, 0, 1, 0.01);
scoop   = hslider("[5]scoop", 0.3, 0, 1, 0.01);
vibrato = hslider("[6]vibrato", 0.35, 0, 1, 0.01);
wait    = hslider("[7]wait [unit:s]", 0.3, 0, 2, 0.01);
attack  = hslider("[8]attack [unit:s]", 0.035, 0.005, 1, 0.001);
release = hslider("[9]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume  = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;

// The vibrato: nothing for the first half of its rise, so short notes have
// none, then it grows to half a semitone at most.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5) * (vibrato * grown + 0.4 * pressure) * 0.5;

// The scoop: the note starts up to a semitone flat and is in tune within
// a tenth of a second.
under = scoop * exp(0 - since * 28);
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, (wobble - under) / 12);

// How hard the reed is driven.
blown = max(0, min(1, bright * (0.4 + 0.6 * gain) + timbre + 0.3 * pressure));

// The reed: it shuts against the mouthpiece once a cycle, which gives a
// wave with every partial, edgier the harder it is driven.
turn = (+(f / ma.SR) : \(x).(x - (x >= 1))) ~ _;
reed = (2 * turn - 1) : fi.lowpass(1, f * (2.5 + 9 * blown)) : fi.lowpass(1, 2500 + 9000 * blown);

// Growl: the player hums into the horn, which roughens the tone.
rough = 1 + growl * (0.3 + 0.7 * gain + 0.5 * pressure) * 0.6 * os.osc(71 + 23 * os.osc(3.1));

// The air: hiss that follows the note, more of it as the note starts.
air = no.noise : fi.resonbp(min(f * 3, ma.SR * 0.3), 1.5, 1) : *(breath * (1.1 + 2 * exp(0 - since * 10)));

// The horn: its body rings at a few places of its own, which is what
// tells a tenor from an alto playing the same note.
size = ba.selectn(4, horn, 1.45, 1, 0.76, 0.52);
ring(hz, q, level) = fi.resonbp(min(hz * size, ma.SR * 0.4), q, level / q);
body = _ <: *(0.45), ring(560, 2.5, 1.1), ring(1250, 3.5, 0.9), ring(2450, 4, 0.5) :> _;

held = en.asr(attack, 1, release, gate);
force = (0.35 + 0.65 * gain) * (1 + 0.3 * pressure);
process = (reed * rough + air) : body : *(held * force * 0.17);
