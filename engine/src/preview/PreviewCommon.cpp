#include "PreviewCommon.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

#include "vstg/core/Utf8.hpp"
#include "vstg/render/GameRenderer.hpp"

namespace vstg::preview::detail
{
    namespace
    {
        constexpr float kEmbeddedGlyphHeight = 8.0f; // Renderer2D::textLineHeight(1.0f)
        constexpr int kMaxFontPixelSize = 128;

        // Embedded 5x7 font scale that approximates the requested logical pixel size.
        [[nodiscard]] float embeddedScale(float pixelSize, float fontScale) noexcept
        {
            return clamp(pixelSize * fontScale / kEmbeddedGlyphHeight, 0.5f, 16.0f);
        }

        [[nodiscard]] const data::FontSpec *defaultFontSpec(const DrawContext &context)
        {
            if (context.content == nullptr) { return nullptr; }
            const data::ContentDatabase &database = *context.content;
            if (const data::GameConfig *config = database.findGameConfig(database.manifest().gameConfig);
                config != nullptr && !config->defaultFont.empty())
            {
                if (const data::FontSpec *spec = database.findFont(config->defaultFont)) { return spec; }
            }
            if (!database.fontIds().empty())
            {
                if (const data::FontSpec *spec = database.findFont(database.fontIds().front())) { return spec; }
            }
            return nullptr;
        }
    } // namespace

    float hash01(std::uint32_t value) noexcept
    {
        value ^= value >> 16u;
        value *= 0x7feb352du;
        value ^= value >> 15u;
        value *= 0x846ca68bu;
        value ^= value >> 16u;
        return static_cast<float>(value & 0x00FFFFFFu) / 16777215.0f;
    }

    Rect playfieldRect(const gfx::Renderer2D &renderer) noexcept
    {
        const int width = renderer.logicalWidth();
        const int height = renderer.logicalHeight();
        return Rect{
            0.0f, 0.0f, width > 0 ? static_cast<float>(width) : 960.0f,
            height > 0 ? static_cast<float>(height) : 720.0f
        };
    }

    Rect canvasRectFor(const data::ScreenLayoutMetrics &metrics) noexcept
    {
        return Rect{
            0.0f, 0.0f, metrics.canvasWidth > 0 ? static_cast<float>(metrics.canvasWidth) : 960.0f,
            metrics.canvasHeight > 0 ? static_cast<float>(metrics.canvasHeight) : 720.0f
        };
    }

    // ---- localized text ---------------------------------------------------------

    std::string resolveText(const data::LocalizedText &text, std::string_view locale) { return text.resolve(locale); }

    std::string resolveText(const data::LocalizedText &text, const DrawContext &context)
    {
        return text.resolve(context.locale);
    }

    const data::FontSpec *findFontSpec(const DrawContext &context, std::string_view fontId)
    {
        if (context.content == nullptr) { return nullptr; }
        if (!fontId.empty()) { if (const data::FontSpec *spec = context.content->findFont(fontId)) { return spec; } }
        return defaultFontSpec(context);
    }

    gfx::GameFont *loadFont(const DrawContext &context, std::string_view fontId, float pixelSize)
    {
        if (context.fonts == nullptr || context.content == nullptr) { return nullptr; }
        std::filesystem::path root;
        if (context.assets != nullptr && !context.assets->contentRoot().empty())
        {
            root = context.assets->contentRoot();
        } else { root = context.content->root(); }
        const int pixels = clamp(static_cast<int>(std::lround(std::max(1.0f, pixelSize))), 6,
                                 kMaxFontPixelSize);
        const data::FontSpec *spec = findFontSpec(context, fontId);
        // Follow the authored fallback chain (at most a few links) so a broken font
        // document still renders with the project's fallback font.
        for (int depth = 0; spec != nullptr && depth < 4; ++depth)
        {
            if (!spec->file.empty())
            {
                const std::filesystem::path file =
                        root.empty() ? std::filesystem::path(spec->file) : root / spec->file;
                if (gfx::GameFont *font = context.fonts->load(file, pixels, spec->pixelArt)) { return font; }
            }
            spec = spec->fallbackId.empty() ? nullptr : context.content->findFont(spec->fallbackId);
        }
        return nullptr;
    }

