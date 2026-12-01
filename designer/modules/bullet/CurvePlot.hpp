#pragma once

// =============================================================================
// CurvePlot — sample plot for the Bullet Designer's math motion editor.
//
// A deliberately small custom-painted widget: it draws a polyline of sampled
// (tick, value) points with an auto-scaled Y axis, a zero baseline, a tick grid
// and axis labels. The motion editor owns the expression sampling and just
// hands the samples over, so this widget has no engine/mathexpr dependency.
// =============================================================================

#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

namespace vstg::designer
{
    class ThemeManager;

    namespace bullet
    {
        class CurvePlot : public QWidget
        {
            Q_OBJECT

        public:
            explicit CurvePlot(QWidget *parent = nullptr);

            ~CurvePlot() override;

            void setTheme(ThemeManager *theme);

            // Samples in tick space. An empty sample list means "nothing to plot".
            void setCurve(const QVector<QPointF> &samples, int startTick, int endTick);

            void setTitle(const QString &title);

            void setEmptyText(const QString &text);

            // Paints the plot frame in the error colour and shows `message`.
            void setInvalidMessage(const QString &message);

            [[nodiscard]] QSize sizeHint() const override;

            [[nodiscard]] QSize minimumSizeHint() const override;

        protected:
            void paintEvent(QPaintEvent *event) override;

        private:
            ThemeManager *theme_{nullptr};
            QVector<QPointF> samples_{};
            int startTick_{0};
            int endTick_{240};
            QString title_{};
            QString emptyText_{};
            QString invalidMessage_{};
        };
    } // namespace bullet
} // namespace vstg::designer
