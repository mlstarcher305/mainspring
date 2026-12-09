// This file has a mistake on purpose. Loading it shows the compiler error in
// the log and keeps the last good version playing. Fix the typo (prcess ->
// process), save, and it goes live.
import("stdfaust.lib");

prcess = par(i, 2, fi.highpass(2, 400));
