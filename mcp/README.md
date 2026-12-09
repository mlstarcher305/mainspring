# @signalbox/mcp

An [MCP](https://modelcontextprotocol.io) server that lets AI agents such as
Claude Code and Claude Desktop drive Signalbox through its public API.

```
npm install                      # at the repository root
claude mcp add signalbox -- node /path/to/signalbox/mcp/bin/signalbox-mcp.js
```

Tools: one per API method (`transport_play`, `clips_addMidi`, …), generated
from `api/signalbox.openrpc.json` into `src/tools.generated.js` by
`npm run generate`; plus `events_wait`, `docs_read`, the docs as resources,
and a `new_extension` prompt. See
[docs/guides/use-with-ai-agents.md](../docs/guides/use-with-ai-agents.md).

Options: `--url ws://host:port/api` (default `$SIGNALBOX_URL` or
`ws://127.0.0.1:7400/api`), `--token` for a Signalbox on another computer.

Tests: `npm run test:mcp` at the root, with `build/tools/signalboxd` built.

MIT licence, like the SDK and the schema.
