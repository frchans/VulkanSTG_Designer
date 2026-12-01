#include "modules/background/BackgroundPreviewScene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "framework/i18n/LanguageManager.hpp"
#include "vstg/core/Math.hpp"
#include "vstg/gfx/Renderer.hpp"
#include "vstg/render/GameRenderer.hpp"

namespace vstg::designer
{
    namespace
    {
        using vstg::Color;
        using vstg::Rect;
        using vstg::Vec2f;

        QString asciiOnly(const QString &text)
        {
            for (const QChar character: text)
            {
                if (character.unicode() < 0x20 || character.unicode() > 0x7E) { return {}; }
            }
            return text;
        }

        float hash01(std::uint32_t seed)
        {
            std::uint32_t value = seed + 0x9E3779B9u;
            value ^= value >> 16u;
            value *= 0x7FEB352Du;
            value ^= value >> 15u;
            value *= 0x846CA68Bu;
            value ^= value >> 16u;
            return static_cast<float>(value & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
        }
    } // namespace

    BackgroundPreviewScene::BackgroundPreviewScene(const LanguageManager *i18n) : i18n_(i18n) {}

    QString BackgroundPreviewScene::text(const char *key, const char *fallback) const
    {
        const QString english = QString::fromUtf8(fallback);
        if (i18n_ == nullptr) { return english; }
        const QString translated = i18n_->translate(QString::fromUtf8(key), english);
        const QString ascii = asciiOnly(translated);
        return ascii.isEmpty() ? english : ascii;
    }

    QString BackgroundPreviewScene::displayName() const
    {
        const QString locale = i18n_ != nullptr ? i18n_->locale() : QStringLiteral("en");
        const QString localized =
                asciiOnly(QString::fromStdString(background_.name.resolve(locale.toStdString())));
        if (!localized.isEmpty()) { return localized; }
        const QString english = asciiOnly(QString::fromStdString(background_.name.resolve("en")));
        return english.isEmpty() ? QString::fromStdString(background_.id) : english;
    }

    void BackgroundPreviewScene::setBackground(const vstg::data::Background &background)
    {
        background_ = background;
        hasBackground_ = true;
    }

    void BackgroundPreviewScene::clear()
    {
        background_ = vstg::data::Background{};
        hasBackground_ = false;
        tick_ = 0;
    }

    QString BackgroundPreviewScene::previewName() const
    {
        return text("background.preview.name", "Background Preview");
    }

    void BackgroundPreviewScene::seek(int tick) { tick_ = std::max(0, tick); }

    void BackgroundPreviewScene::advance(int tick) { tick_ = std::max(0, tick); }

    void BackgroundPreviewScene::draw(vstg::gfx::Renderer2D &renderer, const PreviewServices &services,
                                      double interpolation)
    {
        (void) interpolation;
        // Author in the scene's own logical size: the canvas scales the scene into
        // the simulated frame, so reading the frame size here would scale twice.
        const QSize logical = logicalSize();
        const float width = static_cast<float>(logical.width());
        const float height = static_cast<float>(logical.height());
        if (!hasBackground_)
        {
            drawEmptyState(renderer, width, height);
            return;
        }
        if (services.assets != nullptr)
        {
            vstg::render::drawStageBackground(&background_, *services.assets, renderer,
                                              static_cast<float>(tick_),
                                              Rect{0.0f, 0.0f, width, height});
        } else { drawFallbackGradient(renderer, width, height); }
        drawOverlay(renderer, width, height);
    }

    void BackgroundPreviewScene::drawEmptyState(vstg::gfx::Renderer2D &renderer, float width,
                                                float height) const
    {
        drawFallbackGradient(renderer, width, height);
        const std::string message =
                text("background.preview.empty", "Select a background in the background library.")
                .toStdString();
        const Vec2f size = renderer.measureText(message, 1.6f);
        renderer.drawText(message, Vec2f{(width - size.x) * 0.5f, height * 0.5f}, 1.6f,
                          Color{0.85f, 0.87f, 0.95f, 0.9f});
    }

