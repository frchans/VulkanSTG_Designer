#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/crc32.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/replay_file.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

namespace
{
    constexpr std::size_t kHeader = 160;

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

    void setU32(std::vector<std::uint8_t> &bytes, std::size_t offset, std::uint32_t value)
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            bytes[offset + static_cast<std::size_t>(shift / 8)] =
                    static_cast<std::uint8_t>((value >> shift) & 0xFFu);
        }
    }

    std::uint32_t manualPayloadCrc(const std::vector<ReplayInput> &inputs)
    {
        Crc32 crc;
        std::uint8_t record[8] = {};
        for (const ReplayInput &input: inputs)
        {
            record[0] = static_cast<std::uint8_t>(input.buttons & 0xFFu);
            record[1] = static_cast<std::uint8_t>((input.buttons >> 8) & 0xFFu);
            record[2] = static_cast<std::uint8_t>((input.buttons >> 16) & 0xFFu);
            record[3] = static_cast<std::uint8_t>((input.buttons >> 24) & 0xFFu);
            record[4] = static_cast<std::uint8_t>(input.axisX);
            record[5] = static_cast<std::uint8_t>(input.axisY);
            record[6] = 0;
            record[7] = 0;
            crc.update(record, sizeof(record));
        }
        return crc.value();
    }

    ReplayFile makeSampleReplay()
    {
        ReplayHeader header;
        header.flags = kReplayFlagPractice | kReplayFlagCleared;
        header.createdUnixSeconds = 1234567890;
        header.seed = 0xDEADBEEFCAFEBABEull;
        header.tickRate = 60;
        header.difficulty = 3;
        header.stageIndex = 2;
        header.gameId = "vstg_demo";
        header.stageId = "stage1";
        header.characterId = "reimu";
        header.initialScore = 12345;
        std::vector<ReplayInput> inputs(4);
        inputs[0].buttons = static_cast<std::uint32_t>(Button::Shot) | static_cast<std::uint32_t>(Button::Left);
        inputs[0].axisX = -96;
        inputs[1].buttons = static_cast<std::uint32_t>(Button::Shot);
        inputs[2] = ReplayInput{};
        inputs[3].axisY = 64;
        return ReplayFile(header, inputs);
    }

    bool hasDiagnostic(const DiagnosticReport &report, const std::string &code)
    {
        for (const Diagnostic &diagnostic: report.diagnostics()) { if (diagnostic.code == code) { return true; } }
        return false;
    }
} // namespace

VSTG_TEST (replayRoundTripAndHeaderLayout)
{
    const ReplayFile replay = makeSampleReplay();
    const std::vector<std::uint8_t> bytes = replay.serialize();
    CHECK_EQ(bytes.size(), kHeader + 4 * kReplayInputSize);
    CHECK_EQ(std::string(reinterpret_cast<const char *>(bytes.data()), 8), std::string("VSTGRPLY"));
    CHECK_EQ(u16At(bytes, 8), std::uint16_t(1));
    CHECK_EQ(u16At(bytes, 10), std::uint16_t(160));
    CHECK_EQ(u32At(bytes, 12), kReplayFlagPractice | kReplayFlagCleared);
    CHECK_EQ(u32At(bytes, 32), std::uint32_t(60));
    CHECK_EQ(u32At(bytes, 36), std::uint32_t(4));
    CHECK_EQ(u32At(bytes, 40), std::uint32_t(3));
    CHECK_EQ(u32At(bytes, 44), std::uint32_t(2));
    CHECK_EQ(u32At(bytes, 148), manualPayloadCrc(replay.inputs()));
    CHECK_EQ(u32At(bytes, 152), std::uint32_t(0)); // reserved low half
    CHECK_EQ(u32At(bytes, 156), std::uint32_t(0)); // reserved high half

    TempDir temp;
    const std::filesystem::path path = temp.file("sample.vstgreplay");
    replay.save(path);
    const ReplayFile loaded = ReplayFile::load(path);
    CHECK_EQ(loaded.header().version, std::uint16_t(1));
    CHECK_EQ(loaded.header().flags, kReplayFlagPractice | kReplayFlagCleared);
    CHECK_EQ(loaded.header().createdUnixSeconds, std::int64_t(1234567890));
    CHECK_EQ(loaded.header().seed, 0xDEADBEEFCAFEBABEull);
    CHECK_EQ(loaded.header().tickRate, std::uint32_t(60));
    CHECK_EQ(loaded.header().difficulty, std::uint32_t(3));
    CHECK_EQ(loaded.header().stageIndex, std::uint32_t(2));
    CHECK_EQ(loaded.header().gameId, std::string("vstg_demo"));
    CHECK_EQ(loaded.header().stageId, std::string("stage1"));
    CHECK_EQ(loaded.header().characterId, std::string("reimu"));
    CHECK_EQ(loaded.header().initialScore, std::uint32_t(12345));
    CHECK_EQ(loaded.inputs().size(), std::size_t(4));
    CHECK_EQ(loaded.inputs()[0].buttons, replay.inputs()[0].buttons);
    CHECK_EQ(loaded.inputs()[0].axisX, std::int8_t(-96));
    CHECK_EQ(loaded.inputs()[3].axisY, std::int8_t(64));
    CHECK_TRUE(loaded.payloadCrcMatches());
    CHECK_TRUE(loaded.verify().ok(false));
    CHECK_TRUE(loaded.serialize() == bytes);
    CHECK_TRUE(loaded.toJson().find("\"valid\": true") != std::string::npos);
    CHECK_TRUE(loaded.toJson().find("\"frameCount\": 4") != std::string::npos);
}

