# Zooming and scrolling the timeline

The arrange view (the tracks and their lanes) zooms in time around whatever
you point at, the way most DAWs do.

| Do this | Over | It |
| --- | --- | --- |
| Cmd + wheel (Ctrl on Windows and Linux) | anywhere on the timeline | zooms in (wheel up) or out (wheel down) around the pointer |
| Alt (Option) + wheel | anywhere on the timeline | zooms the same way, for mice where Cmd + wheel is taken |
| Wheel | the ruler, the marker lane or the chord lane | zooms around the pointer |
| Wheel | the tracks | scrolls the track list up and down |
| Shift + wheel, or a sideways swipe | anywhere on the timeline | scrolls earlier or later in time |
| Pinch | anywhere on the timeline | zooms around the pointer (trackpad) |
| Cmd-= (or Cmd-+), Cmd-- | | zooms in or out around the playhead (View > Zoom In, Zoom Out) |
| Cmd-0 | | fits the whole song (View > Zoom to Fit) |

A pointer over the track headers zooms around the nearest edge of the lanes.
A trackpad zooms in proportion to how far your fingers move, and stops when
they lift (the coasting after a swipe doesn't keep zooming). The keyboard
shortcuts can be changed in Settings > Shortcuts.

The piano roll and the audio editor have their own zoom with the same
Cmd + wheel and pinch gestures.

## For agents

The rules live in `app/Source/TimelineWheel.h` (`wheel::decide`), a plain
function with no window, tested in `tests/wheel_tests.cpp` (CTest
`engine.wheel`). `ArrangeView::timelineWheel` applies its answer: every lane
component (ruler, markers, chords, track and group rows, and the empty space
below the tracks) sends its wheel events there, and `mouseMagnify` to
`ArrangeView::zoom`. Zoom is limited to 2 to 800 pixels per second.
