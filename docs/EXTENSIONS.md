# Writing a Signalbox extension

An extension adds something to Signalbox without changing Signalbox itself:
a sequencer, a generator, a bridge to a lighting rig, a controller for a robot.
It is a folder with a manifest and a JavaScript file. Signalbox runs it in
its own Node.js process and talks to it over the public API, the same API the
phone remote and any other program use.

**First check that an extension is the right kind of thing.** A sound (an
instrument, an audio effect, a MIDI effect) is a module that runs inside the
engine and loads on any track; it is not a program like the ones on this page,
and it is not a track kind. [EXTENDING.md](EXTENDING.md) has the decision table.
An extension program edits the project, follows the clocks, drives a device or
shows a view, and never sits in the path of live notes or audio.

This page is written so that a person, or a coding agent such as Claude Code,
can build a working extension from it alone. The full list of methods and
events is in the [API reference](api/reference.md) (also served at
`http://127.0.0.1:7400/docs/` while Signalbox runs).

## The shortest working extension

```
my-extension/
  signalbox-extension.json
  main.js
```

`signalbox-extension.json`:

```json
{
  "id": "org.example.tempo-drift",
  "name": "Tempo drift",
  "version": "0.1.0",
  "description": "Slowly drifts clock b's tempo up and down.",
  "licence": "MIT",
  "api": "^0.1",
  "entry": "main.js",
  "permissions": ["clocks"]
}
```

`main.js`:

```js
const { connect } = await import(process.env.SIGNALBOX_SDK ?? '@signalbox/sdk');
const ms = await connect({ client: 'tempo-drift' });

let t = 0;
setInterval(async () => {
  t += 0.05;
  await ms.clocks.setTempo({ clock: 'b', bpm: 90 + 10 * Math.sin(t) });
}, 250);
console.log('Tempo drift running');
```

Install it (Signalbox must be running):

```
node tools/signalbox-ext.mjs install ./my-extension
node tools/signalbox-ext.mjs logs org.example.tempo-drift
```

Or use the app: **Settings > Extensions** (Cmd-comma). See "Managing what's
installed" below.

In the Mac download, `signalbox-ext.mjs` sits next to the app. It talks to
port 7400; add `--url ws://127.0.0.1:<port>/api` for another port.

## The manifest

| Field | Required | Meaning |
|---|---|---|
| `id` | yes | Reverse-domain name: lowercase letters, digits, dots and hyphens, at least one dot. Unique. |
| `name` | yes | Shown to people. |
| `version` | yes | `major.minor.patch`. |
| `description` | no | One sentence. |
| `licence` (or `license`) | yes | An SPDX id such as `MIT`. Your extension's licence is yours to choose; it does not have to match Signalbox's. |
| `api` | yes | API versions it works with: `^0.1` (any 0.1.x), `>=0.1`, or `*`. Before 1.0, `^0.1` does not match 0.2. |
| `entry` | yes | The JavaScript file to run, relative to the folder. ES modules (`import`) work. |
| `panel` | no | A folder holding `index.html`: the extension's web page (see Panels). |
| `permissions` | no | Which method groups it may call (see Permissions). Default: none. |
| `themes` | no | Theme files it ships: `["themes/neon.json"]`. They appear in the Theme menu as `<id>/<theme id>`. See [THEMES.md](THEMES.md). |
| `views` | no | Pages of the panel shown inside the window, in a side rail, the bottom dock or a floating panel: `[{"id": "pattern", "title": "Step sequencer", "region": "bottom", "page": "index.html"}]`. Needs `panel`. See Views in the window below. |
| `layouts` | no | Window layout files it ships: `["layouts/live.json"]`. They appear in View > Layouts as `<id>/<layout id>`. See [LAYOUTS.md](LAYOUTS.md). |
| `hardware` | no | Devices it works with, in words people know: `["ENTTEC DMX USB Pro", "Art-Net"]`. Shown in Settings > Extensions so people can see which extension drives which gear. |
| `usage` | no | How to use it, in a few plain sentences: what to do in Signalbox to see it work ("Make a MIDI track called Chords ..."). Shown under "How to use it" in Settings > Extensions. Up to 2000 characters. Write it for someone who has never read the code. |
| `hashes` | no | `{ "main.js": "sha256-<hex>" }`. When present, every listed file must match, or the install is refused. |
| `signature` | no | Reserved for signed marketplace packages. Must be `null` or left out. |

Signalbox checks the manifest on install and whenever the folder changes.
A problem comes back as error 1008 (InvalidExtension) with a message saying
what to fix.

## How Signalbox runs it

