# Mixer demo (M8) on a Mac

What this shows: buses, sends, automation that follows a track's clock, a synth parameter moving over time,
and an export of the mix and stems, all driven from a script through the public API, with the app's Mixer
window following along.

You need Node.js 22 or newer. Run from the unzipped `Mainspring` folder.

1. Open **Mainspring.app**, then click **Mixer** in the toolbar. Keep the Mixer window where you can see it.
2. In Terminal:

   ```
   node examples/api/mixer-demo.mjs
   ```

   It makes a new project with a bass line and chords, adds an **Echo** bus (with a Faust echo when the
   build has Faust), sends the keys to it, fades the keys in over two bars and opens the bass synth's tone
   over eight, then plays for about 19 seconds. Watch the Keys fader rise (green means automated) and the
   meters move.
3. It then exports to `~/Music/Mainspring mixer demo/`: `mixer-demo.wav` plus one file per track and bus.
   Drag the stems into any DAW at 0:00 together and they add up to the mix.
4. Try it by hand: in the Mixer window choose a bus on another send, change a bus effect (click a slot on a
   bus strip: the starter Faust effects are listed), press **Export...** with **Stems** ticked.
5. Turn off **auto** on the Keys strip: the fade stops and the fader stays where you put it.

Headless (no app): run `./mainspringd`, then the same script. `node examples/api/mixer-demo.mjs /some/folder`
exports somewhere else.
