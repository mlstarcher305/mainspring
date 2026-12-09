// Generates tests/contract/contract.generated.test.mjs from the API schema:
// one test per method example, one invalid-params test per method with
// required params, one OSC test per OSC method, and one test per emitted event.
// SPDX-License-Identifier: MIT
import { HEADER, oscArgsFor } from './lib.mjs';

export function generateContract(doc) {
  const out = [];
  out.push(`// ${HEADER('gen-contract.mjs')}`);
  out.push('// SPDX-License-Identifier: MIT');
  out.push("import { describe, test } from 'node:test';");
  out.push("import { withServer, expectResult, expectError, expectEvent, expectOscAccepted } from './harness.mjs';");
  out.push('');
  for (const m of doc.methods) {
    out.push(`describe(${JSON.stringify(m.name)}, () => {`);
    for (const ex of m.examples) {
      const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
      const setup = JSON.stringify(ex['x-setup'] ?? []);
      if (ex['x-error']) {
        out.push(`  test(${JSON.stringify('example: ' + ex.name)}, () => withServer(${setup}, (s) => expectError(s, ${JSON.stringify(m.name)}, ${JSON.stringify(params)}, ${ex['x-error']})));`);
        continue;
      }
      out.push(`  test(${JSON.stringify('example: ' + ex.name)}, () => withServer(${setup}, (s) => expectResult(s, ${JSON.stringify(m.name)}, ${JSON.stringify(params)}, ${JSON.stringify(ex.result.value)}, ${JSON.stringify(ex['x-check'] ?? [])})));`);
      for (const ev of m['x-emits'] ?? [])
        out.push(`  test(${JSON.stringify(`emits ${ev}`)}, () => withServer(${setup}, (s) => expectEvent(s, ${JSON.stringify(m.name)}, ${JSON.stringify(params)}, ${JSON.stringify(ev)})));`);
      // Over OSC too, when OSC can carry every parameter the example uses.
      if (m['x-osc'] && Object.keys(params).every((k) => m['x-osc'].args.includes(k)))
        out.push(`  test(${JSON.stringify('over OSC: ' + ex.name)}, () => withServer(${setup}, (s) => expectOscAccepted(s, ${JSON.stringify(m.name)}, ${JSON.stringify(oscArgsFor(m, params))})));`);
    }
    if (m.params.some((p) => p.required))
      out.push(`  test('missing required params are refused', () => withServer([], (s) => expectError(s, ${JSON.stringify(m.name)}, {}, -32602)));`);
    out.push(`  test('unknown params are refused', () => withServer([], (s) => expectError(s, ${JSON.stringify(m.name)}, { notAParam: 1 }, -32602)));`);
    out.push('});');
    out.push('');
  }
  out.push("describe('protocol', () => {");
  out.push("  test('unknown methods are refused', () => withServer([], (s) => expectError(s, 'no.suchMethod', {}, -32601)));");
  out.push('});');
  out.push('');
  return out.join('\n');
}
