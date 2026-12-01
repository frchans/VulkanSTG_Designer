#include "vstg/preview/Previews.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ExprEval.hpp"
#include "PreviewCommon.hpp"
#include "vstg/core/Rng.hpp"
#include "vstg/stg/Simulation.hpp"

namespace vstg::preview
{
    namespace
    {
        constexpr std::uint64_t kPreviewSeed = 0x5EEDD00Dull;
        constexpr const char *kSeparator = " | "; // ASCII for the embedded pixel font
        constexpr int kMotionBulletCount = 9;
        constexpr float kMotionInitialSpeed = 2.6f;
        constexpr int kMotionTrailLength = 22;
        constexpr float kShapePreviewRadiusScale = 5.5f;

        enum class BulletMode { None, Pattern, Shape, Motion, Laser, SpellCard };

        [[nodiscard]] const char *bulletModeName(BulletMode mode) noexcept
        {
            switch (mode)
            {
                case BulletMode::None: return "none";
                case BulletMode::Pattern: return "pattern";
                case BulletMode::Shape: return "shape";
                case BulletMode::Motion: return "motion";
                case BulletMode::Laser: return "laser";
                case BulletMode::SpellCard: return "spellcard";
            }
            return "none";
        }

        [[nodiscard]] bool isBulletMode(BulletMode mode) noexcept { return mode != BulletMode::None; }

        // ---------------------------------------------------------------------------
        // Motion mode state
        // ---------------------------------------------------------------------------

        struct MotionDot
        {
            Vec2f position{};
            float speed{0.0f};
            float angle{0.0f}; // degrees
            float size{10.0f};
            int age{0};
            Color color{Color::White};
            std::vector<Vec2f> trail{};
        };

        constexpr std::array<Color, kMotionBulletCount> kMotionPalette{
            Color{1.0f, 0.35f, 0.40f, 1.0f}, Color{1.0f, 0.65f, 0.30f, 1.0f},
            Color{1.0f, 0.92f, 0.40f, 1.0f}, Color{0.55f, 1.0f, 0.55f, 1.0f},
            Color{0.40f, 0.95f, 1.0f, 1.0f}, Color{0.45f, 0.60f, 1.0f, 1.0f},
            Color{0.75f, 0.55f, 1.0f, 1.0f}, Color{1.0f, 0.55f, 0.90f, 1.0f},
            Color{1.0f, 0.80f, 0.75f, 1.0f},
        };

        // ---------------------------------------------------------------------------
        // Laser mode state
        // ---------------------------------------------------------------------------

        enum class LaserPhase { Warmup, Active, Cooldown };

        struct LaserFrame
        {
            LaserPhase phase{LaserPhase::Warmup};
            float phaseTick{0.0f};
            float progress{0.0f};
            float alpha{1.0f};
            float width{14.0f};
            float length{480.0f};
            float angle{0.0f}; // radians, screen space (+Y down)
        };

        [[nodiscard]] const char *laserPhaseName(LaserPhase phase) noexcept
        {
            switch (phase)
            {
                case LaserPhase::Warmup: return "warmup";
                case LaserPhase::Active: return "active";
                case LaserPhase::Cooldown: return "cooldown";
            }
            return "warmup";
        }

