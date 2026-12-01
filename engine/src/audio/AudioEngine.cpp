// =============================================================================
// AudioEngine implementation
// =============================================================================
//
// This translation unit implements the public contract in
// include/vstg/audio/AudioEngine.hpp. The backend is the vendored miniaudio
// library (v0.11.x, single header, third_party/miniaudio/miniaudio.h); the
// MINIAUDIO_IMPLEMENTATION macro lives in MiniaudioImpl.cpp so this file only
// pays for the declarations.
//
// Build modes
// -----------
// * VSTG_ENGINE_WITH_AUDIO defined (VSTG_BUILD_AUDIO=ON, the default):
//   the full miniaudio backend below is compiled.
// * VSTG_ENGINE_WITH_AUDIO undefined (VSTG_BUILD_AUDIO=OFF):
//   every method is compiled as a harmless no-op and ready() always returns
//   false, so the engine library still builds on machines without audio.
//
// Playback semantics
// ------------------
// Music:
//   loadMusic() validates and registers a file; the file itself is not decoded
//   into memory at load time (only a short decoder probe obtains the duration).
//   playMusic() streams the file (MA_SOUND_FLAG_STREAM), so long BGM tracks do
//   not consume RAM. Calling playMusic() with the track that is already current
//   does NOT restart it (BGM style switching is expected to fire frequently);
//   it resumes the track if it was paused. A crossfade keeps the previous
//   track alive for fadeSeconds while the new track fades in with an
//   equal-power curve; the outgoing sound is destroyed after the fade. A third
//   track arriving mid-crossfade cuts the oldest outgoing tail so at most two
//   music streams are ever audible. stopMusic(0) is immediate, stopMusic(fade)
//   fades the current track(s) to silence; currentMusic() becomes empty as soon
//   as the fade starts (no track is targeted any more) while musicPlaying()
//   stays true until the fade finishes. loadMusic()/unloadMusic() replace/erase
//   the registry entry; loading a new file under the id of the current track
//   does not disturb the playing stream, but a later playMusic() with that id
//   starts the new file (track generations make this work).
// SFX / voice:
//   loadSfx() fully decodes the file once into an interleaved f32 PCM buffer at
//   the engine's sample rate/channel count. Every playSfx()/playVoice() call
//   allocates a short-lived voice from a fixed pool that reads the shared PCM
//   (each voice keeps its own cursor), applies volume/pitch and then releases
//   itself once the audio callback reports end-of-buffer. playVoice() stops any
//   previously playing voice line first, mirroring how story dialogue must not
//   overlap itself. The pool is bounded (64 voices); when it overflows the
//   oldest one-shot is cut so gameplay audio can never starve the mixer, and
//   story voice lines outrank bullet/UI one-shots when stealing is needed.
// Fades:
//   update(deltaSeconds) is the only place fade gains advance. Call it once per
//   rendered frame. It also reaps finished one-shot SFX and detects the natural
//   end of non-looping music. Calling update() is optional in the sense that it
//   never blocks or asserts, but not calling it leaves fades at their last gain.
//
// Threading
// ---------
// Public methods may be called from the UI/app thread; miniaudio's mixing runs
// on its own audio thread. All state in Impl is guarded by Impl::mutex (which
// serialises the UI-side bookkeeping) while miniaudio's ma_sound_* controls are
// atomics or take their own node-graph locks internally. ma_sound_uninit()
// waits for the audio thread to finish with the node before returning, so
// destroying a voice from the UI thread is safe. Volume getters, ready() and
// musicPlaying() are lock-free atomics because they are marked noexcept.
// =============================================================================

#include "vstg/audio/AudioEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(VSTG_ENGINE_WITH_AUDIO)
#include <miniaudio/miniaudio.h>
#endif

namespace vstg::audio
{
#if defined(VSTG_ENGINE_WITH_AUDIO)

    namespace
    {
        // Fixed-size voice pools. The music pool needs 2 live voices for a crossfade;
        // the extra two slots survive rapid style switches without allocation. The SFX
        // pool bounds mixer CPU/memory for bullet-hell fire rates (64 concurrent
        // one-shots is far beyond what is audible).
        constexpr std::size_t kMaxMusicVoices = 4;
        constexpr std::size_t kMaxSfxVoices = 64;

        // Equal-power crossfade lookup uses cos/sin of pi/2 * progress.
        constexpr double kHalfPi = 1.57079632679489661923;

        // Linear volumes are clamped to [0, 1]. Values above 1 would clip the output
        // and callers never need amplification; negative values and NaN become silence.
        float clampVolume(float value)
        {
            if (!(value > 0.0f)) { return 0.0f; }
            return value > 1.0f ? 1.0f : value;
        }

        // Pitch is a playback rate ratio. Keep it within four octaves up/down to avoid
        // degenerate resampler ratios from bad content or infinite values.
        float clampPitch(float value)
        {
            if (!(value > 0.0f)) { return 1.0f; }
            if (value < 0.0625f) { return 0.0625f; }
            if (value > 16.0f) { return 16.0f; }
            return value;
        }

        std::string describeResult(ma_result result)
        {
            const char *description = ma_result_description(result);
            return std::string(description != nullptr ? description : "unknown miniaudio error");
        }

        // miniaudio takes UTF-8 file paths. std::filesystem::path::string() is not
        // UTF-8 on Windows, so go through u8string() and stay C++17/C++20 compatible.
        std::string pathToUtf8(const std::filesystem::path &path)
        {

#if defined(__cpp_lib_char8_t)
    const std::u8string utf8 = path.u8string();
    return std::string (reinterpret_cast<const char *>(utf8.data()), utf8.size());
#else
    return path.u8string();
#endif
    }

