# مدير الملفات / The file manager

Empty slot. The plan puts the file manager in milestone 3 (section 4 of
`PLAN.md`): browsing, operations and tabs first, then search, previews,
archives and drives.

When it starts, it becomes the CMake target `sakhr-filemanager`, a Qt6 Widgets
program that links `sakhr_core` for the palette, the vector glyphs and
`SettingsStore`, and reuses the panel's RTL conventions. It does not link
`sakhr_panel`, `sakhr_startmenu`, `sakhr_quicksettings` or `sakhr_desktop`.
