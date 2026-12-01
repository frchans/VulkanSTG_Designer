#pragma once

// =============================================================================
// ScreensModule — "screens" feature editor (order 30).
//
// Edits every vstg::data::ScreenSpec document: splash, title, main menu, stage
// select, HUD, pause, game over, story, ending and custom screens. Splash
// editing (autoAdvanceTicks / nextScreen / skipAction / fades) is part of this
// module; UI elements are edited in the element panel and drawn live by the
// engine preview inside the single central Canvas.
//
// Docks
//   inspector  : screen list grouped by kind + screen properties
//   module panel: UI element list + element inspector
//   preview    : ScreenPreviewScene (engine vstg::preview::ScreenPreview)
// =============================================================================

#include <QList>
#include <QMetaObject>
#include <QSet>
#include <QSize>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"
#include "vstg/data/Types.hpp"

class QAction;
class QSplitter;
class QTimer;
class QUndoStack;
class QWidget;

namespace vstg::designer
{
    class ScreenElementPanel;
    class ScreenListPanel;
    class ScreenPreviewScene;
    class ScreenPropertiesPanel;

    [[nodiscard]] std::unique_ptr<EditorModule> createScreensModule();

    class ScreensModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit ScreensModule(QObject *parent = nullptr);

        ~ScreensModule() override;

        // Identity
        [[nodiscard]] QString id() const override;

        [[nodiscard]] QString titleKey() const override;

        [[nodiscard]] QString iconText() const override;

        [[nodiscard]] int order() const override;

        [[nodiscard]] QList<vstg::data::DocumentType> documentTypes() const override;

        // Lifecycle
        void initialize(EditorContext &context) override;

        void retranslate() override;

        // Documents
        bool openDocument(vstg::data::DocumentType type, const QString &id) override;

        // Docks
        QWidget *inspectorWidget() override;

        QWidget *extraPanelWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override;

        [[nodiscard]] QString extraPanelTitleKey() const override;

        // Actions / preview
        QList<QAction *> moduleActions() override;

        PreviewScene *previewScene() override;

        // Activation / project
        void onActivated() override;

        void onDeactivated() override;

        void onProjectOpened() override;

        void onProjectClosed() override;

        // Dirty state
        [[nodiscard]] bool hasUnsavedChanges() const override;

        bool saveCurrentDocument(QString *error = nullptr) override;

        [[nodiscard]] QString currentDocumentName() const override;

    private:
        void ensureWidgets();

        void wireWidgets();

        void defineActions();

        [[nodiscard]] bool ensureActiveForEdit();

        void refreshProjectState();

        void openScreen(const QString &id);

        void clearCurrent();

        void markDirty(bool structural);

        void scheduleListLabelRefresh();

        void applyLogicalSize();

        // Canvas direct manipulation.
        void onCanvasElementPicked(int index);

        void onCanvasElementDoubleClicked(int index);

        void onCanvasElementDragCommitted(int index, const vstg::Rect &beforeRect);

        void bindUndoActions();

        void unbindUndoActions();

        void applyScreenSnapshot(const QString &id, const vstg::data::ScreenSpec &snapshot);

        void pushScreenSnapshot(const QString &text, const vstg::data::ScreenSpec &before,
                                const vstg::data::ScreenSpec &after);

        [[nodiscard]] vstg::data::ScreenSpec *currentScreenDoc();

        [[nodiscard]] QSize logicalSize() const;

        [[nodiscard]] QString preferredScreenId() const;

        void registerOpenDocument(const QString &id);

        void loadSettings();

        void saveSettings();

        void updateStatus(const QString &message);

        Project *project_{nullptr};
        QString currentId_{};
        QSet<QString> dirtyIds_{};
        QList<QAction *> actions_{};

        QSplitter *inspectorPage_{nullptr};
        ScreenListPanel *listPanel_{nullptr};
        ScreenPropertiesPanel *propertiesPanel_{nullptr};
        ScreenElementPanel *elementPanel_{nullptr};
        std::unique_ptr<ScreenPreviewScene> preview_;
        QTimer *labelRefreshTimer_{nullptr};
        QUndoStack *undoStack_{nullptr};
        QMetaObject::Connection undoConnection_{};
        QMetaObject::Connection redoConnection_{};
        bool active_{false};
        bool initialized_{false};
    };
} // namespace vstg::designer