    float drawTextLine(const DrawContext &context, std::string_view fontId, std::string_view utf8,
                       Vec2f topLeft, float pixelSize, Color color)
    {
        if (context.renderer == nullptr || utf8.empty()) { return 0.0f; }
        if (gfx::GameFont *font = loadFont(context, fontId, pixelSize))
        {
            font->drawText(*context.renderer, utf8, topLeft, color, context.fontScale);
            return font->measureText(utf8, context.fontScale);
        }
        const float scale = embeddedScale(pixelSize, context.fontScale);
        context.renderer->drawText(utf8, topLeft, scale, color, true);
        return context.renderer->measureText(utf8, scale).x;
    }

    Vec2f measureText(const DrawContext &context, std::string_view fontId, std::string_view utf8,
                      float pixelSize)
    {
        if (utf8.empty()) { return Vec2f{0.0f, 0.0f}; }
        if (gfx::GameFont *font = loadFont(context, fontId, pixelSize))
        {
            return Vec2f{
                font->measureText(utf8, context.fontScale),
                font->lineHeight(context.fontScale)
            };
        }
        if (context.renderer == nullptr)
        {
            const float scale = embeddedScale(pixelSize, context.fontScale);
            return Vec2f{0.0f, gfx::Renderer2D::textLineHeight(scale)};
        }
        const float scale = embeddedScale(pixelSize, context.fontScale);
        const Vec2f measured = context.renderer->measureText(utf8, scale);
        return Vec2f{measured.x, gfx::Renderer2D::textLineHeight(scale)};
    }

    namespace
    {
        // Embedded-font word wrapper used when no TTF is available. Breaks at spaces
        // when possible and at code point boundaries otherwise (CJK has no spaces).
        Rect drawWrappedEmbeddedFallback(gfx::Renderer2D &renderer, std::string_view utf8, Vec2f position,
                                         float maxWidth, Color color, float scale)
        {
            const float lineHeight = gfx::Renderer2D::textLineHeight(scale);
            float cursorY = position.y;
            std::string line;
            float widest = 0.0f;
            int lines = 0;
            const auto commit = [&]()
            {
                if (line.empty()) { return; }
                renderer.drawText(line, Vec2f{position.x, cursorY}, scale, color, true);
                widest = std::max(widest, renderer.measureText(line, scale).x);
                cursorY += lineHeight;
                ++lines;
                line.clear();
            };
            std::size_t offset = 0;
            while (offset < utf8.size())
            {
                const core::Utf8Codepoint decoded = core::decode(utf8, offset);
                if (decoded.atEnd()) { break; }
                const std::string codepoint(utf8.substr(offset, decoded.length));
                offset += decoded.length;
                if (decoded.codepoint == '\n')
                {
                    commit();
                    continue;
                }
                if (decoded.codepoint == '\r') { continue; }
                if (decoded.codepoint == ' ' && line.empty()) { continue; }
                line += codepoint;
                if (renderer.measureText(line, scale).x > maxWidth && line.size() > codepoint.size())
                {
                    // Move the overflowing code point to the next line.
                    line.resize(line.size() - codepoint.size());
                    commit();
                    line = codepoint;
                }
            }
            commit();
            const float height = static_cast<float>(std::max(lines, 1)) * lineHeight;
            return Rect{position.x, position.y, widest, height};
        }
    } // namespace

    Rect drawTextWrapped(const DrawContext &context, std::string_view fontId, std::string_view utf8,
                         Vec2f topLeft, float maxWidth, float pixelSize, Color color)
    {
        if (context.renderer == nullptr || utf8.empty()) { return Rect{topLeft.x, topLeft.y, 0.0f, 0.0f}; }
        if (gfx::GameFont *font = loadFont(context, fontId, pixelSize))
        {
            return font->drawWrappedText(*context.renderer, utf8, topLeft, maxWidth, color,
                                         context.fontScale, 1.0f);
        }
        return drawWrappedEmbeddedFallback(*context.renderer, utf8, topLeft, maxWidth, color,
                                           embeddedScale(pixelSize, context.fontScale));
    }

    std::string truncateUtf8(std::string_view utf8, std::size_t maxCodepoints)
    {
        std::size_t offset = 0;
        std::size_t count = 0;
        while (offset < utf8.size() && count < maxCodepoints)
        {
            const core::Utf8Codepoint decoded = core::decode(utf8, offset);
            if (decoded.atEnd()) { break; }
            offset += decoded.length;
            ++count;
        }
        return std::string(utf8.substr(0, offset));
    }

