// Tap tempo arithmetic, shared by the panel and the tests.
// SPDX-License-Identifier: MIT

/** Keeps recent taps and turns them into a tempo. */
export class Tapper {
  constructor({ resetMs = 2000, keep = 8 } = {}) {
    this.resetMs = resetMs;
    this.keep = keep;
    this.taps = [];
  }
  /** Records a tap at `ms` and returns the tempo so far, or null after the first tap. */
  tap(ms) {
    if (this.taps.length && ms - this.taps.at(-1) > this.resetMs) this.taps = [];
    this.taps.push(ms);
    if (this.taps.length > this.keep) this.taps.shift();
    return tempoFromTaps(this.taps);
  }
}

/** The tempo of a list of tap times in ms: the median interval, so one late tap does not throw it. */
export function tempoFromTaps(taps) {
  if (taps.length < 2) return null;
  const gaps = taps.slice(1).map((t, i) => t - taps[i]).sort((a, b) => a - b);
  const mid = gaps.length >> 1;
  const gap = gaps.length % 2 ? gaps[mid] : (gaps[mid - 1] + gaps[mid]) / 2;
  if (gap <= 0) return null;
  return Math.min(999, Math.max(1, Math.round((60000 / gap) * 10) / 10));
}
