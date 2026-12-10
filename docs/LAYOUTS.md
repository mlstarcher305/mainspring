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
| `bottom` | The dock under the arrangement. Drag its bar to resize, double-click the bar to close it. |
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
| `log` | What Signalbox has been doing | floating |

Extensions will register views the same way (see the roadmap below), with ids `<extension id>/<view>`.

## Built-in layouts

| id | |
| --- | --- |
| `default` | Mixer, devices and editors share the bottom dock; the log floats. |
| `mixing` | A tall mixer in the bottom dock. |
| `studio` | The bottom dock open on the mixer, the log docked in the right rail. |
| `stage` | Nothing but the tracks, for playing live. Pair it with show-safe mode. |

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
- `tracks` is reserved for how track headers look (next stage).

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
2. Track headers: the header on the left or right of the lanes, which controls show and where they align,
   per-track heights and height presets, stored in a layout's `tracks`.
3. The API and extensions: `layout.*` methods to list, read and switch layouts, and `views` and `layouts` in
   extension manifests.
