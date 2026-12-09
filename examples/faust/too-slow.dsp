// Deliberately far too heavy to run in real time: hundreds of steep filters
// in parallel. Mainspring should bypass it within one audio block and say so,
// while the music keeps playing.
import("stdfaust.lib");

process = _ <: par(i, 600, fi.lowpass(8, 100 + i * 10)) :> _;
