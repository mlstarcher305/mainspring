// Chords written by name, and MIDI-effect parameters as strip controls, over the API.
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
      await assert.rejects(ms.clocks.writeChords({ clock: clock.id, text: 'C/Em' }), (e) => e.code === 1004);
      assert.equal((await ms.clocks.list()).clocks[0].chords.length, 6);

      // Slash chords carry their bass note, and bigger chords have names.
      got = await ms.clocks.writeChords({ clock: clock.id, text: 'C/E G13', at: bar * 6 });
      assert.deepEqual(got.chords.slice(-2).map((c) => [c.name, c.type, c.bass]), [['C/E', 'maj', 4], ['G13', '13', undefined]]);
      got = await ms.clocks.setChords({ clock: clock.id, chords: [{ at: 0, root: 2, type: 'm7', bass: 7 }, { at: 4, root: 5, type: 'maj9' }] });
      assert.deepEqual(got.chords.map((c) => c.name), ['Dm7/G', 'Fmaj9']);
      await assert.rejects(ms.clocks.setChords({ clock: clock.id, chords: [{ at: 0, root: 0, type: 'maj', bass: 12 }] }));
      await ms.project.undo();
      await ms.project.undo();

      // One undo step for each call.
      await ms.project.undo();
      assert.equal((await ms.clocks.list()).clocks[0].chords.length, 4);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));

test('a MIDI effect parameter is a strip control over the API', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'midifx control test' });
    try {
      const track = (await ms.tracks.list()).tracks.find((t) => t.kind === 'midi').id;
      await ms.midifx.add({ track, kind: 'builtin', name: 'arpeggiator' });
      await ms.mixer.pinControl({ strip: track, control: { target: 'midifx:0:gate' } });
      const read = async () => (await ms.mixer.controls({ strip: track })).controls.find((c) => c.id === 'midifx:0:gate');
      assert.equal((await read()).label, 'Gate');
      await ms.mixer.setControl({ strip: track, control: 'midifx:0:gate', value: 0.3 });
      assert.ok(Math.abs((await read()).value - 0.3) < 1e-6);
      const fx = (await ms.midifx.list({ track })).effects[0];
      assert.ok(Math.abs(fx.params.find((p) => p.id === 'gate').value - 0.3) < 1e-6);
      await assert.rejects(ms.mixer.pinControl({ strip: track, control: { target: 'midifx:3:gate' } }), (e) => e.code === 1004);
      await ms.midifx.remove({ track, index: 0 });
      assert.equal(await read(), undefined);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));

test('a MIDI effect parameter takes an automation lane over the API', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'midifx lane test' });
    try {
      await ms.midifx.add({ track: 'bells', kind: 'builtin', name: 'arpeggiator' });
      const points = [{ quarter: 0, value: 1, step: true }, { quarter: 8, value: 2, step: true }];
      let strip = await ms.mixer.setAutomation({ strip: 'bells', target: 'midifx:0:rate', points });
      assert.deepEqual(strip.automation.map((l) => [l.target, l.points.length]), [['midifx:0:rate', 2]]);
      await assert.rejects(ms.mixer.setAutomation({ strip: 'bells', target: 'midifx:0:nothing', points }), (e) => e.code === 1004);
      await assert.rejects(ms.mixer.setAutomation({ strip: 'bells', target: 'midifx:4:rate', points }), (e) => e.code === 1004);
      await assert.rejects(ms.mixer.setAutomation({ strip: 'main', target: 'midifx:0:rate', points }), (e) => e.code === 1004);
      // The lane follows its effect and goes with it.
      await ms.midifx.add({ track: 'bells', kind: 'builtin', name: 'scale', index: 0 });
      strip = await ms.mixer.strip({ strip: 'bells' });
      assert.equal(strip.automation[0].target, 'midifx:1:rate');
      await ms.midifx.remove({ track: 'bells', index: 1 });
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).automation.length, 0);
      await ms.project.undo();
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).automation[0].target, 'midifx:1:rate');
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
