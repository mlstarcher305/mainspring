// Presets of MIDI effects over the API: the built-in effects come with theirs, people save their own.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { test } from 'node:test';
import { repoRoot } from '../../tools/apigen/lib.mjs';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const fails = async (s, name, params, code) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error?.code, code, `${name}: ${JSON.stringify(reply)}`);
};

test('a built-in MIDI effect comes with presets, people save their own, and applying one is one undo step', () =>
  withServer([], async (s) => {
    const at = { track: 'bells', index: 0 };
    await fails(s, 'midifx.presets', at, 1001);
    await ok(s, 'midifx.add', { track: 'bells', kind: 'builtin', name: 'arpeggiator' });
    const params = async () => Object.fromEntries((await ok(s, 'midifx.list', { track: 'bells' })).effects[0].params.map((p) => [p.id, p.value]));
    const start = await params();

    // The arpeggiator's own, sorted by name; it is as it starts, which is the preset "Up in sixteenths".
    let list = await ok(s, 'midifx.presets', at);
    assert.equal(list.canSave, true);
    const names = list.presets.map((p) => p.name);
    assert.ok(names.length >= 5);
    assert.deepEqual(names, [...names].sort((a, b) => a.toLowerCase().localeCompare(b.toLowerCase())));
    assert.ok(list.presets.every((p) => p.source === 'module'));
    assert.deepEqual(list.presets.filter((p) => p.current).map((p) => p.name), ['Up in sixteenths']);

    // Applying sets what the preset names; the rest goes back to how it starts.
    await ok(s, 'midifx.setParameter', { ...at, id: 'gate', value: 0.9 });
    assert.deepEqual(await ok(s, 'midifx.applyPreset', { ...at, name: 'Up and down, two octaves' }), { name: 'Up and down, two octaves', source: 'module', set: 2 });
    assert.deepEqual(await params(), { ...start, pattern: 2, octaves: 2 });
    const on = async () => (await ok(s, 'midifx.presets', at)).presets.filter((p) => p.current).map((p) => p.name);
    assert.deepEqual(await on(), ['Up and down, two octaves']);
    // One undo step takes the whole preset back.
    await ok(s, 'project.undo', {});
    assert.equal((await params()).gate, 0.9);
    assert.equal((await params()).pattern, start.pattern);
    assert.deepEqual(await on(), []);

    // Saving writes a file under presets/midi-effects, apart from the presets of sounds.
    await ok(s, 'midifx.setParameter', { ...at, id: 'octaves', value: 3 });
    const saved = await ok(s, 'midifx.savePreset', { ...at, name: 'Mine' });
    assert.equal(saved.source, 'user');
    assert.equal(saved.path, join(s.tmp, 'presets', 'midi-effects', 'arpeggiator', 'Mine.json'));
    const file = JSON.parse(readFileSync(saved.path, 'utf8'));
    assert.equal(file.values.octaves, 3);
    assert.ok(Math.abs(file.values.gate - 0.9) < 1e-6);
    assert.deepEqual(await on(), ['Mine']);
    await ok(s, 'midifx.applyPreset', { ...at, name: 'Up in sixteenths' });
    assert.deepEqual(await params(), start);
    assert.deepEqual(await ok(s, 'midifx.applyPreset', { ...at, name: 'Mine' }), { name: 'Mine', source: 'user', set: Object.keys(start).length });
    assert.equal((await params()).octaves, 3);

    // A saved preset hides the effect's own of the same name, until it is removed.
    await ok(s, 'midifx.savePreset', { ...at, name: 'Sparkle' });
    list = await ok(s, 'midifx.presets', at);
    assert.equal(list.presets.find((p) => p.name === 'Sparkle').source, 'user');
    const removed = await ok(s, 'midifx.removePreset', { ...at, name: 'Sparkle' });
    assert.equal(removed.removed, 'Sparkle');
    assert.ok(existsSync(removed.movedTo));
    list = await ok(s, 'midifx.presets', at);
    assert.equal(list.presets.find((p) => p.name === 'Sparkle').source, 'module');
    // The effect's own stay, unknown names are not found, and a name must do as a file's name.
    await fails(s, 'midifx.removePreset', { ...at, name: 'Sparkle' }, 1004);
    await fails(s, 'midifx.removePreset', { ...at, name: 'No such preset' }, 1001);
    await fails(s, 'midifx.applyPreset', { ...at, name: 'No such preset' }, 1001);
    await fails(s, 'midifx.savePreset', { ...at, name: 'a/b' }, 1004);
    await fails(s, 'midifx.presets', { track: 'bells', index: 5 }, 1001);

    // Each effect in the chain has its own list.
    await ok(s, 'midifx.add', { track: 'bells', kind: 'builtin', name: 'scale' });
    const scale = await ok(s, 'midifx.presets', { track: 'bells', index: 1 });
    assert.ok(scale.presets.some((p) => p.name === 'A minor'));
    assert.ok(!scale.presets.some((p) => p.name === 'Mine'));
  }));

test('every preset that comes with a built-in MIDI effect names parameters it has, at values it takes', () =>
  withServer([], async (s) => {
    const folder = join(repoRoot, 'modules', 'midi-effects');
    const files = readdirSync(folder).filter((f) => f.endsWith('.presets.json'));
    assert.deepEqual(files.sort(), ['arpeggiator.presets.json', 'chord.presets.json', 'note-length.presets.json', 'scale.presets.json']);
    let index = 0;
    for (const file of files) {
      const name = file.replace('.presets.json', '');
      const fx = await ok(s, 'midifx.add', { track: 'bells', kind: 'builtin', name });
      assert.equal(fx.error, '', `${file} is named after a built-in effect`);
      const { format, presets } = JSON.parse(readFileSync(join(folder, file), 'utf8'));
      assert.equal(format, 'signalbox-presets');
      assert.deepEqual(presets[0].values, {}, `${file}: the first is the effect as it starts`);
      const listed = (await ok(s, 'midifx.presets', { track: 'bells', index })).presets.map((p) => p.name);
      assert.deepEqual([...listed].sort(), presets.map((p) => p.name).sort(), file);
      for (const preset of presets) {
        for (const [id, value] of Object.entries(preset.values)) {
          const param = fx.params.find((p) => p.id === id);
          assert.ok(param, `${file}: ${preset.name} names ${id}`);
          assert.ok(value >= param.min && value <= param.max, `${file}: ${preset.name} sets ${id} to ${value}`);
          if (param.choices) assert.ok(Number.isInteger(value), `${file}: ${preset.name} picks a whole choice for ${id}`);
        }
        const applied = await ok(s, 'midifx.applyPreset', { track: 'bells', index, name: preset.name });
        assert.equal(applied.set, Object.keys(preset.values).length, `${file}: ${preset.name}`);
      }
      ++index;
    }
  }));
