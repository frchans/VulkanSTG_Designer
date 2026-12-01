#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/crc32.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/pack_file.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

namespace
{
    void putU16(std::vector<std::uint8_t> &out, std::uint16_t value)
    {
        out.push_back(static_cast<std::uint8_t>(value & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
    }

    void putU32(std::vector<std::uint8_t> &out, std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
        }
    }

    void setU32(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            bytes[offset + static_cast<std::size_t>(shift / 8)] =
                    static_cast<std::uint8_t>((value >> shift) & 0xFFu);
        }
    }

    std::uint16_t u16At(const std::vector<std::uint8_t> &bytes, std::size_t offset)
    {
        return static_cast<std::uint16_t>(bytes[offset]) |
               static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[offset + 1]) << 8);
    }

    std::uint32_t u32At(const std::vector<std::uint8_t> &bytes, std::size_t offset)
    {
        return static_cast<std::uint32_t>(bytes[offset]) |
               static_cast<std::uint32_t>(bytes[offset + 1]) << 8 |
               static_cast<std::uint32_t>(bytes[offset + 2]) << 16 |
               static_cast<std::uint32_t>(bytes[offset + 3]) << 24;
    }

    struct RawFile
    {
        std::string path;
        std::vector<std::uint8_t> data;
    };

    /// Hand-build a structurally valid pack, used to exercise malformed variants
/// that the writer refuses to produce.
    std::vector<std::uint8_t> makeManualPack(const std::vector<RawFile> &files)
    {
        std::vector<std::uint8_t> payload;
        std::vector<std::uint32_t> offsets;
        std::vector<std::uint32_t> sizes;
        std::vector<std::uint32_t> crcs;
        for (const RawFile &file: files)
        {
            offsets.push_back(static_cast<std::uint32_t>(28 + payload.size()));
            sizes.push_back(static_cast<std::uint32_t>(file.data.size()));
            crcs.push_back(crc32(file.data.data(), file.data.size()));
            payload.insert(payload.end(), file.data.begin(), file.data.end());
            while (payload.size() % 4 != 0) { payload.push_back(0); }
        }
        const std::uint32_t indexOffset = static_cast<std::uint32_t>(28 + payload.size());
        std::vector<std::uint8_t> index;
        for (std::size_t i = 0; i < files.size(); ++i)
        {
            putU16(index, static_cast<std::uint16_t>(files[i].path.size()));
            index.insert(index.end(), files[i].path.begin(), files[i].path.end());
            putU32(index, offsets[i]);
            putU32(index, sizes[i]);
            putU32(index, crcs[i]);
        }
        std::vector<std::uint8_t> bytes;
        const char magic[8] = {'V', 'S', 'T', 'G', 'P', 'A', 'C', 'K'};
        bytes.insert(bytes.end(), magic, magic + 8);
        putU16(bytes, 1);
        putU16(bytes, static_cast<std::uint16_t>(files.size()));
        putU32(bytes, 28);
        putU32(bytes, indexOffset);
        putU32(bytes, static_cast<std::uint32_t>(index.size()));
        putU32(bytes, 0);
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        bytes.insert(bytes.end(), index.begin(), index.end());
        return bytes;
    }

    bool hasDiagnostic(const DiagnosticReport &report, const std::string &code)
    {
        for (const Diagnostic &diagnostic: report.diagnostics()) { if (diagnostic.code == code) { return true; } }
        return false;
    }
} // namespace

