# Two targets live here: the placeholder window the frame probe drives
# (sakhr-settings, main.cpp) and the real Settings app (sakhr-settings-app,
# app-main.cpp). The placeholder stays until the real app can host the probe.

qt_add_executable(sakhr-settings main.cpp)

target_link_libraries(sakhr-settings PRIVATE sakhr_core)

install(TARGETS sakhr-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

<<<<<<< HEAD
qt_add_executable(sakhr-settings main.cpp)

target_link_libraries(sakhr-settings PRIVATE sakhr_core)

install(TARGETS sakhr-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
=======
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

if(SAKHR_LIBFM_QT_VERSION)
    target_compile_definitions(sakhr-settings-app PRIVATE
        SAKHR_LIBFM_QT_VERSION="${SAKHR_LIBFM_QT_VERSION}")
endif()

target_link_libraries(sakhr-settings-app PRIVATE
    sakhr_core
    sakhr_ui
    Qt6::Widgets)

install(TARGETS sakhr-settings-app RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
