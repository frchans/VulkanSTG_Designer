#include "modules/audio/AudioAuditioner.hpp"

#include <QFileInfo>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "framework/module/EditorModule.hpp"
#include "framework/project/Project.hpp"
#include "modules/audio/AudioSupport.hpp"
#include "vstg/audio/AudioEngine.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::AudioAsset;
        using vstg::data::AudioCategory;
        using vstg::data::GameConfig;

        QString translateKey(const EditorContext &context, const char *key, const char *fallback)
        {
            const QString english = QString::fromUtf8(fallback);
            if (context.i18n == nullptr) { return english; }
            return context.i18n->translate(QString::fromUtf8(key), english);
        }
    } // namespace

    AudioAuditioner::AudioAuditioner(EditorContext &context, QObject *parent)
        : QObject(parent), context_(context)
    {
        timer_ = new QTimer(this);
        timer_->setTimerType(Qt::PreciseTimer);
        timer_->setInterval(16);
        QObject::connect(timer_, &QTimer::timeout, this, [this]() { updateClock(); });
    }

    AudioAuditioner::~AudioAuditioner() { shutdown(); }

    int AudioAuditioner::tickRate() const
    {
        if (context_.project == nullptr || !context_.project->isOpen()) { return 60; }
        return audioTickRate(&context_.project->content());
    }

    bool AudioAuditioner::deviceReady() const { return engine_ != nullptr && engine_->ready(); }

    bool AudioAuditioner::ensureDevice()
    {
        if (engine_ == nullptr) { engine_ = std::make_unique<vstg::audio::AudioEngine>(); }
        if (engine_->ready())
        {
            if (timer_ != nullptr && !timer_->isActive())
            {
                clock_.restart();
                timer_->start();
            }
            return true;
        }
        std::string error;
        if (!engine_->initialize(vstg::audio::AudioConfig{}, &error)) { return false; }
        applyConfigVolumes();
        if (timer_ != nullptr)
        {
            clock_.restart();
            timer_->start();
        }
        return true;
    }

    void AudioAuditioner::applyConfigVolumes()
    {
        if (engine_ == nullptr || !engine_->ready()) { return; }
        const GameConfig *config = nullptr;
        if (context_.project != nullptr && context_.project->isOpen())
        {
            const vstg::data::ContentDatabase &content = context_.project->content();
            const std::string configId = content.manifest().gameConfig;
            if (!configId.empty()) { config = content.findGameConfig(configId); }
            if (config == nullptr && !content.gameConfigIds().empty())
            {
                config = content.findGameConfig(content.gameConfigIds().front());
            }
        }
        if (config != nullptr)
        {
            master_ = std::clamp(config->masterVolume, 0.0f, 1.0f);
            music_ = std::clamp(config->musicVolume, 0.0f, 1.0f);
            sfx_ = std::clamp(config->sfxVolume, 0.0f, 1.0f);
            voice_ = std::clamp(config->voiceVolume, 0.0f, 1.0f);
        }
        engine_->setMasterVolume(master_);
        engine_->setMusicVolume(music_);
        engine_->setSfxVolume(sfx_);
        engine_->setVoiceVolume(voice_);
    }

    void AudioAuditioner::updateClock()
    {
        if (engine_ == nullptr || !engine_->ready())
        {
            stopTimer();
            return;
        }
        double delta = static_cast<double>(clock_.restart()) / 1000.0;
        if (delta < 0.0) { delta = 0.0; }
        engine_->update(std::min(delta, 0.25));
    }

    void AudioAuditioner::stopTimer() { if (timer_ != nullptr) { timer_->stop(); } }

    bool AudioAuditioner::play(const AudioAsset &asset, const QString &absoluteFile,
                               const QString &displayTitle, QString *status)
    {
        const auto setStatus = [status](const QString &text) { if (status != nullptr) { *status = text; } };
        if (asset.path.empty())
        {
            setStatus(translateKey(context_, "audio.status.noFile",
                                   "This audio asset has no file assigned — import or pick one first."));
            return false;
        }
        if (absoluteFile.isEmpty() || !QFileInfo::exists(absoluteFile))
        {
            setStatus(translateKey(context_, "audio.status.missingFile", "Audio file not found: %1")
                .arg(QString::fromStdString(asset.path)));
            return false;
        }
        if (!ensureDevice())
        {
            const QString detail = engine_ != nullptr
                                       ? QString::fromStdString(engine_->lastError())
                                       : QString();
            setStatus(translateKey(context_, "audio.status.noDevice",
                                   "Audio playback unavailable: %1")
                .arg(detail));
            return false;
        }
        applyConfigVolumes();

        const std::string key = asset.id;
        const std::filesystem::path file(absoluteFile.toStdString());
        const float assetVolume = std::clamp(asset.volume, 0.0f, 1.0f);
        const float fadeIn = tickRate() > 0
                                 ? std::max(0.0f, asset.fadeInTicks /
                                                  static_cast<float>(tickRate()))
                                 : 0.0f;
        std::string error;

        if (asset.category == AudioCategory::Music || asset.category == AudioCategory::Ambience)
        {
            if (!engine_->loadMusic(key, file, &error))
            {
                setStatus(translateKey(context_, "audio.status.loadFailed", "Could not load %1: %2")
                    .arg(QString::fromStdString(asset.path),
                         QString::fromStdString(error)));
                return false;
            }
            engine_->setMusicVolume(std::clamp(music_ * assetVolume, 0.0f, 1.0f));
            if (!engine_->playMusic(key, fadeIn, asset.loop))
            {
                setStatus(translateKey(context_, "audio.status.playFailed",
                                       "Could not start playback: %1")
                    .arg(QString::fromStdString(engine_->lastError())));
                return false;
            }
            playingId_ = QString::fromStdString(key);
            paused_ = false;
            setStatus(translateKey(context_, "audio.status.playingMusic", "Auditioning music: %1")
                .arg(displayTitle));
            return true;
        }

        if (!engine_->loadSfx(key, file, &error))
        {
            setStatus(translateKey(context_, "audio.status.loadFailed", "Could not load %1: %2")
                .arg(QString::fromStdString(asset.path), QString::fromStdString(error)));
            return false;
        }
        if (asset.category == AudioCategory::Voice)
        {
            engine_->setVoiceVolume(std::clamp(voice_ * assetVolume, 0.0f, 1.0f));
            engine_->playVoice(key, assetVolume);
            setStatus(translateKey(context_, "audio.status.playingVoice", "One-shot audition: %1")
                .arg(displayTitle));
        } else
        {
            engine_->setSfxVolume(std::clamp(sfx_ * assetVolume, 0.0f, 1.0f));
            engine_->playSfx(key, assetVolume);
            setStatus(translateKey(context_, "audio.status.playingSfx", "One-shot audition: %1")
                .arg(displayTitle));
        }
        return true;
    }

    void AudioAuditioner::pause(QString *status)
    {
        if (engine_ == nullptr || !engine_->ready())
        {
            if (status != nullptr)
            {
                *status = translateKey(context_, "audio.status.noDevice",
                                       "Audio playback unavailable.");
            }
            return;
        }
        if (playingId_.isEmpty())
        {
            if (status != nullptr)
            {
                *status = translateKey(context_, "audio.status.nothingPlaying",
                                       "Nothing is playing.");
            }
            return;
        }
        paused_ = !paused_;
        engine_->pauseMusic(paused_);
        if (status != nullptr)
        {
            *status = paused_
                          ? translateKey(context_, "audio.status.pausedMusic", "Paused: %1")
                          .arg(playingId_)
                          : translateKey(context_, "audio.status.resumedMusic", "Resumed: %1")
                          .arg(playingId_);
        }
    }

    void AudioAuditioner::stop(QString *status, int fadeOutTicks)
    {
        bool hadPlayback = !playingId_.isEmpty();
        if (engine_ != nullptr && engine_->ready())
        {
            float fadeSeconds = 0.0f;
            if (fadeOutTicks > 0 && tickRate() > 0)
            {
                fadeSeconds = static_cast<float>(fadeOutTicks) / static_cast<float>(tickRate());
            }
            engine_->stopMusic(fadeSeconds);
        }
        playingId_.clear();
        paused_ = false;
        if (status != nullptr && hadPlayback)
        {
            *status = translateKey(context_, "audio.status.stopped", "Playback stopped.");
        } else if (status != nullptr) { status->clear(); }
        (void) hadPlayback;
    }

    void AudioAuditioner::shutdown()
    {
        stopTimer();
        if (engine_ != nullptr)
        {
            engine_->stopMusic(0.0f);
            engine_->shutdown();
            engine_.reset();
        }
        playingId_.clear();
        paused_ = false;
    }

    int AudioAuditioner::probeDurationTicks(const QString &id, const QString &absoluteFile)
    {
        if (absoluteFile.isEmpty() || !ensureDevice()) { return 0; }
        std::string error;
        const std::string key = id.toStdString();
        if (!engine_->loadMusic(key, std::filesystem::path(absoluteFile.toStdString()), &error)) { return 0; }
        const float seconds = engine_->musicDuration(key);
        if (seconds <= 0.0f) { return 0; }
        return static_cast<int>(std::lround(static_cast<double>(seconds) * tickRate()));
    }
} // namespace vstg::designer
