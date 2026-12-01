#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PATH_UTIL_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PATH_UTIL_HPP_

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Convert a path to its generic (forward-slash separated) UTF-8 representation.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string toGenericString(const std::filesystem::path &path);

    /// Return an empty string when `relativePath` is a portable, traversal-safe
/// content-relative path, otherwise a human-readable reason why it is rejected.
///
/// A safe path is non-empty, relative, '/'-separated, contains no empty, "."
/// or ".." segments, no NUL/control characters, no backslashes, none of the
/// characters Windows forbids in file names (< > : " | ? *), no segment ending
/// in a space or dot, no Windows reserved device names (CON, PRN, AUX, NUL,
/// COM1-9, LPT1-9), no segment longer than 255 bytes and no total length over
/// 4095 bytes.  This is deliberately stricter than POSIX so that a pack
/// produced on Linux always extracts safely on Windows and vice versa.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string validateSafeRelativePath(std::string_view relativePath);

    /// isSafeRelativePath(relativePath) == validateSafeRelativePath(relativePath).empty()
    [[nodiscard]] VSTG_TOOLCHAINS_API bool isSafeRelativePath(std::string_view relativePath) noexcept;

    /// Join a safe content-relative path onto `root`.
/// Throws ErrorKind::Format when `relativePath` is not traversal-safe.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::filesystem::path safeJoin(const std::filesystem::path &root,
                                                                     std::string_view relativePath);

    /// Shell-style glob match used by `vstg pack --exclude`.
///
/// Supported syntax: `*` matches any run of characters except '/', `?` matches
/// any single character except '/', `**` matches any run including '/', and
/// `**/` matches zero or more leading directories.  There is no escaping and
/// no character-class syntax; matching is byte-exact (case sensitive).
    [[nodiscard]] VSTG_TOOLCHAINS_API bool globMatch(std::string_view pattern, std::string_view text) noexcept;

    /// Normalize user-supplied exclude patterns: trim, convert '\\' to '/', strip a
/// leading "./", expand a trailing '/' to "/**", and drop empty patterns.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::vector<std::string> normalizeExcludePatterns(
        const std::vector<std::string> &patterns);

    /// True when `relativePath` matches at least one normalizeExcludePatterns()
/// entry.  A pattern without any '/' is also matched against the basename, so
/// `--exclude "*.tmp"` excludes nested files too.
    [[nodiscard]] VSTG_TOOLCHAINS_API bool isExcluded(std::string_view relativePath,
                                                      const std::vector<std::string> &normalizedPatterns);

    /// Recursively collect regular files under `root` as sorted '/'-separated
/// relative paths.  Symlinks are skipped (a symlink is not a regular file in
/// the sense of the pack format) and traversal errors throw ErrorKind::Io.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::vector<std::string> collectRegularFiles(const std::filesystem::path &root);
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PATH_UTIL_HPP_
