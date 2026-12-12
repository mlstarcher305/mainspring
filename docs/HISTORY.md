# Undo history

Every edit is a named step: "Move clip", "Quantize", "Volume". Up to 200 steps are kept while a project
is open. Opening or starting a project empties the history.

## In the app

- **Cmd-Z** and **Shift-Cmd-Z** undo and redo one step. The toolbar buttons' tooltips name the step.
- **Edit > Undo History**, or a right-click on the Undo or Redo button, lists the steps: what was undone
  at the top, a tick at where the project is now, and below it the steps that can be undone, newest
  first. Pick any step to go straight to it.

A drag, or a run of small moves on one control inside a second, counts as one step.

## API

- `project.history` returns `{ "undo": [...], "redo": [...] }`. `undo` is oldest first, so its last
  entry is the step `project.undo` takes back. `redo` starts with the next step to redo.
- `project.undo { "steps": 3 }` and `project.redo { "steps": 2 }` go several steps in one call and
  return the history with `done`, the number of steps taken.

```sh
signalbox project history
signalbox project undo --steps 3
```

## For agents

An agent's edits go into the same history as the person's. After a batch of changes, read
`project.history` to see how many steps the batch made, and offer `project.undo` with that count as
the way back. Group calls that belong together when you can: a single method such as
`clips.quantize` is one step however many notes it moves.
