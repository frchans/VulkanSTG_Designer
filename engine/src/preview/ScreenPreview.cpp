#include "vstg/preview/Previews.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

#include "PreviewCommon.hpp"

namespace vstg::preview
{
    namespace
    {
        constexpr const char *kSeparator = " | "; // ASCII for the embedded pixel font

        [[nodiscard]] float fadeAlphaFor(int tick, int duration, float fadeInTicks, float fadeOutTicks)
        {
            float alpha = 1.0f;
            if (fadeInTicks > 0.0f && static_cast<float>(tick) < fadeInTicks)
            {
                alpha = std::min(alpha, static_cast<float>(tick) / fadeInTicks);
            }
            if (duration > 0 && fadeOutTicks > 0.0f)
            {
                const float remaining = static_cast<float>(duration - tick);
                if (remaining < fadeOutTicks) { alpha = std::min(alpha, remaining / fadeOutTicks); }
            }
            return clamp(alpha, 0.0f, 1.0f);
        }

        // Rotation-aware point-in-element test. The renderer draws rotated elements as
        // a quad around rect.center(); hit testing transforms the point back into the
        // unrotated element space, which is exact for the quad (the glyphs themselves
        // stay upright, but they never extend outside the authored rect).
        [[nodiscard]] bool elementContainsPoint(const data::UiElement &element, Vec2f point)
        {
            const float halfWidth = std::fabs(element.rect.w) * 0.5f;
            const float halfHeight = std::fabs(element.rect.h) * 0.5f;
            if (halfWidth <= 0.0f || halfHeight <= 0.0f) { return false; }
            const Vec2f relative = point - element.rect.center();
            const float angle = radians(element.rotation);
            const float cosine = std::cos(-angle);
            const float sine = std::sin(-angle);
            const Vec2f local{
                relative.x * cosine - relative.y * sine,
                relative.x * sine + relative.y * cosine
            };
            return std::fabs(local.x) <= halfWidth && std::fabs(local.y) <= halfHeight;
        }
    } // namespace

    // =============================================================================
    // ScreenPreview::Impl
    // =============================================================================

    struct ScreenPreview::Impl
    {
        const data::ContentDatabase *content{nullptr};
        std::string screenId{};
        int tick{0};
        int selectedElement{-1};
        int hoverElement{-1};
        data::GameScreenLayout layout{};

        [[nodiscard]] const data::ScreenSpec *screen() const
        {
            if (content == nullptr || screenId.empty()) { return nullptr; }
            return content->findScreen(screenId);
        }

        [[nodiscard]] data::ScreenLayoutMetrics metrics() const { return data::layoutMetrics(layout); }

        [[nodiscard]] int duration() const
        {
            const data::ScreenSpec *spec = screen();
            return spec != nullptr ? std::max(0, spec->autoAdvanceTicks) : 0;
        }

        [[nodiscard]] int elementCount() const
        {
            const data::ScreenSpec *spec = screen();
            return spec != nullptr ? static_cast<int>(spec->elements.size()) : 0;
        }

        [[nodiscard]] int clampTick(int value) const
        {
            if (value < 0) { return 0; }
            const int durationTicksValue = duration();
            if (durationTicksValue > 0) { return std::min(value, durationTicksValue); }
            return value;
        }

        void setIndex(int &slot, int index) const
        {
            if (index < 0 || index >= elementCount())
            {
                slot = -1;
                return;
            }
            slot = index;
        }
    };

    ScreenPreview::ScreenPreview() : impl_(std::make_unique<Impl>()) {}

    ScreenPreview::~ScreenPreview() = default;

    void ScreenPreview::setLayout(const data::GameScreenLayout &layout)
    {
        if (impl_ != nullptr) { impl_->layout = layout; }
    }

    data::ScreenLayoutMetrics ScreenPreview::layoutMetrics() const
    {
        return impl_ != nullptr ? impl_->metrics() : data::ScreenLayoutMetrics{};
    }

