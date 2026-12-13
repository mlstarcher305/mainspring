// `signalbox ext new`: writes a starter extension folder that installs and
// runs as it is, with an AGENTS.md so a coding agent asked to "make it do X"
// knows the rules, the API reference and how to try its work.
// SPDX-License-Identifier: MIT
import { existsSync, mkdirSync, readdirSync, writeFileSync } from 'node:fs';
import { basename, join, resolve } from 'node:path';

export const KINDS = {
  program: 'edits the project or follows the clocks (writes clips, reacts to bars, bridges to another program)',
  driver: 'sends the values of signal tracks to a device or another program, on time',
  panel: 'a page with controls, opened in Signalbox or on a phone',
  effect: 'changes audio passing through a track or group (a Faust sound module with presets)',
  instrument: 'makes sound from notes (a Faust sound module with presets)',
};

// The kinds that are a sound module and no program: nothing to run, no permissions.
const SOUNDS = new Set(['effect', 'instrument']);

const ID_PATTERN = /^[a-z0-9-]+(\.[a-z0-9-]+)+$/;

/** "My Thing!" -> "my-thing" */
export function slug(text) {
  // Split on anything that is not a letter or digit and join what is left,
  // so there is never a dash at either end or two in a row.
  return text
    .toLowerCase()
    .split(/[^a-z0-9]/)
    .filter(Boolean)
    .join('-');
}

const titled = (s) => s.replace(/-/g, ' ').replace(/^./, (c) => c.toUpperCase());

/**
 * The files of a starter extension as { path: text }.
 * options: { kind, name, id, apiVersion }.
 */
export function starterFiles({ kind = 'program', name, id, apiVersion = '0.1.0' }) {
  if (!KINDS[kind]) throw new Error(`unknown kind "${kind}". Kinds: ${Object.keys(KINDS).join(', ')}`);
  if (!name) throw new Error('the extension needs a name');
  const short = slug(name);
  if (!short) throw new Error(`"${name}" has no letters or digits to make an id from`);
  id ??= `local.${short}`;
  if (id.length > 128 || !ID_PATTERN.test(id)) throw new Error(`"${id}" is not a valid id. Use a reverse-domain name such as org.example.${short}`);
  const [major, minor] = apiVersion.split('.');
  if (SOUNDS.has(kind)) {
    const ctx = { id, name, short, kind };
    const manifest = {
      id,
      name,
      version: '0.1.0',
      description: DESCRIPTION[kind],
      usage: USAGE[kind],
      licence: 'MIT',
      api: `^${major}.${minor}`,
      modules: [`modules/${short}.dsp`],
    };
    return {
      'signalbox-extension.json': JSON.stringify(manifest, null, 2) + '\n',
      [`modules/${short}.dsp`]: DSP[kind](ctx),
      [`modules/${short}.presets.json`]: JSON.stringify(PRESETS[kind], null, 2) + '\n',
      'README.md': soundReadme(ctx),
      'AGENTS.md': soundAgents(ctx),
    };
  }
  const manifest = {
    id,
    name,
    version: '0.1.0',
    description: DESCRIPTION[kind],
    usage: USAGE[kind],
    licence: 'MIT',
    api: `^${major}.${minor}`,
    entry: 'main.js',
    ...(kind === 'panel' ? { panel: 'panel' } : {}),
    permissions: PERMISSIONS[kind],
  };
  const ctx = { id, name, short, kind };
  const files = {
    'signalbox-extension.json': JSON.stringify(manifest, null, 2) + '\n',
    'main.js': MAIN[kind](ctx),
    'README.md': readme(ctx),
    'AGENTS.md': agents(ctx),
  };
  if (kind === 'panel') files['panel/index.html'] = panelHtml(ctx);
  if (kind === 'driver') files['config.json'] = JSON.stringify({ rateHz: 30 }, null, 2) + '\n';
  return files;
}

/** Writes the starter into `folder` (created; must be empty or absent). Returns { folder, id, files }. */
export function writeStarter(folder, options = {}) {
  const dir = resolve(folder);
  if (existsSync(dir) && readdirSync(dir).length) throw new Error(`${dir} is not empty. Pick a new folder.`);
  const name = options.name ?? titled(basename(dir));
  const files = starterFiles({ ...options, name });
  for (const [path, text] of Object.entries(files)) {
    const file = join(dir, path);
    mkdirSync(join(file, '..'), { recursive: true });
    writeFileSync(file, text);
  }
  return { folder: dir, id: JSON.parse(files['signalbox-extension.json']).id, kind: options.kind ?? 'program', files: Object.keys(files) };
}

