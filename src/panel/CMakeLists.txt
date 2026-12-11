add_library(sakhr_panel STATIC panel.cpp panel.h calendar.cpp calendar.h notice.cpp notice.h confirm.cpp confirm.h)

target_include_directories(sakhr_panel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_panel PUBLIC sakhr_core Qt6::Widgets)
