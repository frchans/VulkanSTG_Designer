#pragma once

// =============================================================================
// StoryStructurePanel — the scene / node navigator of the Story module.
//
//   * story document selector (a project can carry several stories),
//   * scene list with add / duplicate / remove,
//   * node list for the current scene (speaker + first line) with add (any
//     StoryNodeKind), delete and reorder.
//
// User navigation is reported through sceneSelected()/nodeSelected(); document
// edits report structureChanged() so the module can mark dirty, refresh the
// preview and the flow view. The module actions call the public operations.
// =============================================================================

#include <QList>
#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QComboBox;
class QListWidget;
class QPushButton;

namespace vstg::designer
{
    struct EditorContext;
    class LanguageManager;
    class Project;

    // Localized labels for the nine StoryNodeKind values (shared with the inspector).
    [[nodiscard]] QStringList storyNodeKindLabels(LanguageManager &i18n);

    [[nodiscard]] QString storyNodeKindEnglishName(vstg::data::StoryNodeKind kind);

    class StoryStructurePanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit StoryStructurePanel(EditorContext &context, QWidget *parent = nullptr);

        ~StoryStructurePanel() override;

        void setProject(Project *project);

        void setStory(const QString &storyId);

        void refresh();

        void retranslate();

        void selectScene(const QString &sceneId);

        void selectNode(int index);

        [[nodiscard]] QString currentStoryId() const { return storyId_; }
        [[nodiscard]] QString currentSceneId() const { return sceneId_; }
        [[nodiscard]] int currentNodeIndex() const { return nodeIndex_; }

        // Scene / node operations (buttons + module actions).
        void addScene();

        void duplicateScene();

        void removeScene();

        void addNode(int kind);

        void addLine();

        void addChoice();

        void deleteNode();

        void moveNodeUp();

        void moveNodeDown();

        signals:


        void storyActivated(const QString &storyId);

        void sceneSelected(const QString &sceneId);

        void nodeSelected(int index);

        void structureChanged();

    private:
        [[nodiscard]] vstg::data::Story *story() const;

        [[nodiscard]] vstg::data::StoryScene *scene() const;

        void rebuildStoryCombo();

        void rebuildSceneList();

        void rebuildNodeList();

        void updateButtons();

        [[nodiscard]] QString uniqueSceneId() const;

        [[nodiscard]] int firstNodeIndex() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString storyId_{};
        QString sceneId_{};
        int nodeIndex_{-1};
        QComboBox *storyCombo_{nullptr};
        QListWidget *sceneList_{nullptr};
        QListWidget *nodeList_{nullptr};
        QComboBox *newNodeKind_{nullptr};
        QPushButton *addSceneButton_{nullptr};
        QPushButton *duplicateSceneButton_{nullptr};
        QPushButton *removeSceneButton_{nullptr};
        QPushButton *addNodeButton_{nullptr};
        QPushButton *deleteNodeButton_{nullptr};
        QPushButton *upButton_{nullptr};
        QPushButton *downButton_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
