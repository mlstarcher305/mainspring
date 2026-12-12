# The signalbox command

`signalbox` puts every API method on the command line, so you can drive
Signalbox from a terminal, a shell script, a Makefile, cron, or an AI agent
that runs commands. Its commands are generated from the API schema, like the
SDK and the MCP server, so they always match the API.

## Install

From a clone of the repository (Node.js 22 or newer):

```
npm install
npm install -g ./cli
signalbox help
```

Or run it in place with `node cli/bin/signalbox.js`.

## Use

Commands are `signalbox <namespace> <command>`, with the API method's
required parameters in order and optional ones as flags:

```sh
signalbox transport play
signalbox clocks set-tempo a 128
signalbox tracks add midi --name Lead --clock b
signalbox tracks update bells --muted --gain 0.5
signalbox clips add-midi t3 0 4 --notes '[{"start":0,"length":1,"pitch":64}]'
signalbox transport stop
```

- Singular namespaces work too (`signalbox track add midi`).
- Lists and objects are JSON. Instead of JSON on the line, pass `@notes.json`
  to read a file or `-` to read standard input.
- `--params '{"clock":"a","bpm":128}'` passes all parameters as one JSON
  object, handy when another program builds them.
- `signalbox <namespace>` lists that namespace's commands;
  `signalbox clocks set-tempo --help` explains one, with an example.
- [docs/cli/reference.md](../cli/reference.md) has every command.

## Output and exit codes

Output is the method's result as JSON, so you can pipe it into `jq` or read it
from another program. `--human` prints it for people instead, and `--quiet`
prints nothing.

```sh
$ signalbox clocks get a | jq .bpm
120
$ signalbox transport get --human
playing: false
...
```

| Exit code | Meaning | Where to look |
|---|---|---|
| 0 | Done | The result is on standard output |
| 1 | Signalbox refused the call | `{"error":{"code":1001,"message":...}}` on standard error |
| 2 | The arguments were wrong (nothing was sent) | A one-line explanation on standard error |
| 3 | Signalbox is not running or not reachable | A hint on standard error |

## Beyond single calls

| Command | Does |
|---|---|
| `signalbox watch [event ...]` | Prints events as JSON lines until Ctrl-C. `--count N` and `--seconds S` stop sooner. With no names, watches the transport and the clocks. |
| `signalbox call <method> [json]` | Calls any method by its API name: `signalbox call clocks.setTempo '{"clock":"a","bpm":90}'` |
| `signalbox ext logs [id]` | Prints each extension's last 20 lines (`--lines N`), then follows its output (all extensions, or one). `signalbox extensions logs <id>` prints the recent lines once. |
| `signalbox eval <code>` | Runs JavaScript with `sb`, the connected SDK, and prints the result as JSON: `signalbox eval "(await sb.tracks.list()).tracks.map(t => t.name)"`. An expression is awaited; statements work with `return`. The code can also come from `@file.js` or `-` (standard input). |
| `signalbox run <script.mjs> [args]` | Runs a script file. A default export is called with `(sb, args)` and what it returns is printed. A script without one just runs, and can connect through `process.env.SIGNALBOX_SDK`. |
| `signalbox ext new <folder>` | Writes a starter extension that runs as it is. `--kind program` (the default), `driver`, `panel`, `effect` or `instrument` (the last two bring a Faust sound with presets); `--name`, `--id`; `--install` installs it in the running Signalbox. See [Build an extension](build-an-extension.md). |
| `signalbox project diff <a> <b>` | What changed between two saved projects, in musical terms. Needs no running Signalbox. See [Comparing and merging](../project-format.md#comparing-and-merging-projects). |
| `signalbox project merge <base> <ours> <theirs>` | Combines two sets of changes to the same project (`--out FILE`, else printed). Exit code 1 when both sides changed the same thing differently. |
| `signalbox commands` | Every command with its parameters, as JSON |
| `signalbox schema` | The API schema (OpenRPC JSON) |
| `signalbox daemon [args]` | Runs the headless engine, `signalboxd`, with its own arguments (`signalbox daemon -` for an empty project) |
| `signalbox render <scene> <wav>` | Renders a scene offline with `signalbox-render` |
| `signalbox mcp` | Runs the MCP server on standard input and output (see [AI agents](use-with-ai-agents.md)) |

`daemon` and `render` look for the programs in `$SIGNALBOXD` /
`$SIGNALBOX_RENDER`, then this checkout's `build/tools/`, then your `PATH`.

Every command takes `--url ws://host:port/api` (default `$SIGNALBOX_URL`, then
`ws://127.0.0.1:7400/api`) and `--token` for a Signalbox on another computer.

## A script

```sh
#!/bin/sh
# A four-bar count-in at 140 BPM, then the song.
set -e
signalbox clocks set-tempo a 140 --quiet
signalbox transport locate 0 --quiet
signalbox transport play --quiet
signalbox watch clocks.tick --human | while read -r line; do
  case "$line" in *'"bar":5'*) echo "go"; break ;; esac
done
```

## For AI agents

An agent with a shell (Claude Code, for example) can use Signalbox with no
setup beyond the install:

1. `signalbox commands` lists every command with its parameters as JSON;
   `signalbox <namespace> <command> --help` explains one, with an example.
2. Results are JSON on standard output. Errors are JSON on standard error,
   and the exit code says which kind (table above), so an agent can tell a
   typo (2) from a refused call (1) from Signalbox not running (3, fix with
   `signalbox daemon &` or by opening the app).
3. `signalbox watch <event> --count N` (or `--seconds S`) shows the effect of
   a change without leaving a process running.
4. Arguments are checked against the schema before anything is sent, so a
   wrong call changes nothing.

Ask an agent things like "use the signalbox command to set up three clocks in
4/4, 5/4 and 7/8 with a click on each and play them", or "write a shell
script that ramps clock a from 90 to 140 BPM over a minute".

CLI or MCP? Both reach the same API. The CLI suits agents that run commands
and scripts that should be reproducible; the MCP server suits chat clients
such as Claude Desktop that cannot run commands. The CLI also covers what
lives outside the API (the daemon, offline renders).
