// Arpeggiator: chord notes in, arpeggio notes out. No API code here.
// SPDX-License-Identifier: MIT

export const DEFAULTS = { source: 'Chords', target: 'Arpeggio', mode: 'up', rate: 0.25, octaves: 1, gate: 0.8 };

/** The order to play a chord's pitches in, for one cycle. */
export function cycle(pitches, mode, octaves = 1) {
  const sorted = [...new Set(pitches)].sort((a, b) => a - b);
  const spread = [];
  for (let o = 0; o < octaves; o++) for (const p of sorted) if (p + 12 * o <= 127) spread.push(p + 12 * o);
  switch (mode) {
    case 'down':
      return spread.reverse();
    case 'updown':
      return spread.length < 3 ? spread : [...spread, ...spread.slice(1, -1).reverse()];
    case 'played':
      return spread;
    default:
      return spread;
  }
}

/**
 * Arpeggiates a clip's notes: at each step of `rate` quarters, plays the next
 * pitch of whatever notes are held at that moment.
 */
export function arpeggiate(notes, length, { mode, rate, octaves, gate }) {
  const out = [];
  let step = 0;
  let lastChord = '';
  for (let t = 0; t < length - 1e-9; t += rate) {
    const held = notes.filter((n) => n.start <= t + 1e-9 && t < n.start + n.length - 1e-9);
    if (!held.length) continue;
    const key = held.map((n) => n.pitch).sort().join(',');
    if (key !== lastChord) step = 0;
    lastChord = key;
    const order = cycle(held.map((n) => n.pitch), mode, octaves);
    const velocity = Math.max(...held.map((n) => n.velocity ?? 0.8));
    out.push({ start: t, length: rate * gate, pitch: order[step % order.length], velocity });
    step++;
  }
  return out;
}
