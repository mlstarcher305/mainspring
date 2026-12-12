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
};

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
};

const USAGE = {
  program: 'Press play and open the log of this extension: it prints a line at every new bar. Change main.js to make it do something of your own.',
  driver: 'Add a track from the + menu and pick "Starter value", draw a curve in its lane and press play. The log shows each value when it is due. Change send() in main.js to talk to your device.',
  panel: 'Press Open panel for a page with a play button and the tempo. Change panel/index.html to make it your own.',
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
