// A tremolo: the level wobbles up and down. Change `rate` (wobbles per
// second) or `depth` (0 to 1), save, and listen.
import("stdfaust.lib");

rate = 4;
depth = 0.7;

wobble = 1 - depth * (0.5 + 0.5 * os.osc(rate));
process = par(i, 2, *(wobble));
