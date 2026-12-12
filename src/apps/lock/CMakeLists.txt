# الشاشة المقفولة. One window, one field, and the system's own verifier: it asks
# PAM, it never keeps a password, and it has no second way out.
#
# PAM is looked up rather than assumed. Where it is installed the real path is
# compiled and linked, and the checks say they drove a stand-in; where it is not,
# the binary builds but refuses to lock, because a lock screen that cannot verify
# is a way to lock someone out of their own machine.

qt_add_executable(sakhr-lock
    main.cpp
    lockwindow.cpp lockwindow.h
    auth.h
    pam.cpp pam.h
    selftest.cpp selftest.h)

target_include_directories(sakhr-lock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sakhr-lock PRIVATE sakhr_core sakhr_ui Qt6::Widgets)

find_path(SAKHR_PAM_INCLUDE_DIR security/pam_appl.h)
find_library(SAKHR_PAM_LIBRARY pam)
if(SAKHR_PAM_INCLUDE_DIR AND SAKHR_PAM_LIBRARY)
    target_compile_definitions(sakhr-lock PRIVATE SAKHR_HAVE_PAM)
    target_link_libraries(sakhr-lock PRIVATE ${SAKHR_PAM_LIBRARY})
    target_include_directories(sakhr-lock PRIVATE ${SAKHR_PAM_INCLUDE_DIR})
    message(STATUS "sakhr-lock: PAM found, the system verifies")
else()
    message(STATUS "sakhr-lock: no PAM here, the binary will refuse to lock")
endif()

install(TARGETS sakhr-lock RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The PAM service the lock screen asks for. The system reads it, not us.
install(FILES pam/sakhr-lock DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/pam.d)
