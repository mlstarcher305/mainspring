// markers.duplicateSection and markers.removeSection over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const starts = async (s, track) => (await ok(s, 'tracks.get', { track })).clips.map((c) => c.start).sort((a, b) => a - b);

test('a section is played twice with a marker of its own, and taken out with its marker', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 8 });   // 0 to 4 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 8 });   // 4 to 8 s
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse', colour: 3 });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });

    const twice = await ok(s, 'markers.duplicateSection', { id: verse.id });
    assert.equal(twice.from, 0);
    assert.equal(twice.length, 4);
    assert.equal(twice.marker.name, 'Verse');
    assert.equal(twice.marker.colour, 3);
    assert.equal(twice.marker.seconds, 4);
    assert.deepEqual(await starts(s, track.id), [0, 8, 16]);
    let markers = (await ok(s, 'markers.list', {})).markers;
    assert.equal(markers.find((m) => m.id === chorus.id).seconds, 8);

    // The last marker's section ends with the last clip.
    const last = await ok(s, 'markers.duplicateSection', { id: chorus.id });
    assert.equal(last.from, 8);
    assert.equal(last.length, 4);
    assert.deepEqual(await starts(s, track.id), [0, 8, 16, 24]);

    const gone = await ok(s, 'markers.removeSection', { id: twice.marker.id });
    assert.deepEqual(gone, { removed: twice.marker.id, from: 4, length: 4 });
    assert.deepEqual(await starts(s, track.id), [0, 8, 16]);
    markers = (await ok(s, 'markers.list', {})).markers;
    assert.equal(markers.find((m) => m.id === twice.marker.id), undefined);
    assert.equal(markers.find((m) => m.id === chorus.id).seconds, 4);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, track.id), [0, 8, 16, 24]);

    const empty = await ok(s, 'markers.add', { seconds: 500, name: 'Nothing here' });
    assert.ok((await s.rpc('markers.duplicateSection', { id: empty.id })).error, 'no section after the last clip');
    assert.ok((await s.rpc('markers.removeSection', { id: 'm99' })).error, 'an unknown marker is refused');
  }));