    bool ScreenPreview::setScreen(const data::ContentDatabase &content, std::string screenId,
                                  std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        clear();
        const data::ScreenSpec *spec = content.findScreen(screenId);
        if (spec == nullptr)
        {
            if (error != nullptr) { *error = "screen '" + screenId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->screenId = std::move(screenId);
        impl_->tick = 0;
        impl_->selectedElement = -1;
        impl_->hoverElement = -1;
        return true;
    }

    void ScreenPreview::clear()
    {
        if (impl_ == nullptr) { return; }
        impl_->content = nullptr;
        impl_->screenId.clear();
        impl_->tick = 0;
        impl_->selectedElement = -1;
        impl_->hoverElement = -1;
        // The layout is a canvas-level view setting, not part of the screen
        // document, so clearing the document keeps it.
    }

    bool ScreenPreview::valid() const { return impl_ != nullptr && impl_->screen() != nullptr; }

    const data::ScreenSpec *ScreenPreview::screen() const { return impl_ != nullptr ? impl_->screen() : nullptr; }

    const data::ContentDatabase *ScreenPreview::content() const { return impl_ != nullptr ? impl_->content : nullptr; }

    void ScreenPreview::restart() { if (impl_ != nullptr) { impl_->tick = 0; } }

    void ScreenPreview::seek(int tick)
    {
        if (impl_ == nullptr) { return; }
        impl_->tick = impl_->clampTick(tick);
    }

    void ScreenPreview::advance(int tick)
    {
        if (impl_ == nullptr) { return; }
        impl_->tick = impl_->clampTick(impl_->tick + tick);
    }

    int ScreenPreview::tick() const { return impl_ != nullptr ? impl_->tick : 0; }

    int ScreenPreview::durationTicks() const { return impl_ != nullptr ? impl_->duration() : 0; }

    void ScreenPreview::setSelectedElement(int index)
    {
        if (impl_ == nullptr) { return; }
        impl_->setIndex(impl_->selectedElement, index);
    }

    void ScreenPreview::setHovertElement(int index)
    {
        if (impl_ == nullptr) { return; }
        impl_->setIndex(impl_->hoverElement, index);
    }

    int ScreenPreview::pickElementAt(Vec2f logical) const
    {
        const data::ScreenSpec *spec = impl_ != nullptr ? impl_->screen() : nullptr;
        if (spec == nullptr) { return -1; }
        // Topmost = highest zOrder, document order breaks ties (same order the
        // draw pass uses, but the last drawn element wins the pick).
        int bestIndex = -1;
        int bestZOrder = 0;
        for (std::size_t i = 0; i < spec->elements.size(); ++i)
        {
            const data::UiElement &element = spec->elements[i];
            if (!element.visible || !elementContainsPoint(element, logical)) { continue; }
            const int index = static_cast<int>(i);
            if (bestIndex < 0 || element.zOrder > bestZOrder ||
                (element.zOrder == bestZOrder && index > bestIndex))
            {
                bestIndex = index;
                bestZOrder = element.zOrder;
            }
        }
        return bestIndex;
    }

    void ScreenPreview::draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets,
                             gfx::FontLibrary &fonts, const PreviewOptions &options)
    {
        const detail::DrawContext context{
            &renderer, &assets, &fonts, impl_->content, options.locale,
            options.fontScale
        };
        const data::ScreenLayoutMetrics metrics = impl_->metrics();
        const Rect canvas = detail::canvasRectFor(metrics);
        const Rect playfield = metrics.playfield;
        const data::ScreenSpec *spec = impl_->screen();
        if (spec == nullptr)
        {
            renderer.drawGradient(canvas, Color{0.03f, 0.02f, 0.08f, 1.0f},
                                  Color{0.10f, 0.04f, 0.16f, 1.0f});
            const Vec2f size = renderer.measureText("no screen preview", 2.0f);
            renderer.drawText("no screen preview",
                              Vec2f{(canvas.w - size.x) * 0.5f, (canvas.h - size.y) * 0.5f}, 2.0f,
                              Color{1.0f, 0.6f, 0.7f, 1.0f});
            return;
        }

        // Background: an explicit screen background (whole canvas), or (for
        // HUD-style screens) the startup stage's background rendered strictly
        // inside the layout playfield. No simulation runs here.
        if (spec->drawGameWorld && impl_->content != nullptr)
        {
            renderer.drawRect(canvas, Color{0.03f, 0.02f, 0.08f, 1.0f});
            const data::GameManifest &manifest = impl_->content->manifest();
            const data::Stage *startup = impl_->content->findStage(manifest.startupStage);
            const data::Background *background =
                    startup != nullptr ? impl_->content->findBackground(startup->background) : nullptr;
            detail::drawBackground(context, background, static_cast<float>(impl_->tick), playfield);
            renderer.drawRect(playfield, Color{0.0f, 0.0f, 0.0f, 0.45f});
        } else { detail::drawBackground(context, spec->background, static_cast<float>(impl_->tick), canvas); }

        // Stable z-order: authored zOrder first, document order as the tie break.
        std::vector<std::size_t> order(spec->elements.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
        {
            return spec->elements[a].zOrder < spec->elements[b].zOrder;
        });
        for (const std::size_t index: order)
        {
            const data::UiElement &element = spec->elements[index];
            if (!element.visible) { continue; }
            detail::drawUiElement(context, element, static_cast<int>(index) == impl_->hoverElement);
        }

        const float fade =
                fadeAlphaFor(impl_->tick, impl_->duration(), spec->fadeInTicks, spec->fadeOutTicks);
        if (fade < 0.999f) { renderer.drawRect(canvas, Color{0.0f, 0.0f, 0.0f, 1.0f - fade}); }

        if (options.drawSafeArea) { detail::drawSafeArea(renderer, playfield, Color{1.0f, 1.0f, 1.0f, 0.20f}); }
        if (!options.drawHelpers) { return; }

        // Selection / hover chrome is drawn after the fade so editor feedback is
        // never dimmed by the splash fade.
        for (std::size_t index = 0; index < spec->elements.size(); ++index)
        {
            const data::UiElement &element = spec->elements[index];
            const int elementIndex = static_cast<int>(index);
            if (elementIndex == impl_->selectedElement)
            {
                renderer.drawRectOutline(element.rect.expanded(3.0f), 2.0f,
                                         Color{1.0f, 0.85f, 0.30f, 0.95f});
                for (const Vec2f corner: {
                         Vec2f{element.rect.x, element.rect.y},
                         Vec2f{element.rect.right(), element.rect.y},
                         Vec2f{element.rect.x, element.rect.bottom()},
                         Vec2f{element.rect.right(), element.rect.bottom()}
                     })
                {
                    renderer.drawRect(Rect{corner.x - 3.0f, corner.y - 3.0f, 6.0f, 6.0f},
                                      Color{1.0f, 0.85f, 0.30f, 0.95f});
                }
                const std::string badge = "[" + std::to_string(index) + "] " + element.id;
                detail::drawBadge(renderer, Vec2f{element.rect.x, element.rect.y - 20.0f}, badge,
                                  Color{1.0f, 0.85f, 0.30f, 1.0f});
            } else if (elementIndex == impl_->hoverElement)
            {
                renderer.drawRectOutline(element.rect.expanded(2.0f), 1.0f,
                                         Color{0.65f, 0.90f, 1.0f, 0.75f});
            }
        }

        detail::drawStatusBar(renderer, canvas, statusLine());
    }

    std::string ScreenPreview::statusLine() const
    {
        const data::ScreenSpec *spec = impl_ != nullptr ? impl_->screen() : nullptr;
        if (spec == nullptr) { return "no screen preview"; }
        std::string status = "screen '" + spec->id + "' (" + std::string(data::toString(spec->kind)) +
                             ")";
        status += kSeparator;
        status += "tick " + std::to_string(impl_->tick);
        const int duration = impl_->duration();
        if (duration > 0) { status += " / " + std::to_string(duration); }
        status += kSeparator;
        status += "elements " + std::to_string(spec->elements.size());
        if (impl_->selectedElement >= 0 &&
            impl_->selectedElement < static_cast<int>(spec->elements.size()))
        {
            status += kSeparator;
            status += "selected '" +
                    spec->elements[static_cast<std::size_t>(impl_->selectedElement)].id + "'";
        }
        if (impl_->hoverElement >= 0 &&
            impl_->hoverElement < static_cast<int>(spec->elements.size()))
        {
            status += kSeparator;
            status += "hover '" + spec->elements[static_cast<std::size_t>(impl_->hoverElement)].id + "'";
        }
        return status;
    }
} // namespace vstg::preview
