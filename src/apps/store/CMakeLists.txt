# المتجر: a thin window over apk. It owns no catalogue of its own; the list, the
# install and the progress all come from the package manager the distro ships.

qt_add_executable(sakhr-store
    main.cpp
    storewindow.cpp storewindow.h
    categories.cpp categories.h
    tokens.h
    selftest.cpp selftest.h)

target_include_directories(sakhr-store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(sakhr-store PRIVATE
    sakhr_core
    sakhr_ui
    Qt6::Widgets)

install(TARGETS sakhr-store RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
