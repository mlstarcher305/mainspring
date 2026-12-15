// project.humanize: every part's timing and velocities loosen in one step.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const notesOf = async (s, track) => (await ok(s, 'tracks.get', { track })).clips.flatMap((c) => c.notes ?? []);

test('the whole song loosens and one undo takes it back', () =>
  withServer([], async (s) => {
    const before = (await ok(s, 'project.history', {})).undo.length;
    // Nothing to loosen yet: zeros and no undo step.
    assert.deepEqual(await ok(s, 'project.humanize', {}), { clips: 0, notes: 0 });
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);

    const notes = Array.from({ length: 8 }, (_, k) => ({ start: k + 1, length: 0.5, pitch: 60, velocity: 0.7 }));
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 16, notes });
    await ok(s, 'clips.addMidi', { track: 'bells', start: 0, length: 16, notes });

    assert.equal((await s.rpc('project.humanize', { timing: 0, velocity: 0 })).error.code, 1004);
    assert.equal((await s.rpc('project.humanize', { tracks: ['nope'] })).error.code, 1004);
    assert.notEqual((await s.rpc('project.humanize', { timing: 2 })).error, undefined);

    const loose = await ok(s, 'project.humanize', { timing: 0.02, velocity: 0.08, seed: 3 });
    assert.deepEqual(loose, { clips: 2, notes: 16 });
    const drums = await notesOf(s, 'drums'), bells = await notesOf(s, 'bells');
    drums.forEach((n, k) => {
      assert.ok(Math.abs(n.start - (k + 1)) <= 0.02 + 1e-9);
      assert.ok(Math.abs(n.velocity - 0.7) <= 0.08 + 1e-6);
    });
    assert.notDeepEqual(drums.map((n) => n.start), bells.map((n) => n.start));

    // The same seed on the same song gives the same result.
    await ok(s, 'project.undo', {});
    assert.deepEqual((await notesOf(s, 'drums')).map((n) => n.start), notes.map((n) => n.start));
    await ok(s, 'project.humanize', { timing: 0.02, velocity: 0.08, seed: 3 });
    assert.deepEqual(await notesOf(s, 'drums'), drums);
    await ok(s, 'project.undo', {});

    // One track, velocities only.
    assert.deepEqual(await ok(s, 'project.humanize', { timing: 0, tracks: ['bells'] }), { clips: 1, notes: 8 });
    assert.deepEqual((await notesOf(s, 'bells')).map((n) => n.start), notes.map((n) => n.start));
    assert.deepEqual((await notesOf(s, 'drums')).map((n) => n.velocity), notes.map((n) => n.velocity));
  }));
