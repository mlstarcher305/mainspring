// Signalbox Woodwinds
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The reed instruments of the orchestra: clarinet, oboe, English horn,
// bassoon. A reed buzzes at the top of a wooden tube and the tube decides
// what is heard. A clarinet's straight tube lets through only the odd
// partials, which is its hollow, woody sound; an oboe's or a bassoon's
// cone lets through all of them and adds a nasal ring of its own, high for
// the small oboe and low for the big bassoon. Blowing harder is brighter.
// Up to 4 notes at once.
//
//   hollow    which partials: 0 all of them (oboe, bassoon), 1 only the odd ones (clarinet)
//   bright    how much there is high above the note; harder notes have more
//   nasal     how strong the ring of the tube is: the honk of an oboe
//   size      how big the instrument is: small rings high (oboe), big rings low (bassoon)
//   breath    how much air is heard along with the note
//   vibrato   how deep the vibrato on a held note is
//   wait      how long a note is held before the vibrato comes in
//   attack    how fast a note starts
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Woodwinds";
declare category "Wind";
declare description "Reed instruments: clarinet, oboe, English horn and bassoon, hollow or nasal, small or big, brighter when blown harder";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder blows harder (louder,
// brighter, deeper vibrato); sliding up brightens the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

hollow  = hslider("[1]hollow", 1, 0, 1, 0.01);
bright  = hslider("[2]bright", 0.4, 0, 1, 0.01);
nasal   = hslider("[3]nasal", 0.15, 0, 1, 0.01);
size    = hslider("[4]size", 0.5, 0, 1, 0.01);
breath  = hslider("[5]breath", 0.15, 0, 1, 0.01);
vibrato = hslider("[6]vibrato", 0.15, 0, 1, 0.01);
wait    = hslider("[7]wait [unit:s]", 0.4, 0, 2, 0.01);
attack  = hslider("[8]attack [unit:s]", 0.04, 0.005, 1, 0.001);
release = hslider("[9]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume  = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The vibrato: nothing for the first half of its rise, so short notes have
// none, then it grows. A third of a semitone at most.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5) * (vibrato * grown + 0.4 * pressure);

f = max(20, min(freq, ma.SR * 0.1)) * pow(2, wobble * 0.33 / 12);

// The reed: one counter gives a sawtooth (every partial) and a square (the
// odd ones only), and `hollow` goes from the one to the other.
turn = (+(f / ma.SR) : \(x).(x - (x >= 1))) ~ _;
reed = (2 * turn - 1) * (1 - hollow) + (2 * (turn < 0.5) - 1) * hollow * 0.8;

// How hard it is blown: a soft note is nearly round, a hard one has an
// edge. Two gentle low-passes, set by the note so high notes are not duller.
blown = max(0, min(1, bright * (0.35 + 0.65 * gain) + timbre + 0.3 * pressure));
top = f * (1.5 + 10 * blown * blown) + 300 : min(ma.SR * 0.45);
soften = fi.lowpass(1, top) : fi.lowpass(1, top * 1.6 : min(ma.SR * 0.45));

// The tube's own ring, which stays where it is whatever note is played:
// around 2200 Hz for the smallest instrument and 550 Hz for the biggest,
// and a second ring above it.
ring(hz, q, level) = fi.resonbp(min(hz, ma.SR * 0.4), q, level / q);
low = 2200 * pow(2, 0 - 2 * size);
tube(x) = x * (1 - 0.45 * nasal) + nasal * ((x : ring(low, 4, 2.2)) + (x : ring(low * 2.7, 5, 1.1)));

// Air through the reed: hiss that is there with the note.
air = no.noise : fi.resonbp(min(low * 2, ma.SR * 0.4), 1.2, 1) : *(0.12);

held = en.asr(attack, 1, release, gate);
voice = (reed : soften : tube) * (1 + 0.15 * wobble) + air * breath * (1 + pressure);

process = voice * held * (0.3 + 0.7 * gain) * (1 + 0.5 * pressure) * 0.8;

// Runs once after all voices are mixed: the wood (a little taken out of
// the very top), the volume and a soft ceiling so chords never hard-clip.
effect = fi.lowpass(1, 9000) : *(volume) : ma.tanh <: _, _;
