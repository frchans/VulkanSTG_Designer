#include "modules/audio/AudioModule.hpp"

#include <QAction>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMainWindow>
#include <QMessageBox>
#include <QStandardPaths>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "modules/audio/AudioAuditioner.hpp"
#include "modules/audio/AudioInspector.hpp"
#include "modules/audio/AudioPreviewScene.hpp"
#include "modules/audio/AudioSupport.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::AudioAsset;
        using vstg::data::AudioCategory;
        using vstg::data::DocumentType;
        using vstg::data::GameConfig;

        // Content-file stem → document id. Mirrors the shell's id sanitizer so imported
        // assets get predictable ids ("bgm_boss" for "BGM Boss.ogg").
        QString sanitizeAudioId(const QString &text)
        {
            QString result;
            for (const QChar character: text)
            {
                if (character.isLetterOrNumber()) { result.append(character.toLower()); } else if (
                    character == QLatin1Char(' ') || character == QLatin1Char('-') ||
                    character == QLatin1Char('_')) { result.append(QLatin1Char('_')); }
            }
            while (result.contains(QStringLiteral("__"))) { result.replace(QStringLiteral("__"), QStringLiteral("_")); }
            while (result.startsWith(QLatin1Char('_')) || result.endsWith(QLatin1Char('_')))
            {
                if (result.startsWith(QLatin1Char('_'))) result.remove(0, 1);
                if (result.endsWith(QLatin1Char('_'))) result.chop(1);
            }
            if (result.isEmpty()) { return {}; }
            if (result.at(0).isDigit()) { result.prepend(QStringLiteral("audio_")); }
            return result;
        }
    } // namespace

    AudioModule::AudioModule(QObject *parent) : EditorModule(parent) {}

    AudioModule::~AudioModule() { shutdownAudio(); }

    // =============================================================================
    // Lifecycle
    // =============================================================================

    void AudioModule::initialize(EditorContext &ctx)
    {
        (void) ctx;
        auditioner_ = std::make_unique<AudioAuditioner>(context(), this);
        scene_ = std::make_unique<AudioPreviewScene>(context().i18n);
        createActions();

        if (ctx.i18n != nullptr)
        {
            QObject::connect(ctx.i18n, &LanguageManager::localeChanged, this,
                             [this](const QString &) { retranslate(); });
        }
        if (ctx.assets != nullptr)
        {
            QObject::connect(ctx.assets, &AssetDatabase::rebuilt, this, [this]()
            {
                if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
            });
        }
        if (ctx.shortcuts != nullptr)
        {
            QObject::connect(ctx.shortcuts, &ShortcutManager::shortcutsChanged, this,
                             [this]() { refreshActionTexts(); });
        }
        refreshActionTexts();
    }

    void AudioModule::shutdown() { shutdownAudio(); }

    void AudioModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("audio.import"), QStringLiteral("tools"),
                                QStringLiteral("action.audio.import"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+I")),
                                QStringLiteral("action.audio.import.desc"));
        shortcuts->defineAction(QStringLiteral("audio.play"), QStringLiteral("tools"),
                                QStringLiteral("action.audio.play"),
                                QKeySequence(QStringLiteral("Ctrl+Return")),
                                QStringLiteral("action.audio.play.desc"));
        shortcuts->defineAction(QStringLiteral("audio.stop"), QStringLiteral("tools"),
                                QStringLiteral("action.audio.stop"),
                                QKeySequence(QStringLiteral("Ctrl+.")),
                                QStringLiteral("action.audio.stop.desc"));
        shortcuts->defineAction(QStringLiteral("audio.delete"), QStringLiteral("tools"),
                                QStringLiteral("action.audio.delete"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+Delete")),
                                QStringLiteral("action.audio.delete.desc"));

        importAction_ = shortcuts->ensureAction(QStringLiteral("audio.import"), this);
        playAction_ = shortcuts->ensureAction(QStringLiteral("audio.play"), this);
        stopAction_ = shortcuts->ensureAction(QStringLiteral("audio.stop"), this);
        deleteAction_ = shortcuts->ensureAction(QStringLiteral("audio.delete"), this);
        if (importAction_ != nullptr)
        {
            QObject::connect(importAction_, &QAction::triggered, this, &AudioModule::importAssets);
        }
        if (playAction_ != nullptr)
        {
            QObject::connect(playAction_, &QAction::triggered, this, &AudioModule::playCurrent);
        }
        if (stopAction_ != nullptr)
        {
            QObject::connect(stopAction_, &QAction::triggered, this, &AudioModule::stopPlayback);
        }
        if (deleteAction_ != nullptr)
        {
            QObject::connect(deleteAction_, &QAction::triggered, this, &AudioModule::deleteCurrent);
        }
    }

    void AudioModule::refreshActionTexts()
    {
        if (context().i18n == nullptr) { return; }
        const auto apply = [this](QAction *action, const char *key, const char *fallback)
        {
            if (action == nullptr) { return; }
            const QString text = translateKey(key, fallback);
            action->setText(text);
            QString hint;
            if (context().shortcuts != nullptr) { hint = context().shortcuts->shortcutText(action->objectName()); }
            action->setToolTip(hint.isEmpty() ? text : QStringLiteral("%1 (%2)").arg(text, hint));
        };
        apply(importAction_, "audio.action.import", "Import Audio…");
        apply(playAction_, "audio.action.play", "Audition Audio");
        apply(stopAction_, "audio.action.stop", "Stop Audition");
        apply(deleteAction_, "audio.action.delete", "Delete Audio Asset");
    }

    void AudioModule::updateActionStates()
    {
        const bool projectOpen = context().project != nullptr && context().project->isOpen();
        const bool hasDocument = currentAsset() != nullptr;
        if (importAction_ != nullptr) importAction_->setEnabled(projectOpen);
        if (playAction_ != nullptr) playAction_->setEnabled(hasDocument);
        if (stopAction_ != nullptr) { stopAction_->setEnabled(auditioner_ != nullptr && auditioner_->playing()); }
        if (deleteAction_ != nullptr) deleteAction_->setEnabled(hasDocument);
    }

    void AudioModule::retranslate()
    {
        if (inspector_ != nullptr) { inspector_->retranslate(); }
        refreshActionTexts();
    }

    // =============================================================================
    // Widgets / module contract
    // =============================================================================

    void AudioModule::ensureWidgets()
    {
        if (inspector_ != nullptr || context().window == nullptr) { return; }
        inspector_ = new AudioInspector(context(), context().window);
        QObject::connect(inspector_, &AudioInspector::documentSelected, this,
                         &AudioModule::onDocumentSelected);
        QObject::connect(inspector_, &AudioInspector::documentEdited, this,
                         &AudioModule::onDocumentEdited);
        QObject::connect(inspector_, &AudioInspector::playRequested, this, &AudioModule::playCurrent);
        QObject::connect(inspector_, &AudioInspector::pauseRequested, this,
                         &AudioModule::pausePlayback);
        QObject::connect(inspector_, &AudioInspector::stopRequested, this, &AudioModule::stopPlayback);
        QObject::connect(inspector_, &AudioInspector::importRequested, this, &AudioModule::importAssets);
        QObject::connect(inspector_, &AudioInspector::createRequested, this, &AudioModule::createAsset);
        QObject::connect(inspector_, &AudioInspector::deleteRequested, this,
                         &AudioModule::deleteCurrent);
    }

    QWidget *AudioModule::inspectorWidget()
    {
        ensureWidgets();
        if (inspector_ != nullptr && currentId_.isEmpty()) { inspector_->refreshLibrary(); }
        return inspector_;
    }

    PreviewScene *AudioModule::previewScene() { return scene_.get(); }

    QList<QAction *> AudioModule::moduleActions() { return {importAction_, playAction_, stopAction_, deleteAction_}; }

    QList<DocumentType> AudioModule::documentTypes() const { return {DocumentType::Audio}; }

    void AudioModule::onActivated()
    {
        ensureWidgets();
        if (inspector_ != nullptr)
        {
            inspector_->refreshLibrary();
            inspector_->selectDocument(currentId_);
        }
        updatePreview();
        updateActionStates();
    }

    // =============================================================================
    // Document state
    // =============================================================================

    vstg::data::ContentDatabase *AudioModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const vstg::data::ContentDatabase *AudioModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    vstg::data::AudioAsset *AudioModule::currentAsset()
    {
        auto *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findAudio(currentId_.toStdString());
    }

    const vstg::data::AudioAsset *AudioModule::currentAsset() const
    {
        const auto *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findAudio(currentId_.toStdString());
    }

    void AudioModule::registerDocument(const QString &id)
    {
        if (context().documents == nullptr || id.isEmpty() || currentAsset() == nullptr) { return; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        const QString name = audioDisplayTitle(*currentAsset(), locale);
        context().documents->openDocument(DocumentType::Audio, id, name, this,
                                          [this](QString *error) { return saveCurrentDocument(error); });
        context().documents->setActive(DocumentType::Audio, id);
    }

    bool AudioModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::Audio) { return false; }
        if (mutableContent() == nullptr || mutableContent()->findAudio(id.toStdString()) == nullptr) { return false; }
        currentId_ = id;
        if (inspector_ != nullptr) { inspector_->selectDocument(id); }
        registerDocument(id);
        currentDirty_ = false;
        updatePreview();
        updateActionStates();
        return true;
    }

    void AudioModule::selectFirstDocument()
    {
        const auto *db = content();
        if (db == nullptr || db->audioIds().empty())
        {
            currentId_.clear();
            if (inspector_ != nullptr) { inspector_->selectDocument(QString()); }
            updatePreview();
            updateActionStates();
            return;
        }
        openDocument(DocumentType::Audio, QString::fromStdString(db->audioIds().front()));
    }

    bool AudioModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty()) { return true; }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::Audio, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        if (context().documents != nullptr) { context().documents->markDirty(DocumentType::Audio, currentId_, false); }
        currentDirty_ = false;
        updateActionStates();
        return true;
    }

    bool AudioModule::hasUnsavedChanges() const { return currentDirty_; }

    QString AudioModule::currentDocumentName() const
    {
        const AudioAsset *doc = currentAsset();
        if (doc == nullptr) { return {}; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        return audioDisplayTitle(*doc, locale);
    }

    void AudioModule::updatePreview()
    {
        if (scene_ == nullptr) { return; }
        const AudioAsset *doc = currentAsset();
        if (doc == nullptr)
        {
            scene_->clear();
            return;
        }
        const QString absolute =
                audioAbsolutePath(context().project, QString::fromStdString(doc->path));
        scene_->setAsset(*doc, absolute);
        updatePlaybackUi();
    }

    void AudioModule::onDocumentSelected(const QString &id)
    {
        if (id == currentId_) { return; }
        currentId_ = id;
        currentDirty_ = false;
        registerDocument(id);
        updatePreview();
        updateActionStates();
    }

    void AudioModule::onDocumentEdited(const QString &id)
    {
        if (id == currentId_) { currentDirty_ = true; }
        updatePreview();
        updateActionStates();
    }

    void AudioModule::onProjectOpened()
    {
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        if (currentAsset() == nullptr) { selectFirstDocument(); } else
        {
            if (inspector_ != nullptr) { inspector_->selectDocument(currentId_); }
            updatePreview();
        }
        updateActionStates();
    }

    void AudioModule::onProjectClosed()
    {
        stopPlayback();
        currentId_.clear();
        currentDirty_ = false;
        if (scene_ != nullptr) { scene_->clear(); }
        if (inspector_ != nullptr)
        {
            inspector_->refreshLibrary();
            inspector_->selectDocument(QString());
        }
        updateActionStates();
    }

    void AudioModule::onProjectSaved()
    {
        currentDirty_ = false;
        updateActionStates();
    }

    // =============================================================================
    // Library commands
    // =============================================================================

    void AudioModule::createAsset()
    {
        vstg::data::ContentDatabase *db = mutableContent();
        if (db == nullptr)
        {
            setStatus(translateKey("audio.status.noProject", "Open a project first."));
            return;
        }
        const QString id = context().assets != nullptr
                               ? context().assets->suggestNewId(DocumentType::Audio)
                               : QStringLiteral("audio_01");
        QString error;
        if (!context().project->createContentDocument(DocumentType::Audio, id, &error))
        {
            showError(translateKey("audio.error.create", "Could not create the audio asset"), error);
            return;
        }
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        openDocument(DocumentType::Audio, id);
        setStatus(translateKey("audio.status.created", "Created audio asset %1").arg(id));
    }

    void AudioModule::importAssets()
    {
        if (context().project == nullptr || !context().project->isOpen())
        {
            setStatus(translateKey("audio.status.noProject", "Open a project first."));
            return;
        }
        const AudioAsset *reference = currentAsset();
        const AudioCategory category = reference != nullptr ? reference->category : AudioCategory::Music;
        const QString startDirectory =
                context().project->rootPath().isEmpty()
                    ? QStandardPaths::writableLocation(QStandardPaths::MusicLocation)
                    : context().project->rootPath();
        const QStringList files = QFileDialog::getOpenFileNames(
            context().window, translateKey("audio.import.title", "Import audio files"), startDirectory,
            translateKey("audio.import.filter", "Audio files (*.wav *.mp3 *.ogg *.flac)"));
        if (files.isEmpty()) { return; }
        QStringList imported;
        QString error;
        if (!context().project->importAudio(files, category == AudioCategory::Music, &imported,
                                            &error))
        {
            showError(translateKey("audio.error.import", "Import failed"), error);
            return;
        }

        vstg::data::ContentDatabase *db = mutableContent();
        const QString directory = category == AudioCategory::Music
                                      ? QStringLiteral("audio/bgm/")
                                      : QStringLiteral("audio/sfx/");
        QString firstId;
        int created = 0;
        for (const QString &name: imported)
        {
            if (db == nullptr) { break; }
            QString base = sanitizeAudioId(QFileInfo(name).completeBaseName());
            if (base.isEmpty()) { base = QStringLiteral("audio_asset"); }
            QString id = base;
            for (int suffix = 2; db->findAudio(id.toStdString()) != nullptr; ++suffix)
            {
                id = QStringLiteral("%1_%2").arg(base).arg(suffix);
            }
            if (!context().project->createContentDocument(DocumentType::Audio, id, &error))
            {
                showError(translateKey("audio.error.create", "Could not create the audio asset"), error);
                continue;
            }
            AudioAsset *doc = db->findAudio(id.toStdString());
            if (doc == nullptr) { continue; }
            doc->title = vstg::data::LocalizedText(QFileInfo(name).completeBaseName().toStdString());
            doc->path = (directory + name).toStdString();
            doc->category = category;
            switch (category)
            {
                case AudioCategory::Music:
                    doc->loop = true;
                    doc->fadeInTicks = 60.0f;
                    doc->fadeOutTicks = 60.0f;
                    doc->styleTags = {"calm"};
                    break;
                case AudioCategory::Sfx:
                    doc->loop = false;
                    doc->fadeInTicks = 0.0f;
                    doc->fadeOutTicks = 0.0f;
                    doc->styleTags.clear();
                    break;
                case AudioCategory::Ambience:
                    doc->loop = true;
                    doc->fadeInTicks = 120.0f;
                    doc->fadeOutTicks = 120.0f;
                    doc->styleTags = {"ambient"};
                    break;
                case AudioCategory::Voice:
                    doc->loop = false;
                    doc->fadeInTicks = 0.0f;
                    doc->fadeOutTicks = 0.0f;
                    doc->styleTags.clear();
                    break;
            }
            doc->durationTicks =
                    auditioner_ != nullptr
                        ? auditioner_->probeDurationTicks(
                            id, audioAbsolutePath(context().project, QString::fromStdString(doc->path)))
                        : 0;
            // Persist the metadata immediately: an imported file without its asset
            // document would not survive a project reload.
            QString saveError;
            if (!context().project->saveContentDocument(DocumentType::Audio, id, &saveError))
            {
                showError(translateKey("audio.error.save", "Could not save the imported audio asset"), saveError);
            }
            ++created;
            if (firstId.isEmpty()) { firstId = id; }
        }
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        if (!firstId.isEmpty()) { openDocument(DocumentType::Audio, firstId); }
        setStatus(translateKey("audio.status.imported", "Imported %1 audio asset(s).").arg(created));
    }

    void AudioModule::deleteCurrent()
    {
        const AudioAsset *doc = currentAsset();
        if (doc == nullptr)
        {
            setStatus(translateKey("audio.status.noSelection", "Select an audio asset first."));
            return;
        }
        const QString id = currentId_;
        const QStringList usages = context().assets != nullptr
                                       ? context().assets->usagesOf(DocumentType::Audio, id)
                                       : QStringList();
        QString message = translateKey("audio.delete.confirm",
                                       "Delete the audio asset \"%1\"?\n\nThis removes %2 from the project.")
                .arg(id, QString::fromStdString(doc->path));
        if (!usages.isEmpty())
        {
            message += translateKey("audio.delete.used", "\n\nIt is still referenced by:\n%1")
                    .arg(usages.join(QLatin1Char('\n')));
        }
        if (QMessageBox::question(context().window, translateKey("audio.delete.title", "Delete audio asset"),
                                  message) != QMessageBox::Yes) { return; }
        stopPlayback();
        QString error;
        if (!context().project->deleteContentDocument(DocumentType::Audio, id, &error))
        {
            showError(translateKey("audio.error.delete", "Delete failed"), error);
            return;
        }
        if (context().documents != nullptr) { context().documents->closeDocument(DocumentType::Audio, id); }
        currentId_.clear();
        currentDirty_ = false;
        if (inspector_ != nullptr) { inspector_->refreshLibrary(); }
        selectFirstDocument();
        setStatus(translateKey("audio.status.deleted", "Deleted audio asset %1").arg(id));
    }

    // =============================================================================
    // Audition (delegated to AudioAuditioner, which owns the private AudioEngine)
    // =============================================================================

    void AudioModule::playCurrent()
    {
        const AudioAsset *doc = currentAsset();
        if (doc == nullptr)
        {
            setStatus(translateKey("audio.status.noSelection", "Select an audio asset first."));
            return;
        }
        if (auditioner_ == nullptr) { return; }
        const QString locale = context().i18n != nullptr
                                   ? context().i18n->locale()
                                   : QStringLiteral("en");
        const QString title = audioDisplayTitle(*doc, locale);
        const QString absolute =
                audioAbsolutePath(context().project, QString::fromStdString(doc->path));
        QString status;
        auditioner_->play(*doc, absolute, title, &status);
        setPlaybackStatus(status);
        updatePlaybackUi();
        updateActionStates();
    }

    void AudioModule::pausePlayback()
    {
        if (auditioner_ == nullptr) { return; }
        QString status;
        auditioner_->pause(&status);
        if (!status.isEmpty()) { setPlaybackStatus(status); }
        updatePlaybackUi();
        updateActionStates();
    }

    void AudioModule::stopPlayback()
    {
        if (auditioner_ == nullptr) { return; }
        int fadeOutTicks = 0;
        const AudioAsset *doc = currentAsset();
        if (doc != nullptr && currentId_ == auditioner_->playingId())
        {
            fadeOutTicks = static_cast<int>(std::lround(doc->fadeOutTicks));
        }
        QString status;
        auditioner_->stop(&status, fadeOutTicks);
        if (!status.isEmpty()) { setPlaybackStatus(status); }
        updatePlaybackUi();
        updateActionStates();
    }

    void AudioModule::updatePlaybackUi()
    {
        const bool anyPlaying = auditioner_ != nullptr && auditioner_->playing();
        const QString playingId = auditioner_ != nullptr ? auditioner_->playingId() : QString();
        const bool paused = auditioner_ != nullptr && auditioner_->paused();
        const bool selectedPlaying = anyPlaying && playingId == currentId_;
        if (scene_ != nullptr) { scene_->setPlaybackState(selectedPlaying, selectedPlaying && paused); }
        if (inspector_ != nullptr) { inspector_->setPlaying(selectedPlaying, selectedPlaying && paused); }
    }

    void AudioModule::shutdownAudio() { if (auditioner_ != nullptr) { auditioner_->shutdown(); } }

    void AudioModule::setPlaybackStatus(const QString &text)
    {
        if (inspector_ != nullptr) { inspector_->setPlaybackStatus(text); }
        setStatus(text);
    }

    // =============================================================================
    // Helpers
    // =============================================================================

    void AudioModule::setStatus(const QString &text) { if (context().status) { context().status(text); } }

    void AudioModule::showError(const QString &title, const QString &message)
    {
        if (context().error) { context().error(title, message); } else { setStatus(message); }
    }

    QString AudioModule::translateKey(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (context().i18n == nullptr) { return english; }
        return context().i18n->translate(QString::fromUtf8(key), english);
    }

    std::unique_ptr<EditorModule> createAudioModule() { return std::make_unique<AudioModule>(); }
} // namespace vstg::designer
