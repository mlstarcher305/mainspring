// Fader swell: automation shapes as lists of points. No API code here.
// SPDX-License-Identifier: MIT

export const DEFAULTS = { track: null, shape: 'swell', start: 0, quarters: 16, low: 0, high: 1, rate: 1, resolution: 0.25 };

/** Points for `shape` over `quarters` from `start`: values between low and high. */
export function shapePoints({ shape, start, quarters, low, high, rate, resolution }) {
  const at = (x) => {
    switch (shape) {
      case 'fade-in': return x;
      case 'fade-out': return 1 - x;
      case 'swell': return Math.sin(Math.PI * x);
      case 'tremolo': return 0.5 + 0.5 * Math.cos(2 * Math.PI * x * quarters * rate);
      default: throw new Error(`Unknown shape "${shape}": use fade-in, fade-out, swell or tremolo`);
    }
  };
  // Straight shapes need only their ends; curved ones a point every `resolution` quarters.
  const step = shape === 'fade-in' || shape === 'fade-out' ? quarters : resolution;
  const points = [];
  for (let q = 0; q <= quarters + 1e-9; q += step) {
    const value = low + (high - low) * at(Math.min(1, q / quarters));
    points.push({ quarter: start + q, value: Math.round(value * 10000) / 10000 });
  }
  return points;
}
