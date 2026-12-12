# What the shell's own windows share: the light palette and the title bar with
# its three dots. The file manager and the Settings app both sit in this frame,
# so it lives in one place instead of being copied into each app.
add_library(sakhr_ui STATIC
    frame.cpp frame.h
    alignment.h
    ink.cpp ink.h
    tokens.h)

target_include_directories(sakhr_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_ui PUBLIC sakhr_core Qt6::Widgets)