const DESCRIPTION = {
  program: 'A starter program: says the tempo of each clock and counts bars while the transport plays.',
  driver: 'A starter output driver: prints the values of its signal tracks at the moment they are due.',
  panel: 'A starter panel: a page with a play button and the tempo of the first clock.',
  effect: 'A starter audio effect: a low-pass filter with drive, a slope to choose and a mix.',
  instrument: 'A starter instrument: a sawtooth synth with a filter that opens on each note.',
};

const USAGE = {
  program: 'Press play and open the log of this extension: it prints a line at every new bar. Change main.js to make it do something of your own.',
  driver: 'Add a track from the + menu and pick "Starter value", draw a curve in its lane and press play. The log shows each value when it is due. Change send() in main.js to talk to your device.',
  panel: 'Press Open panel for a page with a play button and the tempo. Change panel/index.html to make it your own.',
  effect: 'Open a track\'s devices, add an audio effect and pick it from the list (under EQ and filter). Its presets are in the Presets menu of its card. Edit the .dsp file in the modules folder to make it your own: the sound reloads when you save.',
  instrument: 'On a MIDI track, click the instrument button and pick it from the list. Its presets are in the Presets menu of its card. Edit the .dsp file in the modules folder to make it your own: the sound reloads when you save.',
};

const PERMISSIONS = { program: ['clocks'], driver: ['signals', 'tracks'], panel: [] };

const MAIN = {
  program: ({ name, short }) => `// ${name}: a program extension. It runs beside Signalbox and talks to it
// through the API. Programs edit the project and follow the clocks; they
// never process live notes or audio (see AGENTS.md).
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';

// Signalbox tells every extension where the SDK is, so no npm install is needed.
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
// Settings: config.json beside this file, read at start.
const config = { everyBars: 1, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const sb = await connect({ client: '${short}' });

// Every call needs its method group in "permissions" in signalbox-extension.json:
// clocks.list is in "clocks". A call outside them fails with error 1009.
const { clocks } = await sb.clocks.list();
for (const c of clocks) console.log(\`Clock \${c.id}: \${c.bpm} bpm\`);

// Events need no permission. clocks.tick arrives about 20 times a second while playing.
const lastBar = new Map();
sb.on('clocks.tick', ({ clocks }) => {
  for (const c of clocks) {
    if (lastBar.get(c.id) === c.bar) continue;
    lastBar.set(c.id, c.bar);
    if ((c.bar - 1) % config.everyBars === 0) console.log(\`Clock \${c.id}: bar \${c.bar}\`);
  }
});

process.on('SIGTERM', () => {
  sb.close();
  process.exit(0);
});
`,
  driver: ({ name, id, short }) => `// ${name}: an output driver. It registers an output port and a signal track
// type; Signalbox then sends it a frame for every moment, a little ahead of
// time, and this process sends each one when it is due.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync } from 'node:fs';

const PORT_ID = '${short}';
const TYPE_ID = '${id}/value';

const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const config = { rateHz: 30, latencyMs: 0, leadMs: 60, ...(existsSync('config.json') ? JSON.parse(readFileSync('config.json', 'utf8')) : {}) };
const sb = await connect({ client: '${short}' });

// Replace this with the code that talks to your device (a socket, a serial
// port, an HTTP call). frame.values holds one entry per curve lane:
// { address, value, ... }; frame.cues holds the cues since the last frame.
const last = new Map();
function send(frame) {
  for (const v of frame.values) {
    if (last.get(v.address) === v.value) continue;
    last.set(v.address, v.value);
    console.log(\`\${v.address} \${v.value.toFixed(3)}\`);
  }
  for (const c of frame.cues) console.log(\`\${c.address} cue \${c.name ?? ''}\`);
}

// frame.sendAtMs is when the device should receive it (latencyMs already taken off).
function schedule(frame) {
  const wait = frame.sendAtMs - Date.now();
  if (wait > 1) setTimeout(() => send(frame), wait);
  else send(frame);
}

async function register() {
  await sb.ports.register({ id: PORT_ID, name: '${name}', rateHz: config.rateHz, latencyMs: config.latencyMs, leadMs: config.leadMs });
  // The track type people pick in Add track > Signal track. "address" is what
  // send() gets for the lane; people can rename it per track.
  await sb.signals.registerType({
    id: TYPE_ID,
    name: 'Starter value',
    port: PORT_ID,
    loop: 0,
    lanes: [{ id: 'value', name: 'Value', kind: 'curve', min: 0, max: 1, default: 0, address: 'value' }],
  });
  console.log(\`Port "\${PORT_ID}" at \${config.rateHz} Hz is ready.\`);
}

sb.on('ports.frame', (f) => {
  if (f.port === PORT_ID) schedule(f);
});
// After Signalbox restarts, the port has to be registered again.
sb.onState?.((s) => {
  if (s === 'open') register().catch((e) => console.error('Could not register again:', e.message));
});
await register();

process.on('SIGTERM', () => {
  sb.close();
  process.exit(0);
});
`,
  panel: ({ name }) => `// ${name}: all the work happens in the panel (panel/index.html), which calls
// the API with the permissions of whoever opened it. This process only says
// where the panel is. A panel-only extension still needs an entry file.
// SPDX-License-Identifier: MIT
const url = (process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api').replace(/^ws/, 'http').replace(/\\/api.*$/, '');
console.log(\`Panel: \${url}/extensions/\${process.env.SIGNALBOX_EXTENSION_ID}/\`);
// Stay alive so the extension shows as running.
setInterval(() => {}, 1 << 30);
process.on('SIGTERM', () => process.exit(0));
`,
};

