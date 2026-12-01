#pragma once

// Internal helpers shared by the deterministic simulation components. Not
// installed; public headers never include this.

#include <cmath>

#include "vstg/core/Math.hpp"
#include "vstg/stg/Simulation.hpp"

namespace vstg::stg::detail
{
    // Content-space angles are degrees/radians measured counter-clockwise from +X
    // as documented in docs/ASSET_FORMATS.md. Because content space has +Y down,
    // the direction vector for an angle is (cos a, -sin a).
    inline Vec2f headingToDirection(float angleRadians) noexcept
    {
        return Vec2f{std::cos(angleRadians), -std::sin(angleRadians)};
    }

    inline Vec2f headingToVelocity(float angleRadians, float speed) noexcept
    {
        return headingToDirection(angleRadians) * speed;
    }

    // Converts a content-space vector into a content-space heading angle.
    inline float headingFromVector(Vec2f direction) noexcept { return std::atan2(-direction.y, direction.x); }

    inline float headingTo(Vec2f from, Vec2f to) noexcept { return headingFromVector(to - from); }

    inline float squaredDistance(Vec2f a, Vec2f b) noexcept
    {
        const Vec2f delta = a - b;
        return delta.x * delta.x + delta.y * delta.y;
    }
} // namespace vstg::stg::detail
