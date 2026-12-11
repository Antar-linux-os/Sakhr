# مدير المهام: the window Windows users open with Ctrl+Shift+Esc. It reads /proc
# directly, because the machine this ships to may carry nothing else that can say
# which process is eating the CPU.

qt_add_executable(sakhr-taskmanager
    main.cpp
    processlist.cpp processlist.h
    taskwindow.cpp taskwindow.h)

set_target_properties(sakhr-taskmanager PROPERTIES OUTPUT_NAME sakhr-taskmanager)

target_include_directories(sakhr-taskmanager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sakhr-taskmanager PRIVATE sakhr_core Qt6::Widgets)

install(TARGETS sakhr-taskmanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
