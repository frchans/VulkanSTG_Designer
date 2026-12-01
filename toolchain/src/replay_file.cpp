#include "vstg/toolchains/replay_file.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <string>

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
        using detail::appendI64;
        using detail::appendU16;
        using detail::appendU32;
        using detail::appendU64;
        using detail::readI64;
        using detail::readU16;
        using detail::readU32;
        using detail::readU64;

        constexpr std::size_t kIdFieldSize = 32;
        constexpr std::size_t kHeaderOffsetMagic = 0;
        constexpr std::size_t kHeaderOffsetVersion = 8;
        constexpr std::size_t kHeaderOffsetHeaderSize = 10;
        constexpr std::size_t kHeaderOffsetFlags = 12;
        constexpr std::size_t kHeaderOffsetCreated = 16;
        constexpr std::size_t kHeaderOffsetSeed = 24;
        constexpr std::size_t kHeaderOffsetTickRate = 32;
        constexpr std::size_t kHeaderOffsetFrameCount = 36;
        constexpr std::size_t kHeaderOffsetDifficulty = 40;
        constexpr std::size_t kHeaderOffsetStageIndex = 44;
        constexpr std::size_t kHeaderOffsetGameId = 48;
        constexpr std::size_t kHeaderOffsetStageId = 80;
        constexpr std::size_t kHeaderOffsetCharacterId = 112;
        constexpr std::size_t kHeaderOffsetInitialScore = 144;
        constexpr std::size_t kHeaderOffsetPayloadCrc = 148;
        constexpr std::size_t kHeaderOffsetReserved = 152;

        std::string decodeFixedString(const std::uint8_t *field, std::size_t fieldSize)
        {
            std::size_t length = 0;
            while (length < fieldSize && field[length] != 0) { ++length; }
            return std::string(reinterpret_cast<const char *>(field), length);
        }

        void encodeFixedString(std::vector<std::uint8_t> &out, const std::string &text, const char *fieldName)
        {
            if (text.size() > kIdFieldSize)
            {
                fail(ErrorKind::Format, std::string("replay ") + fieldName + " is " + std::to_string(text.size()) +
                                        " bytes; the format allows at most 32");
            }
            if (text.find('\0') != std::string::npos)
            {
                fail(ErrorKind::Format, std::string("replay ") + fieldName + " contains an embedded NUL byte");
            }
            if (!isValidUtf8(text))
            {
                fail(ErrorKind::Format, std::string("replay ") + fieldName + " is not valid UTF-8");
            }
            for (const char c: text) { out.push_back(static_cast<std::uint8_t>(c)); }
            for (std::size_t i = text.size(); i < kIdFieldSize; ++i) { out.push_back(0); }
        }

        bool idFieldPaddingIsZero(const std::vector<std::uint8_t> &header, std::size_t offset)
        {
            bool foundNul = false;
            for (std::size_t i = 0; i < kIdFieldSize; ++i)
            {
                const std::uint8_t byte = header[offset + i];
                if (!foundNul) { if (byte == 0) { foundNul = true; } } else if (byte != 0) { return false; }
            }
            return true;
        }

        const char *idFieldName(std::size_t offset)
        {
            switch (offset)
            {
                case kHeaderOffsetGameId:
                    return "gameId";
                case kHeaderOffsetStageId:
                    return "stageId";
                case kHeaderOffsetCharacterId:
                    return "characterId";
                default:
                    return "id";
            }
        }
    } // namespace

    const char *buttonName(Button button) noexcept
    {
        switch (button)
        {
            case Button::Up:
                return "Up";
            case Button::Down:
                return "Down";
            case Button::Left:
                return "Left";
            case Button::Right:
                return "Right";
            case Button::Shot:
                return "Shot";
            case Button::Bomb:
                return "Bomb";
            case Button::Slow:
                return "Slow";
            case Button::Pause:
                return "Pause";
            case Button::Menu:
                return "Menu";
            case Button::Ok:
                return "Ok";
            case Button::Cancel:
                return "Cancel";
        }
        return "Unknown";
    }

    const char *difficultyName(std::uint32_t difficulty) noexcept
    {
        switch (difficulty)
        {
            case 0:
                return "Easy";
            case 1:
                return "Normal";
            case 2:
                return "Hard";
            case 3:
                return "Lunatic";
            default:
                return "Unknown";
        }
    }

    ReplayFile::ReplayFile(ReplayHeader header, std::vector<ReplayInput> inputs)
        : header_(std::move(header)), inputs_(std::move(inputs))
    {
        header_.version = kReplayVersion;
        header_.frameCount = static_cast<std::uint32_t>(
            std::min<std::size_t>(inputs_.size(), std::numeric_limits<std::uint32_t>::max()));
        header_.payloadCrc32 = computedPayloadCrc32();
    }

    ReplayFile ReplayFile::load(const std::filesystem::path &replayPath)
    {
        const std::vector<std::uint8_t> bytes = readFileBytes(replayPath);
        return parse(bytes, toGenericString(replayPath));
    }

    ReplayFile ReplayFile::parse(const std::vector<std::uint8_t> &bytes, const std::string &sourceName)
    {
        const std::string source = sourceName.empty() ? std::string("replay") : sourceName;
        const auto failFormat = [&source](const std::string &message) -> void
        {
            fail(ErrorKind::Format, source + ": " + message);
        };

        if (bytes.size() < kReplayHeaderSize)
        {
            failFormat("file is too small (" + std::to_string(bytes.size()) + " bytes); a vstgreplay v1 header is " +
                       std::to_string(kReplayHeaderSize) + " bytes");
        }
        if (std::memcmp(bytes.data() + kHeaderOffsetMagic, kReplayMagic, sizeof(kReplayMagic)) != 0)
        {
            failFormat("bad magic; expected \"VSTGRPLY\"");
        }
        const std::uint16_t version = readU16(bytes.data() + kHeaderOffsetVersion);
        if (version != kReplayVersion)
        {
            failFormat("unsupported replay version " + std::to_string(version) + " (this build reads version 1)");
        }
        const std::uint16_t headerSize = readU16(bytes.data() + kHeaderOffsetHeaderSize);
        if (headerSize != kReplayHeaderSize)
        {
            failFormat("unsupported headerSize " + std::to_string(headerSize) + " (version 1 requires 160)");
        }

        ReplayFile replay;
        replay.sourceName_ = source;
        replay.rawHeader_.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(kReplayHeaderSize));

        ReplayHeader &header = replay.header_;
        header.version = version;
        header.flags = readU32(bytes.data() + kHeaderOffsetFlags);
        header.createdUnixSeconds = readI64(bytes.data() + kHeaderOffsetCreated);
        header.seed = readU64(bytes.data() + kHeaderOffsetSeed);
        header.tickRate = readU32(bytes.data() + kHeaderOffsetTickRate);
        header.frameCount = readU32(bytes.data() + kHeaderOffsetFrameCount);
        header.difficulty = readU32(bytes.data() + kHeaderOffsetDifficulty);
        header.stageIndex = readU32(bytes.data() + kHeaderOffsetStageIndex);
        header.gameId = decodeFixedString(bytes.data() + kHeaderOffsetGameId, kIdFieldSize);
        header.stageId = decodeFixedString(bytes.data() + kHeaderOffsetStageId, kIdFieldSize);
        header.characterId = decodeFixedString(bytes.data() + kHeaderOffsetCharacterId, kIdFieldSize);
        header.initialScore = readU32(bytes.data() + kHeaderOffsetInitialScore);
        header.payloadCrc32 = readU32(bytes.data() + kHeaderOffsetPayloadCrc);

        const std::uint64_t expectedPayloadSize = static_cast<std::uint64_t>(header.frameCount) * kReplayInputSize;
        const std::uint64_t expectedFileSize = static_cast<std::uint64_t>(kReplayHeaderSize) + expectedPayloadSize;
        if (bytes.size() != expectedFileSize)
        {
            failFormat("payload length mismatch: frameCount=" + std::to_string(header.frameCount) + " requires " +
                       std::to_string(expectedPayloadSize) + " payload bytes (" + std::to_string(expectedFileSize) +
                       " total) but the file has " + std::to_string(bytes.size()) + " bytes");
        }

        replay.inputs_.resize(header.frameCount);
        std::size_t offset = kReplayHeaderSize;
        for (std::uint32_t frame = 0; frame < header.frameCount; ++frame)
        {
            ReplayInput input;
            input.buttons = readU32(bytes.data() + offset);
            input.axisX = static_cast<std::int8_t>(bytes[offset + 4]);
            input.axisY = static_cast<std::int8_t>(bytes[offset + 5]);
            input.reserved = readU16(bytes.data() + offset + 6);
            replay.inputs_[frame] = input;
            offset += kReplayInputSize;
        }
        return replay;
    }

    DiagnosticReport ReplayFile::verifyFile(const std::filesystem::path &replayPath)
    {
        DiagnosticReport report;
        try
        {
            const ReplayFile replay = load(replayPath);
            report.merge(replay.verify());
        } catch (const Error &error)
        {
            const bool io = error.kind() == ErrorKind::Io;
            report.add(Severity::Error, io ? "replay.io" : "replay.format", toGenericString(replayPath), "",
                       error.what());
        } catch (const std::exception &error)
        {
            report.add(Severity::Error, "replay.internal", toGenericString(replayPath), "", error.what());
        }
        return report;
    }

    std::vector<std::uint8_t> ReplayFile::serialize() const
    {
        if (inputs_.size() > std::numeric_limits<std::uint32_t>::max())
        {
            fail(ErrorKind::Format, "replay has too many input records for the format");
        }

        std::vector<std::uint8_t> header;
        header.reserve(kReplayHeaderSize);
        header.insert(header.end(), kReplayMagic, kReplayMagic + sizeof(kReplayMagic));
        appendU16(header, kReplayVersion);
        appendU16(header, kReplayHeaderSize);
        appendU32(header, header_.flags);
        appendI64(header, header_.createdUnixSeconds);
        appendU64(header, header_.seed);
        appendU32(header, header_.tickRate);
        appendU32(header, static_cast<std::uint32_t>(inputs_.size()));
        appendU32(header, header_.difficulty);
        appendU32(header, header_.stageIndex);
        encodeFixedString(header, header_.gameId, "gameId");
        encodeFixedString(header, header_.stageId, "stageId");
        encodeFixedString(header, header_.characterId, "characterId");
        appendU32(header, header_.initialScore);
        appendU32(header, computedPayloadCrc32());
        appendU64(header, 0); // reserved
        if (header.size() != kReplayHeaderSize) { fail(ErrorKind::Internal, "replay header size invariant violated"); }

        std::vector<std::uint8_t> image;
        image.reserve(kReplayHeaderSize + inputs_.size() * kReplayInputSize);
        image.insert(image.end(), header.begin(), header.end());
        for (std::size_t frame = 0; frame < inputs_.size(); ++frame)
        {
            const ReplayInput &input = inputs_[frame];
            if (input.reserved != 0)
            {
                fail(ErrorKind::Format, "input record " + std::to_string(frame) +
                                        " has non-zero reserved bits; the writer only emits reserved=0");
            }
            appendU32(image, input.buttons);
            image.push_back(static_cast<std::uint8_t>(input.axisX));
            image.push_back(static_cast<std::uint8_t>(input.axisY));
            appendU16(image, 0);
        }
        return image;
    }

    void ReplayFile::save(const std::filesystem::path &replayPath) const { writeFileBytes(replayPath, serialize()); }

    std::uint32_t ReplayFile::computedPayloadCrc32() const noexcept
    {
        Crc32 crc;
        for (const ReplayInput &input: inputs_)
        {
            std::uint8_t buffer[kReplayInputSize];
            buffer[0] = static_cast<std::uint8_t>(input.buttons & 0xFFu);
            buffer[1] = static_cast<std::uint8_t>((input.buttons >> 8) & 0xFFu);
            buffer[2] = static_cast<std::uint8_t>((input.buttons >> 16) & 0xFFu);
            buffer[3] = static_cast<std::uint8_t>((input.buttons >> 24) & 0xFFu);
            buffer[4] = static_cast<std::uint8_t>(input.axisX);
            buffer[5] = static_cast<std::uint8_t>(input.axisY);
            buffer[6] = 0;
            buffer[7] = 0;
            crc.update(buffer, sizeof(buffer));
        }
        return crc.value();
    }

    bool ReplayFile::payloadCrcMatches() const noexcept { return header_.payloadCrc32 == computedPayloadCrc32(); }

    std::uint32_t ReplayFile::knownFlags() const noexcept { return header_.flags & kReplayKnownFlags; }

    ReplayInputStats ReplayFile::inputStats() const noexcept
    {
        ReplayInputStats stats;
        for (const ReplayInput &input: inputs_)
        {
            const bool hasButtons = input.buttons != 0;
            const bool hasAxis = input.axisX != 0 || input.axisY != 0;
            if (hasButtons)
            {
                ++stats.framesWithButtons;
                std::size_t simultaneous = 0;
                for (std::size_t bit = 0; bit < kReplayButtonCount; ++bit)
                {
                    if ((input.buttons & (1u << bit)) != 0u)
                    {
                        ++stats.buttonFrameCounts[bit];
                        ++simultaneous;
                    }
                }
                stats.maxSimultaneousButtons = std::max(stats.maxSimultaneousButtons, simultaneous);
            }
            if (hasAxis) { ++stats.framesWithAxis; }
            if (hasButtons || hasAxis) { ++stats.framesWithInput; }
        }
        return stats;
    }

    double ReplayFile::durationSeconds() const noexcept
    {
        if (header_.tickRate == 0) { return 0.0; }
        return static_cast<double>(inputs_.size()) / static_cast<double>(header_.tickRate);
    }

    std::string ReplayFile::toJson() const
    {
        const DiagnosticReport report = verify();
        nlohmann::ordered_json root;
        root["source"] = sourceName_;
        root["valid"] = report.ok(false);

        nlohmann::ordered_json header;
        header["magic"] = "VSTGRPLY";
        header["version"] = header_.version;
        header["headerSize"] = kReplayHeaderSize;
        header["flags"] = header_.flags;
        nlohmann::ordered_json flagNames = nlohmann::ordered_json::array();
        if ((header_.flags & kReplayFlagPractice) != 0u) { flagNames.push_back("practice"); }
        if ((header_.flags & kReplayFlagCleared) != 0u) { flagNames.push_back("cleared"); }
        header["flagNames"] = std::move(flagNames);
        header["practice"] = (header_.flags & kReplayFlagPractice) != 0u;
        header["cleared"] = (header_.flags & kReplayFlagCleared) != 0u;
        header["createdUnixSeconds"] = header_.createdUnixSeconds;
        header["createdUtc"] = formatUtcTimestamp(header_.createdUnixSeconds);
        header["seed"] = "0x" + hex64(header_.seed);
        header["seedDecimal"] = std::to_string(header_.seed);
        header["tickRate"] = header_.tickRate;
        header["frameCount"] = static_cast<std::uint64_t>(inputs_.size());
        header["durationSeconds"] = durationSeconds();
        header["difficulty"] = header_.difficulty;
        header["difficultyName"] = difficultyName(header_.difficulty);
        header["stageIndex"] = header_.stageIndex;
        header["gameId"] = header_.gameId;
        header["stageId"] = header_.stageId;
        header["characterId"] = header_.characterId;
        header["initialScore"] = header_.initialScore;
        header["payloadCrc32"] = "0x" + hex32(header_.payloadCrc32);
        header["computedPayloadCrc32"] = "0x" + hex32(computedPayloadCrc32());
        header["payloadCrcMatches"] = payloadCrcMatches();
        header["payloadBytes"] = static_cast<std::uint64_t>(inputs_.size()) * kReplayInputSize;
        root["header"] = std::move(header);

        const ReplayInputStats stats = inputStats();
        nlohmann::ordered_json statsJson;
        statsJson["framesWithInput"] = stats.framesWithInput;
        statsJson["framesWithButtons"] = stats.framesWithButtons;
        statsJson["framesWithAxis"] = stats.framesWithAxis;
        statsJson["maxSimultaneousButtons"] = stats.maxSimultaneousButtons;
        nlohmann::ordered_json buttons = nlohmann::ordered_json::array();
        for (std::size_t bit = 0; bit < kReplayButtonCount; ++bit)
        {
            nlohmann::ordered_json button;
            button["name"] = buttonName(kAllButtons[bit]);
            button["bit"] = bit;
            button["framesHeld"] = stats.buttonFrameCounts[bit];
            buttons.push_back(std::move(button));
        }
        statsJson["buttons"] = std::move(buttons);
        root["inputStats"] = std::move(statsJson);

        nlohmann::ordered_json validation;
        validation["valid"] = report.ok(false);
        validation["errorCount"] = report.errorCount();
        validation["warningCount"] = report.warningCount();
        nlohmann::ordered_json issues = nlohmann::ordered_json::array();
        for (const Diagnostic &diagnostic: report.diagnostics())
        {
            nlohmann::ordered_json item;
            item["severity"] = severityName(diagnostic.severity);
            item["code"] = diagnostic.code;
            item["file"] = diagnostic.file;
            item["pointer"] = diagnostic.pointer;
            item["message"] = diagnostic.message;
            issues.push_back(std::move(item));
        }
        validation["issues"] = std::move(issues);
        root["validation"] = std::move(validation);
        return root.dump(2) + "\n";
    }

    DiagnosticReport ReplayFile::verify() const
    {
        DiagnosticReport report;
        if (header_.version != kReplayVersion)
        {
            report.add(Severity::Error, "replay.version", sourceName_, "",
                       "unsupported version " + std::to_string(header_.version) + " (expected 1)");
        }
        if ((header_.flags & ~kReplayKnownFlags) != 0u)
        {
            report.add(Severity::Error, "replay.flagsReserved", sourceName_, "",
                       "header flags contain unknown/reserved bits: 0x" + hex32(header_.flags & ~kReplayKnownFlags));
        }
        if (header_.tickRate == 0)
        {
            report.add(Severity::Error, "replay.tickRate", sourceName_, "", "tickRate must be greater than zero");
        } else if (header_.tickRate > 1000)
        {
            report.add(Severity::Warning, "replay.tickRate", sourceName_, "",
                       "unusually high tickRate " + std::to_string(header_.tickRate) + " (normally 60)");
        }
        if (header_.difficulty > 3)
        {
            report.add(Severity::Error, "replay.difficulty", sourceName_, "",
                       "difficulty " + std::to_string(header_.difficulty) + " is out of range (0..3)");
        }
        if (header_.frameCount != inputs_.size())
        {
            report.add(Severity::Warning, "replay.frameCount", sourceName_, "",
                       "header frameCount " + std::to_string(header_.frameCount) + " does not match the " +
                       std::to_string(inputs_.size()) + " input records held in memory");
        }
        if (inputs_.empty())
        {
            report.add(Severity::Warning, "replay.empty", sourceName_, "", "replay contains no input records");
        }
        if (!rawHeader_.empty())
        {
            // Reserved header bytes (offset 152, 8 bytes) must be zero.
            if (readU64(rawHeader_.data() + kHeaderOffsetReserved) != 0)
            {
                report.add(Severity::Error, "replay.reservedHeader", sourceName_, "",
                           "header reserved bytes are not zero");
            }
            // Id fields must be UTF-8 and NUL padded.
            static constexpr std::size_t idOffsets[3] = {
                kHeaderOffsetGameId, kHeaderOffsetStageId,
                kHeaderOffsetCharacterId
            };
            for (const std::size_t offset: idOffsets)
            {
                if (!idFieldPaddingIsZero(rawHeader_, offset))
                {
                    report.add(Severity::Warning, "replay.idPadding", sourceName_, "",
                               std::string(idFieldName(offset)) + " has non-zero bytes after the NUL terminator");
                }
            }
        }
        const std::string *ids[3] = {&header_.gameId, &header_.stageId, &header_.characterId};
        const char *idNames[3] = {"gameId", "stageId", "characterId"};
        for (int i = 0; i < 3; ++i)
        {
            const std::string &id = *ids[i];
            if (!isValidUtf8(id))
            {
                report.add(Severity::Error, "replay.idEncoding", sourceName_, "",
                           std::string(idNames[i]) + " is not valid UTF-8");
            }
            if (id.size() > kIdFieldSize)
            {
                report.add(Severity::Error, "replay.idLength", sourceName_, "",
                           std::string(idNames[i]) + " is longer than 32 bytes");
            }
            if (id.empty())
            {
                report.add(Severity::Warning, "replay.emptyId", sourceName_, "",
                           std::string(idNames[i]) + " is empty");
            }
        }
        if (!payloadCrcMatches())
        {
            report.add(Severity::Error, "replay.crcMismatch", sourceName_, "",
                       "payload CRC mismatch: header stores 0x" + hex32(header_.payloadCrc32) +
                       " but payload computes 0x" +
                       hex32(computedPayloadCrc32()));
        }
        std::size_t reservedRecords = 0;
        std::size_t reportedReservedRecords = 0;
        for (std::size_t frame = 0; frame < inputs_.size(); ++frame)
        {
            if (inputs_[frame].reserved != 0)
            {
                ++reservedRecords;
                if (reportedReservedRecords < 16)
                {
                    report.add(Severity::Error, "replay.reservedInput", sourceName_, "",
                               "input record " + std::to_string(frame) + " has non-zero reserved bits (must be zero)");
                    ++reportedReservedRecords;
                }
            }
        }
        if (reservedRecords > reportedReservedRecords)
        {
            report.add(Severity::Error, "replay.reservedInput", sourceName_, "",
                       std::to_string(reservedRecords - reportedReservedRecords) +
                       " additional input record(s) also have non-zero reserved bits");
        }
        return report;
    }
} // namespace vstg::toolchains
