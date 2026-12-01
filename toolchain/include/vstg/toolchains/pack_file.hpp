#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PACK_FILE_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PACK_FILE_HPP_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/toolchains/diagnostics.hpp"
#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Content pack format (`.vstgpack`), version 1, as documented in
/// the documented `.vstgpack` v1 layout (see README.md and PackFile::verify()).
/// All integers are little-endian.
///
/// On-disk layout:
/// @code
///   u8   magic[8] = "VSTGPACK"
///   u16  version = 1
///   u16  entryCount
///   u32  headerSize = 28        (fixed total header size for version 1)
///   u32  indexOffset
///   u32  indexSize
///   u32  reserved = 0
///   ...  entry payloads, each starting on a 4-byte boundary ...
///   index at indexOffset:
///     for each entry: u16 pathLength, path bytes, u32 offset, u32 size, u32 crc32
/// @endcode
///
/// The fixed file prefix is 28 bytes and `headerSize` is 28: it counts the
/// complete fixed header (magic through the reserved field), matching the
/// convention used by the replay format. The packer writes zero-filled
/// alignment padding; CRCs are CRC-32/IEEE over the raw entry payload. Output
/// is deterministic: entries are sorted by their byte-wise path, no timestamps
/// are stored, and padding is zeroed.
    class VSTG_TOOLCHAINS_API PackFile
    {
    public:
        /// Format version written by this build.
        static constexpr std::uint16_t kVersion = 1;
        /// Value of the fixed `headerSize` field for version 1.
        static constexpr std::uint32_t kHeaderSizeField = 28;
        /// Number of bytes in the fixed file prefix (magic .. reserved).
        static constexpr std::size_t kFixedHeaderBytes = 28;
        /// ASCII magic bytes, without a trailing NUL.
        static constexpr char kMagic[8] = {'V', 'S', 'T', 'G', 'P', 'A', 'C', 'K'};

        /// One file record from the pack index.
        struct Entry
        {
            std::string path; ///< '/'-separated content-relative path (UTF-8).
            std::uint32_t offset = 0; ///< Absolute byte offset of the payload in the pack.
            std::uint32_t size = 0; ///< Payload size in bytes.
            std::uint32_t crc32 = 0; ///< CRC-32/IEEE of the payload.
        };

        /// Options for buildFromDirectory().
        struct BuildOptions
        {
            /// Exclude glob patterns (matched against content-relative paths; see
        /// vstg::toolchains::globMatch).  A pattern with no '/' is also matched
        /// against the basename.
            std::vector<std::string> excludePatterns;
        };

        PackFile() = default;

        /// Pack every regular file under `contentDir`.
    ///
    /// Files are relative to `contentDir` and stored in byte-wise sorted order.
    /// Symlinks are skipped.  Throws ErrorKind::Io when the directory cannot be
    /// read and ErrorKind::Format when a path cannot be represented portably in
    /// the pack format (too long, unsafe, not UTF-8, ...).
        [[nodiscard]] static PackFile buildFromDirectory(const std::filesystem::path &contentDir,
                                                         const BuildOptions &options = {});

        /// Read and structurally validate a pack file.
    ///
    /// Throws ErrorKind::Io when the file cannot be read and ErrorKind::Format
    /// when the header, index, bounds, paths (traversal safety / UTF-8) or
    /// duplicate paths are invalid.  Payload CRC mismatches are *not* fatal
    /// here; call verify() / verifyFile() for those.
        [[nodiscard]] static PackFile load(const std::filesystem::path &packPath);

        /// Same as load() but from an in-memory buffer.  `sourceName` is only used
    /// in error messages.
        [[nodiscard]] static PackFile parse(const std::vector<std::uint8_t> &bytes,
                                            const std::string &sourceName = "<memory>");

        /// Fully verify `packPath`, converting any load failure into a diagnostic
    /// instead of throwing.  Checks magic/version/header/index bounds, path
    /// traversal safety, duplicate paths, per-entry CRC and payload offsets.
        [[nodiscard]] static DiagnosticReport verifyFile(const std::filesystem::path &packPath);

        /// Serialize the pack into a canonical byte image (sorted is not forced
    /// here; buildFromDirectory() already returns sorted entries).
        [[nodiscard]] std::vector<std::uint8_t> serialize() const;

        /// Serialize and atomically write to `packPath` (parent dirs created).
        void save(const std::filesystem::path &packPath) const;

        /// Extract every entry below `directory`, creating parent directories.
    /// Paths are re-validated as traversal-safe.  Returns the number of files
    /// written.  Throws ErrorKind::Io on write failure.
        std::size_t unpackTo(const std::filesystem::path &directory) const;

        [[nodiscard]] const std::vector<Entry> &entries() const noexcept { return entries_; }
        [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
        [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }

        /// Case-sensitive lookup by content-relative path; nullptr when absent.
        [[nodiscard]] const Entry *find(std::string_view path) const noexcept;

        [[nodiscard]] bool contains(std::string_view path) const noexcept { return find(path) != nullptr; }

        /// Copy of an entry's payload bytes.  Throws ErrorKind::Usage when the
    /// index is out of range.
        [[nodiscard]] std::vector<std::uint8_t> entryBytes(std::size_t index) const;

        [[nodiscard]] std::vector<std::uint8_t> entryBytes(std::string_view path) const;

        /// Recompute the CRC-32 of an entry's payload.
        [[nodiscard]] std::uint32_t computeEntryCrc(std::size_t index) const;

        /// Verify the payload CRC of every entry (and warn about paths that only
    /// differ by ASCII case).  Structural validity is established by load().
        [[nodiscard]] DiagnosticReport verify() const;

        /// Machine-readable listing used by `vstg list --json`:
    /// {"source":..., "version":1, "entryCount":N, "totalSize":N,
    ///  "entries":[{"path","offset","size","crc32"}...]} (crc32 is a 0x string).
        [[nodiscard]] std::string toJson() const;

        /// Diagnostic source name, usually the path the pack was loaded from.
        [[nodiscard]] const std::string &sourceName() const noexcept { return sourceName_; }

    private:
        std::vector<Entry> entries_;
        std::vector<std::vector<std::uint8_t> > contents_; // contents_[i] is entries_[i]'s payload
        std::string sourceName_;
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_PACK_FILE_HPP_
