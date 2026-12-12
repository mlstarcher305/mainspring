// Everything installed, in one list (library.*): what Settings > Extensions
// shows. An extension's track types, outputs and hardware show up under it;
// kinds and sound modules can be turned off and removed (to a "removed"
// folder); built-ins and things an extension registered stay.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';
import { waitFor, withExtension } from '../harness/extension.mjs';

const byId = (items, id) => items.find((i) => i.id === id);

test('an extension lists what it adds: signal track types, its output and hardware', () =>
  withExtension('dmx', { config: { outputs: [{ type: 'artnet', host: '127.0.0.1', port: 9 }] } }, async ({ ms }) => {
    await waitFor(async () => (await ms.signals.listTypes()).types.length >= 4, 5000, 'the light types');
    const { items } = await ms.library.list();
    const dmx = byId(items, 'extension:org.signalbox.dmx');
    assert.ok(dmx, 'the extension is listed');
    assert.equal(items[0].type, 'extension', 'extensions come first');
    assert.equal(dmx.version, '0.1.0');
    assert.ok(dmx.hardware.includes('ENTTEC DMX USB Pro'));
    const addTypes = dmx.adds.map((a) => a.type);
    for (const t of ['panel', 'track type', 'output', 'hardware']) assert.ok(addTypes.includes(t), `adds a ${t}`);
    assert.ok(dmx.adds.some((a) => a.type === 'track type' && a.name === 'RGB light (3 channels)' && a.detail === 'sends to DMX'));
    assert.deepEqual(dmx.can, { toggle: true, reload: true, reveal: true, remove: true, use: false });
    assert.match(dmx.usage, /\+ menu/, 'says how to use it');
    // The row shows the last thing it printed.
    await waitFor(async () => /light types ready/.test(byId((await ms.library.list()).items, dmx.id).lastLine?.line ?? ''), 5000, 'its last line');
    assert.equal(byId((await ms.library.list()).items, dmx.id).lastLine.stream, 'stdout');

    const rgb = byId(items, 'signal-type:org.signalbox.dmx/rgb');
    assert.equal(rgb.source, 'extension');
    assert.equal(rgb.from, 'org.signalbox.dmx');
    assert.equal(rgb.fromName, 'DMX lights');
    assert.match(rgb.description, /played out through DMX/);
    assert.deepEqual(rgb.hardware, dmx.hardware, 'a track type shows the hardware its extension drives');
    await assert.rejects(ms.library.setEnabled({ item: rgb.id, enabled: false }), /turn off DMX lights instead/);
    await assert.rejects(ms.library.remove({ item: rgb.id }), /comes with DMX lights/);

    // Turning the extension off through the library stops it.
    const off = await ms.library.setEnabled({ item: dmx.id, enabled: false });
    assert.equal(off.item.enabled, false);
    assert.equal(off.item.status, 'off');
    await waitFor(async () => !byId((await ms.library.list()).items, rgb.id), 5000, 'its track types to go');
  }));

