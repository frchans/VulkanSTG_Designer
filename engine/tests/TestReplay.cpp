#include "TestFramework.hpp"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "TestUtils.hpp"
#include "vstg/core/Crc32.hpp"
#include "vstg/core/Input.hpp"
#include "vstg/replay/Replay.hpp"

using namespace vstg;

namespace
{
    replay::Header makeHeader(std::uint32_t frameCount = 0)
    {
        replay::Header header;
        header.version = replay::kVersion;
        header.headerSize = replay::kHeaderSize;
        header.flags = static_cast<std::uint32_t>(replay::Flags::Cleared);
        header.createdUnixSeconds = 1700000000ull;
        header.seed = 0x0123456789ABCDEFull;
        header.tickRate = 60;
        header.frameCount = frameCount;
        header.difficulty = 2;
        header.stageIndex = 1;
        header.gameId = "vstg_demo";
        header.stageId = "stage1";
        header.characterId = "reimu";
        header.initialScore = 12345;
        return header;
    }

    replay::Replay makeReplay(std::size_t frameCount)
    {
        replay::Replay replay;
        replay.header = makeHeader(static_cast<std::uint32_t>(frameCount));
        for (std::size_t i = 0; i < frameCount; ++i)
        {
            InputFrame frame;
            frame.buttons = static_cast<std::uint32_t>(i * 37u) & 0x7FFu;
            frame.axisX = static_cast<std::int8_t>(static_cast<int>(i % 255) - 127);
            frame.axisY = static_cast<std::int8_t>(static_cast<int>(i % 127) - 63);
            replay.frames.push_back(frame);
        }
        return replay;
    }

    std::uint64_t readU64(const std::vector<std::uint8_t> &bytes, std::size_t offset)
    {
        std::uint64_t value = 0;
        for (int i = 0; i < 8; ++i)
        {
            value |= static_cast<std::uint64_t>(bytes[offset + static_cast<std::size_t>(i)]) << (8 * i);
        }
        return value;
    }

    std::uint32_t readU32(const std::vector<std::uint8_t> &bytes, std::size_t offset)
    {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            value |= static_cast<std::uint32_t>(bytes[offset + static_cast<std::size_t>(i)]) << (8 * i);
        }
        return value;
    }
} // namespace

VSTG_TEST (ReplayEncodeLayout)
{
    const replay::Replay replay = makeReplay(10);
    std::string error;
    const std::vector<std::uint8_t> bytes = replay::encodeReplay(replay, &error);
    VSTG_CHECK(error.empty());
    VSTG_REQUIRE(!bytes.empty());
    VSTG_CHECK_EQ(bytes.size(), static_cast<std::size_t>(replay::kHeaderSize) + 10 * 8);

    VSTG_CHECK(std::memcmp(bytes.data(), "VSTGRPLY", 8) == 0);
    VSTG_CHECK_EQ(static_cast<int>(bytes[8]), 1); // version little endian
    VSTG_CHECK_EQ(static_cast<int>(bytes[9]), 0);
    VSTG_CHECK_EQ(static_cast<int>(bytes[10]), 160); // headerSize little endian
    VSTG_CHECK_EQ(static_cast<int>(bytes[11]), 0);
    VSTG_CHECK_EQ(readU32(bytes, 12), static_cast<std::uint32_t>(replay::Flags::Cleared));
    VSTG_CHECK_EQ(readU64(bytes, 16), 1700000000ull);
    VSTG_CHECK_EQ(readU64(bytes, 24), 0x0123456789ABCDEFull);
    VSTG_CHECK_EQ(readU32(bytes, 32), 60u);
    VSTG_CHECK_EQ(readU32(bytes, 36), 10u);
    VSTG_CHECK_EQ(readU32(bytes, 40), 2u);
    VSTG_CHECK_EQ(readU32(bytes, 44), 1u);
    VSTG_CHECK(std::memcmp(bytes.data() + 48, "vstg_demo", 9) == 0);
    VSTG_CHECK_EQ(static_cast<int>(bytes[57]), 0);
    VSTG_CHECK_EQ(readU32(bytes, 144), 12345u);
    // Reserved header bytes and reserved frame fields are zero.
    for (std::size_t i = 152; i < 160; ++i) { VSTG_CHECK_EQ(static_cast<int>(bytes[i]), 0); }
    VSTG_CHECK_EQ(readU32(bytes, 148), vstg::crc32(bytes.data() + 160, bytes.size() - 160));

    // First input record: buttons/axes little endian, reserved zero.
    VSTG_CHECK_EQ(readU32(bytes, 160), 0u);
    VSTG_CHECK_EQ(static_cast<int>(static_cast<std::int8_t>(bytes[164])), -127);
    VSTG_CHECK_EQ(static_cast<int>(static_cast<std::int8_t>(bytes[165])), -63);
}

