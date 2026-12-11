add_library(sakhr_core STATIC
    settingsstore.cpp settingsstore.h
    theme.cpp theme.h
    glyphs.cpp glyphs.h
    shellipc.cpp shellipc.h
    superkeygrab.cpp superkeygrab.h)

target_include_directories(sakhr_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(sakhr_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)

if(X11_FOUND)
    target_compile_definitions(sakhr_core PRIVATE SAKHR_HAVE_X11)
    target_link_libraries(sakhr_core PRIVATE X11::X11)
endif()
