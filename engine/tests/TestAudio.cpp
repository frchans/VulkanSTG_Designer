// =============================================================================
// AudioEngine tests
// =============================================================================
//
// Headless-safe by design:
//   * every test creates its own tiny WAV file in a temporary directory, so no
//     audio assets are needed on disk or in the repository;
//   * tests are always muted (AudioConfig::masterVolume == 0 and every group
//     volume pinned to 0), so a developer machine never emits sound even when a
//     playback device exists;
//   * when no playback device is available (headless CI, container, no
//     CoreAudio/WASAPI/ALSA endpoint) the playback assertions are skipped after
//     checking that the failure is reported cleanly through ready()/lastError();
//   * fades advance through update() with simulated delta times, so no test
//     depends on wall-clock timing for crossfades. Only the natural-end test
//     waits on a real stream finishing (bounded to ~1 s, with a wide margin)
//     and the SFX test sleeps 30 ms to let the audio callback mix a buffer.
//
// The file compiles to an empty translation unit when the engine is built
// without audio (VSTG_BUILD_AUDIO=OFF): engine/CMakeLists.txt excludes
// src/audio/** in that configuration, so referencing AudioEngine there would be
// a link error. To still be able to verify the no-op implementation by hand,
// the manual build recipe compiles AudioEngine.cpp directly and defines
// VSTG_AUDIO_TEST_NO_BACKEND, which enables the fallback test below.
// =============================================================================

#include "TestFramework.hpp"

#if defined(VSTG_ENGINE_WITH_AUDIO) || defined(VSTG_AUDIO_TEST_NO_BACKEND)

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>

#include "vstg/audio/AudioEngine.hpp"

using namespace vstg;


