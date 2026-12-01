#pragma once

// =============================================================================
// FontPreviewScene — the in-game Fonts module's specimen view on the canvas.
//
// Draws, inside the single Vulkan canvas frame:
//   * the selected FontSpec header (family, file, pixel size, weight, pixelArt,
//     line height, letter spacing),
//   * a live specimen for every one of the five shipped locales rendered through
//     the engine GameFont / FontLibrary (real glyph rasterization), including the
//     baseline/ascent/descent metrics and the letterSpacing addition,
//   * the locale coverage and usage tags, the fallback font and whether the TTF
//     is missing (then the renderer's embedded ASCII font is used instead so the
//     preview never goes blank).
//
// The engine caches fonts per (file, pixelSize); pixelArt is a rasterization
// option of the first load for a given size, so flipping the checkbox shows the
// difference immediately for a newly selected size but may keep the previous
// rasterization for an already cached size (documented limitation of the
// public FontLibrary API, see engine/include/vstg/gfx/Font.hpp).
// =============================================================================

#include <QSize>
#include <QString>

#include <string>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::gfx
{
    class GameFont;
}

namespace vstg::designer
{
    class LanguageManager;

    class FontPreviewScene final : public PreviewScene
    {
    public:
        explicit FontPreviewScene(const LanguageManager *i18n);

        // Copies the document (never keep ContentDatabase pointers in a scene).
        void setFont(const vstg::data::FontSpec &font, const QString &absoluteFile, bool fileExists);

        void clear();

        [[nodiscard]] bool hasFont() const { return hasFont_; }
        [[nodiscard]] bool fontLoaded() const { return gameFont_ != nullptr; }
        [[nodiscard]] QString lastFontError() const { return lastFontError_; }

        [[nodiscard]] QString previewName() const override;

        [[nodiscard]] QSize logicalSize() const override;

        [[nodiscard]] bool usesTimeline() const override { return false; }
        [[nodiscard]] int timelineLength() const override { return 1; }

        void onDetached() override;

        void onProjectReloaded() override;

        void draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                  double interpolation) override;

        [[nodiscard]] QString statusLine(int tick) const override;

    private:
        void ensureFont(const PreviewServices &services);

        void drawBackground(vstg::gfx::Renderer2D &renderer) const;

        void drawHeader(vstg::gfx::Renderer2D &renderer, float width) const;

        void drawSpecimen(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        void drawMetrics(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        void drawFooter(vstg::gfx::Renderer2D &renderer, float width, float height) const;

        [[nodiscard]] QString text(const char *key, const char *fallback) const;

        [[nodiscard]] QString displayName() const;

        const LanguageManager *i18n_{nullptr};
        vstg::data::FontSpec font_{};
        QString absoluteFile_{};
        bool hasFont_{false};
        bool fileExists_{false};

        mutable vstg::gfx::GameFont *gameFont_{nullptr};
        mutable std::string loadedFile_{};
        mutable int loadedPixelSize_{-1};
        mutable bool loadedPixelArt_{false};
        mutable bool loadAttempted_{false};
        mutable QString lastFontError_{};
    };
} // namespace vstg::designer
