#include "modules/stage/StageModule.hpp"

#include <QAction>
#include <QJsonObject>
#include <QMainWindow>
#include <QKeySequence>
#include <QTimer>
#include <QUndoStack>
#include <QWidget>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "modules/stage/StageInspector.hpp"
#include "modules/stage/StagePreviewScene.hpp"
#include "modules/stage/StageSupport.hpp"
#include "modules/stage/StageTimeline.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::ContentDatabase;
        using vstg::data::DocumentType;
        using vstg::data::Stage;
        using vstg::data::StageEvent;
        using vstg::data::StageEventType;
    } // namespace

    // =============================================================================
    // Construction / lifecycle
    // =============================================================================

    StageModule::StageModule(QObject *parent) : EditorModule(parent)
    {
        undo_ = new QUndoStack(this);
        undo_->setUndoLimit(300);
    }

    StageModule::~StageModule() = default;

    void StageModule::initialize(EditorContext &ctx)
    {
        previewTimer_ = new QTimer(this);
        previewTimer_->setSingleShot(true);
        previewTimer_->setInterval(40);
        QObject::connect(previewTimer_, &QTimer::timeout, this, &StageModule::refreshPreviewNow);

        scene_ = std::make_unique<StagePreviewScene>(this);
        // Keep the dirty flag in sync with the real undo-stack position. QUndoStack
        // updates its index after the command runs, so doing this in applySnapshot()
        // would read the previous position.
        QObject::connect(undo_, &QUndoStack::indexChanged, this,
                         [this](int) { updateDirty(); });
        QObject::connect(undo_, &QUndoStack::cleanChanged, this,
                         [this](bool) { updateDirty(); });
        loadPreviewPrefs();
        createActions();

        if (ctx.i18n != nullptr)
        {
            QObject::connect(ctx.i18n, &LanguageManager::localeChanged, this,
                             [this](const QString &) { retranslate(); });
        }
        if (ctx.project != nullptr)
        {
            QObject::connect(ctx.project, &Project::contentChanged, this,
                             &StageModule::onProjectContentChanged);
        }
        if (ctx.canvas != nullptr)
        {
            // Per-frame tick (not the 0.5 s stats tick) so the playhead follows the
            // preview clock smoothly, video-player style.
            QObject::connect(ctx.canvas, &CanvasManager::playbackTick, this,
                             [this](int tick, double fraction)
                             {
                                 if (timeline_ != nullptr) { timeline_->setPlayhead(tick, fraction); }
                             });
        }
    }

    void StageModule::shutdown()
    {
        connectShellUndo(false);
        if (previewTimer_ != nullptr) { previewTimer_->stop(); }
    }

    void StageModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("stage.insertWave"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.insertWave"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+W")),
                                QStringLiteral("action.stage.insertWave.desc"));
        shortcuts->defineAction(QStringLiteral("stage.insertBoss"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.insertBoss"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+B")),
                                QStringLiteral("action.stage.insertBoss.desc"));
        shortcuts->defineAction(QStringLiteral("stage.deleteEvent"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.deleteEvent"), QStringList(),
                                QStringLiteral("action.stage.deleteEvent.desc"));
        shortcuts->defineAction(QStringLiteral("stage.jumpToEvent"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.jumpToEvent"),
                                QKeySequence(QStringLiteral("Ctrl+J")),
                                QStringLiteral("action.stage.jumpToEvent.desc"));
        shortcuts->defineAction(QStringLiteral("stage.playFromSelected"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.playFromSelected"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+Space")),
                                QStringLiteral("action.stage.playFromSelected.desc"));
        shortcuts->defineAction(QStringLiteral("stage.validateReferences"), QStringLiteral("tools"),
                                QStringLiteral("action.stage.validateReferences"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+Alt+V")),
                                QStringLiteral("action.stage.validateReferences.desc"));

        insertWaveAction_ = shortcuts->ensureAction(QStringLiteral("stage.insertWave"), this);
        insertBossAction_ = shortcuts->ensureAction(QStringLiteral("stage.insertBoss"), this);
        deleteEventAction_ = shortcuts->ensureAction(QStringLiteral("stage.deleteEvent"), this);
        jumpToEventAction_ = shortcuts->ensureAction(QStringLiteral("stage.jumpToEvent"), this);
        playFromSelectedAction_ =
                shortcuts->ensureAction(QStringLiteral("stage.playFromSelected"), this);
        validateAction_ = shortcuts->ensureAction(QStringLiteral("stage.validateReferences"), this);

        QObject::connect(insertWaveAction_, &QAction::triggered, this, &StageModule::insertWave);
        QObject::connect(insertBossAction_, &QAction::triggered, this, &StageModule::insertBoss);
        QObject::connect(deleteEventAction_, &QAction::triggered, this,
                         &StageModule::deleteSelectedEvent);
        QObject::connect(jumpToEventAction_, &QAction::triggered, this,
                         &StageModule::jumpToSelectedEvent);
        QObject::connect(playFromSelectedAction_, &QAction::triggered, this,
                         &StageModule::playFromSelectedEvent);
        QObject::connect(validateAction_, &QAction::triggered, this,
                         &StageModule::validateReferences);
    }

    QList<QAction *> StageModule::moduleActions()
    {
        return {
            insertWaveAction_, insertBossAction_, deleteEventAction_, jumpToEventAction_,
            playFromSelectedAction_, validateAction_
        };
    }

    void StageModule::connectShellUndo(bool connectActions)
    {
        if (connectActions)
        {
            if (undoConnection_) { QObject::disconnect(undoConnection_); }
            if (redoConnection_) { QObject::disconnect(redoConnection_); }
            if (context().shortcuts == nullptr) { return; }
            if (QAction *action = context().shortcuts->action(QStringLiteral("edit.undo"));
                action != nullptr)
            {
                undoConnection_ = QObject::connect(action, &QAction::triggered, this,
                                                   [this]() { undo_->undo(); });
            }
            if (QAction *action = context().shortcuts->action(QStringLiteral("edit.redo"));
                action != nullptr)
            {
                redoConnection_ = QObject::connect(action, &QAction::triggered, this,
                                                   [this]() { undo_->redo(); });
            }
        } else
        {
            QObject::disconnect(undoConnection_);
            QObject::disconnect(redoConnection_);
            undoConnection_ = QMetaObject::Connection();
            redoConnection_ = QMetaObject::Connection();
        }
    }

    void StageModule::onActivated()
    {
        ensureWidgets();
        connectShellUndo(true);
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
        schedulePreviewRefresh();
    }

    void StageModule::onDeactivated() { connectShellUndo(false); }

    void StageModule::onProjectOpened()
    {
        const ContentDatabase *db = content();
        if (db == nullptr)
        {
            resetDocument();
            return;
        }
        if (!hasDocument() && !db->stageIds().empty())
        {
            openDocument(DocumentType::Stage, stageditor::qs(db->stageIds().front()));
            return;
        }
        refreshDocumentUi();
    }

    void StageModule::onProjectClosed() { resetDocument(); }

    void StageModule::onProjectSaved()
    {
        undo_->setClean();
        updateDirty();
    }

    void StageModule::retranslate()
    {
        if (widgetsBuilt_)
        {
            inspector_->retranslate();
            timeline_->retranslate();
        }
        schedulePreviewRefresh();
    }

    // =============================================================================
    // Widgets
    // =============================================================================

    void StageModule::ensureWidgets()
    {
        if (widgetsBuilt_ || context().window == nullptr) { return; }
        inspector_ = new StageInspector(this, context().window);
        timeline_ = new StageTimelinePanel(this, context().theme, context().window);
        widgetsBuilt_ = true;
    }

    QWidget *StageModule::inspectorWidget()
    {
        ensureWidgets();
        return inspector_;
    }

    QWidget *StageModule::timelineWidget()
    {
        ensureWidgets();
        return timeline_;
    }

    PreviewScene *StageModule::previewScene() { return scene_.get(); }

    // =============================================================================
    // Document access
    // =============================================================================

    QList<DocumentType> StageModule::documentTypes() const { return {DocumentType::Stage}; }

    bool StageModule::hasDocument() const { return stage() != nullptr; }

    const ContentDatabase *StageModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    ContentDatabase *StageModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const Stage *StageModule::stage() const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findStage(currentId_.toStdString());
    }

    Stage *StageModule::mutableStage()
    {
        ContentDatabase *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findStage(currentId_.toStdString());
    }

    LanguageManager *StageModule::i18n() const { return context().i18n; }

    ThemeManager *StageModule::theme() const { return context().theme; }

    QString StageModule::localized(const vstg::data::LocalizedText &text) const
    {
        if (i18n() == nullptr) { return QString(); }
        return stageditor::qs(text.resolve(i18n()->locale().toStdString()));
    }

    int StageModule::tickRate() const
    {
        const ContentDatabase *db = content();
        if (db != nullptr && db->manifest().tickRate > 0) { return db->manifest().tickRate; }
        return 60;
    }

    int StageModule::canvasTick() const { return context().canvas != nullptr ? context().canvas->tick() : 0; }

    QSize StageModule::previewLogicalSize() const { return layoutCanvasSize(); }

    // =============================================================================
    // Game screen layout (GameConfig::layout)
    // =============================================================================

    const vstg::data::GameConfig *StageModule::gameConfig() const
    {
        const ContentDatabase *db = content();
        if (db == nullptr) { return nullptr; }
        // Entry point from the manifest first, then "default", then the first
        // authored config so a misconfigured manifest still shows the right canvas.
        const std::string &configured = db->manifest().gameConfig;
        if (!configured.empty())
        {
            if (const vstg::data::GameConfig *config = db->findGameConfig(configured)) { return config; }
        }
        if (const vstg::data::GameConfig *config = db->findGameConfig("default")) { return config; }
        if (!db->gameConfigIds().empty()) { return db->findGameConfig(db->gameConfigIds().front()); }
        return nullptr;
    }

    vstg::data::GameScreenLayout StageModule::currentLayout() const
    {
        if (const vstg::data::GameConfig *config = gameConfig()) { return config->layout; }
        return vstg::data::GameScreenLayout{};
    }

    vstg::data::ScreenLayoutMetrics StageModule::screenLayoutMetrics() const
    {
        return vstg::data::layoutMetrics(currentLayout());
    }

    QSize StageModule::layoutCanvasSize() const
    {
        const vstg::data::ScreenLayoutMetrics metrics = screenLayoutMetrics();
        const int width = metrics.canvasWidth > 0 ? metrics.canvasWidth : 960;
        const int height = metrics.canvasHeight > 0 ? metrics.canvasHeight : 720;
        return QSize(width, height);
    }

    QString StageModule::eventLabel(int eventIndex) const
    {
        const Stage *doc = stage();
        if (doc == nullptr || i18n() == nullptr || eventIndex < 0 ||
            eventIndex >= static_cast<int>(doc->events.size())) { return QString(); }
        const auto tr = [this](const char *key, const char *fallback)
        {
            return stageditor::tr(*i18n(), key, fallback);
        };
        const StageEvent &event = doc->events[static_cast<std::size_t>(eventIndex)];
        switch (event.type)
        {
            case StageEventType::Wave:
                return event.wave.pattern.empty()
                           ? tr("stage.event.emptyWave", "Wave")
                           : localizedPatternName(stageditor::qs(event.wave.pattern));
            case StageEventType::Boss:
            {
                const QString name = localized(event.boss.name);
                if (!name.isEmpty()) { return name; }
                return event.boss.characterId.empty()
                           ? tr("stage.event.boss", "Boss")
                           : localizedCharacterName(stageditor::qs(event.boss.characterId));
            }
            case StageEventType::Dialogue:
                return event.dialogue.empty()
                           ? tr("stage.event.emptyDialogue", "Dialogue")
                           : localizedDialogueName(stageditor::qs(event.dialogue));
            case StageEventType::Clear: return tr("stage.event.clear", "Stage clear");
            case StageEventType::Music:
                return event.music.empty()
                           ? tr("stage.event.emptyMusic", "Music")
                           : localizedAudioName(stageditor::qs(event.music));
            case StageEventType::Effect:
                return event.effect.empty()
                           ? tr("stage.event.emptyEffect", "Effect")
                           : stageditor::qs(event.effect);
            case StageEventType::SpellCard:
                return event.spellCard.empty()
                           ? tr("stage.event.emptySpellCard", "Spell card")
                           : localizedSpellCardName(stageditor::qs(event.spellCard));
            case StageEventType::Wait:
                return tr("stage.event.waitFor", "Wait %1 ticks").arg(event.duration);
        }
        return tr("stage.event.unknown", "Event");
    }

    QString StageModule::playerCharacterId() const
    {
        const ContentDatabase *db = content();
        if (db == nullptr) { return QString(); }
        for (const std::string &id: db->characterIds())
        {
            const vstg::data::Character *character = db->findCharacter(id);
            if (character != nullptr && character->role == vstg::data::CharacterRole::Player)
            {
                return stageditor::qs(id);
            }
        }
        return db->characterIds().empty() ? QString() : stageditor::qs(db->characterIds().front());
    }

    QString StageModule::currentDocumentName() const
    {
        const Stage *doc = stage();
        if (doc == nullptr) { return QString(); }
        const QString name = localized(doc->name);
        return name.isEmpty() ? stageditor::qs(doc->id) : name;
    }

    bool StageModule::hasUnsavedChanges() const { return dirty_; }

    bool StageModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::Stage) { return false; }
        ContentDatabase *db = mutableContent();
        if (db == nullptr) { return false; }
        Stage *doc = db->findStage(id.toStdString());
        if (doc == nullptr) { return false; }
        const bool sameDocument = currentId_ == id;
        currentId_ = id;
        if (!sameDocument) { selectedEvent_ = doc->events.empty() ? -1 : 0; } else if (
            selectedEvent_ >= static_cast<int>(doc->events.size()))
        {
            selectedEvent_ = doc->events.empty() ? -1 : static_cast<int>(doc->events.size()) - 1;
        }
        undo_->clear();
        undo_->setClean();
        updateDirty();
        refreshDocumentUi();
        emit documentReloaded();
        return true;
    }

    bool StageModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty()) { return true; }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::Stage, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        undo_->setClean();
        updateDirty();
        return true;
    }

    void StageModule::resetDocument()
    {
        currentId_.clear();
        selectedEvent_ = -1;
        dirty_ = false;
        issues_.clear();
        undo_->clear();
        undo_->setClean();
        if (scene_ != nullptr) { scene_->invalidate(); }
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
    }

    void StageModule::refreshDocumentUi()
    {
        computeIssues();
        ensureWidgets();
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
        notifyIssues();
        schedulePreviewRefresh();
    }

    void StageModule::refreshInspector() { if (widgetsBuilt_) { inspector_->rebuild(); } }

    void StageModule::selectEvent(int index)
    {
        const Stage *doc = stage();
        const int count = doc != nullptr ? static_cast<int>(doc->events.size()) : 0;
        if (index < -1 || index >= count) { index = -1; }
        selectedEvent_ = index;
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
        if (scene_ != nullptr) { scene_->setSelectedEvent(index); }
        notifyIssues();
    }

    void StageModule::seekCanvas(int tick)
    {
        const Stage *doc = stage();
        const int length = doc != nullptr ? std::max(1, doc->length) : 3600;
        tick = stageditor::vgstgClamp(tick, 0, length);
        if (widgetsBuilt_) { timeline_->setPlayhead(tick); }
        if (context().canvas != nullptr) { context().canvas->seekToTick(tick); }
    }

    void StageModule::setPreviewDifficulty(int difficulty)
    {
        previewDifficulty_ = stageditor::vgstgClamp(difficulty, 0, 3);
        savePreviewPrefs();
        schedulePreviewRefresh();
    }

    void StageModule::setPreviewSeed(int seed)
    {
        previewSeed_ = std::max(0, seed);
        savePreviewPrefs();
        schedulePreviewRefresh();
    }

    // =============================================================================
    // Editing / undo
    // =============================================================================

    void StageModule::editStage(const std::function < void(Stage &) > &mutator, bool structural)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr || !mutator) { return; }
        Stage before = *doc;
        mutator(*doc);
        // Re-fetch by id: structural edits inside the same document are safe, but
        // the contract forbids keeping pointers across edits.
        const Stage *after = stage();
        if (after == nullptr) { return; }
        pushSnapshot(before, *after);
        afterEdit(structural);
    }

    void StageModule::pushSnapshot(const Stage &before, const Stage &after)
    {
        suppressUndoApply_ = true;
        undo_->push(new stageditor::SnapshotCommand<Stage>(
            before, after, [this](const Stage &snapshot) { applySnapshot(snapshot); },
            &suppressUndoApply_));
        suppressUndoApply_ = false;
    }

    void StageModule::applySnapshot(const Stage &snapshot)
    {
        Stage *doc = mutableStage();
        if (doc == nullptr) { return; }
        *doc = snapshot;
        const int count = static_cast<int>(doc->events.size());
        if (count == 0) { selectedEvent_ = -1; } else if (selectedEvent_ < -1) { selectedEvent_ = -1; } else if (
            selectedEvent_ >= count) { selectedEvent_ = count - 1; }
        refreshDocumentUi();
    }

    void StageModule::afterEdit(bool structural)
    {
        updateDirty();
        computeIssues();
        if (structural)
        {
            refreshInspector();
            if (context().canvas != nullptr) { context().canvas->refreshProject(); }
        }
        if (widgetsBuilt_) { timeline_->rebuild(); }
        notifyIssues();
        schedulePreviewRefresh();
    }

    void StageModule::updateDirty()
    {
        const bool dirty = !undo_->isClean();
        const bool changed = dirty != dirty_;
        dirty_ = dirty;
        if (context().project != nullptr && context().project->isOpen() &&
            context().documents != nullptr && !currentId_.isEmpty())
        {
            context().documents->markDirty(DocumentType::Stage, currentId_, dirty_);
        }
        if (changed) { emit dirtyChanged(dirty_); }
    }

    void StageModule::schedulePreviewRefresh()
    {
        if (previewTimer_ == nullptr) { return; }
        previewTimer_->start();
    }

    void StageModule::refreshPreviewNow()
    {
        if (scene_ == nullptr) { return; }
        if (!hasDocument())
        {
            scene_->invalidate();
            return;
        }
        const int tick = canvasTick();
        scene_->setSelectedEvent(selectedEvent_);
        scene_->refresh();
        if (context().canvas == nullptr) { return; }
        // A layout edit (screen layout preset / custom geometry) changes the scene's
        // authored size. Re-attach so the renderer projection and the canvas
        // resolution follow; otherwise just keep the playhead where it was. This
        // compares against the *content* size: an explicitly simulated resolution
        // must not force a re-attach on every edit.
        const QSize logical = scene_->logicalSize();
        if (logical.isValid() && context().canvas->contentSize() != logical)
        {
            context().canvas->refreshProject();
        } else
        {
            context().canvas->seekToTick(tick);
        }
    }

    // =============================================================================
    // External content changes
    // =============================================================================

    void StageModule::onProjectContentChanged()
    {
        const ContentDatabase *db = content();
        if (db == nullptr)
        {
            resetDocument();
            return;
        }
        if (!hasDocument())
        {
            if (!db->stageIds().empty())
            {
                openDocument(DocumentType::Stage, stageditor::qs(db->stageIds().front()));
            } else { resetDocument(); }
            return;
        }
        computeIssues();
        refreshDocumentUi();
    }

    // =============================================================================
    // Preview preferences (editor settings, not document data)
    // =============================================================================

    void StageModule::loadPreviewPrefs()
    {
        if (context().settings == nullptr) { return; }
        const QJsonObject state = context().settings->moduleState(QStringLiteral("stage"));
        previewDifficulty_ =
                stageditor::vgstgClamp(state.value(QStringLiteral("previewDifficulty")).toInt(1), 0, 3);
        previewSeed_ = std::max(0, state.value(QStringLiteral("previewSeed")).toInt(12345));
    }

    void StageModule::savePreviewPrefs() const
    {
        if (context().settings == nullptr) { return; }
        QJsonObject state = context().settings->moduleState(QStringLiteral("stage"));
        state.insert(QStringLiteral("previewDifficulty"), previewDifficulty_);
        state.insert(QStringLiteral("previewSeed"), previewSeed_);
        context().settings->setModuleState(QStringLiteral("stage"), state);
    }

    // =============================================================================
    // Factory
    // =============================================================================

    std::unique_ptr<EditorModule> createStageModule() { return std::make_unique<StageModule>(); }
} // namespace vstg::designer