// Runs without a device: an AudioEngine that has never been initialized must be
// a safe no-op and must report its state honestly.
VSTG_TEST (AudioEngineUninitializedIsSafe)
{
    audio::AudioEngine engine;
    VSTG_CHECK_FALSE(engine.ready());
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.0, 1e-9);

    // Defaults and clamping are observable even before a device exists.
    VSTG_CHECK_NEAR(engine.masterVolume(), 1.0, 1e-6);
    VSTG_CHECK_NEAR(engine.musicVolume(), 1.0, 1e-6);
    engine.setMasterVolume(-2.0f);
    VSTG_CHECK_NEAR(engine.masterVolume(), 0.0, 1e-6);
    engine.setMasterVolume(4.0f);
    VSTG_CHECK_NEAR(engine.masterVolume(), 1.0, 1e-6);
    engine.setMusicVolume(0.25f);
    VSTG_CHECK_NEAR(engine.musicVolume(), 0.25, 1e-6);
    engine.setSfxVolume(0.5f);
    engine.setVoiceVolume(0.5f);

    // Playback before initialize() is refused instead of crashing.
    VSTG_CHECK_FALSE(engine.playMusic("bgm", 0.25f, true));
    engine.stopMusic(0.0f);
    engine.pauseMusic(true);
    engine.pauseMusic(false);
    engine.setMusicPosition(1.0f);
    engine.playSfx("shot", 0.0f, 1.0f);
    engine.playVoice("line", 0.0f);
    engine.update(1.0 / 60.0);
    VSTG_CHECK_FALSE(engine.musicPlaying());

    // Missing files are reported through the error out-parameter.
    std::string error;
    VSTG_CHECK_FALSE(
        engine.loadMusic("bgm", std::filesystem::path("/vstg/does/not/exist/bgm.wav"), &error));
    VSTG_CHECK_FALSE(error.empty());
    error.clear();
    VSTG_CHECK_FALSE(
        engine.loadSfx("shot", std::filesystem::path("/vstg/does/not/exist/shot.wav"), &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(engine.lastError().empty());

    engine.shutdown();
    engine.shutdown(); // idempotent
    VSTG_CHECK_FALSE(engine.ready());
}

#if defined(VSTG_ENGINE_WITH_AUDIO)

namespace
{
    constexpr double kPi = 3.14159265358979323846;

    // Self-contained temporary directory (removed on scope exit).
    class TempDirectory
    {
    public:
        TempDirectory()
        {
            static std::atomic<unsigned> counter{0};
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            std::error_code error;
            const std::filesystem::path base = std::filesystem::temp_directory_path(error);
            if (error) { throw std::runtime_error("cannot determine the temporary directory"); }
            for (int attempt = 0; attempt < 100; ++attempt)
            {
                const std::filesystem::path candidate =
                        base / ("vstg_audio_test_" + std::to_string(stamp) + "_" +
                                std::to_string(counter.fetch_add(1)));
                if (std::filesystem::create_directories(candidate, error))
                {
                    path_ = candidate;
                    return;
                }
            }
            throw std::runtime_error("cannot create a temporary directory for audio tests");
        }

        ~TempDirectory()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }

        TempDirectory(const TempDirectory &) = delete;

        TempDirectory &operator=(const TempDirectory &) = delete;

        const std::filesystem::path &path() const { return path_; }

    private:
        std::filesystem::path path_;
    };

    // Writes a small 16-bit PCM WAV tone. The amplitude is deliberately tiny: the
    // tests mute the engine, but a broken volume path must still not blast audio.
    void writeToneWav(const std::filesystem::path &file, double seconds, float frequencyHz,
                      std::uint32_t sampleRate = 48000, std::uint32_t channels = 2,
                      float amplitude = 0.02f)
    {
        if (channels == 0) { channels = 1; }
        const auto frames =
                static_cast<std::uint32_t>(std::max(0.001, seconds) * sampleRate);
        const std::uint16_t bitsPerSample = 16;
        const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * bitsPerSample / 8);
        const std::uint32_t byteRate = sampleRate * blockAlign;
        const std::uint32_t dataBytes = frames * blockAlign;

        std::error_code error;
        std::filesystem::create_directories(file.parent_path(), error);

        std::ofstream stream(file, std::ios::binary | std::ios::trunc);
        if (!stream) { throw std::runtime_error("cannot write test wav '" + file.string() + "'"); }

        const auto writeU16 = [&stream](std::uint16_t value)
        {
            stream.put(static_cast<char>(value & 0xFFu));
            stream.put(static_cast<char>((value >> 8u) & 0xFFu));
        };
        const auto writeU32 = [&writeU16](std::uint32_t value)
        {
            writeU16(static_cast<std::uint16_t>(value & 0xFFFFu));
            writeU16(static_cast<std::uint16_t>((value >> 16u) & 0xFFFFu));
        };

        stream.write("RIFF", 4);
        writeU32(36u + dataBytes);
        stream.write("WAVE", 4);
        stream.write("fmt ", 4);
        writeU32(16);
        writeU16(1); // PCM
        writeU16(static_cast<std::uint16_t>(channels));
        writeU32(sampleRate);
        writeU32(byteRate);
        writeU16(blockAlign);
        writeU16(bitsPerSample);
        stream.write("data", 4);
        writeU32(dataBytes);
        for (std::uint32_t frame = 0; frame < frames; ++frame)
        {
            const double phase =
                    2.0 * kPi * static_cast<double>(frequencyHz) * static_cast<double>(frame) /
                    static_cast<double>(sampleRate);
            const auto sample = static_cast<std::int16_t>(amplitude * 32767.0 * std::sin(phase));
            for (std::uint32_t channel = 0; channel < channels; ++channel)
            {
                writeU16(static_cast<std::uint16_t>(sample));
            }
        }
        if (!stream.good()) { throw std::runtime_error("failed while writing test wav '" + file.string() + "'"); }
    }

    // Opens the default device at volume 0. Returns false (and marks the current
    // test as skipped) when the machine has no playback device, e.g. headless CI.
    bool initializeSilently(audio::AudioEngine &engine)
    {
        audio::AudioConfig config;
        config.masterVolume = 0.0f; // tests never make noise
        std::string error;
        if (!engine.initialize(config, &error))
        {
            std::printf("    [ skip ] no audio playback device (%s)\n", error.c_str());
            VSTG_CHECK_FALSE(engine.ready());
            VSTG_CHECK_FALSE(error.empty());
            VSTG_CHECK_FALSE(engine.lastError().empty());
            return false;
        }
        // Belt and braces: mute every bus even if a future implementation changes
        // how AudioConfig::masterVolume is applied.
        engine.setMasterVolume(0.0f);
        engine.setMusicVolume(0.0f);
        engine.setSfxVolume(0.0f);
        engine.setVoiceVolume(0.0f);
        return true;
    }

    // Advances fades exactly like a 60 Hz game loop would.
    void stepFrames(audio::AudioEngine &engine, int frames)
    {
        for (int frame = 0; frame < frames; ++frame) { engine.update(1.0 / 60.0); }
    }

    void stepSeconds(audio::AudioEngine &engine, double seconds)
    {
        constexpr double kFrame = 1.0 / 60.0;
        for (double elapsed = 0.0; elapsed < seconds; elapsed += kFrame) { engine.update(kFrame); }
    }

    void sleepForMilliseconds(int milliseconds)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }
} // namespace