    struct MusicTrack
    {
        std::filesystem::path path;
        std::string pathUtf8;
        float duration = 0.0f;
        std::uint64_t generation = 0; // bumped on every (re)load of the id
    };

    struct SfxClip
    {
        std::vector<float> samples; // interleaved f32, decoded at the engine format
        ma_uint64 frames = 0;
        ma_uint32 channels = 2;
        ma_uint32 sampleRate = 48000;
    };

    // One live music stream. A crossfade consists of two such voices: the outgoing
    // one (fadingOut) and the incoming one (fadeIn).
    struct MusicVoice
    {
        ma_sound sound{};
        bool initialized = false;
        bool fadingOut = false;
        bool fadeIn = false;
        bool paused = false;
        bool looping = true;
        double fadeRemaining = 0.0;
        double fadeDuration = 0.0;
        float fadeStartGain = 1.0f;
        float gain = 1.0f;
        std::string id;
        std::uint64_t generation = 0;
    };

    // One live one-shot. The ma_audio_buffer is a non-owning data source over the
    // shared SfxClip PCM, so several voices of the same clip can play at once
    // without copying the samples.
    struct SfxVoice
    {
        ma_sound sound{};
        ma_audio_buffer buffer{};
        bool soundInitialized = false;
        bool bufferInitialized = false;
        bool voice = false; // started through playVoice() rather than playSfx()
        std::uint64_t serial = 0;
        std::string id;
    };

} // namespace

    struct AudioEngine::Impl
    {
        Impl() = default;

        bool engineReady = false;
        std::string lastError;
        AudioConfig config{};

        ma_engine engine{};
        ma_sound_group musicGroup{};
        ma_sound_group sfxGroup{};
        ma_sound_group voiceGroup{};
        bool groupsInitialized = false;

        std::unordered_map<std::string, MusicTrack> musicTracks;
        std::unordered_map<std::string, SfxClip> sfxClips;

        std::array<MusicVoice, kMaxMusicVoices> musicVoices{};
        std::array<SfxVoice, kMaxSfxVoices> sfxVoices{};
        std::string currentMusic;
        std::uint64_t nextMusicGeneration = 1;
        std::uint64_t nextSfxSerial = 1;
        bool musicPaused = false;

        // Lock-free snapshots for the noexcept getters. Everything else lives behind
        // `mutex`, which serialises all UI-thread calls.
        std::atomic<bool> ready{false};
        std::atomic<bool> musicAudible{false};
        std::atomic<float> masterVolume{1.0f};
        std::atomic<float> musicVolume{1.0f};
        std::atomic<float> sfxVolume{1.0f};
        std::atomic<float> voiceVolume{1.0f};

        mutable std::mutex mutex;

        // ---- state helpers (caller holds `mutex`) ------------------------------

        void setLastError(std::string message) { lastError = std::move(message); }

        void updateMusicAudibleFlag()
        {
            bool audible = false;
            for (const MusicVoice &voice: musicVoices)
            {
                if (voice.initialized)
                {
                    audible = true;
                    break;
                }
            }
            musicAudible.store(audible && !musicPaused, std::memory_order_relaxed);
        }

        void applyGroupVolumes()
        {
            if (!groupsInitialized) { return; }
            ma_engine_set_volume(&engine, masterVolume.load(std::memory_order_relaxed));
            ma_sound_group_set_volume(&musicGroup, musicVolume.load(std::memory_order_relaxed));
            ma_sound_group_set_volume(&sfxGroup, sfxVolume.load(std::memory_order_relaxed));
            ma_sound_group_set_volume(&voiceGroup, voiceVolume.load(std::memory_order_relaxed));
        }

        void releaseMusicVoice(MusicVoice &voice)
        {
            if (!voice.initialized) { return; }
            ma_sound_stop(&voice.sound);
            ma_sound_uninit(&voice.sound);
            voice = MusicVoice{};
        }

        void releaseAllMusicVoices() { for (MusicVoice &voice: musicVoices) { releaseMusicVoice(voice); } }

        void releaseSfxVoice(SfxVoice &voice)
        {
            if (voice.soundInitialized)
            {
                ma_sound_stop(&voice.sound);
                ma_sound_uninit(&voice.sound);
                voice.soundInitialized = false;
            }
            if (voice.bufferInitialized)
            {
                // The buffer does not own the PCM; it only stopped referencing it.
                ma_audio_buffer_uninit(&voice.buffer);
                voice.bufferInitialized = false;
            }
            voice.id.clear();
            voice.voice = false;
            voice.serial = 0;
        }

        MusicVoice *findFreeMusicVoice()
        {
            for (MusicVoice &voice: musicVoices) { if (!voice.initialized) { return &voice; } }
            return nullptr;
        }

