// mixer.duplicateGroup over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a group is duplicated with its tracks, their clips and the groups inside it', () =>
  withServer([], async (s) => {
    const kick = await ok(s, 'tracks.add', { kind: 'midi', name: 'Kick' });
    const snare = await ok(s, 'tracks.add', { kind: 'midi', name: 'Snare' });
    await ok(s, 'clips.addMidi', { track: kick.id, start: 0, length: 4 });
    await ok(s, 'clips.addMidi', { track: snare.id, start: 4, length: 4 });
    await ok(s, 'tracks.update', { track: snare.id, gain: 0.5 });
    const shells = await ok(s, 'mixer.addGroup', { name: 'Shells', members: [snare.id] });
    const drums = await ok(s, 'mixer.addGroup', { name: 'Drums', members: [kick.id, shells.id] });
    const before = (await ok(s, 'tracks.list', {})).tracks.length;

    const copy = await ok(s, 'mixer.duplicateGroup', { group: drums.id });
    assert.equal(copy.name, 'Drums 2');
    assert.equal(copy.output, drums.output);
    assert.equal(copy.members.length, 2);
    const tracks = (await ok(s, 'tracks.list', {})).tracks;
    assert.equal(tracks.length, before + 2);
    const kick2 = tracks.find((t) => t.name === 'Kick 2');
    const snare2 = tracks.find((t) => t.name === 'Snare 2');
    assert.ok(copy.members.includes(kick2.id));
    assert.equal((await ok(s, 'tracks.get', { track: kick2.id })).clips.length, 1);
    assert.equal((await ok(s, 'tracks.get', { track: snare2.id })).clips[0].start, 4);
    // The copied track keeps its settings and sits in the copied inner group.
    assert.equal((await ok(s, 'tracks.get', { track: snare2.id })).gain, 0.5);
    const groups = (await ok(s, 'mixer.groups', {})).groups;
    const shells2 = groups.find((g) => g.name === 'Shells 2');
    assert.equal(shells2.output, copy.id);
    assert.deepEqual(shells2.members, [snare2.id]);
    // The original is untouched.
    assert.deepEqual(groups.find((g) => g.id === drums.id).members.sort(), [kick.id, shells.id].sort());

    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.list', {})).tracks.length, before);

    const bare = await ok(s, 'mixer.duplicateGroup', { group: drums.id, clips: false });
    const empty = (await ok(s, 'tracks.list', {})).tracks.find((t) => t.name === 'Kick 2');
    assert.equal((await ok(s, 'tracks.get', { track: empty.id })).clips.length, 0);
    assert.ok(bare.id);
    assert.ok((await s.rpc('mixer.duplicateGroup', { group: 'g99' })).error);
  }));
