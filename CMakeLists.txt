# =============================================================================
# VulkanSTG_Designer — unified STG creation suite (Qt 6 + Vulkan + C++17)
#
# This superproject embeds the game engine and the build toolchain so a fresh
# checkout builds the complete editor, and generated game projects can build
# themselves against the same embedded engine.
#
#   VulkanSTG_Designer/
#   ├── engine/      VulkanSTG_Engine 2.0      (runtime, renderer, content, audio)
#   ├── toolchain/   VulkanSTG_BuildToolchains (validate/pack/generate/build)
#   ├── designer/    Qt 6 Widgets application + editor framework + modules
#   ├── docs/        architecture + operation manual
#   ├── templates/   generated-game templates (self-build projects)
#   └── examples/    sample projects
#
# Quick start (macOS, Homebrew):
#   brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk
#   cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
#   cmake --build build
#   ./build/bin/vstg_designer
# =============================================================================

cmake_minimum_required(VERSION 3.24)
project(VulkanSTG_Designer VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif ()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---- Options ----------------------------------------------------------------
option(VSTG_DESIGNER_BUILD_APP "Build the Qt Designer application" ON)
option(VSTG_DESIGNER_BUILD_TESTS "Build the test suites" ON)
option(VSTG_DESIGNER_INSTALL "Generate install rules" OFF)
option(VSTG_ENGINE_BUILD_AUDIO "Build the miniaudio playback backend" ON)
option(VSTG_ENGINE_BUILD_GLFW "Build the GLFW host used by standalone games" ON)

# Versions of the embedded components (also surfaced in Help > About).
set(VSTG_ENGINE_VERSION "2.0.0")
set(VSTG_TOOLCHAIN_VERSION "2.0.0")

if (VSTG_DESIGNER_BUILD_TESTS)
    enable_testing()
endif ()

# ---- Embedded engine --------------------------------------------------------
set(VSTG_BUILD_TESTS ${VSTG_DESIGNER_BUILD_TESTS} CACHE BOOL "" FORCE)
set(VSTG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(VSTG_BUILD_AUDIO ${VSTG_ENGINE_BUILD_AUDIO} CACHE BOOL "" FORCE)
set(VSTG_BUILD_GLFW_BACKEND ${VSTG_ENGINE_BUILD_GLFW} CACHE BOOL "" FORCE)
set(VSTG_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(engine EXCLUDE_FROM_ALL)
if (VSTG_DESIGNER_BUILD_TESTS AND TARGET vstg_tests)
    # Engine tests live in an EXCLUDE_FROM_ALL subdirectory; attach them to the
    # default build so `ctest` in the superproject has its binaries.
    add_custom_target(vstg_engine_test_binaries ALL DEPENDS vstg_tests)
endif ()

# ---- Embedded build toolchain ----------------------------------------------
set(VSTG_TOOLCHAINS_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(VSTG_TOOLCHAINS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(VSTG_TOOLCHAINS_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(toolchain EXCLUDE_FROM_ALL)

# ---- Qt Designer ------------------------------------------------------------
if (VSTG_DESIGNER_BUILD_APP)
    find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Widgets Concurrent)
    if (Qt6_FOUND)
        add_subdirectory(designer)
    else ()
        message(WARNING
                "VulkanSTG_Designer: Qt 6.5+ not found, skipping the Designer application.\n"
                "  Install Qt (e.g. 'brew install qt') and pass -DCMAKE_PREFIX_PATH=<qt prefix>.\n"
                "  The engine and toolchain still build.")
    endif ()
endif ()

message(STATUS "VulkanSTG_Designer ${PROJECT_VERSION}")
message(STATUS "  engine     : VulkanSTGEngine ${VSTG_VERSION}")
message(STATUS "  toolchain  : embedded vstg_toolchains")
message(STATUS "  designer   : ${VSTG_DESIGNER_BUILD_APP} (Qt ${Qt6_VERSION})")
message(STATUS "  build type : ${CMAKE_BUILD_TYPE}")
