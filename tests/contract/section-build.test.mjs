// markers.buildInto: the bars before a section grow louder.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
// What the track plays, by the quarter each note sounds at.
const heard = async (s, track) => {
  const out = new Map();
  for (const c of (await ok(s, 'tracks.get', { track })).clips)
    for (const n of c.notes ?? []) {
      const offset = c.offset ?? 0;  // left out when the clip starts at its content's start
      if (n.start >= offset - 1e-6 && n.start < offset + c.length - 1e-6) out.set(c.start + n.start - offset, n.velocity);
    }
  return out;
};

test('the bar before a marker builds, and only that bar', () =>
  withServer([], async (s) => {
    const notes = Array.from({ length: 16 }, (_, k) => ({ start: k, length: 1, pitch: 60, velocity: 0.8 }));
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 16, notes });
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });  // quarter 8 at 120 BPM

    assert.equal((await s.rpc('markers.buildInto', { id: 'm9' })).error.code, 1001);
    assert.equal((await s.rpc('markers.buildInto', { id: verse.id })).error.code, 1004);
    assert.equal((await s.rpc('markers.buildInto', { id: chorus.id, bars: 4 })).error.code, 1004);
    assert.notEqual((await s.rpc('markers.buildInto', { id: chorus.id, bars: 9 })).error, undefined);

    const built = await ok(s, 'markers.buildInto', { id: chorus.id });
    assert.equal(built.notes, 4);
    assert.equal(built.marker.name, 'Chorus');
    const now = await heard(s, 'drums');
    assert.equal(now.size, 16);
    for (const [at, velocity] of now) {
      if (at < 4 || at >= 8) assert.ok(Math.abs(velocity - 0.8) < 1e-6, `quarter ${at} stays`);
    }
    assert.ok(Math.abs(now.get(4) - 0.44) < 1e-6);
    assert.ok(now.get(4) < now.get(5) && now.get(5) < now.get(6) && now.get(6) < now.get(7));
    assert.ok(Math.abs(now.get(7) - 0.8 * 0.9625) < 1e-6);

    await ok(s, 'project.undo', {});
    for (const velocity of (await heard(s, 'drums')).values()) assert.ok(Math.abs(velocity - 0.8) < 1e-6);

    // Two bars: twice the notes.
    assert.equal((await ok(s, 'markers.buildInto', { id: chorus.id, bars: 2 })).notes, 8);
  }));

test('nothing to build with changes nothing', () =>
  withServer([], async (s) => {
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.equal((await ok(s, 'markers.buildInto', { id: chorus.id })).notes, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);
  }));

test('a section plays softer or louder, and its neighbours stay', () =>
  withServer([], async (s) => {
    const notes = Array.from({ length: 16 }, (_, k) => ({ start: k, length: 1, pitch: 60, velocity: 0.8 }));
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 16, notes });
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });  // quarter 8 at 120 BPM

    assert.equal((await s.rpc('markers.scaleVelocities', { id: 'm9', factor: 0.8 })).error.code, 1001);
    assert.notEqual((await s.rpc('markers.scaleVelocities', { id: verse.id, factor: 3 })).error, undefined);
    assert.equal((await s.rpc('markers.scaleVelocities', { id: verse.id, factor: 1 })).error.code, 1004);

    const soft = await ok(s, 'markers.scaleVelocities', { id: verse.id, factor: 0.5 });
    assert.equal(soft.notes, 8);
    assert.equal(soft.marker.name, 'Verse');
    let now = await heard(s, 'drums');
    assert.equal(now.size, 16);
    for (const [at, velocity] of now) assert.ok(Math.abs(velocity - (at < 8 ? 0.4 : 0.8)) < 1e-6, `quarter ${at}`);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Softer section');

    // Louder stops at full velocity.
    assert.equal((await ok(s, 'markers.scaleVelocities', { id: chorus.id, factor: 2 })).notes, 8);
    now = await heard(s, 'drums');
    for (const [at, velocity] of now) assert.ok(Math.abs(velocity - (at < 8 ? 0.4 : 1)) < 1e-6, `quarter ${at}`);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    for (const velocity of (await heard(s, 'drums')).values()) assert.ok(Math.abs(velocity - 0.8) < 1e-6);
  }));
