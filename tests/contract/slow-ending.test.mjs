// clocks.slowEnding: the last bars of a clock slow down into the end.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('the last bars slow down and one undo takes it back', () =>
  withServer([], async (s) => {
    // Nothing plays on the clock yet.
    assert.equal((await s.rpc('clocks.slowEnding', { clock: 'a' })).error.code, 1004);

    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 16 });
    const bpm = (await ok(s, 'clocks.get', { clock: 'a' })).bpm;
    // A clock with one tempo lists no changes.
    const changes = async () => ((await ok(s, 'clocks.get', { clock: 'a' })).tempos ?? []).length;
    assert.ok((await changes()) <= 1);

    for (const params of [{ clock: 'a', bars: 0 }, { clock: 'a', bars: 9 }, { clock: 'a', to: 10 }, { clock: 'a', to: 100 }])
      assert.notEqual((await s.rpc('clocks.slowEnding', params)).error, undefined, JSON.stringify(params));
    assert.equal((await s.rpc('clocks.slowEnding', { clock: 'nope' })).error.code, 1001);

    const slowed = await ok(s, 'clocks.slowEnding', { clock: 'a', bars: 1, to: 50 });
    assert.deepEqual(slowed.tempos, [
      { at: 0, bpm, ramp: false },
      { at: 12, bpm, ramp: true },
      { at: 16, bpm: bpm / 2, ramp: false },
    ]);
    assert.deepEqual((await ok(s, 'clocks.get', { clock: 'a' })).tempos, slowed.tempos);

    // The tempo changes there already.
    assert.equal((await s.rpc('clocks.slowEnding', { clock: 'a' })).error.code, 1004);

    await ok(s, 'project.undo', {});
    assert.ok((await changes()) <= 1);
    assert.equal((await ok(s, 'clocks.get', { clock: 'a' })).bpm, bpm);

    // The defaults: two bars, to 70 percent.
    const plain = await ok(s, 'clocks.slowEnding', { clock: 'a' });
    assert.equal(plain.tempos[1].at, 8);
    assert.equal(plain.tempos[2].bpm, Math.round(bpm * 700) / 1000);
  }));
