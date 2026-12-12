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

// Reads the float of an OSC message with one float argument.
function oscFloat(buf) {
  const end = (b, from) => {
    let i = from;
    while (buf[i] !== 0) i++;
    return { text: buf.toString('latin1', from, i), next: (i + 4) & ~3 };
  };
  const address = end(buf, 0);
  const tags = end(buf, address.next);
  return { address: address.text, tags: tags.text, value: buf.readFloatBE(tags.next) };
}

test('a learned control tells the controller when something else moves it', () =>
  withServer([], async (s) => {
    const sock = createSocket('udp4');
    await new Promise((r) => sock.bind(0, '127.0.0.1', r));
    const got = [];
    sock.on('message', (m) => got.push(oscFloat(m)));
    const send = async (address, args) => {
      await new Promise((r) => sock.send(oscMessage(address, args), s.ports.oscPort, '127.0.0.1', r));
      await new Promise((r) => setTimeout(r, 250));
    };
    try {
      assert.equal((await s.rpc('mixer.learn', { strip: 'bells', control: 'gain' })).error, undefined);
      await send('/1/fader1', [0.5]);
      // Learning does not move the control, so the controller is told where it really stands.
      assert.equal(got.length, 1);
      assert.equal(got[0].address, '/1/fader1');
      assert.equal(got[0].tags, ',f');
      const start = got[0].value;
      assert.ok(start > 0 && start < 1);

      // Its own moves are not echoed.
      got.length = 0;
      await send('/1/fader1', [1.0]);
      assert.equal(got.length, 0);

      // A move from elsewhere is.
      const g = await gain(s);
      assert.equal((await s.rpc('mixer.setControl', { strip: 'bells', control: 'gain', value: g.min })).error, undefined);
      await new Promise((r) => setTimeout(r, 250));
      assert.equal(got.length, 1);
      assert.equal(got[0].address, '/1/fader1');
      assert.ok(Math.abs(got[0].value) < 1e-6, `expected 0, got ${got[0].value}`);

      // Undo takes the control back to where it started (a controller's own moves are not undo steps),
      // and the controller hears that too.
      await s.rpc('project.undo', {});
      await new Promise((r) => setTimeout(r, 250));
      assert.ok(Math.abs(got.at(-1).value - start) < 1e-4, `expected ${start}, got ${got.at(-1).value}`);
    } finally {
      sock.close();
    }
  }));

test('a controller that listens on another port says so with /signalbox/reply', () =>
  withServer([], async (s) => {
    const out = createSocket('udp4');
    const listen = createSocket('udp4');
    await new Promise((r) => out.bind(0, '127.0.0.1', r));
    await new Promise((r) => listen.bind(0, '127.0.0.1', r));
    const atOut = [], atListen = [];
    out.on('message', (m) => atOut.push(oscFloat(m)));
    listen.on('message', (m) => atListen.push(oscFloat(m)));
    const send = async (address, args) => {
      await new Promise((r) => out.send(oscMessage(address, args), s.ports.oscPort, '127.0.0.1', r));
      await new Promise((r) => setTimeout(r, 250));
    };
    try {
      await send('/signalbox/reply', [listen.address().port]);
      assert.equal((await s.rpc('mixer.learn', { strip: 'bells', control: 'gain' })).error, undefined);
      await send('/1/fader1', [0.5]);
      assert.equal(atListen.length, 1);
      assert.equal(atListen[0].address, '/1/fader1');
      assert.equal(atOut.length, 0);

      // 0 goes back to answering the port it sends from.
      await send('/signalbox/reply', [0]);
      const g = await gain(s);
      assert.equal((await s.rpc('mixer.setControl', { strip: 'bells', control: 'gain', value: g.max })).error, undefined);
      await new Promise((r) => setTimeout(r, 250));
      assert.equal(atListen.length, 1);
      assert.equal(atOut.length, 1);
      assert.ok(Math.abs(atOut[0].value - 1) < 1e-4);
    } finally {
      out.close();
      listen.close();
    }
  }));
