// project.swing: one swing for every MIDI track.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
// A track that plays straight lists no swing.
const swings = async (s) => {
  const out = {};
  for (const t of (await ok(s, 'tracks.list', {})).tracks) out[t.id] = (await ok(s, 'tracks.get', { track: t.id })).swing ?? 0;
  return out;
};

test('every MIDI track gets the swing, and straight takes it off', () =>
  withServer([], async (s) => {
    const audio = await ok(s, 'tracks.add', { kind: 'audio', name: 'Voice' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.equal((await ok(s, 'project.swing', { swing: 0 })).tracks, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);

    assert.notEqual((await s.rpc('project.swing', { swing: 0.9 })).error, undefined);
    assert.notEqual((await s.rpc('project.swing', { swing: 0.2, grid: 0.3 })).error, undefined);
    assert.equal((await s.rpc('project.swing', { swing: 0.2, tracks: ['nope'] })).error.code, 1004);

    assert.deepEqual(await ok(s, 'project.swing', { swing: 0.25 }), { swing: 0.25, grid: 0.5, tracks: 2 });
    assert.deepEqual(await swings(s), { drums: 0.25, bells: 0.25, [audio.id]: 0 });
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    assert.equal((await ok(s, 'project.swing', { swing: 0.25 })).tracks, 0);

    assert.equal((await ok(s, 'project.swing', { swing: 0.5, grid: 0.25, tracks: ['drums'] })).tracks, 1);
    assert.equal((await swings(s)).drums, 0.5);
    assert.equal((await swings(s)).bells, 0.25);

    assert.equal((await ok(s, 'project.swing', { swing: 0 })).tracks, 2);
    assert.deepEqual(await swings(s), { drums: 0, bells: 0, [audio.id]: 0 });
    await ok(s, 'project.undo', {});
    assert.equal((await swings(s)).drums, 0.5);
  }));
