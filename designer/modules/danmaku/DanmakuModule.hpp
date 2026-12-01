#pragma once

// =============================================================================
// DanmakuModule — the bullet-pattern (danmaku) editor.
//
// Edits one vstg::data::DanmakuPattern document at a time out of the project's
// ContentDatabase: the pattern header (localized name + loop flag), the emitter
// list (add / clone / remove / reorder) and every EmitterSpec field, including
// the schema-v2 references (shapeId / motionId / laserId / advancedId).
// The live preview uses vstg::preview::BulletPreview on the shared canvas and
// follows unsaved edits because the module edits the in-memory ContentDatabase
// directly and asks the scene to rebuild after every change.
//
// Editing contract (designer/MODULE_GUIDE.md): documents are re-fetched by id,
// every mutation goes through editPattern() (snapshot undo, dirty state, panel
// refresh), all visible strings are translated through context.i18n.
//
// Factory: createDanmakuModule().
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
    class DanmakuInspector;
    class DanmakuPreviewScene;
    class EmitterTimelinePanel;
    class LanguageManager;
    class ThemeManager;

    // One broken content reference in the current pattern.
    struct DanmakuReferenceIssue
    {
        int emitterIndex{-1};
        QString message;
    };

    class DanmakuModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit DanmakuModule(QObject *parent = nullptr);

        ~DanmakuModule() override;

        // ---- EditorModule ------------------------------------------------------
        [[nodiscard]] QString id() const override { return QStringLiteral("danmaku"); }
        [[nodiscard]] QString titleKey() const override { return QStringLiteral("module.danmaku.title"); }
        [[nodiscard]] QString iconText() const override { return QStringLiteral("DAN"); }
        [[nodiscard]] int order() const override { return 20; }

        void initialize(EditorContext &context) override;

        void shutdown() override;

        void retranslate() override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        QWidget *inspectorWidget() override;

        QWidget *timelineWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override { return QStringLiteral("module.danmaku.inspector"); }
        [[nodiscard]] QString timelineTitleKey() const override { return QStringLiteral("module.danmaku.timeline"); }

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

        // ---- document access (re-fetched by id) --------------------------------
        [[nodiscard]] bool hasDocument() const;

        [[nodiscard]] vstg::data::DanmakuPattern *mutablePattern();

        [[nodiscard]] const vstg::data::DanmakuPattern *pattern() const;

        [[nodiscard]] vstg::data::ContentDatabase *mutableContent();

        [[nodiscard]] const vstg::data::ContentDatabase *content() const;

        [[nodiscard]] QString patternId() const { return currentId_; }

        [[nodiscard]] LanguageManager *i18n() const;

        [[nodiscard]] ThemeManager *theme() const;

        [[nodiscard]] QString localized(const vstg::data::LocalizedText &text) const;

        [[nodiscard]] int emitterCount() const;

        [[nodiscard]] const vstg::data::EmitterSpec *emitter(int index) const;

        [[nodiscard]] int selectedEmitter() const { return selectedEmitter_; }

        [[nodiscard]] int tickRate() const;

        [[nodiscard]] int canvasTick() const;

        [[nodiscard]] int patternLengthTicks() const;

        [[nodiscard]] QSize previewLogicalSize() const;

        [[nodiscard]] const QList<DanmakuReferenceIssue> &issues() const { return issues_; }

        [[nodiscard]] bool emitterHasIssue(int emitterIndex) const;

        [[nodiscard]] QStringList emitterIssueMessages(int emitterIndex) const;

        [[nodiscard]] QString previewError() const;

        // ---- editing funnel ----------------------------------------------------
        void editPattern(
            const std::function<void(vstg::data::DanmakuPattern &)> &mutator, bool structural = false);

        void selectEmitter(int index);

        void seekCanvas(int tick);

        void refreshDocumentUi();

        void refreshInspector();

        // ---- commands ----------------------------------------------------------
        void addEmitter();

        void cloneSelectedEmitter();

        void deleteSelectedEmitter();

        void moveSelectedEmitterUp();

        void moveSelectedEmitterDown();

        void setEmitterStartTick(int emitterIndex, int tick);

        void togglePatternLoop(bool loop);

        // ---- helpers for the inspector ----------------------------------------
        [[nodiscard]] QStringList shapeIds() const;

        [[nodiscard]] QStringList motionIds() const;

        [[nodiscard]] QStringList laserIds() const;

        [[nodiscard]] QStringList advancedIds() const;

        [[nodiscard]] QStringList textureIds() const;

        [[nodiscard]] QString localizedShapeName(const QString &id) const;

        [[nodiscard]] QString localizedMotionName(const QString &id) const;

        [[nodiscard]] QString localizedLaserName(const QString &id) const;

        [[nodiscard]] QString localizedAdvancedName(const QString &id) const;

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

        void pushSnapshot(const vstg::data::DanmakuPattern &before,
                          const vstg::data::DanmakuPattern &after);

        void applySnapshot(const vstg::data::DanmakuPattern &snapshot);

        void updateDirty();

        void computeIssues();

        void schedulePreviewRefresh();

        void refreshPreviewNow();

        void reportStatus(const QString &message);

        void onProjectContentChanged();

        [[nodiscard]] vstg::data::EmitterSpec makeDefaultEmitter(int startTick) const;

        [[nodiscard]] std::string uniqueEmitterId(const vstg::data::DanmakuPattern &pattern,
                                                  const std::string &base) const;

        void insertEmitter(vstg::data::EmitterSpec emitter, int position);

        QString currentId_{};
        int selectedEmitter_{-1};
        bool dirty_{false};
        bool suppressUndoApply_{false};
        bool widgetsBuilt_{false};
        QUndoStack *undo_{nullptr};
        DanmakuInspector *inspector_{nullptr};
        EmitterTimelinePanel *timeline_{nullptr};
        std::unique_ptr<DanmakuPreviewScene> scene_{};
        QTimer *previewTimer_{nullptr};
        QMetaObject::Connection undoConnection_{};
        QMetaObject::Connection redoConnection_{};
        QList<DanmakuReferenceIssue> issues_{};
        QAction *addEmitterAction_{nullptr};
        QAction *cloneEmitterAction_{nullptr};
        QAction *deleteEmitterAction_{nullptr};
    };

    std::unique_ptr<EditorModule> createDanmakuModule();
} // namespace vstg::designer
