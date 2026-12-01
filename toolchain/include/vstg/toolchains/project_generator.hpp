#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_GENERATOR_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_GENERATOR_HPP_

// =============================================================================
// ProjectGenerator - create a complete, standalone, self-building game project.
//
// Unlike ProjectScaffold (which writes a bare content tree), the project
// generator produces everything a creator needs to build and run a game:
//
//   <project>/
//     project.vstg.json          <- project manifest: openable by the Designer
//     Content/                   <- schema-v2 content (see the engine's
//                                   vstg/data/Types.hpp and ContentDatabase.hpp)
//     Source/                    <- runnable C++17 game (vstg::Application)
//     CMakeLists.txt             <- finds the engine and builds the game
//     CMakePresets.json          <- `cmake --preset debug|release`
//     cmake/ProjectDefaults.cmake
//     scripts/build.sh|build.bat|run.sh|run.bat
//     vendor/VulkanSTG_Engine/   <- optional engine copy (vendorEngine = true)
//     README.md  .gitignore
//
// The generated project is self-contained: it only needs a C++17 compiler,
// CMake >= 3.20 and the VulkanSTG_Engine source tree (pointed at with
// -DVSTG_ENGINE_DIR, $VSTG_ENGINE_DIR, the recorded engine path, or a vendored
// copy).  No file from this toolchain repository is referenced at build time.
//
// Two equivalent entry points are provided:
//
//   * generateProject(ProjectGenerationOptions) - the in-process API used by the
//     Designer: never throws, returns ok/error/createdFiles.
//   * ProjectGenerator::generate(ProjectSpec)   - the rich throwing API used by
//     the `vstg` CLI and tests: extra options (template, tick rate, force) and
//     a detailed result (project id, paths, engine path, ...).
// =============================================================================

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    // ---------------------------------------------------------------------------
    // Designer-facing API (non-throwing)
    // ---------------------------------------------------------------------------

    /// Options for generateProject().  Everything is optional except `directory`
/// and `name`.
    struct ProjectGenerationOptions
    {
        std::filesystem::path directory; ///< Project folder to create (required).
        std::string name; ///< Project display name (required).
        std::string projectId; ///< Empty => a UUID v4 is generated.
        std::filesystem::path engineSourceDir; ///< Engine source tree to record.
        bool vendorEngine{true}; ///< Copy the engine into vendor/VulkanSTG_Engine.
        std::vector<std::string> locales{"en", "zh-CN", "zh-TW", "ja", "ko"};
        int logicalWidth{960};
        int logicalHeight{720};
        bool overwrite{false}; ///< Allow writing into a non-empty folder.

        // Optional extras (same defaults as ProjectSpec).
        std::string defaultLocale{"en"};
        int tickRate{60};
        /// Content template: "starter" (playable example slice) or "empty"
        /// (blank content: only the boot/manifest documents).
        std::string templateName{"starter"};
        /// Game screen layout preset written to the GameConfig "layout" block:
    /// "touhou_classic" (default), "touhou_wide", "pc98_classic",
    /// "full_canvas" or "custom" (custom keeps the spec's default geometry).
        std::string layoutPreset{"touhou_classic"};
    };

    /// Result of generateProject().  On failure `ok` is false and `error` explains
/// why; the process never throws.
    struct ProjectGenerationResult
    {
        bool ok{false};
        std::string error{};
        std::vector<std::filesystem::path> createdFiles{};
    };

    /// Create a complete standalone game project.  Never throws: filesystem and
/// validation problems are reported through the result.
    [[nodiscard]] VSTG_TOOLCHAINS_API ProjectGenerationResult generateProject(
        const ProjectGenerationOptions &options);

    // ---------------------------------------------------------------------------
    // Templates
    // ---------------------------------------------------------------------------

    /// Built-in project templates.  `Starter` is a playable vertical slice
    /// (splash -> title menu -> story prologue -> stage -> clear -> ending) with a
    /// full schema-v2 content tree; `Empty` writes only the project manifest,
    /// game manifest, game configuration, a default background, a splash/title
    /// screen pair and the main font so the project opens in the Designer and
    /// starts (to the title) without any example gameplay documents.
    enum class ProjectTemplate
    {
        Starter = 0,
        Empty = 1,
    };

    /// Parse a template name ("starter"/"default" or "empty"/"minimal");
    /// returns false for unknown names.
    [[nodiscard]] VSTG_TOOLCHAINS_API bool parseProjectTemplate(std::string_view name,
                                                                ProjectTemplate &out) noexcept;

    /// Name of a template ("starter" or "empty").
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string_view projectTemplateName(ProjectTemplate value) noexcept;

    // ---------------------------------------------------------------------------
    // Rich API (throwing)
    // ---------------------------------------------------------------------------

    /// Everything ProjectGenerator::generate() needs.
