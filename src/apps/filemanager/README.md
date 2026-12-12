# مدير الملفات / The file manager

Our window on the `libfm-qt` engine (PLAN.md section 4). The chrome, the icons,
the tokens and the shortcuts are ours; the folder model, the file operations,
the trash, the mounts and the thumbnails are the engine's.

## What is here

`src/apps/filemanager/`, the target `sakhr-filemanager`:

| File | Owns |
| --- | --- |
| `tokens.h` | every value from the mockup's design tokens, with the token's own name beside it |
| `chrome.*` | the title bar with the three dots, the toolbar (back/forward, path field, search field, menu button), the sidebar, the grid's surface, and the light palette the whole app runs on |
| `iconview.*` | the icon grid: a `QListView` over the engine's model, our delegate, the inline name box |
| `filemanagerwindow.*` | navigation, history, the clipboard, the file operations, the shortcuts, the context menu |
| `selftest.cpp` | the behaviour check the CI runs |
| `main.cpp` | the arguments, the frame composer, the process |

The engine underneath: `Fm::FolderModel` + `Fm::ProxyFolderModel` list, sort and
watch a folder and load thumbnails; `Fm::FileOperation` copies, moves, trashes and
deletes with its own conflict handling; `Fm::FileLauncher` opens a file with
whatever the desktop says owns its type; `Fm::FilePropsDialog` is Alt+Enter.

## Building it

It needs a Qt 6 that libfm-qt was built against, and libfm-qt's own headers:

```
apt-get install build-essential cmake ninja-build qt6-base-dev libgl1-mesa-dev \
                libxkbcommon-dev libx11-dev libfm-qt-dev libglib2.0-dev fonts-noto-core
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSAKHR_FILEMANAGER=ON
cmake --build build
```

`SAKHR_FILEMANAGER` is `AUTO` by default: the file manager is built where
libfm-qt6 is installed and skipped with a status line where it is not, so a plain
shell build needs nothing extra. `ON` turns a missing engine into a configure
error.

Ubuntu 24.04's `libfm-qt-dev` is the Qt 5 library, so the CI job for this target
runs in a `debian:trixie` container. libfm-qt's pkg-config file is also wrong in
two ways that the target works around: it points at `/usr` for headers that live
in `/usr/include/libfm-qt6`, and it does not list glib, which its headers include.
It is built with `QT_NO_KEYWORDS`, and this target is too, because glib's
`gdbusintrospection.h` has a struct member called `signals`.

## Running the check and taking the frames

```
./build/src/apps/filemanager/sakhr-filemanager --selftest /tmp/fm-check
sh tools/filemanager-frames.sh ./build/src/apps/filemanager/sakhr-filemanager /tmp/frames
```

`--selftest` drives the window with real key presses (Ctrl+C, Ctrl+X, Ctrl+V,
Delete, Shift+Delete, F2, Ctrl+Shift+N, F5, Ctrl+F, Alt+arrow, Enter) in a
sandbox home of its own, then looks at the disk: the copy is there, the move left
no source, the trashed file is in `~/.local/share/Trash/files`, the permanently
deleted one is in neither, the rename landed, the folder was made, the refresh saw
a file that arrived behind the window's back, the search hid the rest, and opening
a file reached its default application. It exits non-zero on the first failure.

`--screenshot` renders one frame: the window on the desktop the tokens describe
(flat black with his emblem centred at 700x700, scaled to the frame), with the
window's shadow. `--size` is the frame, `--window-size` the window, `--select` and
`--search` set the state, `--with-delete-dialog` draws the real confirmation over
it, and `--home` points the window at a stand-in home so the frame has files in it.

## Tabs, drops, devices and the menu

- **Tabs** keep their own folder, their own history and their own search. The
  strip only appears when there is a second tab, so a one-tab window is the
  concept exactly. Ctrl+T opens one, Ctrl+W closes it, and clicking a tab brings
  it back to the folder it was left in. The close cross is ours, in the token
  grey, and only on the tab in front or under the pointer. The grid and the engine's model are
  shared, so switching a tab re-lists the folder rather than keeping a second
  copy of it in memory; that is the trade this slice makes.
- **A drop on a folder icon** goes into that folder, not into the one on screen:
  the icon takes a border while the drag is over it, and the engine's file
  operation does the copy or the move. A drop anywhere else is the engine's own
  drop into the open folder.
- **The devices** are the local disk plus every mount the volume monitor reports
  and every real device in the kernel's mount table, filtered to block devices
  and to the places a person mounts a disk. A stick that is plugged in appears,
  one that is pulled out goes.
- **The context menu** on a file or a folder is the engine's own `Fm::FileMenu`:
  open with, compress and extract, properties, and the rest, wired to the same
  file operations the shortcuts use. Its wording comes from libfm-qt's
  translations, so `libfm-qt-l10n` is in the build; without it the menu is
  English. On empty space the menu is ours: new folder, paste, refresh.

## What this slice does not have

- No breadcrumb. The concept draws a typeable path field and that is what is
  here; the roadmap's "breadcrumb" line was written against a different reading
  and is being corrected rather than built twice.
- The search is a filter over the folder you are in. Searching file contents, and
  searching below the current folder, are not here.
- A volume that is not mounted appears muted in الأجهزة and is mounted by
  clicking it, through `Fm::MountOperation`, password prompt included, and the
  window then opens its root. That path is written but the check does not
  exercise it: the build container has no volume to mount, so nothing here
  claims it has been seen working. It needs a machine with a stick in it.
- No thumbnails are drawn in the frames because the build image has no
  thumbnailer. The code asks the model for one and draws it when it comes back,
  so this is the image's limit, not a broken feature.
- The dialogs use one grey line triangle instead of the stock yellow warning
  icon, and the toolbar's surface for their buttons, because red and yellow are
  not in the design.

## The look

The window is the concept's: light grey `#eceef0`, the 34px title bar with the
three 9x9 dots at the trailing end, the 40px toolbar, the 168px sidebar, the 42px
stroke icons and 12px labels on a 78px row pitch. `tokens.h` carries every value
with its token name. Where the concept has no value, the nearest token is used and
the reason is written beside it: the hovered and selected cells, the scrollbar, the
inline name box and the menu. Qt takes whole pixels for fonts, so the token file's
half sizes are rounded up.

Back and forward are mirrored for RTL: back is the chevron pointing right, at the
leading (right) edge, and forward points left beside it.

## Driving the engine

libfm-qt reloads the folders a job touched when it finishes. Asking for another
reload from inside that signal crashes the engine, rarely and in another stack;
`docs/engine-notes.md` has the rule and the pattern this app uses.