const panelHtml = ({ name }) => `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>${name} · Signalbox</title>
<style>
  :root { --bg:#141311; --card:#1d1c19; --line:#2e2c27; --fg:#efe9df; --muted:#9a938a; --accent:#e58a55; }
  * { box-sizing:border-box; }
  body { margin:0; min-height:100vh; display:flex; flex-direction:column; gap:16px; padding:20px; background:var(--bg); color:var(--fg);
         font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif; }
  h1 { font-size:18px; margin:0; }
  button { font:600 18px/1 inherit; color:var(--fg); background:var(--card); border:1px solid var(--line); border-radius:16px; padding:18px; }
  button.on { background:var(--accent); color:#1b0f07; }
  #tempo { font:700 48px/1 ui-monospace,Menlo,monospace; }
  .error { color:#ff8f7a; }
</style>
</head>
<body>
<h1>${name}</h1>
<div id="tempo">–</div>
<button id="play">Play</button>
<p id="note" class="error"></p>
<script type="module">
  // Signalbox serves the SDK to panels at /sdk/index.js.
  import { connect } from '/sdk/index.js';

  const tempo = document.getElementById('tempo');
  const play = document.getElementById('play');
  const note = document.getElementById('note');
  try {
    const sb = await connect({ client: ${JSON.stringify(name)} });
    const show = ({ playing }) => {
      play.classList.toggle('on', playing);
      play.textContent = playing ? 'Stop' : 'Play';
    };
    const showTempo = async () => {
      const { clocks } = await sb.clocks.list();
      tempo.textContent = clocks.length ? clocks[0].bpm.toFixed(1) + ' bpm' : '–';
    };
    show(await sb.transport.get());
    await showTempo();
    sb.on('transport.changed', show);
    sb.on('clocks.changed', showTempo);
    play.onclick = async () => {
      const { playing } = await sb.transport.get();
      await (playing ? sb.transport.stop() : sb.transport.play());
    };
  } catch (err) {
    note.textContent = err.message;
  }
</script>
</body>
</html>
`;

