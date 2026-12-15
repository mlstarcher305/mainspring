# Use Signalbox with AI agents

Signalbox ships an MCP server, so Claude Code, Claude Desktop and other
MCP clients can call its API directly: read the project, add tracks and
clips, change tempo, install extensions, and read these docs. Its tools are
generated from the same schema as the SDK and the reference, so they match
the API exactly.

## Set it up

From a clone of the repository (Node.js 22 or newer):

```
npm install
```

**Claude Code:**

```
claude mcp add signalbox -- node /path/to/signalbox/mcp/bin/signalbox-mcp.js
```

**Claude Desktop** (or another client that reads a JSON config), add to the
`mcpServers` section of its config file:

```json
{
  "mcpServers": {
    "signalbox": {
      "command": "node",
      "args": ["/path/to/signalbox/mcp/bin/signalbox-mcp.js"]
    }
  }
}
```

The server talks to Signalbox at `ws://127.0.0.1:7400/api`. Use
`--url ws://host:port/api` (and `--token` for a Signalbox on another
computer) to point it elsewhere. It can start before Signalbox does: a tool
call made while Signalbox is not running comes back with an error that says
so, and the next call connects.

## What the agent gets

- **One tool per API method**, named `namespace_method`: `transport_play`,
  `clocks_setTempo`, `clips_addMidi`, `extensions_install` and so on. Each
  tool's description comes from the schema, with the errors it can return
  and an example call.
- **`project_describe`**: the open project in a few lines of text (each clock
  with its tempo, meter and key, each track with its instrument, effects and
  clips, the song's sections with their chords and the tracks that play in
  each, and its length). It is the call to start with, and what answers
  "What's in my project right now?" in one step.
- **`project_review`**: what stands out in the project (a silent or muted
  track, a missing key or chords, a part outside the key, sections that are
  all alike), each with the tool that usually deals with it. A good call
  after a round of edits, and what answers "What should I fix in this song?".
- **`events_wait`**: listens for events (for example `clocks.tick` or
  `extensions.log`) for a few seconds and returns what arrived, so the agent
  can see the effect of what it did.
- **`docs_read`**: returns any page of these docs, including this guide, the
  extension rules and the full reference. The same pages are also MCP
  resources at `signalbox://docs/<page>.md`.
- **`extending_guide`**: the decision guide that says which kind of thing an
  idea is (instrument, audio effect, MIDI effect, program, view, driver, track
  kind). The server's instructions tell the agent to call it before building,
  and the short form of the rule is in the tool's description, so it is in
  front of the agent even if it never opens a doc.
- **A `new_extension` prompt** that sets the agent up to add something from a
  one-line idea. It has the agent name the kind it chose before writing code.

The MCP server runs on your computer, so it has full access, including the
file methods (`project_save`, `clips_addAudio`, `extensions_install`). The
agent can change your open project. Save first if that matters.

## Things to ask for

- "What's in my Signalbox project right now?"
- "Add a MIDI track on clock b with a four-bar bass line in D minor, then play it."
- "Set up three clocks at 100 BPM in 4/4, 5/4 and 7/8, each with a click, and tell me when they line up again."
- "Write an extension that turns the chords on my Chords track into a strummed guitar pattern on a new track. Test it and install it."
- "Watch the extension log for org.example.chord-stabs and fix whatever it complains about."

Agents tend to reach for the biggest container: asked for "tape", one built a
whole track type where an audio effect was wanted. If an agent proposes a track
type, a new tab or a new window for something that is a sound, point it at
[EXTENDING.md](../EXTENDING.md). Signalbox also refuses a track kind that is an
ordinary track with a sound loaded, and the error tells the agent what to build.

For extensions, an agent does best with the files open as well as the MCP
tools: run Claude Code in the repository, so it can read `extensions/` for
examples, write the new folder, run its test with `node --test`, and install
it with `extensions_install`.

## Ask an agent to build an extension

```sh
signalbox ext new ~/signalbox-extensions/my-idea --install
```

Open that folder in your coding agent and say what it should do. The folder's `AGENTS.md` tells the
agent the rules (an extension edits and follows; it never sits in the live note or audio path), how to
read the API from the command line and how to watch its own log. Signalbox restarts the extension
whenever a file changes, so the agent can try each step.

For one-off jobs an agent does not need an extension at all: `signalbox eval "<code>"` runs a few
lines with `sb` connected and prints the result.

## Without MCP

Agents that can run commands can use the [`signalbox` command](command-line.md)
instead: JSON output, clear exit codes, `--help` from the schema. Agents that
write code do well with the SDK and the docs alone. Point
them at [EXTENDING.md](../EXTENDING.md), [first-script.md](first-script.md), [EXTENSIONS.md](../EXTENSIONS.md)
and [api/reference.md](../api/reference.md). The schema itself is at
`api/signalbox.openrpc.json`.

## Developing the MCP server

The tools are generated: `npm run generate` rewrites
`mcp/src/tools.generated.js` from the schema along with the SDK and the docs,
and CI fails if it is stale. The hand-written part is `mcp/src/server.js`.
`npm run test:mcp` runs every method's example through its tool against a
real `signalboxd`, plus a stdio test that covers both the current MCP
protocol and the older `initialize` handshake.
