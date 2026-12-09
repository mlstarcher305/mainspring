#!/usr/bin/env node
// Signalbox MCP server over stdio.
//   signalbox-mcp [--url ws://127.0.0.1:7400/api] [--token TOKEN]
// SPDX-License-Identifier: MIT
import { parseArgs } from 'node:util';
import { serveStdio } from '@modelcontextprotocol/server/stdio';
import { createServer, SignalboxLink, VERSION, API_VERSION } from '../src/server.js';

const { values } = parseArgs({
  options: {
    url: { type: 'string' },
    token: { type: 'string' },
    help: { type: 'boolean', short: 'h' },
    version: { type: 'boolean' },
  },
});

if (values.help) {
  console.log(`signalbox-mcp ${VERSION} (Signalbox API ${API_VERSION})

Runs an MCP server on stdio that drives Signalbox on this computer.

  --url URL      Signalbox's API (default $SIGNALBOX_URL or ws://127.0.0.1:7400/api)
  --token TOKEN  Pairing token, only needed for a Signalbox on another computer
                 (default $SIGNALBOX_TOKEN)

Add it to Claude Code with:
  claude mcp add signalbox -- node /path/to/signalbox/mcp/bin/signalbox-mcp.js`);
  process.exit(0);
}
if (values.version) {
  console.log(VERSION);
  process.exit(0);
}

const link = new SignalboxLink({ url: values.url, token: values.token });
serveStdio(() => createServer(link), { onerror: (e) => console.error('signalbox-mcp:', e.message) });
process.stdin.on('end', () => {
  link.close();
  process.exit(0);
});