const DSP = {
  effect: ({ name }) => `// ${name}: an audio effect for Signalbox, written in Faust.
// SPDX-License-Identifier: MIT
//
// A low-pass filter with some drive in front of it. Everything a Signalbox
// effect usually has is here once: a name, a kind and a sentence for the
// Library, knobs with units, a drop-down, and a mix. Change it into your own.

declare name "${name}";
// Which submenu of the effect menus it goes in, and what the Library shows
// beside its name. The bundled effects use Dynamics, EQ and filter,
// Distortion, Delay and reverb, Modulation, Pitch and voice, Performance and
// Utility.
declare category "EQ and filter";
// One sentence saying what it is: the Library shows it as a tip and its
// search looks in it.
declare description "A low-pass filter with drive: darker and thicker";

import("stdfaust.lib");

// Moves a knob to a new value over about t seconds so changes never click,
// but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// [1], [2]... set the order of the knobs. [unit:Hz] shows the unit, and
// [scale:log] gives low values as much room on the knob as high ones.
cutoff = hslider("[1]cutoff [unit:Hz] [scale:log]", 2000, 40, 18000, 1) : glide(0.03);
drive  = hslider("[2]drive", 0.2, 0, 1, 0.01) : glide(0.03);
// A choice with names becomes a drop-down. Name every whole number from 0 to the top.
slope  = nentry("[3]slope [style:menu{'Gentle':0;'Steep':1}]", 0, 0, 1, 1);
mix    = hslider("[4]mix", 1, 0, 1, 0.01) : glide(0.02);

// Drive into a soft ceiling, scaled so a full-scale sound still peaks at full scale.
pushed(x) = ma.tanh(x * k) / ma.tanh(k) with { k = 1 + drive * 6; };
low = min(cutoff, ma.SR * 0.45);
// Both slopes run; the drop-down picks one.
filtered = _ <: fi.lowpass(2, low), fi.lowpass(4, low) : select2(slope);

side(x) = x * (1 - mix) + (x : pushed : filtered) * mix;

// Two inputs and two outputs: left and right.
process = side, side;
`,
  instrument: ({ name }) => `// ${name}: an instrument for Signalbox, written in Faust.
// SPDX-License-Identifier: MIT
//
// A sawtooth synth whose filter opens at the start of each note. Everything
// a Signalbox instrument usually has is here once: the three controls each
// note sets, an envelope, knobs with units, a drop-down, and a volume. Change
// it into your own.

declare name "${name}";
// What the Library shows beside its name. The bundled instruments use
// Synth, Keys, Bass, Pad, Percussion and Sampler.
declare category "Synth";
// One sentence saying what it is: the Library shows it as a tip and its
// search looks in it.
declare description "A sawtooth synth with a filter that opens on each note";
// This is what makes it an instrument: up to 8 notes, one copy of process each.
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// Pressing harder on a key that is held (on a keyboard that sends it) opens that note's filter.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;

// A choice with names becomes a drop-down.
wave    = nentry("[1]wave [style:menu{'Sawtooth':0;'Square':1}]", 0, 0, 1, 1);
cutoff  = hslider("[2]cutoff [unit:Hz] [scale:log]", 900, 60, 12000, 1) : glide(0.03);
sweep   = hslider("[3]sweep [unit:oct]", 2.5, 0, 6, 0.01);
attack  = hslider("[4]attack [unit:s]", 0.005, 0.001, 4, 0.001);
decay   = hslider("[5]decay [unit:s]", 0.4, 0.01, 8, 0.01);
sustain = hslider("[6]sustain", 0.6, 0, 1, 0.01);
release = hslider("[7]release [unit:s]", 0.3, 0.01, 8, 0.01);
volume  = hslider("[8]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = min(freq, ma.SR * 0.45);
tone = os.sawtooth(f), os.square(f) * 0.7 : select2(wave);
// The filter starts sweep octaves above the cutoff and comes down as the note decays.
open = cutoff * pow(2, sweep * (en.adsre(0.001, decay, 0, decay, gate) + pressure)) : min(ma.SR * 0.45);

// One note. A harder hit (gain, from velocity) is louder.
process = tone : fi.resonlp(open, 1.2, 1) : *(en.adsre(attack, decay, sustain, release, gate)) : *(0.3 * (0.4 + 0.6 * gain));

// Runs once after all notes are mixed: the volume, a soft ceiling so big
// chords never hard-clip, and the same sound on both sides.
effect = *(volume) : ma.tanh <: _, _;
`,
};

// Presets come with the module: NAME.presets.json beside NAME.dsp. A preset
// sets the knobs it names and leaves every other one where the module starts.
const PRESETS = {
  effect: {
    format: 'signalbox-presets',
    presets: [
      { name: 'Darker', values: {} },
      { name: 'Muffled, next door', values: { cutoff: 400, slope: 1, drive: 0 } },
      { name: 'Thick', values: { cutoff: 3500, drive: 0.8 } },
      { name: 'Half and half', values: { cutoff: 800, slope: 1, mix: 0.5 } },
    ],
  },
  instrument: {
    format: 'signalbox-presets',
    presets: [
      { name: 'Pluck', values: {} },
      { name: 'Soft pad', values: { cutoff: 700, sweep: 1, attack: 0.8, decay: 2, sustain: 0.8, release: 1.5 } },
      { name: 'Hollow bass', values: { wave: 1, cutoff: 300, sweep: 3, decay: 0.25, sustain: 0.3, release: 0.1 } },
      { name: 'Bright lead', values: { cutoff: 4000, sweep: 1.5, sustain: 0.9, release: 0.2 } },
    ],
  },
};

