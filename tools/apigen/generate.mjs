// Regenerates everything that comes from the API schema.
//   node tools/apigen/generate.mjs           write the files
//   node tools/apigen/generate.mjs --check   fail if any file is out of date (CI)
// SPDX-License-Identifier: MIT
import { readFileSync, writeFileSync, mkdirSync, existsSync } from 'node:fs';
import { dirname, join, relative } from 'node:path';
import { loadSchema, lint, repoRoot, schemaPath } from './lib.mjs';
import { generateSdk } from './gen-sdk.mjs';
import { generateHtml, generateMarkdown } from './gen-docs.mjs';
import { generateContract } from './gen-contract.mjs';
import { generateMcp } from './gen-mcp.mjs';
import { generateCli, generateCliReference } from './gen-cli.mjs';

const check = process.argv.includes('--check');
const doc = loadSchema();
const problems = lint(doc);
if (problems.length) {
  console.error('The API schema has problems:\n  ' + problems.join('\n  '));
  process.exit(1);
}

const outputs = {
  'sdk/src/generated.ts': generateSdk(doc),
  'docs/api/index.html': generateHtml(doc),
  'docs/api/reference.md': generateMarkdown(doc),
  'docs/api/signalbox.openrpc.json': readFileSync(schemaPath, 'utf8'),
  'cli/src/signalbox.openrpc.json': readFileSync(schemaPath, 'utf8'),
  'tests/contract/contract.generated.test.mjs': generateContract(doc),
  'mcp/src/tools.generated.js': generateMcp(doc),
  'cli/src/commands.generated.js': generateCli(doc),
  'docs/cli/reference.md': generateCliReference(doc),
};

let stale = 0;
for (const [rel, text] of Object.entries(outputs)) {
  const path = join(repoRoot, rel);
  const current = existsSync(path) ? readFileSync(path, 'utf8') : null;
  if (current === text) continue;
  if (check) {
    console.error(`${rel} is out of date with the schema (or was edited by hand). Run: npm run generate`);
    stale++;
  } else {
    mkdirSync(dirname(path), { recursive: true });
    writeFileSync(path, text);
    console.log(`wrote ${relative(repoRoot, path)}`);
  }
}
if (stale) process.exit(1);
if (check) console.log(`All ${Object.keys(outputs).length} generated files match the schema.`);
