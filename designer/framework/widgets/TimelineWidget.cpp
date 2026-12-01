#include "framework/widgets/TimelineWidget.hpp"

#include <QApplication>
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QPolygonF>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <limits>

namespace vstg::designer
{
    namespace
    {
        constexpr int kGutterWidth = 160;
        constexpr int kHeaderHeight = 28;
        constexpr int kRowHeight = 30;
        constexpr int kEventPadding = 2;
        constexpr int kMinEventWidth = 6;
        constexpr double kMaxZoom = 32.0;
        constexpr double kMinLabelSpacing = 64.0;
        constexpr double kMinMinorSpacing = 7.0;

        QColor withAlpha(QColor color, int alpha)
        {
            color.setAlpha(alpha);
            return color;
        }

        // Black or near-white, whichever reads better on the given fill.
        QColor contrastingText(const QColor &background)
        {
            const double luminance = 0.299 * background.redF() + 0.587 * background.greenF() +
                                     0.114 * background.blueF();
            return luminance > 0.62 ? QColor(0x15, 0x18, 0x20) : QColor(0xf4, 0xf6, 0xfb);
        }

        struct FallbackPalette
        {
            QColor surface;
            QColor surfaceAlt;
            QColor border;
            QColor text;
            QColor textDim;
            QColor accent;
            QColor track;
            QColor trackAlt;
            QColor playhead;
            QColor selection;
            QColor gridMajor;
            QColor gridMinor;
        };

        // Mirrors the ThemeManager "dark" palette so the widget also works standalone.
        const FallbackPalette &fallbackPalette()
        {
            static const FallbackPalette palette{
                QColor(0x1b, 0x1e, 0x29), QColor(0x23, 0x27, 0x35), QColor(0x33, 0x38, 0x4a),
                QColor(0xe6, 0xe9, 0xf2), QColor(0x9a, 0xa3, 0xb8), QColor(0x63, 0xa8, 0xff),
                QColor(0x26, 0x2b, 0x3b), QColor(0x2e, 0x34, 0x47), QColor(0xff, 0x6b, 0xc4),
                QColor(0x33, 0x6b, 0xb3), QColor(0x35, 0x3c, 0x50), QColor(0x27, 0x2c, 0x3b),
            };
            return palette;
        }
    } // namespace

    TimelineWidget::TimelineWidget(TimelineModel *model, ThemeManager *theme, QWidget *parent)
        : QWidget(parent), model_(model), theme_(theme)
    {
        setObjectName(QStringLiteral("timelineWidget"));
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumSize(420, 180);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_OpaquePaintEvent, true);

