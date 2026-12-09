// A stereo low-pass filter. Change the cutoff number, save, and listen.
// Lower numbers sound darker. Try 300, then 3000.
import("stdfaust.lib");

cutoff = 800;   // Hz

process = par(i, 2, fi.lowpass(2, cutoff));
