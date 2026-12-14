// clips.repeat over the API: copies end to end, one undo step.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a repeated clip gets its copies one after another, and one undo takes them all away', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const note = { start: 1, length: 0.5, pitch: 67, velocity: 0.7 };
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 4, length: 2, notes: [note] });
    await ok(s, 'clips.rename', { track: track.id, clip: clip.id, name: 'Riff' });

    const { clips } = await ok(s, 'clips.repeat', { track: track.id, clip: clip.id, times: 4 });
    assert.deepEqual(clips.map((c) => c.start), [6, 8, 10, 12]);
    for (const c of clips) {
      assert.equal(c.length, 2);
      assert.equal(c.name, 'Riff');
      assert.equal(c.notes.length, 1);
      assert.equal(c.notes[0].pitch, 67);
    }
    assert.equal((await ok(s, 'tracks.get', { track: track.id })).clips.length, 5);

    // Left out, `times` is one copy.
    const once = await ok(s, 'clips.repeat', { track: track.id, clip: clips[3].id });
    assert.deepEqual(once.clips.map((c) => c.start), [14]);

    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: track.id })).clips.length, 1);

    const tooMany = await s.rpc('clips.repeat', { track: track.id, clip: clip.id, times: 65 });
    assert.ok(tooMany.error, 'more than 64 copies is refused');
  }));
