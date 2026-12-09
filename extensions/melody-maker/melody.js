// Melody maker: seeded random melodies in a scale. No API code here.
// SPDX-License-Identifier: MIT

export const SCALES = {
  major: [0, 2, 4, 5, 7, 9, 11],
  minor: [0, 2, 3, 5, 7, 8, 10],
  dorian: [0, 2, 3, 5, 7, 9, 10],
  pentatonic: [0, 2, 4, 7, 9],
  'minor-pentatonic': [0, 3, 5, 7, 10],
  blues: [0, 3, 5, 6, 7, 10],
};

export const DEFAULTS = { track: 'Melody', clock: null, seed: 1, scale: 'minor-pentatonic', root: 57, octaves: 2, bars: 8, beatsPerBar: 4, density: 0.7, step: 0.5 };

/** A small, fast seeded random number generator (mulberry32): same seed, same numbers. */
export function random(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

/** Every pitch of the scale from root, over `octaves` octaves. */
export function scalePitches(scale, root, octaves) {
  const steps = SCALES[scale];
  if (!steps) throw new Error(`Unknown scale "${scale}". Known: ${Object.keys(SCALES).join(', ')}`);
  const out = [];
  for (let o = 0; o < octaves; o++) for (const s of steps) out.push(root + 12 * o + s);
  out.push(root + 12 * octaves);
  return out.filter((p) => p >= 0 && p <= 127);
}

/**
 * A melody that mostly moves by small steps through the scale, lands on the
 * root at the end, and leaves gaps according to density.
 */
export function melody({ seed, scale, root, octaves, bars, beatsPerBar, density, step }) {
  const rnd = random(seed);
  const pitches = scalePitches(scale, root, octaves);
  const total = bars * beatsPerBar;
  let i = Math.floor(pitches.length / 3);
  const notes = [];
  for (let t = 0; t < total - 1e-9; t += step) {
    const last = t + step >= total - 1e-9;
    if (!last && rnd() > density) continue;
    const move = [-2, -1, -1, 0, 1, 1, 2, 3][Math.floor(rnd() * 8)];
    i = Math.max(0, Math.min(pitches.length - 1, i + move));
    const long = rnd() < 0.25 ? 2 : 1;
    const length = Math.min(step * long, total - t);
    notes.push({ start: t, length: length * 0.95, pitch: last ? root : pitches[i], velocity: 0.6 + 0.3 * rnd() });
  }
  return notes;
}
