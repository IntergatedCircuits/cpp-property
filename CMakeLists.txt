cmake_minimum_required(VERSION 3.21)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(cpp-property
    VERSION 0.1.0
    LANGUAGES CXX
    DESCRIPTION "Zero-size properties for C++ classes"
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")
include(GNUInstallDirs)

# header-only: #include <cpp-property/property.hpp>
add_library(${PROJECT_NAME} INTERFACE)
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})
target_include_directories(${PROJECT_NAME}
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_20)

# installs the header and a CMake package with the target cpp-property::cpp-property:
# find_package(cpp-property CONFIG REQUIRED)
option(CPP_PROPERTY_INSTALL "Generate the install target" ${PROJECT_IS_TOP_LEVEL})
if(CPP_PROPERTY_INSTALL)
    include(CMakePackageConfigHelpers)
    set(CPP_PROPERTY_CMAKE_DIR ${CMAKE_INSTALL_DATADIR}/cmake/${PROJECT_NAME})

    install(TARGETS ${PROJECT_NAME} EXPORT ${PROJECT_NAME}Targets)
    install(FILES cpp-property/property.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cpp-property
    )
    install(EXPORT ${PROJECT_NAME}Targets
        FILE ${PROJECT_NAME}Config.cmake
        NAMESPACE ${PROJECT_NAME}::
        DESTINATION ${CPP_PROPERTY_CMAKE_DIR}
    )
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        COMPATIBILITY SameMinorVersion
        ARCH_INDEPENDENT
    )
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        DESTINATION ${CPP_PROPERTY_CMAKE_DIR}
    )
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()

option(CPP_PROPERTY_TESTS "Enable unit testing" ${PROJECT_IS_TOP_LEVEL})
if(CPP_PROPERTY_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
