// The Serial out extension: the lines it writes, a device that comes and
// goes, and an end-to-end run against signalboxd writing to a file that
// stands in for the serial device.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { SerialDevice, cueLine, formatNumber, validName, valueLine } from './lib/lines.js';

test('values and cues become one short line each', () => {
  assert.equal(formatNumber(0.25), '0.25');
  assert.equal(formatNumber(90), '90');
  assert.equal(formatNumber(1 / 3), '0.333');
  assert.equal(formatNumber(-0.0001), '0');
  assert.equal(formatNumber(12.5, 0), '13');
  assert.equal(formatNumber(NaN), '0');
  assert.equal(valueLine('servo', 90.0004), 'servo 90\n');
  assert.equal(valueLine('arm/x', 0.5, { format: 'json' }), '{"name":"arm/x","value":0.5}\n');
  assert.equal(cueLine('scene', { name: 'go', data: { scene: 3, label: 'big finish' } }), 'scene go 3 big_finish\n');
  assert.equal(cueLine('scene', { name: 'go' }), 'scene go\n');
  assert.equal(cueLine('relay', { name: 'on', data: [1, true] }), 'relay on 1 1\n');
  assert.equal(cueLine('scene', { name: 'go', data: { scene: 3 } }, { format: 'json' }), '{"name":"scene","cue":"go","data":{"scene":3}}\n');
  assert.ok(validName('servo'));
  assert.ok(validName('arm/x-1.left_a'));
  assert.ok(!validName('two words'));
  assert.ok(!validName(''));
  assert.ok(!validName('line\nbreak'));
});

test('a device that is not there is waited for, and picked up when it appears', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'sb-serial-'));
  const log = console.log;
  console.log = () => {};
  try {
    const missing = new SerialDevice({ path: join(dir, 'nowhere', 'tty'), retryMs: 30 });
    assert.equal(missing.connected, false);
    assert.equal(missing.write('a 1\n'), false, 'dropped, not queued');
    const path = join(dir, 'tty');
    writeFileSync(path, '');
    const dev = new SerialDevice({ path, baud: 12345, retryMs: 30 });
    assert.equal(dev.baud, 115200, 'an odd baud rate falls back');
    assert.ok(dev.write('a 1\n'));
    dev.close();
    assert.equal(dev.connected, false);
    await new Promise((r) => setTimeout(r, 50));
    assert.ok(dev.write('a 2\n'), 'opened again after the wait');
    dev.close();
    assert.equal(readFileSync(path, 'utf8'), 'a 1\na 2\n');
  } finally {
    console.log = log;
    rmSync(dir, { recursive: true, force: true });
  }
});

test('end to end: a curve and a cue reach the device as lines', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'sb-serial-'));
  const path = join(dir, 'tty');
  writeFileSync(path, '');
  const lines = () => readFileSync(path, 'utf8').split('\n').filter(Boolean);
  try {
    await withExtension('serial-out', { config: { devices: [{ path }], rateHz: 50 } }, async ({ ms }) => {
      await waitFor(async () => (await ms.signals.listTypes()).types.some((t) => t.id === 'org.signalbox.serial-out/cues'), 5000, 'the track types');
      const servo = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.serial-out/servo' });
      const lanes = (await ms.signals.get({ track: servo.id })).lanes.map((l) => ({ ...l, address: 'pan', points: [{ quarter: 0, value: 45 }] }));
      await ms.signals.set({ track: servo.id, lanes });
      // Stopped: the value at the playhead goes out.
      await waitFor(() => lines().includes('pan 45'), 3000, 'pan 45');
      // Unchanged values are not repeated every frame.
      const n = lines().filter((l) => l === 'pan 45').length;
      await new Promise((r) => setTimeout(r, 500));
      assert.ok(lines().filter((l) => l === 'pan 45').length - n <= 1, 'no flood of repeats');

      const cues = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.serial-out/cues' });
      const cueLanes = (await ms.signals.get({ track: cues.id })).lanes.map((l) => ({
        ...l, address: 'scene', cues: [{ quarter: 0.5, name: 'go', data: { scene: 3 } }],
      }));
      await ms.signals.set({ track: cues.id, lanes: cueLanes });
      await ms.transport.play();
      await waitFor(() => lines().includes('scene go 3'), 4000, 'the cue');
      await ms.transport.stop();
      assert.equal(lines().filter((l) => l === 'scene go 3').length, 1, 'a cue goes out once');
    });
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});
