if (CMAKE_COMPILER_IS_GNUCXX)
    set(COMP_FLAGS
            # Enable a host of standard static checks and warnings
            -Wall -Wextra
            # Enable stringent static checks
            -Wpedantic
            # Make sure all referenced functions are declared and that argument types are specified
            -Wmissing-declarations $<$<COMPILE_LANGUAGE:C>:-Wmissing-prototypes> $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
            # Warn about suspicious logical operations
            -Wlogical-op
            # Flag statements that use floating point values in equality operations. Floating point
            # values are not exact and should only be used in comparisons with: <, >, <=, >=
            -Wfloat-equal
            # Check for conversions that could alter value
            -Wconversion
            # Check for function calls that are cast to non-matching type (C only)
            $<$<COMPILE_LANGUAGE:C>:-Wbad-function-cast>
            # Check for casts that remove type qualifiers or when the required alignment of the target is increased
            -Wcast-qual -Wcast-align
            # Make all warnings errors so that they don't sneak
            -Werror
            # Optimize out unused code and data when linking
            -fdata-sections -ffunction-sections
            # General compile options
            -fPIC
    )
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set (COMP_FLAGS
            # Enable a host of standard static checks and warnings
            -Wall -Wextra
            # Enable extra warnings
            --extra-warnings
            # Make all warnings errors so that they don't sneak
            -Werror
            # General compile options
            -fPIC
            # Optimize out unused code and data when linking
            -fdata-sections -ffunction-sections
            # Warn on language extensions.
            -pedantic
    )
endif()

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(COMP_FLAGS ${COMP_FLAGS} -ggdb)
endif()