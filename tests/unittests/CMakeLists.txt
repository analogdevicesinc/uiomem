
add_executable(tests
#        test_main.cpp
        test_uiomem.cpp
#        test_uiomem_version.cpp
#        test_uiomem_exe.cpp
        )
target_link_libraries(tests PRIVATE Catch2::Catch2WithMain uiomem)
#target_compile_features(tests PUBLIC cxx_std_17)
#target_compile_options(tests PRIVATE $<IF:$<CONFIG:RELEASE>,${COMP_FLAGS_REL_CPP}, ${COMP_FLAGS_DEB_CPP}>)
catch_discover_tests(tests)
