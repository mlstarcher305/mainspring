// Effects on single drum pads over the API: set with drums.setPad, their knobs are the slot's parameters.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a pad takes its own effects, shows their parameters and gives them up again', () =>
  withServer([], async (s) => {
    await ok(s, 'slots.set', { track: 'bells', slot: 0, kind: 'drums', code: 'boom' });
    const before = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 0 })).parameters;
    assert.ok(!before.some((p) => p.id.includes('.fx')));

    let pad = await ok(s, 'drums.setPad', {
      track: 'bells',
      pad: 1,
      change: { effects: [{ kind: 'builtin', name: 'tuner' }, { kind: 'builtin', name: 'looper' }] },
    });
    assert.deepEqual(pad.effects, [{ kind: 'builtin', name: 'tuner' }, { kind: 'builtin', name: 'looper' }]);
    assert.equal(pad.error ?? '', '');
    // The other pads have none.
    const kit = await ok(s, 'drums.get', { track: 'bells' });
    assert.equal(kit.pads[0].effects, undefined);
    assert.equal(kit.pads[1].effects.length, 2);

    let params = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 0 })).parameters;
    const mute = params.find((p) => p.id === 'p2.fx1.mute');
    assert.ok(mute, 'the tuner on pad 2 has its mute');
    assert.ok(params.some((p) => p.id.startsWith('p2.fx2.')), 'the looper too');
    assert.equal(params.length > before.length, true);
    await ok(s, 'mixer.setParameter', { strip: 'bells', slot: 0, id: 'p2.fx1.mute', value: 1 });
    params = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 0 })).parameters;
    assert.equal(params.find((p) => p.id === 'p2.fx1.mute').value, 1);

    // A change to something else keeps the effects and their values; a new voice does too.
    pad = await ok(s, 'drums.setPad', { track: 'bells', pad: 1, change: { name: 'Rim', source: 'synth', model: 'rim' } });
    assert.equal(pad.effects.length, 2);
    params = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 0 })).parameters;
    assert.equal(params.find((p) => p.id === 'p2.fx1.mute').value, 1);

    // The project carries them, and undo takes the last change back.
    const doc = (await ok(s, 'project.get', { document: true })).document;
    const slot = doc.tracks.find((t) => t.id === 'bells').slots[0];
    assert.equal(JSON.parse(slot.code).pads[1].effects.length, 2);

    pad = await ok(s, 'drums.setPad', { track: 'bells', pad: 1, change: { effects: [] } });
    assert.equal(pad.effects, undefined);
    params = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 0 })).parameters;
    assert.equal(params.length, before.length);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'drums.get', { track: 'bells' })).pads[1].effects.length, 2);
  }));

test('what is no effect is refused or reported', () =>
  withServer([], async (s) => {
    await ok(s, 'slots.set', { track: 'bells', slot: 0, kind: 'drums', code: 'boom' });
    // More than eight, an unknown kind and a missing name never reach the kit.
    const nine = Array.from({ length: 9 }, () => ({ kind: 'builtin', name: 'tuner' }));
    assert.ok((await s.rpc('drums.setPad', { track: 'bells', pad: 0, change: { effects: nine } })).error);
    assert.ok((await s.rpc('drums.setPad', { track: 'bells', pad: 0, change: { effects: [{ kind: 'drums' }] } })).error);
    assert.ok((await s.rpc('drums.setPad', { track: 'bells', pad: 0, change: { effects: [{ kind: 'builtin' }] } })).error);
    // An instrument loads nowhere on a pad: the pad says so and still plays.
    const pad = await ok(s, 'drums.setPad', { track: 'bells', pad: 0, change: { effects: [{ kind: 'builtin', name: 'synth' }] } });
    assert.match(pad.error, /^effect 1: only audio effects go on a pad/);
    // A kit given whole passes the same checks: a file path is for programs on this computer only,
    // and a kit with a drum rack on a pad is no kit.
    const kit = { pads: [{ note: 36, source: 'synth', model: 'kick', effects: [{ kind: 'drums' }] }] };
    assert.ok((await s.rpc('slots.set', { track: 'bells', slot: 0, kind: 'drums', code: JSON.stringify(kit) })).error);
  }));
