// project.insertTime, deleteTime and duplicateTime over the API: clips and markers on every track move together.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const starts = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.map((c) => c.start).sort((a, b) => a - b);

test('time edits move clips and markers on every track and undo in one step', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    // 120 a minute: seconds 2 to 4 are quarters 4 to 8.
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 4 });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 4, length: 8 });
    await ok(s, 'clips.addMidi', { track: bass.id, start: 8, length: 4 });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const history = async () => (await ok(s, 'project.history', {})).undo;
    const before = (await history()).length;
    const markerAt = async () => (await ok(s, 'markers.list', {})).markers.find((m) => m.id === chorus.id)?.seconds;

    assert.deepEqual(await ok(s, 'project.insertTime', { at: 3, length: 2 }), { from: 3, length: 2 });
    assert.deepEqual(await starts(s, keys.id), [0, 4, 10]);
    assert.deepEqual(await starts(s, bass.id), [12]);
    assert.equal(await markerAt(), 6);
    assert.equal((await history()).length, before + 1);
    assert.equal((await history()).at(-1), 'Insert time');
    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, keys.id), [0, 4]);

    assert.deepEqual(await ok(s, 'project.deleteTime', { from: 2, to: 4 }), { from: 2, length: 2 });
    assert.deepEqual(await starts(s, keys.id), [0, 4]);
    assert.deepEqual(await starts(s, bass.id), [4]);
    assert.equal(await markerAt(), 2);
    await ok(s, 'project.undo', {});

    assert.deepEqual(await ok(s, 'project.duplicateTime', { from: 0, to: 2 }), { from: 0, length: 2 });
    assert.deepEqual(await starts(s, keys.id), [0, 4, 8]);
    assert.deepEqual(await starts(s, bass.id), [12]);
    assert.equal(await markerAt(), 6);
    assert.equal((await history()).at(-1), 'Duplicate time');

    const bad = await s.rpc('project.deleteTime', { from: 4, to: 2 });
    assert.equal(bad.error?.code, 1004);
  }));
