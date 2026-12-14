// Signalbox Hand Drum
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Drums played with the hands: congas, bongos, a djembe, tabla. Every key
// is the same drum tuned to that note, so a few keys side by side are a
// set of congas and a whole octave is a row of tuned tabla. A soft touch
// gives the round open tone; hit hard and the hand slaps the skin. A hand
// left on the head mutes it, and the pitch can drop after each hit the way
// a loose skin does. Up to 8 notes at once.
//
//   drum      conga, bongo, djembe or tabla
//   tone      where the hand lands: 0 the middle (round and deep), 1 the edge (bright and ringing)
//   slap      how much a hard hit slaps
//   bend      how far the pitch starts above the note before it settles
//   ring      how long a hit rings
//   mute      how much of a hand is left resting on the head
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Hand Drum";
declare category "Percussion";
declare description "Congas, bongos, djembe and tabla tuned to each key: a round open tone, a slap on hard hits, a muting hand and a skin that bends";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up moves that hit toward the edge.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

drum    = nentry("[1]drum [style:menu{'Conga':0;'Bongo':1;'Djembe':2;'Tabla':3}]", 0, 0, 3, 1);
tone    = hslider("[2]tone", 0.5, 0, 1, 0.01);
slap    = hslider("[3]slap", 0.5, 0, 1, 0.01);
bend    = hslider("[4]bend", 0.15, 0, 1, 0.01);
ring    = hslider("[5]ring [unit:s]", 0.6, 0.05, 4, 0.01);
mute    = hslider("[6]mute", 0, 0, 1, 0.01);
release = hslider("[7]release [unit:s]", 0.4, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;

force = 0.25 + 0.75 * gain;
edge = tone + timbre : max(0) : min(1);
// Only a hard hit slaps.
slapped = slap * max(0, gain - 0.55) / 0.45 : min(1);

// A skin on a shell moves in ways that are not whole multiples of its
// note; the paste on a tabla's head pulls them into line, which is why a
// tabla sings a pitch.
of(conga, bongo, djembe, tabla) = ba.selectn(4, drum, conga, bongo, djembe, tabla);
long = ring * of(1, 0.55, 0.8, 1.7) * (1 - 0.85 * mute) * (1 - 0.4 * slapped)
     * pow(2, 0 - log(max(freq, 20) / 220) / log(2) / 2) : max(0.02) : min(10);
fade(t) = exp(0 - since * 6.9 / max(t, 0.005)) * (since > 0) * (1 - exp(0 - since * 2500)) * played;

// The pitch starts up to three semitones high and settles in a tenth of a second.
f = max(20, min(freq, ma.SR * 0.1)) * pow(2, bend * 3 / 12 * exp(0 - since * 30));
mode(times) = sin(2 * ma.PI * turn)
with {
    turn = ((+(min(times * f, ma.SR * 0.45) / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
};

skin = mode(1) * (1 - 0.5 * edge) * fade(long)
     + mode(of(1.59, 1.59, 1.5, 2)) * (0.15 + 0.6 * edge) * fade(long * 0.6)
     + mode(of(2.14, 2.14, 2.3, 3)) * (0.05 + 0.4 * edge) * fade(long * 0.4)
     + mode(of(2.65, 2.65, 2.9, 4)) * 0.3 * edge * fade(long * 0.25);

// The hand landing, and the crack of a slap: the fingers whipping on to
// the skin near the edge.
landing = no.noises(2, 0) : fi.lowpass(2, 600 + 2500 * edge) : *(fade(0.012) * 0.35);
crack = no.noises(2, 1) : fi.resonbp(of(2600, 3400, 3000, 3800), 1.2, 1) : *(fade(0.05) * slapped * 2.2);

held = en.asr(0.001, 1, release, gate);
process = (skin + landing + crack) * force * held * 0.24;
