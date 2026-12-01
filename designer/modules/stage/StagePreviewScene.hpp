#pragma once

// =============================================================================
// StagePreviewScene — the Stage editor's view on the single Vulkan canvas.
//
// Thin adapter around vstg::preview::StagePreview (engine side): the scene owns
// no rendering code of its own, it rebuilds the engine simulation from the
// current (possibly unsaved) Stage document and forwards seek/advance/draw.
//
// Direct manipulation (UPGRADE_SPEC §1): the scene enables canvas pointer input
// and implements the selection/drag gesture on top of the engine's layout-aware
// rendering:
//   * press  -> StagePreview::pickEventAt() selects the event under the cursor
//              (timeline + inspector + canvas marker follow),
//   * drag   -> the event tick follows the mouse horizontally (in-place edit
//              for live feedback, one undo snapshot committed on release),
//   * release-> StageModule::endCanvasEventDrag() commits the gesture,
//   * double click -> focus the event inspector.
// Layout-aware sizing (UPGRADE_SPEC §2/§3): logicalSize() is the bounding box of
// the active GameConfig screen layout (playfield + sidebar) and the engine
// preview renders into that layout.
// =============================================================================

#include <QSize>
#include <QString>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"
#include "vstg/preview/Previews.hpp"

namespace vstg::designer
{
    class StageModule;

    class StagePreviewScene final : public PreviewScene
    {
    public:
        explicit StagePreviewScene(StageModule *module);

        [[nodiscard]] QString previewName() const override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return true; }

        [[nodiscard]] int timelineLength() const override;

        void onAttached(PreviewServices &services) override;

        void onDetached() override;

        void onProjectReloaded() override;

        void seek(int tick) override;

        void advance(int tick) override;

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

        // ---- direct canvas manipulation (UPGRADE_SPEC §1) ----------------------
        [[nodiscard]] bool wantsPointerInput() const override { return true; }

        [[nodiscard]] QString pointerHint() const override;

        void onPointerPress(const PreviewPointerEvent &event) override;

        void onPointerMove(const PreviewPointerEvent &event) override;

        void onPointerRelease(const PreviewPointerEvent &event) override;

        void onPointerDoubleClick(const PreviewPointerEvent &event) override;

        // Rebuild the simulation from the current document. Called by the module
        // after edits (the engine preview keeps its own copy of the stage).
        void refresh();

        // Drop the simulation (project closed / document deleted).
        void invalidate();

        // Editor overlay: marker for the selected timeline event.
        void setSelectedEvent(int index);

        // Engine hit test (event index under a canvas-space logical point, -1 if none).
        [[nodiscard]] int hitTestEvent(vstg::Vec2f logical) const;

        [[nodiscard]] bool valid() const { return valid_; }
        [[nodiscard]] QString lastError() const { return lastError_; }
        [[nodiscard]] const vstg::data::ScreenLayoutMetrics &layoutMetrics() const { return layoutMetrics_; }

    private:
        void rebuild();

        [[nodiscard]] QString trText(const char *key, const char *fallback) const;

        [[nodiscard]] int tickDeltaForPixels(float pixels) const;

        StageModule *module_{nullptr};
        PreviewServices services_{};
        vstg::preview::StagePreview preview_{};
        vstg::preview::PreviewOptions options_{};
        vstg::data::ScreenLayoutMetrics layoutMetrics_{};
        bool valid_{false};
        bool attached_{false};
        QString lastError_{};
        int lengthTicks_{5400};

        // Pointer gesture state. The document tick is only committed on release.
        bool dragging_{false};
        bool dragMoved_{false};
        int dragEventIndex_{-1};
        int dragStartTick_{0};
        int dragStartX_{0};
        int dragCurrentTick_{0};
    };
} // namespace vstg::designer
