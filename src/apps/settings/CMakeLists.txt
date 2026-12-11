# One Settings app, and it is the one every launcher in the distro calls by name:
# the target is built and installed as `sakhr-settings`. The old name,
# sakhr-settings-app, stays as a symlink so anything that already points at it
# keeps working; the shell can drop its two-name fallback.
#
# The placeholder window that used to host the frame probe is gone: the real app
# wears the core FrameWindow, so the probe now drives the window that ships.

# The Settings app (PLAN.md section 2, milestone 2): the concept's window with
# the five categories, three pages that work and three that say what they will
# hold. It reads and writes the same SettingsStore as the panel's quick
# settings, so a value changed in one shows up in the other and in
# ~/.config/sakhr/settings.conf at once.
#
# It needs no engine of its own: Qt and sakhr_core are the whole dependency. It
# still names the libfm-qt version on its About page, which is why the root
# CMakeLists looks that version up and passes it here.

qt_add_executable(sakhr-settings-app
    app-main.cpp
    settingswindow.cpp settingswindow.h
    pages.cpp pages.h
    widgets.cpp widgets.h
    selftest.cpp selftest.h
    tokens.h)

target_include_directories(sakhr-settings-app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# The name the distro calls it by, and the file the launchers point at.
set_target_properties(sakhr-settings-app PROPERTIES OUTPUT_NAME sakhr-settings)

if(SAKHR_LIBFM_QT_VERSION)
    target_compile_definitions(sakhr-settings-app PRIVATE
        SAKHR_LIBFM_QT_VERSION="${SAKHR_LIBFM_QT_VERSION}")
endif()

target_link_libraries(sakhr-settings-app PRIVATE
    sakhr_core
    sakhr_ui
    Qt6::Widgets)

install(TARGETS sakhr-settings-app RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The old name, kept as a symlink for anything that already points at it.
install(CODE "
    set(old \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/sakhr-settings-app\")
    set(new \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/sakhr-settings\")
    if(EXISTS \"\${new}\")
        execute_process(COMMAND \"\${CMAKE_COMMAND}\" -E create_symlink sakhr-settings \"\${old}\")
    endif()
")
