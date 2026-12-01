#pragma once

// =============================================================================
// StoryEndingsEditor — the endings tab of the Story module.
//
// Endings are part of the Story document: localized title + description,
// condition expression, story scene to play, ending screen, music, background,
// image texture, true-ending flag and sort order. Selecting an ending drives
// the canvas preview into ending-card mode (StoryPreview::setEnding).
// =============================================================================

#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QListWidget;
class QPushButton;

namespace vstg::designer
{
    struct EditorContext;
    class Project;
    class PropertyGrid;

    class StoryEndingsEditor final : public QWidget
    {
        Q_OBJECT

    public:
        explicit StoryEndingsEditor(EditorContext &context, QWidget *parent = nullptr);

        ~StoryEndingsEditor() override;

        void setProject(Project *project);

        void setStory(const QString &storyId);

        void refresh();

        void retranslate();

        void setEnding(int index);

        [[nodiscard]] int currentIndex() const { return endingIndex_; }

        // Operations (buttons + module action).
        void addEnding();

        void removeEnding();

        void moveEndingUp();

        void moveEndingDown();

        signals:


        void edited();

        void structureChanged();

        void endingSelected(const QString &endingId);

    private:
        [[nodiscard]] vstg::data::Story *story() const;

        [[nodiscard]] vstg::data::EndingSpec *ending() const;

        void rebuildList();

        void rebuildGrid();

        void updateButtons();

        [[nodiscard]] QString uniqueEndingId() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString storyId_{};
        int endingIndex_{-1};
        QListWidget *list_{nullptr};
        PropertyGrid *grid_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *removeButton_{nullptr};
        QPushButton *upButton_{nullptr};
        QPushButton *downButton_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