VSTG_TEST (replayInputStatisticsAndDuration)
{
    const ReplayFile replay = makeSampleReplay();
    const ReplayInputStats stats = replay.inputStats();
    CHECK_EQ(stats.framesWithButtons, std::size_t(2));
    CHECK_EQ(stats.framesWithAxis, std::size_t(2));
    CHECK_EQ(stats.framesWithInput, std::size_t(3));
    CHECK_EQ(stats.maxSimultaneousButtons, std::size_t(2));
    CHECK_EQ(stats.buttonFrameCounts[static_cast<std::size_t>(4)], std::size_t(2)); // Shot
    CHECK_EQ(stats.buttonFrameCounts[static_cast<std::size_t>(2)], std::size_t(1)); // Left
    CHECK_EQ(replay.durationSeconds(), 4.0 / 60.0);

    ReplayHeader slow;
    slow.tickRate = 30;
    const ReplayFile slowReplay(slow, std::vector<ReplayInput>(60));
    CHECK_EQ(slowReplay.durationSeconds(), 2.0);
    CHECK_EQ(std::string(difficultyName(0)), std::string("Easy"));
    CHECK_EQ(std::string(difficultyName(3)), std::string("Lunatic"));
    CHECK_EQ(std::string(difficultyName(9)), std::string("Unknown"));
    CHECK_EQ(std::string(buttonName(Button::Shot)), std::string("Shot"));
}

VSTG_TEST (replayEmptyIsValidWithWarning)
{
    ReplayHeader header;
    ReplayFile replay(header, {});
    CHECK_EQ(replay.serialize().size(), kHeader);
    const DiagnosticReport report = replay.verify();
    CHECK_TRUE(report.ok(false));
    CHECK_EQ(report.errorCount(), std::size_t(0));
    CHECK_TRUE(hasDiagnostic(report, "replay.empty"));
    CHECK_EQ(replay.durationSeconds(), 0.0);
}

VSTG_TEST (replayRejectsStructuralDamage)
{
    TempDir temp;
    const std::vector<std::uint8_t> good = makeSampleReplay().serialize();

    const auto expectFormatFailure = [&](const std::vector<std::uint8_t> &bytes, const std::string &name)
    {
        temp.writeBytes(name, bytes);
        CHECK_THROWS_AS(ReplayFile::load(temp.file(name)), Error);
        const DiagnosticReport report = ReplayFile::verifyFile(temp.file(name));
        CHECK_FALSE(report.ok(false));
        CHECK_TRUE(hasDiagnostic(report, "replay.format"));
    };

    std::vector<std::uint8_t> badMagic = good;
    badMagic[0] = 'X';
    expectFormatFailure(badMagic, "bad_magic.vstgreplay");

    std::vector<std::uint8_t> badVersion = good;
    badVersion[8] = 2;
    expectFormatFailure(badVersion, "bad_version.vstgreplay");

    std::vector<std::uint8_t> badHeaderSize = good;
    badHeaderSize[10] = 64;
    expectFormatFailure(badHeaderSize, "bad_header_size.vstgreplay");

    std::vector<std::uint8_t> trailing = good;
    trailing.push_back(0);
    expectFormatFailure(trailing, "trailing.vstgreplay");

    const std::vector<std::uint8_t> truncated = std::vector<std::uint8_t>(good.begin(), good.end() - 1);
    expectFormatFailure(truncated, "truncated.vstgreplay");

    temp.writeBytes("too_small.vstgreplay", std::vector<std::uint8_t>(good.begin(), good.begin() + 20));
    CHECK_THROWS_AS(ReplayFile::load(temp.file("too_small.vstgreplay")), Error);
}