    std::size_t codepointCount(std::string_view utf8) noexcept { return core::codepointCount(utf8); }

    // ---- backgrounds ------------------------------------------------------------

    void drawBackground(const DrawContext &context, const data::Background *background,
                        float scrollTicks, Rect playfield)
    {
        if (context.renderer == nullptr || context.assets == nullptr) { return; }
        render::drawStageBackground(background, *context.assets, *context.renderer, scrollTicks,
                                    playfield);
    }

    void drawBackground(const DrawContext &context, std::string_view backgroundId, float scrollTicks,
                        Rect playfield)
    {
        const data::Background *background = nullptr;
        if (context.content != nullptr && !backgroundId.empty())
        {
            background = context.content->findBackground(backgroundId);
        }
        drawBackground(context, background, scrollTicks, playfield);
    }

    // ---- screen UiElements ------------------------------------------------------

    namespace
    {
        // Fills a rect. Renderer2D has no rotation for rect primitives, so rotated
        // elements are drawn as a rotated unit-sprite quad; text inside them stays
        // upright because the glyph renderer has no rotated pass.
        void drawElementRect(gfx::Renderer2D &renderer, gfx::AssetManager &assets, Rect rect,
                             float rotationDegrees, Color color)
        {
            if (std::fabs(rotationDegrees) <= 0.01f || assets.builtinWhite() == gfx::kInvalidTexture)
            {
                renderer.drawRect(rect, color);
                return;
            }
            renderer.drawSprite(assets.builtinWhite(), rect.center(), Vec2f{rect.w, rect.h}, color,
                                radians(rotationDegrees));
        }

        void drawElementText(const DrawContext &context, const data::UiElement &element,
                             const std::string &text, Color color)
        {
            if (text.empty() || context.renderer == nullptr) { return; }
            const Vec2f measured = measureText(context, element.fontId, text, element.fontSize);
            const Rect rect = element.rect;
            if (measured.x > rect.w && rect.w > 1.0f)
            {
                drawTextWrapped(context, element.fontId, text, Vec2f{rect.x, rect.y}, rect.w,
                                element.fontSize, color);
                return;
            }
            drawTextLine(context, element.fontId, text,
                         Vec2f{
                             rect.x + (rect.w - measured.x) * 0.5f,
                             rect.y + (rect.h - measured.y) * 0.5f
                         },
                         element.fontSize, color);
        }
    } // namespace

    void drawUiElement(const DrawContext &context, const data::UiElement &element, bool hovered)
    {
        if (context.renderer == nullptr || context.assets == nullptr) { return; }
        gfx::Renderer2D &renderer = *context.renderer;
        gfx::AssetManager &assets = *context.assets;
        const std::string text = resolveText(element.text, context);
        const Color textColor = element.textColor;
        switch (element.kind)
        {
            case data::UiElementKind::Label:
                drawElementText(context, element, text, textColor);
                break;
            case data::UiElementKind::Button:
                drawElementRect(renderer, assets, element.rect, element.rotation,
                                hovered ? brighten(element.color, 1.25f) : element.color);
                renderer.drawRectOutline(element.rect, 1.5f,
                                         withAlpha(textColor, hovered ? 0.95f : 0.6f));
                drawElementText(context, element, text, textColor);
                break;
            case data::UiElementKind::Panel:
                drawElementRect(renderer, assets, element.rect, element.rotation, element.color);
                renderer.drawRectOutline(element.rect, 1.0f, withAlpha(textColor, 0.45f));
                drawElementText(context, element, text, textColor);
                break;
            case data::UiElementKind::Image:
                if (element.texture.empty())
                {
                    drawElementRect(renderer, assets, element.rect, element.rotation, element.color);
                    break;
                }
                renderer.drawSprite(assets.load(element.texture), element.rect.center(),
                                    Vec2f{element.rect.w, element.rect.h}, element.color,
                                    radians(element.rotation));
                break;
            case data::UiElementKind::Bar:
            {
                renderer.drawRect(element.rect, Color{0.0f, 0.0f, 0.0f, 0.55f});
                const float value = clamp(element.value, 0.0f, 1.0f);
                renderer.drawRect(Rect{
                                      element.rect.x, element.rect.y, element.rect.w * value,
                                      element.rect.h
                                  },
                                  element.barColor);
                renderer.drawRectOutline(element.rect, 1.0f, withAlpha(textColor, 0.6f));
                drawElementText(context, element, text, textColor);
                break;
            }
            case data::UiElementKind::Spacer:
                break;
        }
    }