        // Acquires a free one-shot slot, stealing a live voice when the pool is
        // exhausted. Story voice lines outrank gameplay one-shots: an SFX request
        // may cut the oldest SFX (and is dropped if only voice lines remain), while
        // a voice-line request cuts the oldest SFX first and only then the oldest
        // other line. Either way gameplay stays bounded and dialogue is not
        // randomly interrupted by bullet fire.
        SfxVoice *acquireSfxVoice(bool voiceLine)
        {
            for (SfxVoice &voice: sfxVoices)
            {
                if (!voice.soundInitialized && !voice.bufferInitialized) { return &voice; }
            }

            SfxVoice *oldestSfx = nullptr;
            SfxVoice *oldestLine = nullptr;
            for (SfxVoice &voice: sfxVoices)
            {
                if (!voice.soundInitialized) { continue; }
                if (voice.voice)
                {
                    if (oldestLine == nullptr || voice.serial < oldestLine->serial) { oldestLine = &voice; }
                } else { if (oldestSfx == nullptr || voice.serial < oldestSfx->serial) { oldestSfx = &voice; } }
            }

            SfxVoice *victim = oldestSfx;
            if (voiceLine && victim == nullptr) { victim = oldestLine; }
            if (victim == nullptr)
            {
                return nullptr; // Only voice lines are alive; keep them for dialogue.
            }
            releaseSfxVoice(*victim);
            return victim;
        }

        // Starts the outgoing half of a crossfade. A non-positive duration stops the
        // voice immediately, which is what playMusic(id, 0) / stopMusic(0) want.
        void beginMusicFadeOut(MusicVoice &voice, float seconds)
        {
            if (!voice.initialized) { return; }
            if (!(seconds > 0.0f))
            {
                releaseMusicVoice(voice);
                return;
            }
            voice.fadingOut = true;
            voice.fadeIn = false;
            voice.fadeStartGain = voice.gain;
            voice.fadeDuration = seconds;
            voice.fadeRemaining = seconds;
            if (voice.paused)
            {
                voice.paused = false;
                ma_sound_start(&voice.sound); // a paused sound is stopped beneath us
            }
        }

        // Creates and starts a streaming music voice at gain 0. The caller either
        // installs a fade-in (fadeSeconds > 0) or raises the gain to 1 itself once
        // the previous track has been retired.
        MusicVoice *startMusicVoice(const std::string &id, const MusicTrack &track, bool loop)
        {
            MusicVoice *voice = findFreeMusicVoice();
            if (voice == nullptr)
            {
                // Should be unreachable with kMaxMusicVoices >= 3, but never leave
                // audio silent because of bookkeeping: recycle the quietest tail.
                MusicVoice *quietest = &musicVoices.front();
                for (MusicVoice &candidate: musicVoices)
                {
                    if (candidate.gain < quietest->gain) { quietest = &candidate; }
                }
                releaseMusicVoice(*quietest);
                voice = quietest;
            }

            const ma_uint32 flags = MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION;
            const ma_result result =
                    ma_sound_init_from_file(&engine, track.pathUtf8.c_str(), flags, &musicGroup, nullptr,
                                            &voice->sound);
            if (result != MA_SUCCESS)
            {
                setLastError("playMusic '" + id + "': cannot open '" + track.pathUtf8 +
                             "' (" + describeResult(result) + ")");
                return nullptr;
            }

            voice->initialized = true;
            voice->fadingOut = false;
            voice->fadeIn = false;
            voice->paused = false;
            voice->looping = loop;
            voice->fadeRemaining = 0.0;
            voice->fadeDuration = 0.0;
            voice->fadeStartGain = 1.0f;
            voice->gain = 0.0f;
            voice->id = id;
            voice->generation = track.generation;

            ma_sound_set_looping(&voice->sound, loop ? MA_TRUE : MA_FALSE);
            ma_sound_set_volume(&voice->sound, 0.0f);
            if (ma_sound_start(&voice->sound) != MA_SUCCESS)
            {
                releaseMusicVoice(*voice);
                setLastError("playMusic '" + id + "': cannot start the stream");
                return nullptr;
            }
            return voice;
        }

        SfxVoice *startSfxVoice(const std::string &id, const SfxClip &clip, float volume, float pitch,
                                bool voiceLine)
        {
            SfxVoice *voice = acquireSfxVoice(voiceLine);
            if (voice == nullptr)
            {
                return nullptr; // Pool fully occupied by voice lines: drop the request.
            }

            ma_audio_buffer_config bufferConfig = ma_audio_buffer_config_init(
                ma_format_f32, clip.channels, clip.frames, clip.samples.data(), nullptr);
            bufferConfig.sampleRate = clip.sampleRate;
            ma_result result = ma_audio_buffer_init(&bufferConfig, &voice->buffer);
            if (result != MA_SUCCESS)
            {
                setLastError("playSfx '" + id + "': cannot wrap decoded audio (" +
                             describeResult(result) + ")");
                return nullptr;
            }
            voice->bufferInitialized = true;

            ma_sound_group *group = voiceLine ? &voiceGroup : &sfxGroup;
            result = ma_sound_init_from_data_source(&engine, &voice->buffer,
                                                    MA_SOUND_FLAG_NO_SPATIALIZATION, group,
                                                    &voice->sound);
            if (result != MA_SUCCESS)
            {
                releaseSfxVoice(*voice);
                setLastError("playSfx '" + id + "': cannot create a voice (" +
                             describeResult(result) + ")");
                return nullptr;
            }
            voice->soundInitialized = true;
            voice->id = id;
            voice->voice = voiceLine;
            voice->serial = nextSfxSerial++;

            ma_sound_set_looping(&voice->sound, MA_FALSE);
            ma_sound_set_volume(&voice->sound, volume);
            ma_sound_set_pitch(&voice->sound, pitch);
            result = ma_sound_start(&voice->sound);
            if (result != MA_SUCCESS)
            {
                releaseSfxVoice(*voice);
                setLastError("playSfx '" + id + "': cannot start playback (" +
                             describeResult(result) + ")");
                return nullptr;
            }
            return voice;
        }

