cmake_minimum_required(VERSION 3.22)
project(libuio
        VERSION 0.0.1
        DESCRIPTION "Library and executable to communicate with UIO devices."
        LANGUAGES C)
set(CMAKE_C_STANDARD 11)
include(cmake/compiler_flags.cmake)

# Default variables ----------------------------------------------------------------------------------------------------
set(UIO_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/uio")
configure_file(${PROJECT_SOURCE_DIR}/include/uio-version.h.in
        ${UIO_GENERATED_DIR}/uio-version.h
)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${PROJECT_SOURCE_DIR}/cmake")

# uio library ----------------------------------------------------------------------------------------------------------
add_library(uio
        src/uio.c
)
target_include_directories(uio
        PRIVATE
        ${UIO_GENERATED_DIR}
        PUBLIC
        $<INSTALL_INTERFACE:include/uio>
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
set_target_properties(uio PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        PUBLIC_HEADER "include/uio.h;${UIO_GENERATED_DIR}/uio-version.h"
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
include(CMakePackageConfigHelpers)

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
install(TARGETS uio
        EXPORT "uio-targets"
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/uio
)
install(TARGETS uiomem
        RUNTIME DESTINATION ${CMAKE_INSTALL_SBINDIR}
)

# Generate package config for library ----------------------------------------------------------------------------------
set(UIO_CMAKE_CONFIG_LOCATION "${CMAKE_INSTALL_LIBDIR}/cmake/uio")
#set(UIO_CMAKE_CONFIG_LOCATION "share/cmake/uio")
configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/config.cmake.in"
        "${UIO_GENERATED_DIR}/config/uio-config.cmake"
        INSTALL_DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)
write_basic_package_version_file(
        "${UIO_GENERATED_DIR}/config/uio-config-version.cmake"
        VERSION "${CMAKE_PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
)
install(FILES
            "${UIO_GENERATED_DIR}/config/uio-config.cmake"
            "${UIO_GENERATED_DIR}/config/uio-config-version.cmake"
        DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)
install(EXPORT "uio-targets"
        DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)

include(CPack)
