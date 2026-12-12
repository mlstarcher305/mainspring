// OSC learn: an OSC address nobody knows is learned by the control that waits, and moves it afterwards.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { createSocket } from 'node:dgram';
import { test } from 'node:test';
import { withServer, oscMessage } from './harness.mjs';

async function sendOsc(s, address, args) {
  const sock = createSocket('udp4');
  await new Promise((r) => sock.send(oscMessage(address, args), s.ports.oscPort, '127.0.0.1', r));
  sock.close();
  await new Promise((r) => setTimeout(r, 200));
}

async function gain(s) {
  const r = await s.rpc('mixer.controls', { strip: 'bells' });
  assert.equal(r.error, undefined, JSON.stringify(r.error));
  return r.result.controls.find((c) => c.id === 'gain');
}

test('a fader on an OSC controller is learned and then moves the control', () =>
  withServer([], async (s) => {
    const before = await gain(s);
    await sendOsc(s, '/1/fader1', [0.9]);
    assert.equal((await gain(s)).value, before.value, 'an address nothing learned moves nothing');

    assert.equal((await s.rpc('mixer.learn', { strip: 'bells', control: 'gain' })).error, undefined);
    await sendOsc(s, '/1/fader1', [0.5]);
    const learned = await gain(s);
    assert.equal(learned.learned, 'osc /1/fader1');

    await sendOsc(s, '/1/fader1', [1.0]);
    const top = await gain(s);
    assert.equal(top.value, top.max);
    await sendOsc(s, '/1/fader1', [0.0]);
    const bottom = await gain(s);
    assert.equal(bottom.value, bottom.min);

    assert.equal((await s.rpc('mixer.unlearn', { strip: 'bells', control: 'gain' })).error, undefined);
    await sendOsc(s, '/1/fader1', [1.0]);
    assert.equal((await gain(s)).value, bottom.value);
  }));

test('the API\'s own OSC addresses are never learned', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('mixer.learn', { strip: 'bells', control: 'gain' })).error, undefined);
    await sendOsc(s, '/signalbox/transport/stop', []);
    assert.equal((await gain(s)).learned ?? '', '');
  }));
