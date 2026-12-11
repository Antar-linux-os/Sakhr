# صخر — how the tree is laid out

Milestone 1 is the shell only: the panel, the start menu, the quick settings and
the desktop icons, in C++ with Qt6 Widgets, over CMake. This note is for whoever
picks up milestone 2.

## Why C++ and not the Python prototype

`sakhr_panel.py` was the measurement harness. It proved the numbers (58–62 MB of
shell, a 5 ms menu) and it is not shipped: PyQt6 drags the CPython runtime into
every session. The same surfaces are rebuilt here in C++ against the distro's own
Qt, which is what the plan's 22 MiB of Qt6 assumes.

## Modules

One static library per surface, so nothing has to link the whole shell:

| Target | Source | Owns |
| --- | --- | --- |
| `sakhr_core` | `src/core/` | `SettingsStore`, the palette, the vector glyphs, the single-instance socket, the X11 Super grab |
| `sakhr_panel` | `src/panel/` | the bottom strip: clock, date, running-window button, tray, start button |
| `sakhr_startmenu` | `src/startmenu/` | the popup menu, its search, and the `.desktop` catalog |
| `sakhr_quicksettings` | `src/quicksettings/` | the effects switch, weak-device mode, the transparency slider |
| `sakhr_desktop` | `src/desktop/` | the background and the right-hand icon column |
| `sakhr-shell` | `src/main.cpp` | wires the five together and owns the process |

`src/apps/` holds the two slots that join later, each an empty directory with a
note: `filemanager/` (plan section 4, milestone 3) and `settings/` (milestone 2).
Both will link `sakhr_core` and nothing else, which is the whole point of the
split: the file manager must not depend on the panel.

## State

One file, `~/.config/sakhr/settings.conf`, read and written only through
`SettingsStore`. Every surface listens to it, so a switch flipped in the quick
settings changes the panel's transparency before the popup closes, and the
Settings app that joins later gets the same behaviour for free.

Weak-device mode is the one setting that overrules others: while it is on,
effects read as off and transparency reads as 0, so nothing has to remember to
check both.

## Window decorations

Sakhr draws its own windows; every other window on the machine is decorated by
the window manager. So that frame comes from us as data, not code: one
openbox-3 theme in `data/themes/Sakhr/openbox-3/` that both labwc (Wayland) and
openbox (X11) read, in the shell's grey palette, with the concept's three dots
at the left end of the title bar (`titleLayout NMCL`), the title right-aligned,
and an active and an inactive pair. The three dots are identical 12x12 rounded
square xbm masks, minimise, maximise and close from left to right, coloured per
state from `themerc`.

The session files put it in force: `data/sakhr-session` starts labwc with
`data/labwc` as its config and openbox with `data/openbox/rc.xml`, so the theme
and the Super binding are the session's without touching the user's own files.
`tools/check-assets.py` checks the theme keys, the masks and both configs, and
the workflow also renders a real decorated window under openbox.

## The wallpaper and the start button

Both are one picture, `data/wallpaper.jpg`, loaded at runtime through
`core/assets.cpp`: it is a file so it can be replaced without a rebuild, and
`SAKHR_WALLPAPER` overrides the path outright. The desktop fills itself with the
picture's own corner colour and draws the emblem centred at 72% of the screen
height, so the emblem sits on its field with no seam; the panel's start button
is the same picture at 34 px. Neither is drawn in code, which is the point.

## The Super key

Wayland gives global keys to the compositor, so the shell cannot grab Super
there. The session file binds it in `data/labwc/rc.xml` and the press comes back
as `sakhr-shell --toggle-menu` over a local socket (`ShellIpc`). On X11 the shell
grabs bare Super itself (`SuperKeyGrab`, only when built with X11), so Super plus
another key still reaches the window manager.

## What is real in milestone 1

Real: the panel and its Arabic clock and date, the menu opening on Super, the
search over the machine's own `.desktop` files, "all applications", the quick
settings writing to disk, weak mode's first-run detection, the icon column, RTL
throughout, the settings file.

Stubbed, deliberately:

- the three session buttons only report what was asked; power goes through
  logind in milestone 2, never a raw `exec`;
- the volume slider moves and remembers nothing: there is no mixer yet;
- "recent files" and "tools" rows are inert;
- a desktop icon prints its label instead of launching anything;
- the panel is an ordinary frameless window, not yet a `wlr-layer-shell`
  surface: that arrives with the session work, and it is why the panel is drawn
  with `BypassWindowManagerHint`.

## Starting applications

`src/core/launcher.cpp` is the only place that turns a request into a process.
The start menu emits an entry id, the desktop icons emit a command, and both go
through `Launcher::launchApplication`:

- a `.desktop` id is resolved in the XDG application directories and its `Exec`
  is read; anything else is treated as a command line;
- the field codes (`%f %F %u %U %i %c %k` and the deprecated `%d %D %n %N %v %m`)
  are dropped, because the shell passes no files;
- `Terminal=true` runs the command inside the session's terminal
  (`SAKHR_TERMINAL`, else `sakhr-terminal`, `qterminal`, `foot`, `xterm`, ...);
- the program is resolved to an absolute path first, so a missing binary is a
  logged failure and never a crash;
- the process is started detached, so the application outlives the shell and
  closing the shell does not close the applications.

`--launch-dry-run` prints the resolution without starting anything and
`--launch` starts it; the build checks both, and they call the same code the
menu and the icons call.