    void BackgroundPreviewScene::drawFallbackGradient(vstg::gfx::Renderer2D &renderer, float width,
                                                      float height) const
    {
        const Color top = hasBackground_
                              ? background_.topColor
                              : Color{0.03f, 0.02f, 0.08f, 1.0f};
        const Color bottom = hasBackground_
                                 ? background_.bottomColor
                                 : Color{0.10f, 0.04f, 0.16f, 1.0f};
        renderer.drawGradient(Rect{0.0f, 0.0f, width, height}, top, bottom);

        if (!hasBackground_) { return; }
        // Same deterministic star field as the engine renderer (used while the
        // texture asset manager is not ready yet, e.g. the very first frame).
        const int starCount = std::clamp(background_.starCount, 0, 400);
        const float scroll = static_cast<float>(tick_);
        for (int index = 0; index < starCount; ++index)
        {
            const float baseX = hash01(static_cast<std::uint32_t>(index) * 1664525u + 1013904223u);
            const float baseY = hash01(static_cast<std::uint32_t>(index) * 22695477u + 1u);
            const float speed =
                    0.4f + hash01(static_cast<std::uint32_t>(index) * 1103515245u + 12345u) * 1.4f;
            const float y = std::fmod(baseY * height + scroll * background_.starSpeed * speed * 0.1f,
                                      height);
            const float size =
                    1.0f + hash01(static_cast<std::uint32_t>(index) * 69069u + 7u) * 2.0f;
            renderer.drawRect(Rect{baseX * width, y, size, size}, background_.starColor);
        }
    }

    void BackgroundPreviewScene::drawOverlay(vstg::gfx::Renderer2D &renderer, float width,
                                             float height) const
    {
        (void) height;
        // Top-left identity card. Kept translucent and compact so the background
        // itself stays the focus; the canvas paints its own transport overlay in
        // the corners, so this card keeps clear of them. Text uses integer-ish
        // scales because the canvas may downscale the frame (the embedded 5x7
        // font loses rows under bilinear minification at ~1.1x).
        const Rect card{16.0f, 16.0f, std::min(width - 32.0f, 360.0f), 86.0f};
        renderer.drawRect(card, Color{0.01f, 0.015f, 0.04f, 0.70f});
        renderer.drawRectOutline(card, 1.0f, Color{0.55f, 0.60f, 0.90f, 0.35f});
        renderer.drawText(displayName().toStdString(), Vec2f{card.x + 12.0f, card.y + 8.0f}, 2.0f,
                          Color{0.96f, 0.97f, 1.0f, 0.96f});
        const std::string idLine = "id: " + background_.id;
        renderer.drawText(idLine, Vec2f{card.x + 12.0f, card.y + 32.0f}, 1.5f,
                          Color{0.66f, 0.72f, 0.90f, 0.9f});

        const QString layerCount = QString::number(background_.layers.size());
        const QString starCount = QString::number(std::clamp(background_.starCount, 0, 400));
        const QString meta = QStringLiteral("tick %1  |  stars %2  |  layers %3")
                .arg(tick_)
                .arg(starCount)
                .arg(layerCount);
        renderer.drawText(meta.toStdString(), Vec2f{card.x + 12.0f, card.y + 54.0f}, 1.5f,
                          Color{0.62f, 0.68f, 0.86f, 0.9f});
    }

    QString BackgroundPreviewScene::statusLine(int tick) const
    {
        if (!hasBackground_)
        {
            return text("background.preview.noSelection", "Backgrounds: no background selected");
        }
        return QStringLiteral("%1 | %2 | stars %3 | layers %4 | tick %5")
                .arg(QString::fromStdString(background_.id), displayName())
                .arg(std::clamp(background_.starCount, 0, 400))
                .arg(background_.layers.size())
                .arg(tick);
    }
} // namespace vstg::designer
