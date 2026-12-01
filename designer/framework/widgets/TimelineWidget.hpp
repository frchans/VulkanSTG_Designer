#pragma once

// =============================================================================
// TimelineWidget — custom-painted, tick-based timeline for STG editing.
//
// Built for hundreds of events spread over a handful of tracks:
//   * adaptive ruler (tick / second / minute granularity) and matching grid,
//   * fixed left gutter with track names and alternating track rows,
//   * rounded event blocks with labels, hover and selection highlights,
//   * draggable playhead, rubber-band selection, Ctrl+click multi selection,
//   * event dragging with snapping and cross-track moves,
//   * Ctrl+wheel zoom around the cursor, Shift+wheel / scrollbar panning,
//   * keyboard scrubbing (arrows, Shift = one second, Home/End, Delete).
//
// The widget never mutates the model. User gestures are reported through
// signals so the owning module can edit its document (undo/redo aware) and then
// call refresh(). Colours come from the ThemeManager; when it is null a sane
// dark fallback palette is used.
//
// Typical use:
//   model_ = new TimelineModel();                 // owned by the module
//   model_->addTrack(tr("Enemy spawns"));
//   view_ = new TimelineWidget(model_, theme, parent);
//   connect(view_, &TimelineWidget::eventMoved, this, &Editor::onEventMoved);
//   view_->setPlayhead(0);
// =============================================================================

#include <QList>
#include <QPair>
#include <QPoint>
#include <QRect>
#include <QWidget>

#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/TimelineModel.hpp"

class QPainter;
class QScrollBar;

namespace vstg::designer
{
    class TimelineWidget : public QWidget
    {
        Q_OBJECT

    public:
        explicit TimelineWidget(TimelineModel *model, ThemeManager *theme, QWidget *parent = nullptr);

        ~TimelineWidget() override;

        // ---- Model -------------------------------------------------------------
        // The widget does not take ownership. Resets the view (selection, playhead,
        // zoom) but keeps the theme and snap settings.
        void setModel(TimelineModel *model);

        [[nodiscard]] TimelineModel *model() const { return model_; }

        // Call after mutating the model (tracks, events, length): drops selection
        // entries for deleted events, re-clamps the playhead and refreshes the
        // scrollbars/painting.
        void refresh();

        // ---- Playhead ----------------------------------------------------------
        // Silent (no playheadMoved); clamped to [0, lengthTicks]. `fraction` is the
        // sub-tick progress (0..1) reported by the preview clock, so a playing
        // preview moves the marker continuously instead of once per tick. When
        // follow is enabled the view scrolls so the playhead stays visible.
        void setPlayhead(int tick, double fraction = 0.0);

        [[nodiscard]] int playhead() const { return playheadTick_; }

        // Exact playhead position in ticks (integer part + sub-tick fraction).
        [[nodiscard]] double playheadPosition() const { return double(playheadTick_) + playheadFraction_; }

        void setFollowPlayhead(bool follow);

        [[nodiscard]] bool followPlayhead() const { return followPlayhead_; }

        // ---- Selection (stable event ids) --------------------------------------
        // Silent; invalid ids are ignored. Model events' `selected` flags are kept
        // in sync with this list.
        void setSelection(const QList<int> &eventIds);

        [[nodiscard]] QList<int> selection() const { return selection_; }

        // ---- View --------------------------------------------------------------
        // Grid used while dragging events (default 1 tick; hold Alt for 1 tick).
        void setSnapTicks(int ticks);

        [[nodiscard]] int snapTicks() const { return snapTicks_; }

        // Shows exactly [startTick, endTick); clamped to the model length.
        void setTickRange(int startTick, int endTick);

        // Pixels per tick. Zoom is clamped to [fit-whole-timeline, 32 px/tick].
        void setZoom(double pixelsPerTick);

        [[nodiscard]] double zoom() const { return zoom_; }

        void zoomToFit();

        // Visible tick range as a half-open interval [first, last).
        [[nodiscard]] QPair<int, int> visibleTickRange() const;

        // ---- Geometry (for modules that align side widgets with the tracks) ----
        [[nodiscard]] int gutterWidth() const noexcept;

        [[nodiscard]] int headerHeight() const noexcept;

        [[nodiscard]] int trackRowHeight() const noexcept;

        signals:
        // Playhead scrubbing. playheadMoved() fires continuously while dragging or
        // using the keyboard; playheadReleased() fires once when the gesture ends.


        void playheadMoved(int tick);

        void playheadReleased(int tick);

        // Clicking a block selects it (Ctrl toggles) and reports it here.
        void eventSelected(int eventId);

        void selectionChanged(const QList<int> &eventIds);

        // Double-clicking a block, e.g. to open its editor.
        void eventDoubleClicked(int eventId);

        // Drag commit: the module should update the model and call refresh().
        // eventDragPreview() fires during the drag with the tentative position.
        void eventMoved(int eventId, int newTrack, int newStartTick);

        void eventDragPreview(int eventId, int track, int startTick);

        // eventId is -1 when the menu was requested over empty space.
        void contextMenuRequested(int eventId, const QPoint &globalPos);

        // Delete pressed with a non-empty selection.
        void deleteRequested(const QList<int> &eventIds);

