add_library(sakhr_desktop STATIC
    desktopwindow.cpp desktopwindow.h
    iconcolumn.cpp iconcolumn.h)

target_include_directories(sakhr_desktop PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_desktop PUBLIC sakhr_core Qt6::Widgets)
