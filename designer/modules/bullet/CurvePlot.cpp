#include "modules/bullet/CurvePlot.hpp"

#include <QFontMetrics>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

#include "framework/theme/ThemeManager.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        constexpr int kMarginLeft = 52;
        constexpr int kMarginRight = 12;
        constexpr int kMarginTop = 24;
        constexpr int kMarginBottom = 22;

        QString formatValue(double value)
        {
            const double magnitude = std::fabs(value);
            if (magnitude >= 10000.0 || (magnitude > 0.0 && magnitude < 0.01))
            {
                return QString::number(value, 'g', 3);
            }
            return QString::number(value, 'f', magnitude >= 100.0 ? 0 : 2);
        }
    } // namespace

    CurvePlot::CurvePlot(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("bulletCurvePlot"));
        setMinimumHeight(140);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    CurvePlot::~CurvePlot() = default;

    void CurvePlot::setTheme(ThemeManager *theme)
    {
        theme_ = theme;
        update();
    }

    void CurvePlot::setCurve(const QVector<QPointF> &samples, int startTick, int endTick)
    {
        samples_ = samples;
        startTick_ = startTick;
        endTick_ = std::max(startTick + 1, endTick);
        invalidMessage_.clear();
        update();
    }

    void CurvePlot::setTitle(const QString &title)
    {
        title_ = title;
        update();
    }

    void CurvePlot::setEmptyText(const QString &text)
    {
        emptyText_ = text;
        update();
    }

    void CurvePlot::setInvalidMessage(const QString &message)
    {
        invalidMessage_ = message;
        samples_.clear();
        update();
    }

    QSize CurvePlot::sizeHint() const { return QSize(360, 170); }

    QSize CurvePlot::minimumSizeHint() const { return QSize(220, 130); }

    void CurvePlot::paintEvent(QPaintEvent *event)
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QColor surface =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Surface) : QColor(30, 32, 38);
        const QColor grid =
                theme_ != nullptr ? theme_->color(ThemeColorRole::GridMinor) : QColor(58, 62, 72);
        const QColor major =
                theme_ != nullptr ? theme_->color(ThemeColorRole::GridMajor) : QColor(88, 94, 108);
        const QColor text =
                theme_ != nullptr ? theme_->color(ThemeColorRole::TextDim) : QColor(196, 200, 210);
        const QColor accent =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Accent) : QColor(96, 176, 255);
        const QColor error =
                theme_ != nullptr ? theme_->color(ThemeColorRole::Error) : QColor(232, 96, 96);

        const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.fillRect(frame, surface);
        painter.setPen(QPen(major, 1.0));
        painter.drawRect(frame);

        const QRectF plotArea(kMarginLeft, kMarginTop,
                              std::max(20.0, static_cast<double>(width() - kMarginLeft - kMarginRight)),
                              std::max(20.0, static_cast<double>(height() - kMarginTop - kMarginBottom)));

        painter.setFont(QFont(painter.font().family(), 8));
        if (!title_.isEmpty())
        {
            painter.setPen(QPen(text));
            painter.drawText(QRectF(kMarginLeft, 4, width() - kMarginLeft - kMarginRight, 16),
                             Qt::AlignLeft | Qt::AlignVCenter, title_);
        }

        if (!invalidMessage_.isEmpty())
        {
            painter.setPen(QPen(error));
            painter.drawText(plotArea, Qt::AlignCenter | Qt::TextWordWrap, invalidMessage_);
            return;
        }
        if (samples_.isEmpty())
        {
            painter.setPen(QPen(text));
            painter.drawText(plotArea, Qt::AlignCenter | Qt::TextWordWrap,
                             emptyText_.isEmpty() ? QStringLiteral("(no samples)") : emptyText_);
            return;
        }

        double minimum = samples_.first().y();
        double maximum = minimum;
        for (const QPointF &sample: samples_)
        {
            minimum = std::min(minimum, sample.y());
            maximum = std::max(maximum, sample.y());
        }
        minimum = std::min(minimum, 0.0);
        maximum = std::max(maximum, 0.0);
        if (maximum - minimum < 1e-9)
        {
            maximum += 1.0;
            minimum -= 1.0;
        }
        const double padding = (maximum - minimum) * 0.08;
        minimum -= padding;
        maximum += padding;
        const double range = maximum - minimum;

        const auto mapY = [&](double value)
        {
            return plotArea.bottom() - (value - minimum) / range * plotArea.height();
        };
        const auto mapX = [&](double tick)
        {
            const double span = std::max(1, endTick_ - startTick_);
            return plotArea.left() + (tick - startTick_) / span * plotArea.width();
        };

        // Horizontal grid + Y labels (5 lines including the zero baseline).
        for (int index = 0; index <= 4; ++index)
        {
            const double value = minimum + range * static_cast<double>(index) / 4.0;
            const double y = mapY(value);
            const bool zero = std::fabs(value) < 1e-9 && minimum < 0.0 && maximum > 0.0;
            painter.setPen(QPen(zero ? major : grid, 1.0, zero ? Qt::DashLine : Qt::SolidLine));
            painter.drawLine(QPointF(plotArea.left(), y), QPointF(plotArea.right(), y));
            painter.setPen(QPen(text));
            painter.drawText(QRectF(0, y - 8, kMarginLeft - 6, 16),
                             Qt::AlignRight | Qt::AlignVCenter, formatValue(value));
        }
        // Vertical grid + tick labels.
        for (int index = 0; index <= 4; ++index)
        {
            const double fraction = static_cast<double>(index) / 4.0;
            const double x = plotArea.left() + plotArea.width() * fraction;
            painter.setPen(QPen(grid, 1.0));
            painter.drawLine(QPointF(x, plotArea.top()), QPointF(x, plotArea.bottom()));
            const int label = static_cast<int>(std::lround(
                startTick_ + (endTick_ - startTick_) * fraction));
            painter.setPen(QPen(text));
            painter.drawText(QRectF(x - 28, plotArea.bottom() + 3, 56, 16),
                             Qt::AlignHCenter | Qt::AlignTop, QString::number(label));
        }

        // Curve.
        QPainterPath path;
        bool started = false;
        for (const QPointF &sample: samples_)
        {
            const QPointF point(mapX(sample.x()), mapY(sample.y()));
            if (!started)
            {
                path.moveTo(point);
                started = true;
            } else { path.lineTo(point); }
        }
        painter.setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);

        // Endpoint marker + last value.
        const QPointF last = samples_.last();
        const QPointF lastPoint(mapX(last.x()), mapY(last.y()));
        painter.setBrush(accent);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(lastPoint, 2.6, 2.6);
        painter.setPen(QPen(accent));
        const QString lastText = formatValue(last.y());
        QFontMetrics metrics(painter.font());
        const int textWidth = metrics.horizontalAdvance(lastText) + 6;
        QRectF labelRect(lastPoint.x() - textWidth - 4, lastPoint.y() - 20, textWidth, 16);
        if (labelRect.left() < plotArea.left()) labelRect.moveLeft(plotArea.left());
        if (labelRect.right() > plotArea.right()) labelRect.moveRight(plotArea.right());
        painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, lastText);

        painter.setPen(QPen(text));
        painter.drawText(QRectF(plotArea.left(), 4, plotArea.width(), 16),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QStringLiteral("t = %1 .. %2").arg(startTick_).arg(endTick_));
    }
} // namespace vstg::designer::bullet
