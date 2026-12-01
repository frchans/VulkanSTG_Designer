#pragma once

// =============================================================================
// AudioAuditioner — owns the Audio module's private engine audio device.
//
// The module keeps a dedicated vstg::audio::AudioEngine so auditions never
// disturb the game runtime or another editor:
//   * the device is opened lazily on the first audition (missing device or a
//     failed initialization is reported, never fatal),
//   * a 60 Hz QTimer pumps AudioEngine::update(dt) so crossfades advance,
//   * music/ambience play on the music channel (crossfade, loop, pause),
//     SFX/voice are one-shot,
//   * volumes follow the project GameConfig master/music/sfx/voice levels times
//     the asset volume,
//   * shutdown() (module shutdown/destructor) stops playback and closes the device.
//
// The class carries no UI: every command returns a user-facing status string.
// =============================================================================

#include <QElapsedTimer>
#include <QObject>
#include <QString>

#include <memory>

#include "vstg/data/Types.hpp"

class QTimer;

namespace vstg::audio
{
    class AudioEngine;
}

namespace vstg::designer
{
    struct EditorContext;

    class AudioAuditioner : public QObject
    {
    public:
        explicit AudioAuditioner(EditorContext &context, QObject *parent = nullptr);

        ~AudioAuditioner() override;

        // Starts auditioning `asset`. Returns true when playback started; on failure
        // returns false and fills `status` with a message for the status line.
        bool play(const vstg::data::AudioAsset &asset, const QString &absoluteFile,
                  const QString &displayTitle, QString *status);

        // Toggles pause for the currently playing music/ambience track.
        void pause(QString *status);

        // Stops the music channel (respects the asset fadeOutTicks of the playing
        // document when `fadeOutTicks` is given) and clears the playback state.
        void stop(QString *status, int fadeOutTicks = 0);

        void shutdown();

        [[nodiscard]] bool playing() const { return !playingId_.isEmpty(); }
        [[nodiscard]] bool paused() const { return paused_; }
        [[nodiscard]] QString playingId() const { return playingId_; }

        [[nodiscard]] bool deviceReady() const;

        // Decodes the file and returns its duration in ticks (0 when unknown). Used
        // when importing audio so the asset metadata is complete right away.
        [[nodiscard]] int probeDurationTicks(const QString &id, const QString &absoluteFile);

    private:
        bool ensureDevice();

        void applyConfigVolumes();

        void updateClock();

        void stopTimer();

        [[nodiscard]] int tickRate() const;

        EditorContext &context_;
        std::unique_ptr<vstg::audio::AudioEngine> engine_{};
        QTimer *timer_{nullptr};
        QElapsedTimer clock_{};
        QString playingId_{};
        bool paused_{false};
        float master_{0.9f};
        float music_{0.8f};
        float sfx_{0.9f};
        float voice_{1.0f};
    };
} // namespace vstg::designer
