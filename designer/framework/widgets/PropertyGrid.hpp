#pragma once

// =============================================================================
// PropertyGrid — reusable label/editor form used by every inspector panel.
//
// A scrollable QFormLayout wrapper with one method per row type. Typical use:
//
//     auto* grid = new PropertyGrid(parent);
//     grid->addSection(tr("Transform"));
//     grid->addDoubleSpinBox(tr("X"), x, -4096.0, 4096.0, 2,
//                            [this](double value) { setX(value); });
//     grid->addColor(tr("Tint"), tint, [this](const QColor& c) { setTint(c); });
//     grid->addStretch();
//
// Behaviour guarantees:
//   * row widgets are created with the grid as parent and deleted by clear();
//   * rows are filled *before* the change callback is connected, so building a
//     grid never fires callbacks;
//   * empty labels produce a full-width row (the editor spans both columns);
//   * property names come from the caller, so they can be translated.
//
// clear() detaches rows and schedules their deletion, which makes it safe to
// rebuild the grid from inside one of its own change callbacks.
// =============================================================================

#include <QColor>
#include <QFormLayout>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>

#include "framework/widgets/ColorButton.hpp"
#include "framework/widgets/Vector2Edit.hpp"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QVBoxLayout;

namespace vstg::designer
{
    class PropertyGrid : public QWidget
    {
        Q_OBJECT

    public:
        explicit PropertyGrid(QWidget *parent = nullptr);

        ~PropertyGrid() override;

        // Destroys every row (including section headers). The enable predicate set
        // with setEnabledIf() stays installed.
        void clear();

        // The form layout hosting the rows, for advanced/unsupported editors.
        [[nodiscard]] QFormLayout *form() const { return form_; }
        [[nodiscard]] QWidget *contentWidget() const { return content_; }
        [[nodiscard]] QScrollArea *scrollArea() const { return scroll_; }

        // ---- Rows --------------------------------------------------------------
        // Section separator: bold caption spanning the full width.
        QLabel *addSection(const QString &title);

        // Read-only value row (selectable text).
        QLabel *addLabelRow(const QString &label, const QString &text);

        QLineEdit *addLineEdit(const QString &label, const QString &value,
                               std::function<void(const QString &)> onChange);

        QSpinBox *addSpinBox(const QString &label, int value, int minimum, int maximum,
                             std::function<void(int)> onChange, const QString &suffix = QString());

        QDoubleSpinBox *addDoubleSpinBox(const QString &label, double value, double minimum,
                                         double maximum, int decimals,
                                         std::function<void(double)> onChange,
                                         const QString &suffix = QString());

        QCheckBox *addCheckBox(const QString &label, bool value,
                               std::function<void(bool)> onChange);

        QComboBox *addComboBox(const QString &label, const QStringList &items, int current,
                               std::function<void(int)> onChange);

        ColorButton *addColor(const QString &label, const QColor &value,
                              std::function<void(const QColor &)> onChange);

        Vector2Edit *addVector2(const QString &label, const QPointF &value, double minimum,
                                double maximum, std::function<void(const QPointF &)> onChange);

        QPushButton *addButtonRow(const QString &label, const QString &text,
                                  std::function<void()> onClick);

        // Adds an arbitrary widget as the field of a new row. The grid takes
        // ownership (the widget is reparented to the grid content).
        QWidget *addWidgetRow(const QString &label, QWidget *widget);

        // Expands to consume the remaining vertical space; call it once, last.
        void addStretch();

        // ---- Conditional enabling ---------------------------------------------
        // Installs a predicate evaluated by refreshEnables(): when it returns false
        // every row is disabled (typical: "nothing selected"). Pass {} to remove it.
        void setEnabledIf(std::function<bool()> predicate);

        // Re-evaluates the predicate. Call after the underlying selection changed.
        void refreshEnables();

        // Focused row helpers: disable or hide the row that contains editor.
        void setRowEnabled(QWidget *editor, bool enabled);

        void setRowVisible(QWidget *editor, bool visible);

    private:
        struct Row
        {
            QWidget *label{nullptr};
            QWidget *field{nullptr};
        };

        QWidget *appendRow(const QString &label, QWidget *field);

        QScrollArea *scroll_{nullptr};
        QWidget *content_{nullptr};
        QVBoxLayout *contentLayout_{nullptr};
        QFormLayout *form_{nullptr};
        QList<Row> rows_;
        QHash<QWidget *, QLabel *> labelForField_;
        std::function<bool()> enabledPredicate_;
        bool stretchAdded_{false};
    };
} // namespace vstg::designer
