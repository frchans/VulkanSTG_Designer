#pragma once

// =============================================================================
// EmitterTimelinePanel — the Danmaku editor's timeline dock.
//
// One TimelineWidget track per emitter, blocks spanning startTick..duration over
// the pattern length (auto = longest startTick + duration, rounded to seconds).
// The command bar adds / clones / removes / reorders emitters; dragging a block
// changes its start tick; scrubbing the ruler seeks the canvas preview.
//
// Event ids in the model are `emitterIndex + 1`; the panel never mutates the
// document itself (DanmakuModule owns undo/dirty state).
// =============================================================================

#include <QWidget>

#include "framework/widgets/TimelineModel.hpp"

class QPushButton;

namespace vstg::designer
{
    class DanmakuModule;
    class ThemeManager;
    class TimelineWidget;

    class EmitterTimelinePanel final : public QWidget
    {
        Q_OBJECT

    public:
        explicit EmitterTimelinePanel(DanmakuModule *module, ThemeManager *theme,
                                      QWidget *parent = nullptr);

        void rebuild();

        void retranslate();

        // `fraction` is the sub-tick progress of the preview clock (0..1).
        void setPlayhead(int tick, double fraction = 0.0);

    private:
        void createUi();

        void showContextMenu(int eventId, const QPoint &globalPos);

        void updateCommandEnabled();

        DanmakuModule *module_{nullptr};
        ThemeManager *theme_{nullptr};
        TimelineModel model_{};
        TimelineWidget *view_{nullptr};
        QPushButton *addButton_{nullptr};
        QPushButton *cloneButton_{nullptr};
        QPushButton *removeButton_{nullptr};
        QPushButton *upButton_{nullptr};
        QPushButton *downButton_{nullptr};
    };
} // namespace vstg::designer
