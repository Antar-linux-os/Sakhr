# الخلفيات التي يجيء بها الإصدار

Six pictures Yahia sent for the Home edition on 13 December 2026, resized to
2560x1440 with the extra height filled from each picture's own edge colours so
the artwork is untouched. They are choices beside the emblem, never the default:
the emblem stays the wallpaper a machine starts with.

They are one directory and one line in the top-level CMakeLists
(`install(DIRECTORY data/wallpapers ...)`), and the picker builds its row from
whatever it finds here (`assets::shippedWallpapers()`), so taking them out is
deleting this directory and that line. Nothing else names them, and nothing in
the code carries a list of their names.

If the person says one of these is not his own work, it comes out: remove the
file, and the row loses one picture without any other change.
