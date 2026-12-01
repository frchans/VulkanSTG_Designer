#include "framework/widgets/PropertyGrid.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <utility>

namespace vstg::designer
{
    namespace
    {
        // Rows are detach+deleteLater: inspectors commonly rebuild the grid from within
        // a row's own change callback, so deleting synchronously would destroy the
        // sender while its signal is still on the stack.
        void releaseRowItem(QLayoutItem *item)
        {
            if (item == nullptr) { return; }
            if (QWidget *widget = item->widget())
            {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }

        // 1px rule drawn with the palette text colour at low alpha, so the section
        // separator follows the active theme instead of relying on QPalette::Mid.
        class SectionSeparator : public QWidget
        {
        public:
            explicit SectionSeparator(QWidget *parent) : QWidget(parent) { setFixedHeight(1); }

        protected:
            void paintEvent(QPaintEvent *event) override
            {
                Q_UNUSED(event);
                QPainter painter(this);
                QColor color = palette().color(QPalette::WindowText);
                color.setAlpha(55);
                painter.fillRect(rect(), color);
            }
        };
    } // namespace

    PropertyGrid::PropertyGrid(QWidget *parent) : QWidget(parent)
    {
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        scroll_ = new QScrollArea(this);
        scroll_->setObjectName(QStringLiteral("propertyGridScroll"));
        scroll_->setFrameShape(QFrame::NoFrame);
        scroll_->setWidgetResizable(true);
        outer->addWidget(scroll_);

        content_ = new QWidget(scroll_);
        content_->setObjectName(QStringLiteral("propertyGridContent"));

        contentLayout_ = new QVBoxLayout(content_);
        contentLayout_->setContentsMargins(8, 8, 8, 8);
        contentLayout_->setSpacing(0);

        form_ = new QFormLayout();
        form_->setContentsMargins(0, 0, 0, 0);
        form_->setHorizontalSpacing(10);
        form_->setVerticalSpacing(6);
        form_->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form_->setFormAlignment(Qt::AlignTop | Qt::AlignLeft);
        form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form_->setRowWrapPolicy(QFormLayout::DontWrapRows);
        contentLayout_->addLayout(form_);

        scroll_->setWidget(content_);
    }

    PropertyGrid::~PropertyGrid() = default;

    void PropertyGrid::clear()
    {
        rows_.clear();
        labelForField_.clear();
        while (form_->rowCount() > 0)
        {
            const QFormLayout::TakeRowResult row = form_->takeRow(0);
            releaseRowItem(row.labelItem);
            releaseRowItem(row.fieldItem);
        }
    }

    QWidget *PropertyGrid::appendRow(const QString &label, QWidget *field)
    {
        if (field == nullptr) { return nullptr; }
        if (label.isEmpty())
        {
            form_->addRow(field);
            rows_.append(Row{nullptr, field});
            return field;
        }
        auto *labelWidget = new QLabel(label, content_);
        labelWidget->setTextFormat(Qt::PlainText);
        labelWidget->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form_->addRow(labelWidget, field);
        rows_.append(Row{labelWidget, field});
        labelForField_.insert(field, labelWidget);
        return field;
    }

    QLabel *PropertyGrid::addSection(const QString &title)
    {
        auto *container = new QWidget(content_);
        auto *layout = new QVBoxLayout(container);
        layout->setContentsMargins(0, 10, 0, 2);
        layout->setSpacing(4);
        layout->addWidget(new SectionSeparator(container));

        auto *label = new QLabel(title, container);
        label->setTextFormat(Qt::PlainText);
        QFont sectionFont = label->font();
        sectionFont.setBold(true);
        label->setFont(sectionFont);
        layout->addWidget(label);

        form_->addRow(container);
        rows_.append(Row{nullptr, container});
        return label;
    }

    QLabel *PropertyGrid::addLabelRow(const QString &label, const QString &text)
    {
        auto *valueLabel = new QLabel(text, content_);
        valueLabel->setTextFormat(Qt::PlainText);
        valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        appendRow(label, valueLabel);
        return valueLabel;
    }

    QLineEdit *PropertyGrid::addLineEdit(const QString &label, const QString &value,
                                         std::function<void(const QString &)> onChange)
    {
        auto *edit = new QLineEdit(content_);
        edit->setText(value);
        if (onChange)
        {
            connect(edit, &QLineEdit::textChanged, this,
                    [callback = std::move(onChange)](const QString &text) { callback(text); });
        }
        appendRow(label, edit);
        return edit;
    }

