// The MIDI effects pack: an extension with no program, only sound modules.
// Installing it adds its WebAssembly MIDI effects to midifx.catalog, and
// they load into a track's MIDI-effect chain.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('its six MIDI effects show up and load into a MIDI track', async () => {
  await withExtension('midi-effects-pack', {}, async ({ ms, ext }) => {
    assert.equal(ext.state, 'stopped', 'nothing to run');
    const { effects } = await ms.midifx.catalog();
    const fromPack = effects.filter((e) => e.from === 'org.signalbox.midi-effects-pack');
    assert.deepEqual(fromPack.map((e) => e.name).sort(), ['Chance', 'Chord tones', 'Note echo', 'Ratchet', 'Transpose', 'Velocity']);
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

// Runs a module the way the host does: messages in, then one block, and what it sent comes back.
async function load(name) {
  const bytes = readFileSync(new URL(`./modules/${name}.wasm`, import.meta.url));
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const x = instance.exports;
  if (x.sb_init) x.sb_init(48000, 512);
  const params = JSON.parse(readCString(x, x.sb_meta())).params;
  return {
    params,
    set: (id, value) => x.sb_set_param(params.findIndex((p) => p.id === id), value),
    block(messages, frames = 512) {
      if (x.sb_time) x.sb_time(120, 0, 1);
      for (const [status, d1, d2, frame = 0] of messages) x.sb_midi(status, d1, d2, frame);
      const count = x.sb_process_midi(frames);
      const out = new Int32Array(x.memory.buffer, x.sb_midi_out(), count * 4);
      return Array.from({ length: count }, (_, i) => Array.from(out.slice(i * 4, i * 4 + 4)));
    },
  };
}
function readCString(x, at) {
  const bytes = new Uint8Array(x.memory.buffer);
  let end = at;
  while (bytes[end]) ++end;
  return new TextDecoder().decode(bytes.subarray(at, end));
}

test('Chance: a note that is left out never gets its note-off, and one that plays ends at the pitch it played', async () => {
  const fx = await load('chance');
  assert.deepEqual(fx.params.map((p) => p.id), ['chance', 'spread', 'octave']);
  // At 100% everything passes as it is.
  assert.deepEqual(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10], [0xb0, 1, 64, 20]]), [[0x90, 60, 100, 0], [0x80, 60, 0, 10], [0xb0, 1, 64, 20]]);
  // At 0% no note plays, and no note-off arrives for a note that never started; other messages pass.
  fx.set('chance', 0);
  assert.deepEqual(fx.block([[0x90, 60, 100], [0x80, 60, 0, 10], [0xe0, 0, 64, 20]]), [[0xe0, 0, 64, 20]]);
  // At 50% about half play, and every note-on has a note-off of the same pitch after it.
  fx.set('chance', 50);
  fx.set('spread', 7);
  fx.set('octave', 50);
  let played = 0;
  for (let i = 0; i < 400; ++i) {
    const out = fx.block([[0x90, 60, 100], [0x80, 60, 0, 100]]);
    assert.ok(out.length === 0 || out.length === 2, JSON.stringify(out));
    if (out.length === 2) {
      ++played;
      assert.equal(out[0][0], 0x90);
      assert.equal(out[1][0], 0x80);
      assert.equal(out[0][1], out[1][1], 'the note ends at the pitch it played');
      assert.ok(out[0][1] >= 53 && out[0][1] <= 79, `pitch ${out[0][1]} within a fifth, maybe an octave up`);
    }
  }
  assert.ok(played > 140 && played < 260, `${played} of 400 played`);
});

test('Ratchet: a note becomes a run of repeats on the clock, each started and ended once', async () => {
  const fx = await load('ratchet');
  assert.deepEqual(fx.params.map((p) => p.id), ['repeats', 'time', 'chance', 'fade']);
  fx.set('repeats', 3);
  fx.set('time', 1);  // sixteenths: 6000 samples at 120 bpm and 48 kHz
  const all = [];
  let at = 0;
  const run = (messages) => {
    for (const m of fx.block(messages)) all.push([m[0], m[1], m[2], at + m[3]]);
    at += 512;
  };
  run([[0x90, 36, 100, 12]]);
  for (let i = 0; i < 40; ++i) run(i === 3 ? [[0x80, 36, 0, 0]] : []);
  const ons = all.filter((m) => m[0] === 0x90), offs = all.filter((m) => m[0] === 0x80);
  assert.deepEqual(ons.map((m) => m[3]), [12, 6012, 12012]);
  assert.deepEqual(offs.map((m) => m[3]), [3012, 9012, 15012], 'each repeat lasts half a step; the key coming up adds no stop');
  assert.deepEqual(ons.map((m) => m[2]), [100, 85, 72], 'each repeat is softer');
  // With one repeat, or when chance says no, the note and its end pass as they are.
  fx.set('chance', 0);
  assert.deepEqual(fx.block([[0x90, 40, 90, 5], [0x80, 40, 0, 300]]), [[0x90, 40, 90, 5], [0x80, 40, 0, 300]]);
  // All notes off ends what sounds and forgets the repeats still to come.
  fx.set('chance', 100);
  fx.block([[0x90, 38, 100, 0]]);
  const panic = fx.block([[0xb0, 123, 0, 0]]);
  assert.ok(panic.some((m) => m[0] === 0x80 && m[1] === 38), 'the sounding repeat is ended');
  assert.deepEqual(panic[panic.length - 1].slice(0, 3), [0xb0, 123, 0]);
  for (let i = 0; i < 40; ++i) assert.deepEqual(fx.block([]), []);
});