VSTG_TEST (AudioEngineMusicTransitions)
{
    TempDirectory temp;
    const std::filesystem::path bgmPath = temp.path() / "bgm_theme.wav";
    const std::filesystem::path battlePath = temp.path() / "battle_theme.wav";
    writeToneWav(bgmPath, 0.5, 440.0f);
    writeToneWav(battlePath, 0.75, 660.0f);

    audio::AudioEngine engine;

    // Loading and duration probing are device-independent.
    std::string error;
    VSTG_REQUIRE(engine.loadMusic("bgm", bgmPath, &error));
    VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.5, 0.05);
    VSTG_REQUIRE(engine.loadMusic("battle", battlePath, &error));
    VSTG_CHECK_NEAR(engine.musicDuration("battle"), 0.75, 0.05);
    VSTG_CHECK_NEAR(engine.musicDuration("not_loaded"), 0.0, 1e-9);

    if (!initializeSilently(engine))
    {
        // Still verify the registry path that does not need a device.
        engine.unloadMusic("bgm");
        VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.0, 1e-9);
        return;
    }
    VSTG_CHECK_TRUE(engine.ready());

    // Start the main theme.
    VSTG_CHECK_TRUE(engine.playMusic("bgm", 0.0f, true));
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    stepFrames(engine, 5);

    // Re-playing the current track must not restart it (BGM style changes call
    // this repeatedly) and must report success.
    VSTG_CHECK_TRUE(engine.playMusic("bgm", 0.5f, true));
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // BGM style switch: crossfade bgm -> battle.
    VSTG_CHECK_TRUE(engine.playMusic("battle", 0.25f, true));
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("battle"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    stepSeconds(engine, 0.1); // mid crossfade
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("battle"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    stepSeconds(engine, 0.3); // fade finished
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("battle"));
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // Rapid switching mid-crossfade must stay bounded (at most two streams) and
    // end up on the last requested track.
    VSTG_CHECK_TRUE(engine.playMusic("bgm", 0.2f, true));
    stepFrames(engine, 1);
    VSTG_CHECK_TRUE(engine.playMusic("battle", 0.2f, true));
    stepFrames(engine, 1);
    VSTG_CHECK_TRUE(engine.playMusic("bgm", 0.2f, true));
    stepSeconds(engine, 0.5);
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // Pause / resume.
    engine.pauseMusic(true);
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));
    stepSeconds(engine, 0.25); // paused updates must not resume or crash
    VSTG_CHECK_FALSE(engine.musicPlaying());
    engine.pauseMusic(false);
    VSTG_CHECK_TRUE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));

    // Pausing twice / resuming twice is harmless.
    engine.pauseMusic(true);
    engine.pauseMusic(true);
    engine.pauseMusic(false);
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // Seeking a streaming track keeps it playing (cursor is not part of the API).
    engine.setMusicPosition(0.2f);
    stepFrames(engine, 2);
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // Faded stop: the target id is cleared immediately, the outgoing audio is
    // still audible and musicPlaying() stays true until the fade completes.
    engine.stopMusic(0.25f);
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_TRUE(engine.musicPlaying());
    stepSeconds(engine, 0.1);
    VSTG_CHECK_TRUE(engine.musicPlaying());
    stepSeconds(engine, 0.3);
    VSTG_CHECK_FALSE(engine.musicPlaying());

    // Immediate stop.
    VSTG_CHECK_TRUE(engine.playMusic("battle"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    engine.stopMusic(0.0f);
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());

    // Unloading the playing track stops it and forgets its duration.
    VSTG_CHECK_TRUE(engine.playMusic("bgm"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    engine.unloadMusic("bgm");
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.0, 1e-9);

    // Loading a different file under the old id is heard on the next play.
    VSTG_REQUIRE(engine.loadMusic("bgm", battlePath, &error));
    VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.75, 0.05);
    VSTG_CHECK_TRUE(engine.playMusic("bgm"));
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("bgm"));
    engine.stopMusic(0.0f);

    // Unknown ids fail loudly.
    VSTG_CHECK_FALSE(engine.playMusic("missing_track"));
    VSTG_CHECK_FALSE(engine.lastError().empty());

    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());
    VSTG_CHECK_FALSE(engine.musicPlaying());
}