        [[nodiscard]] LaserFrame laserFrameAt(const data::LaserSpec &laser, Vec2f source, Vec2f target,
                                              bool targetEnabled, int tick, const data::BulletMotion *motion)
        {
            const int warmup = std::max(1, laser.warmupTicks);
            const int active = std::max(1, laser.activeTicks);
            const int cooldown = std::max(0, laser.cooldownTicks);
            const int total = warmup + active + cooldown;
            const int phaseTick = total > 0 ? std::abs(tick) % total : std::abs(tick);
            LaserFrame frame;
            frame.width = std::max(1.0f, laser.width);
            if (phaseTick < warmup)
            {
                frame.phase = LaserPhase::Warmup;
                frame.phaseTick = static_cast<float>(phaseTick);
                frame.progress = static_cast<float>(phaseTick) / static_cast<float>(warmup);
                frame.alpha = clamp(laser.warmupAlpha, 0.0f, 1.0f) * (0.3f + 0.7f * frame.progress);
                frame.width *= 0.45f + 0.55f * frame.progress;
            } else if (phaseTick < warmup + active)
            {
                frame.phase = LaserPhase::Active;
                frame.phaseTick = static_cast<float>(phaseTick - warmup);
                frame.progress = frame.phaseTick / static_cast<float>(active);
                frame.alpha = clamp(laser.color.a, 0.0f, 1.0f);
            } else
            {
                frame.phase = LaserPhase::Cooldown;
                frame.phaseTick = static_cast<float>(phaseTick - warmup - active);
                frame.progress = cooldown > 0 ? frame.phaseTick / static_cast<float>(cooldown) : 1.0f;
                frame.alpha = clamp(laser.color.a, 0.0f, 1.0f) * (1.0f - frame.progress);
            }
            frame.alpha = clamp(frame.alpha, 0.0f, 1.0f);
            frame.length = std::max(40.0f, laser.length + laser.lengthSpeed * frame.phaseTick);
            const float baseAngle = kPi * 0.5f; // authored lasers sweep downward by default
            switch (laser.kind)
            {
                case data::LaserKind::Straight:
                    frame.angle = baseAngle;
                    break;
                case data::LaserKind::Rotating:
                    frame.angle = baseAngle + radians(laser.rotateSpeed * frame.phaseTick);
                    break;
                case data::LaserKind::Sweeping:
                {
                    // Oscillate around the base direction; duration maps to two sweeps.
                    const float amplitude = radians(std::max(30.0f, std::fabs(laser.rotateSpeed) * 20.0f));
                    const float waves = 2.0f * kPi * frame.phaseTick / static_cast<float>(active);
                    frame.angle = baseAngle + amplitude * std::sin(waves);
                    break;
                }
                case data::LaserKind::Homing:
                {
                    if (targetEnabled)
                    {
                        const Vec2f toTarget = target - source;
                        frame.angle = std::atan2(toTarget.y, toTarget.x) +
                                      radians(laser.rotateSpeed * frame.phaseTick * 0.25f);
                    } else { frame.angle = baseAngle + radians(laser.rotateSpeed * frame.phaseTick); }
                    break;
                }
                case data::LaserKind::Bent:
                {
                    frame.angle = baseAngle + radians(laser.rotateSpeed * frame.phaseTick * 0.3f);
                    break;
                }
            }
            if (motion != nullptr && !motion->angleExpression.empty())
            {
                // Authored motion overrides the laser heading when it produces a value.
                ExprVariables variables{};
                variables.t = frame.phaseTick;
                variables.tick = static_cast<float>(tick);
                variables.angle = degrees(frame.angle);
                variables.x = source.x;
                variables.y = source.y;
                variables.playerX = target.x;
                variables.playerY = target.y;
                const ExprResult result = evaluateExpression(motion->angleExpression, variables);
                if (result.ok) { frame.angle = radians(result.value); }
            }
            return frame;
        }

        // ---------------------------------------------------------------------------
        // Spell card effects
        // ---------------------------------------------------------------------------

        struct SpellOverlay
        {
            float flash{0.0f};
            Vec2f shake{0.0f, 0.0f};
            Color tint{1.0f, 1.0f, 1.0f, 1.0f};
            float tintAlpha{0.0f};
            bool slowdown{false};
            float slowdownAlpha{0.0f};
        };

        [[nodiscard]] bool spellEffectIncludes(data::SpellEffectKind kind,
                                               data::SpellEffectKind wanted) noexcept
        {
            return kind == wanted || kind == data::SpellEffectKind::Combined;
        }

        [[nodiscard]] SpellOverlay spellOverlayAt(const data::SpellCard &spell, int tick)
        {
            SpellOverlay overlay;
            if (spell.effectKind == data::SpellEffectKind::None) { return overlay; }
            if (spellEffectIncludes(spell.effectKind, data::SpellEffectKind::Flash) && spell.flashTicks > 0 &&
                tick < spell.flashTicks)
            {
                overlay.flash = clamp(spell.flashStrength, 0.0f, 1.0f) *
                                (1.0f - static_cast<float>(tick) / static_cast<float>(spell.flashTicks));
            }
            if (spellEffectIncludes(spell.effectKind, data::SpellEffectKind::Shake) && spell.shakeTicks > 0 &&
                tick < spell.shakeTicks)
            {
                const float decay =
                        1.0f - static_cast<float>(tick) / static_cast<float>(spell.shakeTicks);
                const float phase = static_cast<float>(tick);
                overlay.shake = Vec2f{
                    spell.shakeStrength * decay * std::sin(phase * 2.9f),
                    spell.shakeStrength * decay * std::cos(phase * 4.1f)
                };
            }
            if (spellEffectIncludes(spell.effectKind, data::SpellEffectKind::Tint))
            {
                overlay.tint = spell.tint;
                overlay.tintAlpha = clamp(spell.tintAlpha, 0.0f, 1.0f);
            }
            if (spellEffectIncludes(spell.effectKind, data::SpellEffectKind::Slowdown) &&
                spell.slowdownTicks > 0 && tick < spell.slowdownTicks)
            {
                overlay.slowdown = true;
                overlay.slowdownAlpha =
                        0.8f * (1.0f - static_cast<float>(tick) / static_cast<float>(spell.slowdownTicks));
            }
            return overlay;
        }

