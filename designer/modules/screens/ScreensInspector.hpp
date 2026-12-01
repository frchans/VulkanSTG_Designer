#pragma once

// =============================================================================
// Screens inspector widgets.
//
//   ScreenListPanel       — every ScreenSpec grouped by ScreenKind, plus create
//                           (per kind), clone and delete.
//   ScreenPropertiesPanel — the screen-wide inspector: localized title, kind,
//                           background / music / ambience, splash flow fields
//                           (autoAdvanceTicks, nextScreen, skipAction, fades),
//                           drawGameWorld.
//
// Both panels edit the ContentDatabase through the Project and emit change
// signals; the module owns dirty tracking, preview refresh and canvas refresh.
// =============================================================================

#include <QList>
#include <QString>
#include <QWidget>

#include "vstg/data/Types.hpp"

class QComboBox;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace vstg::designer
{
    struct EditorContext;
    class LanguageManager;
    class Project;
    class PropertyGrid;

    // Localized label lists shared with the element panel.
    [[nodiscard]] QStringList screenKindLabels(LanguageManager &i18n);

    [[nodiscard]] QStringList uiElementKindLabels(LanguageManager &i18n);

    [[nodiscard]] QStringList uiActionLabels(LanguageManager &i18n);

    // English name of a screen kind, used for default content titles (never localized).
    [[nodiscard]] QString screenKindEnglishName(vstg::data::ScreenKind kind);

    // -----------------------------------------------------------------------------
    class ScreenListPanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit ScreenListPanel(EditorContext &context, QWidget *parent = nullptr);

        ~ScreenListPanel() override;

        void setProject(Project *project);

        void refresh();

        void retranslate();

        void selectScreen(const QString &id);

        [[nodiscard]] QString currentScreenId() const;

        signals:


        void screenActivated(const QString &id);

        void screensChanged();

    private:
        void rebuildTree();

        void createScreen();

        void cloneCurrentScreen();

        void deleteCurrentScreen();

        void showContextMenu(const QPoint &position);

        [[nodiscard]] Project *project() const;

        [[nodiscard]] QString selectedId() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QComboBox *newKind_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *cloneButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QTreeWidget *tree_{nullptr};
        QString currentId_{};
        bool updating_{false};
    };

    // -----------------------------------------------------------------------------
    class ScreenPropertiesPanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit ScreenPropertiesPanel(EditorContext &context, QWidget *parent = nullptr);

        ~ScreenPropertiesPanel() override;

        void setProject(Project *project);

        void setScreen(const QString &id);

        void refresh();

        void retranslate();

        signals:
        // A field changed (preview refresh + dirty flag; no structural reload).


        void edited();

        // The screen kind changed (the kind grouping must be rebuilt).
        void kindChanged();

    private:
        void rebuild();

        [[nodiscard]] vstg::data::ScreenSpec *screen() const;

        EditorContext *context_{nullptr};
        Project *project_{nullptr};
        QString screenId_{};
        PropertyGrid *grid_{nullptr};
    };
} // namespace vstg::designer
