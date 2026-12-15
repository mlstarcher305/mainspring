// Signalbox MCP server: lets an AI agent (Claude Code, Claude Desktop, or any
// MCP client) drive Signalbox through the public API.
// SPDX-License-Identifier: MIT
//
// The tools come from api/signalbox.openrpc.json (see tools.generated.js), so
// they stay in step with the API. Besides one tool per API method there are
// three of our own: events_wait (collect events for a while), docs_read
// (the guides and reference, for agents that do not read MCP resources) and
// extending_guide (which kind of thing to build, read before building).

import { readFileSync, readdirSync, existsSync } from 'node:fs';
import { dirname, join, basename } from 'node:path';
import { fileURLToPath } from 'node:url';
import { McpServer, fromJsonSchema } from '@modelcontextprotocol/server';
import { Connection, SignalboxError } from '@signalbox/sdk';
import { tools, events, API_VERSION } from './tools.generated.js';

export { tools, events, API_VERSION };

const here = dirname(fileURLToPath(import.meta.url));
export const VERSION = JSON.parse(readFileSync(join(here, '..', 'package.json'), 'utf8')).version;

// The decision an agent must make before building, short enough to sit in
// the server instructions and a tool description. docs/EXTENDING.md is the
// full version.
export const KINDS_IN_BRIEF =
  'Ask in this order and stop at the first yes: makes sound from notes = an instrument (a Faust or WebAssembly module for slot 0, slots_set); ' +
  'changes audio passing through = an audio effect (a module for an insert slot, slots_set); ' +
  'changes notes before the instrument = a MIDI effect (a module for the MIDI-effect chain, midifx_add); ' +
  'a kit, rack, preset or samples = content, no code; ' +
  'sends timed values to a device = an output driver extension (ports_register); ' +
  'a ready-made signal track for a device = a signal track type (signals_registerType); ' +
  'edits the project, follows clocks or bridges to another program = a program extension; ' +
  'something to look at or click = a view (an extension panel); colours or panel positions = a theme or layout; ' +
  'a one-off job = a script of API calls, nothing installed. ' +
  'A track kind (kinds_register, a signalbox-kind.json package) is ONLY for a new sort of content to hold on a timeline or a new way to edit it. ' +
  'A sound is never a track kind: tape is an audio effect and a drum machine is an instrument, and both load on any track. ' +
  'Signalbox refuses a kind that is an audio, MIDI, trigger or signal track with something loaded.';

const INSTRUCTIONS = `Signalbox is a desktop audio workstation built around multiple independent clocks.
These tools call its public API on this computer (ws://127.0.0.1:7400/api by default).
Start with session_hello and project_describe to see what is loaded (project_describe says it in a few lines: clocks, tracks with their instruments, sections, length). After a round of edits, project_review lists what stands out (a silent part, a missing key, notes outside the key) with the tool that usually deals with each. Positions of clips and notes are in quarter notes on the track's own clock.
Before you build anything that adds to Signalbox, call extending_guide (or docs_read({page: "EXTENDING"})) and pick the kind of thing it is. ${KINDS_IN_BRIEF}
For programs, views and drivers, docs_read({page: "EXTENSIONS"}) explains how, and docs_read({page: "guides/README"}) lists tutorials.`;

/** Finds the docs folder: $SIGNALBOX_DOCS, then the repository's docs/ beside this package. */
export function docsDir() {
  const candidates = [process.env.SIGNALBOX_DOCS, join(here, '..', '..', 'docs'), join(here, '..', 'docs')].filter(Boolean);
  return candidates.find((d) => existsSync(join(d, 'EXTENSIONS.md')));
}

/** The documentation pages an agent can read: name (path without .md) to file. */
export function docPages(dir = docsDir()) {
  const pages = new Map();
  if (!dir) return pages;
  const add = (sub) => {
    const folder = join(dir, sub);
    if (!existsSync(folder)) return;
    for (const f of readdirSync(folder).sort()) {
      if (!f.endsWith('.md')) continue;
      const name = (sub ? sub + '/' : '') + basename(f, '.md');
      pages.set(name, join(folder, f));
    }
  };
  add('');
  add('guides');
  add('api');
  return pages;
}