        // ---------------------------------------------------------------------------
        // Shared drawing helpers
        // ---------------------------------------------------------------------------

        void drawBulletField(const detail::DrawContext &context, const stg::BulletSystem &bullets,
                             Vec2f offset, bool showTrails)
        {
            if (context.renderer == nullptr || context.assets == nullptr) { return; }
            gfx::Renderer2D &renderer = *context.renderer;
            for (const stg::Bullet &bullet: bullets.bullets())
            {
                if (!bullet.alive) { continue; }
                const Vec2f position = bullet.position + offset;
                const float diameter = std::max(2.0f, bullet.size * 1.8f);
                if (showTrails && bullet.speed > 0.01f)
                {
                    const Vec2f direction{std::cos(bullet.angle), std::sin(bullet.angle)};
                    renderer.drawLine(position, position - direction * (bullet.speed * 3.0f),
                                      std::max(1.0f, bullet.size * 0.3f),
                                      detail::withAlpha(bullet.color, 0.35f));
                }
                if (context.assets->ready())
                {
                    const gfx::TextureHandle texture = context.assets->load(bullet.sprite);
                    if (context.assets->info(texture).width > 1)
                    {
                        renderer.drawSprite(texture, position, Vec2f{diameter, diameter}, bullet.color,
                                            -bullet.angle);
                        continue;
                    }
                }
                renderer.drawCircle(position, diameter * 0.5f, bullet.color, 16);
            }
        }

        // Freezes/restarts a one-shot pattern once its bullets have left the field, so
        // the authoring sandbox keeps animating without accumulating infinite bullets.
        void ensurePatternRunning(const data::DanmakuPattern &pattern, stg::PatternRuntime &runtime,
                                  const stg::BulletSystem &bullets)
        {
            if (!pattern.loop && runtime.finished() && bullets.activeCount() == 0) { runtime.reset(); }
        }
    } // namespace

    // =============================================================================
    // BulletPreview::Impl
    // =============================================================================

    struct BulletPreview::Impl
    {
        const data::ContentDatabase *content{nullptr};
        BulletMode mode{BulletMode::None};
        int tick{0};

        data::DanmakuPattern pattern{};
        stg::PatternRuntime runtime{};
        stg::BulletSystem bulletField{};
        Rng rng{kPreviewSeed};

        data::BulletShape shape{};
        data::BulletMotion motion{};
        data::LaserSpec laser{};
        data::SpellCard spellCard{};
        data::BulletMotion laserMotion{};
        bool hasLaserMotion{false};

        std::vector<MotionDot> motionDots{};

        Vec2f source{480.0f, 180.0f};
        Vec2f target{480.0f, 600.0f};
        bool targetEnabled{true};
        bool showGrid{true};
        bool showTrails{true};

        void resetSimulation()
        {
            tick = 0;
            rng.seed(kPreviewSeed);
            bulletField.clear();
            runtime.setPattern(pattern);
            motionDots.clear();
            if (mode == BulletMode::Motion) { spawnMotionDots(); }
        }

        void spawnMotionDots()
        {
            motionDots.reserve(static_cast<std::size_t>(kMotionBulletCount));
            for (int i = 0; i < kMotionBulletCount; ++i)
            {
                MotionDot dot;
                dot.position = source;
                dot.speed = kMotionInitialSpeed;
                dot.angle = 360.0f * static_cast<float>(i) /
                            static_cast<float>(kMotionBulletCount);
                dot.size = 10.0f;
                dot.color = kMotionPalette[static_cast<std::size_t>(i) % kMotionPalette.size()];
                dot.trail.push_back(dot.position);
                motionDots.push_back(std::move(dot));
            }
        }

        [[nodiscard]] bool usesPattern() const noexcept
        {
            return mode == BulletMode::Pattern || mode == BulletMode::SpellCard;
        }

