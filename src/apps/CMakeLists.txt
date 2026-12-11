# Slots for the applications that join the shell after milestone 1. Each one
# will be its own target linking sakhr_core (theme, glyphs, settings), so it
# inherits the shell's look without depending on the panel.
#
#   filemanager/  -> target sakhr-filemanager   (plan section 4, milestone 3)
#   settings/     -> target sakhr-settings-app  (plan section 2, milestone 2)
#
# The Settings app needs nothing beyond Qt and sakhr_core, so it is built
# wherever the apps slot is built.
add_subdirectory(settings)
