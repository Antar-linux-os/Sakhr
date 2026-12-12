add_library(sakhr_core STATIC
    settingsstore.cpp settingsstore.h
    theme.cpp theme.h
    glyphs.cpp glyphs.h
    shellipc.cpp shellipc.h
    superkeygrab.cpp superkeygrab.h
    assets.cpp assets.h
    launcher.cpp launcher.h
    shortcuts.cpp shortcuts.h
    framewindow.cpp framewindow.h
    display.cpp display.h
    network.cpp network.h
    windowlist.cpp windowlist.h
    systemstate.cpp systemstate.h
    hijricalendar.cpp hijricalendar.h
    appicon.cpp appicon.h
    recentfiles.cpp recentfiles.h
    programs.cpp programs.h
    packages.cpp packages.h
    arabiccount.cpp arabiccount.h
    processes.cpp processes.h)

target_include_directories(sakhr_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

# Where the shell looks for data/wallpaper.jpg once it is installed.
target_compile_definitions(sakhr_core PRIVATE SAKHR_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/sakhr")
target_link_libraries(sakhr_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)

if(X11_FOUND)
    target_compile_definitions(sakhr_core PRIVATE SAKHR_HAVE_X11)
    target_link_libraries(sakhr_core PRIVATE X11::X11)
endif()
