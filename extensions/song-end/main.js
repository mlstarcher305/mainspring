// Song end: watches a clock while the transport plays and, when it reaches
// the chosen bar, stops (back to the start) or jumps to the start and keeps
// playing. Handy for live sets and for installations that loop a piece.
// Settings in config.json:
//   { "clock": "a", "bar": 33, "action": "stop" }   action: "stop" or "restart"
// "bar": 33 means "at the first beat of bar 33", the end of a 32-bar song.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { clock: null, bar: 33, action: 'stop', ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const ms = await connect({ client: 'song-end' });
const clockId = config.clock ?? (await ms.clocks.list()).clocks[0]?.id;
console.log(`Will ${config.action} when clock ${clockId} reaches bar ${config.bar}`);

let acting = false;
ms.on('clocks.tick', async ({ clocks }) => {
  const clock = clocks.find((c) => c.id === clockId);
  if (!clock || acting || clock.bar < config.bar) return;
  acting = true;
  try {
    const { playing } = await ms.transport.get();
    if (!playing) return;
    if (config.action === 'restart') {
      await ms.transport.locate({ seconds: 0 });
      console.log(`Bar ${config.bar}: back to the start`);
    } else {
      await ms.transport.stop();
      console.log(`Bar ${config.bar}: stopped`);
    }
  } catch (err) {
    console.error(err.message);
  } finally {
    // Give the transport a moment so late ticks from before the jump are ignored.
    setTimeout(() => (acting = false), 300);
  }
});

process.on('SIGTERM', () => {
  ms.close();
  process.exit(0);
});
