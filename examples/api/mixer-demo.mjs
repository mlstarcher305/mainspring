// The M8 mixing demo, all through the public API: two tracks, an echo bus
// fed by a send, a fade-in and a filter sweep as automation, then an export
// of the mix and stems. Run Mainspring (or mainspringd) first, then:
//   node examples/api/mixer-demo.mjs [export folder]
// SPDX-License-Identifier: MIT
import os from 'node:os';
import path from 'node:path';
import { connect } from '../../sdk/dist/index.js';

const folder = path.resolve(process.argv[2] ?? path.join(os.homedir(), 'Music', 'Mainspring mixer demo'));
const ms = await connect({ client: 'mixer demo' });
const hello = await ms.session.hello({ client: 'mixer demo' });
const step = (s) => console.log('\n- ' + s);

step('A fresh project with a bass line and chords on one clock at 100 BPM');
await ms.project.new();
for (const t of (await ms.tracks.list()).tracks) await ms.tracks.remove({ track: t.id });
const [clock] = (await ms.clocks.list()).clocks;
await ms.clocks.setTempo({ clock: clock.id, bpm: 100 });
const bass = await ms.tracks.add({ kind: 'midi', name: 'Bass', clock: clock.id });
const keys = await ms.tracks.add({ kind: 'midi', name: 'Keys', clock: clock.id });
const bassNotes = [];
const keyNotes = [];
for (let bar = 0; bar < 8; bar++) {
  const root = [36, 36, 41, 43][bar % 4];
  for (let q = 0; q < 4; q++) bassNotes.push({ start: bar * 4 + q, length: 0.45, pitch: root, velocity: 0.9 });
  for (const n of [0, 4, 7]) keyNotes.push({ start: bar * 4, length: 0.5, pitch: root + 24 + n, velocity: 0.7 });
  for (const n of [0, 4, 7]) keyNotes.push({ start: bar * 4 + 2.5, length: 0.5, pitch: root + 24 + n, velocity: 0.6 });
}
await ms.clips.addMidi({ track: bass.id, start: 0, length: 32, notes: bassNotes });
await ms.clips.addMidi({ track: keys.id, start: 0, length: 32, notes: keyNotes });

step('An echo bus; the keys send half their signal to it');
const echo = await ms.mixer.addBus({ name: 'Echo' });
if (hello.capabilities.includes('faust')) {
  const code = `import("stdfaust.lib");
time = hslider("time", 0.45, 0.05, 1, 0.01);
feedback = hslider("feedback", 0.45, 0, 0.9, 0.01);
echo = + ~ (de.delay(ma.SR, int(time * ma.SR)) : *(feedback));
process = echo, echo;`;
  const bus = await ms.mixer.setBusSlot({ bus: echo.id, slot: 0, kind: 'faust', name: 'echo', code });
  console.log('  bus effect:', bus.slots[0].loaded || bus.slots[0].error);
} else {
  console.log('  (this build has no Faust, so the bus is a plain bus)');
}
await ms.mixer.setSend({ track: keys.id, index: 0, bus: echo.id, level: 0.5 });
await ms.tracks.update({ track: bass.id, gain: 0.9, pan: -0.2 });
await ms.tracks.update({ track: keys.id, gain: 0.7, pan: 0.3 });

step('Automation: the keys fade in over 2 bars; the bass synth opens up over 8');
await ms.mixer.setAutomation({
  strip: keys.id, target: 'gain',
  points: [{ quarter: 0, value: 0 }, { quarter: 8, value: 0.7 }],
});
const params = await ms.mixer.parameters({ strip: bass.id, slot: 0 });
console.log('  bass synth parameters:', params.parameters.map((p) => `${p.id} ${p.min}..${p.max}`).join(', '));
await ms.mixer.setAutomation({
  strip: bass.id, target: 'param:0:tone',
  points: [{ quarter: 0, value: 0.03 }, { quarter: 32, value: 0.6 }],
});
// Echo time doubles for the last two bars, as a step.
if (hello.capabilities.includes('faust'))
  await ms.mixer.setAutomation({
    strip: echo.id, target: 'param:0:time',
    points: [{ quarter: 0, value: 0.45 }, { quarter: 24, value: 0.9, step: true }],
  });
console.log('  keys strip:', JSON.stringify((await ms.mixer.strip({ strip: keys.id })).automation));

step('Playing 8 bars (about 19 seconds). Press Ctrl-C to skip.');
ms.on('mixer.changed', (e) => console.log('  mixer.changed', e.strip));
await ms.transport.locate({ seconds: 0 });
await ms.transport.play();
await new Promise((r) => {
  const t = setTimeout(r, Number(process.env.DEMO_PLAY_MS ?? 19500));
  process.once('SIGINT', () => { clearTimeout(t); r(); });
});
await ms.transport.stop();

step(`Exporting the mix and stems as 24-bit WAV to ${folder}`);
ms.on('export.progress', (s) => process.stdout.write(`\r  ${Math.round(s.progress * 100)}%   `));
const done = new Promise((resolve) => ms.on('export.progress', (s) => { if (!s.running) resolve(s); }));
await ms.export.start({ folder, name: 'mixer-demo', format: 'wav24', stems: true, endSeconds: 20 });
const result = await done;
console.log(result.error ? `\n  failed: ${result.error}` : `\n  wrote:\n    ${result.files.join('\n    ')}`);
console.log('\nOpen the Mixer window in the app to see the strips, the send and the automation.');
ms.close();
