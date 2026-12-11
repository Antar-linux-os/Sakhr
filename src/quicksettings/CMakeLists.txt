add_library(sakhr_quicksettings STATIC quicksettings.cpp quicksettings.h)

target_include_directories(sakhr_quicksettings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_quicksettings PUBLIC sakhr_core Qt6::Widgets)
