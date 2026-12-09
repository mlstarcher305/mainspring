# Setlist

Performance mode as an extension: a setlist of projects, the next song
preloaded while the current one plays, show-safe, and a stage-sized panel
that works on a phone or tablet. See [docs/PERFORMANCE.md](../../docs/PERFORMANCE.md).

- `main.js` owns the setlist (kept in `~/.signalbox/setlist.json`), opens
  songs with `project.open`, preloads the next with `project.preload`, and
  answers the panel over the message bus (topic `org.signalbox.setlist`).
- `panel/` is the page; `panel/setlist.js` is the list logic both sides use.

Settings in `config.json` (optional): `file` (where the setlist is kept,
relative to this folder or absolute) and `stopBeforeChange` (default true).
