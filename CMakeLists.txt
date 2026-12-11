cmake_minimum_required(VERSION 3.16)

project(Sakhr
    VERSION 0.1.0
    DESCRIPTION "Sakhr - the desktop shell for AntarLinuxOS"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The plan's runtime floor is Qt 6.5. The build floor here is 6.4 because the
# oldest Qt that CI and Ubuntu 24.04 carry is 6.4.2, and nothing in this tree
# uses an API newer than that: building on 6.4 is the stricter check.
# Network is here for one thing only: the local socket a second launch uses to
# reach the running shell (QLocalServer/QLocalSocket live in Qt Network).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network)

qt_standard_project_setup()

option(SAKHR_BUILD_APPS "Reserve the build slot for the bundled applications" ON)

# Optional: only the bare Super key grab on an X11 session uses it. On Wayland
# the compositor owns global keys, so sakhr-session binds Super to
# `sakhr-shell --toggle-menu` instead (see data/labwc/rc.xml).
find_package(X11 QUIET)

include(GNUInstallDirs)

add_subdirectory(src)

install(TARGETS sakhr-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/sakhr.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(PROGRAMS data/sakhr-session DESTINATION ${CMAKE_INSTALL_BINDIR})

# The decoration theme: one openbox-3 theme, read by labwc on Wayland and by
# openbox on X11, so every window that is not ours still wears our frame.
install(DIRECTORY data/themes/Sakhr DESTINATION ${CMAKE_INSTALL_DATADIR}/themes)

# The session's own window-manager config, so the theme and the Super binding
# are in force without editing the user's own files.
install(DIRECTORY data/labwc DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr/session)
install(FILES data/openbox/rc.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr/session
        RENAME openbox-rc.xml)

# The wallpaper and the start button are one picture, and it is a file so it can
# be swapped for another without rebuilding.
install(FILES data/wallpaper.jpg data/logo.png DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr)
