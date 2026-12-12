# Linked clips

Linked clips are MIDI clips that share one set of notes. Write the chorus once, place it four times, and a
fix to any of them is a fix to all four, on any track.

What is shared: the notes, the controller points (CC, pitch bend, pressure) and the loop length.
What stays each clip's own: where it sits, its length, its offset, its name, its lane and whether it is muted.
So two linked clips can show different parts of the same notes.

## In the app

Right-click a MIDI clip in the arrangement:

- **Duplicate after, linked** puts a linked copy right after the clip.
- **Link selected clips** links every selected MIDI clip. The clip you clicked gives its notes to the others.
- **Unlink** lets this clip go its own way with the notes it has now.
- **Select every linked clip** selects all the clips that share this one's notes, on any track, so they can
  be moved, muted or deleted together.

A linked clip shows ∞ before its name. Copies and split pieces of a linked clip are linked too. Editing in the
piano roll, quantizing, recording into the clip or any API call that changes its notes all count as edits to
every clip in the link, and undo takes the change back everywhere.

## From the API

```js
const { link, clips } = await sb.clips.link({
  clips: [{ track: 'keys', clip: 'c1' }, { track: 'keys', clip: 'c4' }, { track: 'pad', clip: 'c9' }],
});
await sb.clips.setNotes({ track: 'pad', clip: 'c9', notes });   // c1 and c4 change too
await sb.clips.unlink({ clips: [{ track: 'keys', clip: 'c4' }] });
```

```sh
signalbox clips link '[{"track":"keys","clip":"c1"},{"track":"keys","clip":"c4"}]'
```

- The first clip listed gives its content to the others. Linking is one undo step.
- If one of the clips is already linked, the rest join its link.
- Linked clips carry the same `link` id in `state.get`. A clip on its own has no `link`.
- Unlinking a clip that leaves one clip alone in a link unlinks that one too.
- Only MIDI clips link. Audio clips already share their file.

## In the project file

Each linked clip has `"link": "k1"` and holds its own copy of the notes, so a file reads the same in a
version that does not know about links. A link id found on a single clip is dropped on load.

## Not yet

- Linked audio clips (shared fades, gain envelope and warp markers).
