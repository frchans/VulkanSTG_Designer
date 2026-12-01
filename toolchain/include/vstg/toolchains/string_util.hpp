#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_STRING_UTIL_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_STRING_UTIL_HPP_

#include <cstdint>
#include <string>
#include <string_view>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// True when `text` is well-formed UTF-8 (no overlong encodings, no
/// surrogates, nothing above U+10FFFF).  Content JSON must be UTF-8.
    [[nodiscard]] VSTG_TOOLCHAINS_API bool isValidUtf8(std::string_view text) noexcept;

    /// Lowercase ASCII letters, leaving all other bytes untouched.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string toLowerAscii(std::string_view text);

    /// Strip leading/trailing ASCII whitespace (space, \\t, \\r, \\n).
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string trimAscii(std::string_view text);

    [[nodiscard]] VSTG_TOOLCHAINS_API bool startsWith(std::string_view text, std::string_view prefix) noexcept;

    [[nodiscard]] VSTG_TOOLCHAINS_API bool endsWith(std::string_view text, std::string_view suffix) noexcept;

    /// Turn a display name into a filesystem/ID-safe slug.
///
/// ASCII letters are lowercased, ASCII digits are kept, every other character
/// (including each byte of a non-ASCII UTF-8 sequence) collapses into a single
/// separator, and leading/trailing separators are removed.
///   slugify("My First Game!") == "my_first_game"
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string slugify(std::string_view text, char separator = '_');

    /// Make a valid C++ identifier out of arbitrary text.
///
/// Invalid characters are replaced by '_', a leading digit is prefixed with
/// '_', and an empty result becomes "spv".
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string sanitizeIdentifier(std::string_view text);

    /// Format an unsigned 32-bit integer as 8 lowercase hex digits (no prefix).
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string hex32(std::uint32_t value);

    /// Format an unsigned 64-bit integer as 16 lowercase hex digits (no prefix).
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string hex64(std::uint64_t value);

    /// Format a Unix timestamp as ISO-8601 UTC, e.g. "2026-11-29T00:00:00Z".
/// Returns an empty string when the value cannot be represented on this
/// platform (e.g. negative values on Windows).
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string formatUtcTimestamp(std::int64_t unixSeconds);
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_STRING_UTIL_HPP_
