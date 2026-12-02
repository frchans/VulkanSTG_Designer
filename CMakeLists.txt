# =============================================================================
# VulkanSTG_Designer — unified STG creation suite (Qt 6 + Vulkan + C++17)
#
# This superproject pulls in the game engine and the build toolchain as git
# submodules, so a fresh clone builds the complete editor and generated game
# projects can build themselves against the same engine.
#
#   VulkanSTG_Designer/
#   ├── engine/      VulkanSTG_Engine 2.0      (runtime, renderer, content, audio)
#   ├── toolchain/   VulkanSTG_BuildToolchains (validate/pack/generate/build)
#   ├── designer/    Qt 6 Widgets application + editor framework + modules
#   ├── docs/        architecture + operation manual
#   ├── templates/   generated-game templates (self-build projects)
#   └── examples/    sample projects
#
# engine/ and toolchain/ are git submodules; clone with --recurse-submodules.
#
# Quick start (macOS, Homebrew):
#   brew install qt ninja cmake vulkan-loader vulkan-headers molten-vk
#   cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
#   cmake --build build
#   ./build/bin/vstg_designer
# =============================================================================

cmake_minimum_required(VERSION 3.24)

# ---- Version ----------------------------------------------------------------
# 版本号只改这一行：可以带阶段词和空格，会原样显示在启动器、窗口标题和
# “关于”对话框里。
#     set(VSTG_DESIGNER_VERSION_STRING "Alpha 26.12.101")
#     set(VSTG_DESIGNER_VERSION_STRING "Beta 26.12.101")
#     set(VSTG_DESIGNER_VERSION_STRING "Released 26.12.101")
# CMake 的 project(VERSION ...) 只接受纯数字（x.y.z），不能直接把上面这种
# 字符串写进 project()；数字部分由下面的正则从显示串里提取。这里刻意不使用
# CACHE 变量：改完本文件重新配置即生效，旧的构建目录不会用旧版本号覆盖它。
# 旧构建目录里可能残留同名缓存值（早期用 -D 写入），先清掉以免它在 CMake GUI
# 里显示一个不生效的版本号。
if (DEFINED CACHE{VSTG_DESIGNER_VERSION_STRING})
    unset(VSTG_DESIGNER_VERSION_STRING CACHE)
endif ()
set(VSTG_DESIGNER_VERSION_STRING "Alpha 26.12.101")

# 可选：打包/CI 时用 -DVSTG_DESIGNER_VERSION_OVERRIDE="Beta 26.12.101" 覆盖。
if (DEFINED VSTG_DESIGNER_VERSION_OVERRIDE)
    if (NOT "${VSTG_DESIGNER_VERSION_OVERRIDE}" STREQUAL "")
        set(VSTG_DESIGNER_VERSION_STRING "${VSTG_DESIGNER_VERSION_OVERRIDE}")
    endif ()
endif ()

string(REGEX MATCH "[0-9]+\\.[0-9]+(\\.[0-9]+)?" VSTG_DESIGNER_VERSION_NUMERIC
        "${VSTG_DESIGNER_VERSION_STRING}")
if (NOT VSTG_DESIGNER_VERSION_NUMERIC)
    message(FATAL_ERROR
            "VSTG_DESIGNER_VERSION_STRING 里没有数字版本号：'${VSTG_DESIGNER_VERSION_STRING}'\n"
            "请写成 \"Alpha 26.12.101\" 这样的形式（至少 major.minor），例如 26.12.101。")
endif ()

project(VulkanSTG_Designer VERSION ${VSTG_DESIGNER_VERSION_NUMERIC} LANGUAGES CXX)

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
option(VSTG_ENGINE_BUILD_EXAMPLES "Build the engine demo game (a second executable)" ON)
option(VSTG_BUILD_VSTG_CLI "Build the standalone `vstg` command line tool" ON)
option(VSTG_ENGINE_SHARED
        "Build engine/core as shared libraries so several executables share them" ON)

