#pragma once

// =============================================================================
// AdvancedBulletSim — deterministic in-canvas simulation for AdvancedBulletSpec.
//
// BulletPreview exposes setPattern/setShape/setMotion/setLaser/setSpellCard but
// no setAdvanced() in the engine contract, so the Bullet Designer renders
// advanced bullets itself. This class is pure simulation state (no renderer
// dependency): the canvas scene draws the bullets and overlays. seek() rebuilds
// from tick 0 so scrubbing is deterministic.
//
// Behaviour mirrored from the content model:
//   * AimMode::Player aims at the target; PlayerLead predicts target motion by
//     lead ticks x estimated velocity (the target can oscillate in the sandbox).
//   * count/spread fire a fan, speed/accel/maxSpeed/angularVelocity integrate
//     per tick (60 Hz), lifetime culls.
//   * splitAtTick spawns splitCount bullets with splitSpeed/splitSpread, using
//     splitShapeId for their visuals.
// =============================================================================

#include <cstdint>
#include <vector>

#include "vstg/core/Math.hpp"
#include "vstg/data/Types.hpp"

namespace vstg::designer::bullet
{
    struct AdvancedSimBullet
    {
        vstg::Vec2f position{};
        vstg::Vec2f previous{};
        float angleDegrees{0.0f};
        float speed{0.0f};
        int age{0};
        bool split{false};
    };

    class AdvancedBulletSim
    {
    public:
        struct ShapeRefs
        {
            const vstg::data::BulletShape *primary{nullptr};
            const vstg::data::BulletShape *split{nullptr};
        };

        AdvancedBulletSim();

        void setSpec(const vstg::data::AdvancedBulletSpec *spec, const ShapeRefs &shapes);

        void clear();

        void setSourcePosition(vstg::Vec2f position);

        void setTargetPosition(vstg::Vec2f position);

        void setTargetEnabled(bool enabled);

        // Makes the sandbox target oscillate horizontally so PlayerLead is visible.
        void setMovingTarget(bool moving, float amplitude = 220.0f, int periodTicks = 180);

        void restart();

        void seek(int tick);

        void advance(int ticks = 1);

        [[nodiscard]] int tick() const { return tick_; }
        [[nodiscard]] bool active() const { return spec_ != nullptr; }
        [[nodiscard]] const std::vector<AdvancedSimBullet> &bullets() const { return bullets_; }
        [[nodiscard]] vstg::Vec2f sourcePosition() const { return source_; }
        [[nodiscard]] bool targetEnabled() const { return targetEnabled_; }
        [[nodiscard]] bool movingTarget() const { return movingTarget_; }

        [[nodiscard]] vstg::Vec2f targetAt(int tick) const;

        [[nodiscard]] const vstg::data::BulletShape *shapeFor(const AdvancedSimBullet &bullet) const;

    private:
        void spawnInitial();

        void step();

        [[nodiscard]] double nextRandom();

        [[nodiscard]] double aimAngleDegrees(int bulletIndex, int count);

        const vstg::data::AdvancedBulletSpec *spec_{nullptr};
        ShapeRefs shapes_{};
        std::vector<AdvancedSimBullet> bullets_{};
        int tick_{0};
        vstg::Vec2f source_{480.0f, 160.0f};
        vstg::Vec2f target_{480.0f, 600.0f};
        bool targetEnabled_{true};
        bool movingTarget_{false};
        float oscillationAmplitude_{220.0f};
        int oscillationPeriod_{180};
        std::uint32_t rng_{0x51ED270Bu};
    };
} // namespace vstg::designer::bullet
