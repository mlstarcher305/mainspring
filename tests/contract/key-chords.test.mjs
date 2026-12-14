// clocks.keyChords: the chords a clock's key offers.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('the chords of the key are listed, as triads or sevenths, and can be written back', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.list', {})).clocks[0].id;
    assert.match((await s.rpc('clocks.keyChords', { clock })).error.message, /no key/);

    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    const triads = await ok(s, 'clocks.keyChords', { clock });
    assert.deepEqual(triads.key, { root: 7, scale: 'major' });
    assert.deepEqual(triads.chords.map((c) => c.name), ['G', 'Am', 'Bm', 'C', 'D', 'Em', 'F#dim']);
    assert.deepEqual(triads.chords.map((c) => c.step), [1, 2, 3, 4, 5, 6, 7]);
    const sevenths = await ok(s, 'clocks.keyChords', { clock, sevenths: true });
    assert.deepEqual(sevenths.chords.map((c) => c.name), ['Gmaj7', 'Am7', 'Bm7', 'Cmaj7', 'D7', 'Em7', 'F#m7b5']);

    // One, four, five, one: straight onto the chord lane.
    const pick = [1, 4, 5, 1].map((step) => triads.chords.find((c) => c.step === step));
    const written = await ok(s, 'clocks.setChords', { clock, chords: pick.map((c, i) => ({ at: i * 4, root: c.root, type: c.type })) });
    assert.deepEqual(written.chords.map((c) => c.name), ['G', 'C', 'D', 'G']);

    // A scale of five notes offers none; an unknown clock is not found.
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'minorPentatonic' });
    assert.deepEqual((await ok(s, 'clocks.keyChords', { clock })).chords, []);
    assert.ok((await s.rpc('clocks.keyChords', { clock: 'nope' })).error);
  }));