- One Node.js process per extension, started with the folder as its working
  directory. Node 22 or newer is needed (it has `WebSocket` built in).
  Signalbox looks for `node` on the PATH, then in `/opt/homebrew/bin`,
  `/usr/local/bin` and `~/.nvm`.
- Environment variables it is given:

  | Variable | Value |
  |---|---|
  | `SIGNALBOX_URL` | `ws://127.0.0.1:<port>/api` |
  | `SIGNALBOX_TOKEN` | A token for this run only, limited to the manifest's permissions |
  | `SIGNALBOX_EXTENSION_ID` | The manifest's `id` |
  | `SIGNALBOX_EXTENSION_DIR` | The extension's folder |
  | `SIGNALBOX_SDK` | A `file://` URL of the TypeScript/JavaScript SDK that ships with Signalbox |

  The SDK's `connect()` reads `SIGNALBOX_URL` and `SIGNALBOX_TOKEN` on its
  own, so `connect({ client: 'name' })` is all you need. Import the SDK with
  `await import(process.env.SIGNALBOX_SDK)`, so the extension works without
  `npm install`. Other npm packages are fine: put them in the folder's
  `node_modules` as usual.
- Its stdout and stderr become `extensions.log` events (and show up in
  `signalbox-ext logs`). Use `console.log` freely.
- **Crashes.** If the process exits with an error or is killed, Signalbox
  restarts it after 0.5 s, then 1 s, 2 s, 4 s, 8 s. After 5 crashes in a row
  it stops trying (state `crashed`) until its files change or someone calls
  `extensions.restart`. Exiting with code 0 means "finished"; it is not
  restarted.
- **Hot reload.** Signalbox checks the folder every second. When a file
  changes (other than in `node_modules` or hidden files), it re-reads the
  manifest and restarts the process. It also sends an `extensions.log` event
  with stream `host` and a line starting `files changed`, which panels use
  to reload themselves.
- **Stopping.** Signalbox sends SIGTERM, and SIGKILL two seconds later. When
  Signalbox quits or crashes, the extension's stdin closes and Node exits.
- **It never touches audio.** An extension only sends API calls. Notes,
  clips and instruments it sets up live in the engine and in the project, so
  if the extension dies, everything it already set up keeps playing.

## Permissions

Each permission unlocks one group of methods:

| Permission | Methods |
|---|---|
| `transport` | `transport.*`: play, stop, record, locate, loop |
| `clocks` | `clocks.*`: list, add, tempo, meter, link |
| `tracks` | `tracks.*`: add, remove, update, inputs; `kinds.*`: list, register and turn track kinds on and off (see TRACK-KINDS.md) |
| `clips` | `clips.*`: add, edit, move, remove |
| `slots` | `slots.set`: instruments and effects, including Faust code |
| `project` | `project.*`: new, open, save |
| `extensions` | `extensions.*`: manage other extensions |
| `mixer` | `mixer.*`: buses, sends, automation, parameters |
| `export` | `export.*`: render the mix and stems |
| `signals` | `ports.*` and `signals.*`: output ports, signal track types and lanes (see SIGNALS.md) |
| `show` | `show.*`: show-safe mode and the preloaded next project (see PERFORMANCE.md) |
| `samples` | `samples.*`: the sample library: folders, search, tags, previews, and samples kept in a store (see SAMPLES.md) |
| `layout` | `layout.*`: list, switch, save and check window layouts |
| `theme` | `theme.*`: list, switch, save and check themes |

`session.hello`, `events.subscribe`, `events.unsubscribe` and `bus.post` are always
allowed, and an extension may subscribe to any event. Reading is gated like writing: `clocks.list` needs `clocks`. A call
outside the permissions fails with error 1009 (Forbidden). `session.hello`
returns the extension's id and permissions, so code can check them. Ask for
what you use, nothing more.

### Asking for more later

Installing an extension is the person's yes to what its manifest asks for at that moment. When a later
version of the manifest asks for more (an update, or an edit to the file), the new permissions wait:

- the extension restarts and keeps running with what it already had; calls that need a waiting permission
  fail with 1009, and `session.hello` lists only what is allowed;
- `extensions.list` shows them in `pendingPermissions`, the extension's log says what it asked for, and
  Settings > Extensions marks the extension and offers **Allow**, which lists in plain words what would
  be added;
- `extensions.grant` (or `signalbox extensions grant <id>`) allows them and restarts the extension. It is
  for people and their own tools: a call from an extension is refused, whatever permissions it has.

A permission the manifest stops asking for is forgotten, so asking for it again later waits again. So an
extension should cope with a refusal: catch error 1009, say in its log what it could not do, and carry on
with the rest.

### What it used, and what was refused

Signalbox keeps a record of what each extension does with its permissions, so a person (or an agent
reviewing an extension) can compare what it asks for with what it needs:

