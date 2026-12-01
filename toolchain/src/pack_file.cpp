#include "vstg/toolchains/pack_file.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <system_error>

#include <nlohmann/json.hpp>

#include "detail/bytes.hpp"
#include "vstg/toolchains/crc32.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains
{
    namespace
    {
        using detail::appendBytes;
        using detail::appendU16;
        using detail::appendU32;
        using detail::readU16;
        using detail::readU32;

        std::uint32_t checkedU32(std::uintmax_t value, const std::string &what)
        {
            if (value > static_cast<std::uintmax_t>(std::numeric_limits<std::uint32_t>::max()))
            {
                fail(ErrorKind::Format, what + " exceeds the 4 GiB pack format limit");
            }
            return static_cast<std::uint32_t>(value);
        }
    } // namespace

    PackFile PackFile::buildFromDirectory(const std::filesystem::path &contentDir, const BuildOptions &options)
    {
        const std::vector<std::string> files = collectRegularFiles(contentDir);
        const std::vector<std::string> patterns = normalizeExcludePatterns(options.excludePatterns);

        PackFile pack;
        pack.sourceName_ = toGenericString(contentDir);
        for (const std::string &relativePath: files)
        {
            if (isExcluded(relativePath, patterns)) { continue; }
            const std::string pathProblem = validateSafeRelativePath(relativePath);
            if (!pathProblem.empty())
            {
                fail(ErrorKind::Format,
                     "cannot pack \"" + relativePath + "\": " + pathProblem +
                     " (pack paths must be portable across Windows, Linux and macOS)");
            }
            if (relativePath.size() > std::numeric_limits<std::uint16_t>::max())
            {
                fail(ErrorKind::Format, "cannot pack \"" + relativePath + "\": path is too long for the pack format");
            }
            std::vector<std::uint8_t> bytes = readFileBytes(contentDir / std::filesystem::path(relativePath));
            if (bytes.size() > std::numeric_limits<std::uint32_t>::max())
            {
                fail(ErrorKind::Format, "cannot pack \"" + relativePath + "\": file is too large for the pack format");
            }
            Entry entry;
            entry.path = relativePath;
            entry.size = checkedU32(bytes.size(), "entry \"" + relativePath + "\"");
            entry.crc32 = crc32(bytes.data(), bytes.size());
            pack.entries_.push_back(std::move(entry));
            pack.contents_.push_back(std::move(bytes));
        }
        if (pack.entries_.size() > std::numeric_limits<std::uint16_t>::max())
        {
            fail(ErrorKind::Format, "content directory contains too many files for the pack format (maximum 65535)");
        }
        // Serialize once so the returned PackFile carries the final offsets and CRCs
        // exactly as they would appear on disk; parse() doubles as a writer check.
        const std::vector<std::uint8_t> image = pack.serialize();
        return PackFile::parse(image, pack.sourceName_);
    }

    PackFile PackFile::load(const std::filesystem::path &packPath)
    {
        const std::vector<std::uint8_t> bytes = readFileBytes(packPath);
        return parse(bytes, toGenericString(packPath));
    }

    PackFile PackFile::parse(const std::vector<std::uint8_t> &bytes, const std::string &sourceName)
    {
        const auto failFormat = [&sourceName](const std::string &message) -> void
        {
            fail(ErrorKind::Format, (sourceName.empty() ? std::string("pack") : sourceName) + ": " + message);
        };

        if (bytes.size() < kFixedHeaderBytes)
        {
            failFormat("file is too small (" + std::to_string(bytes.size()) +
                       " bytes); a vstgpack v1 header needs at least " + std::to_string(kFixedHeaderBytes) + " bytes");
        }
        if (std::memcmp(bytes.data(), kMagic, sizeof(kMagic)) != 0) { failFormat("bad magic; expected \"VSTGPACK\""); }
        const std::uint16_t version = readU16(bytes.data() + 8);
        if (version != kVersion)
        {
            failFormat("unsupported version " + std::to_string(version) + " (this build reads version 1)");
        }
        const std::uint16_t entryCount = readU16(bytes.data() + 10);
        const std::uint32_t headerSize = readU32(bytes.data() + 12);
        if (headerSize != kHeaderSizeField)
        {
            failFormat("unsupported headerSize " + std::to_string(headerSize) +
                       " (version 1 requires headerSize 28)");
        }
        const std::uint32_t indexOffset = readU32(bytes.data() + 16);
        const std::uint32_t indexSize = readU32(bytes.data() + 20);
        const std::uint32_t reserved = readU32(bytes.data() + 24);
        if (reserved != 0) { failFormat("reserved header field is non-zero (must be 0)"); }
        if (indexOffset % 4u != 0u)
        {
            failFormat("indexOffset " + std::to_string(indexOffset) + " is not 4-byte aligned");
        }
        if (indexOffset < kFixedHeaderBytes)
        {
            failFormat("indexOffset " + std::to_string(indexOffset) + " points inside the fixed header");
        }
        if (indexOffset > bytes.size())
        {
            failFormat("indexOffset " + std::to_string(indexOffset) + " is past the end of the file");
        }
        if (static_cast<std::uint64_t>(indexOffset) + indexSize > bytes.size())
        {
            failFormat("index (" + std::to_string(indexSize) + " bytes at offset " + std::to_string(indexOffset) +
                       ") extends past the end of the file");
        }

        PackFile pack;
        pack.sourceName_ = sourceName;
        pack.entries_.reserve(entryCount);
        pack.contents_.reserve(entryCount);

        std::set<std::string> seenPaths;
        std::size_t position = indexOffset;
        const std::size_t indexEnd = static_cast<std::size_t>(indexOffset) + indexSize;
        for (std::uint32_t index = 0; index < entryCount; ++index)
        {
            if (indexEnd - position < 2)
            {
                failFormat("index is truncated while reading the path length of entry " + std::to_string(index));
            }
            const std::uint16_t pathLength = readU16(bytes.data() + position);
            position += 2;
            if (pathLength == 0) { failFormat("entry " + std::to_string(index) + " has an empty path"); }
            if (indexEnd - position < pathLength)
            {
                failFormat("index is truncated while reading the path of entry " + std::to_string(index));
            }
            std::string path(reinterpret_cast<const char *>(bytes.data() + position), pathLength);
            position += pathLength;
            if (indexEnd - position < 12)
            {
                failFormat("index is truncated while reading the record of entry " + std::to_string(index));
            }
            Entry entry;
            entry.path = std::move(path);
            entry.offset = readU32(bytes.data() + position);
            entry.size = readU32(bytes.data() + position + 4);
            entry.crc32 = readU32(bytes.data() + position + 8);
            position += 12;

            if (!isValidUtf8(entry.path)) { failFormat("entry " + std::to_string(index) + " path is not valid UTF-8"); }
            const std::string pathProblem = validateSafeRelativePath(entry.path);
            if (!pathProblem.empty())
            {
                failFormat("entry " + std::to_string(index) + " (\"" + entry.path +
                           "\") is not traversal-safe: " + pathProblem);
            }
            if (!seenPaths.insert(entry.path).second) { failFormat("duplicate entry path \"" + entry.path + "\""); }
            if (entry.offset % 4u != 0u)
            {
                failFormat("entry \"" + entry.path + "\" offset " + std::to_string(entry.offset) +
                           " is not 4-byte aligned");
            }
            if (entry.offset < kFixedHeaderBytes)
            {
                failFormat("entry \"" + entry.path + "\" payload points inside the fixed header");
            }
            if (static_cast<std::uint64_t>(entry.offset) + entry.size > indexOffset)
            {
                failFormat("entry \"" + entry.path + "\" payload range [" + std::to_string(entry.offset) + ", " +
                           std::to_string(static_cast<std::uint64_t>(entry.offset) + entry.size) +
                           ") exceeds the payload area ending at " + std::to_string(indexOffset));
            }
            std::vector<std::uint8_t> payload(bytes.data() + entry.offset, bytes.data() + entry.offset + entry.size);
            pack.entries_.push_back(std::move(entry));
            pack.contents_.push_back(std::move(payload));
        }
        if (position != indexEnd)
        {
            failFormat("index has " + std::to_string(indexEnd - position) + " unexpected trailing byte(s) after " +
                       std::to_string(entryCount) + " entries");
        }
        return pack;
    }

    DiagnosticReport PackFile::verifyFile(const std::filesystem::path &packPath)
    {
        DiagnosticReport report;
        try
        {
            const PackFile pack = load(packPath);
            report.merge(pack.verify());
        } catch (const Error &error)
        {
            const bool io = error.kind() == ErrorKind::Io;
            report.add(Severity::Error, io ? "pack.io" : "pack.format", toGenericString(packPath), "", error.what());
        } catch (const std::exception &error)
        {
            report.add(Severity::Error, "pack.internal", toGenericString(packPath), "", error.what());
        }
        return report;
    }

    std::vector<std::uint8_t> PackFile::serialize() const
    {
        if (contents_.size() != entries_.size()) { fail(ErrorKind::Internal, "PackFile entry/payload mismatch"); }
        if (entries_.size() > std::numeric_limits<std::uint16_t>::max())
        {
            fail(ErrorKind::Format, "too many entries for the pack format (maximum 65535)");
        }

        std::vector<std::uint8_t> payloadArea;
        std::vector<std::uint32_t> offsets(entries_.size(), 0);
        std::vector<std::uint32_t> crcs(entries_.size(), 0);
        std::set<std::string> seenPaths;

        for (std::size_t index = 0; index < entries_.size(); ++index)
        {
            const Entry &entry = entries_[index];
            const std::vector<std::uint8_t> &content = contents_[index];
            if (entry.path.empty()) { fail(ErrorKind::Format, "cannot serialize a pack with an empty entry path"); }
            if (entry.path.size() > std::numeric_limits<std::uint16_t>::max())
            {
                fail(ErrorKind::Format, "entry path is too long for the pack format: " + entry.path);
            }
            if (!isValidUtf8(entry.path)) { fail(ErrorKind::Format, "entry path is not valid UTF-8: " + entry.path); }
            const std::string pathProblem = validateSafeRelativePath(entry.path);
            if (!pathProblem.empty())
            {
                fail(ErrorKind::Format, "unsafe pack entry path \"" + entry.path + "\": " + pathProblem);
            }
            if (!seenPaths.insert(entry.path).second)
            {
                fail(ErrorKind::Format, "duplicate pack entry path \"" + entry.path + "\"");
            }
            if (content.size() > std::numeric_limits<std::uint32_t>::max())
            {
                fail(ErrorKind::Format, "entry payload is too large for the pack format: " + entry.path);
            }
            const std::uint64_t offset = static_cast<std::uint64_t>(kFixedHeaderBytes) + payloadArea.size();
            if (offset > std::numeric_limits<std::uint32_t>::max())
            {
                fail(ErrorKind::Format, "pack payload exceeds the 4 GiB pack format limit");
            }
            offsets[index] = static_cast<std::uint32_t>(offset);
            crcs[index] = crc32(content.data(), content.size());
            payloadArea.insert(payloadArea.end(), content.begin(), content.end());
            while (payloadArea.size() % 4u != 0u) { payloadArea.push_back(0); }
        }

        const std::uint64_t indexOffset64 = static_cast<std::uint64_t>(kFixedHeaderBytes) + payloadArea.size();
        if (indexOffset64 > std::numeric_limits<std::uint32_t>::max())
        {
            fail(ErrorKind::Format, "pack is too large for the pack format (index offset exceeds 4 GiB)");
        }
        const std::uint32_t indexOffset = static_cast<std::uint32_t>(indexOffset64);

        std::vector<std::uint8_t> indexArea;
        indexArea.reserve(entries_.size() * 16);
        for (std::size_t i = 0; i < entries_.size(); ++i)
        {
            appendU16(indexArea, static_cast<std::uint16_t>(entries_[i].path.size()));
            appendBytes(indexArea, entries_[i].path.data(), entries_[i].path.size());
            appendU32(indexArea, offsets[i]);
            appendU32(indexArea, static_cast<std::uint32_t>(contents_[i].size()));
            appendU32(indexArea, crcs[i]);
        }
        if (indexArea.size() > std::numeric_limits<std::uint32_t>::max())
        {
            fail(ErrorKind::Format, "pack index is too large for the pack format");
        }
        if (indexOffset64 + indexArea.size() > std::numeric_limits<std::uint32_t>::max())
        {
            fail(ErrorKind::Format, "pack is too large for the pack format (exceeds 4 GiB)");
        }

        std::vector<std::uint8_t> image;
        image.reserve(kFixedHeaderBytes + payloadArea.size() + indexArea.size());
        image.insert(image.end(), kMagic, kMagic + sizeof(kMagic));
        appendU16(image, kVersion);
        appendU16(image, static_cast<std::uint16_t>(entries_.size()));
        appendU32(image, kHeaderSizeField);
        appendU32(image, indexOffset);
        appendU32(image, static_cast<std::uint32_t>(indexArea.size()));
        appendU32(image, 0); // reserved
        image.insert(image.end(), payloadArea.begin(), payloadArea.end());
        image.insert(image.end(), indexArea.begin(), indexArea.end());
        return image;
    }

    void PackFile::save(const std::filesystem::path &packPath) const { writeFileBytes(packPath, serialize()); }

    std::size_t PackFile::unpackTo(const std::filesystem::path &directory) const
    {
        std::size_t written = 0;
        for (std::size_t index = 0; index < entries_.size(); ++index)
        {
            const std::filesystem::path target = safeJoin(directory, entries_[index].path);
            writeFileBytes(target, contents_[index]);
            ++written;
        }
        return written;
    }

    const PackFile::Entry *PackFile::find(std::string_view path) const noexcept
    {
        for (const Entry &entry: entries_) { if (entry.path == path) { return &entry; } }
        return nullptr;
    }

    std::vector<std::uint8_t> PackFile::entryBytes(std::size_t index) const
    {
        if (index >= contents_.size())
        {
            fail(ErrorKind::Usage, "pack entry index " + std::to_string(index) + " is out of range (" +
                                   std::to_string(contents_.size()) + " entries)");
        }
        return contents_[index];
    }

    std::vector<std::uint8_t> PackFile::entryBytes(std::string_view path) const
    {
        for (std::size_t index = 0; index < entries_.size(); ++index)
        {
            if (entries_[index].path == path) { return contents_[index]; }
        }
        fail(ErrorKind::Usage, "pack has no entry named \"" + std::string(path) + "\"");
    }

    std::uint32_t PackFile::computeEntryCrc(std::size_t index) const
    {
        if (index >= contents_.size())
        {
            fail(ErrorKind::Usage, "pack entry index " + std::to_string(index) + " is out of range");
        }
        return crc32(contents_[index].data(), contents_[index].size());
    }

    std::string PackFile::toJson() const
    {
        nlohmann::ordered_json root;
        root["source"] = sourceName_;
        root["version"] = kVersion;
        root["entryCount"] = entries_.size();
        std::uint64_t totalSize = 0;
        for (const Entry &entry: entries_) { totalSize += entry.size; }
        root["totalSize"] = totalSize;
        nlohmann::ordered_json entries = nlohmann::ordered_json::array();
        for (const Entry &entry: entries_)
        {
            nlohmann::ordered_json item;
            item["path"] = entry.path;
            item["offset"] = entry.offset;
            item["size"] = entry.size;
            item["crc32"] = "0x" + hex32(entry.crc32);
            entries.push_back(std::move(item));
        }
        root["entries"] = std::move(entries);
        return root.dump(2) + "\n";
    }

    DiagnosticReport PackFile::verify() const
    {
        DiagnosticReport report;
        if (contents_.size() != entries_.size())
        {
            report.add(Severity::Error, "pack.internal", sourceName_, "", "entry/payload count mismatch");
            return report;
        }
        std::set<std::string> caseFoldedPaths;
        for (std::size_t index = 0; index < entries_.size(); ++index)
        {
            const Entry &entry = entries_[index];
            const std::uint32_t computed = computeEntryCrc(index);
            if (computed != entry.crc32)
            {
                report.add(Severity::Error, "pack.crcMismatch", entry.path, "",
                           "CRC mismatch: index stores 0x" + hex32(entry.crc32) + " but payload computes 0x" +
                           hex32(computed));
            }
            if (!caseFoldedPaths.insert(toLowerAscii(entry.path)).second)
            {
                report.add(Severity::Warning, "pack.caseInsensitiveDuplicate", entry.path, "",
                           "another entry differs only by ASCII case; extraction on a case-insensitive filesystem "
                           "will collide");
            }
        }
        return report;
    }
} // namespace vstg::toolchains
