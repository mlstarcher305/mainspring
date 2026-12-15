// tracks.removeEmpty over the API: the tracks without clips go in one undo step.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const ids = async (s) => (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);

test('the tracks without clips are removed and one undo brings them back', () =>
  withServer([], async (s) => {
    // Nothing on the timeline: refused, nothing would be left.
    assert.equal((await s.rpc('tracks.removeEmpty', {})).error?.code, 1004);
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    await ok(s, 'tracks.add', { kind: 'audio', name: 'Vocal' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 4 });
    const all = await ids(s);
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { removed } = await ok(s, 'tracks.removeEmpty', {});
    assert.deepEqual(removed, all.filter((id) => id !== keys.id));
    assert.deepEqual(await ids(s), [keys.id]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Remove empty tracks');

    // Every track has a clip now: refused, and no undo step.
    assert.equal((await s.rpc('tracks.removeEmpty', {})).error?.code, 1004);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    await ok(s, 'project.undo', {});
    assert.deepEqual(await ids(s), all);
  }));
