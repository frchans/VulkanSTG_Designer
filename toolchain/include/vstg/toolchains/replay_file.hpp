#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_REPLAY_FILE_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_REPLAY_FILE_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "vstg/toolchains/diagnostics.hpp"
#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// Replay format (`.vstgreplay`), version 1, as documented in
/// the documented `.vstgreplay` v1 layout (see README.md and ReplayFile::verify()).
/// All integers are little-endian.
///
/// Layout: a 160-byte header followed by exactly `frameCount` 8-byte input
/// records.  The header stores the PCG32 seed, content ids, tick rate,
/// difficulty, stage index, flags and a CRC-32 (IEEE) over the payload.
/// This library validates, inspects, creates and round-trips replays; it does
/// not simulate gameplay.

    /// Format version read/written by this build.
    inline constexpr std::uint16_t kReplayVersion = 1;
    /// Fixed header size for version 1.
    inline constexpr std::uint16_t kReplayHeaderSize = 160;
    /// Size of one input record.
    inline constexpr std::size_t kReplayInputSize = 8;
    /// Number of defined button bits.
    inline constexpr std::size_t kReplayButtonCount = 11;
    /// ASCII magic bytes, without a trailing NUL.
    inline constexpr char kReplayMagic[8] = {'V', 'S', 'T', 'G', 'R', 'P', 'L', 'Y'};

    /// Header flag bits (bit 0 = practice, bit 1 = cleared, rest reserved in v1).
    inline constexpr std::uint32_t kReplayFlagPractice = 1u << 0;
    inline constexpr std::uint32_t kReplayFlagCleared = 1u << 1;
    inline constexpr std::uint32_t kReplayKnownFlags = kReplayFlagPractice | kReplayFlagCleared;

    /// Button bitmask bits for an input record.
    enum class Button : std::uint32_t
    {
        Up = 1u << 0,
        Down = 1u << 1,
        Left = 1u << 2,
        Right = 1u << 3,
        Shot = 1u << 4,
        Bomb = 1u << 5,
        Slow = 1u << 6, ///< Slow/Focus.
        Pause = 1u << 7,
        Menu = 1u << 8,
        Ok = 1u << 9,
        Cancel = 1u << 10,
    };

    /// All defined buttons, in bit order (index == bit index).
    inline constexpr std::array<Button, kReplayButtonCount> kAllButtons = {
        Button::Up, Button::Down, Button::Left, Button::Right, Button::Shot, Button::Bomb,
        Button::Slow, Button::Pause, Button::Menu, Button::Ok, Button::Cancel,
    };

    /// Human-readable button name ("Up", "Shot", "Slow", ...).
    [[nodiscard]] VSTG_TOOLCHAINS_API const char *buttonName(Button button) noexcept;

    /// Human-readable difficulty name ("Easy", "Normal", "Hard", "Lunatic",
/// "Unknown").
    [[nodiscard]] VSTG_TOOLCHAINS_API const char *difficultyName(std::uint32_t difficulty) noexcept;

    /// One 8-byte input record, as sampled for a single simulation tick.
    struct ReplayInput
    {
        std::uint32_t buttons = 0; ///< Button bitmask (see Button).
        std::int8_t axisX = 0; ///< Signed X axis, usually 0.
        std::int8_t axisY = 0; ///< Signed Y axis, usually 0.
        std::uint16_t reserved = 0; ///< Must be zero; kept so inspection can report bad files.
    };

    /// Parsed replay header.  `validate()`/serialize() always emit version 1 and a
