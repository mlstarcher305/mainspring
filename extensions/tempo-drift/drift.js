// Tempo drift: the tempo curve, kept apart from the API code so it can be tested.
// SPDX-License-Identifier: MIT

export const DEFAULTS = { clock: null, depth: 0.08, periodSeconds: 16, updateMs: 250 };

/** The tempo at `seconds` into the drift: a sine around `base`, `depth` as a fraction of it. */
export function driftedTempo(base, seconds, { depth, periodSeconds }) {
  const bpm = base * (1 + depth * Math.sin((2 * Math.PI * seconds) / periodSeconds));
  return Math.min(999, Math.max(1, Math.round(bpm * 100) / 100));
}