// A non-looping music track must end on its own, report musicPlaying() == false
// after update() reaps it, and be playable again afterwards.
VSTG_TEST (AudioEngineMusicNaturalEnd)
{
    TempDirectory temp;
    const std::filesystem::path stingerPath = temp.path() / "stinger.wav";
    writeToneWav(stingerPath, 0.25, 700.0f);

    audio::AudioEngine engine;
    std::string error;
    VSTG_REQUIRE(engine.loadMusic("stinger", stingerPath, &error));
    VSTG_CHECK_NEAR(engine.musicDuration("stinger"), 0.25, 0.05);

    if (!initializeSilently(engine)) { return; }

    VSTG_CHECK_TRUE(engine.playMusic("stinger", 0.0f, false));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("stinger"));

    // Let the real audio callback reach the end of the 0.25 s file. The margin
    // is generous; only the completed stream is asserted, not a precise tick.
    sleepForMilliseconds(900);
    engine.update(1.0 / 60.0);
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_NEAR(engine.musicDuration("stinger"), 0.25, 0.05); // registry survived

    // Ended tracks restart from the beginning instead of being reported current.
    VSTG_CHECK_TRUE(engine.playMusic("stinger", 0.0f, false));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("stinger"));
    engine.stopMusic(0.0f);
    VSTG_CHECK_FALSE(engine.musicPlaying());

    // Looping the same track keeps it alive for as long as the stream runs.
    VSTG_CHECK_TRUE(engine.playMusic("stinger", 0.0f, true));
    sleepForMilliseconds(500);
    engine.update(1.0 / 60.0);
    VSTG_CHECK_TRUE(engine.musicPlaying());
    engine.stopMusic(0.0f);

    engine.shutdown();
}

VSTG_TEST (AudioEngineSfxAndVoice)
{
    TempDirectory temp;
    const std::filesystem::path shotPath = temp.path() / "shot.wav";
    const std::filesystem::path voicePath = temp.path() / "voice_line.wav";
    writeToneWav(shotPath, 0.2, 900.0f);
    writeToneWav(voicePath, 0.4, 220.0f);

    audio::AudioEngine engine;

    // Decoding/rejecting files does not need a device.
    std::string error;
    VSTG_REQUIRE(engine.loadSfx("shot", shotPath, &error));
    VSTG_REQUIRE(engine.loadSfx("voice_line", voicePath, &error));

    const std::filesystem::path bogusPath = temp.path() / "not_audio.wav";
    {
        std::ofstream bogus(bogusPath, std::ios::binary | std::ios::trunc);
        bogus << "this is definitely not a wav file";
    }
    VSTG_CHECK_FALSE(engine.loadSfx("bogus", bogusPath, &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(engine.lastError().empty());

    if (!initializeSilently(engine)) { return; }

    // Burst of overlapping one-shots with volume/pitch variations. This is far
    // more than the internal voice pool, so it also covers voice stealing.
    for (int index = 0; index < 200; ++index)
    {
        engine.playSfx("shot", 0.5f, 0.8f + 0.006f * static_cast<float>(index % 16));
    }
    engine.update(1.0 / 60.0);
    sleepForMilliseconds(30); // let the real audio callback mix one buffer
    engine.playSfx("shot"); // default volume/pitch
    stepFrames(engine, 30); // simulated half second: finished voices are reaped

    // Missing ids are ignored without crashing and report through lastError().
    engine.playSfx("missing_sfx", 0.5f, 1.0f);
    VSTG_CHECK_FALSE(engine.lastError().empty());
    engine.playVoice("missing_voice", 0.5f);

    // A new voice line replaces the previous one instead of talking over it.
    engine.playVoice("voice_line", 0.6f);
    stepFrames(engine, 5);
    engine.playVoice("voice_line", 0.3f);
    stepFrames(engine, 5);
    engine.playVoice("voice_line");
    stepFrames(engine, 30);
    engine.playVoice("voice_line", 0.0f); // zero volume is valid and silent
    stepFrames(engine, 30);

    // Reloading a clip while voices read it must retire those voices first.
    engine.playSfx("shot", 1.0f, 1.0f);
    VSTG_REQUIRE(engine.loadSfx("shot", shotPath, &error));
    stepFrames(engine, 2);
    engine.playSfx("shot");
    stepFrames(engine, 30);

    // Unloading while voices are live, then playing the id again.
    engine.playSfx("shot");
    engine.unloadSfx("shot");
    stepFrames(engine, 2);
    engine.playSfx("shot");
    VSTG_CHECK_FALSE(engine.lastError().empty());

    // Voice lines share the SFX registry and can be unloaded too.
    engine.playVoice("voice_line", 0.25f);
    engine.unloadSfx("voice_line");

    // Out-of-range volume/pitch must be clamped, never crash the mixer.
    VSTG_REQUIRE(engine.loadSfx("shot", shotPath, &error));
    engine.playSfx("shot", -5.0f, -2.0f);
    engine.playSfx("shot", 99.0f, 999.0f);
    stepFrames(engine, 10);

    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());
    VSTG_CHECK_FALSE(engine.musicPlaying());
}

VSTG_TEST (AudioEngineDeviceLifecycle)
{
    TempDirectory temp;
    const std::filesystem::path trackPath = temp.path() / "lifecycle.wav";
    writeToneWav(trackPath, 0.3, 520.0f);

    audio::AudioEngine engine;
    std::string error;
    VSTG_REQUIRE(engine.loadMusic("loop", trackPath, &error));
    VSTG_CHECK_NEAR(engine.musicDuration("loop"), 0.3, 0.05);

    if (!initializeSilently(engine))
    {
        engine.shutdown();
        VSTG_CHECK_FALSE(engine.ready());
        return;
    }
    VSTG_CHECK_TRUE(engine.ready());

    // initialize() is idempotent; the second call must not reopen the device.
    audio::AudioConfig silentConfig;
    silentConfig.masterVolume = 0.0f;
    VSTG_CHECK_TRUE(engine.initialize(silentConfig, &error));
    VSTG_CHECK_TRUE(engine.ready());
    VSTG_CHECK_TRUE(engine.playMusic("loop", 0.0f, true));
    VSTG_CHECK_TRUE(engine.musicPlaying());

    // shutdown() stops everything, keeps loaded content and is idempotent.
    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_NEAR(engine.musicDuration("loop"), 0.3, 0.05);
    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());

    // Playback is a safe no-op while shut down.
    VSTG_CHECK_FALSE(engine.playMusic("loop"));
    engine.update(0.016);
    engine.stopMusic(1.0f);
    engine.playSfx("anything");
    VSTG_CHECK_FALSE(engine.musicPlaying());

    // Re-initializing after shutdown works and the loaded music is still there.
    VSTG_CHECK_TRUE(engine.initialize(silentConfig, &error));
    VSTG_CHECK_TRUE(engine.playMusic("loop"));
    VSTG_CHECK_EQ(engine.currentMusic(), std::string("loop"));
    VSTG_CHECK_TRUE(engine.musicPlaying());
    engine.pauseMusic(true);
    VSTG_CHECK_FALSE(engine.musicPlaying());
    engine.pauseMusic(false);
    VSTG_CHECK_TRUE(engine.musicPlaying());
    engine.stopMusic(0.0f);
    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());
}

