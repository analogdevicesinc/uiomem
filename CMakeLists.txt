cmake_minimum_required(VERSION 3.22)
project(uiomem
        VERSION 0.0.1
        DESCRIPTION "Library and executable to communicate with UIO devices."
        LANGUAGES C)
set(CMAKE_C_STANDARD 11)
include(cmake/compiler_flags.cmake)

# Default variables ----------------------------------------------------------------------------------------------------
configure_file(${PROJECT_SOURCE_DIR}/include/uio-version.h.in
        ${CMAKE_BINARY_DIR}/generated/uio/uio-version.h
)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${PROJECT_SOURCE_DIR}/cmake")

if (CMAKE_BUILD_TYPE STREQUAL "Release")
    set(BUILD_SHARED_LIBS ON)
else()
    set(BUILD_SHARED_LIBS OFF)
endif()

# uio library ----------------------------------------------------------------------------------------------------------
add_library(uio
        src/uio.c
)
target_include_directories(uio
        PRIVATE
        ${CMAKE_BINARY_DIR}/generated/uio
        PUBLIC
        $<INSTALL_INTERFACE:include/uio>
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
set_target_properties(uio PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
)

# uiomem executable ----------------------------------------------------------------------------------------------------
add_executable(uiomem
        uiomem.c
)
target_link_libraries(uiomem
        uio
)
set_target_properties(uiomem
        PROPERTIES
        VERSION ${CMAKE_PROJECT_VERSION}
)

# Generate package for 'uiomem' and library ----------------------------------------------------------------------------
include(GNUInstallDirs)

set(CPACK_PACKAGE_VENDOR "Analog Devices Inc.")
set(CPACK_PACKAGE_CONTACT "Kim Clemensen Holdt <Kim.Holdt@analog.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${PROJECT_DESCRIPTION})
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/COPYING.MIT")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_GENERATOR "TGZ;DEB")
set(CPACK_SOURCE_GENERATOR "TGZ;ZIP")
set(CPACK_THREADS 0)
set(CPACK_PACKAGE_CHECKSUM MD5)
set(CPACK_SOURCE_IGNORE_FILES "/.git/;.swp\$;.#;/#;/Jenkinsfile;/lib/;/.*build.*/;/scripts/;/dev/;/jenkins/;")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)

set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://www.analog.com")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "")

#install(FILES LICENCE.pdf DESTINATION ${CMAKE_INSTALL_DOCDIR}/${PROJECT_NAME})
#install(FILES CHANGELOG.md DESTINATION ${CMAKE_INSTALL_DOCDIR}/${PROJECT_NAME})
install(FILES include/uio.h DESTINATION include/uio)
install(FILES ${CMAKE_BINARY_DIR}/generated/uio/uio-version.h DESTINATION include/uio)
install(TARGETS uio DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(TARGETS uiomem DESTINATION ${CMAKE_INSTALL_SBINDIR})

include(CPack)