- `usedPermissions` in `extensions.list` and `library.list` names the permissions the extension has called
  on at least once since it was installed. A permission that never appears there has not been needed so
  far; Settings > Extensions marks it "not used so far". The list is kept in the extensions file, so it
  survives restarts.
- `refusedCalls` lists the calls that failed with 1009, as `{permission, method, calls}`, counted since the
  extension was last allowed something or Signalbox started. Settings > Extensions shows them under "It
  tried without permission". A refused call here usually means the manifest forgot a permission.

When writing an extension, check both after a full run: drop what is never used from `permissions`, and
add what was refused.

## Time, tracks and clips in one paragraph

Signalbox has several **clocks**, each with its own tempo and meter. Every
**track** follows one clock. Clip and note positions are in **quarter notes
on the track's clock** (`start: 4` is the second bar in 4/4). A bar is
`numerator * 4 / denominator` quarters (7/8 is 3.5). A new MIDI track
already has the built-in synth in slot 0. Clips can't be named through the
API yet, so find "your" clip by a track name you chose. Clips do not
loop on their own yet: to keep a pattern going, make the clip long and
repeat the notes, and extend it before the playhead reaches its end (the step
sequencer shows how). `clocks.tick` events arrive about 20 times a second
while playing, with each clock's `quarter`, `bar` and `beat`.

## Events

```js
ms.on('clocks.tick', ({ clocks }) => { /* positions */ });
ms.on('transport.changed', (t) => { /* t.playing */ });
ms.on('clips.changed', ({ track, clips }) => { /* someone edited clips */ });
```

`ms.on` subscribes for you and re-subscribes after a reconnect.
`connect()` takes `{ url, token, client, reconnect, timeoutMs }`; all are
optional. In a page Signalbox served, it connects back to the same host.
`ms.close()` disconnects. Methods are grouped by namespace exactly as in the
reference: `clips.setNotes` is `ms.clips.setNotes({ ... })`, with named
parameters. The SDK
reconnects on its own if the connection drops (for example while the
desktop app restarts its server).

## Instruments and Faust

`slots.set` puts an instrument or effect on a track. Slot 0 is the
instrument. Kinds:

- `builtin`: `synth` or `click`.
- `faust`: pass Faust source in `code` (or a file in `path`, local programs
  only). Check `hello.capabilities.includes('faust')` first: builds without
  Faust answer error 1003. An instrument declares
  `declare options "[midi:on][nvoices:8]";` and reads `freq`, `gain` and
  `gate`. See `extensions/step-sequencer/panel/drums.dsp`.
- `plugin`: a scanned AU, VST3 or CLAP plugin by `pluginId`, when the build
  has plugin hosting. (Kind `clap`, a CLAP plugin by file path, is not open to
  extensions.)

## Panels

A panel is a web page for the extension. With `"panel": "panel"` in the
manifest, Signalbox serves `panel/index.html` at
`http://127.0.0.1:7400/extensions/<id>/` and the rest of the folder beside it.
Only the panel folder is served: `main.js` and the manifest are not, so
code the panel needs must live inside the panel folder. The port is whatever
Signalbox listens on (7400 unless started otherwise). Open it in a browser
(the phone remote lists installed extensions with an Open link).

The page connects like any page Signalbox serves:

```html
<script type="module">
  import { connect } from '/sdk/index.js';
  const token = new URLSearchParams(location.search).get('token') ?? undefined;
  const ms = await connect({ token, client: 'my panel' });
</script>
```

On this computer no token is needed. From a phone, open the panel through the
pairing link so `?token=` is in the URL. A panel has the permissions of
whoever opened it, not the manifest's: it is a page, not the extension.

### Views in the window

A panel page can also live inside the Signalbox window, next to the mixer and
the device chain, instead of in a browser tab. List it under `views`:

```json
"panel": "panel",
"views": [
  { "id": "pattern", "title": "Step sequencer", "region": "bottom" },
  { "id": "notes", "title": "Notes", "region": "right", "page": "notes.html" }
]
```

| Key | Required | Meaning |
| --- | --- | --- |
| `id` | yes | Lower-case letters, digits and dashes. The window knows the view as `<extension id>/<id>`, which is the id layouts use. |
| `title` | yes | Shown on its tab, in View > Panels and on a floating panel's title bar. |
| `region` | no | Where it first goes: `left`, `right` (default), `bottom` or `floating`. People and layouts can move it anywhere. |
| `page` | no | The file inside the panel folder; default `index.html`. |
| `icon` | no | Its icon on the icon strips beside the side rails: a built-in icon name (`mixer`, `devices`, `editor`, `library`, `log`, `settings`, `phone`, `show`, `window`, `dots`, ...). Left out, the strip shows the title's first letter. |

