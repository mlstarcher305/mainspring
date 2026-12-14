// markers.fillSections: one section's clips copied over every section of the same name.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const clips = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.map((c) => [c.start, c.length]).sort((a, b) => a[0] - b[0]);

test('every verse gets the first verse, a shorter one as much as fits, in one undo step', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const add = (start, length) => ok(s, 'clips.addMidi', { track: track.id, start, length });
    await add(0, 4);   // verse one: 0 to 2 s
    await add(4, 4);   //            2 to 4 s
    await add(8, 8);   // chorus: 4 to 8 s
    await add(16, 2);  // verse two holds something else
    await add(24, 6);  // verse three ends with the last clip, at 15 s: three seconds long
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 12, name: 'Verse' });

    const done = await ok(s, 'markers.fillSections', { id: verse.id });
    assert.equal(done.sections, 2);
    assert.equal(done.marker.id, verse.id);
    assert.deepEqual(await clips(s, track.id), [[0, 4], [4, 4], [8, 8], [16, 4], [20, 4], [24, 4], [28, 2]]);
    assert.equal((await ok(s, 'markers.list', {})).markers.length, 4);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await clips(s, track.id), [[0, 4], [4, 4], [8, 8], [16, 2], [24, 6]]);

    // No other section is called Chorus.
    const refused = await s.rpc('markers.fillSections', { id: chorus.id });
    assert.equal(refused.error.code, 1004);
  }));
