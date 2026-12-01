#pragma once

// =============================================================================
// StageModule — the Stage editor.
//
// Edits one vstg::data::Stage document at a time out of the project's
// ContentDatabase: stage properties, a multi-track event timeline and the
// per-event inspectors (wave / boss + phases / dialogue / spell card / music /
// effect / wait), with a live vstg::preview::StagePreview on the shared canvas.
//
// Editing contract (see designer/MODULE_GUIDE.md):
//   * documents are always re-fetched by id, never cached by pointer,
//   * every mutation runs through editStage(), which pushes a snapshot undo
//     command, updates dirty state and refreshes the timeline/preview,
//   * structural changes (events/phases added or removed) reload the preview
//     through CanvasManager::refreshProject(),
//   * all user visible strings use context.i18n->translate(key, englishFallback) and
//     retranslate() rebuilds the panels.
//
// Factory: createStageModule() (wired into modules/BuiltinModules.cpp by the
// lead; this file does not touch that).
// =============================================================================

#include <QList>
#include <QObject>
#include <QSize>
#include <QString>

#include <functional>
#include <memory>

#include "framework/module/EditorModule.hpp"
#include "vstg/data/Types.hpp"

class QAction;
class QTimer;
class QUndoStack;
class QWidget;

namespace vstg::designer
{
    class LanguageManager;
    class StageInspector;
    class StagePreviewScene;
    class StageTimelinePanel;
    class ThemeManager;

    // One invalid reference found in a stage document. `eventIndex < 0` means the
    // problem belongs to the stage header (background, music, story scene, ...).
    struct StageReferenceIssue
    {
        int eventIndex{-1};
        QString message;
    };

    class StageModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit StageModule(QObject *parent = nullptr);

