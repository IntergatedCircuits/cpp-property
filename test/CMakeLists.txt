include(get_cpm)
CPMAddPackage("gh:boost-ext/ut@2.3.1")

# warnings as errors; clang-cl has the MSVC command line (and its -Wall is -Weverything)
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(CPP_PROPERTY_TEST_OPTIONS /W4 /WX /permissive- /Zc:__cplusplus)
else()
    set(CPP_PROPERTY_TEST_OPTIONS -Wall -Wextra -Wpedantic -Werror)
endif()

# a test executable of the unit tests, with the given compile definitions
function(cpp_property_test NAME)
    add_executable(${NAME} property.test.cpp)
    target_compile_definitions(${NAME} PRIVATE ${ARGN})
    target_link_libraries(${NAME}
        PRIVATE
            ${PROJECT_NAME}
            ut
    )
    target_compile_options(${NAME} PRIVATE ${CPP_PROPERTY_TEST_OPTIONS})
    add_test(NAME ${NAME} COMMAND ${NAME})
endfunction()

# __declspec(property) on MSVC, empty members elsewhere
cpp_property_test(${PROJECT_NAME}-test)
# empty members that take space, at nonzero offsets in their owners
# (also on MSVC, where it checks the empty-member version)
cpp_property_test(${PROJECT_NAME}-sized-test
    CPP_PROPERTY_NO_DECLSPEC
    CPP_PROPERTY_NO_UNIQUE_ADDRESS=
    CPP_PROPERTY_TEST_SIZED
)
