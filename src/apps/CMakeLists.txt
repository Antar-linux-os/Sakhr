# Slots for the applications that join the shell after milestone 1. Each one
# will be its own target linking sakhr_core (theme, glyphs, settings), so it
# inherits the shell's look without depending on the panel.
#
#   filemanager/  -> target sakhr-filemanager   (plan section 4, milestone 3)
#   settings/     -> target sakhr-settings-app  (plan section 2, milestone 2)
#
# The file manager is the first one to land; it needs the libfm-qt engine, so
# the root CMakeLists decides whether it is built on this machine at all.
if(SAKHR_FILEMANAGER_ENABLED)
    add_subdirectory(filemanager)
endif()

add_subdirectory(settings)

# المتجر: a thin window over apk.
add_subdirectory(store)

# مدير المهام: the machine's processes, read from /proc.
add_subdirectory(taskmanager)
add_subdirectory(lock)
# سلة المهملات: a window over the freedesktop trash the file manager deletes into.
add_subdirectory(trash)
