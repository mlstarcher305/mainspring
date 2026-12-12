// Serial in: lines from a device become API calls and bus messages.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { appendFileSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { Mapper, SerialReader, entryProblem, parseLine, scale } from './lib/readings.js';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';

test('lines are read as name and value', () => {
  assert.deepEqual(parseLine('knob 512'), { name: 'knob', value: 512 });
  assert.deepEqual(parseLine('  light/1=0.25\r'), { name: 'light/1', value: 0.25 });
  assert.deepEqual(parseLine('button'), { name: 'button', value: 1 });
  assert.deepEqual(parseLine('door off'), { name: 'door', value: 0 });
  assert.deepEqual(parseLine('{"name":"knob","value":3}'), { name: 'knob', value: 3 });
  assert.deepEqual(parseLine('{"name":"pedal","value":true}'), { name: 'pedal', value: 1 });
  for (const junk of ['', 'knob five', 'a b c', '{"name":5}', '{broken', 'bad name! 3']) assert.equal(parseLine(junk), null, junk);
});

test('values are scaled into the target range and kept inside it', () => {
  assert.equal(scale(512, [0, 1024], [0, 1]), 0.5);
  assert.equal(scale(2000, [0, 1023], [0, 1]), 1);
  assert.equal(scale(-5, [0, 1023], [0, 1]), 0);
  assert.equal(scale(0, [0, 1023], [1, 0]), 1, 'a range may run backwards');
  assert.equal(scale(25, [100, 0], [0, 8]), 6);
  assert.equal(scale(3, [1, 1], [0.2, 0.9]), 0.2);
  assert.equal(entryProblem({ call: 'tracks.update', params: { track: 't1' }, set: 'gain', from: [0, 1023], to: [0, 1] }), '');
  assert.match(entryProblem({ call: 'louder' }), /API method/);
  assert.match(entryProblem({ call: 'transport.play', when: 'hold' }), /change, rise or fall/);
  assert.match(entryProblem({ call: 'tracks.update', from: [0] }), /two numbers/);
});

test('the mapper paces values and fires buttons once per press', () => {
  const m = new Mapper(
    {
      knob: { call: 'tracks.update', params: { track: 't1' }, set: 'gain', from: [0, 100], to: [0, 1] },
      steps: { call: 'clocks.setTempo', params: { clock: 'A' }, set: 'bpm', from: [0, 1], to: [60, 180], round: true },
      button: { call: 'transport.play', when: 'rise' },
      pedal: { call: 'transport.stop', when: 'fall', above: 512 },
    },
    10, // at most one call per 100 ms per name
  );
  assert.deepEqual(m.take('knob', 50, 1000), [{ call: 'tracks.update', params: { track: 't1', gain: 0.5 } }]);
  assert.deepEqual(m.take('knob', 60, 1010), [], 'too soon: held back');
  assert.deepEqual(m.take('knob', 70, 1020), []);
  assert.deepEqual(m.flush(1050), []);
  assert.deepEqual(m.flush(1100), [{ call: 'tracks.update', params: { track: 't1', gain: 0.7 } }], 'the latest value goes out');
  assert.deepEqual(m.flush(1300), []);
  assert.deepEqual(m.take('knob', 70, 1400), [], 'unchanged values are not sent again');
  assert.deepEqual(m.take('steps', 0.501, 0), [{ call: 'clocks.setTempo', params: { clock: 'A', bpm: 120 } }]);
  assert.deepEqual(m.take('nobody', 1, 0), []);

  assert.deepEqual(m.take('button', 1, 0), [{ call: 'transport.play', params: {} }], 'a first press counts');
  assert.deepEqual(m.take('button', 1, 1), [], 'held down: nothing more');
  assert.deepEqual(m.take('button', 0, 2), []);
  assert.deepEqual(m.take('button', 1, 3), [{ call: 'transport.play', params: {} }]);
  assert.deepEqual(m.take('pedal', 900, 0), [], 'a fall needs a height to fall from');
  assert.deepEqual(m.take('pedal', 100, 1), [{ call: 'transport.stop', params: {} }]);
  assert.deepEqual(m.take('pedal', 50, 2), []);
});

test('the reader follows a device, in whole lines, and waits for one that is not there', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'sb-serial-in-'));
  const path = join(dir, 'tty');
  const lines = [];
  const log = console.log;
  console.log = () => {};
  const reader = new SerialReader({ path, retryMs: 50 }, (l) => lines.push(l));
  try {
    await new Promise((r) => setTimeout(r, 80)); // not there yet
    writeFileSync(path, 'a 1\nb ');
    await waitFor(() => lines.length === 1, 2000, 'the first line');
    appendFileSync(path, '2\r\nc 3\n');
    await waitFor(() => lines.length === 3, 2000, 'the rest');
    assert.deepEqual(lines, ['a 1', 'b 2', 'c 3']);
  } finally {
    reader.close();
    console.log = log;
    rmSync(dir, { recursive: true, force: true });
  }
});

test('end to end: a knob sets a level, a button starts playback, and the bus carries the readings', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'sb-serial-in-'));
  const path = join(dir, 'tty');
  writeFileSync(path, '');
  let trackId;
  try {
    await withExtension(
      'serial-in',
      {
        before: async (ms) => {
          trackId = (await ms.tracks.add({ kind: 'midi', name: 'Keys' })).id;
        },
        // The config is written before the track exists, so the map names the id a new project gives its third track.
        config: { devices: [{ path }], rateHz: 50, map: { knob: { call: 'tracks.update', params: { track: 't3' }, set: 'gain', from: [0, 1023], to: [0, 1] }, button: { call: 'transport.play', when: 'rise' }, lamp: { call: 'theme.set', params: { theme: 'x' } } } },
      },
      async ({ ms, logs }) => {
        assert.equal(trackId, 't3');
        const bus = [];
        ms.on('bus.message', (m) => m.topic === 'org.signalbox.serial-in' && bus.push(m.data));
        await waitFor(() => logs.some((l) => /listening at 115200 baud/.test(l.line)), 5000, 'the device to open');
        appendFileSync(path, 'knob 1023\nknob 256\nnoise 7\n');
        await waitFor(async () => Math.abs((await ms.tracks.get({ track: 't3' })).gain - 256 / 1023) < 1e-6, 5000, 'the level');
        await waitFor(() => bus.some((d) => d.name === 'knob' && d.value === 256), 3000, 'the reading on the bus');
        assert.ok(logs.some((l) => /Hearing "noise" \(7\)/.test(l.line)), 'an unmapped name is mentioned');

        appendFileSync(path, 'button 1\n');
        await waitFor(async () => (await ms.transport.get()).playing, 5000, 'playback');
        await ms.transport.stop();

        // A call outside the permissions says what to do, once.
        appendFileSync(path, 'lamp 1\nlamp 2\nlamp 3\n');
        await waitFor(() => logs.some((l) => /theme\.set needs the "theme" permission/.test(l.line)), 5000, 'the permission note');
        await new Promise((r) => setTimeout(r, 200));
        assert.equal(logs.filter((l) => /needs the "theme" permission/.test(l.line)).length, 1);
      },
    );
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});