VSTG_TEST (ReplayRoundTripMemoryAndFile)
{
    const replay::Replay original = makeReplay(257);
    std::string error;
    const std::vector<std::uint8_t> bytes = replay::encodeReplay(original, &error);
    VSTG_REQUIRE(!bytes.empty());

    replay::Replay decoded;
    VSTG_REQUIRE(replay::loadReplayFromMemory(bytes.data(), bytes.size(), decoded, &error));
    VSTG_CHECK(error.empty());
    VSTG_CHECK_EQ(decoded.header.version, replay::kVersion);
    VSTG_CHECK_EQ(decoded.header.frameCount, 257u);
    VSTG_CHECK_EQ(decoded.header.seed, original.header.seed);
    VSTG_CHECK_EQ(decoded.header.tickRate, 60u);
    VSTG_CHECK_EQ(decoded.header.difficulty, 2);
    VSTG_CHECK_EQ(decoded.header.stageIndex, 1u);
    VSTG_CHECK_EQ(decoded.header.initialScore, 12345u);
    VSTG_CHECK_EQ(decoded.header.gameId, std::string("vstg_demo"));
    VSTG_CHECK_EQ(decoded.header.stageId, std::string("stage1"));
    VSTG_CHECK_EQ(decoded.header.characterId, std::string("reimu"));
    VSTG_CHECK(decoded.header.isCleared());
    VSTG_CHECK_EQ(decoded.frames.size(), original.frames.size());
    for (std::size_t i = 0; i < original.frames.size(); ++i)
    {
        VSTG_CHECK_EQ(decoded.frames[i].buttons, original.frames[i].buttons);
        VSTG_CHECK_EQ(static_cast<int>(decoded.frames[i].axisX),
                      static_cast<int>(original.frames[i].axisX));
        VSTG_CHECK_EQ(static_cast<int>(decoded.frames[i].axisY),
                      static_cast<int>(original.frames[i].axisY));
    }

    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_replay");
    const std::filesystem::path path = directory / "run.vstgreplay";
    VSTG_REQUIRE(replay::saveReplay(path, original, &error));
    VSTG_CHECK(std::filesystem::exists(path));
    VSTG_CHECK_FALSE(std::filesystem::exists(directory / "run.vstgreplay.tmp"));

    replay::Replay fromFile;
    VSTG_REQUIRE(replay::loadReplay(path, fromFile, &error));
    VSTG_CHECK_EQ(fromFile.frames.size(), original.frames.size());

    // Player iteration returns neutral input after the end.
    replay::Player player;
    VSTG_REQUIRE(player.open(path, &error));
    VSTG_CHECK(player.isOpen());
    VSTG_CHECK_EQ(player.frameCount(), 257u);
    VSTG_CHECK_EQ(player.header().stageId, std::string("stage1"));
    for (std::size_t i = 0; i < original.frames.size(); ++i)
    {
        VSTG_CHECK_FALSE(player.finished());
        const InputFrame frame = player.next();
        VSTG_CHECK_EQ(frame.buttons, original.frames[i].buttons);
    }
    VSTG_CHECK(player.finished());
    const InputFrame neutral = player.next();
    VSTG_CHECK_FALSE(neutral.any());
    player.reset();
    VSTG_CHECK_FALSE(player.isOpen());

    vstgtest::removeTree(directory);
}