/// 160-byte header regardless of the fields here; `frameCount` and
/// `payloadCrc32` are maintained by the writer.
    struct ReplayHeader
    {
        std::uint16_t version = kReplayVersion;
        std::uint32_t flags = 0;
        std::int64_t createdUnixSeconds = 0; ///< Informational only.
        std::uint64_t seed = 0; ///< PCG32 initial state.
        std::uint32_t tickRate = 60;
        std::uint32_t frameCount = 0; ///< Number of 8-byte input records.
        std::uint32_t difficulty = 1; ///< 0 Easy, 1 Normal, 2 Hard, 3 Lunatic.
        std::uint32_t stageIndex = 0; ///< Zero-based.
        std::string gameId; ///< UTF-8, NUL padded to 32 bytes.
        std::string stageId; ///< UTF-8, NUL padded to 32 bytes.
        std::string characterId; ///< UTF-8, NUL padded to 32 bytes.
        std::uint32_t initialScore = 0; ///< Informational seed only.
        std::uint32_t payloadCrc32 = 0; ///< CRC-32/IEEE over the input records.
    };

    /// Aggregate input statistics used by `vstg replay inspect`.
    struct ReplayInputStats
    {
        std::size_t framesWithInput = 0; ///< Frames with any button or axis input.
        std::size_t framesWithButtons = 0; ///< Frames with at least one button bit set.
        std::size_t framesWithAxis = 0; ///< Frames with a non-zero axis value.
        std::size_t maxSimultaneousButtons = 0;
        /// Frames each defined button was held, indexed by button bit.
        std::array<std::size_t, kReplayButtonCount> buttonFrameCounts{};
    };

    class VSTG_TOOLCHAINS_API ReplayFile
    {
    public:
        ReplayFile() = default;

        /// Build a replay from a header and input records.  Copies the header,
    /// then fixes `version`, `frameCount` and `payloadCrc32` to match the
    /// supplied inputs.
        ReplayFile(ReplayHeader header, std::vector<ReplayInput> inputs);

        /// Read and structurally validate a replay file.
    ///
    /// Throws ErrorKind::Io when the file cannot be read.  Throws
    /// ErrorKind::Format for a bad magic, unsupported version/headerSize, or a
    /// payload whose length does not equal `frameCount * 8`.  Semantic
    /// problems (reserved bytes, non-zero record padding, unknown flags, CRC
    /// mismatch, ...) are reported by verify() rather than thrown so `inspect`
    /// can still display the header.
        [[nodiscard]] static ReplayFile load(const std::filesystem::path &replayPath);

        /// Same as load() from an in-memory buffer.
        [[nodiscard]] static ReplayFile parse(const std::vector<std::uint8_t> &bytes,
                                              const std::string &sourceName = "<memory>");

        /// Fully verify `replayPath`, converting load failures into diagnostics.
        [[nodiscard]] static DiagnosticReport verifyFile(const std::filesystem::path &replayPath);

        /// Serialize to the canonical 160-byte header + payload image.  Throws
    /// ErrorKind::Format if an id is longer than 32 bytes, contains NUL, or is
    /// not valid UTF-8, if an input record has non-zero reserved bits, or if
    /// the payload would exceed the format's 32-bit limits.
        [[nodiscard]] std::vector<std::uint8_t> serialize() const;

        /// Serialize and atomically write to `replayPath`.
        void save(const std::filesystem::path &replayPath) const;

        [[nodiscard]] const ReplayHeader &header() const noexcept { return header_; }
        [[nodiscard]] ReplayHeader &header() noexcept { return header_; }

        [[nodiscard]] const std::vector<ReplayInput> &inputs() const noexcept { return inputs_; }
        [[nodiscard]] std::vector<ReplayInput> &inputs() noexcept { return inputs_; }

        /// CRC-32/IEEE over the serialized input records.
        [[nodiscard]] std::uint32_t computedPayloadCrc32() const noexcept;

        /// True when header().payloadCrc32 equals computedPayloadCrc32().
        [[nodiscard]] bool payloadCrcMatches() const noexcept;

        /// Number of defined flags present in header().flags.
        [[nodiscard]] std::uint32_t knownFlags() const noexcept;

        /// Aggregate button/axis statistics over the input records.
        [[nodiscard]] ReplayInputStats inputStats() const noexcept;

        /// Playback duration in seconds (frameCount / tickRate), 0 when tickRate is 0.
        [[nodiscard]] double durationSeconds() const noexcept;

        /// Validate all format invariants: header values, reserved bytes, ids,
    /// padding, CRC and per-record reserved bytes (capped at 16 record issues).
        [[nodiscard]] DiagnosticReport verify() const;

        /// Machine-readable inspection used by `vstg replay inspect --json`.
    /// Contains the decoded header, derived values (duration, flag names),
    /// input statistics and the full validation block.
        [[nodiscard]] std::string toJson() const;

        [[nodiscard]] const std::string &sourceName() const noexcept { return sourceName_; }

    private:
        ReplayHeader header_;
        std::vector<ReplayInput> inputs_;
        std::vector<std::uint8_t> rawHeader_; // Set when parsed from bytes; empty for writer-built files.
        std::string sourceName_;
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_REPLAY_FILE_HPP_
