#include "modules/danmaku/DanmakuModule.hpp"

#include <QAction>
#include <QKeySequence>
#include <QMainWindow>
#include <QTimer>
#include <QUndoStack>
#include <QWidget>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/canvas/CanvasManager.hpp"
#include "framework/documents/DocumentManager.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/shortcuts/ShortcutManager.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "modules/danmaku/DanmakuInspector.hpp"
#include "modules/danmaku/DanmakuPreviewScene.hpp"
#include "modules/danmaku/DanmakuSupport.hpp"
#include "modules/danmaku/EmitterTimeline.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::data::ContentDatabase;
        using vstg::data::DanmakuPattern;
        using vstg::data::DocumentType;
        using vstg::data::EmitterSpec;
        using vstg::data::EmitterType;

        [[nodiscard]] bool sameEmitterId(const std::vector<EmitterSpec> &emitters,
                                         const std::string &id)
        {
            for (const EmitterSpec &emitter: emitters) { if (emitter.id == id) { return true; } }
            return false;
        }
    } // namespace

    // =============================================================================
    // Construction / lifecycle
    // =============================================================================

    DanmakuModule::DanmakuModule(QObject *parent) : EditorModule(parent)
    {
        undo_ = new QUndoStack(this);
        undo_->setUndoLimit(300);
    }

    DanmakuModule::~DanmakuModule() = default;

    void DanmakuModule::initialize(EditorContext &ctx)
    {
        previewTimer_ = new QTimer(this);
        previewTimer_->setSingleShot(true);
        previewTimer_->setInterval(40);
        QObject::connect(previewTimer_, &QTimer::timeout, this, &DanmakuModule::refreshPreviewNow);

        scene_ = std::make_unique<DanmakuPreviewScene>(this);
        // Keep the dirty flag in sync with the real undo-stack position (the stack
        // updates its index after running a command).
        QObject::connect(undo_, &QUndoStack::indexChanged, this,
                         [this](int) { updateDirty(); });
        QObject::connect(undo_, &QUndoStack::cleanChanged, this,
                         [this](bool) { updateDirty(); });
        createActions();

        if (ctx.i18n != nullptr)
        {
            QObject::connect(ctx.i18n, &LanguageManager::localeChanged, this,
                             [this](const QString &) { retranslate(); });
        }
        if (ctx.project != nullptr)
        {
            QObject::connect(ctx.project, &Project::contentChanged, this,
                             &DanmakuModule::onProjectContentChanged);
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

    void DanmakuModule::shutdown()
    {
        connectShellUndo(false);
        if (previewTimer_ != nullptr) { previewTimer_->stop(); }
    }

    void DanmakuModule::createActions()
    {
        ShortcutManager *shortcuts = context().shortcuts;
        if (shortcuts == nullptr) { return; }
        shortcuts->defineAction(QStringLiteral("danmaku.addEmitter"), QStringLiteral("tools"),
                                QStringLiteral("action.danmaku.addEmitter"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+E")),
                                QStringLiteral("action.danmaku.addEmitter.desc"));
        shortcuts->defineAction(QStringLiteral("danmaku.cloneEmitter"), QStringLiteral("tools"),
                                QStringLiteral("action.danmaku.cloneEmitter"),
                                QKeySequence(QStringLiteral("Ctrl+Shift+C")),
                                QStringLiteral("action.danmaku.cloneEmitter.desc"));
        shortcuts->defineAction(QStringLiteral("danmaku.deleteEmitter"), QStringLiteral("tools"),
                                QStringLiteral("action.danmaku.deleteEmitter"), QStringList(),
                                QStringLiteral("action.danmaku.deleteEmitter.desc"));

        addEmitterAction_ = shortcuts->ensureAction(QStringLiteral("danmaku.addEmitter"), this);
        cloneEmitterAction_ = shortcuts->ensureAction(QStringLiteral("danmaku.cloneEmitter"), this);
        deleteEmitterAction_ = shortcuts->ensureAction(QStringLiteral("danmaku.deleteEmitter"), this);

        QObject::connect(addEmitterAction_, &QAction::triggered, this, &DanmakuModule::addEmitter);
        QObject::connect(cloneEmitterAction_, &QAction::triggered, this,
                         &DanmakuModule::cloneSelectedEmitter);
        QObject::connect(deleteEmitterAction_, &QAction::triggered, this,
                         &DanmakuModule::deleteSelectedEmitter);
    }

    QList<QAction *> DanmakuModule::moduleActions()
    {
        return {addEmitterAction_, cloneEmitterAction_, deleteEmitterAction_};
    }

    void DanmakuModule::connectShellUndo(bool connectActions)
    {
        if (connectActions)
        {
            QObject::disconnect(undoConnection_);
            QObject::disconnect(redoConnection_);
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

    void DanmakuModule::onActivated()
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

    void DanmakuModule::onDeactivated() { connectShellUndo(false); }

    void DanmakuModule::onProjectOpened()
    {
        const ContentDatabase *db = content();
        if (db == nullptr)
        {
            resetDocument();
            return;
        }
        if (!hasDocument() && !db->patternIds().empty())
        {
            openDocument(DocumentType::Pattern, danmakueditor::qs(db->patternIds().front()));
            return;
        }
        refreshDocumentUi();
    }

    void DanmakuModule::onProjectClosed() { resetDocument(); }

    void DanmakuModule::onProjectSaved()
    {
        undo_->setClean();
        updateDirty();
    }

    void DanmakuModule::retranslate()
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

    void DanmakuModule::ensureWidgets()
    {
        if (widgetsBuilt_ || context().window == nullptr) { return; }
        inspector_ = new DanmakuInspector(this, context().window);
        timeline_ = new EmitterTimelinePanel(this, context().theme, context().window);
        widgetsBuilt_ = true;
    }

    QWidget *DanmakuModule::inspectorWidget()
    {
        ensureWidgets();
        return inspector_;
    }

    QWidget *DanmakuModule::timelineWidget()
    {
        ensureWidgets();
        return timeline_;
    }

    PreviewScene *DanmakuModule::previewScene() { return scene_.get(); }

    // =============================================================================
    // Document access
    // =============================================================================

    QList<DocumentType> DanmakuModule::documentTypes() const { return {DocumentType::Pattern}; }

    bool DanmakuModule::hasDocument() const { return pattern() != nullptr; }

    const ContentDatabase *DanmakuModule::content() const
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    ContentDatabase *DanmakuModule::mutableContent()
    {
        if (context().project == nullptr || !context().project->isOpen()) { return nullptr; }
        return &context().project->content();
    }

    const DanmakuPattern *DanmakuModule::pattern() const
    {
        const ContentDatabase *db = content();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findPattern(currentId_.toStdString());
    }

    DanmakuPattern *DanmakuModule::mutablePattern()
    {
        ContentDatabase *db = mutableContent();
        if (db == nullptr || currentId_.isEmpty()) { return nullptr; }
        return db->findPattern(currentId_.toStdString());
    }

    LanguageManager *DanmakuModule::i18n() const { return context().i18n; }

    ThemeManager *DanmakuModule::theme() const { return context().theme; }

    QString DanmakuModule::localized(const vstg::data::LocalizedText &text) const
    {
        if (i18n() == nullptr) { return QString(); }
        return danmakueditor::qs(text.resolve(i18n()->locale().toStdString()));
    }

    int DanmakuModule::emitterCount() const
    {
        const DanmakuPattern *doc = pattern();
        return doc != nullptr ? static_cast<int>(doc->emitters.size()) : 0;
    }

    const EmitterSpec *DanmakuModule::emitter(int index) const
    {
        const DanmakuPattern *doc = pattern();
        if (doc == nullptr || index < 0 || index >= static_cast<int>(doc->emitters.size())) { return nullptr; }
        return &doc->emitters[static_cast<std::size_t>(index)];
    }

    int DanmakuModule::tickRate() const
    {
        const ContentDatabase *db = content();
        if (db != nullptr && db->manifest().tickRate > 0) { return db->manifest().tickRate; }
        return 60;
    }

    int DanmakuModule::canvasTick() const { return context().canvas != nullptr ? context().canvas->tick() : 0; }

    int DanmakuModule::patternLengthTicks() const
    {
        const DanmakuPattern *doc = pattern();
        if (doc == nullptr) { return 3600; }
        int longest = 0;
        for (const EmitterSpec &emitter: doc->emitters)
        {
            longest = std::max(longest, std::max(0, emitter.startTick) + std::max(1, emitter.duration));
        }
        if (longest <= 0) { longest = 300; }
        const int rate = std::max(1, tickRate());
        // Round up to whole seconds so the ruler labels stay pleasant.
        return ((longest + rate - 1) / rate) * rate;
    }

    QSize DanmakuModule::previewLogicalSize() const
    {
        const ContentDatabase *db = content();
        if (db != nullptr)
        {
            const vstg::data::GameManifest &manifest = db->manifest();
            QString configId = danmakueditor::qs(manifest.gameConfig);
            if (configId.isEmpty()) { configId = QStringLiteral("default"); }
            if (const vstg::data::GameConfig *config = db->findGameConfig(configId.toStdString());
                config != nullptr)
            {
                if (config->logicalWidth > 0 && config->logicalHeight > 0)
                {
                    return QSize(config->logicalWidth, config->logicalHeight);
                }
            }
            if (manifest.logicalWidth > 0 && manifest.logicalHeight > 0)
            {
                return QSize(manifest.logicalWidth, manifest.logicalHeight);
            }
        }
        return QSize(960, 720);
    }

    QString DanmakuModule::currentDocumentName() const
    {
        const DanmakuPattern *doc = pattern();
        if (doc == nullptr) { return QString(); }
        const QString name = localized(doc->name);
        return name.isEmpty() ? danmakueditor::qs(doc->id) : name;
    }

    bool DanmakuModule::hasUnsavedChanges() const { return dirty_; }

    bool DanmakuModule::openDocument(DocumentType type, const QString &id)
    {
        if (type != DocumentType::Pattern) { return false; }
        ContentDatabase *db = mutableContent();
        if (db == nullptr) { return false; }
        DanmakuPattern *doc = db->findPattern(id.toStdString());
        if (doc == nullptr) { return false; }
        const bool sameDocument = currentId_ == id;
        currentId_ = id;
        if (!sameDocument) { selectedEmitter_ = doc->emitters.empty() ? -1 : 0; } else if (
            selectedEmitter_ >= static_cast<int>(doc->emitters.size()))
        {
            selectedEmitter_ =
                    doc->emitters.empty() ? -1 : static_cast<int>(doc->emitters.size()) - 1;
        }
        undo_->clear();
        undo_->setClean();
        updateDirty();
        refreshDocumentUi();
        emit documentReloaded();
        return true;
    }

    bool DanmakuModule::saveCurrentDocument(QString *error)
    {
        if (context().project == nullptr || !context().project->isOpen() || currentId_.isEmpty()) { return true; }
        QString message;
        if (!context().project->saveContentDocument(DocumentType::Pattern, currentId_, &message))
        {
            if (error != nullptr) { *error = message; }
            return false;
        }
        undo_->setClean();
        updateDirty();
        return true;
    }

    void DanmakuModule::resetDocument()
    {
        currentId_.clear();
        selectedEmitter_ = -1;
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

    void DanmakuModule::refreshDocumentUi()
    {
        computeIssues();
        ensureWidgets();
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
        schedulePreviewRefresh();
    }

    void DanmakuModule::refreshInspector() { if (widgetsBuilt_) { inspector_->rebuild(); } }

    void DanmakuModule::selectEmitter(int index)
    {
        const int count = emitterCount();
        if (index < -1 || index >= count) { index = -1; }
        selectedEmitter_ = index;
        if (widgetsBuilt_)
        {
            inspector_->rebuild();
            timeline_->rebuild();
        }
    }

    void DanmakuModule::seekCanvas(int tick)
    {
        tick = danmakueditor::vgstgClamp(tick, 0, std::max(1, patternLengthTicks()));
        if (widgetsBuilt_) { timeline_->setPlayhead(tick); }
        if (context().canvas != nullptr) { context().canvas->seekToTick(tick); }
    }

    // =============================================================================
    // Editing / undo
    // =============================================================================

    void DanmakuModule::editPattern(

    const std::function<void(DanmakuPattern &)> &mutator,
    bool structural
    )
 {
    DanmakuPattern* doc = mutablePattern();
    if (doc == nullptr || !mutator) {
        return;
    }
    DanmakuPattern before = *doc;
    mutator(*doc);
    const DanmakuPattern* after = pattern();
    if (after == nullptr) {
        return;
    }
    pushSnapshot(before, *after);
    afterEdit(structural);
}

    void DanmakuModule::pushSnapshot(const DanmakuPattern &before, const DanmakuPattern &after)
    {
        suppressUndoApply_ = true;
        undo_->push(new danmakueditor::SnapshotCommand<DanmakuPattern>(
            before, after, [this](const DanmakuPattern &snapshot) { applySnapshot(snapshot); },
            &suppressUndoApply_));
        suppressUndoApply_ = false;
    }

    void DanmakuModule::applySnapshot(const DanmakuPattern &snapshot)
    {
        DanmakuPattern *doc = mutablePattern();
        if (doc == nullptr) { return; }
        *doc = snapshot;
        const int count = static_cast<int>(doc->emitters.size());
        if (count == 0) { selectedEmitter_ = -1; } else if (selectedEmitter_ < -1) { selectedEmitter_ = -1; } else if (
            selectedEmitter_ >= count) { selectedEmitter_ = count - 1; }
        refreshDocumentUi();
    }

    void DanmakuModule::afterEdit(bool structural)
    {
        updateDirty();
        computeIssues();
        if (structural)
        {
            refreshInspector();
            if (context().canvas != nullptr) { context().canvas->refreshProject(); }
        }
        if (widgetsBuilt_) { timeline_->rebuild(); }
        schedulePreviewRefresh();
    }

    void DanmakuModule::updateDirty()
    {
        const bool dirty = !undo_->isClean();
        const bool changed = dirty != dirty_;
        dirty_ = dirty;
        if (context().project != nullptr && context().project->isOpen() &&
            context().documents != nullptr && !currentId_.isEmpty())
        {
            context().documents->markDirty(DocumentType::Pattern, currentId_, dirty_);
        }
        if (changed) { emit dirtyChanged(dirty_); }
    }

    void DanmakuModule::schedulePreviewRefresh() { if (previewTimer_ != nullptr) { previewTimer_->start(); } }

    void DanmakuModule::refreshPreviewNow()
    {
        if (scene_ == nullptr) { return; }
        if (!hasDocument())
        {
            scene_->invalidate();
            return;
        }
        const int tick = canvasTick();
        scene_->refresh();
        if (context().canvas != nullptr) { context().canvas->seekToTick(tick); }
    }

    // =============================================================================
    // Emitter commands
    // =============================================================================

    EmitterSpec DanmakuModule::makeDefaultEmitter(int startTick) const
    {
        EmitterSpec emitter;
        const DanmakuPattern *doc = pattern();
        emitter.id = doc != nullptr ? uniqueEmitterId(*doc, "emitter") : std::string("emitter");
        emitter.type = EmitterType::Ring;
        emitter.startTick = std::max(0, startTick);
        emitter.duration = 120;
        emitter.interval = 8;
        emitter.count = 12;
        emitter.angle = 0.0f;
        emitter.spread = 360.0f;
        emitter.speed = 2.6f;
        emitter.spinPerWave = 6.0f;
        emitter.bullet.sprite = "bullet_orb_red";
        emitter.bullet.color = vstg::Color{1.0f, 0.35f, 0.35f, 1.0f};
        emitter.bullet.size = 12.0f;
        emitter.bullet.hitbox = 2.6f;
        emitter.bullet.grazeRadius = 10.0f;
        emitter.bullet.lifetime = 420;
        return emitter;
    }

    std::string DanmakuModule::uniqueEmitterId(const DanmakuPattern &doc,
                                               const std::string &base) const
    {
        const std::string stem = base.empty() ? std::string("emitter") : base;
        if (!sameEmitterId(doc.emitters, stem)) { return stem; }
        for (int index = 2; index < 1000; ++index)
        {
            const std::string candidate = stem + "_" + std::to_string(index);
            if (!sameEmitterId(doc.emitters, candidate)) { return candidate; }
        }
        return stem + "_copy";
    }

    void DanmakuModule::insertEmitter(EmitterSpec emitter, int position)
    {
        const DanmakuPattern *doc = pattern();
        if (doc == nullptr) { return; }
        const int count = static_cast<int>(doc->emitters.size());
        position = danmakueditor::vgstgClamp(position, 0, count);
        selectedEmitter_ = position;
        editPattern(
            [emitter = std::move(emitter), position](DanmakuPattern &patternDoc)
            {
                const auto at = patternDoc.emitters.begin() + position;
                patternDoc.emitters.insert(at, emitter);
            },
            true);
    }

    void DanmakuModule::addEmitter() { insertEmitter(makeDefaultEmitter(canvasTick()), emitterCount()); }

    void DanmakuModule::cloneSelectedEmitter()
    {
        const EmitterSpec *source = emitter(selectedEmitter_);
        const DanmakuPattern *doc = pattern();
        if (source == nullptr || doc == nullptr) { return; }
        EmitterSpec copy = *source;
        copy.id = uniqueEmitterId(*doc, source->id + "_copy");
        copy.startTick = std::max(0, source->startTick + 30);
        const int position = std::min(emitterCount(), selectedEmitter_ + 1);
        insertEmitter(std::move(copy), position);
    }

    void DanmakuModule::deleteSelectedEmitter()
    {
        const int index = selectedEmitter_;
        if (emitter(index) == nullptr) { return; }
        const int count = emitterCount();
        selectedEmitter_ = count <= 1 ? -1 : std::min(index, count - 2);
        editPattern(
            [index](DanmakuPattern &patternDoc)
            {
                if (index >= 0 && index < static_cast<int>(patternDoc.emitters.size()))
                {
                    patternDoc.emitters.erase(patternDoc.emitters.begin() + index);
                }
            },
            true);
    }

    void DanmakuModule::moveSelectedEmitterUp()
    {
        const int index = selectedEmitter_;
        if (index <= 0) { return; }
        selectedEmitter_ = index - 1;
        editPattern(
            [index](DanmakuPattern &patternDoc)
            {
                if (index < static_cast<int>(patternDoc.emitters.size()))
                {
                    std::swap(patternDoc.emitters[static_cast<std::size_t>(index)],
                              patternDoc.emitters[static_cast<std::size_t>(index - 1)]);
                }
            },
            false);
        refreshInspector();
    }

    void DanmakuModule::moveSelectedEmitterDown()
    {
        const int index = selectedEmitter_;
        const int count = emitterCount();
        if (index < 0 || index + 1 >= count) { return; }
        selectedEmitter_ = index + 1;
        editPattern(
            [index](DanmakuPattern &patternDoc)
            {
                if (index + 1 < static_cast<int>(patternDoc.emitters.size()))
                {
                    std::swap(patternDoc.emitters[static_cast<std::size_t>(index)],
                              patternDoc.emitters[static_cast<std::size_t>(index + 1)]);
                }
            },
            false);
        refreshInspector();
    }

    void DanmakuModule::setEmitterStartTick(int emitterIndex, int tick)
    {
        if (emitter(emitterIndex) == nullptr) { return; }
        tick = std::max(0, tick);
        editPattern(
            [emitterIndex, tick](DanmakuPattern &patternDoc)
            {
                if (emitterIndex >= 0 &&
                    emitterIndex < static_cast<int>(patternDoc.emitters.size()))
                {
                    patternDoc.emitters[static_cast<std::size_t>(emitterIndex)].startTick = tick;
                }
            },
            false);
    }

    void DanmakuModule::togglePatternLoop(bool loop)
    {
        editPattern([loop](DanmakuPattern &patternDoc) { patternDoc.loop = loop; });
    }

    // =============================================================================
    // External content changes
    // =============================================================================

    void DanmakuModule::onProjectContentChanged()
    {
        const ContentDatabase *db = content();
        if (db == nullptr)
        {
            resetDocument();
            return;
        }
        if (!hasDocument())
        {
            if (!db->patternIds().empty())
            {
                openDocument(DocumentType::Pattern, danmakueditor::qs(db->patternIds().front()));
            } else { resetDocument(); }
            return;
        }
        refreshDocumentUi();
    }

    // =============================================================================
    // Factory
    // =============================================================================

    std::unique_ptr<EditorModule> createDanmakuModule() { return std::make_unique<DanmakuModule>(); }
} // namespace vstg::designer
