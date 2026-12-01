#include "vstg/replay/Replay.hpp"

#include <algorithm>
#include <cstdio>
#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <system_error>

#include "vstg/core/Crc32.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::replay
{
    namespace
    {
        constexpr std::size_t kHeaderBytes = static_cast<std::size_t>(kHeaderSize);
        constexpr std::size_t kRecordBytes = 8;
        constexpr std::size_t kIdFieldBytes = 32;
        constexpr std::size_t kMaxIdBytes = kIdFieldBytes - 1; // keep room for the NUL terminator
        constexpr std::uint32_t kKnownFlags =
                static_cast<std::uint32_t>(Flags::Practice) | static_cast<std::uint32_t>(Flags::Cleared);

        void writeU16(std::uint8_t *out, std::uint16_t value) noexcept
        {
            out[0] = static_cast<std::uint8_t>(value & 0xFFu);
            out[1] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
        }

        void writeU32(std::uint8_t *out, std::uint32_t value) noexcept
        {
            out[0] = static_cast<std::uint8_t>(value & 0xFFu);
            out[1] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
            out[2] = static_cast<std::uint8_t>((value >> 16u) & 0xFFu);
            out[3] = static_cast<std::uint8_t>((value >> 24u) & 0xFFu);
        }

        void writeU64(std::uint8_t *out, std::uint64_t value) noexcept
        {
            writeU32(out, static_cast<std::uint32_t>(value & 0xFFFFFFFFull));
            writeU32(out + 4, static_cast<std::uint32_t>((value >> 32u) & 0xFFFFFFFFull));
        }

        std::uint16_t readU16(const std::uint8_t *in) noexcept
        {
            return static_cast<std::uint16_t>(in[0]) | static_cast<std::uint16_t>(
                       static_cast<std::uint16_t>(in[1]) << 8u);
        }

        std::uint32_t readU32(const std::uint8_t *in) noexcept
        {
            return static_cast<std::uint32_t>(in[0]) | (static_cast<std::uint32_t>(in[1]) << 8u) |
                   (static_cast<std::uint32_t>(in[2]) << 16u) | (static_cast<std::uint32_t>(in[3]) << 24u);
        }

        std::uint64_t readU64(const std::uint8_t *in) noexcept
        {
            return static_cast<std::uint64_t>(readU32(in)) |
                   (static_cast<std::uint64_t>(readU32(in + 4)) << 32u);
        }

        bool fail(std::string *error, std::string message)
        {
            if (error != nullptr) { *error = std::move(message); }
            return false;
        }

        bool validateId(const std::string &id, const char *field, std::string *error)
        {
            if (id.size() > kMaxIdBytes)
            {
                return fail(error, std::string(field) + " is too long for the replay header (max " +
                                   std::to_string(kMaxIdBytes) + " UTF-8 bytes)");
            }
            return true;
        }

        void writeId(std::uint8_t *out, const std::string &id) noexcept
        {
            std::memset(out, 0, kIdFieldBytes);
            std::memcpy(out, id.data(), id.size());
        }

        bool readId(const std::uint8_t *in, const char *field, std::string &out, std::string *error)
        {
            std::size_t length = 0;
            while (length < kIdFieldBytes && in[length] != 0u) { ++length; }
            if (length == kIdFieldBytes)
            {
                return fail(error, std::string(field) + " is not NUL terminated in the replay header");
            }
            for (std::size_t i = length; i < kIdFieldBytes; ++i)
            {
                if (in[i] != 0u)
                {
                    return fail(error, std::string(field) + " has non-zero padding bytes in the replay header");
                }
            }
            out.assign(reinterpret_cast<const char *>(in), length);
            return true;
        }

        void encodeHeader(std::uint8_t *out, const Header &header, std::uint32_t frameCount,
                          std::uint32_t payloadCrc) noexcept
        {
            std::memset(out, 0, kHeaderBytes);
            std::memcpy(out, kMagicText, 8);
            // The encoder always writes the canonical version-1 layout, regardless of
            // stale values an in-memory header might carry.
            writeU16(out + 8, kVersion);
            writeU16(out + 10, kHeaderSize);
            writeU32(out + 12, header.flags);
            writeU64(out + 16, header.createdUnixSeconds);
            writeU64(out + 24, header.seed);
            writeU32(out + 32, header.tickRate);
            writeU32(out + 36, frameCount);
            writeU32(out + 40, static_cast<std::uint32_t>(header.difficulty));
            writeU32(out + 44, header.stageIndex);
            writeId(out + 48, header.gameId);
            writeId(out + 80, header.stageId);
            writeId(out + 112, header.characterId);
            writeU32(out + 144, header.initialScore);
            writeU32(out + 148, payloadCrc);
            writeU64(out + 152, 0);
        }

        void encodeFrame(std::uint8_t *out, const InputFrame &frame) noexcept
        {
            writeU32(out + 0, frame.buttons);
            out[4] = static_cast<std::uint8_t>(frame.axisX);
            out[5] = static_cast<std::uint8_t>(frame.axisY);
            writeU16(out + 6, 0);
        }

        InputFrame decodeFrame(const std::uint8_t *in) noexcept
        {
            InputFrame frame;
            frame.buttons = readU32(in + 0);
            frame.axisX = static_cast<std::int8_t>(in[4]);
            frame.axisY = static_cast<std::int8_t>(in[5]);
            frame.reserved = readU16(in + 6);
            return frame;
        }

        bool validateHeaderForEncode(const Header &header, std::size_t frameCount, std::string *error)
        {
            if (header.tickRate == 0 || header.tickRate > 1000)
            {
                return fail(error, "replay tickRate must be between 1 and 1000");
            }
            if (frameCount > std::numeric_limits<std::uint32_t>::max())
            {
                return fail(error, "replay has too many frames");
            }
            if ((header.flags & ~kKnownFlags) != 0u) { return fail(error, "replay header has unknown flag bits set"); }
            if (header.difficulty < 0 || header.difficulty > 3)
            {
                return fail(error, "replay difficulty must be 0..3");
            }
            if (!validateId(header.gameId, "gameId", error) || !validateId(header.stageId, "stageId", error) ||
                !validateId(header.characterId, "characterId", error)) { return false; }
            return true;
        }

        bool writeFileAtomic(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes,
                             std::string *error)
        {
            try
            {
                const std::filesystem::path parent = path.parent_path();
                if (!parent.empty()) { std::filesystem::create_directories(parent); }
            } catch (const std::filesystem::filesystem_error &exception)
            {
                return fail(error, path.string() + ": cannot create directory: " + exception.what());
            }
            std::filesystem::path temporary = path;
            temporary += ".tmp";
            {
                std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
                if (!stream) { return fail(error, path.string() + ": cannot open replay file for writing"); }
                stream.write(reinterpret_cast<const char *>(bytes.data()),
                             static_cast<std::streamsize>(bytes.size()));
                stream.flush();
                if (!stream.good())
                {
                    stream.close();
                    std::error_code ignored;
                    std::filesystem::remove(temporary, ignored);
                    return fail(error, path.string() + ": failed to write replay file");
                }
            }
            std::error_code renameError;
            std::filesystem::rename(temporary, path, renameError);
            if (renameError)
            {
                std::error_code removeError;
                std::filesystem::remove(path, removeError);
                renameError.clear();
                std::filesystem::rename(temporary, path, renameError);
            }
            if (renameError)
            {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                return fail(error, path.string() + ": cannot replace replay file: " + renameError.message());
            }
            return true;
        }

        bool readFile(const std::filesystem::path &path, std::vector<std::uint8_t> &bytes, std::string *error)
        {
            std::ifstream stream(path, std::ios::binary | std::ios::ate);
            if (!stream) { return fail(error, path.string() + ": cannot open replay file"); }
            const std::streamoff size = stream.tellg();
            if (size < 0) { return fail(error, path.string() + ": cannot determine replay file size"); }
            bytes.resize(static_cast<std::size_t>(size));
            stream.seekg(0, std::ios::beg);
            if (!bytes.empty())
            {
                stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                if (!stream.good() && !stream.eof())
                {
                    return fail(error, path.string() + ": failed to read replay file");
                }
            }
            return true;
        }
    } // namespace

    std::vector<std::uint8_t> encodeReplay(const Replay &replay, std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        if (!validateHeaderForEncode(replay.header, replay.frames.size(), error)) { return {}; }

        // Build the payload first so the header can carry its CRC.
        std::vector<std::uint8_t> payload;
        payload.resize(replay.frames.size() * kRecordBytes);
        for (std::size_t i = 0; i < replay.frames.size(); ++i)
        {
            if (replay.frames[i].reserved != 0)
            {
                if (error != nullptr)
                {
                    *error = "input frame " + std::to_string(i) + " has a non-zero reserved field";
                }
                return {};
            }
            encodeFrame(payload.data() + i * kRecordBytes, replay.frames[i]);
        }
        const std::uint32_t payloadCrc = crc32(payload.data(), payload.size());

        std::vector<std::uint8_t> bytes(kHeaderBytes + payload.size());
        encodeHeader(bytes.data(), replay.header, static_cast<std::uint32_t>(replay.frames.size()), payloadCrc);
        if (!payload.empty()) { std::memcpy(bytes.data() + kHeaderBytes, payload.data(), payload.size()); }
        return bytes;
    }

    bool loadReplayFromMemory(const std::uint8_t *data, std::size_t size, Replay &out, std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        if (data == nullptr || size < kHeaderBytes)
        {
            return fail(error, "replay is truncated (needs at least 160 bytes for the header)");
        }
        if (std::memcmp(data, kMagicText, 8) != 0)
        {
            return fail(error, "invalid replay magic (expected ASCII 'VSTGRPLY')");
        }
        const std::uint16_t version = readU16(data + 8);
        if (version != kVersion)
        {
            return fail(error, "unsupported replay version " + std::to_string(version) +
                               " (this build reads version " + std::to_string(kVersion) + ")");
        }
        const std::uint16_t headerSize = readU16(data + 10);
        if (headerSize != kHeaderSize)
        {
            return fail(error, "unsupported replay headerSize " + std::to_string(headerSize) +
                               " (expected " + std::to_string(kHeaderSize) + ")");
        }

        Header header;
        header.version = version;
        header.headerSize = headerSize;
        header.flags = readU32(data + 12);
        header.createdUnixSeconds = readU64(data + 16);
        header.seed = readU64(data + 24);
        header.tickRate = readU32(data + 32);
        header.frameCount = readU32(data + 36);
        header.difficulty = static_cast<int>(readU32(data + 40));
        header.stageIndex = readU32(data + 44);
        header.initialScore = readU32(data + 144);
        header.payloadCrc32 = readU32(data + 148);
        header.reserved = readU64(data + 152);

        if ((header.flags & ~kKnownFlags) != 0u) { return fail(error, "replay header has unknown flag bits set"); }
        if (header.tickRate == 0 || header.tickRate > 1000)
        {
            return fail(error, "replay tickRate must be between 1 and 1000");
        }
        if (header.difficulty < 0 || header.difficulty > 3) { return fail(error, "replay difficulty must be 0..3"); }
        if (header.reserved != 0u) { return fail(error, "replay reserved header bytes must be zero"); }
        if (!readId(data + 48, "gameId", header.gameId, error) ||
            !readId(data + 80, "stageId", header.stageId, error) ||
            !readId(data + 112, "characterId", header.characterId, error)) { return false; }

        const std::size_t expectedPayload = static_cast<std::size_t>(header.frameCount) * kRecordBytes;
        const std::size_t availablePayload = size - kHeaderBytes;
        if (expectedPayload != availablePayload)
        {
            return fail(error, "replay payload size mismatch: header says " +
                               std::to_string(header.frameCount) + " frames (" +
                               std::to_string(expectedPayload) + " bytes) but file has " +
                               std::to_string(availablePayload) + " payload bytes");
        }
        const std::uint32_t actualCrc = crc32(data + kHeaderBytes, availablePayload);
        if (actualCrc != header.payloadCrc32)
        {
            char buffer[128]{};
            std::snprintf(buffer, sizeof(buffer),
                          "replay payload CRC mismatch: header 0x%08X, computed 0x%08X",
                          header.payloadCrc32, actualCrc);
            return fail(error, buffer);
        }

        Replay replay;
        replay.header = header;
        replay.frames.resize(header.frameCount);
        for (std::uint32_t i = 0; i < header.frameCount; ++i)
        {
            InputFrame frame = decodeFrame(data + kHeaderBytes + static_cast<std::size_t>(i) * kRecordBytes);
            if (frame.reserved != 0u)
            {
                return fail(error, "input frame " + std::to_string(i) + " has a non-zero reserved field");
            }
            replay.frames[i] = frame;
        }
        out = std::move(replay);
        return true;
    }

    bool loadReplay(const std::filesystem::path &path, Replay &out, std::string *error)
    {
        std::vector<std::uint8_t> bytes;
        if (!readFile(path, bytes, error)) { return false; }
        if (!loadReplayFromMemory(bytes.data(), bytes.size(), out, error))
        {
            if (error != nullptr && !error->empty()) { *error = path.string() + ": " + *error; }
            return false;
        }
        return true;
    }

    bool saveReplay(const std::filesystem::path &path, const Replay &replay, std::string *error)
    {
        const std::vector<std::uint8_t> bytes = encodeReplay(replay, error);
        if (bytes.empty()) { return false; }
        return writeFileAtomic(path, bytes, error);
    }

    // ===========================================================================
    // Recorder
    // ===========================================================================

    void Recorder::begin(Header header)
    {
        active_ = true;
        header_ = std::move(header);
        header_.version = kVersion;
        header_.headerSize = kHeaderSize;
        header_.frameCount = 0;
        header_.payloadCrc32 = 0;
        frames_.clear();
    }

    void Recorder::record(const InputFrame &frame)
    {
        if (!active_)
        {
            VSTG_LOG_WARN("replay: Recorder::record called before begin(); frame ignored");
            return;
        }
        frames_.push_back(frame);
    }

    void Recorder::reset()
    {
        active_ = false;
        header_ = Header{};
        frames_.clear();
    }

    Replay Recorder::finish() const
    {
        Replay replay;
        replay.header = header_;
        replay.header.version = kVersion;
        replay.header.headerSize = kHeaderSize;
        replay.header.frameCount = static_cast<std::uint32_t>(frames_.size());
        replay.frames = frames_;
        const std::vector<std::uint8_t> encoded = encodeReplay(replay, nullptr);
        if (!encoded.empty()) { replay.header.payloadCrc32 = readU32(encoded.data() + 148); }
        return replay;
    }

    bool Recorder::finish(const std::filesystem::path &path, std::string *error)
    {
        if (!active_)
        {
            if (error != nullptr) { *error = "replay recorder is not active"; }
            return false;
        }
        const Replay replay = finish();
        if (!saveReplay(path, replay, error)) { return false; }
        reset();
        return true;
    }

    // ===========================================================================
    // Player
    // ===========================================================================

    bool Player::open(const std::filesystem::path &path, std::string *error)
    {
        reset();
        if (!loadReplay(path, replay_, error))
        {
            replay_ = Replay{};
            loaded_ = false;
            return false;
        }
        loaded_ = true;
        cursor_ = 0;
        return true;
    }

    void Player::reset()
    {
        loaded_ = false;
        replay_ = Replay{};
        cursor_ = 0;
        neutral_ = InputFrame{};
    }

    InputFrame Player::next()
    {
        if (cursor_ < replay_.frames.size()) { return replay_.frames[cursor_++]; }
        return neutral_;
    }

    const InputFrame &Player::peek() const
    {
        if (cursor_ < replay_.frames.size()) { return replay_.frames[cursor_]; }
        return neutral_;
    }
} // namespace vstg::replay
