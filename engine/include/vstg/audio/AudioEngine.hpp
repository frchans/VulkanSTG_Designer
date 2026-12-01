#pragma once

// =============================================================================
// Audio playback for the game runtime and the Designer preview.
//
// One AudioEngine owns the output device (miniaudio). Music tracks crossfade,
// SFX are fire-and-forget one-shots. The engine never knows about content
// databases or BGM style rules: callers resolve ids to files and call play().
//
// Compiled only when VSTG_BUILD_AUDIO=ON; otherwise every method is a no-op and
// ready() returns false, so the Designer still runs on machines without audio.
// =============================================================================

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace vstg::audio
{
    struct AudioConfig
    {
        std::uint32_t sampleRate{48000};
        std::uint32_t channels{2};
        float masterVolume{1.0f};
    };

    class AudioEngine
    {
    public:
        AudioEngine();

        ~AudioEngine();

        AudioEngine(const AudioEngine &) = delete;

        AudioEngine &operator=(const AudioEngine &) = delete;

        // Opens the default playback device. Safe to call twice.
        bool initialize(const AudioConfig &config = {}, std::string *error = nullptr);

        void shutdown();

        [[nodiscard]] bool ready() const noexcept;

        [[nodiscard]] const std::string &lastError() const noexcept;

        // ---- music -------------------------------------------------------------
        bool loadMusic(std::string_view id, const std::filesystem::path &file, std::string *error = nullptr);

        void unloadMusic(std::string_view id);

        // Crossfade length in seconds; 0 starts immediately.
        bool playMusic(std::string_view id, float fadeSeconds = 0.0f, bool loop = true);

        void stopMusic(float fadeSeconds = 0.0f);

        void pauseMusic(bool paused);

        [[nodiscard]] bool musicPlaying() const noexcept;

        [[nodiscard]] std::string currentMusic() const;

        void setMusicPosition(float seconds);

        // ---- sound effects / voice --------------------------------------------
        bool loadSfx(std::string_view id, const std::filesystem::path &file, std::string *error = nullptr);

        void unloadSfx(std::string_view id);

        void playSfx(std::string_view id, float volume = 1.0f, float pitch = 1.0f);

        void playVoice(std::string_view id, float volume = 1.0f);

        // ---- mixing ------------------------------------------------------------
        void setMasterVolume(float volume);

        void setMusicVolume(float volume);

        void setSfxVolume(float volume);

        void setVoiceVolume(float volume);

        [[nodiscard]] float masterVolume() const noexcept;

        [[nodiscard]] float musicVolume() const noexcept;

        // Advances fades. Call once per rendered frame (deltaSeconds in seconds).
        void update(double deltaSeconds);

        // Decoded duration in seconds (0 when unknown).
        [[nodiscard]] float musicDuration(std::string_view id) const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg::audio