VSTG_TEST (ReplayRecorder)
{
    replay::Recorder recorder;
    VSTG_CHECK_FALSE(recorder.active());
    recorder.record(InputFrame{}); // ignored with a warning, must not crash
    VSTG_CHECK_EQ(recorder.frameCount(), static_cast<std::size_t>(0));

    replay::Header header = makeHeader();
    header.frameCount = 999; // must be overwritten by the encoder
    header.payloadCrc32 = 1234;
    recorder.begin(header);
    VSTG_CHECK(recorder.active());
    for (int i = 0; i < 64; ++i)
    {
        InputFrame frame;
        frame.press(i % 2 == 0 ? Button::Left : Button::Right);
        frame.press(Button::Shot);
        recorder.record(frame);
    }
    VSTG_CHECK_EQ(recorder.frameCount(), static_cast<std::size_t>(64));

    const replay::Replay finished = recorder.finish();
    VSTG_CHECK_EQ(finished.frames.size(), static_cast<std::size_t>(64));
    VSTG_CHECK_EQ(finished.header.frameCount, 64u);
    VSTG_CHECK(finished.header.payloadCrc32 != 0u);

    const std::filesystem::path directory = vstgtest::makeTempDir("vstg_recorder");
    const std::filesystem::path path = directory / "recorder.vstgreplay";
    std::string error;
    VSTG_REQUIRE(recorder.finish(path, &error));
    VSTG_CHECK_FALSE(recorder.active());
    VSTG_CHECK(std::filesystem::exists(path));
    replay::Replay loaded;
    VSTG_REQUIRE(replay::loadReplay(path, loaded, &error));
    VSTG_CHECK_EQ(loaded.frames.size(), static_cast<std::size_t>(64));
    vstgtest::removeTree(directory);
}

VSTG_TEST (ReplayRejectsMalformedInput)
{
    const replay::Replay original = makeReplay(8);
    std::string error;
    const std::vector<std::uint8_t> bytes = replay::encodeReplay(original, &error);
    VSTG_REQUIRE(!bytes.empty());
    replay::Replay decoded;

    auto expectFailure = [&](const std::vector<std::uint8_t> &corrupted, const std::string &needle)
    {
        error.clear();
        const bool loaded = replay::loadReplayFromMemory(corrupted.data(), corrupted.size(), decoded, &error);
        VSTG_CHECK_FALSE(loaded);
        VSTG_CHECK(!error.empty());
        VSTG_CHECK(error.find(needle) != std::string::npos);
    };

    expectFailure(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + 100), "truncated");
    expectFailure({}, "truncated");

    std::vector<std::uint8_t> corrupted = bytes;
    corrupted[0] = 'X';
    expectFailure(corrupted, "magic");

    corrupted = bytes;
    corrupted[8] = 2; // version 2
    expectFailure(corrupted, "version 2");

    corrupted = bytes;
    corrupted[10] = 159;
    expectFailure(corrupted, "headerSize");

    corrupted = bytes;
    corrupted[12] = 0x80; // unknown flag bit
    expectFailure(corrupted, "flag");

    corrupted = bytes;
    corrupted[152] = 1; // reserved header byte
    expectFailure(corrupted, "reserved");

    corrupted = bytes;
    corrupted[40] = 9; // difficulty 9
    expectFailure(corrupted, "difficulty");

    corrupted = bytes;
    corrupted[32] = 0; // tickRate 0
    expectFailure(corrupted, "tickRate");

    corrupted = bytes;
    corrupted[36] = 7; // frameCount 7 vs 8 frames of payload
    expectFailure(corrupted, "payload size mismatch");

    corrupted = bytes;
    corrupted[160] = static_cast<std::uint8_t>(corrupted[160] ^ 0xFFu); // CRC mismatch
    expectFailure(corrupted, "CRC");

    corrupted = bytes;
    corrupted[148] = static_cast<std::uint8_t>(corrupted[148] ^ 0x01u);
    expectFailure(corrupted, "CRC");

    corrupted = bytes;
    corrupted[166] = 1; // reserved field of input frame 0
    // Fix the payload CRC so the frame-level validation is what rejects it.
    const std::uint32_t newCrc = vstg::crc32(corrupted.data() + 160, corrupted.size() - 160);
    corrupted[148] = static_cast<std::uint8_t>(newCrc & 0xFFu);
    corrupted[149] = static_cast<std::uint8_t>((newCrc >> 8u) & 0xFFu);
    corrupted[150] = static_cast<std::uint8_t>((newCrc >> 16u) & 0xFFu);
    corrupted[151] = static_cast<std::uint8_t>((newCrc >> 24u) & 0xFFu);
    expectFailure(corrupted, "reserved field");

    corrupted = bytes;
    corrupted[48] = 'x';
    corrupted[49] = 'x';
    corrupted[50] = 'x';
    corrupted[51] = 'x';
    // Break the id: fill gameId's 32 bytes without a NUL terminator.
    for (std::size_t i = 48; i < 80; ++i) { corrupted[i] = static_cast<std::uint8_t>('a'); }
    expectFailure(corrupted, "gameId");

    corrupted = bytes;
    corrupted[90] = 'Z'; // non-zero padding after stageId's terminator
    expectFailure(corrupted, "stageId");

    // Trailing payload bytes are rejected too.
    corrupted = bytes;
    corrupted.push_back(0);
    expectFailure(corrupted, "payload size mismatch");
}