# Versions of the embedded components (also surfaced in Help > About). These are
# display-only strings and independent of VSTG_DESIGNER_VERSION_STRING above; the
# engine keeps its numeric 2.0.0 for the shared-library VERSION/SOVERSION.
set(VSTG_ENGINE_VERSION "2.0.0")
set(VSTG_TOOLCHAIN_VERSION "2.0.0")

if (VSTG_DESIGNER_BUILD_TESTS)
    enable_testing()
endif ()

# ---- Submodules -------------------------------------------------------------
# engine/ and toolchain/ are git submodules. Check them here so a clone made
# without --recurse-submodules fails with an actionable message instead of
# add_subdirectory()'s "does not contain a CMakeLists.txt file".
foreach (_vstg_submodule engine toolchain)
    if (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_vstg_submodule}/CMakeLists.txt")
        message(FATAL_ERROR
                "${_vstg_submodule}/ is empty: the git submodule is not checked out.\n"
                "Run: git submodule update --init --recursive")
    endif ()
endforeach ()

# ---- Embedded engine --------------------------------------------------------
set(VSTG_BUILD_TESTS ${VSTG_DESIGNER_BUILD_TESTS} CACHE BOOL "" FORCE)
set(VSTG_BUILD_EXAMPLES ${VSTG_ENGINE_BUILD_EXAMPLES} CACHE BOOL "" FORCE)
set(VSTG_BUILD_AUDIO ${VSTG_ENGINE_BUILD_AUDIO} CACHE BOOL "" FORCE)
set(VSTG_BUILD_GLFW_BACKEND ${VSTG_ENGINE_BUILD_GLFW} CACHE BOOL "" FORCE)
set(VSTG_ENGINE_SHARED ${VSTG_ENGINE_SHARED} CACHE BOOL "" FORCE)
set(VSTG_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(engine EXCLUDE_FROM_ALL)
if (VSTG_DESIGNER_BUILD_TESTS AND TARGET vstg_tests)
    # Engine tests live in an EXCLUDE_FROM_ALL subdirectory; attach them to the
    # default build so `ctest` in the superproject has its binaries.
    add_custom_target(vstg_engine_test_binaries ALL DEPENDS vstg_tests)
endif ()
if (VSTG_ENGINE_BUILD_EXAMPLES AND TARGET vstg_engine_demo)
    # The demo is the second standalone executable in bin/ (see the README): it shows
    # what a generated game links against.
    add_custom_target(vstg_engine_demo_binaries ALL DEPENDS vstg_engine_demo)
endif ()

# ---- Embedded build toolchain ----------------------------------------------
# The toolchain is a plain library; the `vstg` CLI is optional and shares the same
# shared/static library as the Designer.
set(VSTG_TOOLCHAINS_BUILD_CLI ${VSTG_BUILD_VSTG_CLI} CACHE BOOL "" FORCE)
set(VSTG_TOOLCHAINS_SUBPROJECT_CLI ${VSTG_BUILD_VSTG_CLI} CACHE BOOL "" FORCE)
set(VSTG_TOOLCHAINS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(VSTG_TOOLCHAINS_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(toolchain EXCLUDE_FROM_ALL)
if (VSTG_BUILD_VSTG_CLI AND TARGET vstg)
    add_custom_target(vstg_cli_binaries ALL DEPENDS vstg)
endif ()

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

message(STATUS "VulkanSTG_Designer ${VSTG_DESIGNER_VERSION_STRING} (numeric ${PROJECT_VERSION})")
message(STATUS "  engine     : VulkanSTGEngine ${VSTG_ENGINE_VERSION}")
message(STATUS "  toolchain  : embedded vstg_toolchains")
message(STATUS "  designer   : ${VSTG_DESIGNER_BUILD_APP} (Qt ${Qt6_VERSION})")
message(STATUS "  build type : ${CMAKE_BUILD_TYPE}")
