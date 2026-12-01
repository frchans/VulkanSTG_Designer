#pragma once

// =============================================================================
// AudioModule — the Audio library editor (music / SFX / ambience / voice).
//
// Edits AudioAsset documents of the open project:
//   * grouped, searchable library tree + property inspector (AudioInspector),
//   * import (QFileDialog → Project::importAudio) that auto-creates one
//     AudioAsset per copied file, with the localized title seeded from the
//     file name and the content-relative path pointing at the imported file,
//   * audition through a private engine vstg::audio::AudioEngine: music and
//     ambience crossfade/loop on the music channel, SFX/voice play one-shot,
//     volume follows the GameConfig master/music/sfx/voice levels and the
//     per-asset volume. Without an audio device the module reports the error in
//     the status line instead of failing.
//   * a canvas preview card (AudioPreviewScene) over the project splash/title
//     background.
//
// Factory: createAudioModule() (wired into modules/BuiltinModules.cpp by the
// lead; this file does not touch it).
// =============================================================================

#include <QList>
#include <QObject>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"
#include "vstg/data/Types.hpp"

class QAction;

namespace vstg::designer
{
    class AudioAuditioner;
    class AudioInspector;
    class AudioPreviewScene;

    class AudioModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit AudioModule(QObject *parent = nullptr);

        ~AudioModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("audio"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.audio.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("AUD"); }
        [[nodiscard]] int order() const override { return 60; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override { return QStringLiteral("module.audio.inspector"); }

        [[nodiscard]] QList<QAction *> moduleActions() override;

        PreviewScene *previewScene() override;

        void onActivated() override;

        void onProjectOpened() override;

        void onProjectClosed() override;

        void onProjectSaved() override;

        [[nodiscard]] bool hasUnsavedChanges() const override;

        bool saveCurrentDocument(QString *error = nullptr) override;

        [[nodiscard]] QString currentDocumentName() const override;

    private:
        void createActions();

        void refreshActionTexts();

        void updateActionStates();

        void ensureWidgets();

        // ---- document state ----------------------------------------------------
        [[nodiscard]] vstg::data::ContentDatabase *mutableContent();

        [[nodiscard]] const vstg::data::ContentDatabase *content() const;

        [[nodiscard]] vstg::data::AudioAsset *currentAsset();

        [[nodiscard]] const vstg::data::AudioAsset *currentAsset() const;

        void registerDocument(const QString &id);

        void selectFirstDocument();

        void updatePreview();

        void onDocumentSelected(const QString &id);

        void onDocumentEdited(const QString &id);

        // ---- library commands --------------------------------------------------
        void createAsset();

        void importAssets();

        void deleteCurrent();

        // ---- audition ----------------------------------------------------------
        void playCurrent();

        void pausePlayback();

        void stopPlayback();

        void updatePlaybackUi();

        void shutdownAudio();

        void setPlaybackStatus(const QString &text);

        void setStatus(const QString &text);

        void showError(const QString &title, const QString &message);

        [[nodiscard]] QString translateKey(const char *key, const char *fallback) const;

        AudioInspector *inspector_{nullptr};
        std::unique_ptr<AudioPreviewScene> scene_{};
        std::unique_ptr<AudioAuditioner> auditioner_{};
        QAction *importAction_{nullptr};
        QAction *playAction_{nullptr};
        QAction *stopAction_{nullptr};
        QAction *deleteAction_{nullptr};
        QString currentId_{};
        bool currentDirty_{false};
    };

    std::unique_ptr<EditorModule> createAudioModule();
} // namespace vstg::designer