VSTG_TEST (ReplayRejectsInvalidHeaderOnSave)
{
    replay::Replay replay;
    replay.header = makeHeader();
    replay.header.gameId = std::string(40, 'g'); // does not fit 31 bytes
    std::string error;
    VSTG_CHECK(replay::encodeReplay(replay, &error).empty());
    VSTG_CHECK(error.find("too long") != std::string::npos);

    replay.header = makeHeader();
    replay.header.tickRate = 0;
    error.clear();
    VSTG_CHECK(replay::encodeReplay(replay, &error).empty());
    VSTG_CHECK(error.find("tickRate") != std::string::npos);

    replay.header = makeHeader();
    replay.header.flags = 0x40000000u;
    error.clear();
    VSTG_CHECK(replay::encodeReplay(replay, &error).empty());
    VSTG_CHECK(error.find("flag") != std::string::npos);

    InputFrame frame;
    frame.reserved = 7;
    replay.header = makeHeader();
    replay.frames = {frame};
    error.clear();
    VSTG_CHECK(replay::encodeReplay(replay, &error).empty());
    VSTG_CHECK(error.find("reserved") != std::string::npos);

    replay.frames.clear();
    replay.header = makeHeader();
    replay.header.version = 2;
    error.clear();
    // encodeReplay always writes version 1, so an explicit wrong version in the
    // in-memory header is normalised rather than rejected.
    const std::vector<std::uint8_t> encoded = replay::encodeReplay(replay, &error);
    VSTG_REQUIRE(!encoded.empty());
    VSTG_CHECK_EQ(static_cast<int>(encoded[8]), 1);
}

VSTG_TEST (ReplayHeaderDuration)
{
    replay::Header header = makeHeader(150);
    VSTG_CHECK_NEAR(header.durationSeconds(), 2.5, 1e-9);
    VSTG_CHECK(header.isCleared());
    header.tickRate = 0;
    VSTG_CHECK_NEAR(header.durationSeconds(), 0.0, 1e-9);
    header.tickRate = 60;
    header.flags = 0;
    VSTG_CHECK_FALSE(header.isCleared());
}

VSTG_TEST (ReplayLoadMissingFile)
{
    replay::Replay out;
    std::string error;
    VSTG_CHECK_FALSE(replay::loadReplay("/definitely/not/a/real/replay.vstgreplay", out, &error));
    VSTG_CHECK(!error.empty());
    replay::Player player;
    VSTG_CHECK_FALSE(player.open("/definitely/not/a/real/replay.vstgreplay", &error));
    VSTG_CHECK_FALSE(player.isOpen());
}