VSTG_TEST (packBuildSortedFilteredAndAligned)
{
    TempDir content;
    content.write("game.json", "{\"formatVersion\": 1}\n");
    std::vector<std::uint8_t> binary(256);
    for (int i = 0; i < 256; ++i) { binary[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(i); }
    content.writeBytes("nested/data.bin", binary);
    content.write("nested/note.tmp", "temporary");
    content.write("doc/readme.md", "# docs\n");
    content.write("empty.txt", "");

    PackFile::BuildOptions options;
    options.excludePatterns = {"*.tmp", "*.md"};
    const PackFile pack = PackFile::buildFromDirectory(content.path(), options);

    CHECK_EQ(pack.size(), std::size_t(3));
    CHECK_EQ(pack.entries()[0].path, std::string("empty.txt"));
    CHECK_EQ(pack.entries()[1].path, std::string("game.json"));
    CHECK_EQ(pack.entries()[2].path, std::string("nested/data.bin"));
    CHECK_EQ(pack.entries()[2].size, std::uint32_t(256));
    CHECK_EQ(pack.entries()[2].crc32, crc32(binary.data(), binary.size()));
    CHECK_EQ(pack.computeEntryCrc(2), crc32(binary.data(), binary.size()));
    CHECK_TRUE(pack.contains("game.json"));
    CHECK_FALSE(pack.contains("doc/readme.md"));
    CHECK_TRUE(pack.find("nested/data.bin") != nullptr);
    CHECK_TRUE(pack.find("missing.txt") == nullptr);
    CHECK_EQ(pack.entryBytes("empty.txt").size(), std::size_t(0));
    CHECK_TRUE(pack.entryBytes("game.json") == readFileBytes(content.file("game.json")));

    const std::vector<std::uint8_t> bytes = pack.serialize();
    CHECK_TRUE(bytes.size() >= PackFile::kFixedHeaderBytes);
    CHECK_EQ(std::string(reinterpret_cast<const char *>(bytes.data()), 8), std::string("VSTGPACK"));
    CHECK_EQ(u16At(bytes, 8), std::uint16_t(1));
    CHECK_EQ(u16At(bytes, 10), std::uint16_t(3));
    CHECK_EQ(u32At(bytes, 12), std::uint32_t(28));
    const std::uint32_t indexOffset = u32At(bytes, 16);
    const std::uint32_t indexSize = u32At(bytes, 20);
    CHECK_EQ(u32At(bytes, 24), std::uint32_t(0));
    CHECK_EQ(indexOffset % 4, std::uint32_t(0));
    CHECK_EQ(static_cast<std::size_t>(indexOffset) + indexSize, bytes.size());
    std::size_t expectedIndexSize = 0;
    for (const PackFile::Entry &entry: pack.entries())
    {
        CHECK_EQ(entry.offset % 4, std::uint32_t(0));
        expectedIndexSize += 2 + entry.path.size() + 12;
    }
    CHECK_EQ(indexSize, static_cast<std::uint32_t>(expectedIndexSize));
}

VSTG_TEST (packRoundTripIsDeterministicAndVerifies)
{
    TempDir content;
    content.write("game.json", "{\n  \"formatVersion\": 1,\n  \"id\": \"demo\"\n}\n");
    content.write("characters/player.json", "{\"formatVersion\": 1, \"id\": \"player\"}\n");
    content.write("empty.bin", "");
    content.write("unused.txt", "excluded");

    PackFile::BuildOptions options;
    options.excludePatterns = {"*.txt"};
    const PackFile first = PackFile::buildFromDirectory(content.path(), options);
    const PackFile second = PackFile::buildFromDirectory(content.path(), options);
    CHECK_EQ(first.size(), std::size_t(3));
    CHECK_TRUE(first.serialize() == second.serialize());

    const std::filesystem::path packPath = content.file("demo.vstgpack");
    first.save(packPath);
    const PackFile loaded = PackFile::load(packPath);
    CHECK_EQ(loaded.size(), first.size());
    CHECK_TRUE(loaded.serialize() == first.serialize());
    for (std::size_t i = 0; i < loaded.size(); ++i)
    {
        CHECK_EQ(loaded.entries()[i].path, first.entries()[i].path);
        CHECK_EQ(loaded.entries()[i].size, first.entries()[i].size);
        CHECK_EQ(loaded.entries()[i].crc32, first.entries()[i].crc32);
        CHECK_TRUE(loaded.entryBytes(i) == first.entryBytes(i));
    }

    const DiagnosticReport objectReport = loaded.verify();
    CHECK_TRUE(objectReport.ok(false));
    const DiagnosticReport fileReport = PackFile::verifyFile(packPath);
    CHECK_TRUE(fileReport.ok(false));

    TempDir unpacked;
    CHECK_EQ(loaded.unpackTo(unpacked.path()), std::size_t(3));
    CHECK_TRUE(readTextFile(unpacked.file("game.json")) == readTextFile(content.file("game.json")));
    CHECK_TRUE(readTextFile(unpacked.file("characters/player.json")) ==
               readTextFile(content.file("characters/player.json")));
    CHECK_TRUE(readFileBytes(unpacked.file("empty.bin")).empty());

    CHECK_TRUE(loaded.toJson().find("\"entryCount\": 3") != std::string::npos);
}

VSTG_TEST (packEmptyDirectoryProducesMinimalPack)
{
    TempDir content;
    const PackFile pack = PackFile::buildFromDirectory(content.path());
    CHECK_EQ(pack.size(), std::size_t(0));
    const std::vector<std::uint8_t> bytes = pack.serialize();
    CHECK_EQ(bytes.size(), PackFile::kFixedHeaderBytes);
    const std::filesystem::path path = content.file("empty.vstgpack");
    pack.save(path);
    const PackFile loaded = PackFile::load(path);
    CHECK_EQ(loaded.size(), std::size_t(0));
    CHECK_TRUE(loaded.verify().ok(false));
    TempDir destination;
    CHECK_EQ(loaded.unpackTo(destination.path()), std::size_t(0));
}

VSTG_TEST (packCorruptionDetectedByVerify)
{
    TempDir content;
    content.write("data.txt", "hello world");
    const PackFile pack = PackFile::buildFromDirectory(content.path());
    const std::filesystem::path path = content.file("corrupt.vstgpack");
    pack.save(path);

    std::vector<std::uint8_t> bytes = readFileBytes(path);
    const std::uint32_t payloadOffset = pack.entries()[0].offset;
    bytes[payloadOffset] ^= 0xFFu;
    writeFileBytes(path, bytes);

    const PackFile loaded = PackFile::load(path); // Structure is still fine.
    CHECK_TRUE(loaded.computeEntryCrc(0) != pack.entries()[0].crc32);
    const DiagnosticReport report = PackFile::verifyFile(path);
    CHECK_FALSE(report.ok(false));
    CHECK_TRUE(hasDiagnostic(report, "pack.crcMismatch"));
    CHECK_FALSE(loaded.verify().ok(false));
}

VSTG_TEST (packRejectsMalformedArchives)
{
    TempDir temp;
    const std::vector<std::uint8_t> good = makeManualPack({{"a.txt", {'h', 'i'}}});
    CHECK_TRUE(PackFile::parse(good, "good").size() == 1);

    const auto expectFormatFailure = [&](const std::vector<std::uint8_t> &bytes, const std::string &name)
    {
        temp.writeBytes(name, bytes);
        const DiagnosticReport report = PackFile::verifyFile(temp.file(name));
        CHECK_FALSE(report.ok(false));
        CHECK_TRUE(hasDiagnostic(report, "pack.format"));
    };

    std::vector<std::uint8_t> badMagic = good;
    badMagic[0] = 'X';
    expectFormatFailure(badMagic, "bad_magic.vstgpack");

    std::vector<std::uint8_t> badVersion = good;
    badVersion[8] = 2;
    expectFormatFailure(badVersion, "bad_version.vstgpack");

    std::vector<std::uint8_t> badHeaderSize = good;
    setU32(badHeaderSize, 12, 16);
    expectFormatFailure(badHeaderSize, "bad_header_size.vstgpack");

    std::vector<std::uint8_t> badReserved = good;
    setU32(badReserved, 24, 1);
    expectFormatFailure(badReserved, "bad_reserved.vstgpack");

    std::vector<std::uint8_t> badIndexOffset = good;
    setU32(badIndexOffset, 16, static_cast<std::uint32_t>(badIndexOffset.size() + 64));
    expectFormatFailure(badIndexOffset, "bad_index_offset.vstgpack");

    const std::vector<std::uint8_t> truncated = std::vector<std::uint8_t>(good.begin(), good.begin() + 10);
    expectFormatFailure(truncated, "truncated.vstgpack");

    const std::vector<std::uint8_t> traversal = makeManualPack({{"../evil.txt", {'x'}}});
    expectFormatFailure(traversal, "traversal.vstgpack");
    CHECK_THROWS_AS(PackFile::load(temp.file("traversal.vstgpack")), Error);

    const std::vector<std::uint8_t> duplicate = makeManualPack({{"same.txt", {'1'}}, {"same.txt", {'2'}}});
    expectFormatFailure(duplicate, "duplicate.vstgpack");
    CHECK_THROWS_AS(PackFile::load(temp.file("duplicate.vstgpack")), Error);
}

VSTG_TEST (packMissingDirectoryThrowsIo)
{
    TempDir temp;
    bool threw = false;
    try
    {
        const PackFile pack = PackFile::buildFromDirectory(temp.file("does-not-exist"));
        (void) pack;
    } catch (const Error &error)
    {
        threw = true;
        CHECK_EQ(static_cast<int>(error.kind()), static_cast<int>(ErrorKind::Io));
    }
    CHECK_TRUE(threw);
}
