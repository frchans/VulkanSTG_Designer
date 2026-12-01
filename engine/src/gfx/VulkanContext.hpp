#pragma once

// Internal Vulkan backend: instance/device/swapchain/render pass/frame
// synchronisation. This header is NOT installed; it is shared by the renderer,
// the application host and the ImGui tool host inside vstg_engine.

#include <vulkan/vulkan.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "vstg/core/Math.hpp"

struct GLFWwindow;

namespace vstg::gfx::detail
{
    constexpr int kFramesInFlight = 2;

    // Internal mirror of gfx::ContentScaling so this header stays independent of the
    // public renderer header (which is installed).
    enum class ViewportScaling : std::uint8_t { Letterbox = 0, Stretch = 1, IntegerScale = 2 };

    // One orthographic frame constant block. Laid out for a std140 mat4.
    struct FrameUniform
    {
        float projection[16];
    };

    // Owns the swapchain and per-frame command/synchronisation objects. The render
    // pass is reused across swapchain recreations as long as the surface format is
    // stable (MoltenVK/macOS always is); a format change bumps renderPassGeneration
    // so ImGui hosts can rebuild their pipelines.
    class VulkanContext
    {
    public:
        VulkanContext();

        ~VulkanContext();

        VulkanContext(const VulkanContext &) = delete;

        VulkanContext &operator=(const VulkanContext &) = delete;

        bool initialize(GLFWwindow *window, int logicalWidth, int logicalHeight, bool vsync,
                        bool enableValidation, std::string *error);

        // Host-owned instance/surface path (Qt Designer canvas). The context adopts
        // `instance` and `surface` without taking ownership: shutdown() never
        // destroys them. `surface` is a VkSurfaceKHR, `instance` a VkInstance.
        bool initializeExternal(const void *instance, const void *surface, int framebufferWidth,
                                int framebufferHeight, int logicalWidth, int logicalHeight,
                                bool vsync);

        // Updates the cached surface metrics and asks for a swapchain recreation on
        // the next beginFrame().
        void setSurfaceMetrics(int windowWidth, int windowHeight, int framebufferWidth,
                               int framebufferHeight, float dpiScale);

        void requestSwapchainRecreate();

        void setLogicalSize(int width, int height);

        void setContentScaling(ViewportScaling mode) noexcept { contentScaling_ = mode; }
        [[nodiscard]] ViewportScaling contentScaling() const noexcept { return contentScaling_; }
        [[nodiscard]] bool external() const noexcept { return external_; }

        void shutdown();

        void waitIdle();

        // Starts recording a frame. Returns false when the frame should be skipped
        // (minimised window, swapchain recreation, acquire failure). Safe to call
        // every frame.
        bool beginFrame(Color clearColor);

        void endFrame();

        [[nodiscard]] bool frameActive() const noexcept { return frameActive_; }
        [[nodiscard]] VkCommandBuffer currentCommandBuffer() const noexcept { return commandBuffer_; }
        [[nodiscard]] VkRenderPass renderPass() const noexcept { return renderPass_; }
        [[nodiscard]] VkExtent2D swapchainExtent() const noexcept { return swapchainExtent_; }
        [[nodiscard]] VkFormat swapchainFormat() const noexcept { return swapchainFormat_; }

        [[nodiscard]] std::uint32_t swapchainImageCount() const noexcept
        {
            return static_cast<std::uint32_t>(swapchainImages_.size());
        }

        [[nodiscard]] std::uint32_t currentFrame() const noexcept { return currentFrame_; }
        [[nodiscard]] std::uint32_t renderPassGeneration() const noexcept { return renderPassGeneration_; }

        [[nodiscard]] VkInstance instance() const noexcept { return instance_; }
        [[nodiscard]] VkPhysicalDevice physicalDevice() const noexcept { return physicalDevice_; }
        [[nodiscard]] VkDevice device() const noexcept { return device_; }
        [[nodiscard]] VkQueue graphicsQueue() const noexcept { return graphicsQueue_; }
        [[nodiscard]] VkQueue presentQueue() const noexcept { return presentQueue_; }
        [[nodiscard]] std::uint32_t graphicsQueueFamily() const noexcept { return graphicsQueueFamily_; }
        [[nodiscard]] std::uint32_t presentQueueFamily() const noexcept { return presentQueueFamily_; }
        [[nodiscard]] VkPhysicalDeviceProperties physicalDeviceProperties() const noexcept { return deviceProperties_; }

