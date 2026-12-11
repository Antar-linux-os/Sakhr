add_library(sakhr_startmenu STATIC
    startmenu.cpp startmenu.h
    appcatalog.cpp appcatalog.h)

target_include_directories(sakhr_startmenu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_startmenu PUBLIC sakhr_core Qt6::Widgets)
