# The file manager: our window on the libfm-qt engine (PLAN.md section 4).
#
# libfm-qt is found through pkg-config, which is how the distro ships it: there
# is no CMake package for it. It is a Qt 6 library, so this target needs a Qt
# that libfm-qt was built against, which is why the CI job for it runs in a
# Debian trixie container rather than on the runner's own Ubuntu.

pkg_check_modules(FMQT6 REQUIRED IMPORTED_TARGET libfm-qt6)
# libfm-qt's headers include glib directly, but its pkg-config file does not
# list glib as a requirement, so it has to be asked for here.
pkg_check_modules(FMQT6_DEPS REQUIRED IMPORTED_TARGET glib-2.0 gio-2.0 gio-unix-2.0)
find_package(Qt6 REQUIRED COMPONENTS Test)

qt_add_executable(sakhr-filemanager
    main.cpp
    filemanagerwindow.cpp filemanagerwindow.h
    chrome.cpp chrome.h
    iconview.cpp iconview.h
    selftest.cpp selftest.h
    tokens.h)

# libfm-qt's pkg-config file says -I/usr, but its headers are installed one
# level down (/usr/include/libfm-qt6/core/folder.h), so the directory that
# holds core/ has to be on the path explicitly. This is why the engine's own
# headers are included as "core/..." in this target.
# Qt's `signals` keyword is a macro, and glib's gdbusintrospection.h has a
# struct member called signals. libfm-qt is built with the keywords off, so
# this target is too: every signal here is written Q_SIGNALS / Q_EMIT.
target_compile_definitions(sakhr-filemanager PRIVATE QT_NO_KEYWORDS)

target_include_directories(sakhr-filemanager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
foreach(fmqtdir ${FMQT6_INCLUDE_DIRS})
    target_include_directories(sakhr-filemanager PRIVATE ${fmqtdir}/libfm-qt6)
endforeach()

# sakhr_core carries the palette, the vector glyphs and the settings store, so
# the window is drawn with the shell's own hand and links nothing of the panel.
target_link_libraries(sakhr-filemanager PRIVATE
    sakhr_core
    sakhr_ui
    PkgConfig::FMQT6
    PkgConfig::FMQT6_DEPS
    Qt6::Widgets
    Qt6::Test)

install(TARGETS sakhr-filemanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The entry the launchers read, and the mark its Icon= names. Without the icon
# file Icon= resolves to nothing and the panel and the start menu draw the
# neutral mark, which is how a finished app looks unfinished.
install(FILES ${CMAKE_SOURCE_DIR}/data/sakhr-filemanager.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# The SVG for themes that can render it, and a PNG at every size the panel and
# the launcher ask for. The PNGs are not belt and braces: Qt reads an SVG icon
# only where its SVG image plugin is installed, and this tree must not draw the
# neutral mark because a plugin is missing.
install(FILES ${CMAKE_SOURCE_DIR}/data/icons/hicolor/scalable/apps/sakhr-filemanager.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
foreach(size 24 32 48 64 128 256)
    install(FILES ${CMAKE_SOURCE_DIR}/data/icons/hicolor/${size}x${size}/apps/sakhr-filemanager.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()
