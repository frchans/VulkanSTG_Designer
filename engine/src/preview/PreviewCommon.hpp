#pragma once

// =============================================================================
// Internal drawing helpers shared by the editor preview scenes.
//
// This header is a private implementation detail of engine/src/preview; it is
// not installed and not part of the public engine API. The helpers centralize
// the three things all previews must agree on:
//
//   * logical playfield geometry and editor-only overlays (safe area, grid,
//     status bar, source/target markers),
//   * localized text with the game font stack (FontLibrary/GameFont) and a
//     graceful fallback to the embedded 5x7 renderer when no TTF is available,
//   * background rendering through the same helper the game runtime uses,
//     plus the CPU polygon/shape drawing the bullet designer needs.
// =============================================================================

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "vstg/core/Math.hpp"
#include "vstg/data/ContentDatabase.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::preview::detail
{
    // Everything a preview needs to draw, captured per draw() call. Pointers are
    // non-owning and only valid for the duration of that call.
    struct DrawContext
    {
        gfx::Renderer2D *renderer{nullptr};
        gfx::AssetManager *assets{nullptr};
        gfx::FontLibrary *fonts{nullptr};
        const data::ContentDatabase *content{nullptr};
        std::string locale{"en"};
        float fontScale{1.0f};
    };

    // ---- colors -----------------------------------------------------------------

    [[nodiscard]] inline Color withAlpha(Color color, float alpha) noexcept
    {
        color.a *= clamp(alpha, 0.0f, 1.0f);
        return color;
    }

    [[nodiscard]] inline Color scaledColor(const Color &top, const Color &tint) noexcept
    {
        return Color{top.r * tint.r, top.g * tint.g, top.b * tint.b, top.a * tint.a};
    }

    [[nodiscard]] inline Color brighten(Color color, float amount) noexcept
    {
        color.r = clamp(color.r * amount, 0.0f, 1.0f);
        color.g = clamp(color.g * amount, 0.0f, 1.0f);
        color.b = clamp(color.b * amount, 0.0f, 1.0f);
        return color;
    }

    // Deterministic pseudo-random value in [0, 1] used for star fields and shake.
    [[nodiscard]] float hash01(std::uint32_t value) noexcept;

    // ---- playfield geometry -----------------------------------------------------

    // Logical playfield of the active renderer, falling back to the engine's
    // authored 960x720 space when the renderer has no logical size yet.
    [[nodiscard]] Rect playfieldRect(const gfx::Renderer2D &renderer) noexcept;

    // Canvas rect of a game screen layout (bounding box of playfield + sidebar).
    // Always at least 1x1 so drawing math never divides by zero.
    [[nodiscard]] Rect canvasRectFor(const data::ScreenLayoutMetrics &metrics) noexcept;

    // ---- localized text ---------------------------------------------------------

    [[nodiscard]] std::string resolveText(const data::LocalizedText &text, std::string_view locale);

    [[nodiscard]] std::string resolveText(const data::LocalizedText &text, const DrawContext &context);

    // Chromium fallback chain used when a document leaves fontId empty.
    [[nodiscard]] const data::FontSpec *findFontSpec(const DrawContext &context,
                                                     std::string_view fontId);

    // Loads (or returns a cached) game font at roughly `pixelSize` logical pixels.
    // Returns nullptr when no font file can be loaded; callers then use the
    // embedded renderer fallback of the draw helpers below.
    [[nodiscard]] gfx::GameFont *loadFont(const DrawContext &context, std::string_view fontId,
                                          float pixelSize);

    // Text drawing that automatically falls back to the embedded 5x7 renderer.
    // `pixelSize` is the requested logical size; `context.fontScale` multiplies it.
    float drawTextLine(const DrawContext &context, std::string_view fontId,
                       std::string_view utf8, Vec2f topLeft, float pixelSize, Color color);

    [[nodiscard]] Vec2f measureText(const DrawContext &context, std::string_view fontId,
                                    std::string_view utf8, float pixelSize);

    Rect drawTextWrapped(const DrawContext &context, std::string_view fontId,
                         std::string_view utf8, Vec2f topLeft, float maxWidth,
                         float pixelSize, Color color);

    // Truncates a UTF-8 string to at most `maxCodepoints` code points.
    [[nodiscard]] std::string truncateUtf8(std::string_view utf8, std::size_t maxCodepoints);

    [[nodiscard]] std::size_t codepointCount(std::string_view utf8) noexcept;

    // ---- backgrounds ------------------------------------------------------------

    void drawBackground(const DrawContext &context, const data::Background *background,
                        float scrollTicks, Rect playfield);

    void drawBackground(const DrawContext &context, std::string_view backgroundId, float scrollTicks,
                        Rect playfield);

    // ---- screen UiElements ------------------------------------------------------

    // Draws one ScreenSpec UiElement (label/button/panel/image/bar/spacer) with the
    // authored rect/rotation/colors/font. Shared by ScreenPreview and the
    // StagePreview sidebar HUD overlay so both render identically.
    void drawUiElement(const DrawContext &context, const data::UiElement &element, bool hovered);

    // ---- editor overlays --------------------------------------------------------

    void drawSafeArea(gfx::Renderer2D &renderer, Rect playfield, Color color);

    void drawGrid(gfx::Renderer2D &renderer, Rect playfield, float step, Color color);

    void drawStatusBar(gfx::Renderer2D &renderer, Rect playfield, std::string_view text);

    void drawBadge(gfx::Renderer2D &renderer, Vec2f topLeft, std::string_view text, Color accent);

    void drawSourceMarker(gfx::Renderer2D &renderer, Vec2f position, float scale);

    void drawTargetMarker(gfx::Renderer2D &renderer, Vec2f position, float scale);

    [[nodiscard]] Color stageEventColor(data::StageEventType type) noexcept;

    // Aspect ratio of a loaded texture, `fallback` when it is missing.
    [[nodiscard]] float textureAspect(gfx::AssetManager &assets, gfx::TextureHandle texture,
                                      float fallback) noexcept;

    // ---- bullet shapes ----------------------------------------------------------

    // Normalized [-1,1] hull for polygon/star shapes; empty for other kinds.
    [[nodiscard]] std::vector<Vec2f> shapeHull(const data::BulletShape &shape);

    // Fills a polygon whose normalized points are scaled by `radius` around
    // `center`. The Renderer2D API has no triangle primitive, so this scanlines the
    // polygon into thin rectangles (preview-only, tens of draw calls per shape).
    void fillPolygon(gfx::Renderer2D &renderer, const std::vector<Vec2f> &points, Vec2f center,
                     float radius, float rotationRadians, Color color);

    // Draws one bullet shape of any ShapeKind. `radiusScale` multiplies
    // shape.radius (the preview shows bullets enlarged); `tint` modulates the
    // authored color and alpha (fades, spell effects).
    void drawBulletShape(const DrawContext &context, const data::BulletShape &shape, Vec2f center,
                         float radiusScale, float rotationRadians, Color tint);
} // namespace vstg::preview::detail
