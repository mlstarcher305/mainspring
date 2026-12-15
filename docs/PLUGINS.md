# Plugins

A plugin in Signalbox is anything that makes or changes sound in a slot,
whatever its format: Signalbox's own (the built-in Synth, Drum Machine and
Click, and the bundled Faust and WebAssembly instruments and effects) and
third-party VST3 plugins, Audio Units and CLAP plugins. The Library and the
slot menus list them together, with the maker and format beside each, and
**Settings > Plugins** manages them: its **Signalbox** tab holds Signalbox's
own (switch them on or off, open their folder, remove ones you added), and
the **AU, VST3 and CLAP** tab holds what the scan found.

Things that change how Signalbox and its tracks work (programs, track types,
drivers, views, themes, layouts) are extensions, managed in Settings >
Extensions. A track type never owns a sound: a new MIDI track starts with the
default instrument, a plugin like any other.

## Finding plugins

Library > Plugins lists every scanned plugin. Search matches name, vendor,
category, format and tags; every word must match ("demo comp"). Group by
vendor, category, format or type, or list A to Z. Show all, instruments,
effects, favorites, recently used, or the ones you turned off.

- Drag a plugin onto a track, a device card or a mixer slot.
- Double-click puts it on the selected track: an instrument replaces the
  instrument, an effect goes in the first free insert.
- Click the star to make it a favorite (shared with the rest of the library).
- Right-click: add with a preset, tags, turn off, show the file, scan again,
  details.

The slot menus list recently used plugins first and put long lists in one
submenu per vendor.

## Settings > Plugins

- **Installed**: every scanned plugin in a sortable table. Switch one off to
  leave it out of the library and the slot menus; projects that use it still
  load it.
- **Problems**: plugins a scan blocked, with what happened (crashed, hung,
  opened but held nothing usable), when, and how many tries. Try selected
  again or try all again after updating a plugin.
- **Formats and folders**: turn VST3, Audio Units or CLAP on or off (off = not
  scanned and not listed). Search the standard folders or not, and add extra
  folders (an external drive, a portable folder, your own builds). Audio
  Units have no folders: macOS lists every installed Audio Unit itself.
- **Scan for new plugins** checks only new or changed files. **Rescan
  everything** forgets earlier results, blocks included, and checks all.
  A scan also drops plugins that were uninstalled.

## CLAP plugins

[CLAP](https://cleveraudio.org) is an open plugin format (MIT licence); many
free and commercial instruments and effects ship as `.clap` files. Signalbox
finds them in the standard folders (`~/Library/Audio/Plug-Ins/CLAP` and
`/Library/Audio/Plug-Ins/CLAP` on macOS, `~/.clap` and `/usr/lib/clap` on
Linux, plus anything in `$CLAP_PATH`) and in your extra folders. After a scan
they sit beside VST3s and Audio Units everywhere: the library, the slot
menus, Settings > Plugins, favorites, presets. One `.clap` file can hold
several plugins; each is listed on its own.

What works: stereo and mono instruments and effects, notes (CLAP note events
or MIDI, whichever the plugin takes), parameters as knobs on the device card
(a stepped parameter with up to 32 named steps becomes a drop-down), so
automation, modulation and MIDI learn work as for any device; state saved
with the project; reported latency; the track's own tempo, meter and
position.

Not yet: the plugin's own window (the device card is its interface), extra
inputs such as a sidechain, per-note expression, and running in its own
process (a CLAP plugin always runs inside Signalbox; scanning still happens
in the helper process, so a plugin that crashes while it is scanned is
blocked like any other).

For agents and scripts there are two ways to load one:

```sh
# Any plugin the app's scan found, whatever its format (desktop app):
signalbox slots set t1 1 plugin --plugin-id "<identifier>"
# A CLAP plugin straight from its file; also works in the headless signalboxd:
signalbox slots set t1 1 clap --path ~/.clap/Reverb.clap --plugin-id com.example.reverb
```

`--plugin-id` is the plugin's CLAP id; left out, the file's first plugin
loads. Kind `clap` is refused for callers on another computer and for
extensions, because a plugin is a native program. `session.hello` lists the
capability `clap` when the build has CLAP hosting (CMake option
`SIGNALBOX_WITH_CLAP`, on by default).

Code: `clap/` (the host, no JUCE: `signalbox/ClapModule.h`),
`app/Source/ClapFormat.*` (how the scanner and catalog see CLAP files).
Tests: `clap.host` (two test plugins in `tests/clap/TestPlugins.cpp`) and
the CLAP checks in `host.plugins`.

## Presets

A plugin slot's menu has Presets: the plugin's own factory programs (when it
runs in Signalbox's process), presets you saved, Save preset... and Show
presets folder. Presets are JSON files in
`~/.signalbox/presets/<vendor> - <plugin>/<name>.sbpreset` holding the
plugin's state, so a preset saved from the VST3 also shows for the AU.

## Files

- `plugins.xml` in the app data folder: the scan cache and block list
  (JUCE KnownPluginList).
- `~/.signalbox/plugins.json`: turned-off plugins, failure reasons, recents
  and use counts, formats, folders, browser view settings.
- `~/.signalbox/library.json`: favorites and tags (shared library store).

Code: app/Source/PluginScanner.*, PluginCatalog.*, PluginBrowserView.*,
PluginSettingsPage.*. The self-test (`host.plugins`) covers failure reasons,
retry, format skipping, and the catalog surviving a restart.
