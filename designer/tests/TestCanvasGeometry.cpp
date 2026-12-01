// =============================================================================
// Canvas / timeline geometry and playhead tests.
//
// Covers the two behaviours the resolution simulation and the transport strip
// rely on:
//   * placing an editor preview authored at one logical size inside a different
//     simulated frame (a 1280x720 layout at the user's 1920x1080 resolution must
//     scale up to fill the frame instead of sitting in a corner), and
//   * the sub-tick playhead used by the timeline so playback and scrubbing move
//     continuously instead of jumping once per tick.
// =============================================================================

#include "TestHarness.hpp"

#include <QColor>
#include <QSize>
#include <QString>

#include <cmath>

#include "framework/canvas/CanvasGeometry.hpp"
#include "framework/widgets/TimelineModel.hpp"
#include "framework/widgets/TimelineWidget.hpp"

namespace
{
    using vstg::designer::computeContentTransform;
    using vstg::designer::TimelineModel;
    using vstg::designer::TimelineWidget;
    using vstg::gfx::ContentScaling;
} // namespace

TEST(canvas_content_transform_identity)
{
    // While no simulated resolution is pinned the frame follows the scene, so the
    // transform must be exactly identity (no rescaling, no offsets).
    const auto transform = computeContentTransform(QSize(1280, 720), QSize(1280, 720),
                                                   ContentScaling::Letterbox);
    EXPECT(transform.identity());
    EXPECT_NEAR(1.0, transform.scale.x, 1e-6);
    EXPECT_NEAR(1.0, transform.scale.y, 1e-6);
    EXPECT_NEAR(0.0, transform.offset.x, 1e-6);
    EXPECT_NEAR(0.0, transform.offset.y, 1e-6);
}

TEST(canvas_content_transform_full_hd_fills_the_frame)
{
    // Regression: a 1280x720 sidebar layout shown at 1920x1080 used to be letterboxed
    // into the top-left corner of the frame. It must scale by 1.5 and cover the frame.
    const auto transform = computeContentTransform(QSize(1280, 720), QSize(1920, 1080),
                                                   ContentScaling::Letterbox);
    EXPECT(!transform.identity());
    EXPECT_NEAR(1.5, transform.scale.x, 1e-6);
    EXPECT_NEAR(1.5, transform.scale.y, 1e-6);
    EXPECT_NEAR(0.0, transform.offset.x, 1e-6);
    EXPECT_NEAR(0.0, transform.offset.y, 1e-6);
    // The two corners of the authored content land on the frame corners.
    const vstg::Vec2f bottomRight = transform.apply(vstg::Vec2f{1280.0f, 720.0f});
    EXPECT_NEAR(1920.0, bottomRight.x, 1e-3);
    EXPECT_NEAR(1080.0, bottomRight.y, 1e-3);
}

TEST(canvas_content_transform_letterbox_centers_content)
{
    // 4:3 frame around 16:9 content: uniform 0.75 scale, centered vertically.
    const auto transform = computeContentTransform(QSize(1280, 720), QSize(960, 720),
                                                   ContentScaling::Letterbox);
    EXPECT_NEAR(0.75, transform.scale.x, 1e-6);
    EXPECT_NEAR(0.75, transform.scale.y, 1e-6);
    EXPECT_NEAR(0.0, transform.offset.x, 1e-6);
    EXPECT_NEAR(90.0, transform.offset.y, 1e-6);
}

TEST(canvas_content_transform_stretch_and_integer)
{
    // Stretch fills the frame on both axes independently.
    const auto stretch = computeContentTransform(QSize(1280, 720), QSize(1920, 1080),
                                                 ContentScaling::Stretch);
    EXPECT_NEAR(1.5, stretch.scale.x, 1e-6);
    EXPECT_NEAR(1.5, stretch.scale.y, 1e-6);

    // Integer scale only uses whole factors when upscaling (1.5x -> 1x, centered).
    const auto integerUp = computeContentTransform(QSize(1280, 720), QSize(1920, 1080),
                                                   ContentScaling::IntegerScale);
    EXPECT_NEAR(1.0, integerUp.scale.x, 1e-6);
    EXPECT_NEAR(320.0, integerUp.offset.x, 1e-6);
    EXPECT_NEAR(180.0, integerUp.offset.y, 1e-6);

    // ... and keeps the exact ratio when the frame is smaller than the content, so
    // the preview still fits instead of cropping.
    const auto integerDown = computeContentTransform(QSize(1280, 720), QSize(960, 720),
                                                     ContentScaling::IntegerScale);
    EXPECT_NEAR(0.75, integerDown.scale.x, 1e-6);
    EXPECT_NEAR(0.75, integerDown.scale.y, 1e-6);

    // Degenerate sizes fall back to identity instead of producing NaN/collapsed quads.
    const auto degenerate = computeContentTransform(QSize(0, 0), QSize(1920, 1080),
                                                    ContentScaling::Letterbox);
    EXPECT(degenerate.identity());
}

TEST(timeline_playhead_fraction)
{
    TimelineModel model;
    model.setTickRate(60);
    model.setLengthTicks(600);
    model.addTrack(QStringLiteral("Wave"), QColor());

    TimelineWidget view(&model, nullptr);
    view.resize(600, 300);

    view.setPlayhead(120);
    EXPECT_EQ(120, view.playhead());
    EXPECT_NEAR(120.0, view.playheadPosition(), 1e-9);

    // The preview clock reports a sub-tick fraction, so the marker can move between
    // tick boundaries (video-player smoothness).
    view.setPlayhead(120, 0.5);
    EXPECT_EQ(120, view.playhead());
    EXPECT_NEAR(120.5, view.playheadPosition(), 1e-9);

    // The final tick stays exact: nothing exists beyond the document length.
    view.setPlayhead(600, 0.9);
    EXPECT_EQ(600, view.playhead());
    EXPECT_NEAR(600.0, view.playheadPosition(), 1e-9);

    // Integer-only updates clear any stale fraction, and out-of-range ticks clamp.
    view.setPlayhead(300);
    EXPECT_NEAR(300.0, view.playheadPosition(), 1e-9);
    view.setPlayhead(-50);
    EXPECT_EQ(0, view.playhead());
    EXPECT_NEAR(0.0, view.playheadPosition(), 1e-9);
}
