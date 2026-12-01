#include "vstg/preview/DanmakuPreview.hpp"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <string>

#include "vstg/core/Log.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::preview
{
    namespace
    {
        constexpr double kTickSeconds = 1.0 / 60.0;
        constexpr std::uint64_t kPreviewSeed = 0x5EEDD00Dull;
    } // namespace

    struct DanmakuPreview::Impl
    {
        data::DanmakuPattern pattern{};
        stg::PatternRuntime runtime{};
        stg::BulletSystem bulletField{};
        Rng rng{kPreviewSeed};
        bool hasPattern{false};
        bool playing{true};
        float speed{1.0f};
        int tick{0};
        Vec2f source{480.0f, 180.0f};
        Vec2f target{480.0f, 600.0f};
        bool targetEnabled{true};
        double accumulator{0.0};

        void restartSimulation()
        {
            runtime.setPattern(pattern);
            bulletField.clear();
            rng.seed(kPreviewSeed);
            tick = 0;
            accumulator = 0.0;
        }

        void step()
        {
            // Keep a preview alive: restart a finished one-shot pattern once its last
            // bullet has left the field (restarting earlier would delete bullets that
            // are still flying and hide the pattern's motion).
            if (!pattern.loop && runtime.finished() && bulletField.activeCount() == 0) { restartSimulation(); }
            runtime.tick(source, targetEnabled ? &target : nullptr, bulletField, rng);
            // PatternRuntime only emits bullets; the preview owns integration, culling
            // and lifetime, exactly like GameSession does after its pattern phase.
            // (Missing this left every preview bullet frozen at the emitter origin.)
            bulletField.advanceOneTick();
            ++tick;
        }
    };

    DanmakuPreview::DanmakuPreview() : impl_(std::make_unique<Impl>()) {}

    DanmakuPreview::~DanmakuPreview() = default;

    void DanmakuPreview::setPattern(const data::DanmakuPattern &pattern, bool preserveRunningState)
    {
        impl_->pattern = pattern;
        impl_->hasPattern = true;
        impl_->restartSimulation();
        if (!preserveRunningState) { impl_->playing = true; }
    }

    bool DanmakuPreview::hasPattern() const noexcept { return impl_->hasPattern; }

    const data::DanmakuPattern &DanmakuPreview::document() const noexcept { return impl_->pattern; }

    void DanmakuPreview::restart()
    {
        impl_->restartSimulation();
        impl_->playing = true;
    }

    void DanmakuPreview::play() { impl_->playing = true; }
    void DanmakuPreview::pause() { impl_->playing = false; }
    void DanmakuPreview::togglePlay() { impl_->playing = !impl_->playing; }
    bool DanmakuPreview::playing() const noexcept { return impl_->playing; }

    void DanmakuPreview::update(double deltaSeconds)
    {
        if (!impl_->playing || !impl_->hasPattern || deltaSeconds <= 0.0) { return; }
        impl_->accumulator += deltaSeconds * static_cast<double>(impl_->speed);
        int steps = 0;
        while (impl_->accumulator >= kTickSeconds && steps < 16)
        {
            impl_->step();
            impl_->accumulator -= kTickSeconds;
            ++steps;
        }
        if (steps == 16)
        {
            // Long stalls/speeds must not spiral; drop the backlog.
            impl_->accumulator = 0.0;
        }
    }

    void DanmakuPreview::stepOnce()
    {
        if (!impl_->hasPattern) { return; }
        impl_->step();
    }

    void DanmakuPreview::setSpeed(float multiplier) { impl_->speed = clamp(multiplier, 0.1f, 8.0f); }

    float DanmakuPreview::speed() const noexcept { return impl_->speed; }
    int DanmakuPreview::tick() const noexcept { return impl_->tick; }
    std::size_t DanmakuPreview::bulletCount() const noexcept { return impl_->bulletField.activeCount(); }
    const stg::BulletSystem &DanmakuPreview::bullets() const noexcept { return impl_->bulletField; }
    stg::BulletSystem &DanmakuPreview::bullets() noexcept { return impl_->bulletField; }
    const stg::PatternRuntime &DanmakuPreview::runtime() const noexcept { return impl_->runtime; }
    stg::PatternRuntime &DanmakuPreview::runtime() noexcept { return impl_->runtime; }

    void DanmakuPreview::setSourcePosition(Vec2f position) { impl_->source = position; }
    Vec2f DanmakuPreview::sourcePosition() const noexcept { return impl_->source; }
    void DanmakuPreview::setTargetPosition(Vec2f position) { impl_->target = position; }
    void DanmakuPreview::setTargetEnabled(bool enabled) { impl_->targetEnabled = enabled; }
    bool DanmakuPreview::targetEnabled() const noexcept { return impl_->targetEnabled; }
    Vec2f DanmakuPreview::targetPosition() const noexcept { return impl_->target; }

    void DanmakuPreview::render(Renderer2D &renderer, AssetManager &assets, Rect viewport,
                                bool drawHelpers) const
    {
        if (viewport.w <= 1.0f || viewport.h <= 1.0f) { return; }
        const float scale = std::min(viewport.w / 960.0f, viewport.h / 720.0f);
        const float playfieldWidth = 960.0f * scale;
        const float playfieldHeight = 720.0f * scale;
        const float originX = viewport.x + (viewport.w - playfieldWidth) * 0.5f;
        const float originY = viewport.y + (viewport.h - playfieldHeight) * 0.5f;

        const auto toHost = [&](Vec2f logical)
        {
            return Vec2f{originX + logical.x * scale, originY + logical.y * scale};
        };

        renderer.drawRect(viewport, Color{0.02f, 0.015f, 0.04f, 1.0f});
        renderer.drawGradient(Rect{originX, originY, playfieldWidth, playfieldHeight},
                              Color{0.05f, 0.02f, 0.11f, 1.0f}, Color{0.10f, 0.04f, 0.16f, 1.0f});

        if (drawHelpers)
        {
            // Playfield grid.
            const Color gridColor{0.5f, 0.4f, 0.8f, 0.22f};
            for (int x = 0; x <= 960; x += 120)
            {
                const Vec2f top = toHost(Vec2f{static_cast<float>(x), 0.0f});
                const Vec2f bottom = toHost(Vec2f{static_cast<float>(x), 720.0f});
                renderer.drawLine(top, bottom, 1.0f, gridColor);
            }
            for (int y = 0; y <= 720; y += 120)
            {
                const Vec2f left = toHost(Vec2f{0.0f, static_cast<float>(y)});
                const Vec2f right = toHost(Vec2f{960.0f, static_cast<float>(y)});
                renderer.drawLine(left, right, 1.0f, gridColor);
            }
            renderer.drawRectOutline(Rect{originX, originY, playfieldWidth, playfieldHeight}, 1.0f,
                                     Color{0.8f, 0.6f, 1.0f, 0.55f});

            // Emitter source marker.
            const Vec2f source = toHost(impl_->source);
            renderer.drawRing(source, std::max(8.0f, 22.0f * scale), 2.0f,
                              Color{1.0f, 0.45f, 0.55f, 0.9f}, 36);
            renderer.drawLine(Vec2f{source.x - 6.0f, source.y}, Vec2f{source.x + 6.0f, source.y}, 1.0f,
                              Color{1.0f, 0.7f, 0.8f, 0.9f});
            renderer.drawLine(Vec2f{source.x, source.y - 6.0f}, Vec2f{source.x, source.y + 6.0f}, 1.0f,
                              Color{1.0f, 0.7f, 0.8f, 0.9f});

            // Player target marker.
            if (impl_->targetEnabled)
            {
                const Vec2f target = toHost(impl_->target);
                renderer.drawRing(target, std::max(6.0f, 16.0f * scale), 1.5f,
                                  Color{0.55f, 0.9f, 1.0f, 0.85f}, 32);
                renderer.drawCircle(target, std::max(1.5f, 2.5f * scale),
                                    Color{0.8f, 0.95f, 1.0f, 0.9f}, 12);
            }
        }

        // Bullets, transformed into the inset viewport.
        for (const stg::Bullet &bullet: impl_->bulletField.bullets())
        {
            if (!bullet.alive) continue;
            const gfx::TextureHandle texture = assets.load(bullet.sprite);
            const Vec2f position = toHost(bullet.position);
            const float diameter = std::max(2.0f, bullet.size * 1.8f * scale);
            renderer.drawSprite(texture, position, Vec2f{diameter, diameter}, bullet.color,
                                -bullet.angle);
        }

        if (drawHelpers)
        {
            std::string status = "tick " + std::to_string(impl_->tick) + "   bullets " +
                                 std::to_string(impl_->bulletField.activeCount());
            status += impl_->playing ? "   PLAYING" : "   PAUSED";
            char speedText[32]{};
            std::snprintf(speedText, sizeof(speedText), "   x%.2f", static_cast<double>(impl_->speed));
            status += speedText;
            renderer.drawText(status, Vec2f{viewport.x + 10.0f, viewport.y + 8.0f}, 1.0f,
                              Color{0.9f, 0.85f, 1.0f, 0.95f});
            if (!impl_->hasPattern)
            {
                renderer.drawText("no pattern loaded", Vec2f{viewport.x + 10.0f, viewport.y + 24.0f},
                                  1.0f, Color{1.0f, 0.5f, 0.6f, 0.9f});
            }
        }
    }
} // namespace vstg::preview
