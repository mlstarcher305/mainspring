# Themes

Everything Signalbox draws comes from a theme: a JSON file of named tokens for colours, fonts and sizes.
Switch themes with the **Theme** button, through the API (`theme.set`), or by editing the file of the theme in
use: Signalbox notices the save within a second and redraws.

## Built-in themes

| id | |
| --- | --- |
| `dark` | The default. Every token's default value is its value here. |
| `light` | Light panels for bright rooms. |
| `flare` | A loud example: near-black, magenta and cyan, square corners, monospace type. Copy it to start your own. |

## Making a theme

The quickest way: **Theme > New theme from this one...** writes the theme in use, with every token spelled out,
to `~/.signalbox/themes/my-<id>.json` and switches to it. Open it in an editor, change a colour, save, and
watch the app change.

A theme only needs the tokens it changes. The rest come from its `base` (the dark theme unless you name another):

```json
{
  "id": "ember",
  "name": "Ember",
  "base": "dark",
  "colors": { "accent": "#ff7a1a", "controlFill": "#ff7a1a", "playhead": "#ffd166" },
  "fonts": { "family": "Avenir Next" },
  "metrics": { "radius": 8, "stripWidth": 110 }
}
```

- `id`: lower-case letters, digits and dashes. A file in the themes folder is found by its `id`, not its file name.
- `colors`: `#RRGGBB` or `#RRGGBBAA` (the last two digits are opacity).
- `fonts`: a font family installed on the computer, or `""` for the system font. A family the computer lacks
  falls back to the system font, so a theme made on a Mac still works elsewhere.
- `metrics`: sizes in pixels (font sizes in points).
- `dark`: `true` or `false`, so plugins' and the system's own widgets can match.

If a theme file has a mistake (a typo in the JSON, an unknown token, a colour like `red`), the Theme menu shows
the problem next to its name and the app keeps drawing with the last good version until it is fixed.

## Every token

`theme.tokens` lists them all with their defaults and what each one colours; the authoritative list is
[ThemeTokens.h](../server/include/signalbox/api/ThemeTokens.h). The main groups:

- **Surfaces**: `window`, `panel`, `panelAlt`, `header`, `border`, `field`
- **Text**: `text`, `textDim`, `textOnAccent`
- **Controls**: `accent`, `button`, `buttonOn`, `control`, `controlFill`, `thumb`
- **States**: `mute`, `solo`, `record`, `automation`, `bypass`, `selection`, `show` (show-safe mode), `error`, `warning`
- **Timeline**: `playhead`, `loopRegion`, `ruler`, `gridBar`, `gridBeat`, `gridSub`, `clipMidi`, `clipAudio`, `clipText`
- **Editors**: `note`, `noteSelected`, `velocity`, `waveform`, `envelope`, `keyWhite`, `keyBlack`, `scaleRow`
- **Meters**: `meterBack`, `meterLow`, `meterMid`, `meterHigh`, `meterRms`
- **Clocks**: `clock1` to `clock6`, the colours that mark which clock a track or strip follows
- **Fonts and sizes**: `family`, `monoFamily`, `fontSize`, `smallFontSize`, `titleFontSize`, `radius`, `spacing`,
  `stripWidth`, `trackHeight`, `meterWidth`, `borderWidth`

## From the API

```js
import { connect } from '@signalbox/sdk';
const sb = await connect();
await sb.theme.save({ theme: { id: 'ember', colors: { accent: '#ff7a1a' } }, activate: true });
const { problems } = await sb.theme.check({ theme: draft });   // check before saving
sb.on('theme.changed', ({ active }) => console.log('now using', active));
```

`theme.get` returns a theme with every token filled in, which is what a web panel needs to match the app.
Extensions need the `theme` permission to call `theme.*`.

## Shipping themes in an extension

List the files in the manifest; they appear as `<extension id>/<theme id>` and may name each other as `base`:

```json
{ "id": "org.example.neon", "themes": ["themes/neon.json", "themes/neon-soft.json"], ... }
```

## Adding a token (for Signalbox developers)

Add one line to `ThemeTokens.h` (name, default, description) and draw with `Theme::current().<name>` in the app.
Themes that don't set the new token get its default, so existing themes keep working. Never draw with a literal
colour in app code: every colour should be a token, so themes can reach it.