        hScroll_ = new QScrollBar(Qt::Horizontal, this);
        vScroll_ = new QScrollBar(Qt::Vertical, this);
        hScroll_->setObjectName(QStringLiteral("timelineHScroll"));
        vScroll_->setObjectName(QStringLiteral("timelineVScroll"));
        hScroll_->setSingleStep(1);
        vScroll_->setSingleStep(kRowHeight);
        connect(hScroll_, &QScrollBar::valueChanged, this, [this](int value)
        {
            viewStartTick_ = double(value);
            update();
        });
        connect(vScroll_, &QScrollBar::valueChanged, this, [this](int value)
        {
            verticalScroll_ = value;
            update();
        });
        if (theme_ != nullptr)
        {
            connect(theme_, &ThemeManager::themeChanged, this, [this](const QString &) { update(); });
        }
        layoutScrollBars();
        updateScrollBars();
    }

    TimelineWidget::~TimelineWidget() = default;

    // ---------------------------------------------------------------------------
    // Model
    // ---------------------------------------------------------------------------

    void TimelineWidget::setModel(TimelineModel *model)
    {
        model_ = model;
        selection_.clear();
        playheadTick_ = 0;
        playheadFraction_ = 0.0;
        hoverEventId_ = -1;
        clearDragState();
        hasPendingRange_ = false;
        hasPendingZoom_ = false;
        zoom_ = 0.0;
        viewStartTick_ = 0.0;
        verticalScroll_ = 0;
        updateScrollBars();
        update();
    }

    void TimelineWidget::refresh()
    {
        QList<int> alive;
        alive.reserve(selection_.size());
        for (int id: selection_) { if (model_ != nullptr && model_->findEvent(id) != nullptr) { alive.append(id); } }
        if (alive != selection_) { setSelectionInternal(alive, false); }
        playheadTick_ = clampTick(playheadTick_);
        if (hoverEventId_ >= 0 && (model_ == nullptr || model_->findEvent(hoverEventId_) == nullptr))
        {
            hoverEventId_ = -1;
        }
        updateScrollBars();
        update();
    }

    // ---------------------------------------------------------------------------
    // Playhead / selection
    // ---------------------------------------------------------------------------

    void TimelineWidget::setPlayhead(int tick, double fraction)
    {
        const int length = model_ != nullptr ? model_->lengthTicks() : 0;
        const int clamped = clampTick(tick);
        // The sub-tick fraction only exists while the preview clock runs; at the last
        // tick (or when the caller passes none) the marker sits exactly on the tick.
        const double nextFraction = clamped == tick && clamped < length
                                        ? std::clamp(fraction, 0.0, 0.999)
                                        : 0.0;
        if (clamped == playheadTick_ && std::fabs(nextFraction - playheadFraction_) < 1e-6) { return; }
        const double previousPosition = playheadPosition();
        const bool tickChanged = clamped != playheadTick_;
        playheadTick_ = clamped;
        playheadFraction_ = nextFraction;
        if (followPlayhead_ && ensurePlayheadVisible())
        {
            update(); // the view scrolled, so every track and the ruler moved
            return;
        }
        repaintPlayhead(previousPosition, tickChanged);
    }

    void TimelineWidget::repaintPlayhead(double previousPosition, bool tickChanged)
    {
        // Active gestures (drag ghost, rubber band) paint across the whole content, so
        // they keep the simple full repaint.
        if (!isVisible() || dragMode_ != DragMode::None)
        {
            update();
            return;
        }
        const QRect content = contentRect();
        if (content.isEmpty() || !(zoom_ > 0.0))
        {
            update();
            return;
        }
        const auto strip = [&](double position) -> QRect
        {
            const double x = tickToX(position);
            // The marker is a 2 px line plus a +/-6 px triangle, so a 20 px wide
            // column covers both the old and the new position.
            const int left = int(std::floor(x)) - 10;
            return QRect(left, kHeaderHeight - 14, 20, content.bottom() - kHeaderHeight + 15);
        };
        QRect damage = strip(previousPosition).united(strip(playheadPosition()));
        if (tickChanged)
        {
            // The gutter header shows the playhead timecode.
            damage = damage.united(QRect(0, 0, kGutterWidth, kHeaderHeight));
        }
        update(damage);
    }

    void TimelineWidget::setFollowPlayhead(bool follow)
    {
        followPlayhead_ = follow;
        if (followPlayhead_)
        {
            ensurePlayheadVisible();
            update();
        }
    }
    void TimelineWidget::setSelection(const QList<int> &eventIds) { setSelectionInternal(eventIds, false); }
    void TimelineWidget::setSelectionInternal(const QList<int> &eventIds, bool emitSignal)
    {
        QList<int> filtered;
        filtered.reserve(eventIds.size());
        for (int id: eventIds)
        {
            if (filtered.contains(id)) { continue; }
            if (model_ == nullptr || model_->findEvent(id) == nullptr) { continue; }
            filtered.append(id);
        }
        std::sort(filtered.begin(), filtered.end());
        const bool changed = filtered != selection_;
        selection_ = filtered;
        syncSelectionFlags();
        if (changed)
        {
            if (emitSignal) { emit selectionChanged(selection_); }
            update();
        }
    }

    void TimelineWidget::syncSelectionFlags()
    {
        if (model_ == nullptr) { return; }
        for (int trackIndex = 0; trackIndex < model_->trackCount(); ++trackIndex)
        {
            for (TimelineEvent &event: model_->track(trackIndex).events)
            {
                event.selected = selection_.contains(event.id);
            }
        }
    }

    bool TimelineWidget::isSelected(int eventId) const { return selection_.contains(eventId); }

    void TimelineWidget::selectInBand()
    {
        if (model_ == nullptr) { return; }
        const QRect band = bandRect_.normalized();
        QList<int> ids = bandBaseSelection_;
        for (int trackIndex = 0; trackIndex < model_->trackCount(); ++trackIndex)
        {
            const int top = trackY(trackIndex);
            if (top + kRowHeight <= band.top() || top >= band.bottom() + 1) { continue; }
            const TimelineTrack &track = model_->track(trackIndex);
            for (const TimelineEvent &event: track.events)
            {
                if (!ids.contains(event.id) && eventRect(trackIndex, event).intersects(band)) { ids.append(event.id); }
            }
        }
        setSelectionInternal(ids, true);
    }

    // ---------------------------------------------------------------------------
    // View
    // ---------------------------------------------------------------------------

    void TimelineWidget::setSnapTicks(int ticks) { snapTicks_ = qMax(1, ticks); }

    void TimelineWidget::setTickRange(int startTick, int endTick)
    {
        if (endTick <= startTick) { endTick = startTick + 1; }
        if (!testAttribute(Qt::WA_Resized) || contentWidth() <= 0)
        {
            hasPendingRange_ = true;
            hasPendingZoom_ = false;
            pendingRangeStart_ = startTick;
            pendingRangeEnd_ = endTick;
            return;
        }
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        const int start = qBound(0, startTick, length - 1);
        const int end = qBound(start + 1, endTick, length);
        zoom_ = double(contentWidth()) / double(end - start);
        viewStartTick_ = double(start);
        clampView();
        markViewChanged();
    }

    void TimelineWidget::setZoom(double pixelsPerTick)
    {
        if (!(pixelsPerTick > 0.0)) { return; }
        if (!testAttribute(Qt::WA_Resized) || contentWidth() <= 0)
        {
            hasPendingZoom_ = true;
            hasPendingRange_ = false;
            pendingZoom_ = pixelsPerTick;
            return;
        }
        if (!(zoom_ > 0.0)) { clampView(); }
        const double centerTick = viewStartTick_ + double(contentWidth()) / (2.0 * zoom_);
        zoom_ = pixelsPerTick;
        clampView();
        viewStartTick_ = centerTick - double(contentWidth()) / (2.0 * zoom_);
        clampView();
        markViewChanged();
    }

    void TimelineWidget::zoomToFit() { resetViewToFit(); }

    QPair<int, int> TimelineWidget::visibleTickRange() const
    {
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        if (!(zoom_ > 0.0) || contentWidth() <= 0) { return qMakePair(0, length); }
        // The epsilon keeps exact ranges (e.g. start=0, visible=600) from growing
        // by one tick through floating-point division.
        constexpr double kEpsilon = 1e-7;
        const double visible = double(contentWidth()) / zoom_;
        int first = int(std::floor(viewStartTick_ + kEpsilon));
        int last = int(std::ceil(viewStartTick_ + visible - kEpsilon));
        first = qBound(0, first, length);
        last = qBound(first, last, length);
        return qMakePair(first, last);
    }

    int TimelineWidget::gutterWidth() const noexcept { return kGutterWidth; }

    int TimelineWidget::headerHeight() const noexcept { return kHeaderHeight; }

    int TimelineWidget::trackRowHeight() const noexcept { return kRowHeight; }

    double TimelineWidget::fitZoom() const
    {
        const int width = contentWidth();
        if (width <= 0) { return 0.0; }
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        return double(width) / double(length);
    }

    void TimelineWidget::clampView()
    {
        const int width = contentWidth();
        if (width <= 0) { return; }
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        const double fit = double(width) / double(length);
        if (!(zoom_ > 0.0)) { zoom_ = fit; }
        zoom_ = qBound(fit, zoom_, kMaxZoom);
        const double visible = double(width) / zoom_;
        const double maxStart = qMax(0.0, double(length) - visible);
        viewStartTick_ = qBound(0.0, viewStartTick_, maxStart);
    }

    void TimelineWidget::resetViewToFit()
    {
        zoom_ = 0.0;
        viewStartTick_ = 0.0;
        clampView();
        markViewChanged();
    }

    void TimelineWidget::zoomAround(double anchorTick, double factor)
    {
        if (contentWidth() <= 0 || !(factor > 0.0)) { return; }
        if (!(zoom_ > 0.0)) { clampView(); }
        const double anchorX = tickToX(anchorTick);
        const double newZoom = qBound(fitZoom(), zoom_ * factor, kMaxZoom);
        if (qFuzzyCompare(newZoom, zoom_)) { return; }
        zoom_ = newZoom;
        viewStartTick_ = anchorTick - (anchorX - double(contentRect().left())) / zoom_;
        clampView();
        markViewChanged();
    }

    void TimelineWidget::markViewChanged()
    {
        updateScrollBars();
        update();
        emit zoomChanged(zoom_);
        const QPair<int, int> range = visibleTickRange();
        emit visibleRangeChanged(range.first, range.second);
    }

    void TimelineWidget::updateScrollBars()
    {
        if (hScroll_ == nullptr || vScroll_ == nullptr) { return; }
        clampView();
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        const int visibleTicks = qMax(1, int(std::lround(double(contentWidth()) / actualZoom)));
        const int hMax = qMax(0, length - visibleTicks);
        {
            const QSignalBlocker blocker(hScroll_);
            hScroll_->setRange(0, hMax);
            hScroll_->setPageStep(visibleTicks);
            hScroll_->setSingleStep(qMax(1, visibleTicks / 50));
            hScroll_->setValue(qBound(0, int(std::lround(viewStartTick_)), hMax));
        }
        const int totalHeight = (model_ != nullptr ? model_->trackCount() : 0) * kRowHeight;
        const int viewHeight = contentHeight();
        const int vMax = qMax(0, totalHeight - viewHeight);
        verticalScroll_ = qBound(0, verticalScroll_, vMax);
        {
            const QSignalBlocker blocker(vScroll_);
            vScroll_->setRange(0, vMax);
            vScroll_->setPageStep(qMax(1, viewHeight));
            vScroll_->setSingleStep(kRowHeight);
            vScroll_->setValue(verticalScroll_);
        }
    }

    void TimelineWidget::applyPendingView()
    {
        if (contentWidth() <= 0) { return; }
        const int length = qMax(1, model_ != nullptr ? model_->lengthTicks() : 1);
        if (hasPendingRange_)
        {
            hasPendingRange_ = false;
            const int start = qBound(0, pendingRangeStart_, length - 1);
            const int end = qBound(start + 1, pendingRangeEnd_, length);
            zoom_ = double(contentWidth()) / double(end - start);
            viewStartTick_ = double(start);
            clampView();
        } else if (hasPendingZoom_)
        {
            hasPendingZoom_ = false;
            zoom_ = pendingZoom_;
            clampView();
        }
    }

    bool TimelineWidget::ensurePlayheadVisible()
    {
        if (contentWidth() <= 0 || !(zoom_ > 0.0)) { return false; }
        const double visible = double(contentWidth()) / zoom_;
        const double position = playheadPosition();
        const double start = viewStartTick_;
        const double end = start + visible;
        if (position >= start + 1.0 && position <= end - 1.0) { return false; }
        // Page the view instead of re-centering: the marker lands near the edge it
        // crossed, so following playback only shifts by a small step (a video player
        // scrolls the same way) rather than jumping a whole screen.
        constexpr double kFollowMargin = 0.88;
        viewStartTick_ = position - visible * (position < start + 1.0 ? 0.12 : kFollowMargin);
        clampView();
        updateScrollBars();
        return true;
    }

    int TimelineWidget::firstVisibleTick() const
    {
        constexpr double kEpsilon = 1e-7;
        return int(std::floor(viewStartTick_ + kEpsilon));
    }

    int TimelineWidget::lastVisibleTick() const
    {
        if (!(zoom_ > 0.0)) { return 0; }
        constexpr double kEpsilon = 1e-7;
        return int(std::ceil(viewStartTick_ + double(contentWidth()) / zoom_ - kEpsilon));
    }

    int TimelineWidget::labelStepTicks() const
    {
        const int tickRate = qMax(1, model_ != nullptr ? model_->tickRate() : 60);
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;

        QList<int> candidates;
        for (int step: {1, 2, 5, 10, 15, 20, 30, 50}) { if (step < tickRate) { candidates.append(step); } }
        for (int multiplier: {
                 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1200, 1800, 3600, 7200, 14400,
                 43200, 86400
             })
        {
            const qint64 step = qint64(tickRate) * multiplier;
            if (step > std::numeric_limits<int>::max()) { break; }
            candidates.append(int(step));
        }
        for (int step: candidates) { if (double(step) * actualZoom >= kMinLabelSpacing) { return step; } }
        int step = candidates.isEmpty() ? 1 : candidates.last();
        while (double(step) * actualZoom < kMinLabelSpacing &&
               step < std::numeric_limits<int>::max() / 4) { step *= 4; }
        return step;
    }

    int TimelineWidget::minorStepTicks(int majorStep) const
    {
        if (majorStep <= 1) { return 1; }
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        for (int divisor: {5, 4, 2})
        {
            if (majorStep % divisor != 0) { continue; }
            const int step = majorStep / divisor;
            if (double(step) * actualZoom >= kMinMinorSpacing) { return step; }
        }
        return majorStep;
    }

    QString TimelineWidget::tickLabel(int tick, int step) const
    {
        const int tickRate = qMax(1, model_ != nullptr ? model_->tickRate() : 60);
        if (step < tickRate) { return QString::number(tick); }
        const bool useFraction = (step % tickRate) != 0;
        const int totalHundredths = int(std::lround(double(tick) * 100.0 / double(tickRate)));
        const int hundredths = totalHundredths % 100;
        const int totalSeconds = totalHundredths / 100;
        const int seconds = totalSeconds % 60;
        const int minutes = (totalSeconds / 60) % 60;
        const int hours = totalSeconds / 3600;

        QString text;
        if (hours > 0)
        {
            text = QStringLiteral("%1:%2:%3")
                    .arg(hours)
                    .arg(minutes, 2, 10, QLatin1Char('0'))
                    .arg(seconds, 2, 10, QLatin1Char('0'));
        } else
        {
            text = QStringLiteral("%1:%2")
                    .arg(minutes)
                    .arg(seconds, 2, 10, QLatin1Char('0'));
        }
        if (useFraction) { text += QStringLiteral(".%1").arg(hundredths, 2, 10, QLatin1Char('0')); }
        return text;
    }

    // ---------------------------------------------------------------------------
    // Geometry
    // ---------------------------------------------------------------------------

    int TimelineWidget::scrollBarExtent() const
    {
        return style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
    }

    void TimelineWidget::layoutScrollBars()
    {
        const int extent = scrollBarExtent();
        const int w = width();
        const int h = height();
        hScroll_->setGeometry(kGutterWidth, h - extent, qMax(0, w - kGutterWidth - extent), extent);
        vScroll_->setGeometry(w - extent, kHeaderHeight, extent, qMax(0, h - kHeaderHeight - extent));
    }

    QRect TimelineWidget::contentRect() const
    {
        const int extent = scrollBarExtent();
        return QRect(kGutterWidth, kHeaderHeight, qMax(0, width() - kGutterWidth - extent),
                     qMax(0, height() - kHeaderHeight - extent));
    }

    int TimelineWidget::contentWidth() const { return contentRect().width(); }

    int TimelineWidget::contentHeight() const { return contentRect().height(); }

    int TimelineWidget::trackY(int trackIndex) const
    {
        return contentRect().top() + trackIndex * kRowHeight - verticalScroll_;
    }

    int TimelineWidget::trackAt(int y) const
    {
        const int count = model_ != nullptr ? model_->trackCount() : 0;
        if (count <= 0) { return -1; }
        const int index = (y - contentRect().top() + verticalScroll_) / kRowHeight;
        return qBound(0, index, count - 1);
    }

    double TimelineWidget::tickToX(double tick) const
    {
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        return double(contentRect().left()) + (tick - viewStartTick_) * actualZoom;
    }

    double TimelineWidget::xToTick(double x) const
    {
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        return viewStartTick_ + (x - double(contentRect().left())) / actualZoom;
    }

    int TimelineWidget::clampTick(int tick) const
    {
        return qBound(0, tick, model_ != nullptr ? model_->lengthTicks() : 0);
    }

    QRect TimelineWidget::eventRect(int trackIndex, const TimelineEvent &event) const
    {
        const double left = tickToX(double(event.startTick));
        const double right = tickToX(double(event.startTick + qMax(1, event.lengthTicks)));
        int x0 = int(std::lround(left)) + kEventPadding;
        int x1 = int(std::lround(right)) - kEventPadding;
        if (x1 - x0 < kMinEventWidth) { x1 = x0 + kMinEventWidth; }
        const int top = trackY(trackIndex) + 3;
        return QRect(x0, top, x1 - x0, kRowHeight - 6);
    }

    TimelineWidget::EventHit TimelineWidget::hitTest(const QPoint &pos) const
    {
        EventHit hit;
        if (model_ == nullptr || !contentRect().contains(pos)) { return hit; }
        const int trackIndex = trackAt(pos.y());
        hit.track = trackIndex;
        if (trackIndex < 0) { return hit; }
        const TimelineTrack &track = model_->track(trackIndex);
        // Later events paint on top, so hit-test back to front.
        for (qsizetype i = track.events.size() - 1; i >= 0; --i)
        {
            const TimelineEvent &event = track.events.at(i);
            const QRect rect = eventRect(trackIndex, event);
            if (rect.contains(pos))
            {
                hit.eventId = event.id;
                hit.rect = rect;
                return hit;
            }
        }
        return hit;
    }

    // ---------------------------------------------------------------------------
    // Colours
    // ---------------------------------------------------------------------------

    QColor TimelineWidget::role(ThemeColorRole colorRole) const
    {
        if (theme_ != nullptr) { return theme_->color(colorRole); }
        const FallbackPalette &palette = fallbackPalette();
        switch (colorRole)
        {
            case ThemeColorRole::Surface: return palette.surface;
            case ThemeColorRole::SurfaceAlt: return palette.surfaceAlt;
            case ThemeColorRole::Border: return palette.border;
            case ThemeColorRole::Text: return palette.text;
            case ThemeColorRole::TextDim: return palette.textDim;
            case ThemeColorRole::Accent: return palette.accent;
            case ThemeColorRole::Track: return palette.track;
            case ThemeColorRole::TrackAlt: return palette.trackAlt;
            case ThemeColorRole::Playhead: return palette.playhead;
            case ThemeColorRole::Selection: return palette.selection;
            case ThemeColorRole::GridMajor: return palette.gridMajor;
            case ThemeColorRole::GridMinor: return palette.gridMinor;
            default: return palette.textDim;
        }
    }

    QColor TimelineWidget::eventColor(int trackIndex, const TimelineEvent &event) const
    {
        if (event.color.isValid()) { return event.color; }
        if (model_ != nullptr)
        {
            const QColor trackColor = model_->track(trackIndex).color;
            if (trackColor.isValid()) { return trackColor; }
        }
        return autoTrackColor(trackIndex);
    }

    QColor TimelineWidget::autoTrackColor(int trackIndex) const
    {
        const QColor accent = role(ThemeColorRole::Accent);
        int hue = accent.hue();
        if (hue < 0) { hue = 210; }
        hue = (hue + trackIndex * 43) % 360;
        return QColor::fromHsv(hue, qBound(60, accent.saturation(), 200),
                               qBound(120, accent.value(), 235));
    }

    // ---------------------------------------------------------------------------
    // Painting
    // ---------------------------------------------------------------------------

    void TimelineWidget::paintEvent(QPaintEvent *event)
    {
        Q_UNUSED(event);
        QPainter painter(this);
        const QRect content = contentRect();

        painter.fillRect(rect(), role(ThemeColorRole::Surface));
        painter.fillRect(QRect(0, 0, width(), kHeaderHeight), role(ThemeColorRole::SurfaceAlt));
        painter.fillRect(QRect(0, kHeaderHeight, kGutterWidth, height() - kHeaderHeight),
                         role(ThemeColorRole::SurfaceAlt));

        if (model_ != nullptr)
        {
            paintTracks(painter, content);
            paintGrid(painter, content);
            paintEvents(painter, content);
        }
        paintGutter(painter, content);
        if (model_ != nullptr)
        {
            paintRuler(painter, content);
            paintPlayhead(painter, content);
        }
        paintOverlays(painter, content);

        painter.setPen(role(ThemeColorRole::Border));
        painter.drawLine(0, kHeaderHeight - 1, width(), kHeaderHeight - 1);
        painter.drawLine(kGutterWidth - 1, 0, kGutterWidth - 1, height());

        if (hasFocus())
        {
            painter.setPen(QPen(role(ThemeColorRole::Accent), 1.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(rect().adjusted(0, 0, -1, -1));
        }
    }

    void TimelineWidget::paintTracks(QPainter &painter, const QRect &content)
    {
        if (model_ == nullptr) { return; }
        painter.save();
        painter.setClipRect(content);
        const int trackCount = model_->trackCount();
        for (int trackIndex = 0; trackIndex < trackCount; ++trackIndex)
        {
            const int top = trackY(trackIndex);
            if (top + kRowHeight <= content.top() || top >= content.bottom()) { continue; }
            const QRect rowRect(content.left(), top, content.width(), kRowHeight);
            painter.fillRect(rowRect,
                             role(trackIndex % 2 == 0
                                      ? ThemeColorRole::Track
                                      : ThemeColorRole::TrackAlt));
            if (model_->track(trackIndex).muted)
            {
                painter.fillRect(rowRect, withAlpha(role(ThemeColorRole::Surface), 120));
            }
            painter.setPen(withAlpha(role(ThemeColorRole::Border), 90));
            painter.drawLine(rowRect.left(), rowRect.bottom(), rowRect.right(), rowRect.bottom());
        }
        painter.restore();
    }

    void TimelineWidget::paintGrid(QPainter &painter, const QRect &content)
    {
        if (model_ == nullptr || content.isEmpty()) { return; }
        const int majorStep = labelStepTicks();
        const int minorStep = minorStepTicks(majorStep);
        const int tickRate = qMax(1, model_->tickRate());
        const int length = model_->lengthTicks();
        const int first = qMax(0, firstVisibleTick());
        const int last = qMin(lastVisibleTick(), length);

        painter.save();
        painter.setClipRect(content);

        // Integer pixel columns keep the 1px grid crisp (fractional positions would
        // render as dashed-looking lines without antialiasing).
        const auto gridX = [&](int tick) { return int(std::lround(tickToX(tick))); };
        const auto inContent = [&](int x) { return x >= content.left() && x <= content.right(); };

        // Minor ticks.
        if (minorStep > 0 && minorStep != majorStep)
        {
            painter.setPen(role(ThemeColorRole::GridMinor));
            const int start = (first / minorStep) * minorStep;
            for (int tick = start; tick <= last; tick += minorStep)
            {
                if (tick < 0 || tick % majorStep == 0) { continue; }
                const int x = gridX(tick);
                if (inContent(x)) { painter.drawLine(QPoint(x, content.top()), QPoint(x, content.bottom())); }
            }
        }

        // Second lines when the labels are finer than one second.
        if (majorStep < tickRate && double(tickRate) * zoom_ >= 12.0)
        {
            painter.setPen(withAlpha(role(ThemeColorRole::GridMajor), 190));
            const int start = (first / tickRate) * tickRate;
            for (int tick = start; tick <= last; tick += tickRate)
            {
                if (tick <= 0 || tick % majorStep == 0) { continue; }
                const int x = gridX(tick);
                if (inContent(x)) { painter.drawLine(QPoint(x, content.top()), QPoint(x, content.bottom())); }
            }
        }

        // Major (labelled) lines.
        painter.setPen(role(ThemeColorRole::GridMajor));
        const int majorStart = (first / majorStep) * majorStep;
        for (int tick = majorStart; tick <= last; tick += majorStep)
        {
            if (tick < 0) { continue; }
            const int x = gridX(tick);
            if (inContent(x)) { painter.drawLine(QPoint(x, content.top()), QPoint(x, content.bottom())); }
        }
        painter.restore();
    }

    void TimelineWidget::paintEvents(QPainter &painter, const QRect &content)
    {
        if (model_ == nullptr || content.isEmpty()) { return; }
        painter.save();
        painter.setClipRect(content);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const int first = firstVisibleTick();
        const int last = lastVisibleTick();
        const int trackCount = model_->trackCount();
        for (int trackIndex = 0; trackIndex < trackCount; ++trackIndex)
        {
            const int top = trackY(trackIndex);
            if (top + kRowHeight <= content.top() || top >= content.bottom()) { continue; }
            const TimelineTrack &track = model_->track(trackIndex);
            const bool dragging = dragMode_ == DragMode::MoveEvents && movedDuringPress_ &&
                                  previewTrack_ == trackIndex;
            for (const TimelineEvent &event: track.events)
            {
                if (event.startTick > last || event.endTick() < first) { continue; }
                if (dragging && event.id == pressedEventId_)
                {
                    continue; // the ghost is painted by paintOverlays()
                }
                const QRect rect = eventRect(trackIndex, event);
                if (rect.width() <= 0) { continue; }
                const bool selected = isSelected(event.id);
                const bool hovered = event.id == hoverEventId_;
                QColor base = eventColor(trackIndex, event);
                if (track.muted) { base = base.darker(125); }
                QColor topColor = selected
                                      ? base.lighter(125)
                                      : (hovered
                                             ? base.lighter(120)
                                             : base.lighter(112));
                QColor bottomColor = base.darker(115);
                if (track.muted)
                {
                    topColor.setAlpha(120);
                    bottomColor.setAlpha(120);
                }
                QLinearGradient gradient(rect.topLeft(), rect.bottomLeft());
                gradient.setColorAt(0.0, topColor);
                gradient.setColorAt(1.0, bottomColor);
                painter.setBrush(gradient);
                QPen pen(base.darker(150), 1.0);
                if (selected) { pen = QPen(role(ThemeColorRole::Accent), 2.0); } else if (hovered)
                {
                    pen = QPen(base.lighter(160), 1.5);
                }
                painter.setPen(pen);
                painter.drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 4.0, 4.0);

                if (rect.width() > 22 && !event.label.isEmpty())
                {
                    QFont labelFont = painter.font();
                    labelFont.setPointSizeF(qMax(7.5, labelFont.pointSizeF() - 1.0));
                    painter.setFont(labelFont);
                    painter.setPen(contrastingText(base));
                    const QString text = QFontMetrics(labelFont).elidedText(
                        event.label, Qt::ElideRight, rect.width() - 12);
                    painter.drawText(rect.adjusted(5, 0, -5, 0), Qt::AlignLeft | Qt::AlignVCenter,
                                     text);
                }
            }
        }
        painter.restore();
    }

    void TimelineWidget::paintGutter(QPainter &painter, const QRect &content)
    {
        painter.save();
        painter.setClipRect(QRect(0, kHeaderHeight, kGutterWidth - 1, content.height()));
        if (model_ != nullptr)
        {
            const int trackCount = model_->trackCount();
            for (int trackIndex = 0; trackIndex < trackCount; ++trackIndex)
            {
                const int top = trackY(trackIndex);
                if (top + kRowHeight <= kHeaderHeight || top >= content.bottom()) { continue; }
                const TimelineTrack &track = model_->track(trackIndex);
                QColor chipColor = track.color.isValid() ? track.color : autoTrackColor(trackIndex);
                if (track.muted) { chipColor = withAlpha(chipColor, 90); }
                const QRect chip(8, top + (kRowHeight - 14) / 2, 4, 14);
                painter.setPen(Qt::NoPen);
                painter.setBrush(chipColor);
                painter.drawRoundedRect(chip, 2.0, 2.0);

                QFont nameFont = painter.font();
                painter.setFont(nameFont);
                const QFontMetrics metrics(nameFont);
                const int textWidth = kGutterWidth - 30;
                const QString name =
                        metrics.elidedText(track.name, Qt::ElideRight, textWidth);
                painter.setPen(track.muted
                                   ? role(ThemeColorRole::TextDim)
                                   : role(ThemeColorRole::Text));
                painter.drawText(QRect(20, top, textWidth, kRowHeight),
                                 Qt::AlignLeft | Qt::AlignVCenter, name);

                painter.setPen(withAlpha(role(ThemeColorRole::Border), 90));
                painter.drawLine(0, top + kRowHeight - 1, kGutterWidth - 2,
                                 top + kRowHeight - 1);
            }
        }
        painter.restore();
    }

    void TimelineWidget::paintRuler(QPainter &painter, const QRect &content)
    {
        if (model_ == nullptr || content.isEmpty()) { return; }
        const int majorStep = labelStepTicks();
        const int minorStep = minorStepTicks(majorStep);
        const int tickRate = qMax(1, model_->tickRate());
        const int length = model_->lengthTicks();
        const int first = qMax(0, firstVisibleTick());
        const int last = qMin(lastVisibleTick(), length);

        painter.save();
        painter.setClipRect(QRect(kGutterWidth, 0, content.width(), kHeaderHeight));

        QFont rulerFont = painter.font();
        rulerFont.setPointSizeF(qMax(7.0, rulerFont.pointSizeF() - 1.5));
        painter.setFont(rulerFont);
        const QFontMetrics metrics(rulerFont);

        // Small ticks between labels.
        if (minorStep != majorStep && double(minorStep) * zoom_ >= 6.0)
        {
            painter.setPen(role(ThemeColorRole::Border));
            const int start = (first / minorStep) * minorStep;
            for (int tick = start; tick <= last; tick += minorStep)
            {
                if (tick < 0 || tick % majorStep == 0) { continue; }
                const int x = int(std::lround(tickToX(tick)));
                if (x >= content.left() && x <= content.right())
                {
                    painter.drawLine(QPoint(x, kHeaderHeight - 4), QPoint(x, kHeaderHeight - 1));
                }
            }
        }

        const int majorStart = (first / majorStep) * majorStep;
        for (int tick = majorStart; tick <= last; tick += majorStep)
        {
            if (tick < 0) { continue; }
            const int x = int(std::lround(tickToX(tick)));
            if (x < content.left() - 1 || x > content.right() + 1) { continue; }
            painter.setPen(role(ThemeColorRole::Border));
            painter.drawLine(QPoint(x, kHeaderHeight - 6), QPoint(x, kHeaderHeight - 1));

            const QString text = tickLabel(tick, majorStep);
            const int textWidth = metrics.horizontalAdvance(text);
            int textX = x + 3;
            if (textX + textWidth > content.right() - 2) { textX = x - textWidth - 3; }
            if (textX < content.left() + 2) { textX = content.left() + 2; }
            painter.setPen(role(ThemeColorRole::TextDim));
            painter.drawText(textX, kHeaderHeight - 9, text);
        }
        painter.restore();

        // Playhead timecode in the gutter header.
        painter.save();
        painter.setClipRect(QRect(0, 0, kGutterWidth - 1, kHeaderHeight));
        const int totalHundredths =
                int(std::lround(double(playheadTick_) * 100.0 / double(tickRate)));
        const int hundredths = totalHundredths % 100;
        const int totalSeconds = totalHundredths / 100;
        const QString timeText =
                QStringLiteral("%1:%2.%3")
                .arg(totalSeconds / 60)
                .arg(totalSeconds % 60, 2, 10, QLatin1Char('0'))
                .arg(hundredths, 2, 10, QLatin1Char('0'));
        painter.setFont(rulerFont);
        painter.setPen(role(ThemeColorRole::TextDim));
        painter.drawText(QRect(0, 0, kGutterWidth - 8, kHeaderHeight),
                         Qt::AlignRight | Qt::AlignVCenter, timeText);
        painter.restore();
    }

    void TimelineWidget::paintPlayhead(QPainter &painter, const QRect &content)
    {
        if (model_ == nullptr || content.isEmpty() || !(zoom_ > 0.0)) { return; }
        const double x = tickToX(playheadPosition());
        if (x < content.left() - 2 || x > content.right() + 2) { return; }
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QColor color = role(ThemeColorRole::Playhead);
        painter.setPen(QPen(color, 2.0));
        painter.drawLine(QPointF(x, kHeaderHeight), QPointF(x, content.bottom()));

        QPolygonF marker;
        marker << QPointF(x - 6.0, kHeaderHeight - 13.0) << QPointF(x + 6.0, kHeaderHeight - 13.0)
                << QPointF(x, kHeaderHeight - 1.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawPolygon(marker);
        painter.restore();
    }

    void TimelineWidget::paintOverlays(QPainter &painter, const QRect &content)
    {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, true);
        if (content.isEmpty())
        {
            painter.restore();
            return;
        }
        painter.setClipRect(content);

        if (dragMode_ == DragMode::MoveEvents && movedDuringPress_ && pressedEventId_ >= 0 &&
            model_ != nullptr && previewTrack_ >= 0 && previewTrack_ < model_->trackCount())
        {
            TimelineEvent ghost;
            ghost.startTick = previewStartTick_;
            ghost.lengthTicks = pressedLengthTicks_;
            const QRect rect = eventRect(previewTrack_, ghost);
            const QColor accent = role(ThemeColorRole::Accent);
            painter.setPen(QPen(accent, 1.5, Qt::DashLine));
            painter.setBrush(withAlpha(accent, 70));
            painter.drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 4.0, 4.0);

            const double snapX = tickToX(double(previewStartTick_));
            painter.setPen(QPen(withAlpha(accent, 160), 1.0, Qt::DotLine));
            painter.drawLine(QPointF(snapX, content.top()), QPointF(snapX, content.bottom()));
        }

        if (dragMode_ == DragMode::RubberBand && !bandRect_.isNull())
        {
            const QRect band = bandRect_.normalized();
            painter.setBrush(withAlpha(role(ThemeColorRole::Selection), 60));
            painter.setPen(QPen(withAlpha(role(ThemeColorRole::Selection), 200), 1.0));
            painter.drawRect(band);
        }
        painter.restore();

        if (model_ == nullptr || model_->trackCount() == 0)
        {
            painter.save();
            painter.setClipRect(content);
            painter.setPen(role(ThemeColorRole::TextDim));
            painter.drawText(content, Qt::AlignCenter, tr("No timeline tracks"));
            painter.restore();
        }
    }

    // ---------------------------------------------------------------------------
    // Interaction
    // ---------------------------------------------------------------------------

    void TimelineWidget::beginPlayheadDrag(int tick)
    {
        dragMode_ = DragMode::Playhead;
        setCursor(Qt::SizeHorCursor);
        const int clamped = clampTick(tick);
        if (clamped != playheadTick_ || playheadFraction_ > 0.0)
        {
            playheadTick_ = clamped;
            playheadFraction_ = 0.0;
            update();
            emit playheadMoved(playheadTick_);
        }
    }

    void TimelineWidget::updateMovePreview(const QPoint &pos, Qt::KeyboardModifiers modifiers)
    {
        if (pressedEventId_ < 0 || model_ == nullptr) { return; }
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        const int deltaTicks = int(std::lround(double(pos.x() - dragOrigin_.x()) / actualZoom));
        int start = pressedStartTick_ + deltaTicks;
        const int snap = modifiers.testFlag(Qt::AltModifier) ? 1 : qMax(1, snapTicks_);
        if (snap > 1) { start = int(std::lround(double(start) / double(snap))) * snap; }
        start = qMax(0, start);
        const int length = model_->lengthTicks();
        if (start + pressedLengthTicks_ > length) { start = qMax(0, length - pressedLengthTicks_); }
        int track = trackAt(pos.y());
        if (track < 0) { track = 0; }
        if (start == previewStartTick_ && track == previewTrack_) { return; }
        previewStartTick_ = start;
        previewTrack_ = track;
        setCursor(Qt::ClosedHandCursor);
        update();
        emit eventDragPreview(pressedEventId_, track, start);
    }

    void TimelineWidget::clearDragState()
    {
        dragMode_ = DragMode::None;
        pressedEventId_ = -1;
        pressedTrack_ = -1;
        pressedStartTick_ = 0;
        pressedLengthTicks_ = 1;
        previewTrack_ = -1;
        previewStartTick_ = -1;
        movedDuringPress_ = false;
        bandRect_ = QRect();
        bandBaseSelection_.clear();
        setCursor(Qt::ArrowCursor);
        update();
    }

    void TimelineWidget::mousePressEvent(QMouseEvent *event)
    {
        const QPoint pos = event->position().toPoint();

        if (event->button() == Qt::MiddleButton)
        {
            dragMode_ = DragMode::Pan;
            panStartX_ = pos.x();
            panStartViewTick_ = viewStartTick_;
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
        if (event->button() != Qt::LeftButton)
        {
            QWidget::mousePressEvent(event);
            return;
        }
        setFocus(Qt::MouseFocusReason);
        if (model_ == nullptr)
        {
            QWidget::mousePressEvent(event);
            return;
        }
        const QRect content = contentRect();

        // Ruler: click / drag scrubs the playhead.
        if (pos.y() < kHeaderHeight)
        {
            if (pos.x() >= kGutterWidth && zoom_ > 0.0)
            {
                beginPlayheadDrag(int(std::lround(xToTick(double(pos.x())))));
            }
            event->accept();
            return;
        }
        if (!content.contains(pos))
        {
            QWidget::mousePressEvent(event);
            return;
        }

        const EventHit hit = hitTest(pos);
        if (hit.eventId >= 0)
        {
            pressedEventId_ = hit.eventId;
            pressedTrack_ = hit.track;
            const TimelineEvent *modelEvent = model_->findEvent(hit.eventId);
            pressedStartTick_ = modelEvent != nullptr ? modelEvent->startTick : 0;
            pressedLengthTicks_ = modelEvent != nullptr ? qMax(1, modelEvent->lengthTicks) : 1;
            previewTrack_ = hit.track;
            previewStartTick_ = pressedStartTick_;
            dragOrigin_ = pos;
            movedDuringPress_ = false;
            dragMode_ = DragMode::MoveEvents;
            if (event->modifiers().testFlag(Qt::ControlModifier))
            {
                QList<int> ids = selection_;
                if (ids.removeAll(hit.eventId) > 0)
                {
                    setSelectionInternal(ids, true);
                    dragMode_ = DragMode::None; // toggled off: nothing to drag
                } else
                {
                    ids.append(hit.eventId);
                    setSelectionInternal(ids, true);
                    emit eventSelected(hit.eventId);
                    setCursor(Qt::OpenHandCursor);
                }
            } else
            {
                setSelectionInternal({hit.eventId}, true);
                emit eventSelected(hit.eventId);
                setCursor(Qt::OpenHandCursor);
            }
            update();
            event->accept();
            return;
        }

        // Playhead line grab inside the track area.
        if (zoom_ > 0.0 && std::abs(double(pos.x()) - tickToX(double(playheadTick_))) <= 4.0)
        {
            beginPlayheadDrag(int(std::lround(xToTick(double(pos.x())))));
            event->accept();
            return;
        }

        // Empty space: rubber-band selection.
        if (event->modifiers().testFlag(Qt::ControlModifier)) { bandBaseSelection_ = selection_; } else
        {
            setSelectionInternal({}, true);
            bandBaseSelection_.clear();
        }
        bandOrigin_ = pos;
        bandRect_ = QRect(pos, pos);
        dragMode_ = DragMode::RubberBand;
        setCursor(Qt::CrossCursor);
        update();
        event->accept();
    }

    void TimelineWidget::mouseMoveEvent(QMouseEvent *event)
    {
        const QPoint pos = event->position().toPoint();
        const QRect content = contentRect();

        switch (dragMode_)
        {
            case DragMode::Playhead:
            {
                if (zoom_ > 0.0)
                {
                    const double clampedX = double(qBound(content.left(), pos.x(), content.right()));
                    const int tick = clampTick(int(std::lround(xToTick(clampedX))));
                    if (tick != playheadTick_ || playheadFraction_ > 0.0)
                    {
                        playheadTick_ = tick;
                        playheadFraction_ = 0.0;
                        update();
                        emit playheadMoved(tick);
                    }
                }
                break;
            }
            case DragMode::Pan:
            {
                const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
                viewStartTick_ = panStartViewTick_ - double(pos.x() - panStartX_) / actualZoom;
                clampView();
                updateScrollBars();
                update();
                break;
            }
            case DragMode::MoveEvents:
            {
                if (!movedDuringPress_)
                {
                    if ((pos - dragOrigin_).manhattanLength() < QApplication::startDragDistance()) { break; }
                    movedDuringPress_ = true;
                }
                updateMovePreview(pos, event->modifiers());
                break;
            }
            case DragMode::RubberBand:
            {
                bandRect_ = QRect(bandOrigin_, pos).normalized();
                selectInBand();
                update();
                break;
            }
            case DragMode::None:
            {
                int hovered = -1;
                if (content.contains(pos))
                {
                    const EventHit hit = hitTest(pos);
                    hovered = hit.eventId;
                    if (hovered >= 0) { setCursor(Qt::OpenHandCursor); } else if (zoom_ > 0.0 &&
                        std::abs(double(pos.x()) - tickToX(double(playheadTick_))) <= 4.0)
                    {
                        setCursor(Qt::SizeHorCursor);
                    } else { setCursor(Qt::ArrowCursor); }
                } else { setCursor(Qt::ArrowCursor); }
                if (hovered != hoverEventId_)
                {
                    hoverEventId_ = hovered;
                    update();
                }
                break;
            }
        }
    }

    void TimelineWidget::mouseReleaseEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::MiddleButton)
        {
            if (dragMode_ == DragMode::Pan) { clearDragState(); }
            event->accept();
            return;
        }
        if (event->button() != Qt::LeftButton)
        {
            QWidget::mouseReleaseEvent(event);
            return;
        }
        switch (dragMode_)
        {
            case DragMode::Playhead:
                emit playheadReleased(playheadTick_);
                break;
            case DragMode::MoveEvents:
                if (movedDuringPress_ &&
                    (previewStartTick_ != pressedStartTick_ || previewTrack_ != pressedTrack_))
                {
                    emit eventMoved(pressedEventId_, previewTrack_, previewStartTick_);
                }
                break;
            case DragMode::RubberBand:
                bandRect_ = QRect();
                update();
                break;
            default:
                break;
        }
        clearDragState();
        event->accept();
    }

    void TimelineWidget::mouseDoubleClickEvent(QMouseEvent *event)
    {
        const QPoint pos = event->position().toPoint();
        const EventHit hit = hitTest(pos);
        if (hit.eventId >= 0)
        {
            clearDragState();
            if (!isSelected(hit.eventId)) { setSelectionInternal({hit.eventId}, true); }
            emit eventDoubleClicked(hit.eventId);
            event->accept();
            return;
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    void TimelineWidget::wheelEvent(QWheelEvent *event)
    {
        const QPoint pos = event->position().toPoint();
        const int deltaY = event->angleDelta().y();
        const int deltaX = event->angleDelta().x();
        if (deltaY == 0 && deltaX == 0)
        {
            event->ignore();
            return;
        }
        const QRect content = contentRect();
        if (event->modifiers().testFlag(Qt::ControlModifier))
        {
            if (deltaY != 0 && zoom_ > 0.0)
            {
                const double anchorX = double(qBound(content.left(), pos.x(), content.right()));
                zoomAround(xToTick(anchorX), std::pow(1.0015, double(deltaY)));
            }
            event->accept();
            return;
        }
        if (event->modifiers().testFlag(Qt::ShiftModifier) || deltaX != 0)
        {
            const int amount = deltaX != 0 ? deltaX : deltaY;
            const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
            viewStartTick_ -= double(amount) / actualZoom;
            clampView();
            updateScrollBars();
            update();
            event->accept();
            return;
        }
        if (vScroll_ != nullptr && vScroll_->maximum() > vScroll_->minimum())
        {
            vScroll_->setValue(vScroll_->value() - deltaY);
            event->accept();
            return;
        }
        const double actualZoom = zoom_ > 0.0 ? zoom_ : 1.0;
        viewStartTick_ -= double(deltaY) / actualZoom;
        clampView();
        updateScrollBars();
        update();
        event->accept();
    }

    void TimelineWidget::keyPressEvent(QKeyEvent *event)
    {
        if (model_ == nullptr)
        {
            QWidget::keyPressEvent(event);
            return;
        }
        const int tickRate = qMax(1, model_->tickRate());
        const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);
        const bool control = event->modifiers().testFlag(Qt::ControlModifier);
        bool handled = true;

        switch (event->key())
        {
            case Qt::Key_Left:
            case Qt::Key_Right:
            {
                const int amount = (shift ? tickRate : 1) * (event->key() == Qt::Key_Left ? -1 : 1);
                const int tick = clampTick(playheadTick_ + amount);
                if (tick != playheadTick_)
                {
                    playheadTick_ = tick;
                    playheadFraction_ = 0.0;
                    if (followPlayhead_) { ensurePlayheadVisible(); }
                    update();
                    emit playheadMoved(tick);
                    emit playheadReleased(tick);
                }
                break;
            }
            case Qt::Key_Home:
            case Qt::Key_End:
            {
                const int tick = event->key() == Qt::Key_Home ? 0 : model_->lengthTicks();
                if (tick != playheadTick_)
                {
                    playheadTick_ = tick;
                    playheadFraction_ = 0.0;
                    if (followPlayhead_) { ensurePlayheadVisible(); }
                    update();
                    emit playheadMoved(tick);
                    emit playheadReleased(tick);
                }
                break;
            }
            case Qt::Key_Delete:
                emit deleteRequested(selection_);
                break;
            case Qt::Key_Escape:
                setSelectionInternal({}, true);
                clearDragState();
                break;
            case Qt::Key_A:
                if (control)
                {
                    QList<int> all;
                    for (int trackIndex = 0; trackIndex < model_->trackCount(); ++trackIndex)
                    {
                        for (const TimelineEvent &event: model_->track(trackIndex).events) { all.append(event.id); }
                    }
                    setSelectionInternal(all, true);
                } else { handled = false; }
                break;
            default:
                handled = false;
                break;
        }
        if (!handled) { QWidget::keyPressEvent(event); }
    }

    void TimelineWidget::contextMenuEvent(QContextMenuEvent *event)
    {
        const EventHit hit = hitTest(event->pos());
        emit contextMenuRequested(hit.eventId, event->globalPos());
        event->accept();
    }

    void TimelineWidget::leaveEvent(QEvent *event)
    {
        QWidget::leaveEvent(event);
        if (hoverEventId_ != -1)
        {
            hoverEventId_ = -1;
            update();
        }
        if (dragMode_ == DragMode::None) { setCursor(Qt::ArrowCursor); }
    }

    void TimelineWidget::focusInEvent(QFocusEvent *event)
    {
        QWidget::focusInEvent(event);
        update();
    }

    void TimelineWidget::focusOutEvent(QFocusEvent *event)
    {
        QWidget::focusOutEvent(event);
        update();
    }

    void TimelineWidget::resizeEvent(QResizeEvent *event)
    {
        QWidget::resizeEvent(event);
        layoutScrollBars();
        applyPendingView();
        updateScrollBars();
        update();
    }
} // namespace vstg::designer