        ~StageModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("stage"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.stage.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("STG"); }
        [[nodiscard]] int order() const override { return 10; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        QWidget *timelineWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override { return QStringLiteral("module.stage.inspector"); }
        [[nodiscard]] QString timelineTitleKey() const override { return QStringLiteral("module.stage.timeline"); }

        [[nodiscard]] QList<QAction *> moduleActions() override;

        PreviewScene *previewScene() override;

        void onActivated() override;

        void onDeactivated() override;

        void onProjectOpened() override;

        void onProjectClosed() override;

        void onProjectSaved() override;

        [[nodiscard]] bool hasUnsavedChanges() const override;

        bool saveCurrentDocument(QString *error = nullptr) override;

        [[nodiscard]] QString currentDocumentName() const override;

        // ---- document access (used by the inspector, timeline and preview) -----
        [[nodiscard]] bool hasDocument() const;

        [[nodiscard]] vstg::data::Stage *mutableStage();

        [[nodiscard]] const vstg::data::Stage *stage() const;

        [[nodiscard]] vstg::data::ContentDatabase *mutableContent();

        [[nodiscard]] const vstg::data::ContentDatabase *content() const;

        [[nodiscard]] QString stageId() const { return currentId_; }

        [[nodiscard]] LanguageManager *i18n() const;

        [[nodiscard]] ThemeManager *theme() const;

        [[nodiscard]] QString localized(const vstg::data::LocalizedText &text) const;

        [[nodiscard]] int selectedEvent() const { return selectedEvent_; }

        [[nodiscard]] int tickRate() const;

        [[nodiscard]] int canvasTick() const;

        [[nodiscard]] QSize previewLogicalSize() const;

        [[nodiscard]] QString playerCharacterId() const;

        [[nodiscard]] int previewDifficulty() const { return previewDifficulty_; }
        [[nodiscard]] int previewSeed() const { return previewSeed_; }

        // ---- game screen layout (GameConfig::layout) ---------------------------
        // The canvas logical size is the layout bounding box, not the raw playfield,
        // so the Stage preview matches the generated game (playfield + sidebar).
        [[nodiscard]] const vstg::data::GameConfig *gameConfig() const;

        [[nodiscard]] vstg::data::GameScreenLayout currentLayout() const;

        [[nodiscard]] vstg::data::ScreenLayoutMetrics screenLayoutMetrics() const;

        [[nodiscard]] QSize layoutCanvasSize() const;

        // Human readable label of a stage event (pattern id / boss name / ...) used
        // by the timeline and the canvas pointer hint.
        [[nodiscard]] QString eventLabel(int eventIndex) const;

        [[nodiscard]] const QList<StageReferenceIssue> &issues() const { return issues_; }

        [[nodiscard]] bool eventHasIssue(int eventIndex) const;

        [[nodiscard]] QStringList eventIssueMessages(int eventIndex) const;

        // ---- editing funnel ----------------------------------------------------
        // All document mutations must go through this so undo, dirty state, the
        // timeline labels, validation hints and the preview stay in sync.
        void editStage(const std::function<void(vstg::data::Stage &)> &mutator, bool structural = false);

        void selectEvent(int index);

        /** Moves the canvas playhead and the timeline marker (used by scrubbing). */
        void seekCanvas(int tick);

        void setPreviewDifficulty(int difficulty);

        void setPreviewSeed(int seed);

        // ---- commands (actions, timeline toolbar and context menus) ------------
        void insertEventOfType(vstg::data::StageEventType type);

        void insertWave();

        void insertBoss();

        void deleteSelectedEvent();

        void duplicateSelectedEvent();

        void moveEventToTick(int eventIndex, int newTick);

        void jumpToSelectedEvent();

        void playFromSelectedEvent();

        void validateReferences();

        /** Rebuilds inspector + timeline + preview from the current document. */
        void refreshDocumentUi();

        /** Rebuilds only the inspector (phase selection etc.). */
        void refreshInspector();

        // ---- canvas direct manipulation (PreviewScene pointer events) ---------
        // Canvas drag sequence: beginCanvasEventDrag() on an event marker press,
        // updateCanvasEventDrag() for every mouse move (in-place tick edit for live
        // feedback, no undo entry), then endCanvasEventDrag(commit=true) which
        // pushes exactly one undo snapshot and re-sorts the event list.
        void beginCanvasEventDrag(int eventIndex);

        /** @return the (possibly re-sorted) index of the dragged event, or -1. */
        int updateCanvasEventDrag(int newTick);

        void endCanvasEventDrag(bool commit);

        [[nodiscard]] bool canvasDragActive() const { return canvasDragActive_; }

        [[nodiscard]] int canvasDragTick() const;

        /** Double click on the canvas: move focus to the event inspector. */
        void focusInspector();

        // ---- helpers for the event editor --------------------------------------
        [[nodiscard]] QStringList patternIds() const;

        [[nodiscard]] QStringList dialogueIds() const;

        [[nodiscard]] QStringList spellCardIds() const;

        [[nodiscard]] QStringList audioIds(bool musicOnly) const;

        [[nodiscard]] QStringList characterIds() const;

        [[nodiscard]] QStringList textureIds() const;

        [[nodiscard]] QString localizedPatternName(const QString &id) const;

        [[nodiscard]] QString localizedDialogueName(const QString &id) const;

        [[nodiscard]] QString localizedSpellCardName(const QString &id) const;

        [[nodiscard]] QString localizedAudioName(const QString &id) const;

        [[nodiscard]] QString localizedCharacterName(const QString &id) const;

        [[nodiscard]] QString localizedBackgroundName(const QString &id) const;

        signals:


        void dirtyChanged(bool dirty);

        void documentReloaded();

    private:
        void ensureWidgets();

        void createActions();

        void connectShellUndo(bool connectActions);

        void chooseInitialDocument();

        void resetDocument();

        void afterEdit(bool structural);

        void pushSnapshot(const vstg::data::Stage &before, const vstg::data::Stage &after);

        void applySnapshot(const vstg::data::Stage &snapshot);

        void updateDirty();

        void computeIssues();

        void notifyIssues();

        void schedulePreviewRefresh();

        void refreshPreviewNow();

        void reportStatus(const QString &message);

        [[nodiscard]] vstg::data::StageEvent makeEvent(vstg::data::StageEventType type, int tick) const;

        void insertEvent(vstg::data::StageEvent event);

        void onProjectContentChanged();

        void loadPreviewPrefs();

        void savePreviewPrefs() const;

        QString currentId_{};
        int selectedEvent_{-1};
        int previewDifficulty_{1};
        int previewSeed_{12345};
        bool dirty_{false};
        bool suppressUndoApply_{false};
        bool widgetsBuilt_{false};
        bool rebuilding_{false};
        QUndoStack *undo_{nullptr};
        StageInspector *inspector_{nullptr};
        StageTimelinePanel *timeline_{nullptr};
        std::unique_ptr<StagePreviewScene> scene_{};
        QTimer *previewTimer_{nullptr};
        QMetaObject::Connection undoConnection_{};
        QMetaObject::Connection redoConnection_{};
        QList<StageReferenceIssue> issues_{};
        bool canvasDragActive_{false};
        bool canvasDragMoved_{false};
        int canvasDragIndex_{-1};
        int canvasDragOriginalIndex_{-1};
        int canvasDragOriginalTick_{0};
        vstg::data::Stage canvasDragBefore_{};
        QAction *insertWaveAction_{nullptr};
        QAction *insertBossAction_{nullptr};
        QAction *deleteEventAction_{nullptr};
        QAction *jumpToEventAction_{nullptr};
        QAction *playFromSelectedAction_{nullptr};
        QAction *validateAction_{nullptr};
    };

    std::unique_ptr<EditorModule> createStageModule();
} // namespace vstg::designer
