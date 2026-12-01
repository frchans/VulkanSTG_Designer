#pragma once

// =============================================================================
// BackgroundPreviewScene — live background preview on the single Vulkan canvas.
//
// Renders the selected Background exactly as the running game does, through
// vstg::render::drawStageBackground(): vertical gradient, deterministic scrolling
// star field and every authored BgLayer (texture, scroll, repeat, alpha, tint,
// scale, offset). Layer textures are loaded through the canvas' engine
// AssetManager, so the preview always shows the real project assets.
//
// A compact overlay reports the document name/id and the layer/star counts; the
// rest of the frame shows only game pixels so colours and scroll speeds can be
// judged in context. The scene advances on the canvas playback clock
// (60 ticks/second, 600-tick loop) so scroll speeds are visible while playing and
// scrub deterministically when the playhead is moved.
// =============================================================================

#include <QSize>
#include <QString>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer
{
    class LanguageManager;

    class BackgroundPreviewScene final : public PreviewScene
    {
    public:
        explicit BackgroundPreviewScene(const LanguageManager *i18n);

        // Copies the document (never keep ContentDatabase pointers in a scene).
        void setBackground(const vstg::data::Background &background);

        void clear();

        [[nodiscard]] bool hasBackground() const { return hasBackground_; }

        [[nodiscard]] QString previewName() const override;

        [[nodiscard]] QSize logicalSize() const override { return QSize(960, 720); }

        [[nodiscard]] bool usesTimeline() const override { return true; }
        [[nodiscard]] int timelineLength() const override { return 600; }

        void seek(int tick) override;
        void advance(int tick) override;

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

    private:
        void drawEmptyState(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        void drawFallbackGradient(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        void drawOverlay(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        [[nodiscard]] QString text(const char *key, const char *fallback) const;

        [[nodiscard]] QString displayName() const;

        const LanguageManager *i18n_{nullptr};
        vstg::data::Background background_{};
        bool hasBackground_{false};
        int tick_{0};
    };
} // namespace vstg::designer