#elif defined(VSTG_AUDIO_TEST_NO_BACKEND)

// Manual-only verification of the VSTG_BUILD_AUDIO=OFF fallback: every method
// must link and do nothing, ready() must be false and errors must explain why.
VSTG_TEST (AudioEngineNoBackendIsNoOp)
{
    audio::AudioEngine engine;
    VSTG_CHECK_FALSE(engine.ready());
    VSTG_CHECK_FALSE(engine.musicPlaying());
    VSTG_CHECK_EQ(engine.currentMusic(), std::string());
    VSTG_CHECK_NEAR(engine.musicDuration("bgm"), 0.0, 1e-9);

    std::string error;
    VSTG_CHECK_FALSE(engine.initialize({}, &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(engine.lastError().empty());
    VSTG_CHECK_FALSE(engine.ready());

    VSTG_CHECK_FALSE(engine.loadMusic("bgm", std::filesystem::path("unused.wav"), &error));
    VSTG_CHECK_FALSE(error.empty());
    VSTG_CHECK_FALSE(engine.loadSfx("shot", std::filesystem::path("unused.wav"), &error));
    VSTG_CHECK_FALSE(engine.playMusic("bgm"));
    VSTG_CHECK_TRUE(engine.currentMusic().empty());
    VSTG_CHECK_FALSE(engine.musicPlaying());

    engine.stopMusic(0.5f);
    engine.pauseMusic(true);
    engine.pauseMusic(false);
    engine.setMusicPosition(2.0f);
    engine.playSfx("shot", 0.5f, 1.2f);
    engine.playVoice("line", 0.5f);
    engine.update(0.016);
    engine.unloadMusic("bgm");
    engine.unloadSfx("shot");

    engine.setMasterVolume(0.5f);
    VSTG_CHECK_NEAR(engine.masterVolume(), 0.5, 1e-6);
    engine.setMusicVolume(0.25f);
    VSTG_CHECK_NEAR(engine.musicVolume(), 0.25, 1e-6);

    engine.shutdown();
    engine.shutdown();
    VSTG_CHECK_FALSE(engine.ready());
}

#endif // defined(VSTG_ENGINE_WITH_AUDIO)

#endif // defined(VSTG_ENGINE_WITH_AUDIO) || defined(VSTG_AUDIO_TEST_NO_BACKEND)
