// tracks.effectsByName: a first effect chain for each dry track, from the bundled rack presets, by the track's name.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('drums get glue, a lead space and a pad width; bass stays dry, and a track with an effect is left alone', () =>
  withServer([], async (s) => {
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' })).id;
    const kit = await add('Drum Kit');
    const bass = await add('Bass');
    const lead = await add('Lead synth');   // the first word that fits wins
    const pad = await add('Warm Pad');
    const organ = await add('Organ');
    assert.equal((await s.rpc('tracks.effectsByName', { tracks: ['nope'] })).error?.code, 1001);
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    const before = (await ok(s, 'project.history', {})).undo.length;
    if (!faust) {
      // The presets are Faust effects: this build picks nothing and changes nothing.
      assert.deepEqual(await ok(s, 'tracks.effectsByName', {}), { tracks: [] });
      assert.equal((await ok(s, 'project.history', {})).undo.length, before);
      return;
    }
    // The organ already has an effect of its own.
    await ok(s, 'slots.set', { track: organ, slot: 1, kind: 'rack', name: 'audio' });
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const mine = [kit, bass, lead, pad, organ];   // the server's own drums and bells would get chains too
    const { tracks } = await ok(s, 'tracks.effectsByName', { tracks: mine });
    assert.deepEqual(tracks, [
      { id: kit, preset: 'Glue', slot: 1 },
      { id: lead, preset: 'Space', slot: 1 },
      { id: pad, preset: 'Wide beside dry', slot: 1 },
    ]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, steps + 1);
    assert.equal(history.at(-1), 'Effects by name');
    // Each rack is the preset, macros and all, and the instrument before it is untouched.
    const { presets } = await ok(s, 'racks.presets', { type: 'audio' });
    for (const t of tracks) {
      const rack = await ok(s, 'racks.get', { strip: t.id, slot: 1 });
      assert.deepEqual(rack.macros.map((m) => m.name), presets.find((p) => p.name === t.preset).rack.macros.map((m) => m.name), t.preset);
      assert.deepEqual(rack.errors, {}, t.preset);
    }
    assert.ok((await ok(s, 'tracks.get', { track: bass })).slots.slice(1).every((x) => !x.kind));
    // A second call finds nobody dry whose name asks for one.
    assert.deepEqual(await ok(s, 'tracks.effectsByName', { tracks: mine }), { tracks: [] });
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    // Only the tracks named.
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'tracks.effectsByName', { tracks: [pad, bass] })).tracks.map((t) => t.id), [pad]);
  }));
