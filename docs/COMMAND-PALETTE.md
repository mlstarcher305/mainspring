# Command palette

**Cmd-Shift-P** (View > Command Palette) opens a search box over the window. Type a few letters of what
you want and press Return. It lists:

- every menu command, with its shortcut and greyed out when it can't be used right now;
- every view, as Show or Hide (extension panels included);
- every layout;
- every marker, as "Go to ...".

Matching is loose: the letters only have to appear in order, so `bnc` finds Bounce Selection and
`cnt` finds Count-In. Word starts and letters that sit together rank higher. Typing a group name
narrows the list (`view mix`, `layout`). Up and Down move through the matches, Escape closes it.

Anything an extension adds as a view or a layout shows up here without extra work. The matcher is
`fuzzyScore` in `engine/include/signalbox/Fuzzy.h`.
