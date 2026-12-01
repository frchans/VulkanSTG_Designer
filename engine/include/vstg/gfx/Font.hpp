#pragma once

// =============================================================================
// UTF-8 text rendering for the game runtime and the Designer canvas.
//
// Backed by stb_truetype with a dynamic glyph atlas, so CJK / Hangul story text
// works without pre-baking character sets. Fonts are loaded from project files
// (Content/fonts/*.ttf|*.otf) and cached per (file, pixelSize).
//
// Public headers keep stb_truetype out of the API: all state lives behind pimpl.
// =============================================================================

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "vstg/core/Math.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::gfx
{
    struct FontRequest
    {
        std::filesystem::path file{}; // .ttf / .otf (TrueType or OpenType/CFF); .ttc face 0
        // Rasterized ascender-to-descender height in logical pixels (the same
        // definition stb_truetype uses), so lineHeight == pixelSize + line gap.
        // Text drawn at scale != 1 is filtered by the GPU; load another pixelSize
        // for crisp larger text (atlases are cached per (file, pixelSize)).
        int pixelSize{24};
        // Rasterize without anti-aliasing (coverage thresholded at 50%). The public
        // Renderer2D API exposes no sampler state, so nearest-neighbour filtering
        // is not selectable: integer positions stay crisp, non-integer scales are
        // still filtered by the renderer's fixed linear sampler.
        bool pixelArt{false};
        // Snap advances/ascent/descent to whole pixels (crisper HUD text); disable
        // for fractional, typographic advances. Rasterization itself is always the
        // stb_truetype anti-aliased (or pixelArt-thresholded) rasterizer.
        bool hinting{true};
    };

    // A loaded font with an on-demand glyph atlas. Rendering uses the renderer's
    // sprite pipeline, so text participates in the same draw order as everything
    // else (and only works between beginFrame()/endFrame()).
    //
    // Atlas: one 2048x2048 RGBA8 page is allocated lazily on the first drawn glyph;
    // glyphs rasterize on demand and upload once through updateTextureRegion(). A
    // second page is created when the first fills, after which the cache is cleared
    // and glyphs re-rasterize on demand (text may briefly re-rasterize; drawing
    // never crashes). Renderer2D has no texture-destroy hook, so atlas textures
    // live until the renderer shuts down.
    //
    // Text layout is CPU-only: valid()/error()/ascent()/descent()/lineHeight()/
    // measureText()/countLines()/hasGlyph() work without a Vulkan device. Drawing
    // requires the same Renderer2D that the owning FontLibrary was created with,
    // an active frame, and otherwise returns silently (drawWrappedText still
    // returns the measured box).
    class GameFont
    {
    public:
        GameFont();

        ~GameFont();

        GameFont(const GameFont &) = delete;

        GameFont &operator=(const GameFont &) = delete;

        GameFont(GameFont &&) noexcept;

        GameFont &operator=(GameFont &&) noexcept;

        [[nodiscard]] bool valid() const noexcept;

        [[nodiscard]] const std::string &error() const noexcept;

        // Vertical metrics in logical pixels: ascent/descent are positive distances
        // from the baseline, lineHeight == ascent + descent + line gap.
        [[nodiscard]] float lineHeight(float scale = 1.0f) const noexcept;

        [[nodiscard]] float ascent(float scale = 1.0f) const noexcept;

        [[nodiscard]] float descent(float scale = 1.0f) const noexcept;

        // Width of the widest visual line, in logical pixels. Explicit '\n' splits
        // lines; trailing spaces/tabs are ignored; tabs advance to 4-space stops.
        [[nodiscard]] float measureText(std::string_view utf8, float scale = 1.0f) const;

        // Number of visual lines when wrapped to maxWidth (0 = no wrapping).
        // 0 for empty text; a trailing '\n' does not add an empty line.
        [[nodiscard]] int countLines(std::string_view utf8, float scale, float maxWidth) const;

        // Draws one line at `position` (logical coordinates, baseline at top+ascent).
        // '\n' starts a new line, '\t' jumps to the next 4-space stop; '\r' is
        // ignored. No-op outside an active frame.
        void drawText(Renderer2D &renderer, std::string_view utf8, Vec2f position, Color color,
                      float scale = 1.0f) const;

        // Word-wraps at spaces; CJK glyphs may break anywhere (with basic kinsoku:
        // closing punctuation never starts a line, opening punctuation never ends
        // one). Returns the measured box, also when nothing was drawn.
        // lineSpacing multiplies the line-to-line advance (clamped to 0.1..10).
        Rect drawWrappedText(Renderer2D &renderer, std::string_view utf8, Vec2f position, float maxWidth,
                             Color color, float scale = 1.0f, float lineSpacing = 1.0f) const;

        void drawTextShadowed(Renderer2D &renderer, std::string_view utf8, Vec2f position, Color color,
                              float scale = 1.0f, Color shadow = Color{0.0f, 0.0f, 0.0f, 0.65f});

        [[nodiscard]] bool hasGlyph(std::uint32_t codepoint) const;

    private:
        friend class FontLibrary;
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };

    class FontLibrary
    {
    public:
        explicit FontLibrary(Renderer2D &renderer);

        ~FontLibrary();

        FontLibrary(const FontLibrary &) = delete;

        FontLibrary &operator=(const FontLibrary &) = delete;

        // Loads or returns a cached font. nullptr on failure (see lastError()).
        GameFont *load(const FontRequest &request);

        GameFont *load(const std::filesystem::path &file, int pixelSize, bool pixelArt = false);

        GameFont *find(const std::filesystem::path &file, int pixelSize) const;

        // Drops every cached atlas texture. Call after the renderer is shut down.
        void clear();

        [[nodiscard]] const std::string &lastError() const noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg::gfx