///
/// The `template` selector requested by the CLI/Designer is carried in
/// `templateName` (C++ reserves the identifier `template` itself).
    struct ProjectSpec
    {
        /// Human readable project/game name.  Used for the localized project name,
    /// the game manifest title, window title and README.  Required.
        std::string name{"My STG"};

        /// UUID of the project.  When empty a random UUID v4 is generated.
        std::string id{};

        /// Target project folder.  Required.  Created when missing; must be empty
    /// unless force is true.
        std::filesystem::path directory{};

        /// Locales authored by the project, in display order.  Must contain the
    /// defaultLocale.  Defaults to the five locales the engine guarantees.
        std::vector<std::string> locales{"en", "zh-CN", "zh-TW", "ja", "ko"};

        /// Project default locale (must be one of `locales`).
        std::string defaultLocale{"en"};

        /// Logical playfield resolution written to the game manifest / config.
        int logicalWidth{960};
        int logicalHeight{720};

        /// Simulation rate written to the game manifest (Hz).
        int tickRate{60};

        /// VulkanSTG_Engine source tree (the folder containing the engine
    /// CMakeLists.txt and include/vstg).  When empty the generated project has
    /// no recorded engine path and is only buildable with -DVSTG_ENGINE_DIR /
    /// $VSTG_ENGINE_DIR (or a vendored copy).
        std::filesystem::path engineSourceDir{};

        /// Copy the engine source tree into <project>/vendor/VulkanSTG_Engine so the
    /// project builds without an external engine checkout.  Requires
    /// engineSourceDir.
        bool vendorEngine{false};

        /// Template name ("starter" or "empty"); defaults to the starter slice.
        std::string templateName{"starter"};

        /// Game screen layout preset for the generated GameConfig "layout" block.
    /// See UPGRADE_SPEC §2: "full_canvas", "touhou_classic" (default),
    /// "touhou_wide", "pc98_classic" or "custom".
        std::string layoutPreset{"touhou_classic"};

        /// Allow writing into a non-empty directory.  Generated files are replaced;
    /// unrelated files are left alone.
        bool force{false};
    };

    /// One file written by the generator (absolute and project-relative paths).
    struct GeneratedProjectFile
    {
        std::filesystem::path path;
        std::string relativePath; ///< '/'-separated, relative to the project root.
    };

    /// Detailed result of ProjectGenerator::generate().
    struct ProjectOutput
    {
        std::filesystem::path directory;
        std::string projectId;
        std::string gameId; ///< GameManifest id (derived from the name).
        std::string executableName; ///< CMake target / binary name.
        std::filesystem::path projectManifest;
        std::filesystem::path contentRoot;
        std::filesystem::path sourceRoot;
        std::filesystem::path vendoredEnginePath; ///< Empty when not vendored.
        std::vector<GeneratedProjectFile> files; ///< Files written, sorted.

        [[nodiscard]] std::size_t fileCount() const noexcept { return files.size(); }
    };

    /// Generates complete standalone game projects.
///
/// All methods are static and thread-safe.  Failure paths throw
/// `vstg::toolchains::Error` (ErrorKind::Usage for invalid specs,
/// ErrorKind::Io for filesystem problems).
    class VSTG_TOOLCHAINS_API ProjectGenerator
    {
    public:
        /// Create the project described by `spec`.
        [[nodiscard]] static ProjectOutput generate(const ProjectSpec &spec);

        /// A canonical random UUID v4 string, e.g. "6f1c0e2a-...".
        [[nodiscard]] static std::string makeProjectId();

        /// True when `id` looks like a canonical UUID (8-4-4-4-12 hex digits).
        [[nodiscard]] static bool isValidProjectId(std::string_view id) noexcept;

        /// CMake-safe executable/target name derived from a project name or id
    /// (lowercase ASCII, starts with a letter, falls back to "vstg_game").
        [[nodiscard]] static std::string executableNameFor(std::string_view nameOrId);

        /// The engine path that will be written to project.vstg.json, without
    /// touching the filesystem (empty when no engine is recorded and the engine
    /// is not vendored).
        [[nodiscard]] static std::string recordedEnginePath(const ProjectSpec &spec);

        /// Ids of the built-in game screen layout presets (see UPGRADE_SPEC §2),
    /// in the order the Designer offers them.
        [[nodiscard]] static std::vector<std::string> layoutPresetIds();

        /// True when `presetId` is a built-in layout preset id ("custom" included).
        [[nodiscard]] static bool isKnownLayoutPreset(std::string_view presetId) noexcept;

        /// Geometry written for a built-in preset (canvas is derived from the
    /// playfield/sidebar bounding box).  `presetId` must be known; use
    /// isKnownLayoutPreset() first.  "custom" yields the default
    /// touhou-style playfield with a hidden sidebar.
        struct LayoutPresetGeometry
        {
            int canvasWidth{960};
            int canvasHeight{720};
            int playfieldX{0};
            int playfieldY{0};
            int playfieldWidth{960};
            int playfieldHeight{720};
            bool sidebarVisible{false};
            int sidebarX{960};
            int sidebarY{0};
            int sidebarWidth{320};
            int sidebarHeight{720};
        };

        [[nodiscard]] static LayoutPresetGeometry layoutPresetGeometry(std::string_view presetId);
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_GENERATOR_HPP_
