#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_ERROR_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_ERROR_HPP_

#include <stdexcept>
#include <string>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Broad category of a toolchain failure.  The CLI maps these onto its
/// documented process exit codes (see README.md).
    enum class ErrorKind
    {
        Io = 0, ///< Reading/writing/creating files or directories failed.
        Format = 1, ///< A file is malformed or violates its documented format.
        Validation = 2, ///< Content validation failed.
        ExternalTool = 3, ///< A required external executable could not be found.
        Process = 4, ///< An external executable ran but failed.
        Usage = 5, ///< Invalid API or CLI arguments.
        Internal = 6, ///< An invariant was violated; please report a bug.
    };

    /// Exception thrown by the vstg_toolchains library.  Every failure path in the
/// library reports through this type so embedders can handle errors uniformly
/// instead of relying on ad-hoc return codes.
    class VSTG_TOOLCHAINS_API Error : public std::runtime_error
    {
    public:
        Error(ErrorKind kind, const std::string &message);

        ~Error() override;

        Error(const Error &other);

        Error &operator=(const Error &other);

        Error(Error &&) noexcept = default;

        Error &operator=(Error &&) noexcept = default;

        /// Failure category.
        [[nodiscard]] ErrorKind kind() const noexcept { return kind_; }

    private:
        ErrorKind kind_;
    };

    /// Stable, lowercase name of an ErrorKind ("io", "format", "validation", ...).
    [[nodiscard]] VSTG_TOOLCHAINS_API const char *errorKindName(ErrorKind kind) noexcept;

    /// Process exit code the vstg CLI uses for a given failure category.
    [[nodiscard]] VSTG_TOOLCHAINS_API int exitCodeFor(ErrorKind kind) noexcept;

    /// Convenience helper that throws an Error.
    [[noreturn]] VSTG_TOOLCHAINS_API void fail(ErrorKind kind, const std::string &message);
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_ERROR_HPP_
