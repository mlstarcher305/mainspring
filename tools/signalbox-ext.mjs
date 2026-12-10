#!/usr/bin/env node
// signalbox-ext: install and manage Signalbox extensions from a terminal.
// SPDX-License-Identifier: MIT
//
//   node signalbox-ext.mjs list
//   node signalbox-ext.mjs install ./extensions/step-sequencer
//   node signalbox-ext.mjs restart|enable|disable|uninstall org.signalbox.step-sequencer
//   node signalbox-ext.mjs logs [extension-id]        (last 20 lines, then follows until Ctrl-C)
//
// Talks to the Signalbox app (or signalboxd) on this computer, at
// ws://127.0.0.1:7400/api unless --url or SIGNALBOX_URL says otherwise.
import { existsSync } from 'node:fs';
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const candidates = ['../sdk/dist/index.js', './www/sdk/dist/index.js', './sdk/dist/index.js'];
const sdk = candidates.map((c) => new URL(c, import.meta.url)).find((u) => existsSync(fileURLToPath(u)));
if (!sdk) {
  console.error('Cannot find the Signalbox SDK (sdk/dist/index.js) next to this script.');
  process.exit(1);
}
const { connect } = await import(sdk.href);

const args = process.argv.slice(2);
let url;
const at = args.indexOf('--url');
if (at >= 0) [, url] = args.splice(at, 2);
const [command = 'help', target] = args;

function httpBase() {
  const u = new URL(url ?? process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api');
  return `http://${u.host}`;
}

function show(e) {
  const panel = e.panel ? `  panel: ${httpBase()}${e.panel}` : '';
  console.log(`${e.id} ${e.version}  ${e.state}${e.enabled ? '' : ' (disabled)'}  restarts: ${e.restarts}${panel}`);
  if (e.error) console.log(`  last error: ${e.error}`);
}

if (command === 'help' || command === '--help' || command === '-h') {
  console.log('usage: signalbox-ext list | install FOLDER | uninstall ID | restart ID | enable ID | disable ID | logs [ID]  [--url ws://host:port/api]');
  process.exit(0);
}

let ms;
try {
  ms = await connect({ url, client: 'signalbox-ext', reconnect: command === 'logs' });
} catch (e) {
  console.error(`${e.message}. Is Signalbox running?`);
  process.exit(1);
}
const need = () => {
  if (!target) {
    console.error(`${command} needs an extension ${command === 'install' ? 'folder' : 'id'}`);
    process.exit(2);
  }
  return target;
};

try {
  switch (command) {
    case 'list': {
      const { extensions } = await ms.extensions.list();
      if (!extensions.length) console.log('No extensions installed.');
      extensions.forEach(show);
      break;
    }
    case 'install':
      show(await ms.extensions.install({ path: resolve(need()) }));
      break;
    case 'uninstall':
      console.log(`Removed ${(await ms.extensions.uninstall({ extension: need() })).removed}`);
      break;
    case 'restart':
      show(await ms.extensions.restart({ extension: need() }));
      break;
    case 'enable':
    case 'disable':
      show(await ms.extensions.setEnabled({ extension: need(), enabled: command === 'enable' }));
      break;
    case 'logs': {
      // The last lines first, then everything new.
      const ids = target ? [target] : (await ms.extensions.list()).extensions.map((x) => x.id);
      for (const id of ids)
        for (const l of (await ms.extensions.logs({ extension: id, lines: 20 })).lines) console.log(`[${id}] ${l.stream}: ${l.line}`);
      ms.on('extensions.log', (e) => {
        if (!target || e.extension === target) console.log(`[${e.extension}] ${e.stream}: ${e.line}`);
      });
      ms.on('extensions.changed', (e) => {
        if (!target || e.id === target) console.log(`[${e.id}] is now ${e.state}${e.error ? ` (${e.error})` : ''}`);
      });
      console.log('Following extension output; Ctrl-C to stop.');
      await new Promise(() => {});
      break;
    }
    default:
      console.error(`Unknown command ${command}; try --help`);
      process.exit(2);
  }
} catch (e) {
  console.error(e.message);
  process.exitCode = 1;
}
ms.close();
