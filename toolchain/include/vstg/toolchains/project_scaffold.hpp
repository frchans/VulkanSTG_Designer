#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_SCAFFOLD_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_SCAFFOLD_HPP_

#include <filesystem>
#include <string>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Options for ProjectScaffold::create().
    struct ScaffoldOptions
    {
        /// Human-readable project name, used as game.json "title" and in the
    /// generated README.  Required.
        std::string name;

        /// game.json "id".  Defaults to slugify(name).
        std::string gameId;

        /// Stable ids of the generated documents.  Defaults are suitable for most
    /// projects; all must be valid content ids (ASCII letters, digits, '_',
    /// '.', '-').
        std::string characterId = "player";
        std::string backgroundId = "bg_main";
        std::string dialogueId = "intro";
        std::string patternId = "pattern_basic";
        std::string stageId = "stage1";

        /// Logical resolution and simulation rate written to game.json.
        int logicalWidth = 960;
        int logicalHeight = 720;
        int tickRate = 60;

        /// Allow writing into a non-empty directory.  Generated files are
    /// replaced; unrelated files are left untouched.
        bool force = false;
    };

    /// Files created by ProjectScaffold::create().
    struct ScaffoldResult
    {
        std::filesystem::path directory;
        std::vector<std::filesystem::path> files; ///< Full paths in creation order.
        std::string gameId;
    };

    /// Creates a minimal, standalone, spec-conforming content project:
/// game.json, one character, one background, one dialogue, one danmaku
/// pattern, one stage, textures/README.md and README.md.
///
/// This is the original v1 content scaffold, kept for API compatibility.  New
/// projects should use `ProjectGenerator` (project_generator.hpp), which writes
/// a complete schema-v2 content tree plus a self-building game project.
///
/// The generated tree validates with ContentValidator and packs with PackFile.
/// No binary art is produced and no other repository/template is required.
    class VSTG_TOOLCHAINS_API ProjectScaffold
    {
    public:
        /// Create a scaffold in `directory`.  Throws ErrorKind::Usage for invalid
    /// names/ids or a non-empty directory without force, and ErrorKind::Io for
    /// filesystem failures.
        [[nodiscard]] static ScaffoldResult create(const std::filesystem::path &directory,
                                                   const ScaffoldOptions &options);

        /// Convenience overload using default ids for `name`.
        [[nodiscard]] static ScaffoldResult create(const std::filesystem::path &directory,
                                                   const std::string &name,
                                                   bool force = false);
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PROJECT_SCAFFOLD_HPP_
