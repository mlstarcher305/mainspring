// Track kinds through the API: a package dropped in the kinds folder becomes
// a track kind like audio and midi, and kinds can be replaced and turned off.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { cpSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { connect } from '../../sdk/dist/index.js';
import { repoRoot, withDaemon } from '../harness/daemon.mjs';
import { waitFor } from '../harness/extension.mjs';

const writeKind = (dir, kind) => {
  mkdirSync(dir, { recursive: true });
  writeFileSync(join(dir, 'signalbox-kind.json'), JSON.stringify(kind, null, 2));
};

test('a kind package in the kinds folder: reload, add a track, its look and strip', () =>
  withDaemon(async ({ url, tmp }) => {
    const ms = await connect({ url, client: 'kinds test' });
    try {
      const before = await ms.kinds.list();
      assert.deepEqual(before.kinds.map((k) => k.id), ['audio', 'midi', 'signal', 'trigger']);

      writeKind(join(tmp, 'kinds', 'drone'), {
        id: 'org.example.drone',
        name: 'Drone',
        description: 'Held notes drawn as blocks, with no note editor and its own strip.',
        holds: ['midi'],
        slots: [{ slot: 0, kind: 'builtin', name: 'synth' }],
        editor: 'none',
        lane: 'blocks',
        colour: '#7c3aed',
        controls: [
          { id: 'level', label: 'Level', kind: 'fader', unit: 'dB', min: 0, max: 4, default: 0.8, target: 'gain' },
          { id: 'tone', label: 'Tone', kind: 'knob', min: 0, max: 1, target: 'param:0:tone' },
        ],
      });
      writeKind(join(tmp, 'kinds', 'broken'), { id: 'no spaces allowed' });
      const reloaded = await ms.kinds.reload();
      assert.equal(reloaded.folder, join(tmp, 'kinds'));
      assert.equal(reloaded.errors.length, 1);
      assert.match(reloaded.errors[0], /broken/);
      const drone = reloaded.kinds.find((k) => k.id === 'org.example.drone');
      assert.equal(drone.owner, 'folder');
      assert.equal(drone.enabled, true);

      const track = await ms.tracks.add({ kind: 'org.example.drone' });
      assert.equal(track.kind, 'org.example.drone');
      assert.equal(track.name, 'Drone 1');
      assert.equal(track.slots[0].name, 'synth');
      assert.deepEqual(track.look, { kindName: 'Drone', holds: ['midi'], editor: 'none', lane: 'blocks', colour: '#7c3aed' });
      const { controls } = await ms.mixer.controls({ strip: track.id });
      assert.deepEqual(controls.map((c) => [c.id, c.source]), [['level', 'kind'], ['tone', 'kind']]);

      await assert.rejects(ms.tracks.add({ kind: 'org.example.nope' }), (e) => e.code === 1001);
    } finally {
      ms.close();
    }
  }));

test('turning a kind off is remembered; a registered kind covers a bundled one until its connection closes', () =>
  withDaemon(async ({ url, tmp }) => {
    const ms = await connect({ url, client: 'kinds test' });
    const other = await connect({ url, client: 'replacer' });
    try {
      const off = await ms.kinds.setEnabled({ kind: 'midi', enabled: false });
      assert.equal(off.enabled, false);
      assert.deepEqual(JSON.parse(readFileSync(join(tmp, 'kinds', 'settings.json'), 'utf8')), { disabled: ['midi'] });
      await assert.rejects(ms.tracks.add({ kind: 'midi' }), (e) => e.code === 1004 || /turned off/.test(e.message));
      await ms.kinds.setEnabled({ kind: 'midi', enabled: true });

      const mine = await other.kinds.register({ kind: { id: 'audio', name: 'Mono audio', holds: ['audio'], inputs: { audio: true }, colour: '#0ea5e9' } });
      assert.equal(mine.replaces, true);
      assert.equal(mine.owner, 'client');
      const t = await ms.tracks.add({ kind: 'audio' });
      assert.equal(t.name, 'Mono audio 1');
      assert.equal(t.look.colour, '#0ea5e9');
      other.close();
      // The bundled audio kind comes back once the connection is gone.
      for (let i = 0; i < 50; i++) {
        if ((await ms.kinds.get({ kind: 'audio' })).name === 'Audio') break;
        await new Promise((r) => setTimeout(r, 50));
      }
      assert.equal((await ms.kinds.get({ kind: 'audio' })).owner, 'bundled');
      assert.equal((await ms.tracks.get({ track: t.id })).kind, 'audio'); // its track stays
    } finally {
      ms.close();
      other.close();
    }
  }));

