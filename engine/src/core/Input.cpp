#include "vstg/core/Input.hpp"

#include <algorithm>
#include <cstdint>

namespace vstg
{
    InputFrame mergeInput(const InputFrame &keyboard, const InputFrame &gamepad) noexcept
    {
        InputFrame result;
        result.buttons = keyboard.buttons | gamepad.buttons;
        const int axisX = static_cast<int>(keyboard.axisX) + static_cast<int>(gamepad.axisX);
        const int axisY = static_cast<int>(keyboard.axisY) + static_cast<int>(gamepad.axisY);
        result.axisX = static_cast<std::int8_t>(std::clamp(axisX, -127, 127));
        result.axisY = static_cast<std::int8_t>(std::clamp(axisY, -127, 127));
        result.reserved = 0;
        return result;
    }
} // namespace vstg