        // Pauses/resumes every music voice. Fades freeze while paused because
        // update() skips paused voices.
        void setMusicPaused(bool paused)
        {
            musicPaused = paused;
            for (MusicVoice &voice: musicVoices)
            {
                if (!voice.initialized) { continue; }
                voice.paused = paused;
                if (paused) { ma_sound_stop(&voice.sound); } else if (ma_sound_at_end(&voice.sound))
                {
                    // Ended while paused: do not resurrect it.
                    releaseMusicVoice(voice);
                } else { ma_sound_start(&voice.sound); }
            }
            updateMusicAudibleFlag();
        }
    };

    // ---------------------------------------------------------------------------
    // File helpers
    // ---------------------------------------------------------------------------

    namespace
    {
        // Opens a decoder and reports the decoded length. This validates the file (the
        // format must be decodable by miniaudio: wav/mp3/flac/ogg) without holding the
        // whole track in memory.
        bool probeMusicFile(const std::string &pathUtf8, float *durationSeconds, std::string *message)
        {
            ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_f32, 0, 0);
            ma_decoder decoder{};
            ma_result result = ma_decoder_init_file(pathUtf8.c_str(), &decoderConfig, &decoder);
            if (result != MA_SUCCESS)
            {
                *message = "cannot decode '" + pathUtf8 + "' (" + describeResult(result) + ")";
                return false;
            }

            ma_uint32 sampleRate = 0;
            ma_uint64 frames = 0;
            result = ma_decoder_get_data_format(&decoder, nullptr, nullptr, &sampleRate, nullptr, 0);
            if (result != MA_SUCCESS) { sampleRate = 0; }
            result = ma_decoder_get_length_in_pcm_frames(&decoder, &frames);
            if (result != MA_SUCCESS)
            {
                frames = 0; // Length is unknown for a few stream formats; playback still works.
            }
            ma_decoder_uninit(&decoder);

            if (durationSeconds != nullptr)
            {
                *durationSeconds = (frames > 0 && sampleRate > 0)
                                       ? static_cast<float>(static_cast<double>(frames) /
                                                            static_cast<double>(sampleRate))
                                       : 0.0f;
            }
            return true;
        }

        // Decodes the whole file once into interleaved f32 PCM. SFX are short and are
        // replayed from memory, so the up-front decode is the right trade-off: no
        // decoder is touched from the audio or UI thread later.
        bool decodeSfxClip(const std::string &pathUtf8, ma_uint32 channels, ma_uint32 sampleRate,
                           SfxClip *clip, std::string *message)
        {
            if (channels == 0) { channels = 2; }
            if (sampleRate == 0) { sampleRate = 48000; }

            ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_f32, channels, sampleRate);
            ma_decoder decoder{};
            ma_result result = ma_decoder_init_file(pathUtf8.c_str(), &decoderConfig, &decoder);
            if (result != MA_SUCCESS)
            {
                *message = "cannot decode '" + pathUtf8 + "' (" + describeResult(result) + ")";
                return false;
            }

            ma_uint32 decodedChannels = channels;
            ma_uint32 decodedSampleRate = sampleRate;
            ma_decoder_get_data_format(&decoder, nullptr, &decodedChannels, &decodedSampleRate, nullptr, 0);
            if (decodedChannels == 0) { decodedChannels = channels; }
            if (decodedSampleRate == 0) { decodedSampleRate = sampleRate; }

            ma_uint64 lengthFrames = 0;
            ma_decoder_get_length_in_pcm_frames(&decoder, &lengthFrames);

            constexpr ma_uint64 kChunkFrames = 4096;
            // One-shot clips are expected to be short; refuse absurd files instead of
            // exhausting RAM on a malformed header.
            constexpr double kMaxDecodedSeconds = 600.0; // ten minutes
            const ma_uint64 maxFrames =
                    static_cast<ma_uint64>(kMaxDecodedSeconds * static_cast<double>(decodedSampleRate));
            std::vector<float> samples;
            if (lengthFrames > 0)
            {
                const ma_uint64 reserveFrames = std::min(lengthFrames, maxFrames);
                samples.reserve(static_cast<std::size_t>(reserveFrames * decodedChannels));
            }

            ma_uint64 totalFrames = 0;
            for (;;)
            {
                const std::size_t offset = samples.size();
                samples.resize(offset + static_cast<std::size_t>(kChunkFrames * decodedChannels));
                ma_uint64 framesRead = 0;
                result = ma_decoder_read_pcm_frames(&decoder, samples.data() + offset, kChunkFrames,
                                                    &framesRead);
                samples.resize(offset + static_cast<std::size_t>(framesRead * decodedChannels));
                if (framesRead == 0) { break; }
                if (framesRead > maxFrames - totalFrames)
                {
                    ma_decoder_uninit(&decoder);
                    *message = "'" + pathUtf8 + "' is longer than the ten minute SFX limit";
                    return false;
                }
                totalFrames += framesRead;
                if (result == MA_AT_END) { break; }
                if (result != MA_SUCCESS)
                {
                    ma_decoder_uninit(&decoder);
                    *message = "read error while decoding '" + pathUtf8 + "' (" +
                               describeResult(result) + ")";
                    return false;
                }
            }
            ma_decoder_uninit(&decoder);

            if (totalFrames == 0)
            {
                *message = "'" + pathUtf8 + "' contains no audio frames";
                return false;
            }

