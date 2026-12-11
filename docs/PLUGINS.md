# Plugins

"Plugins" in Signalbox means third-party VST3 plugins and Audio Units.
Everything else people add (track types, Faust and Wasm sounds, themes,
extensions) is an extension, managed in Settings > Extensions.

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
- **Formats and folders**: turn VST3 or Audio Units on or off (off = not
  scanned and not listed). Search the standard folders or not, and add extra
  folders (an external drive, a portable folder, your own builds). Audio
  Units have no folders: macOS lists every installed Audio Unit itself.
- **Scan for new plugins** checks only new or changed files. **Rescan
  everything** forgets earlier results, blocks included, and checks all.
  A scan also drops plugins that were uninstalled.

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
