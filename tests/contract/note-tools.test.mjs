// Glide and strum over the API: what changes, undo, and what is refused.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('strum and glide edit a clip in one undo step each', () =>
  withServer([], async (s) => {
    const notes = [
      { start: 0, length: 1, pitch: 60, velocity: 0.8 },
      { start: 0, length: 1, pitch: 67, velocity: 0.8 },
      { start: 1, length: 1, pitch: 62, velocity: 0.8 },
    ];
    const clip = await ok(s, 'clips.addMidi', { track: 'bells', start: 0, length: 4, notes });
    const id = clip.id;

    let r = await ok(s, 'clips.strum', { track: 'bells', clip: id, step: 0.125, down: true });
    assert.equal(r.changed, 1);
    // The high note leads; the low one starts an eighth of a quarter later and they end together.
    assert.deepEqual(r.clip.notes.map((n) => [n.pitch, n.start, n.length]), [[60, 0.125, 0.875], [67, 0, 1], [62, 1, 1]]);
    await ok(s, 'project.undo', {});

    r = await ok(s, 'clips.glide', { track: 'bells', clip: id, glide: 0.5 });
    assert.equal(r.changed, 2);
    const g = r.clip.notes.find((n) => n.pitch === 67);
    assert.deepEqual(g.expression, [{ at: 0.5, type: 'bend', value: 0 }, { at: 1, type: 'bend', value: -5 }]);
    // Nothing left to do the second time, and no chords among single notes.
    assert.equal((await ok(s, 'clips.glide', { track: 'bells', clip: id, glide: 0.5 })).changed, 0);
    assert.equal((await ok(s, 'clips.strum', { track: 'bells', clip: id, notes: [2] })).changed, 0);

    for (const method of ['clips.strum', 'clips.glide']) {
      const bad = await s.rpc(method, { track: 'bells', clip: 'nope' });
      assert.ok(bad.error, `${method} on a clip that is not there`);
    }
  }));