            clip->samples = std::move(samples);
            clip->frames = totalFrames;
            clip->channels = decodedChannels;
            clip->sampleRate = decodedSampleRate;
            return true;
        }

        std::string pathForMessage(const std::filesystem::path &file) { return pathToUtf8(file); }
    } // namespace

    // ---------------------------------------------------------------------------
    // Construction / device lifecycle
    // ---------------------------------------------------------------------------

    AudioEngine::AudioEngine() : impl_(std::make_unique<Impl>()) {}

    AudioEngine::~AudioEngine() { shutdown(); }

    bool AudioEngine::initialize(const AudioConfig &config, std::string *error)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        if (impl.engineReady)
        {
            // Safe to call twice: the device is already open, keep playing. Apply
            // the current volumes so a second call cannot leave stale gains.
            impl.applyGroupVolumes();
            impl.lastError.clear();
            if (error != nullptr) { error->clear(); }
            return true;
        }

        impl.config = config;
        impl.masterVolume.store(clampVolume(config.masterVolume), std::memory_order_relaxed);

        ma_engine_config engineConfig = ma_engine_config_init();
        engineConfig.sampleRate = config.sampleRate;
        engineConfig.channels = config.channels;
        ma_result result = ma_engine_init(&engineConfig, &impl.engine);

        if (result != MA_SUCCESS)
        {
            // Some (virtual / odd) devices reject the requested format. Retrying
            // with the device's native format is much better than going silent.
            ma_engine_config nativeConfig = ma_engine_config_init();
            result = ma_engine_init(&nativeConfig, &impl.engine);
        }
        if (result != MA_SUCCESS)
        {
            const std::string message = "AudioEngine::initialize: no playback device available (" +
                                        describeResult(result) + ")";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        // miniaudio silently falls back to its "Null" backend when no real device can
        // be opened (headless CI, containers, a machine with no audio server). That
        // backend mixes but produces no sound, so report the situation honestly
        // (ready() == false) instead of pretending audio works.
        const ma_device *playbackDevice = ma_engine_get_device(&impl.engine);
        if (playbackDevice == nullptr || playbackDevice->pContext == nullptr ||
            playbackDevice->pContext->backend == ma_backend_null)
        {
            ma_engine_uninit(&impl.engine);
            const std::string message =
                    "AudioEngine::initialize: no real playback device (miniaudio selected the Null backend)";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        ma_engine_set_volume(&impl.engine, impl.masterVolume.load(std::memory_order_relaxed));

        // Three independent mix buses: music, game SFX and story voice lines. Each
        // can be faded/boosted without touching the others.
        result = ma_sound_group_init(&impl.engine, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr,
                                     &impl.musicGroup);
        const bool musicGroupReady = result == MA_SUCCESS;
        if (musicGroupReady)
        {
            result = ma_sound_group_init(&impl.engine, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr,
                                         &impl.sfxGroup);
        }
        const bool sfxGroupReady = result == MA_SUCCESS;
        if (sfxGroupReady)
        {
            result = ma_sound_group_init(&impl.engine, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr,
                                         &impl.voiceGroup);
        }
        const bool voiceGroupReady = result == MA_SUCCESS;
        if (!voiceGroupReady)
        {
            if (sfxGroupReady) { ma_sound_group_uninit(&impl.sfxGroup); }
            if (musicGroupReady) { ma_sound_group_uninit(&impl.musicGroup); }
            const std::string message = "AudioEngine::initialize: cannot create mix buses (" +
                                        describeResult(result) + ")";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            ma_engine_uninit(&impl.engine);
            return false;
        }
        impl.groupsInitialized = true;
        impl.applyGroupVolumes();

        impl.engineReady = true;
        impl.ready.store(true, std::memory_order_relaxed);
        impl.lastError.clear();
        if (error != nullptr) { error->clear(); }
        return true;
    }

    void AudioEngine::shutdown()
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        if (impl.engineReady)
        {
            // Voices must be detached from the graph before the engine goes away.
            impl.releaseAllMusicVoices();
            for (SfxVoice &voice: impl.sfxVoices) { impl.releaseSfxVoice(voice); }
            if (impl.groupsInitialized)
            {
                ma_sound_group_uninit(&impl.voiceGroup);
                ma_sound_group_uninit(&impl.sfxGroup);
                ma_sound_group_uninit(&impl.musicGroup);
                impl.groupsInitialized = false;
            }
            ma_engine_uninit(&impl.engine);
            impl.engineReady = false;
        }

        // Loaded tracks/clips stay registered so a later initialize() can play them
        // again without re-reading the files.
        impl.musicPaused = false;
        impl.currentMusic.clear();
        impl.ready.store(false, std::memory_order_relaxed);
        impl.musicAudible.store(false, std::memory_order_relaxed);
    }

    bool AudioEngine::ready() const noexcept
    {
        return impl_ != nullptr && impl_->ready.load(std::memory_order_relaxed);
    }

    const std::string &AudioEngine::lastError() const noexcept { return impl_->lastError; }

    // ---------------------------------------------------------------------------
    // Music
    // ---------------------------------------------------------------------------

    bool AudioEngine::loadMusic(std::string_view id, const std::filesystem::path &file,
                                std::string *error)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        if (id.empty())
        {
            const std::string message = "AudioEngine::loadMusic: music id is empty";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        MusicTrack track;
        track.path = file;
        track.pathUtf8 = pathToUtf8(file);

        std::string decodeError;
        if (!probeMusicFile(track.pathUtf8, &track.duration, &decodeError))
        {
            const std::string message =
                    "AudioEngine::loadMusic: " + decodeError + " (file '" + pathForMessage(file) + "')";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        track.generation = impl.nextMusicGeneration++;
        impl.musicTracks[std::string(id)] = std::move(track);
        impl.lastError.clear();
        if (error != nullptr) { error->clear(); }
        return true;
    }

    void AudioEngine::unloadMusic(std::string_view id)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        const std::string key(id);
        for (MusicVoice &voice: impl.musicVoices)
        {
            if (voice.initialized && voice.id == key) { impl.releaseMusicVoice(voice); }
        }
        if (impl.currentMusic == key) { impl.currentMusic.clear(); }
        impl.musicTracks.erase(key);
        impl.updateMusicAudibleFlag();
    }

    bool AudioEngine::playMusic(std::string_view id, float fadeSeconds, bool loop)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        if (!impl.engineReady)
        {
            const std::string message = "AudioEngine::playMusic: no audio playback device";
            impl.setLastError(message);
            return false;
        }

        const std::string key(id);
        const auto found = impl.musicTracks.find(key);
        if (found == impl.musicTracks.end())
        {
            impl.setLastError("AudioEngine::playMusic: music '" + key + "' is not loaded");
            return false;
        }
        const MusicTrack &track = found->second;

        // Already the current track (same registered file)? Do not restart it: BGM
        // style switches will call playMusic() repeatedly for the same style. If the
        // player is paused, playing the current track resumes it instead.
        for (MusicVoice &voice: impl.musicVoices)
        {
            if (!voice.initialized || voice.fadingOut || voice.id != key) { continue; }
            if (voice.generation == track.generation && !ma_sound_at_end(&voice.sound))
            {
                if (impl.musicPaused) { impl.setMusicPaused(false); }
                impl.lastError.clear();
                return true;
            }
        }

        const float fade = (fadeSeconds > 0.0f) ? fadeSeconds : 0.0f;

        // Never stack more than two music streams: cut any outgoing tail first.
        for (MusicVoice &voice: impl.musicVoices)
        {
            if (voice.initialized && voice.fadingOut) { impl.releaseMusicVoice(voice); }
        }

        // Start the incoming stream at gain 0 before touching the current track, so
        // a failure leaves the existing music playing untouched.
        MusicVoice *incoming = impl.startMusicVoice(key, track, loop);
        if (incoming == nullptr)
        {
            return false; // startMusicVoice() set lastError
        }

        if (fade > 0.0f)
        {
            incoming->fadeIn = true;
            incoming->fadeDuration = fade;
            incoming->fadeRemaining = fade;
            for (MusicVoice &voice: impl.musicVoices)
            {
                if (voice.initialized && &voice != incoming) { impl.beginMusicFadeOut(voice, fade); }
            }
        } else
        {
            for (MusicVoice &voice: impl.musicVoices)
            {
                if (voice.initialized && &voice != incoming) { impl.releaseMusicVoice(voice); }
            }
            incoming->gain = 1.0f;
            ma_sound_set_volume(&incoming->sound, 1.0f);
        }

        impl.currentMusic = key;
        impl.musicPaused = false;
        impl.updateMusicAudibleFlag();
        impl.lastError.clear();
        return true;
    }

    void AudioEngine::stopMusic(float fadeSeconds)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (!impl.engineReady) { return; }

        // Stopping explicitly always lifts a pause, otherwise the fade could never
        // progress.
        impl.musicPaused = false;
        for (MusicVoice &voice: impl.musicVoices) { impl.beginMusicFadeOut(voice, fadeSeconds); }
        impl.currentMusic.clear();
        impl.updateMusicAudibleFlag();
    }

    void AudioEngine::pauseMusic(bool paused)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (impl.musicPaused == paused) { return; }
        impl.setMusicPaused(paused);
    }

    bool AudioEngine::musicPlaying() const noexcept
    {
        return impl_->ready.load(std::memory_order_relaxed) &&
               impl_->musicAudible.load(std::memory_order_relaxed);
    }

    std::string AudioEngine::currentMusic() const
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return impl_->currentMusic;
    }

    void AudioEngine::setMusicPosition(float seconds)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (!impl.engineReady) { return; }
        if (!(seconds >= 0.0f)) { seconds = 0.0f; }
        for (MusicVoice &voice: impl.musicVoices)
        {
            if (voice.initialized && !voice.fadingOut) { ma_sound_seek_to_second(&voice.sound, seconds); }
        }
    }

    float AudioEngine::musicDuration(std::string_view id) const
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        const auto found = impl_->musicTracks.find(std::string(id));
        return found != impl_->musicTracks.end() ? found->second.duration : 0.0f;
    }

    // ---------------------------------------------------------------------------
    // SFX / voice
    // ---------------------------------------------------------------------------

    bool AudioEngine::loadSfx(std::string_view id, const std::filesystem::path &file,
                              std::string *error)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;

        if (id.empty())
        {
            const std::string message = "AudioEngine::loadSfx: sound id is empty";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        const std::string key(id);
        // Voices currently reading the old clip must be retired before its PCM is
        // replaced, otherwise the mixer would read freed memory.
        for (SfxVoice &voice: impl.sfxVoices)
        {
            if (voice.id == key && (voice.soundInitialized || voice.bufferInitialized)) { impl.releaseSfxVoice(voice); }
        }

        ma_uint32 channels = impl.config.channels;
        ma_uint32 sampleRate = impl.config.sampleRate;
        if (impl.engineReady)
        {
            // Decoding at the live engine format avoids a resampler per voice.
            channels = ma_engine_get_channels(&impl.engine);
            sampleRate = ma_engine_get_sample_rate(&impl.engine);
        }

        SfxClip clip;
        std::string decodeError;
        if (!decodeSfxClip(pathToUtf8(file), channels, sampleRate, &clip, &decodeError))
        {
            const std::string message =
                    "AudioEngine::loadSfx: " + decodeError + " (file '" + pathForMessage(file) + "')";
            impl.setLastError(message);
            if (error != nullptr) { *error = message; }
            return false;
        }

        impl.sfxClips[key] = std::move(clip);
        impl.lastError.clear();
        if (error != nullptr) { error->clear(); }
        return true;
    }

    void AudioEngine::unloadSfx(std::string_view id)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        const std::string key(id);
        for (SfxVoice &voice: impl.sfxVoices)
        {
            if (voice.id == key && (voice.soundInitialized || voice.bufferInitialized)) { impl.releaseSfxVoice(voice); }
        }
        impl.sfxClips.erase(key);
    }

    void AudioEngine::playSfx(std::string_view id, float volume, float pitch)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (!impl.engineReady)
        {
            return; // Nothing can be heard; keep the API a harmless no-op.
        }

        const std::string key(id);
        const auto found = impl.sfxClips.find(key);
        if (found == impl.sfxClips.end())
        {
            impl.setLastError("AudioEngine::playSfx: sfx '" + key + "' is not loaded");
            return;
        }
        if (impl.startSfxVoice(key, found->second, clampVolume(volume), clampPitch(pitch), false) !=
            nullptr) { impl.lastError.clear(); }
    }

    void AudioEngine::playVoice(std::string_view id, float volume)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (!impl.engineReady) { return; }

        const std::string key(id);
        const auto found = impl.sfxClips.find(key);
        if (found == impl.sfxClips.end())
        {
            impl.setLastError("AudioEngine::playVoice: voice '" + key + "' is not loaded");
            return;
        }

        // Story dialogue must not talk over itself: retire the previous line first.
        for (SfxVoice &voice: impl.sfxVoices)
        {
            if (voice.voice && (voice.soundInitialized || voice.bufferInitialized)) { impl.releaseSfxVoice(voice); }
        }
        if (impl.startSfxVoice(key, found->second, clampVolume(volume), 1.0f, true) != nullptr)
        {
            impl.lastError.clear();
        }
    }

    // ---------------------------------------------------------------------------
    // Mixing
    // ---------------------------------------------------------------------------

    void AudioEngine::setMasterVolume(float volume)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        const float clamped = clampVolume(volume);
        impl.masterVolume.store(clamped, std::memory_order_relaxed);
        if (impl.engineReady) { ma_engine_set_volume(&impl.engine, clamped); }
    }

    void AudioEngine::setMusicVolume(float volume)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        const float clamped = clampVolume(volume);
        impl.musicVolume.store(clamped, std::memory_order_relaxed);
        if (impl.groupsInitialized) { ma_sound_group_set_volume(&impl.musicGroup, clamped); }
    }

    void AudioEngine::setSfxVolume(float volume)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        const float clamped = clampVolume(volume);
        impl.sfxVolume.store(clamped, std::memory_order_relaxed);
        if (impl.groupsInitialized) { ma_sound_group_set_volume(&impl.sfxGroup, clamped); }
    }

    void AudioEngine::setVoiceVolume(float volume)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        const float clamped = clampVolume(volume);
        impl.voiceVolume.store(clamped, std::memory_order_relaxed);
        if (impl.groupsInitialized) { ma_sound_group_set_volume(&impl.voiceGroup, clamped); }
    }

    float AudioEngine::masterVolume() const noexcept { return impl_->masterVolume.load(std::memory_order_relaxed); }

    float AudioEngine::musicVolume() const noexcept { return impl_->musicVolume.load(std::memory_order_relaxed); }

    void AudioEngine::update(double deltaSeconds)
    {
        double delta = deltaSeconds;
        if (!(delta > 0.0))
        {
            delta = 0.0; // also maps NaN to "no time passed"
        }
        // Clamp pathological frame times (debugger breakpoints, tab suspension) so a
        // multi-second fade cannot jump to its end in a single update step.
        delta = std::min(delta, 1.0);

        std::lock_guard<std::mutex> lock(impl_->mutex);
        Impl &impl = *impl_;
        if (!impl.engineReady) { return; }

        for (MusicVoice &voice: impl.musicVoices)
        {
            if (!voice.initialized) { continue; }
            if (voice.paused)
            {
                continue; // Fades freeze with the sound.
            }

            if (voice.fadingOut)
            {
                voice.fadeRemaining -= delta;
                if (voice.fadeRemaining <= 0.0)
                {
                    impl.releaseMusicVoice(voice);
                    continue;
                }
                const double progress =
                        voice.fadeDuration > 0.0
                            ? 1.0 - (voice.fadeRemaining / voice.fadeDuration)
                            : 1.0;
                // cos() fades old material out while the incoming voice fades in with
                // sin() below: constant perceived loudness, no dip.
                voice.gain =
                        voice.fadeStartGain * static_cast<float>(std::cos(progress * kHalfPi));
                ma_sound_set_volume(&voice.sound, voice.gain);
                if (ma_sound_at_end(&voice.sound)) { impl.releaseMusicVoice(voice); }
                continue;
            }

            if (voice.fadeIn)
            {
                if (voice.fadeRemaining > 0.0) { voice.fadeRemaining -= delta; }
                if (voice.fadeRemaining <= 0.0)
                {
                    voice.fadeIn = false;
                    voice.fadeRemaining = 0.0;
                    voice.gain = 1.0f;
                    ma_sound_set_volume(&voice.sound, 1.0f);
                } else
                {
                    const double progress =
                            voice.fadeDuration > 0.0
                                ? 1.0 - (voice.fadeRemaining / voice.fadeDuration)
                                : 1.0;
                    voice.gain = static_cast<float>(std::sin(progress * kHalfPi));
                    ma_sound_set_volume(&voice.sound, voice.gain);
                }
            }

            // Natural end of a non-looping track; looping voices never report it.
            if (!voice.looping && ma_sound_at_end(&voice.sound))
            {
                if (impl.currentMusic == voice.id) { impl.currentMusic.clear(); }
                impl.releaseMusicVoice(voice);
            }
        }

        // Reap finished one-shots. This is what keeps the pool available for the
        // next bullet/UI sound.
        for (SfxVoice &voice: impl.sfxVoices)
        {
            if (voice.soundInitialized && ma_sound_at_end(&voice.sound)) { impl.releaseSfxVoice(voice); }
        }

        impl.updateMusicAudibleFlag();
    }