When the extension is on, its views appear in View > Panels and the Panel
button in Settings > Extensions shows the first one in the window. Turning the
extension off takes its views away; their place in the layout is kept, so they
come back where they were. The page runs in the system web view (WebKit on
macOS and Linux), talks to Signalbox through the API like any panel and needs
no token. Links to other sites open in the browser. Design pages to work at
the region's size: a side rail is about 340 pixels wide and the bottom dock
about 340 pixels tall. See [LAYOUTS.md](LAYOUTS.md).

Panel and process both talk to Signalbox. The simplest design keeps shared
state in the project (a clip, a track name) so either side can pick it up
after a restart. When they need to talk directly, use the **message bus**:
`bus.post({ topic, data })` sends `data` to every connection listening for the
`bus.message` event, the sender included. Use your extension id as the topic.
Nothing is stored, so a panel asks for the state when it opens and the
process answers (the setlist extension shows the pattern). This is also how
a panel on a phone gets things done that only the process may do, such as
opening files. Code shared by both can live in the panel folder and be
imported by `main.js` (`import ... from './panel/x.js'`).

## Checking your work

1. `node tools/signalbox-ext.mjs install ./my-extension` prints its state.
   `running` is good. `crashed` or `waiting` comes with `last error`.
2. `node tools/signalbox-ext.mjs logs <id>` prints its last 20 lines and
   then follows its output (the API method is `extensions.logs`, which keeps
   the last 500 lines of each extension; the app's Extensions page in Settings shows
   them too).
3. Edit `main.js`; the log shows `files changed, reloading`.
4. For a headless test without the app: `build/tools/signalboxd -` starts an
   empty project with the API on port 7400 (with no argument it opens a demo
   project with clocks `a` at 120 BPM 4/4 and `b` at 90 BPM 7/8).
   `--port N`, `--osc-port -1` (no OSC) and `--extensions-file /tmp/x.json`
   (keeps test installs out of your real list) help when testing.

## Managing what's installed

"Extensions" is the word for everything people add to Signalbox. ("Plugins"
means third-party Audio Units, VST3s and CLAP plugins only; they have their own page in
Settings.) **Settings > Extensions** shows all of it on one page, grouped by
what it adds:

| Group | What is in it |
|---|---|
| Extensions | Programs like this one: their state, an on/off switch, their panel, what they add (track types, outputs, views, themes, layouts) and the hardware they work with, what they may do, how to use them, and their recent output. Each row also shows the last thing the extension printed, so print a short line whenever something worth knowing happens ("Waiting for a MIDI track named Chords", "Arpeggiated 2 clips"). |
| Track types | Track kinds (the bundled audio, MIDI and signal kinds, packages in `~/.signalbox/kinds`, kinds an extension registered) and the ready-made signal tracks extensions offer, such as the DMX extension's light types. A track type from an extension shows that extension's hardware. |
| Sounds | Faust (`.dsp`) and WebAssembly (`.wasm`) instruments and effects: the starters that ship with the app and your own in `~/.signalbox/modules` (`instruments/` and `effects/` subfolders, or anywhere one level down). Those that are on appear in the slot menus. |
| Themes and layouts | Built-in, yours (`~/.signalbox/themes`, `~/.signalbox/layouts`) and extensions'. |

Each item can be turned on or off, reloaded, shown in Finder or removed, as
far as that makes sense: built-in items can only be turned off, and things an
extension registered go with the extension. Removing an extension forgets it
and leaves its folder; removing a kind package or a sound moves its files to
`~/.signalbox/removed/` so they can be put back. While show-safe is on,
nothing on the page can be switched, installed or removed. The examples that
come with Signalbox are listed at the end, ready to install; they are copied
to `~/.signalbox/extensions/` first, so their `config.json` is yours to edit.

The page is a view of the API's `library.*` methods (`library.list`,
`library.setEnabled`, `library.reload`, `library.remove`), so an MCP client or
the CLI sees and changes exactly the same list. Give your manifest a
`description` written for people who don't code, a `usage` that says what
to do in Signalbox to see it work, and list the devices it drives under
`hardware`: all three show on the page.

## Reference extension

`extensions/step-sequencer` is a complete example: manifest, a process that
sets up a track and keeps the pattern going, a panel with a 16-step grid, a
Faust drum kit, and pattern code shared by both.

[extensions/README.md](../extensions/README.md) lists a dozen smaller ones
(generators, a pack of MIDI effects, a MIDI file importer, an HTTP bridge, a tap
tempo panel, mixer automation and more), each with a test you can copy.
[guides/build-an-extension.md](guides/build-an-extension.md) walks through
writing one from scratch, testing included.
