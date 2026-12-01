# =============================================================================
# VulkanSTG_Designer — the Qt 6 editor application
#
# Layout
#   app/        application object, main window, global actions, dialogs
#   framework/  editor infrastructure (documents, assets, project, i18n,
#               settings, shortcuts, canvas hosting, widgets)
#   platform/   Qt ↔ Vulkan bridge (QWindow + QVulkanInstance canvas)
#   modules/    feature editors (stage, danmaku, screens, story, character,
#               audio, fonts, config, bullet designer, ...)
#   resources/  translations, themes, icons (compiled into the binary)
# =============================================================================

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Concurrent Svg)
find_package(Vulkan REQUIRED)

qt_standard_project_setup()

file(GLOB_RECURSE VSTG_DESIGNER_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/framework/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/modules/*.cpp")

file(GLOB_RECURSE VSTG_DESIGNER_HEADERS CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/app/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/framework/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/modules/*.hpp")

qt_add_executable(vstg_designer
        ${VSTG_DESIGNER_SOURCES}
        ${VSTG_DESIGNER_HEADERS})

# Translation catalogs and themes are compiled into the binary. qt_add_resources
# also makes the JSON/QSS files build dependencies of the resource, so editing a
# catalog always rebuilds the embedded copy.
qt_add_resources(vstg_designer "designer_resources"
        PREFIX "/"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
        FILES
        resources/i18n/en.json
        resources/i18n/zh-CN.json
        resources/i18n/zh-TW.json
        resources/i18n/ja.json
        resources/i18n/ko.json
        resources/themes/dark.qss
        resources/themes/light.qss
        resources/icons/check.svg
        resources/icons/dash.svg
        resources/icons/radio-dot.svg
        resources/icons/chevron-down.svg
        resources/icons/chevron-up.svg
        resources/icons/folder.svg)

target_include_directories(vstg_designer PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_SOURCE_DIR}/engine/include"
        "${CMAKE_SOURCE_DIR}/toolchain/include")

target_link_libraries(vstg_designer PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Concurrent
        # SVG image format for the QSS checkbox/radio/chevron indicator resources
        # (:/icons/*.svg); Qt6::Svg also deploys the qsvg image plugin.
        Qt6::Svg
        vstg::engine
        vstg::toolchains
        Vulkan::Vulkan)

target_compile_definitions(vstg_designer PRIVATE
        VSTG_DESIGNER_VERSION="${PROJECT_VERSION}"
        VSTG_ENGINE_VERSION_STRING="${VSTG_ENGINE_VERSION}"
        VSTG_TOOLCHAIN_VERSION="${VSTG_TOOLCHAIN_VERSION}"
        VSTG_ENGINE_SOURCE_DIR="${CMAKE_SOURCE_DIR}/engine"
        VSTG_TOOLCHAIN_SOURCE_DIR="${CMAKE_SOURCE_DIR}/toolchain"
        VSTG_DESIGNER_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
        VSTG_QT_VULKAN_LIB="${Vulkan_LIBRARY}")

if (APPLE)
    # Vulkan on macOS goes through MoltenVK; Qt needs the loader path explicitly
    # (see DesignerApplication::prepareVulkanEnvironment()).
    target_link_libraries(vstg_designer PRIVATE "-framework Cocoa" "-framework QuartzCore")
endif ()

if (MSVC)
    target_compile_options(vstg_designer PRIVATE /W4 /permissive- /utf-8)
else ()
    target_compile_options(vstg_designer PRIVATE -Wall -Wextra -Wpedantic)
endif ()

set_target_properties(vstg_designer PROPERTIES
        MACOSX_BUNDLE OFF
        WIN32_EXECUTABLE OFF)

# ---- Tests ------------------------------------------------------------------
if (VSTG_DESIGNER_BUILD_TESTS)
    file(GLOB VSTG_DESIGNER_TEST_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    if (VSTG_DESIGNER_TEST_SOURCES)
        qt_add_executable(vstg_designer_tests ${VSTG_DESIGNER_TEST_SOURCES}
                framework/mathexpr/Expression.cpp
                framework/i18n/LanguageManager.cpp
                framework/settings/EditorSettings.cpp
                framework/shortcuts/ShortcutManager.cpp
                framework/theme/ThemeManager.cpp)
        target_include_directories(vstg_designer_tests PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        target_link_libraries(vstg_designer_tests PRIVATE
                Qt6::Core Qt6::Gui Qt6::Widgets)
        target_compile_definitions(vstg_designer_tests PRIVATE
                VSTG_DESIGNER_SOURCE_DIR="${CMAKE_SOURCE_DIR}/designer"
                VSTG_DESIGNER_I18N_DIR="${CMAKE_SOURCE_DIR}/designer/resources/i18n")
        if (MSVC)
            target_compile_options(vstg_designer_tests PRIVATE /W4 /permissive- /utf-8)
        else ()
            target_compile_options(vstg_designer_tests PRIVATE -Wall -Wextra -Wpedantic)
        endif ()
        add_test(NAME vstg_designer_tests COMMAND vstg_designer_tests)
    endif ()
endif ()

# ---- Optional install -------------------------------------------------------
if (VSTG_DESIGNER_INSTALL)
    include(GNUInstallDirs)
    install(TARGETS vstg_designer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/docs" DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif ()

message(STATUS "VulkanSTG_Designer app: Qt ${Qt6_VERSION}, Vulkan loader ${Vulkan_LIBRARY}")
