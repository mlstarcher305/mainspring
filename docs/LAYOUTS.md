# Layouts

The Signalbox window is made of **regions**, and the panels inside them are **views**. Where every view sits and
how big each region is make up a **layout**. Layouts are JSON files, so you can save as many as you like,
switch between them from **View > Layouts**, share them, and ship them with an extension.

## Regions

```
+------------------------------------------------+
| header: toolbar and clocks                      |
+--------+-----------------------------+---------+
| left   | arrangement                 | right   |
| rail   |                             | rail    |
|        +-----------------------------+         |
|        | bottom dock                 |         |
+--------+-----------------------------+---------+
      floating panels and the modal sit on top
```

| Region | What it is |
| --- | --- |
| header | The toolbar and one strip per clock. Always there. |
| arrangement | The tracks and their lanes. Always there, in the middle. |
| `left`, `right` | Rails that run the full height beside the arrangement. Drag the inner edge to resize. |
| icon strips | A narrow strip on the far left and far right, always there, even when its rail is closed. It has one icon per view placed on that rail (tooltip: its name and shortcut). Click an icon to open the view; click it again to close the rail. Drag icons to reorder them or onto the other strip to move the view there; right-click for the view's menu. The order is the rail's `views` order in the layout. |
| `bottom` | The dock under the arrangement. Drag its bar to resize, double-click the bar to close it. Its tab row shows each view's icon and title. When the dock is closed, a strip with the same icons takes its place at the bottom: click one to open that view. Double-clicking a track header opens Devices for that track, and Devices follows the selected track while it shows. |
| `floating` | Panels that float over the window. Drag the title bar to move, the corner to resize. |
| modal | One panel at a time over a dimmed window, used by Settings (Cmd-comma). It can't be dragged; the X, Escape, Cmd-W or a click outside close it. |

A region that holds more than one view shows a tab for each. Every view has a menu (the ≡ button in its bar,
or right-click its tab or title) to hide it or move it to another region. Show-safe mode keeps everything
where it is; views still open and close, and you can still switch layouts, because layouts never change the
project.

## Views

| id | View | Starts in |
| --- | --- | --- |
| `mix` | The mixer: strips, groups, meters, loudness (M) | bottom |
| `devices` | The selected track's device chain (D) | bottom |
| `editor` | The clip editor (piano roll or audio editor), when a clip is open | bottom |
| `browser` | The Library: plugins, samples, modules, cues and more (B) | right (left in Headers on the right) |
| `log` | What Signalbox has been doing | floating |

Extensions register views the same way, from the `views` list in their manifest, with ids
`<extension id>/<view>` (see Panels in [EXTENSIONS.md](EXTENSIONS.md)). Their pages run in the system web
view. A layout can place an extension's view like any other; while that extension is off or not
installed, the layout keeps its place and the view simply isn't shown.

## Built-in layouts

| id | |
| --- | --- |
| `default` | Mixer, devices and editors share the bottom dock; the log floats. |
| `mixing` | A tall mixer in the bottom dock. |
| `studio` | The bottom dock open on the mixer, the log docked in the right rail. |
| `rails` | The mixer as rows in the left rail, the device chain stacked in the right rail; the tracks keep the full height. |
| `stage` | Nothing but the tracks, for playing live. Pair it with show-safe mode. |
| `compact` | Short rows with one line of controls, so many tracks fit. |
| `headers-right` | Track controls to the right of the lanes; the timeline starts at the window's edge. |
| `tall` | Big rows with every control, the track's kind and clock on their own line. |

The mixer and the device chain fit whichever region holds them. Narrow and tall (a side rail), the
mixer lies its strips down as rows, one per track or group, with groups as folders that open and
close; the slots, sends, output and automation of a row are in the menu on its name. The device
chain stacks its cards top to bottom there. In the bottom dock or a wide floating panel both go back
to side-by-side columns.

The library (view id `browser`, the left rail by default, key B) is one searchable place for
everything you can put on a track: Favorites, Recent, Instruments (every instrument plugin in
one list, Signalbox's own and AU, VST3 and CLAP alike), Effects (audio effect plugins and MIDI
effects), Folders and Tags. The search box matches names, makers, formats and tags, every word must match; Return or the
down arrow moves into the list. In a narrow rail the categories wrap as chips above the list; wider,
they stand in a column on the left.

Drag anything from it onto a track's lane, a mixer strip or slot, or a device card: an instrument
becomes the track's instrument (a new MIDI track when the track can't play one), an effect takes the
slot you dropped it on or the next free one, and dropping below the tracks makes a new track that
suits it. Double-click (or Return) puts it on the selected track. The star on a row, or its
right-click menu, adds it to Favorites; the right-click menu also tags it. Favorites, tags and
recents are kept in `~/.signalbox/library.json`, keyed by `file:<path>`, `plugin:<plugin id>`,
`module:<path>` or `builtin:<name>`.

Folders lists audio files and Faust modules in your Music, Desktop and Documents folders, the
project's audio, the bundled modules and any folder you add. Drop a file onto a track's lane to put it
there (snapped to the beat), or below the tracks for a new track; files from the desktop drop the same
way, and File > Import Audio (Cmd-I) does it from a file dialog. Audio other than WAV is converted to
a WAV in the project's audio folder.

In the app code, a section of the library is a `LibrarySection` (app/Source/LibrarySection.h)
registered with `LibraryView::addSection`; drags carry a `LibraryItem` (LibraryItem.h), which every
drop target reads with `LibraryItem::fromDrag`, and `LibraryItemList` is the ready-made list with
badges, stars and the right-click menu.

## The file format

