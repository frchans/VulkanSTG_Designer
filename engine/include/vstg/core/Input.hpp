#pragma once

#include <cstdint>

namespace vstg
{
    // Button bits are also the on-disk replay mask. Do not renumber existing bits.
    enum class Button : std::uint32_t
    {
        None = 0u,
        Up = 1u << 0u,
        Down = 1u << 1u,
        Left = 1u << 2u,
        Right = 1u << 3u,
        Shot = 1u << 4u,
        Bomb = 1u << 5u,
        Slow = 1u << 6u,
        Pause = 1u << 7u,
        Menu = 1u << 8u,
        Ok = 1u << 9u,
        Cancel = 1u << 10u,
    };

    constexpr std::uint32_t buttonMask(Button b) noexcept { return static_cast<std::uint32_t>(b); }

    constexpr std::uint32_t operator|(Button a, Button b) noexcept { return buttonMask(a) | buttonMask(b); }

    struct InputFrame
    {
        std::uint32_t buttons{0};
        std::int8_t axisX{0};
        std::int8_t axisY{0};
        std::uint16_t reserved{0};

        [[nodiscard]] bool held(Button b) const noexcept { return (buttons & buttonMask(b)) != 0u; }
        [[nodiscard]] bool any() const noexcept { return buttons != 0u || axisX != 0 || axisY != 0; }
        void press(Button b) noexcept { buttons |= buttonMask(b); }
        void release(Button b) noexcept { buttons &= ~buttonMask(b); }

        void clear() noexcept
        {
            buttons = 0;
            axisX = 0;
            axisY = 0;
            reserved = 0;
        }
    };

    // Platform keyboard is translated to InputFrame by the application layer before
    // touching the simulation. That keeps replay playback trivial.
    InputFrame mergeInput(const InputFrame &keyboard, const InputFrame &gamepad) noexcept;
} // namespace vstg
