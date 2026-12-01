# VulkanSTG_Designer toolchain — vstg_toolchains
#
# Reusable C++17 build-toolchain library and `vstg` CLI for the Vulkan STG
# ecosystem (content schema v2, .vstgpack v1, .vstgreplay v1).  The project has no dependency other than the C++17 standard
# library; nlohmann/json is vendored under third_party/ for offline builds.
#
# Consume from another CMake project:
#   find_package(vstg_toolchains CONFIG REQUIRED)
#   target_link_libraries(my_tool PRIVATE vstg::toolchains)
#
cmake_minimum_required(VERSION 3.21)

project(vstg_toolchains
        VERSION 2.0.0
        DESCRIPTION "Reusable C++17 build toolchains (packer, validator, replay inspector, shader compiler, project generator) for Vulkan STG content"
        HOMEPAGE_URL "https://github.com/vulkan-stg/VulkanSTG_Designer"
        LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Version
# ---------------------------------------------------------------------------
set(VSTG_TOOLCHAINS_VERSION "${PROJECT_VERSION}")
set(VSTG_TOOLCHAINS_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
set(VSTG_TOOLCHAINS_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
set(VSTG_TOOLCHAINS_VERSION_PATCH "${PROJECT_VERSION_PATCH}")

# ---------------------------------------------------------------------------
# Language settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if (NOT CMAKE_DEBUG_POSTFIX)
    set(CMAKE_DEBUG_POSTFIX "d")
endif ()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(VSTG_TOOLCHAINS_BUILD_CLI "Build the vstg command-line tool" ON)
option(VSTG_TOOLCHAINS_BUILD_TESTS "Build the vstg test suite" ON)
option(VSTG_TOOLCHAINS_INSTALL "Generate install rules and CMake package config" ON)
option(VSTG_TOOLCHAINS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

if (NOT PROJECT_IS_TOP_LEVEL)
    # When consumed with add_subdirectory() default to a quiet, library-only build.
    option(VSTG_TOOLCHAINS_SUBPROJECT_CLI "Build the vstg CLI when added as a subproject" OFF)
    if (NOT VSTG_TOOLCHAINS_SUBPROJECT_CLI)
        set(VSTG_TOOLCHAINS_BUILD_CLI OFF)
    endif ()
    set(VSTG_TOOLCHAINS_BUILD_TESTS OFF)
endif ()

# ---------------------------------------------------------------------------
# Generated version header
# ---------------------------------------------------------------------------
configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.hpp.in"
        "${PROJECT_BINARY_DIR}/generated/vstg/toolchains/version.hpp"
        @ONLY)

# ---------------------------------------------------------------------------
# Compiler warnings helper
# ---------------------------------------------------------------------------
function(vstg_toolchains_enable_warnings target)
    if (MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if (VSTG_TOOLCHAINS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif ()
    else ()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        if (VSTG_TOOLCHAINS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif ()
    endif ()
endfunction()

# ---------------------------------------------------------------------------
# Library: vstg_toolchains
# ---------------------------------------------------------------------------
add_library(vstg_toolchains
        src/crc32.cpp
        src/diagnostics.cpp
        src/error.cpp
        src/file_util.cpp
        src/path_util.cpp
        src/string_util.cpp
        src/pack_file.cpp
        src/replay_file.cpp
        src/content_validator.cpp
        src/shader_compiler.cpp
        src/project_scaffold.cpp
        src/project_generator.cpp
        src/detail/process.cpp
        src/detail/project_generator_content.cpp
        src/detail/project_generator_source.cpp
        src/detail/project_generator_build.cpp
        src/detail/project_generator_assets.cpp)

add_library(vstg::toolchains ALIAS vstg_toolchains)

target_compile_features(vstg_toolchains PUBLIC cxx_std_17)

target_include_directories(vstg_toolchains
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_compile_definitions(vstg_toolchains PRIVATE VSTG_TOOLCHAINS_BUILDING_LIBRARY)

if (WIN32)
    target_compile_definitions(vstg_toolchains PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif ()

if (BUILD_SHARED_LIBS)
    target_compile_definitions(vstg_toolchains PUBLIC VSTG_TOOLCHAINS_SHARED)
endif ()

set_target_properties(vstg_toolchains PROPERTIES
        OUTPUT_NAME "vstg_toolchains"
        EXPORT_NAME "toolchains"
        VERSION "${PROJECT_VERSION}"
        SOVERSION "${PROJECT_VERSION_MAJOR}")

vstg_toolchains_enable_warnings(vstg_toolchains)

# ---------------------------------------------------------------------------
# CLI: vstg
# ---------------------------------------------------------------------------
if (VSTG_TOOLCHAINS_BUILD_CLI)
    add_executable(vstg src/main.cpp)
    target_link_libraries(vstg PRIVATE vstg::toolchains)
    target_compile_features(vstg PRIVATE cxx_std_17)
    set_target_properties(vstg PROPERTIES OUTPUT_NAME "vstg")
    if (WIN32)
        target_compile_definitions(vstg PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    endif ()
    vstg_toolchains_enable_warnings(vstg)
endif ()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if (VSTG_TOOLCHAINS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif ()

# ---------------------------------------------------------------------------
# Install / export
# ---------------------------------------------------------------------------
if (VSTG_TOOLCHAINS_INSTALL)
    install(TARGETS vstg_toolchains
            EXPORT vstg_toolchainsTargets
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

    if (VSTG_TOOLCHAINS_BUILD_CLI)
        install(TARGETS vstg RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif ()

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
            FILES_MATCHING PATTERN "*.hpp")
    install(FILES "${PROJECT_BINARY_DIR}/generated/vstg/toolchains/version.hpp"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/vstg/toolchains")

    install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
            "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
            DESTINATION "${CMAKE_INSTALL_DOCDIR}")

    install(EXPORT vstg_toolchainsTargets
            NAMESPACE vstg::
            FILE vstg_toolchainsTargets.cmake
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/vstg_toolchains")

    configure_package_config_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/vstg_toolchainsConfig.cmake.in"
            "${PROJECT_BINARY_DIR}/vstg_toolchainsConfig.cmake"
            INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/vstg_toolchains")

    write_basic_package_version_file(
            "${PROJECT_BINARY_DIR}/vstg_toolchainsConfigVersion.cmake"
            VERSION "${PROJECT_VERSION}"
            COMPATIBILITY SameMajorVersion)

    install(FILES
            "${PROJECT_BINARY_DIR}/vstg_toolchainsConfig.cmake"
            "${PROJECT_BINARY_DIR}/vstg_toolchainsConfigVersion.cmake"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/vstg_toolchains")

    # Allow use from a build tree via find_package(vstg_toolchains CONFIG
    # PATHS <build-dir> NO_DEFAULT_PATH).
    export(EXPORT vstg_toolchainsTargets
            NAMESPACE vstg::
            FILE "${PROJECT_BINARY_DIR}/vstg_toolchainsTargets.cmake")
endif ()

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------
if (PROJECT_IS_TOP_LEVEL)
    message(STATUS "vstg_toolchains ${PROJECT_VERSION}")
    message(STATUS "  build CLI:    ${VSTG_TOOLCHAINS_BUILD_CLI}")
    message(STATUS "  build tests:  ${VSTG_TOOLCHAINS_BUILD_TESTS}")
    message(STATUS "  install:      ${VSTG_TOOLCHAINS_INSTALL}")
    message(STATUS "  shared libs:  ${BUILD_SHARED_LIBS}")
endif ()
