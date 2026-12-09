// Euclidean rhythms, kept apart from the API code so they can be tested.
// SPDX-License-Identifier: MIT

export const DEFAULTS = { track: 'Euclid', clock: null, steps: 16, pulses: 5, rotate: 0, pitch: 60, velocity: 0.9, stepQuarters: 0.25, quarters: 64 };

/** k pulses spread as evenly as possible over n steps (Bjorklund's algorithm), rotated right by r. */
export function euclid(pulses, steps, rotate = 0) {
  if (steps < 1) return [];
  const k = Math.max(0, Math.min(pulses, steps));
  // Start with k groups [x] and n-k groups [.], then keep moving the
  // remainder groups onto the ends of the others until at most one is left.
  let a = Array.from({ length: k }, () => [true]);
  let b = Array.from({ length: steps - k }, () => [false]);
  while (b.length > 1 && a.length > 0) {
    const n = Math.min(a.length, b.length);
    const joined = a.slice(0, n).map((g, i) => [...g, ...b[i]]);
    const rest = a.length > n ? a.slice(n) : b.slice(n);
    a = joined;
    b = rest;
  }
  const base = [...a, ...b].flat();
  const r = ((rotate % steps) + steps) % steps;
  return base.map((_, i) => base[(i - r + steps) % steps]);
}

/** The notes for the pattern, repeated to fill `quarters`. */
export function patternNotes({ steps, pulses, rotate, pitch, velocity, stepQuarters, quarters }) {
  const hits = euclid(pulses, steps, rotate);
  const cycle = steps * stepQuarters;
  const notes = [];
  for (let at = 0; at + cycle <= quarters + 1e-9; at += cycle)
    hits.forEach((on, i) => {
      if (on) notes.push({ start: at + i * stepQuarters, length: stepQuarters * 0.9, pitch, velocity });
    });
  return notes;
}
