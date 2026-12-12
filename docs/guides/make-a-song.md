# Make a simple song

A first song in Signalbox, start to finish, with only what ships in the app:
drums, a synth part, maybe a recorded or imported audio part, a reverb, and a
WAV file at the end. Keys are for macOS (Ctrl instead of Cmd elsewhere).

1. **New project.** File > New (Cmd-N). You get one audio track and one MIDI
   track on clock A.
2. **Tempo.** Double-click the BPM number in the second toolbar row, type a
   tempo, press Return. Drag it up or down for whole BPM.
3. **Drums.** Track > New Drum Track (Cmd-Shift-D). Double-click the drum
   track's lane at bar 1 to make a one-bar clip, then double-click the clip to
   open the piano roll. The rows are named (Kick, Snare, Closed hat ...).
   Double-click to add a hit, double-click a hit to remove it. Hits past the
   clip's end make the clip longer.
4. **A synth part.** On the MIDI track, click the instrument button (it says
   *synth*) and pick **Simple Synth** under Built-in for a fuller sound. Make
   a clip the same way and draw notes, or arm the track (**R**), press Record
   and play a MIDI keyboard.
5. **Audio (optional).** Drag an audio file onto the audio track, or
   File > Import. To record, pick the input on the track (In 1 ...), arm it,
   press Record. Turn on the metronome (Shift-K) to play along with; it is
   left out of exports. Transport > Count-In gives you a bar or two of
   clicks before recording starts ([Recording](../RECORDING.md)).
6. **Arrange.** Click a clip, Cmd-C, click the ruler where it should go,
   Cmd-V. Each Cmd-V lays another copy right after the last one. Cmd-D puts a
   copy right after the clip itself; Delete removes.
   **Split, join, bounce.** Shift-click adds clips (on any track) to the
   selection. Cmd-E splits the selected clips at the playhead; with a range
   dragged across empty lanes, it cuts every clip on those tracks at both
   edges. Press C for the split tool: clicking a clip cuts it there (and the
   other selected clips at the same moment). Cmd-J joins the selected clips
   on each track into one (MIDI notes merge; audio is rendered with its
   fades and gain, gaps become silence). Edit > Bounce Selection to New
   Track (Cmd-Shift-B) renders the range or the selected clips to audio and
   mutes the source; Bounce Selection in Place (Cmd-Alt-B) puts the audio on
   the same track. All of it undoes in one step.
   Clips, notes, the loop and markers snap to the grid. The magnet button in
   the toolbar (Cmd-4) turns snapping off and on; the menu beside it picks
   the grid (Adaptive follows the zoom, or Bar, 1/4, 1/8, 1/16, triplets).
   Hold Alt (Option) while dragging to place something freely just once.
7. **Loop while you work.** Drag across the top half of the ruler to set a
   loop, or select a clip and press Cmd-L. Space plays and stops.
   Right-click the ruler for **Add marker here**, the loop's start and end,
   and more; right-click a clip or an empty lane for what you can do there
   (see [Right-click menus](../CONTEXT-MENUS.md)).
8. **Mix.** The mixer button (top right) opens the faders. Click an empty slot
   on a strip (or **FX** on the track) and choose **Reverb**, **Tempo Delay**,
   **EQ** or **Compressor** under Built-in.
9. **Save.** Cmd-S. A project is a `.signalbox` folder; its recordings are
   inside it.
10. **Reopen.** File > Open Recent.
11. **Export.** File > Export Mix (Cmd-Shift-E), pick a name. The whole song
    plus two seconds of tail is written as a 24-bit WAV, and the file is shown
    in Finder. Stems and other formats are in the mixer's Export button.