function describeError(err) {
  if (err instanceof SignalboxError) {
    const data = err.data === undefined ? '' : ` ${JSON.stringify(err.data)}`;
    return `Signalbox error ${err.code}: ${err.message}${data}`;
  }
  return String(err?.message ?? err);
}

function textResult(value) {
  return { content: [{ type: 'text', text: typeof value === 'string' ? value : JSON.stringify(value) }] };
}

function errorResult(text) {
  return { content: [{ type: 'text', text }], isError: true };
}

/**
 * Holds one connection to Signalbox, opened on first use and reopened after
 * it drops, so the MCP server can start before Signalbox does.
 */
export class SignalboxLink {
  constructor({ url, token, timeoutMs } = {}) {
    this.options = { url, token, timeoutMs, client: 'signalbox-mcp' };
    this.connection = null;
  }
  get url() {
    return this.options.url ?? process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api';
  }
  async ready() {
    if (this.connection?.state === 'open') return this.connection;
    if (!this.connection) this.connection = new Connection(this.options);
    try {
      await this.connection.open();
    } catch {
      throw new Error(
        `Signalbox is not reachable at ${this.url}. Start the Signalbox app (or the headless build/tools/signalboxd), ` +
          'or point this server elsewhere with --url / SIGNALBOX_URL.',
      );
    }
    await this.connection.call('session.hello', { client: 'signalbox-mcp' });
    return this.connection;
  }
  async call(method, params) {
    const c = await this.ready();
    return c.call(method, params);
  }
  close() {
    this.connection?.close();
  }
}

/**
 * Collects events for up to `seconds`, or until `max` have arrived.
 * Subscribes for the duration of the call only.
 */
export async function waitForEvents(link, { events: names, seconds = 2, max = 20 }) {
  const c = await link.ready();
  const got = [];
  const offs = [];
  await new Promise((resolve) => {
    const timer = setTimeout(resolve, seconds * 1000);
    for (const name of names) {
      offs.push(
        c.on(name, (params) => {
          if (got.length >= max) return;
          got.push({ event: name, params });
          if (got.length >= max) {
            clearTimeout(timer);
            resolve();
          }
        }),
      );
    }
  });
  for (const off of offs) off();
  return { events: got, complete: got.length >= max };
}

