// export.start with normalize: one gain so the mix peaks where asked, reported as gainDb.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const bell = path.join(repo, 'modules', 'samples', 'bell-c4.wav');
const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

// The highest sample of a 32-bit float WAV file.
const peakOf = (file) => {
  const b = fs.readFileSync(file);
  let at = 12;
  while (b.toString('latin1', at, at + 4) !== 'data') at += 8 + b.readUInt32LE(at + 4);
  const end = at + 8 + b.readUInt32LE(at + 4);
  let peak = 0;
  for (let i = at + 8; i + 4 <= end; i += 4) peak = Math.max(peak, Math.abs(b.readFloatLE(i)));
  return peak;
};

const finished = async (s) => {
  for (let i = 0; i < 400; ++i) {
    const st = await ok(s, 'export.get', {});
    if (st.finished && !st.running) return st;
    await new Promise((r) => setTimeout(r, 25));
  }
  assert.fail('the export did not finish');
};

test('normalize turns the mix to the peak asked for and says by how much', () =>
  withServer([], async (s) => {
    const folder = fs.mkdtempSync(path.join(os.tmpdir(), 'signalbox-normalize-'));
    try {
      const track = await ok(s, 'tracks.add', { kind: 'audio', name: 'Bell' });
      await ok(s, 'clips.addAudio', { track: track.id, file: bell, start: 0 });

      await ok(s, 'export.start', { folder, name: 'plain', format: 'wav32f', endSeconds: 1 });
      const plain = await finished(s);
      assert.equal(plain.error, '');
      assert.equal(plain.gainDb, 0);
      const before = peakOf(path.join(folder, 'plain.wav'));
      assert.ok(before > 0.001, `the bell sounds, peak ${before}`);

      await ok(s, 'export.start', { folder, name: 'loud', format: 'wav32f', endSeconds: 1, normalize: -3 });
      const loud = await finished(s);
      assert.equal(loud.error, '');
      const after = peakOf(path.join(folder, 'loud.wav'));
      assert.ok(Math.abs(20 * Math.log10(after) + 3) < 0.01, `peak ${20 * Math.log10(after)} dBFS`);
      assert.ok(Math.abs(loud.gainDb - 20 * Math.log10(after / before)) < 0.01, `gainDb ${loud.gainDb}`);

      // A peak above full scale is not a level to normalize to.
      const bad = await s.rpc('export.start', { folder, normalize: 2 });
      assert.ok(bad.error, 'refused');
    } finally {
      fs.rmSync(folder, { recursive: true, force: true });
    }
  }));
