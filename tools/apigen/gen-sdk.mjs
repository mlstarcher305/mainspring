// Generates sdk/src/generated.ts from the API schema.
// SPDX-License-Identifier: MIT
import { HEADER, camel, pascal, tsObject, tsType, paramsSchema } from './lib.mjs';

export function generateSdk(doc) {
  const out = [];
  out.push(`// ${HEADER('gen-sdk.mjs')}`);
  out.push('// SPDX-License-Identifier: MIT');
  out.push('');
  out.push("import type { Caller } from './client.js';");
  out.push('');
  out.push(`/** The API version this SDK was generated for. */`);
  out.push(`export const API_VERSION = ${JSON.stringify(doc.info.version)};`);
  out.push('');
  out.push('// ---------------------------------------------------------------- types');
  out.push('');
  for (const [name, s] of Object.entries(doc.components.schemas)) {
    if (s.description) out.push(`/** ${s.description} */`);
    out.push(s.type === 'object' && !s.oneOf ? `export interface ${name} ${tsObject(doc, s)}` : `export type ${name} = ${tsType(doc, s)};`);
    out.push('');
  }

  out.push('// ---------------------------------------------------------------- methods');
  out.push('');
  const namespaces = new Map();
  for (const m of doc.methods) {
    const [ns, verb] = m.name.split('.');
    if (!namespaces.has(ns)) namespaces.set(ns, []);
    namespaces.get(ns).push({ m, verb });
    if (m.params.length) {
      const ps = paramsSchema(m);
      for (const p of m.params) ps.properties[p.name] = { ...p.schema, description: p.description };
      out.push(`/** Parameters of ${m.name}. */`);
      out.push(`export interface ${pascal(m.name)}Params ${tsObject(doc, ps)}`);
      out.push('');
    }
    out.push(`/** Result of ${m.name}. */`);
    out.push(`export type ${pascal(m.name)}Result = ${tsType(doc, m.result.schema)};`);
    out.push('');
  }

  out.push('/** Every method, by name: its parameters and its result. */');
  out.push('export interface Methods {');
  for (const m of doc.methods)
    out.push(`  ${JSON.stringify(m.name)}: { params: ${m.params.length ? pascal(m.name) + 'Params' : 'Record<string, never>'}; result: ${pascal(m.name)}Result };`);
  out.push('}');
  out.push('');
  out.push('/** Every event, by name: the data it carries. */');
  out.push('export interface Events {');
  for (const e of doc['x-events']) out.push(`  /** ${e.summary} */\n  ${JSON.stringify(e.name)}: ${tsType(doc, e.schema)};`);
  out.push('}');
  out.push('');
  out.push('export type MethodName = keyof Methods;');
  // The schema names its event enum EventName; it must list exactly the events.
  if (!doc.components.schemas.EventName) out.push('export type EventName = keyof Events;');
  else {
    const declared = [...doc.components.schemas.EventName.enum].sort().join(',');
    const actual = doc['x-events'].map((e) => e.name).sort().join(',');
    if (declared !== actual) throw new Error('components.schemas.EventName must list exactly the events in x-events');
  }
  out.push('');
  out.push(`export const METHOD_NAMES: MethodName[] = ${JSON.stringify(doc.methods.map((m) => m.name))};`);
  out.push(`export const EVENT_NAMES: EventName[] = ${JSON.stringify(doc['x-events'].map((e) => e.name))};`);
  out.push('');
  out.push('// ---------------------------------------------------------------- typed facade');
  out.push('');
  out.push('/** Typed methods, grouped by namespace: `api.clocks.setTempo({ clock: "a", bpm: 140 })`. */');
  out.push('export class GeneratedApi {');
  for (const [ns, list] of namespaces) {
    out.push(`  readonly ${camel(ns)} = {`);
    for (const { m, verb } of list) {
      const errs = (m.errors ?? []).map((e) => e.$ref?.split('/').pop()).filter(Boolean);
      const jsdoc = [m.summary, m.description, errs.length ? `Errors: ${errs.join(', ')}.` : ''].filter(Boolean).join('\n     * ');
      out.push(`    /**\n     * ${jsdoc}\n     */`);
      if (m.params.length) {
        const optional = m.params.every((p) => !p.required) ? '?' : '';
        out.push(`    ${camel(verb)}: (params${optional}: ${pascal(m.name)}Params): Promise<${pascal(m.name)}Result> => this.caller.call(${JSON.stringify(m.name)}, params ?? {}),`);
      } else {
        out.push(`    ${camel(verb)}: (): Promise<${pascal(m.name)}Result> => this.caller.call(${JSON.stringify(m.name)}, {}),`);
      }
    }
    out.push('  };');
  }
  out.push('');
  out.push('  constructor(protected readonly caller: Caller) {}');
  out.push('}');
  out.push('');
  return out.join('\n');
}
