# One static library per shell surface, so the file manager and the Settings
# app can link the pieces they need without dragging the whole shell in.
add_subdirectory(core)
add_subdirectory(ui)
add_subdirectory(panel)
add_subdirectory(startmenu)
add_subdirectory(quicksettings)
add_subdirectory(desktop)

if(SAKHR_BUILD_APPS)
    add_subdirectory(apps)
endif()

qt_add_executable(sakhr-shell main.cpp)

target_link_libraries(sakhr-shell PRIVATE
    sakhr_core
    sakhr_desktop
    sakhr_panel
    sakhr_startmenu
    sakhr_quicksettings)
