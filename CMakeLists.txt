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

# The Settings app names the engine's version on its About page. It does not
# link libfm-qt, so the version is read here at configure time and passed in as
# a definition; without the engine the page says so instead.
set(SAKHR_LIBFM_QT_VERSION "")
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    # The .pc file carries no `version` variable of its own; pkg-config reports
    # the Version: field, which is what pkg_check_modules puts in _VERSION.
    pkg_check_modules(SAKHR_LIBFM_QT_PROBE QUIET libfm-qt6)
    if(SAKHR_LIBFM_QT_PROBE_FOUND)
        set(SAKHR_LIBFM_QT_VERSION "${SAKHR_LIBFM_QT_PROBE_VERSION}")
    endif()
endif()
message(STATUS "libfm-qt version for the Settings About page: '${SAKHR_LIBFM_QT_VERSION}'")

# The file manager (PLAN.md section 4) is our window on the libfm-qt engine,
# which the distro ships as a Qt 6 library with a pkg-config file and no CMake
# package. AUTO builds it where the engine is installed and says so when it is
# not, so a plain shell build needs nothing extra; ON makes a missing engine a
# configure error, which is what CI wants.
set(SAKHR_FILEMANAGER AUTO CACHE STRING "Build the file manager: AUTO, ON or OFF")
set_property(CACHE SAKHR_FILEMANAGER PROPERTY STRINGS AUTO ON OFF)
set(SAKHR_FILEMANAGER_ENABLED OFF)
if(NOT SAKHR_FILEMANAGER STREQUAL "OFF")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(FMQT6_PROBE QUIET libfm-qt6)
    endif()
    if(FMQT6_PROBE_FOUND)
        set(SAKHR_FILEMANAGER_ENABLED ON)
    elseif(SAKHR_FILEMANAGER STREQUAL "ON")
        message(FATAL_ERROR
            "SAKHR_FILEMANAGER=ON but libfm-qt6 was not found (pkg-config libfm-qt6).")
    else()
        message(STATUS "libfm-qt6 not found: the file manager is not built (SAKHR_FILEMANAGER=AUTO)")
    endif()
endif()

include(GNUInstallDirs)

add_subdirectory(src)

install(TARGETS sakhr-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/sakhr.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
install(PROGRAMS data/sakhr-session DESTINATION ${CMAKE_INSTALL_BINDIR})

# The decoration theme: one openbox-3 theme, read by labwc on Wayland and by
# openbox on X11, so every window that is not ours still wears our frame.
install(DIRECTORY data/themes/Sakhr data/themes/SakhrDark DESTINATION ${CMAKE_INSTALL_DATADIR}/themes)

# The session's own window-manager config, so the theme and the Super binding
# are in force without editing the user's own files.
install(DIRECTORY data/labwc DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr/session)
install(FILES data/openbox/rc.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr/session
        RENAME openbox-rc.xml)

# The wallpaper and the start button are one picture, and it is a file so it can
# be swapped for another without rebuilding.
# The keyboard options the session applies, in one place: the session script reads
# this file and docs/shortcuts.md is generated from it, so the document cannot claim
# a layout toggle the session does not switch on.
install(FILES data/xkb-options DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr)
install(FILES data/wallpaper.jpg data/logo.png DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr)
# The pictures the Home edition offers beside the emblem. One directory, so
# removing them is removing this line and data/wallpapers/.
install(DIRECTORY data/wallpapers DESTINATION ${CMAKE_INSTALL_DATADIR}/sakhr)
