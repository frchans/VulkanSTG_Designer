#include "vstg/stg/Simulation.hpp"

#include <algorithm>
#include <cmath>

#include "SimInternal.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::stg
{
    namespace
    {
        constexpr float kFullCircleDegrees = 360.0f;

        int emitterEndTick(const data::EmitterSpec &emitter)
        {
            return emitter.startTick + std::max(0, emitter.duration);
        }

        int waveInterval(const data::EmitterSpec &emitter) { return std::max(1, emitter.interval); }

        // Returns the angle offsets (radians) for a wave of `count` bullets.
        // ring: spread >= 360 divides the full circle (no overlapping bullet at the
        //       wrap point); a smaller spread is distributed inclusively from `angle`.
        // fan/aimed: the arc is centred on the base angle.
        void waveOffsets(data::EmitterType type, int count, float spreadDegrees, std::vector<float> &offsets)
        {
            offsets.clear();
            if (count <= 0) { return; }
            const float spread = radians(spreadDegrees);
            if (type == data::EmitterType::Ring)
            {
                if (spreadDegrees >= kFullCircleDegrees)
                {
                    for (int i = 0; i < count; ++i)
                    {
                        offsets.push_back(spread * static_cast<float>(i) / static_cast<float>(count));
                    }
                } else
                {
                    const float step = count > 1 ? spread / static_cast<float>(count - 1) : 0.0f;
                    for (int i = 0; i < count; ++i) { offsets.push_back(step * static_cast<float>(i)); }
                }
                return;
            }
            // fan / aimed: symmetric arc around the base angle.
            if (count == 1)
            {
                offsets.push_back(0.0f);
                return;
            }
            if (spreadDegrees >= kFullCircleDegrees)
            {
                for (int i = 0; i < count; ++i)
                {
                    offsets.push_back(spread * static_cast<float>(i) / static_cast<float>(count));
                }
                return;
            }
            const float step = spread / static_cast<float>(count - 1);
            const float start = -spread * 0.5f;
            for (int i = 0; i < count; ++i) { offsets.push_back(start + step * static_cast<float>(i)); }
        }
    } // namespace

    void PatternRuntime::setPattern(const data::DanmakuPattern &pattern)
    {
        pattern_ = pattern;
        reset();
    }

    void PatternRuntime::reset()
    {
        tick_ = 0;
        states_.assign(pattern_.emitters.size(), EmitterState{});
        for (std::size_t i = 0; i < pattern_.emitters.size(); ++i)
        {
            const data::EmitterSpec &emitter = pattern_.emitters[i];
            EmitterState &state = states_[i];
            state.wavesSpawned = 0;
            state.waveAngle = 0.0f;
            state.nextWaveTick = std::max(0, emitter.startTick);
            state.done = state.nextWaveTick > emitterEndTick(emitter);
        }
    }

    bool PatternRuntime::finished() const noexcept
    {
        if (pattern_.emitters.empty()) { return true; }
        for (const EmitterState &state: states_) { if (!state.done) { return false; } }
        return true;
    }

    void PatternRuntime::tick(const Vec2f &sourcePosition, const Vec2f *playerTarget, BulletSystem &bullets,
                              Rng &rng)
    {
        for (std::size_t i = 0; i < pattern_.emitters.size(); ++i)
        {
            const data::EmitterSpec &emitter = pattern_.emitters[i];
            EmitterState &state = states_[i];
            if (state.done) { continue; }
            if (tick_ < state.nextWaveTick) { continue; }
            spawnWave(emitter, state, sourcePosition, playerTarget, bullets, rng);
            ++state.wavesSpawned;
            state.waveAngle += radians(emitter.spinPerWave);
            state.nextWaveTick += waveInterval(emitter);
            if (state.nextWaveTick > emitterEndTick(emitter)) { state.done = true; }
        }
        ++tick_;
        if (pattern_.loop && !pattern_.emitters.empty() && finished())
        {
            // Looping patterns restart when every emitter has finished; the new
            // pass starts at tick 0 of the pattern timeline.
            reset();
        }
    }

    void PatternRuntime::spawnWave(const data::EmitterSpec &emitter, EmitterState &state,
                                   const Vec2f &sourcePosition, const Vec2f *playerTarget, BulletSystem &bullets,
                                   Rng &rng)
    {
        const Vec2f origin = sourcePosition + emitter.origin;

        const bool wantsAim = emitter.type == data::EmitterType::Aimed || emitter.aim == data::AimMode::Player;
        float baseAngle = radians(emitter.angle);
        if (wantsAim && playerTarget != nullptr)
        {
            // Aimed emitters are centred on the player plus the authored angle
            // offset ("centered on the player + angle" in the format spec).
            baseAngle = detail::headingTo(origin, *playerTarget) + radians(emitter.angle);
        }
        baseAngle += state.waveAngle;

        if (emitter.count <= 0) { return; }

        std::vector<float> offsets;
        waveOffsets(emitter.type, emitter.count, emitter.spread, offsets);

        const bool randomSpread = emitter.type == data::EmitterType::Random;
        const float halfSpread = std::max(0.0f, radians(emitter.spread)) * 0.5f;
        const float angleJitter = std::max(0.0f, radians(emitter.angleJitter));
        const float speedJitter = std::max(0.0f, emitter.speedJitter);

        for (int i = 0; i < emitter.count; ++i)
        {
            float angle = baseAngle;
            if (randomSpread)
            {
                // Uniform inside the spread arc, then the configured jitter.
                angle += rng.range(-halfSpread, halfSpread);
            } else { angle += offsets[static_cast<std::size_t>(i)]; }
            if (angleJitter > 0.0f) { angle += rng.range(-angleJitter, angleJitter); }

            float speed = emitter.speed;
            if (speedJitter > 0.0f) { speed += rng.range(-speedJitter, speedJitter); }

            data::BulletSpec spec = emitter.bullet;
            Bullet bullet;
            bullet.position = origin;
            bullet.angle = angle;
            bullet.speed = speed;
            bullet.velocity = detail::headingToVelocity(angle, speed);
            bullet.accel = emitter.accel;
            bullet.maxSpeed = std::max(0.0f, emitter.maxSpeed);
            bullet.angularVelocity = radians(emitter.angularVelocity);
            bullet.size = spec.size;
            bullet.hitbox = spec.hitbox;
            bullet.grazeRadius = spec.grazeRadius;
            bullet.lifetime = spec.lifetime > 0 ? spec.lifetime : 1;
            bullet.color = spec.color;
            bullet.sprite = std::move(spec.sprite);
            bullet.fromPlayer = false;
            bullet.rotation = 0.0f;
            bullet.age = 0;
            bullet.alive = true;
            bullets.spawn(bullet);
            if (bullets.full())
            {
                VSTG_LOG_WARN("pattern '%s': bullet capacity (%zu) reached; remaining bullets dropped",
                              pattern_.id.c_str(), BulletSystem::kMaxBullets);
                return;
            }
        }
    }
} // namespace vstg::stg
