// markers.fadeSection: a fade over a section as volume automation.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('the last section fades out and the first fades in', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16 });  // 0 to 8 s
    const intro = await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const outro = await ok(s, 'markers.add', { seconds: 6, name: 'Outro' });
    const gainLanes = async () => {
      const out = [];
      for (const g of (await ok(s, 'mixer.groups', {})).groups) {
        const lane = (await ok(s, 'mixer.strip', { strip: g.id })).automation.find((l) => l.target === 'gain');
        if (lane) out.push(lane.points);
      }
      return out;
    };

    const faded = await ok(s, 'markers.fadeSection', { id: outro.id });
    assert.ok(faded.strips >= 1);
    assert.equal(faded.marker.name, 'Outro');
    let lanes = await gainLanes();
    assert.equal(lanes.length, faded.strips);
    assert.equal(lanes[0].length, 2);
    assert.ok(lanes[0][0].value > 0);
    assert.equal(lanes[0][1].value, 0);
    assert.ok(lanes[0][0].curve < 0, 'the ramp is bent');

    await ok(s, 'markers.fadeSection', { id: intro.id, direction: 'in' });
    lanes = await gainLanes();
    assert.equal(lanes[0][0].value, 0);
    assert.equal(lanes[0].length, 3);  // silence, the level where the outro starts, silence at the end
    assert.ok(lanes[0][1].curve < 0, 'the fade out that follows keeps its bend');
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await gainLanes()).length, 0);

    assert.equal((await s.rpc('markers.fadeSection', { id: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.fadeSection', { id: outro.id, direction: 'sideways' })).error?.code, -32602);
  }));