const soundReadme = ({ name, id, kind, short }) => `# ${name}

A Signalbox extension that brings one sound: ${kind === 'effect' ? 'an audio effect' : 'an instrument'} written in Faust.

## Try it

\`\`\`sh
signalbox extensions install "$(pwd)"     # once; Signalbox uses the files in this folder
signalbox library list --human            # it is listed with the other sounds
\`\`\`

${kind === 'effect' ? 'Then add it to a track: open the track\'s devices, add an audio effect and pick it under EQ and filter.' : 'Then pick it as the instrument of a MIDI track.'}
Save \`modules/${short}.dsp\` and the sound reloads while it plays. If it no longer compiles, the slot
says what is wrong.

It is also listed in Settings > Extensions, where it can be turned off and removed.

## Files

- \`signalbox-extension.json\`: the manifest (name, version, the modules it brings). The id is \`${id}\`.
- \`modules/${short}.dsp\`: the sound.
- \`modules/${short}.presets.json\`: the presets that come with it.
- \`AGENTS.md\`: notes for coding agents working in this folder.
`;

const soundAgents = ({ name, id, kind, short }) => `# Working on ${name}

This folder is a Signalbox extension that brings one sound, **${kind === 'effect' ? 'an audio effect' : 'an instrument'}**: it ${KINDS[kind]}.
Signalbox is a desktop app for things in time (audio, MIDI, lights, machines). Sounds run inside its engine,
one copy per slot they are loaded in. This file is for coding agents asked to change this sound.

## What a sound module is

- \`modules/${short}.dsp\` is a [Faust](https://faustdoc.grame.fr/) program. Signalbox compiles it when it loads
  and again each time the file is saved.
- ${kind === 'effect' ? 'An effect has two inputs and two outputs (left and right). It must pass sound through with no added delay unless it says so with `declare latency_samples "N";`.' : 'An instrument has no audio inputs. `declare options "[midi:on][nvoices:8]";` makes it one; `process` is one note and is copied per note; `effect` runs once on the mix of all notes. Keep the controls named `freq`, `gain` and `gate`: Signalbox sets them for each note.'}
- Every \`hslider\`, \`nentry\` and \`checkbox\` becomes a knob or a drop-down on the device card, can be
  automated and is saved with the project by its name. Renaming a control breaks projects and presets that
  use it; add new ones instead.
- There is no \`main.js\` and nothing to permit: a sound cannot call the API. If the person asks for
  something that edits the project or follows the transport, that is a program extension, a different kind
  of thing (\`signalbox ext new --kind program\`).

## Rules that save time

- Faust keeps some plain words for itself. \`floor\`, \`round\`, \`where\`, \`with\`, \`letrec\`, \`case\`,
  \`route\` and the names of the maths functions cannot be names of your own.
- A knob that changes a gain or a filter needs \`: glide(t)\` (defined at the top of the file) or it clicks
  when moved.
- \`[unit:Hz]\`, \`[unit:ms]\`, \`[unit:s]\`, \`[unit:dB]\` in a label show the unit; \`[scale:log]\` gives a
  frequency or a time a usable knob. \`[1]\`, \`[2]\`... in front of the name set the order.
- A choice needs names for every whole number from 0 to its top:
  \`nentry("mode [style:menu{'A':0;'B':1}]", 0, 0, 1, 1)\`.
- The track's own clock is there for the asking: a control tagged \`[signalbox:bpm]\` (tempo),
  \`[signalbox:beat]\` (position in quarter notes), \`[signalbox:barbeat]\` or \`[signalbox:playing]\`, with
  \`[hidden:1]\` so it is not a knob. Signalbox sets it before every block.
- Keep the output under full scale at every setting: end with a soft ceiling (\`ma.tanh\`) if levels can add up.
- \`ba.if\` computes both of its sides all the time. It does not save work.
- Presets are in \`modules/${short}.presets.json\`: each names some controls and their values; controls it
  does not name go back to where the module starts. Keep them true when controls change. A preset's name
  may not contain \`: / \\\\ * ? " < > |\`.
- Text shown to people is \`declare name\`, \`declare description\` (one sentence, found by the Library's
  search) and \`declare category\` in the .dsp, and "description" and "usage" in the manifest. Keep them true.

## Trying a change

\`\`\`sh
signalbox extensions install "$(pwd)"   # the first time
signalbox library list --human          # the module, its kind and whether it is on
signalbox commands                      # every API method with its parameters, as JSON
\`\`\`

To hear it or check it without the app, \`signalbox daemon\` runs the engine headless. Load the sound into a
slot of a track (\`signalbox slots set --help\`), read its controls back with \`signalbox mixer parameters\`
(a module that failed to compile has none, and the slot says why) and its presets with
\`signalbox mixer presets\`. \`signalbox render\` writes what a project plays to a WAV file.

Bump "version" in the manifest when the sound changes.
`;

