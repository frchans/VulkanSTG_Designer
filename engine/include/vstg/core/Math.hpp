#pragma once

// Small, dependency-free 2D math types used throughout the engine and content.
// Angles are radians in the runtime; authored JSON uses degrees and the data
// loader converts at load time.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace vstg
{
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kTau = 6.28318530717958647692f;

    inline constexpr float radians(float degrees) noexcept { return degrees * (kPi / 180.0f); }
    inline constexpr float degrees(float radians) noexcept { return radians * (180.0f / kPi); }

    template<typename T>
    struct Vec2
    {
        T x{};
        T y{};

        constexpr Vec2() = default;

        constexpr Vec2(T xx, T yy) : x(xx), y(yy) {}

        constexpr Vec2 operator+(const Vec2 &o) const noexcept { return {x + o.x, y + o.y}; }
        constexpr Vec2 operator-(const Vec2 &o) const noexcept { return {x - o.x, y - o.y}; }
        constexpr Vec2 operator*(T s) const noexcept { return {x * s, y * s}; }
        constexpr Vec2 operator/(T s) const noexcept { return {x / s, y / s}; }
        constexpr Vec2 operator-() const noexcept { return {-x, -y}; }

        Vec2 &operator+=(const Vec2 &o) noexcept
        {
            x += o.x;
            y += o.y;
            return *this;
        }

        Vec2 &operator-=(const Vec2 &o) noexcept
        {
            x -= o.x;
            y -= o.y;
            return *this;
        }

        Vec2 &operator*=(T s) noexcept
        {
            x *= s;
            y *= s;
            return *this;
        }

        Vec2 &operator/=(T s) noexcept
        {
            x /= s;
            y /= s;
            return *this;
        }

        constexpr bool operator==(const Vec2 &o) const noexcept { return x == o.x && y == o.y; }
        constexpr bool operator!=(const Vec2 &o) const noexcept { return !(*this == o); }

        [[nodiscard]] T lengthSquared() const noexcept { return x * x + y * y; }
        [[nodiscard]] T length() const noexcept { return std::sqrt(lengthSquared()); }

        [[nodiscard]] Vec2 normalized() const noexcept
        {
            const T len = length();
            return len > T{0} ? Vec2{x / len, y / len} : Vec2{};
        }

        [[nodiscard]] Vec2 rotated(T angleRadians) const noexcept
        {
            const T c = std::cos(angleRadians);
            const T s = std::sin(angleRadians);
            return {x * c - y * s, x * s + y * c};
        }

        [[nodiscard]] T dot(const Vec2 &o) const noexcept { return x * o.x + y * o.y; }

        [[nodiscard]] static Vec2 fromAngle(T angleRadians, T magnitude = T{1}) noexcept
        {
            return {std::cos(angleRadians) * magnitude, std::sin(angleRadians) * magnitude};
        }
    };

    using Vec2f = Vec2<float>;
    using Vec2i = Vec2<int>;

    template<typename T>
    struct Vec4
    {
        T x{};
        T y{};
        T z{};
        T w{};
    };

    using Vec4f = Vec4<float>;

    struct Color
    {
        float r{1.0f};
        float g{1.0f};
        float b{1.0f};
        float a{1.0f};

        constexpr Color() = default;

        constexpr Color(float rr, float gg, float bb, float aa = 1.0f) : r(rr), g(gg), b(bb), a(aa) {}
        [[nodiscard]] Vec4f toVec4() const noexcept { return {r, g, b, a}; }
        [[nodiscard]] Color withAlpha(float alpha) const noexcept { return {r, g, b, alpha}; }

        static const Color White;
        static const Color Black;
        static const Color Transparent;
        static const Color Red;
        static const Color Green;
        static const Color Blue;
        static const Color Yellow;
        static const Color Magenta;
        static const Color Cyan;
    };

    struct Rect
    {
        float x{};
        float y{};
        float w{};
        float h{};

        constexpr Rect() = default;

        constexpr Rect(float xx, float yy, float ww, float hh) : x(xx), y(yy), w(ww), h(hh) {}

        [[nodiscard]] float left() const noexcept { return x; }
        [[nodiscard]] float top() const noexcept { return y; }
        [[nodiscard]] float right() const noexcept { return x + w; }
        [[nodiscard]] float bottom() const noexcept { return y + h; }
        [[nodiscard]] Vec2f center() const noexcept { return {x + w * 0.5f, y + h * 0.5f}; }
        [[nodiscard]] Vec2f size() const noexcept { return {w, h}; }

        [[nodiscard]] bool contains(Vec2f p) const noexcept
        {
            return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h;
        }

        [[nodiscard]] bool overlaps(const Rect &o) const noexcept
        {
            return x < o.x + o.w && x + w > o.x && y < o.y + o.h && y + h > o.y;
        }

        [[nodiscard]] Rect expanded(float amount) const noexcept
        {
            return {x - amount, y - amount, w + amount * 2.0f, h + amount * 2.0f};
        }
    };

    inline constexpr Color Color::White{1.0f, 1.0f, 1.0f, 1.0f};
    inline constexpr Color Color::Black{0.0f, 0.0f, 0.0f, 1.0f};
    inline constexpr Color Color::Transparent{0.0f, 0.0f, 0.0f, 0.0f};
    inline constexpr Color Color::Red{1.0f, 0.25f, 0.3f, 1.0f};
    inline constexpr Color Color::Green{0.3f, 1.0f, 0.4f, 1.0f};
    inline constexpr Color Color::Blue{0.35f, 0.55f, 1.0f, 1.0f};
    inline constexpr Color Color::Yellow{1.0f, 0.9f, 0.3f, 1.0f};
    inline constexpr Color Color::Magenta{1.0f, 0.35f, 0.85f, 1.0f};
    inline constexpr Color Color::Cyan{0.3f, 0.9f, 1.0f, 1.0f};

    template<typename T>
    constexpr T clamp(T value, T low, T high) noexcept { return std::max(low, std::min(high, value)); }

    template<typename T>
    constexpr T lerp(T a, T b, float t) noexcept { return static_cast<T>(a + (b - a) * t); }

    inline Color lerp(const Color &a, const Color &b, float t) noexcept
    {
        return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), lerp(a.a, b.a, t)};
    }

    inline float wrapAngle(float angle) noexcept
    {
        while (angle > kPi) angle -= kTau;
        while (angle <= -kPi) angle += kTau;
        return angle;
    }

    inline float distanceSquared(Vec2f a, Vec2f b) noexcept { return (a - b).lengthSquared(); }

    inline bool circleHit(Vec2f a, float ra, Vec2f b, float rb) noexcept
    {
        const float r = ra + rb;
        return distanceSquared(a, b) <= r * r;
    }
} // namespace vstg