test('sound modules and kind packages: list, turn off, remove to the removed folder', () =>
  withDaemon(async ({ url, tmp }) => {
    const ms = await connect({ url, client: 'library test' });
    try {
      mkdirSync(join(tmp, 'modules', 'effects'), { recursive: true });
      writeFileSync(
        join(tmp, 'modules', 'effects', 'fuzz.dsp'),
        '// Fuzz\n// SPDX-License-Identifier: MIT\n//\n// A buzzy square-ish distortion. Loud.\n\ndeclare name "Fuzz";\nimport("stdfaust.lib");\nprocess = _,_;\n',
      );
      mkdirSync(join(tmp, 'kinds', 'drone'), { recursive: true });
      writeFileSync(
        join(tmp, 'kinds', 'drone', 'signalbox-kind.json'),
        JSON.stringify({ id: 'org.example.drone', name: 'Drone', description: 'Held notes with no note editor.', holds: ['midi'], editor: 'none' }),
      );
      // Not a track kind: an audio track with an effect loaded. Listed with the reason, and removable.
      mkdirSync(join(tmp, 'kinds', 'tape'), { recursive: true });
      writeFileSync(
        join(tmp, 'kinds', 'tape', 'signalbox-kind.json'),
        JSON.stringify({ id: 'org.example.tape', name: 'Tape', holds: ['audio'], slots: [{ slot: 1, kind: 'faust', path: 'tape.dsp' }] }),
      );
      await ms.library.reload();

      let { items, folders } = await ms.library.list();
      assert.equal(folders.modules, join(tmp, 'modules'));
      const fuzz = byId(items, 'module:user/effects/fuzz.dsp');
      assert.ok(fuzz, 'the user module is listed');
      assert.equal(fuzz.name, 'Fuzz');
      assert.equal(fuzz.description, 'A buzzy square-ish distortion.');
      assert.deepEqual(fuzz.adds, [{ type: 'effect', name: 'Fuzz', detail: 'Faust' }]);
      assert.equal(fuzz.can.remove, true);
      // The starter sounds that ship with Signalbox are listed and can be turned off, not removed.
      const reverb = byId(items, 'module:built-in/effects/reverb.dsp');
      assert.ok(reverb, 'the built-in reverb is listed');
      assert.equal(reverb.can.remove, false);
      assert.ok(byId(items, 'module:built-in/instruments/synth.dsp').adds.some((a) => a.type === 'instrument'));

      const drone = byId(items, 'kind:org.example.drone');
      assert.equal(drone.source, 'user');
      assert.equal(drone.path, join(tmp, 'kinds', 'drone'));

      const tape = byId(items, 'kind:org.example.tape');
      assert.equal(tape.status, 'error');
      assert.equal(tape.enabled, false);
      assert.match(tape.problem, /audio effect/);
      assert.deepEqual([tape.can.toggle, tape.can.remove], [false, true]);
      assert.ok(!(await ms.kinds.list()).kinds.some((k) => k.id === 'org.example.tape'), 'a refused package is not offered');
      await ms.library.remove({ item: tape.id });
      assert.ok(!existsSync(join(tmp, 'kinds', 'tape')));
      ({ items } = await ms.library.list());
      assert.ok(!byId(items, tape.id));

      // Built-ins stay.
      await assert.rejects(ms.library.remove({ item: 'kind:audio' }), /comes with Signalbox/);
      await assert.rejects(ms.library.remove({ item: 'theme:dark' }), /comes with Signalbox/);

      // Off is remembered in the modules folder.
      const off = await ms.library.setEnabled({ item: fuzz.id, enabled: false });
      assert.equal(off.item.enabled, false);
      assert.deepEqual(JSON.parse(readFileSync(join(tmp, 'modules', 'settings.json'), 'utf8')).disabled, ['user/effects/fuzz.dsp']);

      // Removing moves files aside instead of deleting them.
      const removed = await ms.library.remove({ item: fuzz.id });
      assert.match(removed.movedTo, /removed/);
      assert.ok(existsSync(removed.movedTo));
      assert.ok(!existsSync(join(tmp, 'modules', 'effects', 'fuzz.dsp')));
      await ms.library.remove({ item: drone.id });
      assert.ok(!existsSync(join(tmp, 'kinds', 'drone')));
      assert.equal(readdirSync(join(tmp, 'removed')).length, 3);
      ({ items } = await ms.library.list());
      assert.ok(!byId(items, fuzz.id) && !byId(items, drone.id), 'both are gone from the list');
      assert.ok(!(await ms.kinds.list()).kinds.some((k) => k.id === 'org.example.drone'));
    } finally {
      ms.close();
    }
  }));

test('every example that comes with Signalbox says how to use it', () => {
  const root = new URL('../../extensions/', import.meta.url);
  for (const name of readdirSync(root)) {
    const file = new URL(`${name}/signalbox-extension.json`, root);
    if (!existsSync(file)) continue;
    const m = JSON.parse(readFileSync(file, 'utf8'));
    assert.ok(typeof m.usage === 'string' && m.usage.length > 40, `${name} has a usage text`);
  }
});