    // ---- editor overlays --------------------------------------------------------

    void drawSafeArea(gfx::Renderer2D &renderer, Rect playfield, Color color)
    {
        const Rect safe{
            playfield.x + playfield.w * 0.05f, playfield.y + playfield.h * 0.05f,
            playfield.w * 0.9f, playfield.h * 0.9f
        };
        renderer.drawRectOutline(safe, 1.0f, color);
    }

    void drawGrid(gfx::Renderer2D &renderer, Rect playfield, float step, Color color)
    {
        const float clampedStep = clamp(step, 8.0f, 480.0f);
        for (float x = playfield.x; x <= playfield.right() + 0.5f; x += clampedStep)
        {
            renderer.drawLine(Vec2f{x, playfield.y}, Vec2f{x, playfield.bottom()}, 1.0f, color);
        }
        for (float y = playfield.y; y <= playfield.bottom() + 0.5f; y += clampedStep)
        {
            renderer.drawLine(Vec2f{playfield.x, y}, Vec2f{playfield.right(), y}, 1.0f, color);
        }
    }

    void drawStatusBar(gfx::Renderer2D &renderer, Rect playfield, std::string_view text)
    {
        constexpr float kBarHeight = 18.0f;
        const Rect bar{playfield.x, playfield.bottom() - kBarHeight, playfield.w, kBarHeight};
        renderer.drawRect(bar, Color{0.0f, 0.0f, 0.0f, 0.55f});
        renderer.drawText(text, Vec2f{bar.x + 8.0f, bar.y + 5.0f}, 1.0f,
                          Color{0.88f, 0.86f, 1.0f, 0.95f}, false);
    }

    void drawBadge(gfx::Renderer2D &renderer, Vec2f topLeft, std::string_view text, Color accent)
    {
        if (text.empty()) { return; }
        const Vec2f size = renderer.measureText(text, 1.0f);
        const Rect background{topLeft.x, topLeft.y, size.x + 12.0f, 16.0f};
        renderer.drawRect(background, Color{0.02f, 0.01f, 0.05f, 0.7f});
        renderer.drawRectOutline(background, 1.0f, withAlpha(accent, 0.75f));
        renderer.drawText(text, Vec2f{topLeft.x + 6.0f, topLeft.y + 4.0f}, 1.0f, accent, false);
    }

    void drawSourceMarker(gfx::Renderer2D &renderer, Vec2f position, float scale)
    {
        const float radius = std::max(8.0f, 22.0f * scale);
        renderer.drawRing(position, radius, 2.0f, Color{1.0f, 0.45f, 0.55f, 0.9f}, 36);
        renderer.drawLine(Vec2f{position.x - 6.0f, position.y}, Vec2f{position.x + 6.0f, position.y},
                          1.0f, Color{1.0f, 0.7f, 0.8f, 0.9f});
        renderer.drawLine(Vec2f{position.x, position.y - 6.0f}, Vec2f{position.x, position.y + 6.0f},
                          1.0f, Color{1.0f, 0.7f, 0.8f, 0.9f});
    }

    void drawTargetMarker(gfx::Renderer2D &renderer, Vec2f position, float scale)
    {
        const float radius = std::max(6.0f, 16.0f * scale);
        renderer.drawRing(position, radius, 1.5f, Color{0.55f, 0.9f, 1.0f, 0.85f}, 32);
        renderer.drawCircle(position, std::max(1.5f, 2.5f * scale), Color{0.8f, 0.95f, 1.0f, 0.9f}, 12);
    }

    Color stageEventColor(data::StageEventType type) noexcept
    {
        switch (type)
        {
            case data::StageEventType::Wave: return Color{0.35f, 0.85f, 1.0f, 1.0f};
            case data::StageEventType::Dialogue: return Color{1.0f, 0.9f, 0.45f, 1.0f};
            case data::StageEventType::Boss: return Color{1.0f, 0.35f, 0.45f, 1.0f};
            case data::StageEventType::Clear: return Color{0.45f, 1.0f, 0.65f, 1.0f};
            case data::StageEventType::Music: return Color{0.5f, 0.65f, 1.0f, 1.0f};
            case data::StageEventType::Effect: return Color{0.8f, 0.55f, 1.0f, 1.0f};
            case data::StageEventType::SpellCard: return Color{1.0f, 0.55f, 0.9f, 1.0f};
            case data::StageEventType::Wait: return Color{0.6f, 0.6f, 0.65f, 1.0f};
        }
        return Color::White;
    }

