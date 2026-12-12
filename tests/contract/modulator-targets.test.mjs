// A modulator's own settings as targets (mod:ID:SETTING): strip controls and automation lanes over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test("a modulator's setting is pinned, set, automated, and goes with its modulator", () =>
  withServer([], async (s) => {
    await ok(s, 'mixer.addModulator', { strip: 'bells', type: 'lfo' });
    const pinned = await ok(s, 'mixer.pinControl', { strip: 'bells', control: { target: 'mod:m1:depth' } });
    let control = pinned.controls.find((c) => c.target === 'mod:m1:depth');
    assert.ok(control, 'the control is on the strip');
    assert.match(control.label, /^lfo 1: /);
    assert.equal(control.min, 0);
    assert.equal(control.max, 1);

    await ok(s, 'mixer.setControl', { strip: 'bells', control: 'mod:m1:depth', value: 0.25 });
    control = (await ok(s, 'mixer.controls', { strip: 'bells' })).controls.find((c) => c.target === 'mod:m1:depth');
    assert.equal(control.value, 0.25);

    const strip = await ok(s, 'mixer.setAutomation', {
      strip: 'bells',
      target: 'mod:m1:depth',
      points: [{ quarter: 0, value: 0 }, { quarter: 4, value: 1 }],
    });
    assert.ok(JSON.stringify(strip).includes('mod:m1:depth'));

    // No such setting, no such modulator, or a value outside the setting's range.
    assert.ok((await s.rpc('mixer.setAutomation', { strip: 'bells', target: 'mod:m1:wobble', points: [{ quarter: 0, value: 0 }] })).error);
    assert.ok((await s.rpc('mixer.setAutomation', { strip: 'bells', target: 'mod:m7:depth', points: [{ quarter: 0, value: 0 }] })).error);
    assert.ok((await s.rpc('mixer.setAutomation', { strip: 'bells', target: 'mod:m1:depth', points: [{ quarter: 0, value: 5 }] })).error);
    assert.ok((await s.rpc('mixer.pinControl', { strip: 'bells', control: { target: 'mod:m1:wobble' } })).error);

    await ok(s, 'mixer.removeModulator', { strip: 'bells', id: 'm1' });
    const after = await ok(s, 'mixer.strip', { strip: 'bells' });
    assert.ok(!JSON.stringify(after).includes('mod:m1:depth'), 'its lane is gone');
    const controls = (await ok(s, 'mixer.controls', { strip: 'bells' })).controls;
    assert.ok(!controls.some((c) => c.target === 'mod:m1:depth'), 'and its control');
  }));
