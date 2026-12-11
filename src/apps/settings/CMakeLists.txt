qt_add_executable(sakhr-settings main.cpp)

target_link_libraries(sakhr-settings PRIVATE sakhr_core)

install(TARGETS sakhr-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
