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

      // To a loudness: the mix lands on the LUFS asked for, by one gain.
      await ok(s, 'export.start', { folder, name: 'quiet', format: 'wav32f', endSeconds: 1, loudness: -30 });
      const quiet = await finished(s);
      assert.equal(quiet.error, '');
      // Every export says how loud its mix is and where its highest sample sits.
      assert.ok(Math.abs(plain.peakDb - 20 * Math.log10(before)) < 0.01, `peakDb ${plain.peakDb}`);
      assert.ok(plain.lufs < plain.peakDb && plain.lufs > -60, `lufs ${plain.lufs}`);
      assert.ok(Math.abs(quiet.lufs - plain.lufs - quiet.gainDb) < 0.01);
      assert.ok(Math.abs(loud.peakDb + 3) < 0.01);
      // Measuring alone writes nothing and gives the plain export's numbers.
      const count = fs.readdirSync(folder).length;
      const started = await ok(s, 'export.measure', { endSeconds: 1 });
      assert.equal(started.running, true);
      const heard = await finished(s);
      assert.deepEqual([heard.error, heard.files, heard.gainDb], ['', [], 0]);
      assert.ok(Math.abs(heard.lufs - plain.lufs) < 0.01 && Math.abs(heard.peakDb - plain.peakDb) < 0.01, JSON.stringify(heard));
      assert.equal(fs.readdirSync(folder).length, count);
      assert.ok(Math.abs(quiet.lufs + 30) < 0.05, `lufs ${quiet.lufs}`);
      const soft = peakOf(path.join(folder, 'quiet.wav'));
      assert.ok(Math.abs(quiet.gainDb - 20 * Math.log10(soft / before)) < 0.01, `gainDb ${quiet.gainDb}`);
      // Asked for more than its peak allows, it stops with the highest sample at -1 dBFS and says where it got to.
      await ok(s, 'export.start', { folder, name: 'hot', format: 'wav32f', endSeconds: 1, loudness: -5 });
      const hot = await finished(s);
      assert.ok(Math.abs(20 * Math.log10(peakOf(path.join(folder, 'hot.wav'))) + 1) < 0.01);
      assert.ok(hot.lufs < -5.5, `lufs ${hot.lufs}`);
      assert.ok(Math.abs(hot.lufs - quiet.lufs - (hot.gainDb - quiet.gainDb)) < 0.01, 'the loudness moves with the gain');
      // With normalize as well, that peak is the ceiling.
      await ok(s, 'export.start', { folder, name: 'held', format: 'wav32f', endSeconds: 1, loudness: -5, normalize: -6 });
      await finished(s);
      assert.ok(Math.abs(20 * Math.log10(peakOf(path.join(folder, 'held.wav'))) + 6) < 0.01);
      assert.equal((await s.rpc('export.start', { folder, loudness: -3 })).error?.code, -32602);

      // A peak above full scale is not a level to normalize to.
      const bad = await s.rpc('export.start', { folder, normalize: 2 });
      assert.ok(bad.error, 'refused');
    } finally {
      fs.rmSync(folder, { recursive: true, force: true });
    }
  }));
