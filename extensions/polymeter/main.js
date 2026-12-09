// Polymeter starter: makes one clock per layer (all at the same tempo, each
// in its own meter) and a MIDI track on each clock playing a pulse with an
// accent on the bar line. Runs once and exits; it skips layers that already
// exist, so restarting it is harmless. Settings in config.json:
//   { "bpm": 120, "bars": 32,
//     "layers": [{ "clock": "poly-4", "numerator": 4, "denominator": 4, "pitch": 48 }, ...] }
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, pulseNotes, barQuarters, meetingPoint } from './meters.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'polymeter' });

const { clocks } = await ms.clocks.list();
const { tracks } = await ms.tracks.list();
for (const layer of config.layers) {
  const name = `Pulse ${layer.numerator}/${layer.denominator}`;
  if (!clocks.some((c) => c.id === layer.clock))
    await ms.clocks.add({ id: layer.clock, bpm: config.bpm, numerator: layer.numerator, denominator: layer.denominator });
  if (tracks.some((t) => t.name === name)) continue;
  const track = await ms.tracks.add({ kind: 'midi', name, clock: layer.clock });
  const length = config.bars * barQuarters(layer.numerator, layer.denominator);
  await ms.clips.addMidi({ track: track.id, start: 0, length, notes: pulseNotes(layer, config.bars) });
  console.log(`${name} on clock ${layer.clock}`);
}
console.log(`All layers start a bar together every ${meetingPoint(config.layers)} quarters. Press play.`);
ms.close();
process.exit(0);
