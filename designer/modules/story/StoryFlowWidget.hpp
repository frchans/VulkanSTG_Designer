#pragma once

// =============================================================================
// StoryFlowWidget — a compact story-graph / flow view.
//
// One row per scene: node count plus the jump / choice targets leaving the
// scene, so the author can follow branches without opening every node. Clicking
// a row navigates to that scene (the module selects it in the structure panel).
// =============================================================================

#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QListWidget;

namespace vstg::designer
{
    struct EditorContext;
    class Project;

    class StoryFlowWidget final : public QWidget
    {
        Q_OBJECT

    public:
        explicit StoryFlowWidget(EditorContext &context, QWidget *parent = nullptr);

        ~StoryFlowWidget() override;

        void setProject(Project *project);

        void setStory(const QString &storyId);

        void refresh();

        void retranslate();

        void selectScene(const QString &sceneId);

        signals:


        void sceneActivated(const QString &sceneId);

    private:
        [[nodiscard]] vstg::data::Story *story() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString storyId_{};
        QListWidget *list_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
