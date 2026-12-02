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

# ---- Windows runtime deployment ---------------------------------------------
# Qt (and the MinGW C++ runtime) are shared DLLs. After linking, copy them next
# to the executables so Run/Debug from the IDE, `ctest` and double-clicking the
# .exe all work without adding Qt to PATH. The compiler's own runtime is copied
# instead of Qt's bundled one (--no-compiler-runtime) so the whole process uses
# one single libstdc++ that matches the compiler.
option(VSTG_DESIGNER_DEPLOY_QT "Copy the Qt/MinGW runtime next to the Designer binaries on Windows" ON)

function(vstg_deploy_qt_runtime target)
    if (NOT WIN32 OR NOT VSTG_DESIGNER_DEPLOY_QT)
        return()
    endif ()
    if (TARGET Qt6::windeployqt)
        add_custom_command(TARGET ${target} POST_BUILD
                COMMAND Qt6::windeployqt
                        --no-translations
                        --no-compiler-runtime
                        --no-system-d3d-compiler
                        --no-opengl-sw
                        --dir "$<TARGET_FILE_DIR:${target}>"
                        "$<TARGET_FILE:${target}>"
                COMMENT "Deploying the Qt runtime next to ${target}")
    endif ()
    get_filename_component(vstg_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach (vstg_dll libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if (EXISTS "${vstg_mingw_bin}/${vstg_dll}")
            add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            "${vstg_mingw_bin}/${vstg_dll}"
                            "$<TARGET_FILE_DIR:${target}>")
        endif ()
    endforeach ()
    # The Designer test suite forces the offscreen platform plugin for headless
    # runs; windeployqt only deploys the platforms used by GUI apps, so copy the
    # headless ones explicitly.
    get_filename_component(vstg_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
    foreach (vstg_plugin qoffscreen.dll qminimal.dll)
        if (EXISTS "${vstg_qt_prefix}/plugins/platforms/${vstg_plugin}")
            add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E make_directory
                            "$<TARGET_FILE_DIR:${target}>/platforms"
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            "${vstg_qt_prefix}/plugins/platforms/${vstg_plugin}"
                            "$<TARGET_FILE_DIR:${target}>/platforms/")
        endif ()
    endforeach ()
endfunction()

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
        resources/icons/folder.svg
        # Launcher (welcome screen) navigation/action line icons; tinted at runtime.
        resources/icons/launcher-projects.svg
        resources/icons/launcher-settings.svg
        resources/icons/launcher-about.svg
        resources/icons/launcher-new.svg
        resources/icons/launcher-open.svg
        resources/icons/launcher-more.svg
        # Application icon (window/taskbar and the Help > About page).
        resources/icons/app.png)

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

# ---- Application icon -------------------------------------------------------
# Windows embeds the icon in the .exe through a resource script; the artwork and
# the generator live in resources/icons/app.ico (scripts/make_app_icon.py). The
# path is substituted at configure time so the resource compiler always finds it.
if (WIN32)
    enable_language(RC)
    set(VSTG_DESIGNER_APP_ICON_ICO
            "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app.ico")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/vstg_designer_icon.rc" @ONLY)
    set(VSTG_DESIGNER_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/vstg_designer_icon.rc")
    if (MINGW)
        # windres pipes its preprocessor command line through the shell without
        # quoting, so a toolchain path (CLion's bundled MinGW lives under
        # "E:/Software/JetBrains/CLion <version>/...") or any of the inherited
        # -I/-D flags containing spaces break it. Compile the resource on its own,
        # with no inherited flags, and link the resulting object.
        set(VSTG_DESIGNER_RC_COMPILER "${CMAKE_RC_COMPILER}")
        if (NOT IS_ABSOLUTE "${VSTG_DESIGNER_RC_COMPILER}")
            get_filename_component(VSTG_DESIGNER_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
            if (EXISTS "${VSTG_DESIGNER_TOOLCHAIN_BIN}/windres.exe")
                set(VSTG_DESIGNER_RC_COMPILER "${VSTG_DESIGNER_TOOLCHAIN_BIN}/windres.exe")
            endif ()
        endif ()
        set(VSTG_DESIGNER_ICON_OBJ "${CMAKE_CURRENT_BINARY_DIR}/vstg_designer_icon.obj")
        add_custom_command(OUTPUT "${VSTG_DESIGNER_ICON_OBJ}"
                COMMAND "${VSTG_DESIGNER_RC_COMPILER}" -O coff --use-temp-file
                        -i "${VSTG_DESIGNER_ICON_RC}" -o "${VSTG_DESIGNER_ICON_OBJ}"
                DEPENDS "${VSTG_DESIGNER_ICON_RC}" "${VSTG_DESIGNER_APP_ICON_ICO}"
                COMMENT "Compiling the Designer application icon"
                VERBATIM)
        set_source_files_properties("${VSTG_DESIGNER_ICON_OBJ}" PROPERTIES
                EXTERNAL_OBJECT TRUE GENERATED TRUE)
        target_sources(vstg_designer PRIVATE "${VSTG_DESIGNER_ICON_OBJ}")
    else ()
        target_sources(vstg_designer PRIVATE "${VSTG_DESIGNER_ICON_RC}")
    endif ()
endif ()

target_compile_definitions(vstg_designer PRIVATE
        VSTG_DESIGNER_VERSION="${VSTG_DESIGNER_VERSION_STRING}"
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

vstg_deploy_qt_runtime(vstg_designer)

# ---- Tests ------------------------------------------------------------------
if (VSTG_DESIGNER_BUILD_TESTS)
    file(GLOB VSTG_DESIGNER_TEST_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    if (VSTG_DESIGNER_TEST_SOURCES)
        qt_add_executable(vstg_designer_tests ${VSTG_DESIGNER_TEST_SOURCES}
                framework/mathexpr/Expression.cpp
                framework/i18n/LanguageManager.cpp
                # Launcher Delete Project helper (recursive folder removal + safety).
                framework/project/ProjectFolder.cpp
                framework/settings/EditorSettings.cpp
                framework/shortcuts/ShortcutManager.cpp
                framework/theme/ThemeManager.cpp
                # Timeline geometry/playhead tests drive the real widget.
                framework/widgets/TimelineWidget.cpp
                # Help manual / About page rendering (anchors, slugs).
                app/dialogs/MarkdownDocument.cpp)
        target_include_directories(vstg_designer_tests PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests"
                # CanvasGeometry.hpp shares the engine's Vec2f / ContentScaling types;
                # the tests only use those value types (no Vulkan objects).
                "${CMAKE_SOURCE_DIR}/engine/include")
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
        vstg_deploy_qt_runtime(vstg_designer_tests)
    endif ()
endif ()

# ---- Optional install -------------------------------------------------------
if (VSTG_DESIGNER_INSTALL)
    include(GNUInstallDirs)
    install(TARGETS vstg_designer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY "${CMAKE_SOURCE_DIR}/docs" DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif ()

message(STATUS "VulkanSTG_Designer app: Qt ${Qt6_VERSION}, Vulkan loader ${Vulkan_LIBRARY}")
