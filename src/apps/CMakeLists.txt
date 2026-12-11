# Slots for the applications that join the shell after milestone 1. Each one
# will be its own target linking sakhr_core (theme, glyphs, settings), so it
# inherits the shell's look without depending on the panel.
#
#   filemanager/  -> target sakhr-filemanager   (plan section 4, milestone 3)
#   settings/     -> target sakhr-settings-app  (plan section 2, milestone 2)
#
# They are deliberately empty here: milestone 1 is the shell only.

add_subdirectory(settings)
