#include "framework/widgets/Vector2Edit.hpp"

#include <QDoubleSpinBox>
#include <QHBoxLayout>

#include <utility>

namespace vstg::designer
{
    Vector2Edit::Vector2Edit(QWidget *parent) : QWidget(parent) { setup(-1000000.0, 1000000.0, 2); }

    Vector2Edit::Vector2Edit(const QPointF &value, double minimum, double maximum, int decimals,
                             QWidget *parent)
        : QWidget(parent)
    {
        setup(minimum, maximum, decimals);
        setValue(value);
    }

    Vector2Edit::~Vector2Edit() = default;

    void Vector2Edit::setup(double minimum, double maximum, int decimals)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);

        xSpin_ = new QDoubleSpinBox(this);
        ySpin_ = new QDoubleSpinBox(this);
        xSpin_->setPrefix(QStringLiteral("X "));
        ySpin_->setPrefix(QStringLiteral("Y "));
        for (QDoubleSpinBox *spin: {xSpin_, ySpin_})
        {
            spin->setDecimals(decimals);
            spin->setRange(minimum, maximum);
            spin->setKeyboardTracking(true);
            spin->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        }
        layout->addWidget(xSpin_, 1);
        layout->addWidget(ySpin_, 1);

        connect(xSpin_, &QDoubleSpinBox::valueChanged, this, &Vector2Edit::emitValue);
        connect(ySpin_, &QDoubleSpinBox::valueChanged, this, &Vector2Edit::emitValue);
    }

    QPointF Vector2Edit::value() const { return QPointF(xSpin_->value(), ySpin_->value()); }

    void Vector2Edit::setValue(const QPointF &value)
    {
        if (!updating_)
        {
            updating_ = true;
            const QSignalBlocker xBlocker(xSpin_);
            const QSignalBlocker yBlocker(ySpin_);
            xSpin_->setValue(value.x());
            ySpin_->setValue(value.y());
            updating_ = false;
        }
    }

    void Vector2Edit::setRange(double minimum, double maximum)
    {
        if (minimum > maximum) { std::swap(minimum, maximum); }
        const QSignalBlocker xBlocker(xSpin_);
        const QSignalBlocker yBlocker(ySpin_);
        xSpin_->setRange(minimum, maximum);
        ySpin_->setRange(minimum, maximum);
    }

    void Vector2Edit::setDecimals(int decimals)
    {
        const QSignalBlocker xBlocker(xSpin_);
        const QSignalBlocker yBlocker(ySpin_);
        xSpin_->setDecimals(decimals);
        ySpin_->setDecimals(decimals);
    }

    void Vector2Edit::emitValue()
    {
        if (updating_) { return; }
        emit valueChanged(value());
    }
} // namespace vstg::designer
