// A clock's tuning over the API: presets, cents, Scala text, and what is refused.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a tuning is set by preset, by cents or from a Scala file, and cleared', () =>
  withServer([], async (s) => {
    const { tunings } = await ok(s, 'clocks.tunings', {});
    assert.ok(tunings.length >= 10);
    for (const t of tunings) {
      assert.ok(t.cents.length >= 1, t.id);
      for (let i = 1; i < t.cents.length; ++i) assert.ok(t.cents[i] > t.cents[i - 1], `${t.id} rises`);
    }
    assert.equal(tunings.find((t) => t.id === '19equal').cents.length, 19);

    let clock = await ok(s, 'clocks.setTuning', { clock: 'a', preset: 'meantone' });
    assert.equal(clock.tuning.id, 'meantone');
    assert.equal(clock.tuning.name, 'Quarter-comma meantone');
    assert.equal(clock.tuning.root, 60);
    assert.ok(Math.abs(clock.tuning.cents[3] - 386.313714) < 1e-5, 'pure major third');
    // The other clock is left alone, and clocks.get and clocks.list show the tuning.
    assert.equal((await ok(s, 'clocks.get', { clock: 'b' })).tuning, undefined);
    assert.equal((await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === 'a').tuning.id, 'meantone');

    clock = await ok(s, 'clocks.setTuning', { clock: 'a', cents: [240, 480, 720, 960, 1200], root: 62, name: 'Slendro-ish' });
    assert.deepEqual(clock.tuning, { name: 'Slendro-ish', root: 62, cents: [240, 480, 720, 960, 1200], a4: 440 });

    clock = await ok(s, 'clocks.setTuning', { clock: 'a', scala: '! test.scl\nPure fifths and a third\n3\n5/4\n3/2\n2/1\n' });
    assert.equal(clock.tuning.name, 'Pure fifths and a third');
    assert.equal(clock.tuning.cents.length, 3);
    assert.ok(Math.abs(clock.tuning.cents[1] - 701.955001) < 1e-5);

    // One undo step each; with nothing given the clock is back in twelve equal steps.
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'clocks.get', { clock: 'a' })).tuning.name, 'Slendro-ish');
    clock = await ok(s, 'clocks.setTuning', { clock: 'a' });
    assert.equal(clock.tuning, undefined);

    // Refused: an unknown preset, steps that fall, two ways at once, a broken Scala file.
    assert.equal((await s.rpc('clocks.setTuning', { clock: 'a', preset: 'nope' })).error.code, 1001);
    assert.ok((await s.rpc('clocks.setTuning', { clock: 'a', cents: [200, 100] })).error);
    assert.ok((await s.rpc('clocks.setTuning', { clock: 'a', preset: 'just', cents: [1200] })).error);
    const broken = await s.rpc('clocks.setTuning', { clock: 'a', scala: 'name\n3\n100.0\n' });
    assert.match(broken.error.message, /3 notes but has 1/);
    assert.equal((await ok(s, 'clocks.get', { clock: 'a' })).tuning, undefined);
  }));

test('concert pitch moves every key, with or without a scale', () =>
  withServer([], async (s) => {
    let clock = await ok(s, 'clocks.setTuning', { clock: 'a', a4: 432 });
    assert.deepEqual(clock.tuning, { name: 'Twelve equal steps', root: 60, cents: [], a4: 432 });
    clock = await ok(s, 'clocks.setTuning', { clock: 'a', preset: 'just', a4: 415 });
    assert.equal(clock.tuning.id, 'just');
    assert.equal(clock.tuning.a4, 415);
    // Left out, it is 440 again; and with nothing at all the tuning is gone.
    clock = await ok(s, 'clocks.setTuning', { clock: 'a', preset: 'just' });
    assert.equal(clock.tuning.a4, 440);
    clock = await ok(s, 'clocks.setTuning', { clock: 'a', a4: 440 });
    assert.equal(clock.tuning, undefined);
    for (const a4 of [100, 900]) {
      const reply = await s.rpc('clocks.setTuning', { clock: 'a', a4 });
      assert.ok(reply.error, `a4 ${a4} is refused`);
    }
  }));

test('a keyboard mapping sets the root and concert pitch of a scale', () =>
  withServer([], async (s) => {
    const scala = '! t.scl\nThree notes\n3\n5/4\n3/2\n2/1\n';
    const clock = await ok(s, 'clocks.setTuning', { clock: 'a', scala, kbm: '0\n0\n127\n57\n57\n216\n3\n' });
    assert.equal(clock.tuning.root, 57);
    assert.ok(Math.abs(clock.tuning.a4 - 432) < 1e-6, `a4 ${clock.tuning.a4}`);
    // A mapping that skips a key becomes a keyboard map.
    const mapped = await ok(s, 'clocks.setTuning', { clock: 'a', scala, kbm: '3\n0\n127\n60\n60\n261.6255653\n2\n0\nx\n1\n' });
    assert.deepEqual(mapped.tuning.keys, [0, -1, 1]);
    assert.equal(mapped.tuning.keysOctave, 2);
  }));

test('a keyboard map says which keys play which notes', () =>
  withServer([], async (s) => {
    const keys = [0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6];
    const cents = [200, 400, 500, 700, 900, 1100, 1200];
    const clock = await ok(s, 'clocks.setTuning', { clock: 'a', cents, keys });
    assert.deepEqual(clock.tuning.keys, keys);
    assert.equal(clock.tuning.keysOctave, 7, 'one period of the scale when left out');
    // A range of keys that play, with or without a map.
    const ranged = await ok(s, 'clocks.setTuning', { clock: 'a', firstKey: 36, lastKey: 84 });
    assert.equal(ranged.tuning.firstKey, 36);
    assert.equal(ranged.tuning.lastKey, 84);
    assert.ok((await s.rpc('clocks.setTuning', { clock: 'a', firstKey: 90, lastKey: 80 })).error);
    await ok(s, 'clocks.setTuning', { clock: 'a', cents, keys });
    // A map alone spreads twelve equal steps.
    const alone = await ok(s, 'clocks.setTuning', { clock: 'a', keys: [0, 2, 4, 6, 8, 10], keysOctave: 12 });
    assert.deepEqual(alone.tuning.cents, []);
    assert.equal(alone.tuning.keysOctave, 12);
    // It is saved with the project and comes back.
    const saved = (await ok(s, 'project.get', { document: true })).document;
    assert.deepEqual(saved.clocks.find((c) => c.id === 'a').tuning.keys, [0, 2, 4, 6, 8, 10]);
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'clocks.get', { clock: 'a' })).tuning.keys, keys);
    for (const bad of [{ keys: [-1, -1] }, { keys: [0, 1], kbm: '0\n0\n127\n60\n69\n440\n12\n' }]) {
      const reply = await s.rpc('clocks.setTuning', { clock: 'a', ...bad });
      assert.ok(reply.error, JSON.stringify(bad));
    }
  }));
