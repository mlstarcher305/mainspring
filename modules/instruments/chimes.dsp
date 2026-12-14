// Signalbox Chimes
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A row of small metal bars hung side by side, the sparkle a percussionist
// runs a finger along at the top of a chorus. Each key is one run: up to
// ten bars struck one after another from the highest down, from the lowest
// up, or scattered as wind would do it. The key sets the pitch of the
// highest bar, two octaves above the key so the middle of the keyboard
// sparkles; the bars hang from one side to the other as the real ones do.
// How long a key is held does not matter.
//
//   order    Down, Up or Wind (scattered, and each bar a different strength)
//   bars     how many bars are struck
//   sweep    how long the run takes from the first bar to the last
//   span     how far below the highest bar the lowest is, in octaves
//   tuning   Even steps, or Pentatonic so any run is sweet
//   ring     how long each bar rings
//   wide     how far across the two sides the bars hang
//   volume   output level in dB

declare name "Chimes";
declare category "Percussion";
declare description "A row of small metal bars struck in a run: bar chimes swept down or up, or scattered like wind chimes, across both sides";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 523.25, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

order  = nentry("[1]order [style:menu{'Down':0;'Up':1;'Wind':2}]", 0, 0, 2, 1);
bars   = hslider("[2]bars", 10, 2, 10, 1);
sweep  = hslider("[3]sweep [unit:s]", 0.7, 0.05, 6, 0.01);
span   = hslider("[4]span [unit:oct]", 1.5, 0.25, 3, 0.01);
tuning = nentry("[5]tuning [style:menu{'Even':0;'Pentatonic':1}]", 0, 0, 1, 1);
ring   = hslider("[6]ring [unit:s]", 1.8, 0.1, 8, 0.01);
wide   = hslider("[7]wide", 0.8, 0, 1, 0.01) : glide(0.02);
volume = hslider("[8]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;
force = (0.3 + 0.7 * gain) : ba.sAndH(struck);

top = min(max(freq, 20) * 4, ma.SR * 0.4);
last = max(1, bars - 1);

// When wind strikes each bar, as a part of the sweep, and how hard.
scattered = waveform{0, 0.55, 0.21, 0.83, 0.37, 0.07, 0.68, 1, 0.45, 0.29};
gust      = waveform{1, 0.6, 0.85, 0.45, 0.7, 0.95, 0.5, 0.8, 0.65, 0.9};
// The nearest note of a five-note scale at or under each semitone of the octave.
five      = waveform{0, 0, 2, 2, 4, 4, 7, 7, 7, 9, 9, 12};

// Bar number i, counted down from the highest.
bar(i) = sin(2 * ma.PI * turn) * loud * (i < bars) <: *(sqrt(1 - place)), *(sqrt(place))
with {
    // How far under the highest bar, in semitones.
    even = 12 * span * i / last;
    octaves = int(even / 12);
    sweet = 12 * octaves + (five, int(even - 12 * octaves + 0.5) : rdtable);
    under = select2(tuning, even, sweet);
    hz = top * pow(2, 0 - under / 12);
    // When it is struck.
    when = sweep * select3(order, i / last, (last - i) / last, (scattered, i : rdtable));
    t = max(0, since - when);
    hit = (since >= when) & (since' < when) | (struck & (when <= 0));
    turn = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - hit))';
    // The lower bars of the run ring for a little less time than the highest.
    long = ring * (0.5 + 0.5 * hz / top) : max(0.05);
    strength = select2(order == 2, 1, (gust, i : rdtable));
    loud = exp(0 - t * 6.9 / long) * (1 - exp(0 - t * 3000)) * (since >= when) * played * strength;
    place = 0.5 + wide * (i / last - 0.5) : max(0) : min(1);
};

// While a run is still going the voice must not fall silent between two
// bars, or the instrument would take the voice back: a level too steady to
// hear rides under it, and is taken out again after the voices are mixed.
going = (since < sweep + 0.1) * played : si.smooth(0.999) : *(0.002);

process = par(i, 10, bar(i)) :> *(force * 0.3) + going, *(force * 0.3) + going;

effect = fi.dcblocker, fi.dcblocker : *(volume), *(volume) : ma.tanh, ma.tanh;
