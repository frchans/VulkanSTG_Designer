#ifndef VSTG_TOOLCHAINS_SRC_DETAIL_PROJECT_GENERATOR_DETAIL_HPP_
#define VSTG_TOOLCHAINS_SRC_DETAIL_PROJECT_GENERATOR_DETAIL_HPP_

// Internal building blocks of ProjectGenerator.  Not installed, not included by
// public headers.
//
// The generator is split into focused translation units so the (large) content
// schema, the generated C++ game, the build-system scaffolding and the starter
// binary assets stay editable independently:
//
//   project_generator.cpp          orchestration, validation, engine vendoring
//   project_generator_content.cpp  schema-v2 JSON documents + project manifest
//   project_generator_source.cpp   generated Source/**/*.hpp/.cpp game code
//   project_generator_build.cpp    CMake/scripts/presets/README/.gitignore
//   project_generator_assets.cpp   generated PNG textures and WAV music/SFX

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/toolchains/project_generator.hpp"

namespace vstg::toolchains::detail
{
    /// A file staged by the generator.  `contents` is binary-safe (the starter
/// PNG/WAV assets are stored as raw bytes).
    struct GeneratedFile
    {
        std::filesystem::path relativePath;
        std::string contents;
    };

    /// Schema-v2 content documents under Content/ plus project.vstg.json.
/// `enginePathForManifest` is the string written to ProjectManifest::enginePath
/// (empty when no engine is recorded; "vendor/VulkanSTG_Engine" when vendored).
    void buildContentDocuments(const ProjectSpec &spec, const std::string &projectId,
                               const std::string &gameId, const std::string &enginePathForManifest,
                               std::vector<GeneratedFile> &out);

    /// Source/main.cpp, Source/GameApp.hpp, Source/GameApp.cpp, Source/GameInfo.hpp.
    void buildSourceFiles(const ProjectSpec &spec, const std::string &gameId,
                          const std::string &executableName, std::vector<GeneratedFile> &out);

    /// CMakeLists.txt, CMakePresets.json, cmake/ProjectDefaults.cmake, scripts/*,
/// README.md and .gitignore.
    void buildBuildSystemFiles(const ProjectSpec &spec, const std::string &projectId,
                               const std::string &gameId, const std::string &executableName,
                               const std::string &enginePathForManifest,
                               std::vector<GeneratedFile> &out);

    /// Starter art: PNG textures referenced by the generated content and tiny WAV
/// music/SFX files so the generated game has a complete asset graph.
    void buildAssetFiles(const ProjectSpec &spec, const std::string &gameId,
                         std::vector<GeneratedFile> &out);

    // ---------------------------------------------------------------------------
    // Small shared helpers
    // ---------------------------------------------------------------------------

    /// True when `value` is one of the five engine locales.
    [[nodiscard]] bool isKnownLocale(std::string_view value) noexcept;

    /// Escape a string as a C++ narrow string literal body (without quotes).
    [[nodiscard]] std::string escapeCppString(std::string_view text);

    /// Escape a string for a CMake quoted argument (without surrounding quotes).
    [[nodiscard]] std::string escapeCMakeString(std::string_view text);

    /// Escape a string for a JSON document (nlohmann handles normal strings; this
/// is used for hand-written JSON snippets in the build files).
    [[nodiscard]] std::string escapeJsonString(std::string_view text);
} // namespace vstg::toolchains::detail

#endif  // VSTG_TOOLCHAINS_SRC_DETAIL_PROJECT_GENERATOR_DETAIL_HPP_
