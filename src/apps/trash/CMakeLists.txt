# سلة المهملات: a window over ~/.local/share/Trash. It lists what the file
# manager's deletes put there, restores an item to the path its .trashinfo
# records, and empties the trash. It keeps no index of its own.
qt_add_executable(sakhr-trash
    main.cpp
    trashwindow.cpp trashwindow.h)

target_include_directories(sakhr-trash PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(sakhr-trash PRIVATE
    sakhr_core
    sakhr_ui
    Qt6::Widgets)

install(TARGETS sakhr-trash RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
