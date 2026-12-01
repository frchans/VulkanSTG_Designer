#pragma once

// =============================================================================
// StoryNodeInspector — the story-text writing surface of the Story module.
//
// Shows the current scene (localized name, background, music) and the selected
// node with the full per-locale text editor plus speaker / expression / side /
// font / auto-advance / voice, node-kind specific fields (jump target, music /
// background change, effect, wait, ending) and the choice list editor with
// localized choice text and flags.
//
// All five shipped locales are authorable through tabbed LocalizedTextEditors.
// Edits mutate the Story document in place and emit edited() (value) or
// structureChanged() (node kind / choice list); the module owns dirty tracking
// and preview refresh.
// =============================================================================

#include <QList>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <functional>

#include "modules/screens/NarrativeWidgets.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    struct EditorContext;
    class Project;
    class PropertyGrid;

    class StoryNodeInspector final : public QWidget
    {
        Q_OBJECT

    public:
        explicit StoryNodeInspector(EditorContext &context, QWidget *parent = nullptr);

        ~StoryNodeInspector() override;

        void setProject(Project *project);

        void setStory(const QString &storyId);

        void setScene(const QString &sceneId);

        void setNode(int index);

        void refresh();

        void retranslate();

        // Canvas interaction: focus the active-locale story text editor, or the
        // editor of a specific choice row.
        void focusTextEditor();

        void focusChoice(int index);

        signals:


        void edited();

        void structureChanged();

    private:
        [[nodiscard]] vstg::data::Story *story() const;

        [[nodiscard]] vstg::data::StoryScene *scene() const;

        [[nodiscard]] vstg::data::StoryNode *node() const;

        void rebuild();

        void mutateNode(const std::function<void(vstg::data::StoryNode &)> &mutate);

        void mutateScene(const std::function<void(vstg::data::StoryScene &)> &mutate);

        void addChoice();

        void removeChoice(int index);

        void addSceneRefRow(PropertyGrid &grid);

        void addNodeRows(PropertyGrid &grid, vstg::data::StoryNode &node);

        QWidget *buildChoiceEditor(int index, vstg::data::StoryChoice &choice);

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString storyId_{};
        QString sceneId_{};
        int nodeIndex_{-1};
        PropertyGrid *grid_{nullptr};
        QPointer<LocalizedTextEditor> textEditor_;
        QList<QPointer<QWidget> > choiceEditors_;
        int choiceCount_{0};
        bool rebuilding_{false};
    };
} // namespace vstg::designer
