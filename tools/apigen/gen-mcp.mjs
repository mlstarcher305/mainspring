// Generates mcp/src/tools.generated.js from the API schema: one MCP tool per
// API method (except events.subscribe/unsubscribe, which the MCP server
// replaces with its own events_wait tool), with $refs inlined so any MCP
// client can read the input schemas.
// SPDX-License-Identifier: MIT
import { HEADER, paramsSchema, resolveRef } from './lib.mjs';

// Methods an MCP client should not call directly: event delivery needs a
// long-lived listener, which the server's events_wait tool provides.
const SKIP = new Set(['events.subscribe', 'events.unsubscribe']);

const READ_ONLY = /^(get|list|parameters|hello)$/;
const DESTRUCTIVE = /^(remove|removeBus|uninstall|new|open|cancel)$/;

export function toolName(method) {
  return method.replace('.', '_');
}

export function inlineRefs(doc, s, seen = []) {
  if (Array.isArray(s)) return s.map((x) => inlineRefs(doc, x, seen));
  if (!s || typeof s !== 'object') return s;
  if (s.$ref) {
    if (seen.includes(s.$ref)) throw new Error(`recursive $ref ${s.$ref} cannot be inlined for MCP`);
    const { $ref, ...rest } = s;
    const target = inlineRefs(doc, resolveRef(doc, $ref), [...seen, $ref]);
    return { ...target, ...inlineRefs(doc, rest, seen) };
  }
  const out = {};
  for (const [k, v] of Object.entries(s)) out[k] = k === 'examples' ? v : inlineRefs(doc, v, seen);
  return out;
}

function describe(doc, m) {
  const lines = [m.summary];
  if (m.description) lines.push('', m.description);
  const notes = [];
  if (m['x-local-only']) notes.push('Only works for programs on the same computer as Signalbox (this MCP server normally is).');
  if (m['x-show-lock']) notes.push('Refused while show-safe mode is on (show.set).');
  if (notes.length) lines.push('', ...notes);
  const errors = (m.errors ?? []).map((e) => (e.$ref ? resolveRef(doc, e.$ref) : e));
  if (errors.length) lines.push('', 'Can fail with: ' + errors.map((e) => `${e.code} ${e.message}`).join('; ') + '.');
  const ex = m.examples.find((e) => !e['x-error']);
  if (ex && ex.params.length) {
    const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
    lines.push('', `Example (${ex.name}): ${JSON.stringify(params)}`);
  }
  return lines.join('\n');
}

export function mcpTools(doc) {
  return doc.methods
    .filter((m) => !SKIP.has(m.name))
    .map((m) => {
      const ps = paramsSchema(m);
      for (const p of m.params) ps.properties[p.name] = { ...p.schema, description: p.description };
      const verb = m.name.split('.')[1];
      const annotations = { readOnlyHint: READ_ONLY.test(verb) };
      if (!annotations.readOnlyHint) annotations.destructiveHint = DESTRUCTIVE.test(verb);
      annotations.openWorldHint = false;
      return {
        name: toolName(m.name),
        method: m.name,
        description: describe(doc, m),
        inputSchema: inlineRefs(doc, ps),
        annotations,
      };
    });
}

export function generateMcp(doc) {
  const tools = mcpTools(doc);
  const events = doc['x-events'].map((e) => ({ name: e.name, summary: e.summary }));
  const out = [];
  out.push(`// ${HEADER('gen-mcp.mjs')}`);
  out.push('// SPDX-License-Identifier: MIT');
  out.push('');
  out.push(`/** The API version these tools were generated for. */`);
  out.push(`export const API_VERSION = ${JSON.stringify(doc.info.version)};`);
  out.push('');
  out.push('/** One MCP tool per API method: name, API method, description, input schema, annotations. */');
  out.push(`export const tools = ${JSON.stringify(tools, null, 2)};`);
  out.push('');
  out.push('/** Every event the API sends. */');
  out.push(`export const events = ${JSON.stringify(events, null, 2)};`);
  out.push('');
  return out.join('\n');
}
