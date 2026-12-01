#pragma once

// =============================================================================
// DanmakuPreviewScene — the Danmaku editor's view on the single Vulkan canvas.
//
// Adapter around vstg::preview::BulletPreview in pattern mode. The module edits
// the in-memory ContentDatabase directly, so rebuilding the preview from the
// current pattern id always reflects unsaved edits; the scene keeps a short
// placeholder for "no project / no pattern" states instead of a blank frame.
//
// Direct manipulation (UPGRADE_SPEC §1): canvas pointer input is enabled for the
// preview sandbox only. Clicking/dragging inside the playfield moves the aim
// target marker and enables aimed emitters so they follow the mouse; a double
// click toggles the target. Nothing is written to the DanmakuPattern document.
// =============================================================================

#include <QSize>
#include <QString>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/preview/Previews.hpp"

namespace vstg::designer
{
    class DanmakuModule;

    class DanmakuPreviewScene final : public PreviewScene
    {
    public:
        explicit DanmakuPreviewScene(DanmakuModule *module);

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

        void refresh();

        void invalidate();

        [[nodiscard]] bool valid() const { return valid_; }
        [[nodiscard]] QString lastError() const { return lastError_; }
        [[nodiscard]] bool targetEnabled() const { return targetEnabled_; }
        [[nodiscard]] vstg::Vec2f targetPosition() const { return target_; }
        [[nodiscard]] bool targetInitialized() const { return targetInitialized_; }

    private:
        void rebuild();

        void applyTarget();

        [[nodiscard]] QString trText(const char *key, const char *fallback) const;

        DanmakuModule *module_{nullptr};
        PreviewServices services_{};
        vstg::preview::BulletPreview preview_{};
        vstg::preview::PreviewOptions options_{};
        bool valid_{false};
        QString lastError_{};
        int lengthTicks_{3600};

        // Sandbox aim-target state (never persisted in the document).
        bool targetInitialized_{false};
        bool targetEnabled_{true};
        bool dragging_{false};
        vstg::Vec2f target_{480.0f, 590.0f};
    };
} // namespace vstg::designer
