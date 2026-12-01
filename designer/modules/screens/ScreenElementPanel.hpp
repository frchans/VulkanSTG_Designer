#pragma once

// =============================================================================
// ScreenElementPanel — the UI-element editor of the Screens module.
//
// Top: the element list in authored (draw / z) order with add, duplicate,
// delete and reorder buttons plus alignment helpers. Below: the inspector for
// the selected UiElement (kind, localized text, texture, rect, rotation,
// colours, font, z order, visibility, UiAction + target, flag, bar values).
//
// The panel edits the ScreenSpec inside the ContentDatabase and emits
// edited()/structureChanged(); the module owns dirty tracking and canvas/preview
// refresh. Element operations are public so the module actions reuse them.
// =============================================================================

#include <QList>
#include <QSize>
#include <QString>
#include <QWidget>

#include <functional>

#include "vstg/data/Types.hpp"

class QLabel;
class QListWidget;
class QPushButton;

namespace vstg::designer
{
    struct EditorContext;
    class Project;
    class PropertyGrid;

    class ScreenElementPanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit ScreenElementPanel(EditorContext &context, QWidget *parent = nullptr);

        ~ScreenElementPanel() override;

        void setProject(Project *project);

        void setScreen(const QString &screenId);

        void setLogicalSize(const QSize &size);

        void refresh();

        void retranslate();

        void selectElement(int index);

        // Raises/focuses this panel (canvas double-click on an element).
        void focusInspector();

        [[nodiscard]] int currentIndex() const { return selected_; }
        [[nodiscard]] QString screenId() const { return screenId_; }

        // Operations shared by the buttons and the module actions.
        void addElement();

        void duplicateSelected();

        void deleteSelected();

        void moveSelectedUp();

        void moveSelectedDown();

        void centerSelectedHorizontally();

        void centerSelectedVertically();

        signals:


        void edited();

        void structureChanged();

        void elementSelected(int index);

    private:
        [[nodiscard]] vstg::data::ScreenSpec *screen() const;

        [[nodiscard]] vstg::data::UiElement *currentElement() const;

        void rebuildList();

        void rebuildGrid();

        void updateActionsEnabled();

        void updateCurrentItemText();

        void mutateElement(const std::function<void(vstg::data::UiElement &)> &mutate);

        void finishStructuralChange();

        [[nodiscard]] QString uniqueElementId() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString screenId_{};
        QSize logical_{960, 720};
        QListWidget *list_{nullptr};
        PropertyGrid *grid_{nullptr};
        QLabel *header_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *duplicateButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QPushButton *upButton_{nullptr};
        QPushButton *downButton_{nullptr};
        QPushButton *centerHButton_{nullptr};
        QPushButton *centerVButton_{nullptr};
        QWidget *barValueEdit_{nullptr};
        QWidget *barColorEdit_{nullptr};
        int selected_{-1};
        bool updating_{false};
    };
} // namespace vstg::designer
