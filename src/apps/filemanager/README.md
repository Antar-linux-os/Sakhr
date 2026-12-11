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

## What this slice does not have

- No tabs and no breadcrumb yet. The path is a field you can type into, not a
  crumb trail, and there is one view per window. The roadmap's week 3 slot wants
  both.
- The search is a filter over the folder you are in. Searching file contents, and
  searching below the current folder, are not here.
- Drag and drop works into the open folder (the engine's own drop handling).
  Dropping onto a subfolder icon is not wired: that needs libfm-qt's `DndDest`,
  which comes with its `FolderView`, not with the model.
- The devices list is the local disk only. Volumes and mounts are the engine's to
  enumerate, and that is not connected yet.
- No thumbnails are drawn in the frames because the build machine has no
  thumbnailer; the code asks the model for one and draws it when it comes back.
- No context-menu entries from `Fm::FileMenu` (open with, compress, and the rest).
  The menu is a short one of our own.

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
