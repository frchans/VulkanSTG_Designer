#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CONTENT_VALIDATOR_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CONTENT_VALIDATOR_HPP_

#include <cstddef>
#include <filesystem>
#include <string>

#include "vstg/toolchains/diagnostics.hpp"
#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Options controlling ContentValidator.
    struct ContentValidationOptions
    {
        /// Report warnings as failures (ValidationReport::valid() becomes false).
    /// The option is recorded on the report and does not change which
    /// diagnostics are emitted.
        bool strictWarnings = false;

        /// Check that referenced texture names exist under textures/ when that
    /// directory contains at least one image file.  Art-less content (for
    /// example a freshly scaffolded project) is not penalized.
        bool checkTextureReferences = true;

        /// Warn about documents that nothing references (unreferenced characters,
    /// backgrounds, dialogue, patterns or stages).
        bool checkOrphanFiles = true;
    };

    /// Result of validating a content root or a single JSON document.
    struct ValidationReport
    {
        DiagnosticReport diagnostics;
        std::size_t filesChecked = 0;
        bool strict = false;

        /// True when no errors were reported (and, in strict mode, no warnings).
        [[nodiscard]] bool valid() const noexcept { return diagnostics.ok(strict); }
        [[nodiscard]] std::size_t errorCount() const noexcept { return diagnostics.errorCount(); }
        [[nodiscard]] std::size_t warningCount() const noexcept { return diagnostics.warningCount(); }

        /// Machine-readable report:
    /// {"valid":bool,"strict":bool,"filesChecked":N,"errorCount":N,
    ///  "warningCount":N,"infoCount":N,
    ///  "issues":[{severity,code,file,pointer,message},...]}
        [[nodiscard]] VSTG_TOOLCHAINS_API std::string toJson() const;

        /// Diagnostic lines followed by a one-line summary.
        [[nodiscard]] VSTG_TOOLCHAINS_API std::string toText() const;
    };

    /// Validates Vulkan STG content JSON (schema v2, with transparent v1 support).
///
/// `validate()` accepts a Designer project folder (a directory containing
/// `project.vstg.json`), a content root directory (a directory containing
/// `game.json`), or a single JSON document.  For a project folder the project
/// manifest is validated as well and the content root it points at is checked.
/// Validation covers every schema-v2 document type:
///
///  * game manifest, project manifest, characters, backgrounds, dialogue,
///    danmaku patterns, stages, screens/UI, stories/endings, fonts, audio
///    assets, bullet shapes/motions/lasers/advanced bullets, spell cards and
///    game configuration (including the GameScreenLayout `layout` block:
///    presets, rect ranges, colors and hudOverlayScreen references);
///  * per-document schema, JSON types/shapes, required fields, numeric ranges,
///    enums, localized text, colors/vectors/rects and content-relative paths;
///  * duplicate ids per category, and duplicate emitter ids within a pattern;
///  * filename/id mismatches (warning);
///  * cross-file references (game -> screens/story/stage/config/characters,
///    stage -> background/audio/dialogue/patterns/spell cards/characters,
///    screen -> next screen and action targets, story -> scenes/endings/
///    screens, and every authoring reference such as shapeId/motionId/fontId);
///  * unreferenced documents (warning; UI screens exempt), texture references
///    (warning, only when textures/ contains images), event ordering and a
///    final clear event (warnings).
///
/// Legacy v1 documents are validated with their historical rules, so older
/// projects keep working.  For a single file only that document's schema is
/// validated; cross-file checks are skipped (reported as an Info diagnostic).
/// Content problems are returned in the report; the validator only throws
/// ErrorKind::Io when the input path itself cannot be accessed.
    class VSTG_TOOLCHAINS_API ContentValidator
    {
    public:
        explicit ContentValidator(ContentValidationOptions options = {});

        [[nodiscard]] ValidationReport validate(const std::filesystem::path &contentRootOrFile) const;

        [[nodiscard]] const ContentValidationOptions &options() const noexcept { return options_; }

    private:
        ContentValidationOptions options_;
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_CONTENT_VALIDATOR_HPP_
