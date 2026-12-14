// clips.setColour over the API: a clip's own colour is on the clip, goes away with -1 and is undone.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test("a clip takes a colour of its own, gives it back with -1 and refuses one the theme doesn't have", () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4 });
    assert.equal(clip.colour, undefined, 'a new clip has its track\'s colour');

    const coloured = await ok(s, 'clips.setColour', { track: track.id, clip: clip.id, colour: 5 });
    assert.equal(coloured.colour, 5);
    const listed = (await ok(s, 'tracks.get', { track: track.id })).clips.find((c) => c.id === clip.id);
    assert.equal(listed.colour, 5);

    const refused = await s.rpc('clips.setColour', { track: track.id, clip: clip.id, colour: 6 });
    assert.ok(refused.error, 'a seventh colour is refused');
    const missing = await s.rpc('clips.setColour', { track: track.id, clip: 'nothing', colour: 1 });
    assert.ok(missing.error, 'an unknown clip is refused');

    await ok(s, 'project.undo', {});
    const undone = (await ok(s, 'tracks.get', { track: track.id })).clips.find((c) => c.id === clip.id);
    assert.equal(undone.colour, undefined);
    await ok(s, 'project.redo', {});

    const plain = await ok(s, 'clips.setColour', { track: track.id, clip: clip.id, colour: -1 });
    assert.equal(plain.colour, undefined);
  }));
