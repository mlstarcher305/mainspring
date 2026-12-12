// Linked audio clips over the API: clips of one file share gain and envelope.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { withDaemon } from '../harness/daemon.mjs';
import { connect } from '../../sdk/dist/index.js';

function wav(seconds, rate = 8000) {
  const frames = Math.round(seconds * rate);
  const b = Buffer.alloc(44 + frames * 2);
  b.write('RIFF', 0, 'latin1');
  b.writeUInt32LE(36 + frames * 2, 4);
  b.write('WAVEfmt ', 8, 'latin1');
  b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20);
  b.writeUInt16LE(1, 22);
  b.writeUInt32LE(rate, 24);
  b.writeUInt32LE(rate * 2, 28);
  b.writeUInt16LE(2, 32);
  b.writeUInt16LE(16, 34);
  b.write('data', 36, 'latin1');
  b.writeUInt32LE(frames * 2, 40);
  for (let i = 0; i < frames; ++i) b.writeInt16LE(Math.round(Math.sin((i * 2 * Math.PI * 220) / rate) * 12000), 44 + i * 2);
  return b;
}

test('audio clips of one file link and share gain and envelope; other files and MIDI clips are refused', () =>
  withDaemon(async ({ url, tmp }) => {
    const sb = await connect({ url, client: 'linked audio test' });
    try {
      const loop = join(tmp, 'loop.wav');
      const other = join(tmp, 'other.wav');
      writeFileSync(loop, wav(1));
      writeFileSync(other, wav(0.5));
      const track = (await sb.tracks.add({ kind: 'audio', name: 'Loops' })).id;
      const a = (await sb.clips.addAudio({ track, file: loop, start: 0 })).id;
      const b = (await sb.clips.addAudio({ track, file: loop, start: 8 })).id;
      const c = (await sb.clips.addAudio({ track, file: other, start: 16 })).id;
      const keys = (await sb.tracks.add({ kind: 'midi', name: 'Keys' })).id;
      const m = (await sb.clips.addMidi({ track: keys, start: 0, length: 4 })).id;

      await assert.rejects(sb.clips.link({ clips: [{ track, clip: a }, { track, clip: c }] }), /same file/);
      await assert.rejects(sb.clips.link({ clips: [{ track, clip: a }, { track: keys, clip: m }] }), /not both/);

      await sb.clips.setGain({ track, clip: a, gain: 0.5 });
      const linked = await sb.clips.link({ clips: [{ track, clip: a }, { track, clip: b }] });
      assert.ok(linked.link);
      const clip = async (id) => (await sb.tracks.get({ track })).clips.find((x) => x.id === id);
      assert.equal((await clip(b)).gain, 0.5);
      assert.equal((await clip(b)).link, linked.link);

      await sb.clips.setEnvelope({ track, clip: b, envelope: [{ at: 0, gain: 1 }, { at: 0.5, gain: 0.25 }] });
      assert.deepEqual((await clip(a)).envelope, (await clip(b)).envelope);
      assert.equal((await clip(a)).envelope.length, 2);
      assert.equal((await clip(c)).envelope, undefined);

      await sb.clips.setFades({ track, clip: a, fadeIn: 0.1, fadeOut: 0 });
      assert.equal((await clip(b)).fadeIn ?? 0, 0, 'fades stay each clip\'s own');

      await sb.clips.unlink({ clips: [{ track, clip: b }] });
      assert.equal((await clip(a)).link, undefined);
      await sb.clips.setGain({ track, clip: a, gain: 1 });
      assert.equal((await clip(b)).gain, 0.5);
    } finally {
      sb.close();
    }
  }, { scene: '-' }));
