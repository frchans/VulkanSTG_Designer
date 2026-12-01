#pragma once

// Deterministic danmaku preview used by the Danmaku Editor. It is part of the
// engine library (not the editor) so other tools can reuse it.

#include <cstddef>
#include <memory>

#include "vstg/core/Math.hpp"
#include "vstg/data/Types.hpp"
#include "vstg/gfx/Renderer.hpp"
#include "vstg/stg/Simulation.hpp"

namespace vstg::preview
{
    class DanmakuPreview
    {
    public:
        DanmakuPreview();

        ~DanmakuPreview();

        DanmakuPreview(const DanmakuPreview &) = delete;

        DanmakuPreview &operator=(const DanmakuPreview &) = delete;

        void setPattern(const data::DanmakuPattern &pattern, bool preserveRunningState = true);

        [[nodiscard]] bool hasPattern() const noexcept;

        [[nodiscard]] const data::DanmakuPattern &document() const noexcept;

        void restart();

        void play();

        void pause();

        void togglePlay();

        [[nodiscard]] bool playing() const noexcept;

        // Advances the preview using wall-clock delta, scaled by speed(). Steps are
        // still discrete 60 Hz ticks; rendering may interpolate bullet position.
        void update(double deltaSeconds);

        // Advances exactly one tick regardless of play state.
        void stepOnce();

        void setSpeed(float multiplier);

        [[nodiscard]] float speed() const noexcept;

        [[nodiscard]] int tick() const noexcept;

        [[nodiscard]] std::size_t bulletCount() const noexcept;

        [[nodiscard]] const stg::BulletSystem &bullets() const noexcept;

        [[nodiscard]] stg::BulletSystem &bullets() noexcept;

        [[nodiscard]] const stg::PatternRuntime &runtime() const noexcept;

        [[nodiscard]] stg::PatternRuntime &runtime() noexcept;

        // Where the "enemy" shooting the pattern sits, in logical playfield space.
        void setSourcePosition(Vec2f position);

        [[nodiscard]] Vec2f sourcePosition() const noexcept;

        // Player target for aimed emitters. Inactive means no target.
        void setTargetPosition(Vec2f position);

        void setTargetEnabled(bool enabled);

        [[nodiscard]] bool targetEnabled() const noexcept;

        [[nodiscard]] Vec2f targetPosition() const noexcept;

        // Draws the playfield (grid, bullets, source/target markers) inset into the
        // supplied viewport rect. Uses logical coordinates of the playfield.
        void render(Renderer2D &renderer, AssetManager &assets, Rect viewport,
                    bool drawHelpers = true) const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace vstg::preview