    float textureAspect(gfx::AssetManager &assets, gfx::TextureHandle texture,
                        float fallback) noexcept
    {
        const TextureInfo info = assets.info(texture);
        if (info.width <= 1 || info.height <= 0) { return fallback; }
        return static_cast<float>(info.width) / static_cast<float>(info.height);
    }

    // ---- bullet shapes ----------------------------------------------------------

    std::vector<Vec2f> shapeHull(const data::BulletShape &shape)
    {
        if (!shape.points.empty()) { return shape.points; }
        std::vector<Vec2f> points;
        const int sides = clamp(shape.sides, 3, 64);
        switch (shape.kind)
        {
            case data::ShapeKind::Polygon:
            {
                points.reserve(static_cast<std::size_t>(sides));
                for (int i = 0; i < sides; ++i)
                {
                    const float angle = -kPi * 0.5f + kTau * static_cast<float>(i) /
                                        static_cast<float>(sides);
                    points.push_back(Vec2f{std::cos(angle), std::sin(angle)});
                }
                break;
            }
            case data::ShapeKind::Star:
            {
                const float inner = clamp(shape.innerRadius > 0.0f ? shape.innerRadius : 0.45f, 0.05f, 0.95f);
                points.reserve(static_cast<std::size_t>(sides) * 2u);
                for (int i = 0; i < sides * 2; ++i)
                {
                    const float angle = -kPi * 0.5f + kPi * static_cast<float>(i) /
                                        static_cast<float>(sides);
                    const float radius = (i % 2 == 0) ? 1.0f : inner;
                    points.push_back(Vec2f{std::cos(angle) * radius, std::sin(angle) * radius});
                }
                break;
            }
            default:
                break;
        }
        return points;
    }

