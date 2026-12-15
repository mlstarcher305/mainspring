// clips.toTracksByPitch: each pitch of a MIDI clip on a track of its own.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a drum clip becomes a track per pitch below its own, and one undo takes them back', () =>
  withServer([], async (s) => {
    const kit = await ok(s, 'tracks.add', { kind: 'midi', name: 'Kit' });
    await ok(s, 'slots.set', { track: kit.id, slot: 0, kind: 'builtin', name: 'synth' });
    const hit = (start, pitch) => ({ start, length: 0.5, pitch });
    const clip = await ok(s, 'clips.addMidi', {
      track: kit.id, start: 4, length: 4, notes: [hit(0, 36), hit(1, 38), hit(2, 36), hit(3, 38), hit(0.5, 42)],
    });
    const before = (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);

    const { tracks } = await ok(s, 'clips.toTracksByPitch', { track: kit.id, clip: clip.id });
    assert.equal(tracks.length, 3);
    const after = (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);
    const at = after.indexOf(kit.id);
    assert.deepEqual(after.slice(at + 1, at + 4), tracks, 'right below the track, in the order returned');
    assert.equal(after.length, before.length + 3);

    const expected = [['Kit F#2', 42, 1], ['Kit D2', 38, 2], ['Kit C2', 36, 2]];
    for (const [i, [name, pitch, count]] of expected.entries()) {
      const t = await ok(s, 'tracks.get', { track: tracks[i] });
      assert.equal(t.name, name);
      assert.equal(t.clips.length, 1);
      assert.equal(t.clips[0].start, 4);
      assert.equal(t.clips[0].length, 4);
      assert.deepEqual(t.clips[0].notes.map((n) => n.pitch), Array(count).fill(pitch));
      assert.equal(t.slots[0].kind, 'builtin', 'the sound comes along');
    }
    assert.equal((await ok(s, 'tracks.get', { track: kit.id })).clips[0].notes.length, 5, 'the clip stays');

    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'tracks.list', {})).tracks.map((t) => t.id), before);

    const one = await ok(s, 'clips.addMidi', { track: kit.id, start: 12, length: 4, notes: [hit(0, 36)] });
    assert.match((await s.rpc('clips.toTracksByPitch', { track: kit.id, clip: one.id })).error.message, /one pitch/);
  }));

test('a clip is split into a call and an answer on a copy of its track', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const notes = Array.from({ length: 16 }, (_, q) => ({ start: q, length: 0.5, pitch: 60 + q }));
    const clip = await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 16, notes });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const made = await ok(s, 'clips.callAndAnswer', { track: lead.id, clip: clip.id, bars: 2 });
    const order = (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);
    assert.equal(order[order.indexOf(lead.id) + 1], made.track, 'right below the track');
    const answer = await ok(s, 'tracks.get', { track: made.track });
    assert.equal(answer.name, 'Lead answer');
    assert.deepEqual(made.clip.notes.map((n) => n.pitch - 60), [8, 9, 10, 11, 12, 13, 14, 15]);
    assert.equal(made.clip.start, 0);
    assert.equal(made.clip.length, 16);
    const call = (await ok(s, 'tracks.get', { track: lead.id })).clips[0];
    assert.deepEqual(call.notes.map((n) => n.pitch - 60), [0, 1, 2, 3, 4, 5, 6, 7]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Call and answer');

    await ok(s, 'project.undo', {});
    assert.equal((await s.rpc('tracks.get', { track: made.track })).error?.code, 1001);
    assert.equal((await ok(s, 'tracks.get', { track: lead.id })).clips[0].notes.length, 16);
    // Bar for bar is the default.
    const ones = await ok(s, 'clips.callAndAnswer', { track: lead.id, clip: clip.id });
    assert.deepEqual(ones.clip.notes.map((n) => n.pitch - 60), [4, 5, 6, 7, 12, 13, 14, 15]);
    await ok(s, 'project.undo', {});

    assert.equal((await s.rpc('clips.callAndAnswer', { track: lead.id, clip: clip.id, bars: 3 })).error?.code, -32602);
    assert.equal((await s.rpc('clips.callAndAnswer', { track: lead.id, clip: 'nothing' })).error?.code, 1001);
    assert.equal((await s.rpc('clips.callAndAnswer', { track: lead.id, clip: clip.id, bars: 4 })).error?.code, 1004, 'one phrase only');
  }));
