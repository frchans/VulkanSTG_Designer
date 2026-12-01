#pragma once

// =============================================================================
// Vector2Edit — compact X/Y pair of QDoubleSpinBox editors.
//
// Used by inspectors for positions, velocities and sizes. Both spin boxes share
// the same range/decimals; user edits emit valueChanged() once with the updated
// point. setValue() is silent so panels can refresh without callback loops.
// =============================================================================

#include <QPointF>
#include <QWidget>

class QDoubleSpinBox;

namespace vstg::designer
{
    class Vector2Edit : public QWidget
    {
        Q_OBJECT

    public:
        explicit Vector2Edit(QWidget *parent = nullptr);

        Vector2Edit(const QPointF &value, double minimum, double maximum, int decimals = 2,
                    QWidget *parent = nullptr);

        ~Vector2Edit() override;

        [[nodiscard]] QPointF value() const;

        // Updates both editors without emitting valueChanged().
        void setValue(const QPointF &value);

        void setRange(double minimum, double maximum);

        void setDecimals(int decimals);

        // Direct access for advanced customisation (suffix, single step, ...).
        [[nodiscard]] QDoubleSpinBox *xSpinBox() const { return xSpin_; }
        [[nodiscard]] QDoubleSpinBox *ySpinBox() const { return ySpin_; }

        signals:


        void valueChanged(const QPointF &value);

    private:
        void setup(double minimum, double maximum, int decimals);

        void emitValue();

        QDoubleSpinBox *xSpin_{nullptr};
        QDoubleSpinBox *ySpin_{nullptr};
        bool updating_{false};
    };
} // namespace vstg::designer