const readme = ({ name, id, kind }) => `# ${name}

A Signalbox extension (${kind}: ${KINDS[kind]}).

## Try it

\`\`\`sh
signalbox extensions install "$(pwd)"     # once; Signalbox runs it from this folder
signalbox ext logs ${id} --human          # what it prints
\`\`\`

Signalbox restarts the extension by itself when a file in this folder changes.

It is also listed in Settings > Extensions, where it can be stopped, started and removed.

## Files

- \`signalbox-extension.json\`: the manifest (name, version, permissions).
- \`main.js\`: the process Signalbox starts.
${kind === 'panel' ? '- `panel/index.html`: the page behind Open panel.\n' : ''}${kind === 'driver' ? '- `config.json`: settings read at start.\n' : ''}- \`AGENTS.md\`: notes for coding agents working in this folder.
`;

const agents = ({ name, id, kind }) => `# Working on ${name}

This folder is a Signalbox extension of the kind **${kind}**: it ${KINDS[kind]}.
Signalbox is a desktop app for things in time (audio, MIDI, lights, machines) with a public API.
This file is for coding agents asked to change this extension.

## What an extension may do

- It is a separate process that talks to Signalbox through the API (JSON-RPC over WebSocket). Use the SDK:
  \`const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk')\`.
- It may edit the project (tracks, clips, notes, mixer, signals), follow clocks and the transport through
  events, register output ports and signal track types, and show a panel (a web page).
- It must not sit in the live note or audio path. Something that makes sound, changes audio passing
  through or changes notes as they are played is an instrument, an audio effect or a MIDI effect: a Faust
  or WebAssembly module, which is a different kind of thing. Say so to the person instead of faking it here
  with timers.
- Every method group it calls, reading included, must be listed in "permissions" in
  \`signalbox-extension.json\`. A call outside them fails with error 1009; listening to events needs none. Ask for the fewest that work.
  Adding one later needs the person's yes (Settings > Extensions > Allow, or \`signalbox extensions grant ${id}\`);
  until then the extension runs without it, so tell the person when you add one.
- Text shown to people goes in "description" (one line) and "usage" (how to use it, up to 2000
  characters) in the manifest. Keep both true when behaviour changes.

## Finding out what the API can do

\`\`\`sh
signalbox commands                  # every method with its parameters, as JSON
signalbox <namespace> --help        # the methods of one group, e.g. signalbox clips --help
signalbox <namespace> <verb> --help # one method, with an example
signalbox schema                    # the whole API schema (OpenRPC), including events and error codes
\`\`\`

Each method \`group.verb\` is \`sb.group.verb(params)\` in the SDK and \`signalbox group verb\` on the
command line, so anything can be tried by hand before it is written into code. Events are
\`sb.on('name', handler)\`; \`signalbox watch <event>\` prints them.

## Trying a change

\`\`\`sh
signalbox extensions install "$(pwd)"   # the first time
signalbox ext logs ${id} --human --seconds 5
signalbox extensions list --human       # state "running", or the error that stopped it
\`\`\`

Signalbox restarts the extension when a file in this folder changes; \`signalbox extensions restart ${id}\`
does it by hand.

Without the app, \`signalbox daemon\` runs the engine headless on the same port. Check the result of an
edit with the API too (for example \`signalbox tracks list\`), not only the log.

## Habits that keep extensions pleasant

- Keep what the extension computes in a module with no API calls, so it can be tested with \`node --test\`.
- Read settings from \`config.json\` beside \`main.js\`, with defaults for everything.
- Never edit the project on every tick; edit when something changes.
- Exit on SIGTERM. Print short, plain lines; they are what people see in the log.
- Bump "version" in the manifest when behaviour changes.
`;
