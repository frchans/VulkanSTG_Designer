#pragma once

// Replay codec implementing docs/REPLAY_FORMAT.md (version 1, 160-byte header,
// 8-byte input records). This file is intentionally free of Vulkan/GLFW so
// headless tools can use it.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "vstg/core/Input.hpp"

namespace vstg::replay
{
    inline constexpr std::uint16_t kVersion = 1;
    inline constexpr std::uint16_t kHeaderSize = 160;
    inline constexpr std::uint32_t kMagic = 0x504C5250u; // "PRLP" (stored little endian; ASCII VSTGRPLY in file)
    inline constexpr char kMagicText[9] = "VSTGRPLY";

    enum class Flags : std::uint32_t
    {
        None = 0u,
        Practice = 1u << 0u,
        Cleared = 1u << 1u,
    };

    struct Header
    {
        std::uint16_t version{kVersion};
        std::uint16_t headerSize{kHeaderSize};
        std::uint32_t flags{0};
        std::uint64_t createdUnixSeconds{0};
        std::uint64_t seed{0x853c49e6748fea9bull};
        std::uint32_t tickRate{60};
        std::uint32_t frameCount{0};
        int difficulty{1};
        std::uint32_t stageIndex{0};
        std::string gameId{"vstg_demo"};
        std::string stageId{"stage1"};
        std::string characterId{"reimu"};
        std::uint32_t initialScore{0};
        std::uint32_t payloadCrc32{0};
        std::uint64_t reserved{0};

        [[nodiscard]] double durationSeconds() const noexcept
        {
            return tickRate > 0 ? static_cast<double>(frameCount) / static_cast<double>(tickRate) : 0.0;
        }

        [[nodiscard]] bool isCleared() const noexcept
        {
            return (flags & static_cast<std::uint32_t>(Flags::Cleared)) != 0u;
        }
    };

    struct Replay
    {
        Header header{};
        std::vector<InputFrame> frames{};
    };

    // Serializes a replay, updating frameCount and payloadCrc32 in the passed
    // header copy. Rejects ids that do not fit their fixed 32-byte fields.
    bool saveReplay(const std::filesystem::path &path, const Replay &replay, std::string *error = nullptr);

    bool loadReplay(const std::filesystem::path &path, Replay &out, std::string *error = nullptr);

    bool loadReplayFromMemory(const std::uint8_t *data, std::size_t size, Replay &out, std::string *error = nullptr);

    std::vector<std::uint8_t> encodeReplay(const Replay &replay, std::string *error = nullptr);

    class Recorder
    {
    public:
        void begin(Header header);

        void record(const InputFrame &frame);

        void reset();

        [[nodiscard]] bool active() const noexcept { return active_; }
        [[nodiscard]] std::size_t frameCount() const noexcept { return frames_.size(); }
        [[nodiscard]] const Header &header() const noexcept { return header_; }

        [[nodiscard]] Replay finish() const;

        bool finish(const std::filesystem::path &path, std::string *error = nullptr);

    private:
        bool active_{false};
        Header header_{};
        std::vector<InputFrame> frames_{};
    };

    class Player
    {
    public:
        bool open(const std::filesystem::path &path, std::string *error = nullptr);

        void reset();

        [[nodiscard]] bool isOpen() const noexcept { return loaded_; }
        [[nodiscard]] const Header &header() const noexcept { return replay_.header; }
        [[nodiscard]] bool finished() const noexcept { return cursor_ >= replay_.frames.size(); }
        [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }
        [[nodiscard]] std::size_t frameCount() const noexcept { return replay_.frames.size(); }
        [[nodiscard]] const std::vector<InputFrame> &frames() const noexcept { return replay_.frames; }

        // Returns neutral input once finished; check finished() to stop playback.
        InputFrame next();

        [[nodiscard]] const InputFrame &peek() const;

        [[nodiscard]] const Replay &replay() const noexcept { return replay_; }

    private:
        bool loaded_{false};
        Replay replay_{};
        std::size_t cursor_{0};
        InputFrame neutral_{};
    };
} // namespace vstg::replay