        // View changes (useful for status bars: "0:12 - 0:28").
        void zoomChanged(double pixelsPerTick);

        void visibleRangeChanged(int startTick, int endTick);

    protected:
        void paintEvent(QPaintEvent *event) override;

        void resizeEvent(QResizeEvent *event) override;

        void mousePressEvent(QMouseEvent *event) override;

        void mouseMoveEvent(QMouseEvent *event) override;

        void mouseReleaseEvent(QMouseEvent *event) override;

        void mouseDoubleClickEvent(QMouseEvent *event) override;

        void wheelEvent(QWheelEvent *event) override;

        void keyPressEvent(QKeyEvent *event) override;

        void contextMenuEvent(QContextMenuEvent *event) override;

        void leaveEvent(QEvent *event) override;

        void focusInEvent(QFocusEvent *event) override;

        void focusOutEvent(QFocusEvent *event) override;

    private:
        enum class DragMode { None, Playhead, MoveEvents, RubberBand, Pan };

        struct EventHit
        {
            int eventId{-1};
            int track{-1};
            QRect rect;
        };

        // ---- Geometry ----------------------------------------------------------
        [[nodiscard]] int scrollBarExtent() const;

        [[nodiscard]] QRect contentRect() const;

        [[nodiscard]] int contentWidth() const;

        [[nodiscard]] int contentHeight() const;

        void layoutScrollBars();

        [[nodiscard]] int trackY(int trackIndex) const;

        [[nodiscard]] int trackAt(int y) const;

        [[nodiscard]] double tickToX(double tick) const;

        [[nodiscard]] double xToTick(double x) const;

        [[nodiscard]] int clampTick(int tick) const;

        [[nodiscard]] QRect eventRect(int trackIndex, const TimelineEvent &event) const;

        [[nodiscard]] EventHit hitTest(const QPoint &pos) const;

        // ---- View --------------------------------------------------------------
        [[nodiscard]] double fitZoom() const;

        void clampView();

        void resetViewToFit();

        void zoomAround(double anchorTick, double factor);

        void markViewChanged();

        void updateScrollBars();

        void applyPendingView();

        // Scrolls the view when the playhead left the visible range.
        // @return true when the view scrolled (callers repaint everything then).
        bool ensurePlayheadVisible();

        [[nodiscard]] int firstVisibleTick() const;

        [[nodiscard]] int lastVisibleTick() const;

        [[nodiscard]] int labelStepTicks() const;

        [[nodiscard]] int minorStepTicks(int majorStep) const;

        [[nodiscard]] QString tickLabel(int tick, int step) const;

        // ---- Selection ---------------------------------------------------------
        void setSelectionInternal(const QList<int> &eventIds, bool emitSignal);

        void syncSelectionFlags();

        [[nodiscard]] bool isSelected(int eventId) const;

        void selectInBand();

        // ---- Interaction -------------------------------------------------------
        void beginPlayheadDrag(int tick);

        void updateMovePreview(const QPoint &pos, Qt::KeyboardModifiers modifiers);

        void clearDragState();

        // ---- Painting ----------------------------------------------------------
        void paintTracks(QPainter &painter, const QRect &content);

        void paintGrid(QPainter &painter, const QRect &content);

        void paintEvents(QPainter &painter, const QRect &content);

        void paintGutter(QPainter &painter, const QRect &content);

        void paintRuler(QPainter &painter, const QRect &content);

        void paintPlayhead(QPainter &painter, const QRect &content);

        void paintOverlays(QPainter &painter, const QRect &content);

        // Repaints only the strips the playhead marker covered before/after, plus the
        // gutter timecode when the whole tick changed. Keeps playback and scrubbing
        // cheap enough to stay smooth.
        void repaintPlayhead(double previousPosition, bool tickChanged);

        // ---- Colours -----------------------------------------------------------
        [[nodiscard]] QColor role(ThemeColorRole colorRole) const;

        [[nodiscard]] QColor eventColor(int trackIndex, const TimelineEvent &event) const;

        [[nodiscard]] QColor autoTrackColor(int trackIndex) const;

        TimelineModel *model_{nullptr};
        ThemeManager *theme_{nullptr};
        QScrollBar *hScroll_{nullptr};
        QScrollBar *vScroll_{nullptr};

        QList<int> selection_;
        int playheadTick_{0};
        double playheadFraction_{0.0};
        double zoom_{0.0};
        double viewStartTick_{0.0};
        int snapTicks_{1};
        bool followPlayhead_{false};
        int verticalScroll_{0};

        DragMode dragMode_{DragMode::None};
        QPoint dragOrigin_;
        int pressedEventId_{-1};
        int pressedTrack_{-1};
        int pressedStartTick_{0};
        int pressedLengthTicks_{1};
        int previewTrack_{-1};
        int previewStartTick_{-1};
        bool movedDuringPress_{false};
        QRect bandRect_;
        QPoint bandOrigin_;
        QList<int> bandBaseSelection_;
        int hoverEventId_{-1};
        double panStartViewTick_{0.0};
        int panStartX_{0};

        bool hasPendingRange_{false};
        int pendingRangeStart_{0};
        int pendingRangeEnd_{0};
        bool hasPendingZoom_{false};
        double pendingZoom_{0.0};
    };
} // namespace vstg::designer
