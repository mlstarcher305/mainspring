// Presets of a sound module over the API: a module's own come from the file beside it, saved ones from the presets folder.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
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

test('a module brings presets, people save their own, and applying one is one undo step', () =>
  withServer([], async (s) => {
    // A WebAssembly module in the user's modules folder, with two presets beside it.
    const modules = join(s.tmp, 'modules');
    mkdirSync(modules, { recursive: true });
    const module = join(modules, 'gain.wasm');
    copyFileSync(join(repoRoot, 'modules', 'wasm', 'gain.wasm'), module);
    await ok(s, 'slots.set', { track: 'bells', slot: 1, kind: 'wasm', path: module });
    let params = [];
    for (let i = 0; i < 100 && !params.length; ++i) {
      await new Promise((r) => setTimeout(r, 50));
      params = (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 1 })).parameters;
    }
    assert.ok(params.length >= 1, 'the module loaded');
    const [first] = params;
    const quiet = first.min + (first.max - first.min) * 0.25;
    writeFileSync(
      join(modules, 'gain.presets.json'),
      JSON.stringify({
        format: 'signalbox-presets',
        presets: [
          { name: 'Quiet', values: { [first.id]: quiet, 'not a parameter': 3 } },
          { name: 'As it starts', values: {} },
          { name: 'bad/name', values: {} },
        ],
      }),
    );
    const value = async () => (await ok(s, 'mixer.parameters', { strip: 'bells', slot: 1 })).parameters[0].value;

    let list = await ok(s, 'mixer.presets', { strip: 'bells', slot: 1 });
    // The module is as it starts, so that preset is the one the sound is on.
    assert.deepEqual(list, { presets: [{ name: 'As it starts', source: 'module', current: true }, { name: 'Quiet', source: 'module' }], canSave: true });

    // Applying sets what the preset names and skips what the module does not have.
    assert.deepEqual(await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'Quiet' }), { name: 'Quiet', source: 'module', set: 1 });
    assert.ok(Math.abs((await value()) - quiet) < 1e-4);
    // Now the sound is on Quiet, until a knob is turned; then it is on none.
    const on = async () => (await ok(s, 'mixer.presets', { strip: 'bells', slot: 1 })).presets.filter((p) => p.current).map((p) => p.name);
    assert.deepEqual(await on(), ['Quiet']);
    await ok(s, 'mixer.setParameter', { strip: 'bells', slot: 1, id: first.id, value: first.min + (first.max - first.min) * 0.6 });
    assert.deepEqual(await on(), []);
    await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'Quiet' });
    // A preset that names nothing puts everything back where the module starts.
    await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'As it starts' });
    assert.ok(Math.abs((await value()) - first.default) < 1e-4);
    // One undo brings the last preset's sound back.
    await ok(s, 'project.undo', {});
    assert.ok(Math.abs((await value()) - quiet) < 1e-4);
    // Part of the way to a preset: the gain lands between where it is and the preset's value, one undo step.
    const part = await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'As it starts', amount: 0.5 });
    assert.equal(part.set, 2);
    assert.ok(Math.abs((await value()) - (quiet + first.default) / 2) < 1e-4);
    await ok(s, 'project.undo', {});
    assert.ok(Math.abs((await value()) - quiet) < 1e-4);
    // mixer.resetParameters does the same without a preset, for any device with parameters.
    const reset = await ok(s, 'mixer.resetParameters', { strip: 'bells', slot: 1 });
    assert.ok(Math.abs(reset.parameters[0].value - first.default) < 1e-4);
    assert.ok(Math.abs((await value()) - first.default) < 1e-4);
    await ok(s, 'project.undo', {});
    assert.ok(Math.abs((await value()) - quiet) < 1e-4);

    // mixer.varyParameters moves the pan and leaves the gain alone (the level never jumps); one undo takes it back.
    const varied = await ok(s, 'mixer.varyParameters', { strip: 'bells', slot: 1, amount: 1, seed: 5 });
    assert.equal(varied.changed, 1);
    assert.notEqual(varied.parameters.find((p) => p.id === 'pan').value, 0);
    assert.ok(Math.abs((await value()) - quiet) < 1e-4);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'mixer.parameters', { strip: 'bells', slot: 1 })).parameters.find((p) => p.id === 'pan').value, 0);

    // Saving writes the values to the presets folder beside the modules folder.
    const mine = first.min + (first.max - first.min) * 0.75;
    await ok(s, 'mixer.setParameter', { strip: 'bells', slot: 1, id: first.id, value: mine });
    const saved = await ok(s, 'mixer.savePreset', { strip: 'bells', slot: 1, name: 'Mine' });
    assert.equal(saved.source, 'user');
    assert.equal(saved.path, join(s.tmp, 'presets', 'gain', 'Mine.json'));
    const file = JSON.parse(readFileSync(saved.path, 'utf8'));
    assert.equal(file.format, 'signalbox-preset');
    assert.ok(Math.abs(file.values[first.id] - mine) < 1e-4);
    // A saved preset with a module preset's name is shown in its place.
    await ok(s, 'mixer.savePreset', { strip: 'bells', slot: 1, name: 'Quiet' });
    list = await ok(s, 'mixer.presets', { strip: 'bells', slot: 1 });
    // Mine and the saved Quiet hold the same values; the first of the two is marked.
    assert.deepEqual(list.presets, [
      { name: 'As it starts', source: 'module' },
      { name: 'Mine', source: 'user', current: true },
      { name: 'Quiet', source: 'user' },
    ]);
    await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'As it starts' });
    assert.deepEqual(await ok(s, 'mixer.applyPreset', { strip: 'bells', slot: 1, name: 'Mine' }), { name: 'Mine', source: 'user', set: params.length });
    assert.ok(Math.abs((await value()) - mine) < 1e-4);

    // Stepping. Mine and Quiet hold the same values, so they are one place in the list: forward from
    // there goes round to the first, forward again to Mine, and back from the first to Quiet, the last.
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1 })).name, 'As it starts');
    assert.ok(Math.abs((await value()) - first.default) < 1e-4);
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1, by: 1 })).name, 'Mine');
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1, by: -1 })).name, 'As it starts');
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1, by: -1 })).name, 'Quiet');
    await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1 });
    // One undo step each: the sound is on the first preset, and undo puts it back on Quiet's value.
    assert.ok(Math.abs((await value()) - first.default) < 1e-4);
    await ok(s, 'project.undo', {});
    assert.ok(Math.abs((await value()) - mine) < 1e-4);
    // With the knobs somewhere of their own, forward starts at the first and back at the last.
    await ok(s, 'mixer.setParameter', { strip: 'bells', slot: 1, id: first.id, value: first.min + (first.max - first.min) * 0.6 });
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1 })).name, 'As it starts');
    await ok(s, 'mixer.setParameter', { strip: 'bells', slot: 1, id: first.id, value: first.min + (first.max - first.min) * 0.6 });
    assert.equal((await ok(s, 'mixer.stepPreset', { strip: 'bells', slot: 1, by: -1 })).name, 'Quiet');
    // A slot without presets has nothing to step through.
    await fails(s, 'mixer.stepPreset', { strip: 'bells', slot: 0 }, 1001);

    // Removing moves the file away; the module's own shows again and cannot be removed.
    const gone = await ok(s, 'mixer.removePreset', { strip: 'bells', slot: 1, name: 'Quiet' });
    assert.equal(gone.removed, 'Quiet');
    assert.ok(existsSync(gone.movedTo));
    assert.ok(!existsSync(join(s.tmp, 'presets', 'gain', 'Quiet.json')));
    list = await ok(s, 'mixer.presets', { strip: 'bells', slot: 1 });
    assert.deepEqual(list.presets[2], { name: 'Quiet', source: 'module' });
    await fails(s, 'mixer.removePreset', { strip: 'bells', slot: 1, name: 'Quiet' }, 1004);
    await fails(s, 'mixer.removePreset', { strip: 'bells', slot: 1, name: 'Never saved' }, 1001);

    // Names that cannot be file names are refused, and nothing is written outside the folder.
    for (const name of ['../escape', 'a/b', '.hidden', 'what?'])
      await fails(s, 'mixer.savePreset', { strip: 'bells', slot: 1, name }, 1004);
    assert.ok(!existsSync(join(s.tmp, 'presets', 'escape.json')));

    // Slots that hold something else have no presets.
    assert.deepEqual(await ok(s, 'mixer.presets', { strip: 'bells', slot: 0 }), { presets: [], canSave: false });
    await fails(s, 'mixer.savePreset', { strip: 'bells', slot: 0, name: 'Mine' }, 1004);
    await fails(s, 'mixer.presets', { strip: 'nobody', slot: 0 }, 1001);
  }));

test('a sound module says what it is and what kind it is, and library.list passes both on', () =>
  withServer([], async (s) => {
    const effects = join(s.tmp, 'modules', 'effects');
    mkdirSync(effects, { recursive: true });
    writeFileSync(
      join(effects, 'wobbler.dsp'),
      '// Wobbler\n// SPDX-License-Identifier: MIT\n//\n// A slow sway in pitch, like a worn tape. Use a little.\n\n' +
        'declare name "Wobbler";\ndeclare category "Modulation";\nimport("stdfaust.lib");\nprocess = _, _;\n',
    );
    writeFileSync(join(effects, 'plain.dsp'), 'declare name "Plain";\nprocess = _, _;\n');
    await ok(s, 'library.reload', {});
    const { items } = await ok(s, 'library.list', {});
    const wobbler = items.find((i) => i.type === 'module' && i.name === 'Wobbler');
    assert.ok(wobbler, 'the module is listed');
    assert.equal(wobbler.description, 'A slow sway in pitch, like a worn tape.');
    assert.equal(wobbler.category, 'Modulation');
    const plain = items.find((i) => i.type === 'module' && i.name === 'Plain');
    assert.ok(plain && !('category' in plain), 'a module that names no kind has none');
  }));
