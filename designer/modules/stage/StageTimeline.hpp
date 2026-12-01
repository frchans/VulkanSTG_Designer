#pragma once

// =============================================================================
// StageTimelinePanel — the Stage editor's timeline dock.
//
// Wraps the framework TimelineWidget/TimelineModel (one track per
// StageEventType, absolute ticks) plus a small command bar:
//   [event type ▾] [Add] [Duplicate] [Delete] [Jump to] [Play from]
//
// The panel never mutates the document itself: every gesture is routed to
// StageModule, which edits the document, pushes an undo snapshot and then calls
// rebuild(). Event ids in the model are `eventIndex + 1`.
// =============================================================================

#include <QWidget>

#include "framework/widgets/TimelineModel.hpp"

class QComboBox;
class QPushButton;

namespace vstg::designer
{
    class StageModule;
    class ThemeManager;
    class TimelineWidget;

    class StageTimelinePanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit StageTimelinePanel(StageModule *module, ThemeManager *theme,
                                    QWidget *parent = nullptr);

        // Rebuilds the model from the current document (keeps selection/playhead).
        void rebuild();

        void retranslate();

        // `fraction` is the sub-tick progress of the preview clock (0..1).
        void setPlayhead(int tick, double fraction = 0.0);

    private:
        void createUi();

        void showContextMenu(int eventId, const QPoint &globalPos);

        void updateCommandEnabled();

        StageModule *module_{nullptr};
        ThemeManager *theme_{nullptr};
        TimelineModel model_{};
        TimelineWidget *view_{nullptr};
        QComboBox *addTypeCombo_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *duplicateButton_{nullptr};
        QPushButton *deleteButton_{nullptr};
        QPushButton *jumpButton_{nullptr};
        QPushButton *playButton_{nullptr};
    };
} // namespace vstg::designer
