# تطبيق الإعدادات / The Settings app

Empty slot. Milestone 2 of the plan (section 7) adds a full Settings window on
top of what the quick-settings popup already writes.

When it starts, it becomes the CMake target `sakhr-settings-app`, links
`sakhr_core` only, and reads and writes the same `SettingsStore`, so a value
changed in the panel's quick settings shows up there and in
`~/.config/sakhr/settings.conf` at once.
