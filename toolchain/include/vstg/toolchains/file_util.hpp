#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_FILE_UTIL_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_FILE_UTIL_HPP_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Read a whole file as bytes.  Throws ErrorKind::Io on failure.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::vector<std::uint8_t> readFileBytes(const std::filesystem::path &path);

    /// Read a whole file as text.  Throws ErrorKind::Io on failure.
    [[nodiscard]] VSTG_TOOLCHAINS_API std::string readTextFile(const std::filesystem::path &path);

    /// Write bytes to `path`, creating parent directories as needed.
///
/// The write is atomic where the platform permits it: bytes go to a unique
/// temporary file next to the destination which is then renamed into place.
/// Throws ErrorKind::Io on failure.
VSTG_TOOLCHAINS_API void writeFileBytes(const std::filesystem::path &path, const void *data, std::size_t size);

    /// Overload for byte vectors.
VSTG_TOOLCHAINS_API void writeFileBytes(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes);

    /// Write text (no newline translation, UTF-8 on every platform).
VSTG_TOOLCHAINS_API void writeTextFile(const std::filesystem::path &path, std::string_view text);
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_FILE_UTIL_HPP_
