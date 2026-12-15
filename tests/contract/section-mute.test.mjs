// markers.muteTrack: one track silent over one section.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const pieces = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.map((c) => [c.start, c.length, c.muted]).sort((a, b) => a[0] - b[0]);

test('a track is muted over a section, the rest of it plays, and it comes back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const drums = await ok(s, 'tracks.add', { kind: 'midi', name: 'Drums', clock: clock.id });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: drums.id, start: 0, length: 24 });  // 0 to 12 s
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24 });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });

    const muted = await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id });
    assert.equal(muted.clips, 1);
    assert.equal(muted.marker.name, 'Verse');
    assert.deepEqual(await pieces(s, drums.id), [[0, 8, false], [8, 8, true], [16, 8, false]]);
    assert.equal((await pieces(s, keys.id)).length, 1);
    assert.equal((await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id })).clips, 0);

    assert.equal((await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id, muted: false })).clips, 1);
    assert.deepEqual((await pieces(s, drums.id)).map((p) => p[2]), [false, false, false]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await pieces(s, drums.id)).length, 1);

    assert.equal((await s.rpc('markers.muteTrack', { id: 'm99', track: drums.id })).error?.code, 1001);
    assert.equal((await s.rpc('markers.muteTrack', { id: verse.id, track: 'nothing' })).error?.code, 1001);
  }));

test('a section is thinned to its drums, to drums and bass, and brought back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Low', clock: clock.id });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const n = (pitch) => [{ start: 0, length: 1, pitch }];
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 24, notes: n(36) });  // 0 to 12 s
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 24, notes: n(36) });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: n(64) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    const middle = async (track) => (await pieces(s, track)).find((p) => p[0] === 8)?.[2] ?? false;
    const before = (await ok(s, 'project.history', {})).undo.length;

    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'drums' })).clips, 2);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, true, true]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'drums' })).clips, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);

    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'rhythm' })).clips, 1);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, false, true]);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'noDrums' })).clips, 2);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [true, false, false]);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'all' })).clips, 1);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, false, false]);
    assert.deepEqual((await pieces(s, keys.id)).map((p) => p[0]), [0, 8, 16]);  // the rest of the song plays on

    await ok(s, 'tracks.remove', { track: kit.id });
    const refused = await s.rpc('markers.breakDown', { id: verse.id, keep: 'drums' });
    assert.equal(refused.error?.code, 1004);
    assert.match(refused.error.message, /drum/);
    assert.equal((await s.rpc('markers.breakDown', { id: verse.id, keep: 'some' })).error?.code, -32602);
    assert.equal((await s.rpc('markers.breakDown', { id: 'm99', keep: 'all' })).error?.code, 1001);
  }));
