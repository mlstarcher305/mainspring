// clips.double over the API: the content is written a second time and the clip is twice as long.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a doubled clip plays its notes twice, a doubled loop is twice as long, and a pattern clip is refused', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const notes = [
      { start: 0, length: 1, pitch: 60, velocity: 0.8 },
      { start: 2, length: 1, pitch: 64, velocity: 0.6 },
    ];
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes });
    const doubled = await ok(s, 'clips.double', { track: track.id, clip: clip.id });
    assert.equal(doubled.added, 2);
    assert.equal(doubled.clip.length, 8);
    assert.deepEqual(doubled.clip.notes.map((n) => [n.start, n.pitch]), [[0, 60], [2, 64], [4, 60], [6, 64]]);
    assert.equal(doubled.clip.notes[3].velocity, notes[1].velocity);

    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'tracks.get', { track: track.id })).clips[0];
    assert.equal(back.length, 4);
    assert.equal(back.notes.length, 2);

    const looped = await ok(s, 'clips.addMidi', { track: track.id, start: 16, length: 8, notes: [notes[0]] });
    await ok(s, 'clips.setLoop', { track: track.id, clip: looped.id, loop: 2 });
    const longer = await ok(s, 'clips.double', { track: track.id, clip: looped.id });
    assert.equal(longer.clip.loop, 4);
    assert.equal(longer.clip.length, 8);
    assert.deepEqual(longer.clip.notes.map((n) => n.start), [0, 2]);

    const pattern = await ok(s, 'clips.addMidi', { track: track.id, start: 32, length: 4 });
    await ok(s, 'clips.setPattern', { track: track.id, clip: pattern.id, pattern: 'c e g' });
    assert.ok((await s.rpc('clips.double', { track: track.id, clip: pattern.id })).error, 'a pattern clip is refused');
  }));