        void stepOnce()
        {
            switch (mode)
            {
                case BulletMode::Pattern:
                case BulletMode::SpellCard:
                {
                    ensurePatternRunning(pattern, runtime, bulletField);
                    runtime.tick(source, targetEnabled ? &target : nullptr, bulletField, rng);
                    bulletField.advanceOneTick();
                    break;
                }
                case BulletMode::Motion:
                    stepMotion();
                    break;
                case BulletMode::Laser:
                case BulletMode::Shape:
                case BulletMode::None:
                    break;
            }
            ++tick;
        }

        void stepMotion()
        {
            for (MotionDot &dot: motionDots)
            {
                ExprVariables variables{};
                variables.t = static_cast<float>(dot.age);
                variables.tick = static_cast<float>(tick);
                variables.speed = dot.speed;
                variables.angle = dot.angle;
                variables.x = dot.position.x;
                variables.y = dot.position.y;
                variables.playerX = target.x;
                variables.playerY = target.y;

                if (!motion.accelExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.accelExpression, variables);
                    if (result.ok) { dot.speed = clamp(dot.speed + clamp(result.value, -20.0f, 20.0f), -40.0f, 40.0f); }
                }
                if (!motion.speedExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.speedExpression, variables);
                    if (result.ok) { dot.speed = clamp(result.value, -40.0f, 40.0f); }
                }
                if (!motion.angleExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.angleExpression, variables);
                    if (result.ok) { dot.angle = result.value; }
                }
                if (!motion.sizeExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.sizeExpression, variables);
                    if (result.ok) { dot.size = clamp(result.value, 1.0f, 64.0f); }
                }
                Vec2f next = dot.position + Vec2f{
                                 std::cos(radians(dot.angle)),
                                 std::sin(radians(dot.angle))
                             } *
                             dot.speed;
                if (!motion.xExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.xExpression, variables);
                    if (result.ok) { next.x = clamp(result.value, -4000.0f, 5000.0f); }
                }
                if (!motion.yExpression.empty())
                {
                    const ExprResult result = evaluateExpression(motion.yExpression, variables);
                    if (result.ok) { next.y = clamp(result.value, -4000.0f, 5000.0f); }
                }
                dot.position = Vec2f{
                    clamp(next.x, -3000.0f, 4000.0f),
                    clamp(next.y, -3000.0f, 4000.0f)
                };
                dot.trail.push_back(dot.position);
                if (static_cast<int>(dot.trail.size()) > kMotionTrailLength) { dot.trail.erase(dot.trail.begin()); }
                ++dot.age;
            }
        }

        [[nodiscard]] LaserFrame currentLaserFrame() const
        {
            return laserFrameAt(laser, source, target, targetEnabled, tick,
                                hasLaserMotion ? &laserMotion : nullptr);
        }

        [[nodiscard]] std::string statusText() const
        {
            std::string status = bulletModeName(mode);
            status += kSeparator;
            status += "tick " + std::to_string(tick);
            switch (mode)
            {
                case BulletMode::Pattern:
                    status += kSeparator;
                    status += "pattern '" + pattern.id + "'";
                    status += kSeparator;
                    status += "bullets " + std::to_string(bulletField.activeCount());
                    break;
                case BulletMode::Shape:
                    status += kSeparator;
                    status += "shape '" + shape.id + "'";
                    status += kSeparator;
                    status += data::toString(shape.kind);
                    break;
                case BulletMode::Motion:
                    status += kSeparator;
                    status += "motion '" + motion.id + "'";
                    status += kSeparator;
                    status += "bullets " + std::to_string(motionDots.size());
                    break;
                case BulletMode::Laser:
                {
                    const LaserFrame frame = currentLaserFrame();
                    status += kSeparator;
                    status += "laser '" + laser.id + "'";
                    status += kSeparator;
                    status += "phase ";
                    status += laserPhaseName(frame.phase);
                    break;
                }
                case BulletMode::SpellCard:
                    status += kSeparator;
                    status += "spellcard '" + spellCard.id + "'";
                    status += kSeparator;
                    status += "bullets " + std::to_string(bulletField.activeCount());
                    status += kSeparator;
                    status += "effect ";
                    status += data::toString(spellCard.effectKind);
                    break;
                case BulletMode::None:
                    break;
            }
            return status;
        }
    };

    BulletPreview::BulletPreview() : impl_(std::make_unique<Impl>()) {}

    BulletPreview::~BulletPreview() = default;

    bool BulletPreview::setPattern(const data::ContentDatabase &content, std::string patternId,
                                   std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        const data::DanmakuPattern *document = content.findPattern(patternId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "pattern '" + patternId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->pattern = *document;
        impl_->mode = BulletMode::Pattern;
        impl_->resetSimulation();
        return true;
    }

    void BulletPreview::setPatternDocument(const data::DanmakuPattern &pattern)
    {
        impl_->pattern = pattern;
        impl_->mode = BulletMode::Pattern;
        impl_->resetSimulation();
    }

    bool BulletPreview::setShape(const data::ContentDatabase &content, std::string shapeId,
                                 std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        const data::BulletShape *document = content.findShape(shapeId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "shape '" + shapeId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->shape = *document;
        impl_->mode = BulletMode::Shape;
        impl_->resetSimulation();
        return true;
    }

    void BulletPreview::setShapeDocument(const data::BulletShape &shape)
    {
        impl_->shape = shape;
        impl_->mode = BulletMode::Shape;
        impl_->resetSimulation();
    }

    bool BulletPreview::setMotion(const data::ContentDatabase &content, std::string motionId,
                                  std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        const data::BulletMotion *document = content.findMotion(motionId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "motion '" + motionId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->motion = *document;
        impl_->mode = BulletMode::Motion;
        impl_->resetSimulation();
        return true;
    }

    void BulletPreview::setMotionDocument(const data::BulletMotion &motion)
    {
        impl_->motion = motion;
        impl_->mode = BulletMode::Motion;
        impl_->resetSimulation();
    }

    bool BulletPreview::setLaser(const data::ContentDatabase &content, std::string laserId,
                                 std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        const data::LaserSpec *document = content.findLaser(laserId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "laser '" + laserId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->laser = *document;
        impl_->hasLaserMotion = false;
        if (!document->motionId.empty())
        {
            if (const data::BulletMotion *motion = content.findMotion(document->motionId))
            {
                impl_->laserMotion = *motion;
                impl_->hasLaserMotion = true;
            }
        }
        impl_->mode = BulletMode::Laser;
        impl_->resetSimulation();
        return true;
    }

    void BulletPreview::setLaserDocument(const data::LaserSpec &laser)
    {
        impl_->laser = laser;
        impl_->hasLaserMotion = false;
        impl_->mode = BulletMode::Laser;
        impl_->resetSimulation();
    }

    bool BulletPreview::setSpellCard(const data::ContentDatabase &content, std::string spellCardId,
                                     std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        const data::SpellCard *document = content.findSpellCard(spellCardId);
        if (document == nullptr)
        {
            if (error != nullptr) { *error = "spell card '" + spellCardId + "' not found"; }
            return false;
        }
        impl_->content = &content;
        impl_->spellCard = *document;
        // The spell card renders its danmaku pattern when the referenced document
        // exists; effects-only spell cards are still previewable.
        if (const data::DanmakuPattern *pattern = content.findPattern(document->patternId))
        {
            impl_->pattern = *pattern;
        } else
        {
            impl_->pattern = data::DanmakuPattern{};
            impl_->pattern.id = document->patternId;
        }
        impl_->mode = BulletMode::SpellCard;
        impl_->resetSimulation();
        return true;
    }

    void BulletPreview::setSpellCardDocument(const data::SpellCard &spellCard)
    {
        impl_->spellCard = spellCard;
        impl_->pattern = data::DanmakuPattern{};
        impl_->pattern.id = spellCard.patternId;
        impl_->mode = BulletMode::SpellCard;
        impl_->resetSimulation();
    }

    void BulletPreview::clear()
    {
        if (impl_ == nullptr) { return; }
        impl_->content = nullptr;
        impl_->mode = BulletMode::None;
        impl_->pattern = data::DanmakuPattern{};
        impl_->shape = data::BulletShape{};
        impl_->motion = data::BulletMotion{};
        impl_->laser = data::LaserSpec{};
        impl_->spellCard = data::SpellCard{};
        impl_->laserMotion = data::BulletMotion{};
        impl_->hasLaserMotion = false;
        impl_->motionDots.clear();
        impl_->bulletField.clear();
        impl_->runtime.setPattern(impl_->pattern);
        impl_->tick = 0;
    }

    bool BulletPreview::valid() const
    {
        // Document-based setters deliberately work without a ContentDatabase, so
        // validity only depends on a mode being loaded.
        return impl_ != nullptr && isBulletMode(impl_->mode);
    }

    const data::ContentDatabase *BulletPreview::content() const { return impl_ != nullptr ? impl_->content : nullptr; }

    void BulletPreview::restart()
    {
        if (impl_ == nullptr || impl_->mode == BulletMode::None) { return; }
        impl_->resetSimulation();
    }

    void BulletPreview::seek(int tick)
    {
        if (impl_ == nullptr || impl_->mode == BulletMode::None) { return; }
        const int target = std::max(0, tick);
        if (target < impl_->tick) { impl_->resetSimulation(); }
        while (impl_->tick < target) { impl_->stepOnce(); }
    }

    void BulletPreview::advance(int tick)
    {
        if (impl_ == nullptr || impl_->mode == BulletMode::None || tick == 0) { return; }
        if (tick < 0)
        {
            seek(impl_->tick + tick);
            return;
        }
        for (int i = 0; i < tick; ++i) { impl_->stepOnce(); }
    }

    int BulletPreview::tick() const { return impl_ != nullptr ? impl_->tick : 0; }

    std::size_t BulletPreview::bulletCount() const
    {
        if (impl_ == nullptr) { return 0; }
        switch (impl_->mode)
        {
            case BulletMode::Pattern:
            case BulletMode::SpellCard:
                return impl_->bulletField.activeCount();
            case BulletMode::Motion:
                return impl_->motionDots.size();
            case BulletMode::Shape:
            case BulletMode::Laser:
                return 1;
            case BulletMode::None:
                break;
        }
        return 0;
    }

    void BulletPreview::setSourcePosition(Vec2f position) { if (impl_ != nullptr) { impl_->source = position; } }

    void BulletPreview::setTargetPosition(Vec2f position) { if (impl_ != nullptr) { impl_->target = position; } }

    void BulletPreview::setTargetEnabled(bool enabled) { if (impl_ != nullptr) { impl_->targetEnabled = enabled; } }

    void BulletPreview::setShowGrid(bool show) { if (impl_ != nullptr) { impl_->showGrid = show; } }

    void BulletPreview::setShowTrails(bool show) { if (impl_ != nullptr) { impl_->showTrails = show; } }

    void BulletPreview::draw(gfx::Renderer2D &renderer, gfx::AssetManager &assets,
                             gfx::FontLibrary &fonts, const PreviewOptions &options)
    {
        detail::DrawContext context{
            &renderer, &assets, &fonts, impl_->content, options.locale,
            options.fontScale
        };
        const Rect playfield = detail::playfieldRect(renderer);
        renderer.drawRect(playfield, Color{0.02f, 0.015f, 0.04f, 1.0f});
        renderer.drawGradient(playfield, Color{0.04f, 0.02f, 0.09f, 1.0f},
                              Color{0.09f, 0.045f, 0.16f, 1.0f});

        if (impl_->mode == BulletMode::None)
        {
            const Vec2f size = renderer.measureText("no bullet preview", 2.0f);
            renderer.drawText("no bullet preview",
                              Vec2f{(playfield.w - size.x) * 0.5f, (playfield.h - size.y) * 0.5f},
                              2.0f, Color{1.0f, 0.6f, 0.7f, 1.0f});
            return;
        }

        if (options.drawHelpers && impl_->showGrid)
        {
            detail::drawGrid(renderer, playfield, 80.0f, Color{0.55f, 0.45f, 0.85f, 0.18f});
        }

        switch (impl_->mode)
        {
            case BulletMode::Pattern:
            {
                drawBulletField(context, impl_->bulletField, Vec2f{0.0f, 0.0f}, impl_->showTrails);
                break;
            }
            case BulletMode::Shape:
            {
                const float pulse = 1.0f + 0.08f * std::sin(static_cast<float>(impl_->tick) * 0.1f);
                const float spin = radians(static_cast<float>(impl_->tick) * 2.0f);
                detail::drawBulletShape(context, impl_->shape,
                                        Vec2f{playfield.w * 0.5f, playfield.h * 0.48f},
                                        kShapePreviewRadiusScale * pulse, spin, Color::White);
                // Actual-size reference so authored radii stay readable.
                detail::drawBulletShape(context, impl_->shape,
                                        Vec2f{playfield.w * 0.5f, playfield.h * 0.84f}, 1.0f, spin,
                                        Color{1.0f, 1.0f, 1.0f, 0.85f});
                if (options.drawHelpers)
                {
                    char label[64]{};
                    std::snprintf(label, sizeof(label), "radius %.1f px", static_cast<double>(impl_->shape.radius));
                    detail::drawBadge(renderer, Vec2f{playfield.w * 0.5f + 40.0f, playfield.h * 0.78f},
                                      label, Color{0.9f, 0.85f, 1.0f, 1.0f});
                }
                break;
            }
            case BulletMode::Motion:
            {
                for (const MotionDot &dot: impl_->motionDots)
                {
                    if (impl_->showTrails && dot.trail.size() > 1)
                    {
                        for (std::size_t i = 1; i < dot.trail.size(); ++i)
                        {
                            const float alpha = static_cast<float>(i) /
                                                static_cast<float>(dot.trail.size()) * 0.55f;
                            renderer.drawLine(dot.trail[i - 1], dot.trail[i],
                                              std::max(1.0f, dot.size * 0.25f),
                                              detail::withAlpha(dot.color, alpha));
                        }
                    }
                    renderer.drawCircle(dot.position, std::max(2.0f, dot.size * 0.9f), dot.color, 20);
                    renderer.drawRing(dot.position, std::max(3.0f, dot.size * 1.15f), 1.0f,
                                      detail::withAlpha(dot.color, 0.5f), 20);
                }
                break;
            }
            case BulletMode::Laser:
            {
                const LaserFrame frame = impl_->currentLaserFrame();
                const Vec2f direction{std::cos(frame.angle), std::sin(frame.angle)};
                const Vec2f endpoint = impl_->source + direction * frame.length;
                Color color = detail::scaledColor(impl_->laser.color, Color::White);
                color.a *= frame.alpha;
                if (impl_->laser.kind == data::LaserKind::Bent)
                {
                    const Vec2f normal{-direction.y, direction.x};
                    const int segments = 16;
                    Vec2f previous = impl_->source;
                    for (int i = 1; i <= segments; ++i)
                    {
                        const float t = static_cast<float>(i) / static_cast<float>(segments);
                        const Vec2f point = impl_->source + direction * (frame.length * t) +
                                            normal * (std::sin(kPi * t) * frame.length * 0.18f);
                        renderer.drawLine(previous, point, frame.width * 1.8f,
                                          detail::withAlpha(color, 0.22f));
                        renderer.drawLine(previous, point, frame.width, color);
                        previous = point;
                    }
                } else
                {
                    renderer.drawLine(impl_->source, endpoint, frame.width * 1.8f,
                                      detail::withAlpha(color, 0.22f));
                    renderer.drawLine(impl_->source, endpoint, frame.width, color);
                    renderer.drawLine(impl_->source, endpoint, std::max(1.0f, frame.width * 0.32f),
                                      detail::withAlpha(Color::White, 0.75f * frame.alpha));
                }
                if (options.drawHelpers)
                {
                    // Warmup indicator: the beam path while the laser is charging.
                    if (frame.phase == LaserPhase::Warmup)
                    {
                        renderer.drawLine(impl_->source, endpoint, 1.0f,
                                          detail::withAlpha(impl_->laser.color, 0.5f));
                    }
                    const std::string phaseText =
                            std::string("phase ") + laserPhaseName(frame.phase) + "  " +
                            std::to_string(static_cast<int>(frame.progress * 100.0f)) + "%";
                    detail::drawBadge(renderer,
                                      Vec2f{playfield.w * 0.5f - 90.0f, playfield.y + 12.0f}, phaseText,
                                      Color{1.0f, 0.6f, 0.85f, 1.0f});
                }
                break;
            }
            case BulletMode::SpellCard:
            {
                const data::SpellCard &spell = impl_->spellCard;
                const SpellOverlay overlay = spellOverlayAt(spell, impl_->tick);
                // Spell background: authored tint/texture plus the shake offset.
                const Rect shifted{
                    playfield.x + overlay.shake.x - 16.0f,
                    playfield.y + overlay.shake.y - 16.0f, playfield.w + 32.0f,
                    playfield.h + 32.0f
                };
                renderer.drawGradient(shifted, Color{0.05f, 0.02f, 0.11f, 1.0f},
                                      Color{0.12f, 0.05f, 0.19f, 1.0f});
                if (!spell.backgroundTexture.empty() && assets.ready())
                {
                    const gfx::TextureHandle texture = assets.load(spell.backgroundTexture);
                    if (assets.info(texture).width > 1)
                    {
                        renderer.drawSprite(texture, shifted.center(), Vec2f{shifted.w, shifted.h},
                                            spell.backgroundTint, 0.0f);
                    }
                }
                drawBulletField(context, impl_->bulletField, overlay.shake, impl_->showTrails);
                if (overlay.tintAlpha > 0.0f)
                {
                    renderer.drawRect(playfield,
                                      detail::withAlpha(overlay.tint, overlay.tintAlpha));
                }
                if (overlay.slowdown)
                {
                    renderer.drawRect(playfield, Color{0.35f, 0.55f, 1.0f, 0.12f * overlay.slowdownAlpha});
                    detail::drawBadge(renderer, Vec2f{playfield.w - 140.0f, playfield.y + 12.0f},
                                      "SLOWDOWN", Color{0.6f, 0.85f, 1.0f, 1.0f});
                }
                if (!spell.overlayTexture.empty() && assets.ready())
                {
                    const gfx::TextureHandle texture = assets.load(spell.overlayTexture);
                    if (assets.info(texture).width > 1)
                    {
                        renderer.drawSprite(texture, playfield.center(), Vec2f{playfield.w, playfield.h},
                                            Color{1.0f, 1.0f, 1.0f, 0.75f}, 0.0f);
                    }
                }
                // Card name plate.
                const Rect plate{
                    (playfield.w - 640.0f) * 0.5f + overlay.shake.x, 16.0f + overlay.shake.y,
                    640.0f, 64.0f
                };
                renderer.drawRect(plate, Color{0.03f, 0.01f, 0.06f, 0.82f});
                renderer.drawRectOutline(plate, 1.5f, Color{1.0f, 0.55f, 0.85f, 0.9f});
                const std::string title = detail::resolveText(spell.name, context);
                const Vec2f titleSize = detail::measureText(context, std::string{}, title, 26.0f);
                detail::drawTextLine(context, std::string{}, title,
                                     Vec2f{plate.x + (plate.w - titleSize.x) * 0.5f, plate.y + 6.0f},
                                     26.0f, Color{1.0f, 0.9f, 0.98f, 1.0f});
                const std::string owner = detail::resolveText(spell.owner, context);
                if (!owner.empty())
                {
                    detail::drawTextLine(context, std::string{}, owner,
                                         Vec2f{plate.x + 14.0f, plate.y + 42.0f}, 16.0f,
                                         Color{0.85f, 0.75f, 0.95f, 0.9f});
                }
                const float ratio = spell.durationTicks > 0
                                        ? clamp(1.0f - static_cast<float>(impl_->tick) /
                                                static_cast<float>(spell.durationTicks),
                                                0.0f, 1.0f)
                                        : 1.0f;
                const Rect timeBar{plate.x + 150.0f, plate.bottom() - 16.0f, 470.0f, 7.0f};
                renderer.drawRect(timeBar, Color{0.0f, 0.0f, 0.0f, 0.6f});
                renderer.drawRect(Rect{timeBar.x, timeBar.y, timeBar.w * ratio, timeBar.h},
                                  Color{1.0f, 0.35f, 0.6f, 0.95f});
                renderer.drawRectOutline(timeBar.expanded(1.0f), 1.0f, Color{0.9f, 0.8f, 1.0f, 0.7f});
                const std::string hpText = "HP " + std::to_string(spell.hp);
                detail::drawTextLine(context, std::string{}, hpText,
                                     Vec2f{plate.right() - 90.0f, plate.bottom() - 28.0f}, 15.0f,
                                     Color{1.0f, 0.8f, 0.85f, 0.95f});
                if (overlay.flash > 0.0f) { renderer.drawRect(playfield, Color{1.0f, 1.0f, 1.0f, overlay.flash}); }
                break;
            }
            case BulletMode::None:
                break;
        }

        if (options.drawHelpers)
        {
            detail::drawSourceMarker(renderer, impl_->source, 1.0f);
            if (impl_->targetEnabled) { detail::drawTargetMarker(renderer, impl_->target, 1.0f); }
            detail::drawStatusBar(renderer, playfield, impl_->statusText());
        }
    }

    std::string BulletPreview::statusLine() const
    {
        if (impl_ == nullptr || !isBulletMode(impl_->mode)) { return "no bullet preview"; }
        return impl_->statusText();
    }
} // namespace vstg::preview