        // --- letterboxed logical viewport -------------------------------------
        [[nodiscard]] int logicalWidth() const noexcept { return logicalWidth_; }
        [[nodiscard]] int logicalHeight() const noexcept { return logicalHeight_; }
        [[nodiscard]] float contentScale() const noexcept { return contentScale_; }
        [[nodiscard]] Vec2f contentOffset() const noexcept { return contentOffset_; }
        [[nodiscard]] int windowWidth() const noexcept { return windowWidth_; }
        [[nodiscard]] int windowHeight() const noexcept { return windowHeight_; }
        [[nodiscard]] int framebufferWidth() const noexcept { return framebufferWidth_; }
        [[nodiscard]] int framebufferHeight() const noexcept { return framebufferHeight_; }

        // Screenshots: the next successfully presented frame is copied back and
        // written as a PNG. The path's parent directory is created automatically.
        void requestScreenshot(std::filesystem::path pngPath);

    private:
        void queryWindowSize(int &width, int &height) const;

        void queryFramebufferSize(int &width, int &height) const;

        bool createInstance(std::string *error);

        bool createDebugMessenger(std::string *error);

        bool createSurface(std::string *error);

        bool pickPhysicalDevice(std::string *error);

        bool createDevice(std::string *error);

        bool createSwapchain(std::string *error);

        bool createRenderPass(std::string *error);

        bool createFramebuffers(std::string *error);

        bool createCommandObjects(std::string *error);

        bool createSyncObjects(std::string *error);

        void destroySwapchain();

        void destroyRenderPass();

        void recreateSwapchain();

        void updateViewport();

        void recordScreenshotCopy();

        void writeScreenshot();

        GLFWwindow *window_{nullptr};
        bool external_{false};
        bool ownsInstance_{true};
        bool ownsSurface_{true};
        int logicalWidth_{960};
        int logicalHeight_{720};
        bool vsync_{true};
        bool validationRequested_{true};
        bool validationEnabled_{false};
        bool framebufferResized_{false};
        bool swapchainValid_{false};
        bool recreateAfterPresent_{false};
        bool frameActive_{false};
        std::uint32_t renderPassGeneration_{1};

        VkInstance instance_{VK_NULL_HANDLE};
        VkDebugUtilsMessengerEXT debugMessenger_{VK_NULL_HANDLE};
        VkSurfaceKHR surface_{VK_NULL_HANDLE};
        VkPhysicalDevice physicalDevice_{VK_NULL_HANDLE};
        VkPhysicalDeviceProperties deviceProperties_{};
        VkDevice device_{VK_NULL_HANDLE};
        std::uint32_t graphicsQueueFamily_{0};
        std::uint32_t presentQueueFamily_{0};
        VkQueue graphicsQueue_{VK_NULL_HANDLE};
        VkQueue presentQueue_{VK_NULL_HANDLE};
        bool validationAvailable_{false};
        VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo_{};

        VkSwapchainKHR swapchain_{VK_NULL_HANDLE};
        VkFormat swapchainFormat_{VK_FORMAT_UNDEFINED};
        VkExtent2D swapchainExtent_{};
        std::vector<VkImage> swapchainImages_{};
        std::vector<VkImageView> swapchainImageViews_{};
        std::vector<VkFramebuffer> framebuffers_{};
        VkRenderPass renderPass_{VK_NULL_HANDLE};

        VkCommandPool commandPool_{VK_NULL_HANDLE};
        VkCommandBuffer commandBuffer_{VK_NULL_HANDLE};
        std::vector<VkCommandBuffer> commandBuffers_{};
        std::vector<VkSemaphore> imageAvailable_{};
        std::vector<VkSemaphore> renderFinished_{};
        std::vector<VkFence> inFlightFences_{};
        std::uint32_t currentFrame_{0};
        std::uint32_t imageIndex_{0};

        bool canCapture_{false};
        VkBuffer captureBuffer_{VK_NULL_HANDLE};
        VkDeviceMemory captureMemory_{VK_NULL_HANDLE};
        VkDeviceSize captureSize_{0};
        std::filesystem::path screenshotPath_{};

        int windowWidth_{0};
        int windowHeight_{0};
        int framebufferWidth_{0};
        int framebufferHeight_{0};
        float dpiScale_{1.0f};
        float contentScale_{1.0f};
        ViewportScaling contentScaling_{ViewportScaling::Letterbox};
        Vec2f contentOffset_{};
    };
} // namespace vstg::gfx::detail
