// A Looper's loop is kept as an audio clip through the API.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import { setTimeout as sleep } from 'node:timers/promises';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';
import { waitFor } from '../harness/extension.mjs';

test('a Tuner in a slot names the note a track plays', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'tuner test' });
    try {
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Keys' });
      await ms.slots.set({ track, slot: 0, kind: 'builtin', name: 'synth' });
      await ms.slots.set({ track, slot: 1, kind: 'builtin', name: 'tuner' });
      await waitFor(async () => (await ms.tracks.get({ track })).slots.find((s) => s.index === 1)?.loaded, 5000, 'the tuner');
      const read = async () => Object.fromEntries((await ms.mixer.readouts({ strip: track, slot: 1 })).readouts.map((r) => [r.id, r]));
      assert.equal((await read()).note.text, '-');
      await ms.tracks.playNote({ track, note: 57, velocity: 0.9 });
      await waitFor(async () => (await read()).note.text === 'A3', 5000, 'the tuner to hear A3');
      const heard = await read();
      assert.equal(heard.note.value, 57);
      assert.ok(Math.abs(heard.cents.value) < 10, `in tune, got ${heard.cents.value} cents`);
      assert.ok(Math.abs(heard.frequency.value - 220) < 2, `220 Hz, got ${heard.frequency.value}`);
      assert.equal(heard.frequency.unit, 'Hz');
      await ms.tracks.playNote({ track, note: 57, velocity: 0 });
    } finally {
      ms.close();
    }
  }));

test('clips.fromLooper turns what was looped into a clip on a new audio track', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'looper test' });
    try {
      const { id: track } = await ms.tracks.add({ kind: 'midi', name: 'Keys' });
      await ms.slots.set({ track, slot: 0, kind: 'builtin', name: 'synth' });
      await ms.slots.set({ track, slot: 1, kind: 'builtin', name: 'looper' });
      await waitFor(async () => (await ms.tracks.get({ track })).slots.find((s) => s.index === 1)?.loaded, 5000, 'the looper');
      await assert.rejects(ms.clips.fromLooper({ track, slot: 1 }), (e) => e.code === 1004 && /no loop yet/.test(e.message));
      await assert.rejects(ms.clips.fromLooper({ track, slot: 0 }), (e) => e.code === 1004);

      const set = (param, value) => ms.mixer.setParameter({ strip: track, slot: 1, id: param, value });
      await set('sync', 0);
      await ms.tracks.playNote({ track, note: 60, velocity: 0.9 });
      await set('mode', 1); // Rec
      await sleep(600);
      await set('mode', 2); // Play
      await sleep(100);
      await ms.tracks.playNote({ track, note: 60, velocity: 0 });

      // What the looper shows: its place in the loop and the loop's length.
      const { readouts } = await ms.mixer.readouts({ strip: track, slot: 1 });
      assert.deepEqual(readouts.map((r) => r.id), ['position', 'length', 'dub']);
      assert.equal(readouts[2].text, '-');
      assert.equal(readouts[1].unit, 's');
      assert.ok(readouts[1].value > 0.4 && readouts[1].value < 1, `about 0.6 s, got ${readouts[1].value}`);
      assert.ok(readouts[0].value >= 0 && readouts[0].value <= 1);
      assert.deepEqual((await ms.mixer.readouts({ strip: track, slot: 0 })).readouts, []);

      // A readout pinned to the strip is a meter among its controls: it shows the same value and cannot be set.
      await ms.mixer.pinControl({ strip: track, control: { target: 'readout:1:length' } });
      const meter = (await ms.mixer.controls({ strip: track })).controls.find((c) => c.id === 'readout:1:length');
      assert.deepEqual({ kind: meter.kind, label: meter.label, unit: meter.unit, source: meter.source }, { kind: 'meter', label: 'Length', unit: 's', source: 'pinned' });
      assert.ok(Math.abs(meter.value - readouts[1].value) < 0.001);
      await assert.rejects(ms.mixer.setControl({ strip: track, control: 'readout:1:length', value: 1 }), (e) => e.code === 1004);
      await assert.rejects(ms.mixer.pinControl({ strip: track, control: { target: 'readout:1:nope' } }), (e) => e.code === 1004);
      await ms.mixer.unpinControl({ strip: track, control: 'readout:1:length' });

      const before = (await ms.tracks.list()).tracks.length;
      const made = await ms.clips.fromLooper({ track, slot: 1, start: 4 });
      assert.notEqual(made.track, track);
      assert.equal(made.clip.type, 'audio');
      assert.equal(made.clip.start, 4);
      assert.ok(made.clip.length > 0.8 && made.clip.length < 2, `about 0.6 s at 120 BPM, got ${made.clip.length} quarters`);
      assert.ok(existsSync(made.clip.file), made.clip.file);
      const tracks = (await ms.tracks.list()).tracks;
      assert.equal(tracks.length, before + 1);
      assert.equal(tracks.find((t) => t.id === made.track).kind, 'audio');

      // Onto an audio track that is already there; a MIDI track is refused.
      const again = await ms.clips.fromLooper({ track, slot: 1, toTrack: made.track, start: 16 });
      assert.equal(again.track, made.track);
      await assert.rejects(ms.clips.fromLooper({ track, slot: 1, toTrack: track }), (e) => e.code === 1004);
    } finally {
      ms.close();
    }
  }));
