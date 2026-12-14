// clips.repeat with `until` and `toEnd`: copies up to a place, the last one cut short.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a clip repeats up to a time, up to the next clip, and to the end of the song', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    const a = await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 60 }] });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === (keys.clock ?? 'a')) ?? (await ok(s, 'clocks.list', {})).clocks[0];
    const seconds = (quarters) => (quarters * 60) / clock.bpm;
    const shape = (clips) => clips.map((c) => [c.start, c.length]);

    // Fourteen quarters in: two whole copies and half of a third.
    let done = await ok(s, 'clips.repeat', { track: keys.id, clip: a.id, until: seconds(14) });
    assert.deepEqual(shape(done.clips), [[4, 4], [8, 4], [12, 2]]);
    assert.equal(done.clips[2].notes.length, 1);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips.length, 1);

    // The next clip on the lane is a wall and stays put.
    const wall = await ok(s, 'clips.addMidi', { track: keys.id, start: 10, length: 2 });
    done = await ok(s, 'clips.repeat', { track: keys.id, clip: a.id, until: seconds(40) });
    assert.deepEqual(shape(done.clips), [[4, 4], [8, 2]]);
    const after = (await ok(s, 'tracks.get', { track: keys.id })).clips.find((c) => c.id === wall.id);
    assert.equal(after.start, 10);
    await ok(s, 'project.undo', {});
    await ok(s, 'clips.remove', { track: keys.id, clip: wall.id });

    // To the end of the song: where the last clip of any track ends.
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 9 });
    done = await ok(s, 'clips.repeat', { track: keys.id, clip: a.id, toEnd: true });
    assert.deepEqual(shape(done.clips), [[4, 4], [8, 1]]);
    await ok(s, 'project.undo', {});

    // No room, or more than one way of saying how far: refused.
    assert.match((await s.rpc('clips.repeat', { track: keys.id, clip: a.id, until: seconds(4) })).error.message, /no room/);
    assert.ok((await s.rpc('clips.repeat', { track: keys.id, clip: a.id, times: 2, toEnd: true })).error);
    assert.ok((await s.rpc('clips.repeat', { track: keys.id, clip: a.id, until: -1 })).error);
  }));
