#include "Window.hpp"

#include <algorithm>
#include <string>

#include "vstg/core/Log.hpp"

namespace vstg::detail
{
    namespace
    {
        int &glfwUsers()
        {
            static int users = 0;
            return users;
        }
    } // namespace

    Window::~Window() { destroy(); }

    bool Window::create(const std::string &title, int width, int height, bool resizable,
                        std::string *error)
    {
        if (window_ != nullptr) { return true; }
        if (glfwUsers() == 0 && glfwInit() == GLFW_FALSE)
        {
            if (error != nullptr) { *error = "GLFW initialization failed (is a display available?)"; }
            return false;
        }
        ++glfwUsers();

        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); // Vulkan-only application
        glfwWindowHint(GLFW_RESIZABLE, resizable ? GLFW_TRUE : GLFW_FALSE);
#ifdef __APPLE__
        glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_TRUE);
#endif
        window_ = glfwCreateWindow(std::max(64, width), std::max(64, height), title.c_str(), nullptr,
                                   nullptr);
        if (window_ == nullptr)
        {
            --glfwUsers();
            if (error != nullptr) { *error = "glfwCreateWindow failed (is a display available?)"; }
            return false;
        }
        // Centre on the primary monitor's work area.
        if (GLFWmonitor *monitor = glfwGetPrimaryMonitor())
        {
            if (const GLFWvidmode *mode = glfwGetVideoMode(monitor))
            {
                int monitorX = 0;
                int monitorY = 0;
                glfwGetMonitorPos(monitor, &monitorX, &monitorY);
                int windowWidth = 0;
                int windowHeight = 0;
                glfwGetWindowSize(window_, &windowWidth, &windowHeight);
                glfwSetWindowPos(window_, monitorX + (mode->width - windowWidth) / 2,
                                 monitorY + (mode->height - windowHeight) / 2);
            }
        }
        glfwSetWindowUserPointer(window_, this);
        return true;
    }

    void Window::destroy()
    {
        if (window_ != nullptr)
        {
            glfwDestroyWindow(window_);
            window_ = nullptr;
        }
        if (glfwUsers() > 0)
        {
            --glfwUsers();
            if (glfwUsers() == 0) { glfwTerminate(); }
        }
    }

    bool Window::shouldClose() const { return window_ == nullptr || glfwWindowShouldClose(window_) != 0; }

    void Window::pollEvents() { glfwPollEvents(); }

    void Window::setTitle(const std::string &title)
    {
        if (window_ != nullptr) { glfwSetWindowTitle(window_, title.c_str()); }
    }

    Vec2i Window::size() const
    {
        Vec2i result{};
        if (window_ != nullptr) { glfwGetWindowSize(window_, &result.x, &result.y); }
        return result;
    }

    Vec2i Window::framebufferSize() const
    {
        Vec2i result{};
        if (window_ != nullptr) { glfwGetFramebufferSize(window_, &result.x, &result.y); }
        return result;
    }

    bool Window::keyHeld(int key) const { return window_ != nullptr && glfwGetKey(window_, key) == GLFW_PRESS; }

    InputFrame Window::sampleInput() const
    {
        InputFrame input;
        if (window_ == nullptr) { return input; }
        const auto held = [this](int key) { return glfwGetKey(window_, key) == GLFW_PRESS; };
        if (held(GLFW_KEY_UP) || held(GLFW_KEY_W)) input.press(Button::Up);
        if (held(GLFW_KEY_DOWN) || held(GLFW_KEY_S)) input.press(Button::Down);
        if (held(GLFW_KEY_LEFT) || held(GLFW_KEY_A)) input.press(Button::Left);
        if (held(GLFW_KEY_RIGHT) || held(GLFW_KEY_D)) input.press(Button::Right);
        if (held(GLFW_KEY_Z)) input.press(Button::Shot);
        if (held(GLFW_KEY_X)) input.press(Button::Bomb);
        if (held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT)) input.press(Button::Slow);
        if (held(GLFW_KEY_ESCAPE)) input.press(Button::Pause);
        if (held(GLFW_KEY_ENTER) || held(GLFW_KEY_KP_ENTER)) input.press(Button::Ok);
        if (held(GLFW_KEY_BACKSPACE)) input.press(Button::Cancel);
        if (held(GLFW_KEY_TAB)) input.press(Button::Menu);
        return input;
    }
} // namespace vstg::detail
