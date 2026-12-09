// Polymeter starter: one-bar accent patterns for any meter. No API code here.
// SPDX-License-Identifier: MIT

export const DEFAULTS = {
  bpm: 120,
  bars: 32,
  layers: [
    { clock: 'poly-4', numerator: 4, denominator: 4, pitch: 48 },
    { clock: 'poly-5', numerator: 5, denominator: 4, pitch: 60 },
    { clock: 'poly-7', numerator: 7, denominator: 8, pitch: 72 },
  ],
};

/** Quarters in one bar of numerator/denominator. */
export const barQuarters = (numerator, denominator) => (numerator * 4) / denominator;

/** One note per beat for `bars` bars, the first beat of each bar louder. */
export function pulseNotes({ numerator, denominator, pitch }, bars) {
  const beat = 4 / denominator;
  const notes = [];
  for (let bar = 0; bar < bars; bar++)
    for (let i = 0; i < numerator; i++)
      notes.push({ start: bar * barQuarters(numerator, denominator) + i * beat, length: beat / 2, pitch, velocity: i === 0 ? 1 : 0.55 });
  return notes;
}

/** After how many quarters every layer starts a bar together again. */
export function meetingPoint(layers) {
  const gcd = (a, b) => (b ? gcd(b, a % b) : a);
  // Work in 32nd notes so 7/8 and friends are whole numbers.
  const lengths = layers.map((l) => Math.round(barQuarters(l.numerator, l.denominator) * 8));
  return lengths.reduce((acc, n) => (acc * n) / gcd(acc, n)) / 8;
}
