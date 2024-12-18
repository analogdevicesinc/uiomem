find_package(Catch2 3 QUIET)

if(Catch2_FOUND)
    message(STATUS "Catch2 installed, using installed version (version ${Catch2_VERSION}).")
else()
    message(STATUS "Catch2 not found. Fetching Catch2 from GitHub.")

    Include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.7.1
    )
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif ()

include(CTest)
include(Catch)
add_subdirectory(unittests)