```json
{
  "id": "my-mix",
  "name": "My mix",
  "description": "Mixer on the right, log at the bottom.",
  "regions": {
    "left":   { "open": false, "size": 300, "views": [],                    "active": "" },
    "right":  { "open": true,  "size": 520, "views": ["mix"],               "active": "mix" },
    "bottom": { "open": true,  "size": 240, "views": ["log", "devices", "editor"], "active": "log" }
  },
  "floating": [ { "view": "some.extension/tuner", "open": true, "x": 900, "y": 120, "w": 320, "h": 200 } ]
}
```

- `id`: lower-case letters, digits and dashes.
- `regions`: `left`, `right` and `bottom`. `views` lists the region's tabs in order, `active` the one showing,
  `size` the width (rails) or height (bottom dock) in pixels, `open` whether the region is showing.
- `floating`: views that float, with their position and size in pixels from the window's top-left corner.
- A view a layout doesn't mention goes where it asks to and starts closed. A view the layout names but that
  isn't installed keeps its place, so the layout still works when the extension comes back.
- `tracks`: how track headers look (below).

## Track headers

Every track is a row with the same structure: a **header** with its controls beside a **lane** with its
clips. A layout's `tracks` decides the rest:

```json
"tracks": {
  "header": "right",
  "width": 280,
  "height": 64,
  "elements": [
    { "id": "name",   "row": 1, "align": "fill" },
    { "id": "solo",   "row": 1, "align": "right" },
    { "id": "mute",   "row": 1, "align": "right" },
    { "id": "volume", "row": 2, "align": "fill" },
    { "id": "meter",  "row": 1, "align": "left" }
  ]
}
```

- `header`: `"left"` or `"right"` of the lanes.
- `width`: the header's width in pixels (120 to 900).
- `height`: the height of a track that hasn't been given its own (24 to 600).
- `elements`: the controls the header shows. Each goes in a `row` (1 is the top), aligned `left` (placed from
  the left in list order), `right` (from the right in list order) or `fill` (shares what is left of the row).
  `width` overrides the control's usual width. A control that isn't listed doesn't show.
- A row that doesn't fit a track's height hides, so a short track keeps just its first row, and a control that
  doesn't fit its row hides too.

| Element | Control | Usual width |
| --- | --- | --- |
| `name` | The name (double-click to rename) | 118 |
| `clock` | The clock the track follows | 52 |
| `arm`, `mute`, `solo` | Record arm, mute, solo | 28 each |
| `volume` | Volume slider | fills |
| `input` | What it records and hears | 104 |
| `monitor` | Monitoring: off, auto, on | 88 |
| `instrument` | The instrument (tracks that hold MIDI) | fills |
| `fx` | Opens the track's devices | 40 |
| `edit` | Opens its plugin windows | 36 |
| `remove` | Removes the track | 24 |
| `kind` | The track's kind, in its colour | 60 |
| `meter` | A level meter on the header's `left` or `right` edge | 5 |

Groups (Main included) get a row of their own in the track list, laid out from the same `elements`: name,
`mute`, `solo` (solos every track inside), `volume` (the group's main fader), `fx` and `meter`. Elements only
tracks have keep their place empty, so group and track controls line up. A fold arrow leads the first row.
Drag a track or group by its header or name to move it: onto a group to put it inside, between rows to place
it there, below the last row to take it out of every group. Cmd- or Shift-click headers to select several and
press Cmd-G to group them.

Right-click a header's empty space for its menu: **Height** (small, medium, large, extra large, or every track
this height), and **Track header**, which moves the header to the other side and shows, hides, aligns or
re-rows each control. Drag the bottom edge of a header to set that track's height. Heights belong to the
project (they are saved in its `project.json` under `ui`), and the rest belongs to the layout in use.

## The API

| Method | |
| --- | --- |
| `layout.list` | The layouts there are, the one in use, and whether it has been changed since it was picked. |
| `layout.get` | A layout with everything filled in; without an id, the one in use with its changes. |
| `layout.set` | Switches the window to a layout at once. Works in show-safe mode. |
| `layout.save` | Writes a layout to the user's folder; `activate` also switches to it. |
| `layout.remove` | Removes a user layout. |
| `layout.check` | Checks a layout without saving it. |

The `layout.changed` event fires when the layout in use changes, including when the user moves something.
Extensions need the `layout` permission, and can ship layouts with `"layouts": ["layouts/live.json"]` in their
manifest (see [EXTENSIONS.md](EXTENSIONS.md)).

```sh
signalbox layout set headers-right
```

## Where layouts live

- Built in: [layouts/](../layouts/), compiled into the app.
- Yours: `~/.signalbox/layouts/<id>.json`. **View > Layouts > Save Layout As...** writes one;
  **Show Layouts Folder** opens the folder.
- The layout in use, with every change you make to it, is kept in `~/.signalbox/layout.json` and comes back the
  next time you start Signalbox. **Reset** in the Layouts menu puts it back the way the preset has it.

## Prior art we follow

- VS Code's views and view containers: a fixed main area, named regions, and views that built-ins and
  extensions declare the same way with a default place the user can change.
- JetBrains tool windows: every panel can dock left, right or bottom or float, and arrangements are saved as
  named layouts.
- Reaper's screensets and WALTER: whole-window arrangements as saved sets, and the track header as data.
- Docking libraries such as Dockview and Golden Layout: the layout is one JSON document.

## Roadmap

1. Regions, views, the modal and saved layouts (this page).
2. Track headers (above).
3. The API and extension layouts (above).
4. Extension views (above).
5. Next ideas: vertical versions of the mixer and device chain for the side rails, and native (non-web)
   views for extensions.
