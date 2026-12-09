// Writes example.mid: a two-track sketch (bass and chords) for trying the importer.
//   node make-example.mjs
// SPDX-License-Identifier: MIT
import { writeFileSync } from 'node:fs';
import { writeMidi } from './smf.js';

const bass = [45, 45, 41, 43].flatMap((p, bar) => [0, 1.5, 3].map((q) => ({ start: bar * 4 + q, length: 0.75, pitch: p, velocity: 0.9 })));
const chords = [[57, 60, 64], [57, 60, 64], [53, 57, 60], [55, 59, 62]].flatMap((c, bar) => c.map((p) => ({ start: bar * 4, length: 3.5, pitch: p, velocity: 0.6 })));
writeFileSync(new URL('./example.mid', import.meta.url), writeMidi([{ name: 'Bass', channel: 0, notes: bass }, { name: 'Chords', channel: 1, notes: chords }]));
console.log('wrote example.mid');
