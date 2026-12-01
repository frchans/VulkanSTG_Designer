#pragma once

// Internal GLFW window wrapper for the application/tool hosts. Not installed.

#include <GLFW/glfw3.h>

#include <string>

#include "vstg/core/Input.hpp"
#include "vstg/core/Math.hpp"

namespace vstg::detail
{
    class Window
    {
    public:
        Window() = default;

        ~Window();

        Window(const Window &) = delete;

        Window &operator=(const Window &) = delete;

        bool create(const std::string &title, int width, int height, bool resizable, std::string *error);

        void destroy();

        [[nodiscard]] bool shouldClose() const;

        void pollEvents();

        void setTitle(const std::string &title);

        [[nodiscard]] GLFWwindow *handle() const noexcept { return window_; }

        [[nodiscard]] Vec2i size() const;

        [[nodiscard]] Vec2i framebufferSize() const;

        [[nodiscard]] bool keyHeld(int key) const;

        // Keyboard -> replay-compatible InputFrame mapping.
        [[nodiscard]] InputFrame sampleInput() const;

    private:
        GLFWwindow *window_{nullptr};
    };
} // namespace vstg::detail
