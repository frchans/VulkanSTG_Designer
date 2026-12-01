#include "vstg/stg/Simulation.hpp"

#include <algorithm>

#include "SimInternal.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::stg
{
    namespace
    {
        constexpr float kDefaultDelta = 1.0f / 60.0f;
    } // namespace

    void BulletSystem::clear() noexcept { bullets_.clear(); }

    void BulletSystem::spawn(const Bullet &bullet)
    {
        if (bullets_.size() >= kMaxBullets) { return; }
        bullets_.push_back(bullet);
        Bullet &stored = bullets_.back();
        stored.alive = true;
        stored.velocity = detail::headingToVelocity(stored.angle, stored.speed);
    }

    void BulletSystem::spawn(data::BulletSpec spec, Vec2f position, float angle, float speed, bool fromPlayer,
                             float rotation)
    {
        Bullet bullet;
        bullet.position = position;
        bullet.angle = angle;
        bullet.speed = speed;
        bullet.velocity = detail::headingToVelocity(angle, speed);
        bullet.size = spec.size;
        bullet.hitbox = spec.hitbox;
        bullet.grazeRadius = spec.grazeRadius;
        bullet.lifetime = spec.lifetime > 0 ? spec.lifetime : 1;
        bullet.color = spec.color;
        bullet.sprite = std::move(spec.sprite);
        bullet.fromPlayer = fromPlayer;
        bullet.rotation = rotation;
        bullet.age = 0;
        bullet.alive = true;
        spawn(bullet);
    }

    void BulletSystem::update(float deltaSeconds, const Rect &cullBounds, bool cull)
    {
        if (deltaSeconds <= 0.0f) { return; }
        // update() advances whole 60 Hz simulation ticks; sub-tick presentation
        // interpolation is a renderer concern. Always advance at least one tick so
        // callers passing tiny frame deltas still animate deterministically at the
        // requested tick count instead of silently freezing.
        int steps = static_cast<int>(std::floor(deltaSeconds / kDefaultDelta + 1.0e-5f));
        if (steps < 1) { steps = 1; }
        for (int i = 0; i < steps; ++i) { advanceOneTick(cullBounds, cull); }
    }

    void BulletSystem::advanceOneTick(const Rect &cullBounds, bool cull)
    {
        for (Bullet &bullet: bullets_)
        {
            if (!bullet.alive) { continue; }
            ++bullet.age;
            bullet.speed += bullet.accel;
            if (bullet.maxSpeed > 0.0f && bullet.speed > bullet.maxSpeed) { bullet.speed = bullet.maxSpeed; }
            bullet.angle += bullet.angularVelocity;
            bullet.rotation += bullet.angularVelocity;
            bullet.velocity = detail::headingToVelocity(bullet.angle, bullet.speed);
            bullet.position += bullet.velocity;

            if (bullet.lifetime > 0 && bullet.age >= bullet.lifetime)
            {
                bullet.alive = false;
                continue;
            }

            if (cull)
            {
                const float margin = std::max(8.0f, bullet.size);
                if (bullet.position.x < cullBounds.left() - margin ||
                    bullet.position.x > cullBounds.right() + margin ||
                    bullet.position.y < cullBounds.top() - margin ||
                    bullet.position.y > cullBounds.bottom() + margin) { bullet.alive = false; }
            }
        }
        removeDead();
    }

    void BulletSystem::removeDead()
    {
        bullets_.erase(std::remove_if(bullets_.begin(), bullets_.end(),
                                      [](const Bullet &bullet) { return !bullet.alive; }),
                       bullets_.end());
    }
} // namespace vstg::stg
