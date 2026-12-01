#include "modules/bullet/AdvancedBulletSim.hpp"

#include <algorithm>
#include <cmath>

namespace vstg::designer::bullet
{
    namespace
    {
        constexpr double kPi = 3.14159265358979323846;

        double sinDegrees(double degrees) { return std::sin(degrees * kPi / 180.0); }
        double cosDegrees(double degrees) { return std::cos(degrees * kPi / 180.0); }
    } // namespace

    AdvancedBulletSim::AdvancedBulletSim() = default;

    void AdvancedBulletSim::setSpec(const vstg::data::AdvancedBulletSpec *spec,
                                    const ShapeRefs &shapes)
    {
        spec_ = spec;
        shapes_ = shapes;
        restart();
    }

    void AdvancedBulletSim::clear()
    {
        spec_ = nullptr;
        shapes_ = ShapeRefs{};
        bullets_.clear();
        tick_ = 0;
    }

    void AdvancedBulletSim::setSourcePosition(vstg::Vec2f position)
    {
        source_ = position;
        restart();
    }

    void AdvancedBulletSim::setTargetPosition(vstg::Vec2f position)
    {
        target_ = position;
        // Aimed specs fire at spawn time; re-seed so the aim follows the target.
        restart();
    }

    void AdvancedBulletSim::setTargetEnabled(bool enabled)
    {
        targetEnabled_ = enabled;
        restart();
    }

    void AdvancedBulletSim::setMovingTarget(bool moving, float amplitude, int periodTicks)
    {
        movingTarget_ = moving;
        oscillationAmplitude_ = std::max(0.0f, amplitude);
        oscillationPeriod_ = std::max(30, periodTicks);
        restart();
    }

    vstg::Vec2f AdvancedBulletSim::targetAt(int tick) const
    {
        if (!movingTarget_) return target_;
        const double phase = 2.0 * kPi * static_cast<double>(tick) /
                             static_cast<double>(oscillationPeriod_);
        return vstg::Vec2f{
            target_.x + oscillationAmplitude_ * static_cast<float>(std::sin(phase)),
            target_.y
        };
    }

    const vstg::data::BulletShape *AdvancedBulletSim::shapeFor(
        const AdvancedSimBullet &bullet) const { return bullet.split ? shapes_.split : shapes_.primary; }

    double AdvancedBulletSim::nextRandom()
    {
        rng_ = rng_ * 1664525u + 1013904223u;
        return static_cast<double>((rng_ >> 8) & 0xFFFFu) / 65535.0;
    }

    double AdvancedBulletSim::aimAngleDegrees(int bulletIndex, int count)
    {
        if (spec_ == nullptr) return 90.0;
        const vstg::data::AimMode aim = spec_->aim;
        double base = 90.0; // default: straight down (+Y is down in the playfield)
        switch (aim)
        {
            case vstg::data::AimMode::None:
            case vstg::data::AimMode::Fixed:
                base = 90.0;
                break;
            case vstg::data::AimMode::Random:
                base = nextRandom() * 360.0;
                break;
            case vstg::data::AimMode::Player:
            case vstg::data::AimMode::PlayerLead:
            {
                vstg::Vec2f aimPoint = targetEnabled_ ? targetAt(0) : target_;
                if (aim == vstg::data::AimMode::PlayerLead && targetEnabled_ && movingTarget_)
                {
                    // Predict the target's position leadTicks ahead using the analytic
                    // oscillation velocity, exactly what a lead shot needs.
                    const double phase = 0.0;
                    const double angularSpeed = 2.0 * kPi / static_cast<double>(oscillationPeriod_);
                    const double velocityX =
                            static_cast<double>(oscillationAmplitude_) * angularSpeed * std::cos(phase);
                    aimPoint.x += static_cast<float>(velocityX *
                                                     static_cast<double>(std::max(0, spec_->aimLeadTicks)));
                }
                const double dx = static_cast<double>(aimPoint.x - source_.x);
                const double dy = static_cast<double>(aimPoint.y - source_.y);
                base = std::atan2(dy, dx) * 180.0 / kPi;
                break;
            }
        }
        // Fan the burst across spread, then add the configured random aim spread.
        double offset = 0.0;
        if (count > 1)
        {
            offset = (static_cast<double>(bulletIndex) - (static_cast<double>(count) - 1.0) / 2.0) *
                     static_cast<double>(spec_->spread) / static_cast<double>(count - 1);
        }
        offset += (nextRandom() - 0.5) * static_cast<double>(spec_->aimSpread);
        return base + offset;
    }

