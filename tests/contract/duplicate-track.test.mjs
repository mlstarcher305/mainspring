// tracks.duplicate over the API: the copy has the first track's sounds where they were set, its strip and its clips.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const pause = (ms) => new Promise((r) => setTimeout(r, ms));
const parameters = async (s, strip, slot) => {
  let list = [];
  for (let i = 0; i < 150 && !list.length; ++i) {
    list = (await ok(s, 'mixer.parameters', { strip, slot })).parameters;
    if (!list.length) await pause(100);
  }
  return list;
};

test('a duplicated track has the same sounds set the same way, the same strip and copies of the clips', () =>
  withServer([], async (s) => {
    const first = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    // Built-in sounds, so this runs on a server built without Faust too; tests/module_tests.cpp and
    // tests/session_tests.cpp cover copies of other sounds.
    await ok(s, 'slots.set', { track: first.id, slot: 1, kind: 'builtin', name: 'looper' });
    const looper = await parameters(s, first.id, 1);
    const mix = looper.find((p) => p.id === 'feedback');
    assert.ok(mix, 'the Looper has a feedback');
    const wanted = mix.min + (mix.max - mix.min) * 0.8;
    await ok(s, 'mixer.setParameter', { strip: first.id, slot: 1, id: 'feedback', value: wanted });
    await ok(s, 'tracks.update', { track: first.id, gain: 0.4, pan: 0.5 });
    await ok(s, 'clips.addMidi', { track: first.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const copy = await ok(s, 'tracks.duplicate', { track: first.id });
    assert.notEqual(copy.id, first.id);
    assert.equal(copy.name, 'Keys 2');
    assert.equal(copy.kind, 'midi');
    assert.ok(Math.abs(copy.gain - 0.4) < 1e-6);
    assert.ok(Math.abs(copy.pan - 0.5) < 1e-6);
    assert.equal(copy.clips.length, 1);
    const original = await ok(s, 'tracks.get', { track: first.id });
    assert.notEqual(copy.clips[0].id, original.clips[0].id);
    assert.equal(copy.slots[0].kind, 'builtin');
    assert.equal(copy.slots[1].kind, 'builtin');
    assert.equal(copy.slots[1].name, 'looper');

    // Right below the first, and one step in the history.
    const ids = (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);
    assert.equal(ids.indexOf(copy.id), ids.indexOf(first.id) + 1);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Duplicate track');

    // The effect loads in the background and lands where the first one's knob is.
    const copied = (await parameters(s, copy.id, 1)).find((p) => p.id === 'feedback');
    assert.ok(Math.abs(copied.value - wanted) < 1e-4, `feedback is ${copied.value}, wanted ${wanted}`);
    const loaded = await ok(s, 'tracks.get', { track: copy.id });
    assert.equal(loaded.slots[0].loaded, original.slots[0].loaded);
    assert.equal(loaded.slots[1].error, '');
    // Turning the copy's knob leaves the first alone.
    await ok(s, 'mixer.setParameter', { strip: copy.id, slot: 1, id: 'feedback', value: mix.min });
    const still = (await parameters(s, first.id, 1)).find((p) => p.id === 'feedback');
    assert.ok(Math.abs(still.value - wanted) < 1e-4);

    // Without clips.
    const empty = await ok(s, 'tracks.duplicate', { track: first.id, clips: false });
    assert.equal(empty.name, 'Keys 3');
    assert.deepEqual(empty.clips, []);

    // Undo takes a copy away.
    await ok(s, 'project.undo', {});
    assert.ok(!(await ok(s, 'tracks.list', {})).tracks.some((t) => t.id === empty.id));
  }));

test('a part is doubled an octave up on a track of its own', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    await ok(s, 'clips.addMidi', {
      track: lead.id,
      start: 0,
      length: 4,
      notes: [
        { start: 0, length: 1, pitch: 60, velocity: 0.8 },
        { start: 1, length: 1, pitch: 67, velocity: 0.8 },
      ],
    });
    const twin = await ok(s, 'tracks.duplicate', { track: lead.id, transpose: 12 });
    assert.equal(twin.name, 'Lead +12');
    assert.deepEqual(twin.clips[0].notes.map((n) => n.pitch), [72, 79]);
    const first = await ok(s, 'tracks.get', { track: lead.id });
    assert.deepEqual(first.clips[0].notes.map((n) => n.pitch), [60, 67]);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Double track');
    const low = await ok(s, 'tracks.duplicate', { track: lead.id, transpose: -12 });
    assert.equal(low.name, 'Lead -12');
    assert.deepEqual(low.clips[0].notes.map((n) => n.pitch), [48, 55]);

    assert.equal((await s.rpc('tracks.duplicate', { track: lead.id, transpose: 12, clips: false })).error?.code, 1004);
    assert.equal((await s.rpc('tracks.duplicate', { track: lead.id, transpose: 60 })).error?.code, -32602);
    const voice = await ok(s, 'tracks.add', { kind: 'audio', name: 'Voice' });
    assert.equal((await s.rpc('tracks.duplicate', { track: voice.id, transpose: 12 })).error?.code, 1004);
  }));
