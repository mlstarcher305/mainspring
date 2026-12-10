# Example track kinds

Each folder here is a track kind package: a `signalbox-kind.json` and the files it uses. Copy a folder into
`~/.signalbox/kinds/` and call `kinds.reload` (or restart Signalbox) to use it. [docs/TRACK-KINDS.md](../../docs/TRACK-KINDS.md)
explains the format.

| Kind | What it shows |
| --- | --- |
| [tape](tape/) | A different audio track, written without touching the core: a Faust insert that saturates, wobbles and softens, its own mixer strip (Level, Drive, Wow, Tone, Pan, Mute) and its own colour. |

The bundled audio, MIDI and signal kinds are in [kinds/](../../kinds/), in the same format.