    void fillPolygon(gfx::Renderer2D &renderer, const std::vector<Vec2f> &points, Vec2f center,
                     float radius, float rotationRadians, Color color)
    {
        const std::size_t count = points.size();
        if (count < 3 || radius <= 0.0f) { return; }
        std::vector<Vec2f> world;
        world.reserve(count);
        const float cosine = std::cos(rotationRadians);
        const float sine = std::sin(rotationRadians);
        float minY = std::numeric_limits<float>::max();
        float maxY = std::numeric_limits<float>::lowest();
        for (const Vec2f &point: points)
        {
            const Vec2f scaled = point * radius;
            const Vec2f rotated{
                scaled.x * cosine - scaled.y * sine,
                scaled.x * sine + scaled.y * cosine
            };
            const Vec2f vertex = center + rotated;
            world.push_back(vertex);
            minY = std::min(minY, vertex.y);
            maxY = std::max(maxY, vertex.y);
        }
        constexpr float kRowStep = 1.5f;
        for (float y = minY; y <= maxY; y += kRowStep)
        {
            float crossings[128]{};
            int crossingCount = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const Vec2f &a = world[i];
                const Vec2f &b = world[(i + 1) % count];
                if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y))
                {
                    const float t = (y - a.y) / (b.y - a.y);
                    if (crossingCount < 128) { crossings[crossingCount++] = a.x + t * (b.x - a.x); }
                }
            }
            std::sort(crossings, crossings + crossingCount);
            for (int i = 0; i + 1 < crossingCount; i += 2)
            {
                const float left = crossings[i];
                const float right = crossings[i + 1];
                if (right > left) { renderer.drawRect(Rect{left, y, right - left, kRowStep}, color); }
            }
        }
    }

    void drawBulletShape(const DrawContext &context, const data::BulletShape &shape, Vec2f center,
                         float radiusScale, float rotationRadians, Color tint)
    {
        if (context.renderer == nullptr) { return; }
        gfx::Renderer2D &renderer = *context.renderer;
        const float radius = std::max(1.0f, shape.radius * radiusScale);
        Color color = scaledColor(shape.color, tint);
        // The public Renderer2D API has no blend-state override, so `additive` is
        // approximated by brightening the tint and adding a soft glow pass instead
        // of true additive blending. The authored flag still affects the preview.
        if (shape.additive)
        {
            color = brighten(color, 1.25f);
            renderer.drawCircle(center, radius * 1.45f, withAlpha(color, 0.10f * tint.a), 24);
        }
        const Color outlineColor = withAlpha(brighten(color, 2.2f), 0.9f * tint.a);
        switch (shape.kind)
        {
            case data::ShapeKind::Texture:
            {
                const gfx::TextureHandle texture =
                        context.assets != nullptr ? context.assets->load(shape.texture) : gfx::kInvalidTexture;
                if (texture != gfx::kInvalidTexture && context.assets != nullptr &&
                    context.assets->info(texture).width > 1)
                {
                    const float size = radius * 2.4f;
                    renderer.drawSprite(texture, center, Vec2f{size, size}, color, rotationRadians);
                } else
                {
                    // Missing texture: fall back to the authored color so the designer
                    // still shows the intended size/orientation.
                    renderer.drawCircle(center, radius, color, 32);
                    if (shape.outline > 0.0f) { renderer.drawRing(center, radius, shape.outline, outlineColor, 48); }
                }
                break;
            }
            case data::ShapeKind::Circle:
            {
                renderer.drawCircle(center, radius, color, 32);
                if (shape.outline > 0.0f) { renderer.drawRing(center, radius, shape.outline, outlineColor, 48); }
                break;
            }
            case data::ShapeKind::Ellipse:
            {
                if (context.assets != nullptr && context.assets->builtinCircle() != gfx::kInvalidTexture)
                {
                    renderer.drawSprite(context.assets->builtinCircle(), center,
                                        Vec2f{radius * 2.6f, radius * 1.5f}, color, rotationRadians);
                } else { renderer.drawCircle(center, radius, color, 32); }
                if (shape.outline > 0.0f) { renderer.drawRing(center, radius, shape.outline, outlineColor, 48); }
                break;
            }
            case data::ShapeKind::Polygon:
            case data::ShapeKind::Star:
            {
                const std::vector<Vec2f> hull = shapeHull(shape);
                if (hull.size() < 3)
                {
                    renderer.drawCircle(center, radius, color, 32);
                    break;
                }
                fillPolygon(renderer, hull, center, radius, rotationRadians, color);
                if (shape.outline > 0.0f)
                {
                    const float cosine = std::cos(rotationRadians);
                    const float sine = std::sin(rotationRadians);
                    for (std::size_t i = 0; i < hull.size(); ++i)
                    {
                        const Vec2f &a = hull[i];
                        const Vec2f &b = hull[(i + 1) % hull.size()];
                        const Vec2f ra{
                            a.x * radius * cosine - a.y * radius * sine,
                            a.x * radius * sine + a.y * radius * cosine
                        };
                        const Vec2f rb{
                            b.x * radius * cosine - b.y * radius * sine,
                            b.x * radius * sine + b.y * radius * cosine
                        };
                        renderer.drawLine(center + ra, center + rb, std::max(1.0f, shape.outline),
                                          outlineColor);
                    }
                }
                break;
            }
            case data::ShapeKind::Ring:
            {
                const float thickness = std::max(1.5f, shape.outline > 0.0f ? shape.outline : radius * 0.22f);
                renderer.drawRing(center, radius, thickness, color, 48);
                if (shape.additive)
                {
                    renderer.drawRing(center, radius * 1.08f, thickness * 0.5f,
                                      withAlpha(outlineColor, 0.5f * tint.a), 48);
                }
                break;
            }
            case data::ShapeKind::Capsule:
            {
                const Vec2f direction{std::cos(rotationRadians), std::sin(rotationRadians)};
                const Vec2f half = direction * (radius * 0.9f);
                const float thickness = radius * 1.1f;
                renderer.drawLine(center - half, center + half, thickness, color);
                renderer.drawCircle(center - half, thickness * 0.5f, color, 24);
                renderer.drawCircle(center + half, thickness * 0.5f, color, 24);
                if (shape.outline > 0.0f)
                {
                    renderer.drawLine(center - half, center + half,
                                      std::max(1.0f, shape.outline), outlineColor);
                }
                break;
            }
        }
    }
} // namespace vstg::preview::detail