#else // !defined(VSTG_ENGINE_WITH_AUDIO)

    // =============================================================================
    // No-audio fallback
    // =============================================================================
    //
    // VSTG_BUILD_AUDIO=OFF (or a platform without miniaudio): every method must
    // still link and behave as a harmless no-op. ready() is always false so callers
    // can detect the situation, and error strings explain why nothing plays.

    namespace
    {
        float clampVolumeNoBackend(float value)
        {
            if (!(value > 0.0f)) { return 0.0f; }
            return value > 1.0f ? 1.0f : value;
        }
    } // namespace

    struct AudioEngine::Impl
    {
        Impl() = default;

        std::string lastError{"Audio support was not compiled in (build with VSTG_BUILD_AUDIO=ON)"};
        AudioConfig config{};

        std::atomic<float> masterVolume{1.0f};
        std::atomic<float> musicVolume{1.0f};
        std::atomic<float> sfxVolume{1.0f};
        std::atomic<float> voiceVolume{1.0f};

        mutable std::mutex mutex;
    };

    AudioEngine::AudioEngine() : impl_(std::make_unique<Impl>()) {}

    AudioEngine::~AudioEngine() = default;

    bool AudioEngine::initialize(const AudioConfig &config, std::string *error)
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->config = config;
        impl_->masterVolume.store(clampVolumeNoBackend(config.masterVolume),
                                  std::memory_order_relaxed);
        if (error != nullptr) { *error = impl_->lastError; }
        return false;
    }

    void AudioEngine::shutdown() {}

    bool AudioEngine::ready() const noexcept { return false; }

    const std::string &AudioEngine::lastError() const noexcept { return impl_->lastError; }

    bool AudioEngine::loadMusic(std::string_view id, const std::filesystem::path &file,
                                std::string *error)
    {
        static_cast<void>(id);
        static_cast<void>(file);
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (error != nullptr) { *error = impl_->lastError; }
        return false;
    }

    void AudioEngine::unloadMusic(std::string_view id) { static_cast<void>(id); }

    bool AudioEngine::playMusic(std::string_view id, float fadeSeconds, bool loop)
    {
        static_cast<void>(id);
        static_cast<void>(fadeSeconds);
        static_cast<void>(loop);
        return false;
    }

    void AudioEngine::stopMusic(float fadeSeconds) { static_cast<void>(fadeSeconds); }

    void AudioEngine::pauseMusic(bool paused) { static_cast<void>(paused); }

    bool AudioEngine::musicPlaying() const noexcept { return false; }

    std::string AudioEngine::currentMusic() const { return std::string(); }

    void AudioEngine::setMusicPosition(float seconds) { static_cast<void>(seconds); }

    bool AudioEngine::loadSfx(std::string_view id, const std::filesystem::path &file,
                              std::string *error)
    {
        static_cast<void>(id);
        static_cast<void>(file);
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (error != nullptr) { *error = impl_->lastError; }
        return false;
    }

    void AudioEngine::unloadSfx(std::string_view id) { static_cast<void>(id); }

    void AudioEngine::playSfx(std::string_view id, float volume, float pitch)
    {
        static_cast<void>(id);
        static_cast<void>(volume);
        static_cast<void>(pitch);
    }

    void AudioEngine::playVoice(std::string_view id, float volume)
    {
        static_cast<void>(id);
        static_cast<void>(volume);
    }

    void AudioEngine::setMasterVolume(float volume)
    {
        impl_->masterVolume.store(clampVolumeNoBackend(volume), std::memory_order_relaxed);
    }

    void AudioEngine::setMusicVolume(float volume)
    {
        impl_->musicVolume.store(clampVolumeNoBackend(volume), std::memory_order_relaxed);
    }

    void AudioEngine::setSfxVolume(float volume)
    {
        impl_->sfxVolume.store(clampVolumeNoBackend(volume), std::memory_order_relaxed);
    }

    void AudioEngine::setVoiceVolume(float volume)
    {
        impl_->voiceVolume.store(clampVolumeNoBackend(volume), std::memory_order_relaxed);
    }

    float AudioEngine::masterVolume() const noexcept { return impl_->masterVolume.load(std::memory_order_relaxed); }

    float AudioEngine::musicVolume() const noexcept { return impl_->musicVolume.load(std::memory_order_relaxed); }

    void AudioEngine::update(double deltaSeconds) { static_cast<void>(deltaSeconds); }

    float AudioEngine::musicDuration(std::string_view id) const
    {
        static_cast<void>(id);
        return 0.0f;
    }

#endif // defined(VSTG_ENGINE_WITH_AUDIO)
} // namespace vstg::audio
