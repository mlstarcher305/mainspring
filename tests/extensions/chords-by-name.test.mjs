// Chords written by name over the API and from the command line.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('clocks.writeChords reads a line of chords into bars', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'chords test' });
    try {
      const clock = (await ms.clocks.list()).clocks[0];
      const bar = (clock.meter.numerator * 4) / clock.meter.denominator;
      let got = await ms.clocks.writeChords({ clock: clock.id, text: 'Dm7 G7 | Cmaj7 | % A7' });
      assert.deepEqual(got.chords.map((c) => [c.at, c.name]), [[0, 'Dm7'], [bar / 2, 'G7'], [bar, 'Cmaj7'], [bar * 2.5, 'A7']]);

      // Typed further along, it leaves what is before it.
      got = await ms.clocks.writeChords({ clock: clock.id, text: 'F#m Bb', at: bar * 4 });
      assert.deepEqual(got.chords.slice(-2).map((c) => [c.at, c.root, c.type]), [[bar * 4, 6, 'min'], [bar * 5, 10, 'maj']]);
      assert.equal(got.chords.length, 6);

      // A word that is not a chord is named and nothing changes.
      await assert.rejects(ms.clocks.writeChords({ clock: clock.id, text: 'C Hm7' }), (e) => e.code === 1004 && /'Hm7'/.test(e.message));
      await assert.rejects(ms.clocks.writeChords({ clock: clock.id, text: 'C/E' }), (e) => e.code === 1004);
      assert.equal((await ms.clocks.list()).clocks[0].chords.length, 6);

      // One undo step for each call.
      await ms.project.undo();
      assert.equal((await ms.clocks.list()).clocks[0].chords.length, 4);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
