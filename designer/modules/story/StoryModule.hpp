#pragma once

// =============================================================================
// StoryModule — "story" feature editor (order 40).
//
// Edits vstg::data::Story documents: scenes, nodes (line / choice / jump / end /
// ending / music / background / effect / wait), per-locale story text with
// speaker / portrait expression / side / font / voice / auto-advance, flags,
// choices and the ending list (localized title + description, condition, scene,
// ending screen, music, background, image, true ending, sort order).
//
// Docks
//   inspector   : story selector + scene list + node list
//   module panel: tabbed node inspector / endings editor
//   timeline    : story flow view (scenes, node counts, jump/choice targets)
//   preview     : StoryPreviewScene (engine StoryPreview, scene or ending mode)
// =============================================================================

#include <QList>
#include <QSet>
#include <QSize>
#include <QString>

#include <memory>

#include "framework/module/EditorModule.hpp"

class QAction;
class QTabWidget;
class QTimer;
class QWidget;

namespace vstg::designer
{
    class Project;
    class StoryEndingsEditor;
    class StoryFlowWidget;
    class StoryNodeInspector;
    class StoryPreviewScene;
    class StoryStructurePanel;

    [[nodiscard]] std::unique_ptr<EditorModule> createStoryModule();

    class StoryModule final : public EditorModule
    {
        Q_OBJECT

    public:
        explicit StoryModule(QObject *parent = nullptr);

        ~StoryModule() override;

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

        QWidget *timelineWidget() override;

        QWidget *extraPanelWidget() override;

        [[nodiscard]] QString inspectorTitleKey() const override;

        [[nodiscard]] QString timelineTitleKey() const override;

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

        void retranslateTabs();

        [[nodiscard]] bool ensureActiveForEdit();

        void refreshProjectState();

        void openStory(const QString &id);

        void activateScene(const QString &sceneId);

        void activateNode(int index);

        void syncPreviewToNode();

        void playFromStart();

        // Canvas direct manipulation.
        void onCanvasNodePicked(int nodeIndex, int choiceIndex);

        void onCanvasNodeDoubleClicked(int nodeIndex);

        void markDirty(bool structural);

        void scheduleRefresh();

        void clearCurrent();

        void applyLogicalSize();

        [[nodiscard]] QSize logicalSize() const;

        [[nodiscard]] QString preferredStoryId() const;

        void registerOpenDocument(const QString &id);

        void loadSettings();

        void saveSettings();

        void updateStatus(const QString &message);

        Project *project_{nullptr};
        QString storyId_{};
        QString sceneId_{};
        int nodeIndex_{-1};
        QSet<QString> dirtyIds_{};
        QList<QAction *> actions_{};

        StoryStructurePanel *structurePanel_{nullptr};
        StoryNodeInspector *nodeInspector_{nullptr};
        StoryEndingsEditor *endingsEditor_{nullptr};
        StoryFlowWidget *flowWidget_{nullptr};
        QTabWidget *extraTabs_{nullptr};
        std::unique_ptr<StoryPreviewScene> preview_;
        QTimer *refreshTimer_{nullptr};
        bool active_{false};
        bool initialized_{false};
        bool actionsDefined_{false};
    };
} // namespace vstg::designer
