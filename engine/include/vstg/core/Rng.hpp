#pragma once

#include <cstdint>

namespace vstg
{
    // Deterministic PCG-XSH-RR 64/32 generator (O'Neill, 2014).
    // Every simulation owns its generator; nothing in gameplay uses std::random.
    class Rng
    {
    public:
        explicit Rng(std::uint64_t seedValue = 0x853c49e6748fea9bull) noexcept { seed(seedValue); }

        void seed(std::uint64_t seedValue) noexcept
        {
            state_ = 0u;
            inc_ = (seedValue << 1u) | 1u;
            (void) nextU32();
            state_ += seedValue;
            (void) nextU32();
        }

        [[nodiscard]] std::uint32_t nextU32() noexcept
        {
            const std::uint64_t oldState = state_;
            state_ = oldState * 6364136223846793005ull + inc_;
            const std::uint32_t xorShifted = static_cast<std::uint32_t>(((oldState >> 18u) ^ oldState) >> 27u);
            const std::uint32_t rot = static_cast<std::uint32_t>(oldState >> 59u);
            return (xorShifted >> rot) | (xorShifted << ((0u - rot) & 31u));
        }

        [[nodiscard]] float nextFloat() noexcept
        {
            // 24 significant bits, [0, 1).
            return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
        }

        [[nodiscard]] float range(float low, float high) noexcept { return low + (high - low) * nextFloat(); }

        [[nodiscard]] int rangeInt(int low, int highInclusive) noexcept
        {
            if (highInclusive <= low) return low;
            const std::uint32_t span = static_cast<std::uint32_t>(highInclusive - low + 1);
            return low + static_cast<int>(nextU32() % span);
        }

        [[nodiscard]] bool chance(float probability) noexcept { return nextFloat() < probability; }

        [[nodiscard]] std::uint64_t state() const noexcept { return state_; }
        void setState(std::uint64_t stateValue) noexcept { state_ = stateValue; }

    private:
        std::uint64_t state_{0};
        std::uint64_t inc_{1};
    };
} // namespace vstg
