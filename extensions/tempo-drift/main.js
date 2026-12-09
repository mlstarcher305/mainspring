// Tempo drift: makes a clock breathe. Reads config.json beside it (all optional):
//   { "clock": "a", "depth": 0.08, "periodSeconds": 16, "updateMs": 250 }
// clock defaults to the first clock. Edit config.json and Signalbox restarts
// the extension with the new settings. When it stops, it puts the tempo back.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';
import { DEFAULTS, driftedTempo } from './drift.js';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { ...DEFAULTS, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'tempo-drift' });

const { clocks } = await ms.clocks.list();
const clock = clocks.find((c) => c.id === (config.clock ?? clocks[0]?.id));
if (!clock) {
  console.error(`No clock ${config.clock ?? ''} to drift; stopping.`);
  process.exit(0);
}
const base = clock.bpm;
console.log(`Drifting clock ${clock.id} around ${base} BPM by ±${config.depth * 100}% every ${config.periodSeconds} s`);

const started = Date.now();
const timer = setInterval(() => {
  const bpm = driftedTempo(base, (Date.now() - started) / 1000, config);
  ms.clocks.setTempo({ clock: clock.id, bpm }).catch((err) => console.error(err.message));
}, config.updateMs);

process.on('SIGTERM', async () => {
  clearInterval(timer);
  await ms.clocks.setTempo({ clock: clock.id, bpm: base }).catch(() => {});
  ms.close();
  process.exit(0);
});
