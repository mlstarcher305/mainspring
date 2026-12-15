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

test('drums get glue, a bass its low end, a lead space a pad width and a piano a room; a name that says nothing stays dry, and a track with an effect is left alone', () =>
  withServer([], async (s) => {
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' })).id;
    const kit = await add('Drum Kit');
    const bass = await add('Bass');
    const lead = await add('Lead synth');   // the first word that fits wins
    const pad = await add('Warm Pad');
    const organ = await add('Organ');
    const plain = await add('Take 2');   // a name that asks for nothing
    const piano = await add('Piano');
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
    const mine = [kit, bass, lead, pad, organ, plain, piano];   // the server's own drums and bells would get chains too
    const { tracks } = await ok(s, 'tracks.effectsByName', { tracks: mine });
    assert.deepEqual(tracks, [
      { id: kit, preset: 'Glue', slot: 1 },
      { id: bass, preset: 'Low end', slot: 1 },
      { id: lead, preset: 'Space', slot: 1 },
      { id: pad, preset: 'Wide beside dry', slot: 1 },
      { id: piano, preset: 'Room', slot: 1 },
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
    assert.ok((await ok(s, 'tracks.get', { track: plain })).slots.slice(1).every((x) => !x.kind));
    // A second call finds nobody dry whose name asks for one.
    assert.deepEqual(await ok(s, 'tracks.effectsByName', { tracks: mine }), { tracks: [] });
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    // Only the tracks named.
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'tracks.effectsByName', { tracks: [pad, plain] })).tracks.map((t) => t.id), [pad]);
  }));

test('the finishing touches give a dry sketch on default instruments its sounds and effects, once', () =>
  withServer([], async (s) => {
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    const ids = [];
    for (const name of ['Bass', 'Strings', 'Lead']) {
      const t = await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' });
      ids.push(t.id);
      await ok(s, 'clips.addMidi', { track: t.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    }
    // A look changes nothing.
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const look = await ok(s, 'tracks.instrumentsByName', { tracks: ids, apply: false });
    const chains = await ok(s, 'tracks.effectsByName', { tracks: ids, apply: false });
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps);
    assert.ok((await ok(s, 'project.review', {})).findings.some((f) => f.kind === 'sameSound'));
    const done = await ok(s, 'project.finish', {});
    const step = (name) => done.steps.find((x) => x.step === name);
    if (!faust) {
      // Nothing this build can load: neither step is taken.
      assert.deepEqual([look.tracks, chains.tracks], [[], []]);
      assert.equal(step('sounds'), undefined);
      assert.equal(step('effects'), undefined);
      return;
    }
    assert.deepEqual(look.tracks.map((t) => t.id), ids);
    assert.deepEqual(chains.tracks.map((t) => t.preset), ['Low end', 'Wide beside dry', 'Space']);
    // The server's own bells play the default instrument too, and its drums and bells are dry and named for a chain.
    assert.equal(step('sounds').method, 'tracks.instrumentsByName');
    assert.ok(step('sounds').count >= 3);
    assert.equal(step('effects').method, 'tracks.effectsByName');
    assert.ok(step('effects').count >= 2);
    assert.equal(done.steps[0].step, 'sounds');
    assert.ok(!done.findings.some((f) => f.kind === 'sameSound'));
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Finishing touches');
    assert.equal((await ok(s, 'tracks.get', { track: ids[2] })).slots[1].kind, 'rack');
    // The second time there is nothing of the kind to do, and a later dry track is left dry: the mix has been started.
    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Pad', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: pad.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    const again = await ok(s, 'project.finish', {});
    assert.ok(!again.steps.some((x) => x.step === 'sounds' || x.step === 'effects'));
  }));
