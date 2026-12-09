// Step sequencer drum kit: kick (36), snare (38), clap (39), hat (42).
// SPDX-License-Identifier: MIT
declare name "Sequencer drums";
declare options "[midi:on][nvoices:8]";
import("stdfaust.lib");

freq = hslider("freq", 65.4, 20, 4000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");
key = int(ba.hz2midikey(freq) + 0.5);

hit(decay) = en.ar(0.0005, decay, gate);
kick = os.osc(45 + 110 * hit(0.05)) * hit(0.4);
snare = (no.noise : fi.highpass(2, 1800)) * hit(0.16) * 0.5 + os.osc(185) * hit(0.09) * 0.5;
clap = (no.noise : fi.resonbp(1300, 1.5, 1)) * hit(0.13) * 0.8;
hat = (no.noise : fi.highpass(4, 7500)) * hit(0.045) * 0.45;

drum = (key == 36) * kick + (key == 38) * snare + (key == 39) * clap + (key == 42) * hat;
process = drum * gain * 0.8 <: _, _;
