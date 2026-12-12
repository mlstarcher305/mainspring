// Writes example.dawproject: a bass line, chords and a one-bar shaker loop
// (audio), four bars at 96 BPM. Run: node make-example.mjs
// SPDX-License-Identifier: MIT
import { writeFileSync } from 'node:fs';
import { buildDawproject } from './dawproject.js';

function shaker() {
  // One bar at 96 BPM (2.5 s), mono 16-bit at 22050 Hz: eight short noise bursts.
  const rate = 22050;
  const frames = Math.round(rate * 2.5);
  const data = Buffer.alloc(44 + frames * 2);
  data.write('RIFF', 0, 'latin1');
  data.writeUInt32LE(36 + frames * 2, 4);
  data.write('WAVEfmt ', 8, 'latin1');
  data.writeUInt32LE(16, 16);
  data.writeUInt16LE(1, 20);
  data.writeUInt16LE(1, 22);
  data.writeUInt32LE(rate, 24);
  data.writeUInt32LE(rate * 2, 28);
  data.writeUInt16LE(2, 32);
  data.writeUInt16LE(16, 34);
  data.write('data', 36, 'latin1');
  data.writeUInt32LE(frames * 2, 40);
  let seed = 12345;
  let last = 0;
  for (let i = 0; i < frames; ++i) {
    seed = (seed * 1103515245 + 12345) & 0x7fffffff;
    const noise = seed / 0x40000000 - 1;
    const sinceHit = (i % Math.round(frames / 8)) / rate;
    const loud = (Math.floor((i * 8) / frames) % 2 ? 0.5 : 0.3) * Math.exp(-sinceHit * 45);
    const high = noise - last; // a rough high-pass
    last = noise;
    data.writeInt16LE(Math.round(Math.max(-1, Math.min(1, high * loud)) * 32767), 44 + i * 2);
  }
  return data;
}

const bass = [];
const chords = [];
const bars = [
  [33, [57, 60, 64]],
  [29, [57, 60, 65]],
  [36, [55, 60, 64]],
  [31, [55, 59, 62]],
];
bars.forEach(([root, chord], bar) => {
  for (const [at, pitch] of [[0, root], [1.5, root], [2, root + 12], [3, root + 7]]) bass.push({ start: bar * 4 + at, length: 0.5, pitch, velocity: 0.8 });
  for (const pitch of chord) chords.push({ start: bar * 4, length: 3.5, pitch, velocity: 0.6 });
});
const loop = shaker();
const song = {
  title: 'Signalbox example',
  bpm: 96,
  numerator: 4,
  denominator: 4,
  tracks: [
    { name: 'Bass line', kind: 'midi', gain: 0.9, pan: 0, muted: false, clips: [{ start: 0, length: 16, name: 'Bass', notes: bass }] },
    { name: 'Pads', kind: 'midi', gain: 0.6, pan: -0.2, muted: false, clips: [{ start: 0, length: 16, name: 'Pads', notes: chords }] },
    { name: 'Shaker', kind: 'audio', gain: 0.7, pan: 0.3, muted: false, clips: [0, 4, 8, 12].map((start) => ({ start, length: 4, name: 'Shaker', file: 'audio/shaker.wav', data: loop })) },
  ],
};
writeFileSync(new URL('./example.dawproject', import.meta.url), buildDawproject(song));
console.log('Wrote example.dawproject');
