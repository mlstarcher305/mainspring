// clips.partsFromChords over the API: a chord chart becomes a part on every empty track.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('every empty track of the clock gets a part that suits its name', () =>
  withServer([], async (s) => {
    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Warm Pad' });
    const clock = pad.clock;
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Sub Bass' });
    const extra = await ok(s, 'tracks.add', { kind: 'midi', name: 'Other' });
    for (const t of [pad, lead, bass, extra]) assert.equal(t.clock, clock);
    // The server starts with a track named "drums" on this clock: its name makes it the drum track.
    const kit = { id: 'drums' };
    assert.equal(clock, 'a');

    assert.equal((await s.rpc('clips.partsFromChords', { clock })).error?.code, 1004, 'no chords yet');
    await ok(s, 'clocks.writeChords', { clock, text: 'C Am F G7' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const { clips } = await ok(s, 'clips.partsFromChords', { clock });
    const by = Object.fromEntries(clips.map((c) => [c.track, c]));
    assert.equal(by[pad.id]?.part, 'chords');
    assert.equal(by[lead.id]?.part, 'melody');
    assert.equal(by[extra.id]?.part, 'arpeggio');
    assert.equal(by[bass.id]?.part, 'bassFifths');
    assert.equal(by[kit.id]?.part, 'beat');
    for (const c of clips) {
      assert.equal(c.clip.start, 0);
      assert.equal(c.clip.length, 16);
    }
    assert.ok(by[bass.id].clip.notes.every((n) => n.pitch < 48));
    assert.ok(by[lead.id].clip.notes.every((n) => n.pitch >= 64));
    assert.equal(by[kit.id].clip.name, 'Backbeat');
    // One undo step for all of it.
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Parts from the chords');

    // Nothing is empty now, so a second call writes nothing.
    assert.equal((await s.rpc('clips.partsFromChords', { clock })).error?.code, 1004);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1, 'a refused call leaves no undo step');
    await ok(s, 'project.undo', {});
    // A track that has a clip there keeps it; the others are filled.
    await ok(s, 'clips.addMidi', { track: pad.id, start: 4, length: 4 });
    const again = await ok(s, 'clips.partsFromChords', { clock, from: 0, to: 8 });
    assert.ok(!again.clips.some((c) => c.track === pad.id));
    assert.equal(again.clips.find((c) => c.track === extra.id)?.part, 'chords');
    assert.ok(again.clips.every((c) => c.clip.length === 8));
    assert.equal((await s.rpc('clips.partsFromChords', { clock: 'nothing' })).error?.code, 1001);
  }));
