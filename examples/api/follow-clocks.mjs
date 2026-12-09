// Prints each clock's bar and beat as Mainspring plays, then speeds clock a
// up by 10 BPM every two bars. Run Mainspring (or mainspringd) first, then:
//   node examples/api/follow-clocks.mjs
// SPDX-License-Identifier: MIT
import { connect } from '../../sdk/dist/index.js';

const ms = await connect({ client: 'follow-clocks example' });
console.log('Connected:', await ms.clocks.list());

let lastBar = 0;
ms.on('clocks.tick', async (tick) => {
  const line = tick.clocks.map((c) => `${c.id} ${c.bar}.${c.beat} @ ${c.bpm.toFixed(1)}`).join('   ');
  process.stdout.write('\r' + line + '      ');
  const a = tick.clocks.find((c) => c.id === 'a');
  if (a && a.bar !== lastBar && a.bar % 2 === 1 && a.bar > 1) {
    lastBar = a.bar;
    if (a.bpm < 180) await ms.clocks.setTempo({ clock: 'a', bpm: a.bpm + 10 });
  }
});

await ms.transport.play();
process.on('SIGINT', async () => {
  await ms.transport.stop();
  ms.close();
  process.exit(0);
});