/** Builds an McpServer with every tool registered. One per MCP connection. */
export function createServer(link, { docs = docsDir() } = {}) {
  const server = new McpServer(
    { name: 'signalbox', title: 'Signalbox', version: VERSION },
    { capabilities: { tools: {}, resources: {}, prompts: {} }, instructions: INSTRUCTIONS },
  );

  for (const t of tools) {
    server.registerTool(
      t.name,
      { description: t.description, inputSchema: fromJsonSchema(t.inputSchema), annotations: t.annotations, _meta: { 'signalbox/method': t.method } },
      async (args) => {
        try {
          return textResult(await link.call(t.method, args ?? {}));
        } catch (err) {
          return errorResult(describeError(err));
        }
      },
    );
  }

  server.registerTool(
    'events_wait',
    {
      description:
        'Listens for Signalbox events for a while and returns what arrived. Use it to see what happens after a call ' +
        '(for example transport_play then events_wait for clocks.tick) or to watch what a person does in the app. ' +
        'Events: ' + events.map((e) => `${e.name} (${e.summary})`).join(' '),
      inputSchema: fromJsonSchema({
        type: 'object',
        properties: {
          events: { type: 'array', items: { type: 'string', enum: events.map((e) => e.name) }, minItems: 1, description: 'Event names to listen for.' },
          seconds: { type: 'number', exclusiveMinimum: 0, maximum: 60, description: 'How long to listen. Default 2.' },
          max: { type: 'integer', minimum: 1, maximum: 500, description: 'Stop after this many events. Default 20.' },
        },
        required: ['events'],
        additionalProperties: false,
      }),
      annotations: { readOnlyHint: true, openWorldHint: false },
    },
    async (args) => {
      try {
        return textResult(await waitForEvents(link, args));
      } catch (err) {
        return errorResult(describeError(err));
      }
    },
  );

  const pages = docPages(docs);
  const pageNames = [...pages.keys()];
  server.registerTool(
    'extending_guide',
    {
      description:
        'Call this BEFORE building anything that adds to Signalbox (an instrument, effect, MIDI effect, extension, track kind, view, theme, driver). ' +
        'Returns the decision guide that says which kind of thing an idea is, with worked examples and the mistakes to avoid. ' +
        KINDS_IN_BRIEF,
      inputSchema: fromJsonSchema({ type: 'object', properties: {}, additionalProperties: false }),
      annotations: { readOnlyHint: true, openWorldHint: false },
    },
    async () => textResult(pages.has('EXTENDING') ? readFileSync(pages.get('EXTENDING'), 'utf8') : KINDS_IN_BRIEF),
  );
  if (pageNames.length) {
    server.registerTool(
      'docs_read',
      {
        description:
          'Reads a page of the Signalbox documentation (Markdown). Pages: ' + pageNames.join(', ') +
          '. Start with EXTENDING to pick which kind of thing to build, then guides/README for tutorials, EXTENSIONS for writing extensions, api/reference for every method.',
        inputSchema: fromJsonSchema({
          type: 'object',
          properties: { page: { type: 'string', enum: pageNames, description: 'The page to read.' } },
          required: ['page'],
          additionalProperties: false,
        }),
        annotations: { readOnlyHint: true, openWorldHint: false },
      },
      async ({ page }) => textResult(readFileSync(pages.get(page), 'utf8')),
    );
    for (const [name, file] of pages) {
      server.registerResource(
        name,
        `signalbox://docs/${name}.md`,
        { title: `Signalbox docs: ${name}`, mimeType: 'text/markdown' },
        async (uri) => ({ contents: [{ uri: uri.href, mimeType: 'text/markdown', text: readFileSync(file, 'utf8') }] }),
      );
    }
  }

  server.registerPrompt(
    'new_extension',
    {
      title: 'Add something to Signalbox',
      description: 'Starts an agent on adding to Signalbox from a plain description: it first works out which kind of thing the idea is.',
      argsSchema: fromJsonSchema({
        type: 'object',
        properties: { idea: { type: 'string', description: 'What it should do.' } },
        required: ['idea'],
      }),
    },
    ({ idea }) => ({
      messages: [
        {
          role: 'user',
          content: {
            type: 'text',
            text:
              `Add this to Signalbox: ${idea}\n\n` +
              'First decide which kind of thing it is. Call extending_guide and find the idea in its table. ' + KINDS_IN_BRIEF + '\n\n' +
              'Tell me the kind you chose and why in one line before you write anything. Then read that kind\'s page with docs_read ' +
              '(faust-modules or WASM for instruments and effects, MIDI-EFFECTS for MIDI effects, EXTENSIONS and guides/build-an-extension for programs, views and drivers, ' +
              'SIGNALS for output drivers, TRACK-KINDS only if it really is a track kind) and copy the nearest example. ' +
              'For a module: write the .dsp or .wasm file into the modules folder library_list reports, load it with slots_set or midifx_add and check slot.changed with events_wait. ' +
              'For an extension: write a folder with signalbox-extension.json and main.js, ask only for the permissions it uses, keep pure logic in its own module ' +
              'with a test, install it with extensions_install, and check extensions_list and events_wait for extensions.log until it runs cleanly. ' +
              'If the idea needs a change to Signalbox itself (a new editor, clip player or API method), stop and tell me.',
          },
        },
      ],
    }),
  );

  return server;
}
