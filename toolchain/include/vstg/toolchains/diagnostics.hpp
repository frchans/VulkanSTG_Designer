#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_DIAGNOSTICS_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_DIAGNOSTICS_HPP_

#include <cstddef>
#include <string>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Severity of a diagnostic produced by validation/verification.
    enum class Severity
    {
        Info = 0, ///< Informational; never affects success.
        Warning = 1, ///< Suspicious but valid content; fatal in --strict mode.
        Error = 2, ///< Invalid content/format; always fatal.
    };

    /// Stable lowercase name of a severity ("info", "warning", "error").
    [[nodiscard]] VSTG_TOOLCHAINS_API const char *severityName(Severity severity) noexcept;

    /// One issue found while validating content or verifying a binary artifact.
///
/// `code` is a stable, machine-readable identifier (for example
/// "schema.invalidType"); scripts should match on it rather than on the
/// human-readable message.  `file` is the path as shown to the user and
/// `pointer` is an RFC 6901 JSON pointer for JSON content (empty when not
/// applicable).
    struct Diagnostic
    {
        Severity severity = Severity::Error;
        std::string code;
        std::string file;
        std::string pointer;
        std::string message;
    };

    /// Ordered collection of diagnostics with small reporting helpers.
///
/// Library functions return a DiagnosticReport (or a wrapper around one) rather
/// than throwing for content-level problems, so a single run can report every
/// issue it found.
    class VSTG_TOOLCHAINS_API DiagnosticReport
    {
    public:
        /// Append one diagnostic.
        void add(Severity severity, std::string code, std::string file, std::string pointer, std::string message);

        /// Append every diagnostic of `other` after the current ones.
        void merge(const DiagnosticReport &other);

        /// Append a report and shift the reported path prefix (used when merging a
    /// per-file report into a content-root report).
        void merge(const DiagnosticReport &other, const std::string &filePrefix);

        [[nodiscard]] const std::vector<Diagnostic> &diagnostics() const noexcept { return diagnostics_; }
        [[nodiscard]] std::size_t size() const noexcept { return diagnostics_.size(); }
        [[nodiscard]] bool empty() const noexcept { return diagnostics_.empty(); }

        [[nodiscard]] std::size_t errorCount() const noexcept;

        [[nodiscard]] std::size_t warningCount() const noexcept;

        [[nodiscard]] std::size_t infoCount() const noexcept;

        /// True when there are no errors.  With `strictWarnings` warnings are also
    /// treated as failures.
        [[nodiscard]] bool ok(bool strictWarnings = false) const noexcept;

        /// Generic JSON object: {"ok":bool,"errorCount":N,"warningCount":N,
    /// "infoCount":N,"diagnostics":[{severity,code,file,pointer,message},...]}
        [[nodiscard]] std::string toJson() const;

        /// Human readable one-line-per-diagnostic rendering.
        [[nodiscard]] std::string toText() const;

    private:
        std::vector<Diagnostic> diagnostics_;
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_DIAGNOSTICS_HPP_
