# مدير المهام: the machine's processes, read from /proc. It owns no list of its
# own and it invents no numbers; what it cannot read it says it cannot read.

qt_add_executable(sakhr-taskmanager
    main.cpp
    taskwindow.cpp taskwindow.h
    tokens.h
    selftest.cpp selftest.h)

target_include_directories(sakhr-taskmanager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(sakhr-taskmanager PRIVATE
    sakhr_core
    sakhr_ui
    Qt6::Widgets)

install(TARGETS sakhr-taskmanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
