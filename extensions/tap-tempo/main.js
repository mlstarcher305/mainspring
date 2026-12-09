// Tap tempo: all the work happens in the panel (panel/index.html), which
// calls the API with the permissions of whoever opened it. This process only
// says where the panel is. A panel-only extension still needs an entry file.
// SPDX-License-Identifier: MIT
const url = (process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api').replace(/^ws/, 'http').replace(/\/api.*$/, '');
console.log(`Tap tempo panel: ${url}/extensions/${process.env.SIGNALBOX_EXTENSION_ID}/`);
// Stay alive so the extension shows as running.
setInterval(() => {}, 1 << 30);
process.on('SIGTERM', () => process.exit(0));
