// The MIDI effects pack: an extension with no program, only sound modules.
// Installing it adds its WebAssembly MIDI effects to midifx.catalog, and
// they load into a track's MIDI-effect chain.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('its four MIDI effects show up and load into a MIDI track', async () => {
  await withExtension('midi-effects-pack', {}, async ({ ms, ext }) => {
    assert.equal(ext.state, 'stopped', 'nothing to run');
    const { effects } = await ms.midifx.catalog();
    const fromPack = effects.filter((e) => e.from === 'org.signalbox.midi-effects-pack');
    assert.deepEqual(fromPack.map((e) => e.name).sort(), ['Chord tones', 'Note echo', 'Transpose', 'Velocity']);
    assert.ok(effects.some((e) => e.kind === 'builtin' && e.name === 'arpeggiator'));

    const track = await ms.tracks.add({ kind: 'midi' });
    const transpose = fromPack.find((e) => e.name === 'Transpose');
    await ms.midifx.add({ track: track.id, kind: 'wasm', path: transpose.path });
    const loaded = await waitFor(async () => {
      const [fx] = (await ms.midifx.list({ track: track.id })).effects;
      return fx && !fx.loading && fx.loaded ? fx : null;
    }, 5000, 'Transpose to load');
    assert.equal(loaded.error, '');
    assert.deepEqual(loaded.params.map((p) => p.id), ['semitones', 'octaves']);
    const set = await ms.midifx.setParameter({ track: track.id, index: 0, id: 'semitones', value: 7 });
    assert.equal(set.params[0].value, 7);
  });
});
