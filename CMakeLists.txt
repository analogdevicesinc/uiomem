cmake_minimum_required(VERSION 3.22)
project(libuiomem
        VERSION 0.0.4
        DESCRIPTION "Library and executable to communicate with UIO devices."
        LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
include(cmake/compiler_flags.cmake)
option(BUILD_TESTS "Build test suite" OFF)

# Default variables ----------------------------------------------------------------------------------------------------
set(UIO_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/uiomem")
configure_file(${PROJECT_SOURCE_DIR}/include/uiomem-version.h.in
        ${UIO_GENERATED_DIR}/uiomem-version.h
)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${PROJECT_SOURCE_DIR}/cmake")

# uio library ----------------------------------------------------------------------------------------------------------
add_library(uiomem
        src/uiomem.c
)
target_include_directories(uiomem
        PRIVATE
        ${UIO_GENERATED_DIR}
        PUBLIC
        $<INSTALL_INTERFACE:include/uio>
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)
set_target_properties(uiomem PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        PUBLIC_HEADER "include/uiomem.h;${UIO_GENERATED_DIR}/uiomem-version.h"
)

# uiomem executable ----------------------------------------------------------------------------------------------------
add_executable(uiomem-exe
        uiomem_exe.c
)
target_link_libraries(uiomem-exe
        uiomem
)
set_target_properties(uiomem-exe
        PROPERTIES
        VERSION ${CMAKE_PROJECT_VERSION}
)
set_property(TARGET uiomem-exe PROPERTY OUTPUT_NAME uiomem)

# Generate package for 'uiomem' and library ----------------------------------------------------------------------------
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CPACK_PACKAGE_VENDOR "Analog Devices Inc.")
set(CPACK_PACKAGE_CONTACT "Kim Holdt <Kim.Holdt@analog.com>")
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
set(CPACK_SOURCE_IGNORE_FILES ".swp\$;.#;/#;/.*build.*/;/scripts/;/cicd/;/\\..*;")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)

set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://www.analog.com")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "")

#install(FILES LICENCE.pdf DESTINATION ${CMAKE_INSTALL_DOCDIR}/${PROJECT_NAME})
#install(FILES CHANGELOG.md DESTINATION ${CMAKE_INSTALL_DOCDIR}/${PROJECT_NAME})
install(TARGETS uiomem
        EXPORT "uiomem-targets"
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/uio
)
install(TARGETS uiomem-exe
        RUNTIME DESTINATION ${CMAKE_INSTALL_SBINDIR}
)

# Add tests ------------------------------------------------------------------------------------------------------------
if(BUILD_TESTS AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    add_subdirectory(tests)
endif()

# Generate package config for library ----------------------------------------------------------------------------------
set(UIO_CMAKE_CONFIG_LOCATION "${CMAKE_INSTALL_LIBDIR}/cmake/uiomem")
#set(UIO_CMAKE_CONFIG_LOCATION "share/cmake/uio")
configure_package_config_file(
        "${PROJECT_SOURCE_DIR}/cmake/config.cmake.in"
        "${UIO_GENERATED_DIR}/config/uiomem-config.cmake"
        INSTALL_DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)
write_basic_package_version_file(
        "${UIO_GENERATED_DIR}/config/uiomem-config-version.cmake"
        VERSION "${CMAKE_PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
)
install(FILES
            "${UIO_GENERATED_DIR}/config/uiomem-config.cmake"
            "${UIO_GENERATED_DIR}/config/uiomem-config-version.cmake"
        DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)
install(EXPORT "uiomem-targets"
        DESTINATION "${UIO_CMAKE_CONFIG_LOCATION}"
)

include(CPack)