    void AdvancedBulletSim::spawnInitial()
    {
        bullets_.clear();
        if (spec_ == nullptr) return;
        const int count = std::clamp(spec_->count, 1, 1024);
        bullets_.reserve(static_cast<size_t>(count + std::max(0, spec_->splitCount) * count));
        for (int index = 0; index < count; ++index)
        {
            AdvancedSimBullet bullet;
            bullet.position = source_;
            bullet.previous = source_;
            bullet.speed = spec_->speed;
            bullet.angleDegrees = static_cast<float>(aimAngleDegrees(index, count));
            bullet.age = 0;
            bullet.split = false;
            bullets_.push_back(bullet);
        }
    }

    void AdvancedBulletSim::restart()
    {
        tick_ = 0;
        rng_ = 0x51ED270Bu;
        spawnInitial();
    }

    void AdvancedBulletSim::seek(int tick)
    {
        restart();
        const int target = std::max(0, tick);
        for (int index = 0; index < target; ++index) { advance(1); }
    }

    void AdvancedBulletSim::advance(int ticks)
    {
        for (int index = 0; index < ticks; ++index)
        {
            step();
            ++tick_;
        }
    }

    void AdvancedBulletSim::step()
    {
        if (spec_ == nullptr) return;
        const int lifetime = std::max(1, spec_->lifetime);
        const size_t count = bullets_.size();
        // Integrate the existing bullets first; split bullets spawned during this
        // tick are appended and start moving on the next tick.
        std::vector<AdvancedSimBullet> spawned;
        for (size_t index = 0; index < count; ++index)
        {
            AdvancedSimBullet &bullet = bullets_[index];
            bullet.previous = bullet.position;
            bullet.age += 1;
            bullet.speed += spec_->accel;
            if (spec_->maxSpeed > 0.0f && bullet.speed > spec_->maxSpeed) { bullet.speed = spec_->maxSpeed; }
            if (bullet.speed < 0.0f) bullet.speed = 0.0f;
            bullet.angleDegrees += spec_->angularVelocity;
            bullet.position.x += static_cast<float>(cosDegrees(bullet.angleDegrees) * bullet.speed);
            bullet.position.y += static_cast<float>(sinDegrees(bullet.angleDegrees) * bullet.speed);

            if (!bullet.split && spec_->splitCount > 0 && spec_->splitAtTick > 0 &&
                bullet.age == spec_->splitAtTick)
            {
                const int splitCount = std::clamp(spec_->splitCount, 0, 1024);
                for (int splitIndex = 0; splitIndex < splitCount; ++splitIndex)
                {
                    AdvancedSimBullet child;
                    child.position = bullet.position;
                    child.previous = bullet.position;
                    child.angleDegrees =
                            bullet.angleDegrees +
                            (static_cast<float>(splitIndex) -
                             (static_cast<float>(splitCount) - 1.0f) / 2.0f) *
                            spec_->splitSpread / static_cast<float>(std::max(1, splitCount)) +
                            static_cast<float>((nextRandom() - 0.5) * 6.0);
                    child.speed = spec_->splitSpeed > 0.0f ? spec_->splitSpeed : bullet.speed * 0.7f;
                    child.age = 0;
                    child.split = true;
                    spawned.push_back(child);
                }
            }
        }
        // Cull expired bullets (split children inherit the remaining lifetime rule).
        bullets_.erase(std::remove_if(bullets_.begin(), bullets_.end(),
                                      [lifetime](const AdvancedSimBullet &bullet) { return bullet.age >= lifetime; }),
                       bullets_.end());
        bullets_.insert(bullets_.end(), spawned.begin(), spawned.end());
    }
} // namespace vstg::designer::bullet