VSTG_TEST (replayVerifyDetectsSemanticProblems)
{
    TempDir temp;
    const std::vector<std::uint8_t> good = makeSampleReplay().serialize();

    const auto expectDiagnostic = [&](std::vector<std::uint8_t> bytes, const std::string &name,
                                      const std::string &code)
    {
        temp.writeBytes(name, bytes);
        const DiagnosticReport report = ReplayFile::verifyFile(temp.file(name));
        CHECK_FALSE(report.ok(false));
        CHECK_TRUE(hasDiagnostic(report, code));
    };

    std::vector<std::uint8_t> reservedHeader = good;
    reservedHeader[152] = 1;
    expectDiagnostic(reservedHeader, "reserved_header.vstgreplay", "replay.reservedHeader");

    std::vector<std::uint8_t> reservedInput = good;
    reservedInput[kHeader + 6] = 1;
    expectDiagnostic(reservedInput, "reserved_input.vstgreplay", "replay.reservedInput");

    std::vector<std::uint8_t> unknownFlags = good;
    setU32(unknownFlags, 12, 0x00000004u);
    expectDiagnostic(unknownFlags, "unknown_flags.vstgreplay", "replay.flagsReserved");

    std::vector<std::uint8_t> badDifficulty = good;
    setU32(badDifficulty, 40, 9);
    expectDiagnostic(badDifficulty, "bad_difficulty.vstgreplay", "replay.difficulty");

    std::vector<std::uint8_t> badTickRate = good;
    setU32(badTickRate, 32, 0);
    expectDiagnostic(badTickRate, "bad_tick_rate.vstgreplay", "replay.tickRate");

    std::vector<std::uint8_t> crcCorrupt = good;
    crcCorrupt[kHeader] ^= 0xFFu;
    temp.writeBytes("crc_corrupt.vstgreplay", crcCorrupt);
    const ReplayFile loaded = ReplayFile::load(temp.file("crc_corrupt.vstgreplay"));
    CHECK_FALSE(loaded.payloadCrcMatches());
    const DiagnosticReport report = ReplayFile::verifyFile(temp.file("crc_corrupt.vstgreplay"));
    CHECK_TRUE(hasDiagnostic(report, "replay.crcMismatch"));

    std::vector<std::uint8_t> emptyIds = good;
    for (std::size_t i = 0; i < 32; ++i) { emptyIds[48 + i] = 0; }
    // Empty ids are warnings: still valid, but reported.
    temp.writeBytes("empty_ids.vstgreplay", emptyIds);
    const DiagnosticReport warningReport = ReplayFile::verifyFile(temp.file("empty_ids.vstgreplay"));
    CHECK_TRUE(warningReport.ok(false));
    CHECK_TRUE(hasDiagnostic(warningReport, "replay.emptyId"));
}

VSTG_TEST (replayWriterValidatesFields)
{
    ReplayHeader header;
    header.gameId = std::string(33, 'a');
    ReplayFile tooLong(header, {});
    CHECK_THROWS_AS(tooLong.serialize(), Error);

    ReplayHeader embeddedNull;
    embeddedNull.stageId = std::string("bad\0id", 7);
    ReplayFile nullReplay(embeddedNull, {});
    CHECK_THROWS_AS(nullReplay.serialize(), Error);

    ReplayHeader reservedRecordHeader;
    ReplayFile reservedRecord(reservedRecordHeader, {ReplayInput{0, 0, 0, 1}});
    CHECK_THROWS_AS(reservedRecord.serialize(), Error);
}
