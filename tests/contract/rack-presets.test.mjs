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
    assert.deepEqual(presets.filter((p) => p.type === 'audio').map((p) => p.name), ['Crunch', 'Glue', 'Low end', 'Room', 'Space', 'Wide beside dry']);
    const instruments = (await ok(s, 'racks.presets', { type: 'instrument' })).presets;
    assert.deepEqual(instruments.map((p) => p.name), ['Bass under keys', 'Choir and bells', 'Piano and strings']);
    assert.equal(presets.length, 9);
    // The split gives the low keys to one chain and the rest to the other.
    assert.deepEqual(instruments[0].rack.chains.map((c) => c.keys), [[0, 59], [60, 127]]);
    // The devices are Faust modules: a build without Faust lists the presets and cannot load them.
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    for (const preset of presets) {
      assert.ok(preset.description.length > 20, preset.name);
      assert.ok(preset.rack.chains.length >= 1 && preset.rack.macros.length >= 2, preset.name);
      if (!faust) {
        const slot = preset.type === 'instrument' ? 0 : 1;
        await ok(s, 'slots.set', { track: 'drums', slot, kind: 'rack', name: preset.type });
        assert.equal((await s.rpc('racks.set', { strip: 'drums', slot, rack: preset.rack })).error?.code, 1003, preset.name);
        continue;
      }
      // An instrument rack goes in the instrument slot, an effect rack after it.
      const slot = preset.type === 'instrument' ? 0 : 1;
      await ok(s, 'slots.set', { track: 'drums', slot, kind: 'rack', name: preset.type });
      const rack = await ok(s, 'racks.set', { strip: 'drums', slot, rack: preset.rack });
      assert.deepEqual(rack.errors, {}, `${preset.name}: ${JSON.stringify(rack.errors)}`);
      // The devices load in the background: wait until the rack's parameters name every mapped one.
      const wanted = preset.rack.macros.flatMap((m) => (m.maps ?? []).map((x) => `${x.device}.${x.param}`));
      assert.ok(wanted.length >= 2, preset.name);
      let ids = [];
      for (let i = 0; i < 400; ++i) {
        const { parameters } = await ok(s, 'mixer.parameters', { strip: 'drums', slot });
        ids = parameters.map((x) => x.id);
        if (wanted.every((id) => ids.includes(id))) break;
        await new Promise((r) => setTimeout(r, 50));
      }
      for (const id of wanted) assert.ok(ids.includes(id), `${preset.name}: no parameter ${id} among ${ids.join(', ')}`);
      // Every range a macro sweeps lies inside the parameter's own.
      const { parameters } = await ok(s, 'mixer.parameters', { strip: 'drums', slot });
      for (const m of preset.rack.macros)
        for (const x of m.maps ?? []) {
          const p = parameters.find((q) => q.id === `${x.device}.${x.param}`);
          for (const v of [x.min, x.max]) assert.ok(v >= p.min - 1e-9 && v <= p.max + 1e-9, `${preset.name}: ${p.id} ${v} outside ${p.min}..${p.max}`);
        }
      assert.deepEqual(preset.rack.macros.map((m) => m.name), (await ok(s, 'racks.get', { strip: 'drums', slot })).macros.map((m) => m.name));
    }
  }));
