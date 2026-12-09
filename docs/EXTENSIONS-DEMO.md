# Extensions demo (M6) on a Mac

What this shows: a step sequencer that is not part of Mainspring runs as its
own process, edits the music through the public API, has its own web panel,
reloads when its code changes, and can be killed without the music stopping.

You need Node.js 22 or newer (`brew install node`, or nodejs.org). Run these
from the unzipped `Mainspring` folder.

1. Open **Mainspring.app** (or run `./mainspringd` in Terminal for the
   headless version with a demo project).
2. Install the sequencer:

   ```
   node mainspring-ext.mjs install extensions/step-sequencer
   ```

   It prints `running` and a panel link. A track called "Step sequencer"
   appears with a drum pattern on the built-in synth.
3. Open the panel link (http://127.0.0.1:7400/extensions/org.mainspring.step-sequencer/)
   in a browser. Press Play. Tap squares to change the pattern while it plays.
4. Watch it work: `node mainspring-ext.mjs logs` in a second Terminal tab.
5. **Kill it while it plays:** `pkill -9 -f step-sequencer/main.js`.
   The music keeps going. The log shows it was killed and restarted half a
   second later, and the panel still has your pattern.
6. **Hot reload:** edit `extensions/step-sequencer/main.js` (change the text
   in a `console.log` line) and save. The log shows `files changed,
   reloading` and the panel reloads.
7. **Faust:** the panel's sound menu has "Faust drums", which sends the Faust
   code in `panel/drums.dsp` through the API. It needs a build with Faust
   instruments (the starter-modules work); otherwise stay on the built-in synth.
8. From your phone: start the phone remote as in API-DEMO.md. Installed
   extensions are listed at the bottom with an Open link.

To remove it: `node mainspring-ext.mjs uninstall org.mainspring.step-sequencer`
(the track stays in the project). Writing your own: see EXTENSIONS.md.