test('the Motor axis example kind: a new sort of content from a folder', () =>
  withDaemon(async ({ url, tmp }) => {
    cpSync(join(repoRoot, 'examples', 'kinds', 'motor-axis'), join(tmp, 'kinds', 'motor-axis'), { recursive: true });
    const ms = await connect({ url, client: 'kinds test' });
    try {
      const { errors } = await ms.kinds.reload();
      assert.deepEqual(errors, []);
      const track = await ms.tracks.add({ kind: 'org.signalbox.examples.motor-axis' });
      assert.equal(track.name, 'Motor axis 1');
      assert.equal(track.look.colour, '#0d9488');
      assert.deepEqual(track.look.holds, ['signal']);
      const { lanes } = await ms.signals.get({ track: track.id });
      assert.deepEqual(lanes.map((l) => [l.id, l.kind]), [['position', 'curve'], ['speed', 'curve'], ['cues', 'cues']]);
    } finally {
      ms.close();
    }
  }));

// Tape was once an example kind: an audio track with a tape insert and its own
// strip. That is an audio effect, so Signalbox refuses it as a kind and says so.
const tapeKind = (insert) => ({
  id: 'org.example.tape',
  name: 'Tape',
  holds: ['audio'],
  inputs: { audio: true },
  player: 'varispeed',
  slots: [{ slot: 1, ...insert }],
  controls: [{ id: 'drive', label: 'Drive', kind: 'knob', min: 0, max: 1, target: 'param:1:drive' }],
});

test('a bundled kind with a sound loaded is refused as a kind, from a folder and from kinds.register', () =>
  withDaemon(async ({ url, tmp }) => {
    const ms = await connect({ url, client: 'kinds test' });
    try {
      writeKind(join(tmp, 'kinds', 'tape'), tapeKind({ kind: 'faust', path: 'tape.dsp' }));
      const reloaded = await ms.kinds.reload();
      assert.equal(reloaded.errors.length, 1);
      assert.match(reloaded.errors[0], /Audio track type with a different starting setup/);
      assert.match(reloaded.errors[0], /audio effect/);
      assert.match(reloaded.errors[0], /docs\/EXTENDING\.md/);
      assert.equal(reloaded.kinds.some((k) => k.id === 'org.example.tape'), false);

      await assert.rejects(
        ms.kinds.register({ kind: tapeKind({ kind: 'builtin', name: 'test-tone' }) }),
        (e) => e.code === 1004 && /audio effect/.test(e.message),
      );
    } finally {
      ms.close();
    }
  }));

test('Tape is an audio effect: the bundled module loads on any track', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'kinds test' });
    try {
      if (!(await ms.session.hello({})).capabilities.includes('faust')) return;
      const track = await ms.tracks.add({ kind: 'midi' });
      await ms.slots.set({ track: track.id, slot: 1, kind: 'faust', path: join(repoRoot, 'modules', 'effects', 'tape.dsp') });
      await waitFor(async () => (await ms.tracks.get({ track: track.id })).slots[1].loaded, 15000, 'the tape effect');
      const { parameters } = await ms.mixer.parameters({ strip: track.id, slot: 1 });
      assert.deepEqual(parameters.map((p) => p.id).sort(), ['drive', 'tone', 'wow']);
    } finally {
      ms.close();
    }
  }));
