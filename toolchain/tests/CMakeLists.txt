# Test suite for vstg_toolchains.
#
# Each test is a standalone executable so ctest can report per-feature results.
# The shader test automatically skips (passes with a note) when no glslc or
# glslangValidator is installed; no GUI, network or build tool is required at
# test time.

add_library(vstg_test_support STATIC test_harness.cpp)
target_compile_features(vstg_test_support PUBLIC cxx_std_17)
target_include_directories(vstg_test_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(vstg_test_support PUBLIC vstg::toolchains)

if (MSVC)
    target_compile_options(vstg_test_support PRIVATE /W4)
else ()
    target_compile_options(vstg_test_support PRIVATE -Wall -Wextra -Wpedantic)
endif ()

file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" VSTG_TEST_FIXTURES_DIR)

function(vstg_add_toolchains_test name)
    add_executable(vstg_test_${name} test_${name}.cpp)
    target_link_libraries(vstg_test_${name} PRIVATE vstg_test_support)
    target_compile_features(vstg_test_${name} PRIVATE cxx_std_17)
    target_compile_definitions(vstg_test_${name} PRIVATE
            "VSTG_TEST_FIXTURES_DIR=\"${VSTG_TEST_FIXTURES_DIR}\"")
    if (MSVC)
        target_compile_options(vstg_test_${name} PRIVATE /W4)
    else ()
        target_compile_options(vstg_test_${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif ()
    add_test(NAME vstg_test_${name} COMMAND vstg_test_${name})
    set_tests_properties(vstg_test_${name} PROPERTIES TIMEOUT 180)
endfunction()

vstg_add_toolchains_test(crc32)
vstg_add_toolchains_test(util)
vstg_add_toolchains_test(pack)
vstg_add_toolchains_test(replay)
vstg_add_toolchains_test(validator)
vstg_add_toolchains_test(scaffold)
vstg_add_toolchains_test(shader)
vstg_add_toolchains_test(project_generator)

# The project-generator test knows where the embedded engine lives so it can
# verify engine vendoring and (opt-in) configure generated projects against it.
set(VSTG_TEST_ENGINE_DIR "" CACHE PATH
        "VulkanSTG_Engine source tree used by the project-generator tests")
if (NOT VSTG_TEST_ENGINE_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../engine/CMakeLists.txt")
    get_filename_component(_vstg_test_engine_dir
            "${CMAKE_CURRENT_SOURCE_DIR}/../../engine" ABSOLUTE)
    set(VSTG_TEST_ENGINE_DIR "${_vstg_test_engine_dir}" CACHE PATH
            "VulkanSTG_Engine source tree used by the project-generator tests" FORCE)
endif ()
if (VSTG_TEST_ENGINE_DIR)
    target_compile_definitions(vstg_test_project_generator PRIVATE
            "VSTG_TEST_ENGINE_DIR=\"${VSTG_TEST_ENGINE_DIR}\"")
endif ()

# CLI smoke tests (cheap; do not touch the network or a display).
if (TARGET vstg)
    add_test(NAME vstg_cli_version COMMAND vstg version)
    add_test(NAME vstg_cli_help_init COMMAND vstg help init)
    set_tests_properties(vstg_cli_version vstg_cli_help_init PROPERTIES TIMEOUT 60)
endif ()
