// racks.presets: the rack presets that come with Signalbox, each loaded with slots.set and racks.set.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('every bundled rack preset loads with its devices, and every macro moves a parameter that is there', () =>
  withServer([], async (s) => {
    const { presets } = await ok(s, 'racks.presets', {});
    assert.deepEqual(presets.map((p) => p.name), ['Crunch', 'Glue', 'Space', 'Wide beside dry']);
    assert.deepEqual((await ok(s, 'racks.presets', { type: 'instrument' })).presets, []);
    for (const preset of presets) {
      assert.ok(preset.description.length > 20, preset.name);
      await ok(s, 'slots.set', { track: 'drums', slot: 1, kind: 'rack', name: preset.type });
      const rack = await ok(s, 'racks.set', { strip: 'drums', slot: 1, rack: preset.rack });
      assert.deepEqual(rack.errors, {}, `${preset.name}: ${JSON.stringify(rack.errors)}`);
      // The devices load in the background: wait until the rack's parameters name every mapped one.
      const wanted = preset.rack.macros.flatMap((m) => (m.maps ?? []).map((x) => `${x.device}.${x.param}`));
      assert.ok(wanted.length >= 2, preset.name);
      let ids = [];
      for (let i = 0; i < 400; ++i) {
        const { parameters } = await ok(s, 'mixer.parameters', { strip: 'drums', slot: 1 });
        ids = parameters.map((x) => x.id);
        if (wanted.every((id) => ids.includes(id))) break;
        await new Promise((r) => setTimeout(r, 50));
      }
      for (const id of wanted) assert.ok(ids.includes(id), `${preset.name}: no parameter ${id} among ${ids.join(', ')}`);
      // Every range a macro sweeps lies inside the parameter's own.
      const { parameters } = await ok(s, 'mixer.parameters', { strip: 'drums', slot: 1 });
      for (const m of preset.rack.macros)
        for (const x of m.maps ?? []) {
          const p = parameters.find((q) => q.id === `${x.device}.${x.param}`);
          for (const v of [x.min, x.max]) assert.ok(v >= p.min - 1e-9 && v <= p.max + 1e-9, `${preset.name}: ${p.id} ${v} outside ${p.min}..${p.max}`);
        }
      assert.deepEqual(preset.rack.macros.map((m) => m.name), (await ok(s, 'racks.get', { strip: 'drums', slot: 1 })).macros.map((m) => m.name));
    }
  }));