    QSpinBox *PropertyGrid::addSpinBox(const QString &label, int value, int minimum, int maximum,
                                       std::function<void(int)> onChange, const QString &suffix)
    {
        auto *spin = new QSpinBox(content_);
        spin->setRange(minimum, maximum);
        spin->setSuffix(suffix);
        spin->setValue(qBound(minimum, value, maximum));
        if (onChange)
        {
            connect(spin, &QSpinBox::valueChanged, this,
                    [callback = std::move(onChange)](int newValue) { callback(newValue); });
        }
        appendRow(label, spin);
        return spin;
    }

    QDoubleSpinBox *PropertyGrid::addDoubleSpinBox(const QString &label, double value, double minimum,
                                                   double maximum, int decimals,
                                                   std::function<void(double)> onChange,
                                                   const QString &suffix)
    {
        auto *spin = new QDoubleSpinBox(content_);
        spin->setRange(minimum, maximum);
        spin->setDecimals(qMax(0, decimals));
        spin->setSuffix(suffix);
        spin->setValue(qBound(minimum, value, maximum));
        if (onChange)
        {
            connect(spin, &QDoubleSpinBox::valueChanged, this,
                    [callback = std::move(onChange)](double newValue) { callback(newValue); });
        }
        appendRow(label, spin);
        return spin;
    }

    QCheckBox *PropertyGrid::addCheckBox(const QString &label, bool value,
                                         std::function<void(bool)> onChange)
    {
        // The check box carries its own caption, so it always spans both columns.
        auto *check = new QCheckBox(label, content_);
        check->setChecked(value);
        if (onChange)
        {
            connect(check, &QCheckBox::toggled, this,
                    [callback = std::move(onChange)](bool checked) { callback(checked); });
        }
        appendRow(QString(), check);
        return check;
    }

    QComboBox *PropertyGrid::addComboBox(const QString &label, const QStringList &items, int current,
                                         std::function<void(int)> onChange)
    {
        auto *combo = new QComboBox(content_);
        combo->addItems(items);
        if (combo->count() > 0) { combo->setCurrentIndex(qBound(0, current, combo->count() - 1)); }
        if (onChange)
        {
            connect(combo, &QComboBox::currentIndexChanged, this,
                    [callback = std::move(onChange)](int index) { callback(index); });
        }
        appendRow(label, combo);
        return combo;
    }

    ColorButton *PropertyGrid::addColor(const QString &label, const QColor &value,
                                        std::function<void(const QColor &)> onChange)
    {
        auto *button = new ColorButton(value, content_);
        if (onChange)
        {
            connect(button, &ColorButton::colorChanged, this,
                    [callback = std::move(onChange)](const QColor &color) { callback(color); });
        }
        appendRow(label, button);
        return button;
    }

    Vector2Edit *PropertyGrid::addVector2(const QString &label, const QPointF &value, double minimum,
                                          double maximum,
                                          std::function<void(const QPointF &)> onChange)
    {
        auto *edit = new Vector2Edit(value, minimum, maximum, 2, content_);
        if (onChange)
        {
            connect(edit, &Vector2Edit::valueChanged, this,
                    [callback = std::move(onChange)](const QPointF &point) { callback(point); });
        }
        appendRow(label, edit);
        return edit;
    }

    QPushButton *PropertyGrid::addButtonRow(const QString &label, const QString &text,
                                            std::function<void()> onClick)
    {
        auto *button = new QPushButton(text, content_);
        if (onClick)
        {
            connect(button, &QPushButton::clicked, this,
                    [callback = std::move(onClick)]() { callback(); });
        }
        appendRow(label, button);
        return button;
    }

    QWidget *PropertyGrid::addWidgetRow(const QString &label, QWidget *widget) { return appendRow(label, widget); }

    void PropertyGrid::addStretch()
    {
        if (stretchAdded_) { return; }
        contentLayout_->addStretch(1);
        stretchAdded_ = true;
    }

    void PropertyGrid::setEnabledIf(std::function<bool()> predicate)
    {
        enabledPredicate_ = std::move(predicate);
        refreshEnables();
    }

    void PropertyGrid::refreshEnables()
    {
        const bool enabled = !enabledPredicate_ || enabledPredicate_();
        content_->setEnabled(enabled);
    }

    void PropertyGrid::setRowEnabled(QWidget *editor, bool enabled)
    {
        if (editor == nullptr) { return; }
        editor->setEnabled(enabled);
        if (QLabel *label = labelForField_.value(editor, nullptr)) { label->setEnabled(enabled); }
    }

    void PropertyGrid::setRowVisible(QWidget *editor, bool visible)
    {
        if (editor == nullptr) { return; }
        form_->setRowVisible(editor, visible);
    }
} // namespace vstg::designer
