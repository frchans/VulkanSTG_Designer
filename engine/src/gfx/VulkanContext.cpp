#include "VulkanContext.hpp"

#if defined(VSTG_ENGINE_WITH_GLFW)
#include <GLFW/glfw3.h>
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

#include "vstg/core/Log.hpp"

// Older Vulkan headers (and some SDKs) do not define the portability-subset
// name even though MoltenVK exposes the extension. Keep the literal in sync.
#ifndef VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME
#define VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME "VK_KHR_portability_subset"
#endif

namespace vstg::gfx::detail
{
    namespace
    {
        constexpr const char *kValidationLayer = "VK_LAYER_KHRONOS_validation";

        bool fail(std::string *error, const std::string &message)
        {
            if (error != nullptr) { *error = message; }
            return false;
        }

        std::string vkResultName(VkResult result)
        {
            switch (result)
            {
                case VK_SUCCESS: return "VK_SUCCESS";
                case VK_NOT_READY: return "VK_NOT_READY";
                case VK_TIMEOUT: return "VK_TIMEOUT";
                case VK_EVENT_SET: return "VK_EVENT_SET";
                case VK_EVENT_RESET: return "VK_EVENT_RESET";
                case VK_INCOMPLETE: return "VK_INCOMPLETE";
                case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
                case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
                case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
                case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
                case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
                case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
                case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
                case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
                case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
                case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
                case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
                case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
                case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
                case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
                case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
                default: return "VkResult(" + std::to_string(static_cast<int>(result)) + ")";
            }
        }

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                             VkDebugUtilsMessageTypeFlagsEXT /*types*/,
                                             const VkDebugUtilsMessengerCallbackDataEXT *data,
                                             void * /*userData*/)
        {
            const char *text = data != nullptr && data->pMessage != nullptr ? data->pMessage : "(no message)";
            if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) !=
                0u) { VSTG_LOG_ERROR("vulkan validation: %s", text); } else if (
                (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0u)
            {
                VSTG_LOG_WARN("vulkan validation: %s", text);
            } else { VSTG_LOG_INFO("vulkan: %s", text); }
            return VK_FALSE;
        }

        std::uint32_t findMemoryType(VkPhysicalDevice physicalDevice, std::uint32_t typeBits,
                                     VkMemoryPropertyFlags properties, std::string *error)
        {
            VkPhysicalDeviceMemoryProperties memoryProperties{};
            vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
            for (std::uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i)
            {
                if ((typeBits & (1u << i)) != 0u &&
                    (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) { return i; }
            }
            fail(error, "no suitable Vulkan memory type found");
            return 0;
        }

        bool hasInstanceExtension(const std::vector<VkExtensionProperties> &extensions, const char *name)
        {
            return std::any_of(extensions.begin(), extensions.end(), [name](const VkExtensionProperties &ext)
            {
                return std::strcmp(ext.extensionName, name) == 0;
            });
        }

        bool hasDeviceExtension(const std::vector<VkExtensionProperties> &extensions, const char *name)
        {
            return hasInstanceExtension(extensions, name);
        }

        bool hasLayer(const std::vector<VkLayerProperties> &layers, const char *name)
        {
            return std::any_of(layers.begin(), layers.end(), [name](const VkLayerProperties &layer)
            {
                return std::strcmp(layer.layerName, name) == 0;
            });
        }

        std::vector<VkExtensionProperties> enumerateInstanceExtensions()
        {
            std::uint32_t count = 0;
            if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS) { return {}; }
            std::vector<VkExtensionProperties> extensions(count);
            if (vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data()) != VK_SUCCESS) { return {}; }
            extensions.resize(count);
            return extensions;
        }

        std::vector<VkExtensionProperties> enumerateDeviceExtensions(VkPhysicalDevice device)
        {
            std::uint32_t count = 0;
            if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr) != VK_SUCCESS) { return {}; }
            std::vector<VkExtensionProperties> extensions(count);
            if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data()) != VK_SUCCESS)
            {
                return {};
            }
            extensions.resize(count);
            return extensions;
        }

        struct QueueFamilySelection
        {
            std::uint32_t graphics{UINT32_MAX};
            std::uint32_t present{UINT32_MAX};
            bool complete{false};
        };

        QueueFamilySelection selectQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
        {
            QueueFamilySelection selection;
            std::uint32_t count = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
            std::vector<VkQueueFamilyProperties> families(count);
            vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
            for (std::uint32_t i = 0; i < count; ++i)
            {
                VkBool32 presentSupport = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0u && selection.graphics == UINT32_MAX)
                {
                    selection.graphics = i;
                }
                if (presentSupport == VK_TRUE && selection.present == UINT32_MAX) { selection.present = i; }
            }
            selection.complete = selection.graphics != UINT32_MAX && selection.present != UINT32_MAX;
            return selection;
        }

        VkFormat pickSurfaceFormat(const std::vector<VkSurfaceFormatKHR> &formats)
        {
            if (formats.empty()) { return VK_FORMAT_UNDEFINED; }
            if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED) { return VK_FORMAT_B8G8R8A8_UNORM; }
            const std::array<VkFormat, 5> preferred = {
                VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM,
                VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB,
                VK_FORMAT_A2B10G10R10_UNORM_PACK32
            };
            for (VkFormat candidate: preferred)
            {
                for (const VkSurfaceFormatKHR &available: formats)
                {
                    if (available.format == candidate) { return candidate; }
                }
            }
            return formats[0].format;
        }
    } // namespace

    VulkanContext::VulkanContext() = default;

    VulkanContext::~VulkanContext() { shutdown(); }

    bool VulkanContext::initialize(GLFWwindow *window, int logicalWidth, int logicalHeight, bool vsync,
                                   bool enableValidation, std::string *error)
    {
#if !defined(VSTG_ENGINE_WITH_GLFW)
        (void) window;
        (void) logicalWidth;
        (void) logicalHeight;
        (void) vsync;
        (void) enableValidation;
        return fail(error, "the engine was built without the GLFW window backend (VSTG_BUILD_GLFW_BACKEND=OFF); "
                    "hosts must use Renderer2D::initializeExternal()");
#else
        if (error != nullptr) { error->clear(); }
        window_ = window;
        logicalWidth_ = std::max(1, logicalWidth);
        logicalHeight_ = std::max(1, logicalHeight);
        vsync_ = vsync;
        validationRequested_ = enableValidation;

        if (!createInstance(error)) return false;
        if (validationEnabled_ && !createDebugMessenger(error)) return false;
        if (!createSurface(error)) return false;
        if (!pickPhysicalDevice(error)) return false;
        if (!createDevice(error)) return false;
        if (!createSwapchain(error)) return false;
        if (!createRenderPass(error)) return false;
        if (!createFramebuffers(error)) return false;
        if (!createCommandObjects(error)) return false;
        if (!createSyncObjects(error)) return false;

        VSTG_LOG_INFO("vulkan: %s (%s), %ux%u, validation %s", deviceProperties_.deviceName,
                      deviceProperties_.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU
                          ? "discrete"
                          : "integrated",
                      swapchainExtent_.width, swapchainExtent_.height,
                      validationEnabled_ ? "on" : "off");
        return true;
#endif
    }

    bool VulkanContext::initializeExternal(const void *instance, const void *surface,
                                           int framebufferWidth, int framebufferHeight,
                                           int logicalWidth, int logicalHeight, bool vsync)
    {
        external_ = true;
        ownsInstance_ = false;
        ownsSurface_ = false;
        window_ = nullptr;
        instance_ = static_cast<VkInstance>(const_cast<void *>(instance));
        surface_ = static_cast<VkSurfaceKHR>(
            const_cast<void *>(surface)); // VkSurfaceKHR is a non-dispatchable handle
        framebufferWidth_ = std::max(0, framebufferWidth);
        framebufferHeight_ = std::max(0, framebufferHeight);
        windowWidth_ = framebufferWidth_;
        windowHeight_ = framebufferHeight_;
        logicalWidth_ = std::max(1, logicalWidth);
        logicalHeight_ = std::max(1, logicalHeight);
        vsync_ = vsync;
        validationRequested_ = false;
        validationEnabled_ = false;

        if (instance_ == VK_NULL_HANDLE || surface_ == VK_NULL_HANDLE)
        {
            VSTG_LOG_ERROR("vulkan(external): instance or surface handle is null");
            return false;
        }
        std::string error;
        if (!pickPhysicalDevice(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        if (!createDevice(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        if (!createSwapchain(&error))
        {
            // A zero-sized surface is not fatal: the host will resize and the
            // swapchain is recreated lazily in beginFrame().
            if (!error.empty())
            {
                VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
                return false;
            }
            VSTG_LOG_INFO("vulkan(external): surface has no size yet; waiting for the first resize");
            return true;
        }
        if (!createRenderPass(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        if (!createFramebuffers(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        if (!createCommandObjects(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        if (!createSyncObjects(&error))
        {
            VSTG_LOG_ERROR("vulkan(external): %s", error.c_str());
            return false;
        }
        VSTG_LOG_INFO("vulkan(external): %s, %ux%u, vsync %s", deviceProperties_.deviceName,
                      swapchainExtent_.width, swapchainExtent_.height, vsync_ ? "on" : "off");
        return true;
    }

    void VulkanContext::setSurfaceMetrics(int windowWidth, int windowHeight, int framebufferWidth,
                                          int framebufferHeight, float dpiScale)
    {
        if (windowWidth > 0) windowWidth_ = windowWidth;
        if (windowHeight > 0) windowHeight_ = windowHeight;
        if (framebufferWidth >= 0) framebufferWidth_ = framebufferWidth;
        if (framebufferHeight >= 0) framebufferHeight_ = framebufferHeight;
        if (dpiScale > 0.0f) dpiScale_ = dpiScale;
        framebufferResized_ = true;
    }

    void VulkanContext::requestSwapchainRecreate() { swapchainValid_ = false; }

    void VulkanContext::setLogicalSize(int width, int height)
    {
        logicalWidth_ = std::max(1, width);
        logicalHeight_ = std::max(1, height);
    }

    void VulkanContext::queryWindowSize(int &width, int &height) const
    {
#if defined(VSTG_ENGINE_WITH_GLFW)
        if (!external_ && window_ != nullptr)
        {
            glfwGetWindowSize(window_, &width, &height);
            return;
        }
#endif
        width = windowWidth_;
        height = windowHeight_;
    }

    void VulkanContext::queryFramebufferSize(int &width, int &height) const
    {
#if defined(VSTG_ENGINE_WITH_GLFW)
        if (!external_ && window_ != nullptr)
        {
            glfwGetFramebufferSize(window_, &width, &height);
            return;
        }
#endif
        width = framebufferWidth_;
        height = framebufferHeight_;
    }

    bool VulkanContext::createInstance(std::string *error)
    {
        VkApplicationInfo applicationInfo{};
        applicationInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        applicationInfo.pApplicationName = "VulkanSTG";
        applicationInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        applicationInfo.pEngineName = "vstg_engine";
        applicationInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        applicationInfo.apiVersion = VK_API_VERSION_1_1;

        const std::vector<VkExtensionProperties> availableExtensions = enumerateInstanceExtensions();
        const bool hasPortabilityEnumeration =
                hasInstanceExtension(availableExtensions, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        const bool hasDebugUtils = hasInstanceExtension(availableExtensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

        std::vector<const char *> extensions;
#if defined(VSTG_ENGINE_WITH_GLFW)
        std::uint32_t glfwExtensionCount = 0;
        const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
        for (std::uint32_t i = 0; i < glfwExtensionCount; ++i) { extensions.push_back(glfwExtensions[i]); }
#endif
        auto addExtension = [&extensions](const char *name)
        {
            if (std::find(extensions.begin(), extensions.end(), name) == extensions.end())
            {
                extensions.push_back(name);
            }
        };
        if (hasPortabilityEnumeration) { addExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME); }
        if (hasDebugUtils) { addExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME); }

        std::uint32_t layerCount = 0;
        vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
        std::vector<VkLayerProperties> layers(layerCount);
        if (layerCount > 0) { vkEnumerateInstanceLayerProperties(&layerCount, layers.data()); }
        std::vector<const char *> enabledLayers;
        validationAvailable_ = hasLayer(layers, kValidationLayer);
        if (validationRequested_ && validationAvailable_)
        {
            enabledLayers.push_back(kValidationLayer);
            validationEnabled_ = true;
        } else if (validationRequested_ && !validationAvailable_)
        {
            VSTG_LOG_WARN("vulkan: validation layers requested but %s is not installed; continuing",
                          kValidationLayer);
        }

        debugCreateInfo_ = {};
        debugCreateInfo_.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        debugCreateInfo_.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        debugCreateInfo_.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        debugCreateInfo_.pfnUserCallback = &debugCallback;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pNext = &debugCreateInfo_;
        if (hasPortabilityEnumeration) { createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR; }
        createInfo.pApplicationInfo = &applicationInfo;
        createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();
        createInfo.enabledLayerCount = static_cast<std::uint32_t>(enabledLayers.size());
        createInfo.ppEnabledLayerNames = enabledLayers.data();

        const VkResult result = vkCreateInstance(&createInfo, nullptr, &instance_);
        if (result != VK_SUCCESS)
        {
            return fail(error, std::string("vkCreateInstance failed: ") + vkResultName(result));
        }
        return true;
    }

    bool VulkanContext::createDebugMessenger(std::string *error)
    {
        auto createFunction = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
        if (createFunction == nullptr)
        {
            return true; // extension unavailable at runtime; not fatal
        }
        const VkResult result = createFunction(instance_, &debugCreateInfo_, nullptr, &debugMessenger_);
        if (result != VK_SUCCESS)
        {
            return fail(error, std::string("vkCreateDebugUtilsMessengerEXT failed: ") +
                               vkResultName(result));
        }
        return true;
    }

    bool VulkanContext::createSurface(std::string *error)
    {
#if defined(VSTG_ENGINE_WITH_GLFW)
        const VkResult result = glfwCreateWindowSurface(instance_, window_, nullptr, &surface_);
        if (result != VK_SUCCESS)
        {
            return fail(error, std::string("glfwCreateWindowSurface failed: ") + vkResultName(result));
        }
        return true;
#else
        return fail(error, "the engine was built without the GLFW window backend; use "
                    "Renderer2D::initializeExternal() with a host-owned surface");
#endif
    }

    bool VulkanContext::pickPhysicalDevice(std::string *error)
    {
        std::uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(instance_, &deviceCount, nullptr);
        if (deviceCount == 0) { return fail(error, "no Vulkan-capable physical devices found"); }
        std::vector<VkPhysicalDevice> devices(deviceCount);
        vkEnumeratePhysicalDevices(instance_, &deviceCount, devices.data());

        VkPhysicalDevice best = VK_NULL_HANDLE;
        QueueFamilySelection bestQueues;
        int bestScore = -1;
        std::string lastProblem;
        for (VkPhysicalDevice device: devices)
        {
            const QueueFamilySelection queues = selectQueueFamilies(device, surface_);
            if (!queues.complete)
            {
                lastProblem = "device does not support graphics + present queues";
                continue;
            }
            const std::vector<VkExtensionProperties> extensions = enumerateDeviceExtensions(device);
            if (!hasDeviceExtension(extensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
            {
                lastProblem = "device does not expose VK_KHR_swapchain";
                continue;
            }
            std::uint32_t formatCount = 0;
            std::uint32_t presentModeCount = 0;
            vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface_, &formatCount, nullptr);
            vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface_, &presentModeCount, nullptr);
            if (formatCount == 0 || presentModeCount == 0)
            {
                lastProblem = "device surface has no formats or present modes";
                continue;
            }
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(device, &properties);
            int score = 1;
            if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) { score = 3; } else if (
                properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) { score = 2; }
            if (queues.graphics == queues.present) { ++score; }
            if (score > bestScore)
            {
                bestScore = score;
                best = device;
                bestQueues = queues;
            }
        }
        if (best == VK_NULL_HANDLE)
        {
            return fail(error, "no suitable Vulkan device found: " +
                               (lastProblem.empty() ? std::string("unknown reason") : lastProblem));
        }
        physicalDevice_ = best;
        graphicsQueueFamily_ = bestQueues.graphics;
        presentQueueFamily_ = bestQueues.present;
        vkGetPhysicalDeviceProperties(physicalDevice_, &deviceProperties_);
        return true;
    }

    bool VulkanContext::createDevice(std::string *error)
    {
        const std::vector<VkExtensionProperties> availableExtensions = enumerateDeviceExtensions(physicalDevice_);
        std::vector<const char *> extensions;
        if (!hasDeviceExtension(availableExtensions, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
        {
            return fail(error, "VK_KHR_swapchain is not available on the selected device");
        }
        extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        if (hasDeviceExtension(availableExtensions, VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME))
        {
            extensions.push_back(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME);
        }

        const float priority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
        std::set<std::uint32_t> uniqueFamilies = {graphicsQueueFamily_, presentQueueFamily_};
        for (std::uint32_t family: uniqueFamilies)
        {
            VkDeviceQueueCreateInfo queueCreateInfo{};
            queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            queueCreateInfo.queueFamilyIndex = family;
            queueCreateInfo.queueCount = 1;
            queueCreateInfo.pQueuePriorities = &priority;
            queueCreateInfos.push_back(queueCreateInfo);
        }

        VkPhysicalDeviceFeatures features{};
        VkDeviceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        createInfo.queueCreateInfoCount = static_cast<std::uint32_t>(queueCreateInfos.size());
        createInfo.pQueueCreateInfos = queueCreateInfos.data();
        createInfo.pEnabledFeatures = &features;
        createInfo.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        createInfo.ppEnabledExtensionNames = extensions.data();
        // Instance validation layers are deprecated as device layers; passing none is
        // correct for modern loaders and avoids warnings.
        createInfo.enabledLayerCount = 0;
        createInfo.ppEnabledLayerNames = nullptr;

        const VkResult result = vkCreateDevice(physicalDevice_, &createInfo, nullptr, &device_);
        if (result != VK_SUCCESS) { return fail(error, std::string("vkCreateDevice failed: ") + vkResultName(result)); }
        vkGetDeviceQueue(device_, graphicsQueueFamily_, 0, &graphicsQueue_);
        vkGetDeviceQueue(device_, presentQueueFamily_, 0, &presentQueue_);
        return true;
    }

    bool VulkanContext::createSwapchain(std::string *error)
    {
        VkSurfaceCapabilitiesKHR capabilities{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &capabilities);

        std::uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        if (formatCount > 0)
        {
            vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &formatCount, formats.data());
        }
        std::uint32_t presentModeCount = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &presentModeCount, nullptr);
        std::vector<VkPresentModeKHR> presentModes(presentModeCount);
        if (presentModeCount > 0)
        {
            vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice_, surface_, &presentModeCount,
                                                      presentModes.data());
        }
        if (formats.empty() || presentModes.empty())
        {
            return fail(error, "swapchain surface has no formats or present modes");
        }

        VkSurfaceFormatKHR surfaceFormat{};
        surfaceFormat.format = pickSurfaceFormat(formats);
        if (surfaceFormat.format == VK_FORMAT_UNDEFINED) { return fail(error, "no usable swapchain surface format"); }
        surfaceFormat.colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        for (const VkSurfaceFormatKHR &available: formats)
        {
            if (available.format == surfaceFormat.format)
            {
                surfaceFormat = available;
                break;
            }
        }

        VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
        if (!vsync_)
        {
            const auto supports = [&presentModes](VkPresentModeKHR mode)
            {
                return std::find(presentModes.begin(), presentModes.end(), mode) != presentModes.end();
            };
            if (supports(VK_PRESENT_MODE_MAILBOX_KHR)) { presentMode = VK_PRESENT_MODE_MAILBOX_KHR; } else if (
                supports(VK_PRESENT_MODE_IMMEDIATE_KHR)) { presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR; }
        }

        VkExtent2D extent{};
        if (capabilities.currentExtent.width != std::numeric_limits<std::uint32_t>::max())
        {
            extent = capabilities.currentExtent;
        } else
        {
            int width = 0;
            int height = 0;
            queryFramebufferSize(width, height);
            extent.width = static_cast<std::uint32_t>(
                std::clamp(width, static_cast<int>(capabilities.minImageExtent.width),
                           static_cast<int>(capabilities.maxImageExtent.width)));
            extent.height = static_cast<std::uint32_t>(
                std::clamp(height, static_cast<int>(capabilities.minImageExtent.height),
                           static_cast<int>(capabilities.maxImageExtent.height)));
        }
        if (extent.width == 0 || extent.height == 0)
        {
            return false; // minimised; caller retries later
        }

        std::uint32_t imageCount = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
        {
            imageCount = capabilities.maxImageCount;
        }

        const bool hasTransferDst =
                (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0u;

        VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        if ((capabilities.supportedCompositeAlpha & compositeAlpha) == 0u)
        {
            const std::array<VkCompositeAlphaFlagBitsKHR, 4> candidates = {
                VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
                VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
            };
            for (VkCompositeAlphaFlagBitsKHR candidate: candidates)
            {
                if ((capabilities.supportedCompositeAlpha & candidate) != 0u)
                {
                    compositeAlpha = candidate;
                    break;
                }
            }
        }

        VkSwapchainCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = surface_;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = surfaceFormat.format;
        createInfo.imageColorSpace = surfaceFormat.colorSpace;
        createInfo.imageExtent = extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (hasTransferDst) { createInfo.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT; }
        const std::uint32_t indices[] = {graphicsQueueFamily_, presentQueueFamily_};
        if (graphicsQueueFamily_ != presentQueueFamily_)
        {
            createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices = indices;
        } else { createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; }
        createInfo.preTransform = capabilities.currentTransform;
        createInfo.compositeAlpha = compositeAlpha;
        createInfo.presentMode = presentMode;
        createInfo.clipped = VK_TRUE;
        createInfo.oldSwapchain = VK_NULL_HANDLE;

        const VkResult result = vkCreateSwapchainKHR(device_, &createInfo, nullptr, &swapchain_);
        if (result != VK_SUCCESS)
        {
            return fail(error, std::string("vkCreateSwapchainKHR failed: ") + vkResultName(result));
        }
        swapchainFormat_ = surfaceFormat.format;
        swapchainExtent_ = extent;
        canCapture_ = hasTransferDst;

        std::uint32_t actualImageCount = 0;
        vkGetSwapchainImagesKHR(device_, swapchain_, &actualImageCount, nullptr);
        swapchainImages_.resize(actualImageCount);
        vkGetSwapchainImagesKHR(device_, swapchain_, &actualImageCount, swapchainImages_.data());
        swapchainImages_.resize(actualImageCount);

        // One render-finished semaphore per swapchain image: the presentation
        // engine may hold a semaphore until that image is re-acquired, so pairing
        // semaphores with frames-in-flight can trigger validation errors (and
        // undefined behaviour) when image indices rotate independently.
        renderFinished_.resize(swapchainImages_.size(), VK_NULL_HANDLE);
        {
            VkSemaphoreCreateInfo semaphoreInfo{};
            semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
            for (VkSemaphore &semaphore: renderFinished_)
            {
                if (vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &semaphore) != VK_SUCCESS)
                {
                    return fail(error, "failed to create swapchain render-finished semaphores");
                }
            }
        }

        swapchainImageViews_.resize(swapchainImages_.size(), VK_NULL_HANDLE);
        for (std::size_t i = 0; i < swapchainImages_.size(); ++i)
        {
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = swapchainImages_[i];
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = swapchainFormat_;
            viewInfo.components = {
                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY
            };
            viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            viewInfo.subresourceRange.baseMipLevel = 0;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.baseArrayLayer = 0;
            viewInfo.subresourceRange.layerCount = 1;
            if (vkCreateImageView(device_, &viewInfo, nullptr, &swapchainImageViews_[i]) != VK_SUCCESS)
            {
                return fail(error, "vkCreateImageView failed for a swapchain image");
            }
        }
        swapchainValid_ = true;
        return true;
    }

    bool VulkanContext::createRenderPass(std::string *error)
    {
        VkAttachmentDescription colorAttachment{};
        colorAttachment.format = swapchainFormat_;
        colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference colorReference{};
        colorReference.attachment = 0;
        colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorReference;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        createInfo.attachmentCount = 1;
        createInfo.pAttachments = &colorAttachment;
        createInfo.subpassCount = 1;
        createInfo.pSubpasses = &subpass;
        createInfo.dependencyCount = 1;
        createInfo.pDependencies = &dependency;

        VkRenderPass renderPass = VK_NULL_HANDLE;
        const VkResult result = vkCreateRenderPass(device_, &createInfo, nullptr, &renderPass);
        if (result != VK_SUCCESS)
        {
            return fail(error, std::string("vkCreateRenderPass failed: ") + vkResultName(result));
        }
        if (renderPass_ == VK_NULL_HANDLE) { renderPass_ = renderPass; } else
        {
            // A swapchain format change invalidated the previous render pass.
            vkDestroyRenderPass(device_, renderPass_, nullptr);
            renderPass_ = renderPass;
            ++renderPassGeneration_;
        }
        return true;
    }

    bool VulkanContext::createFramebuffers(std::string *error)
    {
        framebuffers_.resize(swapchainImageViews_.size(), VK_NULL_HANDLE);
        for (std::size_t i = 0; i < swapchainImageViews_.size(); ++i)
        {
            VkFramebufferCreateInfo createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            createInfo.renderPass = renderPass_;
            createInfo.attachmentCount = 1;
            createInfo.pAttachments = &swapchainImageViews_[i];
            createInfo.width = swapchainExtent_.width;
            createInfo.height = swapchainExtent_.height;
            createInfo.layers = 1;
            if (vkCreateFramebuffer(device_, &createInfo, nullptr, &framebuffers_[i]) != VK_SUCCESS)
            {
                return fail(error, "vkCreateFramebuffer failed");
            }
        }
        return true;
    }

    bool VulkanContext::createCommandObjects(std::string *error)
    {
        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        poolInfo.queueFamilyIndex = graphicsQueueFamily_;
        if (vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_) != VK_SUCCESS)
        {
            return fail(error, "vkCreateCommandPool failed");
        }
        commandBuffers_.resize(kFramesInFlight, VK_NULL_HANDLE);
        VkCommandBufferAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.commandPool = commandPool_;
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandBufferCount = static_cast<std::uint32_t>(commandBuffers_.size());
        if (vkAllocateCommandBuffers(device_, &allocateInfo, commandBuffers_.data()) != VK_SUCCESS)
        {
            return fail(error, "vkAllocateCommandBuffers failed");
        }
        return true;
    }

    bool VulkanContext::createSyncObjects(std::string *error)
    {
        imageAvailable_.resize(kFramesInFlight, VK_NULL_HANDLE);
        inFlightFences_.resize(kFramesInFlight, VK_NULL_HANDLE);
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        for (int i = 0; i < kFramesInFlight; ++i)
        {
            if (vkCreateSemaphore(device_, &semaphoreInfo, nullptr, &imageAvailable_[i]) != VK_SUCCESS ||
                vkCreateFence(device_, &fenceInfo, nullptr, &inFlightFences_[i]) != VK_SUCCESS)
            {
                return fail(error, "failed to create frame synchronisation objects");
            }
        }
        return true;
    }

    void VulkanContext::destroySwapchain()
    {
        for (VkSemaphore semaphore: renderFinished_)
        {
            if (semaphore != VK_NULL_HANDLE) { vkDestroySemaphore(device_, semaphore, nullptr); }
        }
        renderFinished_.clear();
        for (VkFramebuffer framebuffer: framebuffers_)
        {
            if (framebuffer != VK_NULL_HANDLE) { vkDestroyFramebuffer(device_, framebuffer, nullptr); }
        }
        framebuffers_.clear();
        for (VkImageView view: swapchainImageViews_)
        {
            if (view != VK_NULL_HANDLE) { vkDestroyImageView(device_, view, nullptr); }
        }
        swapchainImageViews_.clear();
        swapchainImages_.clear();
        if (swapchain_ != VK_NULL_HANDLE)
        {
            vkDestroySwapchainKHR(device_, swapchain_, nullptr);
            swapchain_ = VK_NULL_HANDLE;
        }
        swapchainValid_ = false;
    }

    void VulkanContext::destroyRenderPass()
    {
        if (renderPass_ != VK_NULL_HANDLE)
        {
            vkDestroyRenderPass(device_, renderPass_, nullptr);
            renderPass_ = VK_NULL_HANDLE;
        }
    }

    void VulkanContext::recreateSwapchain()
    {
        if (device_ == VK_NULL_HANDLE) { return; }
        vkDeviceWaitIdle(device_);
        VkFormat previousFormat = swapchainFormat_;
        destroySwapchain();
        std::string error;
        if (!createSwapchain(&error))
        {
            if (!error.empty())
            {
                VSTG_LOG_ERROR("vulkan: swapchain recreation failed: %s", error.c_str());
                swapchainValid_ = false;
            }
            return;
        }
        if (swapchainFormat_ != previousFormat)
        {
            if (renderPass_ != VK_NULL_HANDLE)
            {
                vkDestroyRenderPass(device_, renderPass_, nullptr);
                renderPass_ = VK_NULL_HANDLE;
            }
            if (!createRenderPass(&error))
            {
                VSTG_LOG_ERROR("vulkan: render pass recreation failed: %s", error.c_str());
                swapchainValid_ = false;
                return;
            }
        }
        if (!createFramebuffers(&error))
        {
            VSTG_LOG_ERROR("vulkan: framebuffer recreation failed: %s", error.c_str());
            swapchainValid_ = false;
        }
    }

    void VulkanContext::updateViewport()
    {
        queryWindowSize(windowWidth_, windowHeight_);
        queryFramebufferSize(framebufferWidth_, framebufferHeight_);
        const float logicalW = static_cast<float>(logicalWidth_);
        const float logicalH = static_cast<float>(logicalHeight_);
        const float fbW = static_cast<float>(swapchainExtent_.width);
        const float fbH = static_cast<float>(swapchainExtent_.height);
        float scale = std::min(fbW / logicalW, fbH / logicalH);
        if (!(scale > 0.0f)) { scale = 1.0f; }
        float viewportW = logicalW * scale;
        float viewportH = logicalH * scale;
        float offsetX = (fbW - viewportW) * 0.5f;
        float offsetY = (fbH - viewportH) * 0.5f;
        switch (contentScaling_)
        {
            case ViewportScaling::Stretch:
                viewportW = fbW;
                viewportH = fbH;
                offsetX = 0.0f;
                offsetY = 0.0f;
                break;
            case ViewportScaling::IntegerScale:
            {
                const float rawScale = std::min(fbW / logicalW, fbH / logicalH);
                const float snapped = std::max(1.0f, std::floor(rawScale));
                viewportW = logicalW * snapped;
                viewportH = logicalH * snapped;
                offsetX = std::floor((fbW - viewportW) * 0.5f);
                offsetY = std::floor((fbH - viewportH) * 0.5f);
                scale = snapped;
                break;
            }
            case ViewportScaling::Letterbox:
            default:
                break;
        }
        contentScale_ = scale;
        contentOffset_ = Vec2f{offsetX, offsetY};

        VkViewport viewport{};
        viewport.x = contentOffset_.x;
        viewport.y = contentOffset_.y;
        viewport.width = viewportW;
        viewport.height = viewportH;
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(commandBuffer_, 0, 1, &viewport);

        VkRect2D scissor{};
        scissor.offset = {
            static_cast<std::int32_t>(contentOffset_.x),
            static_cast<std::int32_t>(contentOffset_.y)
        };
        scissor.extent = {
            static_cast<std::uint32_t>(viewportW),
            static_cast<std::uint32_t>(viewportH)
        };
        vkCmdSetScissor(commandBuffer_, 0, 1, &scissor);
    }

    bool VulkanContext::beginFrame(Color clearColor)
    {
        if (device_ == VK_NULL_HANDLE) { return false; }
        int fbWidth = 0;
        int fbHeight = 0;
        queryFramebufferSize(fbWidth, fbHeight);
        if (fbWidth <= 0 || fbHeight <= 0)
        {
            return false; // minimised
        }
        if (!swapchainValid_ || swapchainExtent_.width != static_cast<std::uint32_t>(fbWidth) ||
            swapchainExtent_.height != static_cast<std::uint32_t>(fbHeight))
        {
            recreateSwapchain();
            if (!swapchainValid_) { return false; }
        }

        vkWaitForFences(device_, 1, &inFlightFences_[currentFrame_], VK_TRUE,
                        std::numeric_limits<std::uint64_t>::max());
        const VkResult acquire = vkAcquireNextImageKHR(
            device_, swapchain_, std::numeric_limits<std::uint64_t>::max(),
            imageAvailable_[currentFrame_], VK_NULL_HANDLE, &imageIndex_);
        if (acquire == VK_ERROR_OUT_OF_DATE_KHR)
        {
            recreateSwapchain();
            return false;
        }
        if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR)
        {
            VSTG_LOG_ERROR("vulkan: vkAcquireNextImageKHR failed: %s", vkResultName(acquire).c_str());
            return false;
        }
        if (acquire == VK_SUBOPTIMAL_KHR)
        {
            // A usable image was acquired and the acquire semaphore is signalled, so
            // it must be consumed by this frame. Recreate the swapchain only after
            // the present has consumed the render-finished semaphore.
            recreateAfterPresent_ = true;
        }

        vkResetFences(device_, 1, &inFlightFences_[currentFrame_]);
        commandBuffer_ = commandBuffers_[currentFrame_];
        vkResetCommandBuffer(commandBuffer_, 0);

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (vkBeginCommandBuffer(commandBuffer_, &beginInfo) != VK_SUCCESS)
        {
            VSTG_LOG_ERROR("vulkan: vkBeginCommandBuffer failed");
            return false;
        }
        updateViewport();

        VkClearValue clearValue{};
        clearValue.color = {{clearColor.r, clearColor.g, clearColor.b, clearColor.a}};
        VkRenderPassBeginInfo renderPassInfo{};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        renderPassInfo.renderPass = renderPass_;
        renderPassInfo.framebuffer = framebuffers_[imageIndex_];
        renderPassInfo.renderArea.offset = {0, 0};
        renderPassInfo.renderArea.extent = swapchainExtent_;
        renderPassInfo.clearValueCount = 1;
        renderPassInfo.pClearValues = &clearValue;
        vkCmdBeginRenderPass(commandBuffer_, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        frameActive_ = true;
        return true;
    }

    void VulkanContext::recordScreenshotCopy()
    {
        if (!canCapture_ || screenshotPath_.empty() || captureBuffer_ != VK_NULL_HANDLE) { return; }
        const VkDeviceSize size =
                static_cast<VkDeviceSize>(swapchainExtent_.width) * swapchainExtent_.height * 4u;
        VkBufferCreateInfo bufferInfo{};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = size;
        bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device_, &bufferInfo, nullptr, &captureBuffer_) != VK_SUCCESS)
        {
            VSTG_LOG_ERROR("screenshot: vkCreateBuffer failed");
            return;
        }
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device_, captureBuffer_, &requirements);
        std::string error;
        const std::uint32_t memoryType =
                findMemoryType(physicalDevice_, requirements.memoryTypeBits,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                               &error);
        if (!error.empty())
        {
            VSTG_LOG_ERROR("screenshot: %s", error.c_str());
            return;
        }
        VkMemoryAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocateInfo.allocationSize = requirements.size;
        allocateInfo.memoryTypeIndex = memoryType;
        vkAllocateMemory(device_, &allocateInfo, nullptr, &captureMemory_);
        vkBindBufferMemory(device_, captureBuffer_, captureMemory_, 0);
        captureSize_ = size;

        VkImageMemoryBarrier toTransfer{};
        toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toTransfer.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        toTransfer.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = swapchainImages_[imageIndex_];
        toTransfer.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toTransfer);

        VkBufferImageCopy region{};
        region.bufferOffset = 0;
        region.bufferRowLength = 0;
        region.bufferImageHeight = 0;
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageOffset = {0, 0, 0};
        region.imageExtent = {swapchainExtent_.width, swapchainExtent_.height, 1};
        vkCmdCopyImageToBuffer(commandBuffer_, swapchainImages_[imageIndex_],
                               VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, captureBuffer_, 1, &region);

        VkImageMemoryBarrier toPresent = toTransfer;
        toPresent.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        toPresent.dstAccessMask = 0;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
                             &toPresent);
    }

    void VulkanContext::writeScreenshot()
    {
        if (captureBuffer_ == VK_NULL_HANDLE || captureMemory_ == VK_NULL_HANDLE) { return; }
        void *mapped = nullptr;
        if (vkMapMemory(device_, captureMemory_, 0, captureSize_, 0, &mapped) == VK_SUCCESS &&
            mapped != nullptr)
        {
            const std::uint32_t width = swapchainExtent_.width;
            const std::uint32_t height = swapchainExtent_.height;
            std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) * height * 4u);
            const auto *source = static_cast<const std::uint8_t *>(mapped);
            const bool bgra = swapchainFormat_ == VK_FORMAT_B8G8R8A8_UNORM ||
                              swapchainFormat_ == VK_FORMAT_B8G8R8A8_SRGB;
            for (std::size_t i = 0; i < rgba.size(); i += 4)
            {
                if (bgra)
                {
                    rgba[i + 0] = source[i + 2];
                    rgba[i + 1] = source[i + 1];
                    rgba[i + 2] = source[i + 0];
                    rgba[i + 3] = source[i + 3];
                } else
                {
                    rgba[i + 0] = source[i + 0];
                    rgba[i + 1] = source[i + 1];
                    rgba[i + 2] = source[i + 2];
                    rgba[i + 3] = source[i + 3];
                }
            }
            std::error_code directoryError;
            if (!screenshotPath_.parent_path().empty())
            {
                std::filesystem::create_directories(screenshotPath_.parent_path(), directoryError);
            }
            if (stbi_write_png(screenshotPath_.string().c_str(), static_cast<int>(width),
                               static_cast<int>(height), 4, rgba.data(), static_cast<int>(width) * 4) != 0)
            {
                VSTG_LOG_INFO("screenshot: wrote %s (%ux%u)", screenshotPath_.string().c_str(), width,
                              height);
            } else { VSTG_LOG_ERROR("screenshot: failed to write %s", screenshotPath_.string().c_str()); }
            vkUnmapMemory(device_, captureMemory_);
        }
        vkDestroyBuffer(device_, captureBuffer_, nullptr);
        vkFreeMemory(device_, captureMemory_, nullptr);
        captureBuffer_ = VK_NULL_HANDLE;
        captureMemory_ = VK_NULL_HANDLE;
        captureSize_ = 0;
        screenshotPath_.clear();
    }

    void VulkanContext::endFrame()
    {
        if (!frameActive_) { return; }
        const bool capturePending = !screenshotPath_.empty() && canCapture_;
        vkCmdEndRenderPass(commandBuffer_);
        if (capturePending) { recordScreenshotCopy(); }
        if (vkEndCommandBuffer(commandBuffer_) != VK_SUCCESS)
        {
            VSTG_LOG_ERROR("vulkan: vkEndCommandBuffer failed");
            frameActive_ = false;
            return;
        }

        const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = &imageAvailable_[currentFrame_];
        submitInfo.pWaitDstStageMask = &waitStage;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer_;
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = &renderFinished_[imageIndex_];
        if (vkQueueSubmit(graphicsQueue_, 1, &submitInfo, inFlightFences_[currentFrame_]) != VK_SUCCESS)
        {
            VSTG_LOG_ERROR("vulkan: vkQueueSubmit failed");
            frameActive_ = false;
            return;
        }

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinished_[imageIndex_];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain_;
        presentInfo.pImageIndices = &imageIndex_;
        const VkResult presentResult = vkQueuePresentKHR(presentQueue_, &presentInfo);
        if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR ||
            recreateAfterPresent_)
        {
            recreateAfterPresent_ = false;
            swapchainValid_ = false;
        } else if (presentResult != VK_SUCCESS)
        {
            VSTG_LOG_ERROR("vulkan: vkQueuePresentKHR failed: %s", vkResultName(presentResult).c_str());
            swapchainValid_ = false;
        }

        if (capturePending)
        {
            // Screenshots are a development/debug feature: waiting for the device is
            // acceptable and keeps the readback simple and correct.
            vkDeviceWaitIdle(device_);
            writeScreenshot();
        }

        frameActive_ = false;
        commandBuffer_ = VK_NULL_HANDLE;
        currentFrame_ = (currentFrame_ + 1) % kFramesInFlight;
        queryFramebufferSize(framebufferWidth_, framebufferHeight_);
    }

    void VulkanContext::requestScreenshot(std::filesystem::path pngPath)
    {
        if (!canCapture_)
        {
            VSTG_LOG_WARN("screenshot: the swapchain does not support transfer-source usage");
            return;
        }
        screenshotPath_ = std::move(pngPath);
    }

    void VulkanContext::waitIdle() { if (device_ != VK_NULL_HANDLE) { vkDeviceWaitIdle(device_); } }

    void VulkanContext::shutdown()
    {
        if (device_ != VK_NULL_HANDLE) { vkDeviceWaitIdle(device_); }
        if (captureBuffer_ != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(device_, captureBuffer_, nullptr);
            captureBuffer_ = VK_NULL_HANDLE;
        }
        if (captureMemory_ != VK_NULL_HANDLE)
        {
            vkFreeMemory(device_, captureMemory_, nullptr);
            captureMemory_ = VK_NULL_HANDLE;
        }
        for (VkSemaphore semaphore: imageAvailable_)
        {
            if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device_, semaphore, nullptr);
        }
        imageAvailable_.clear();
        for (VkFence fence: inFlightFences_) { if (fence != VK_NULL_HANDLE) vkDestroyFence(device_, fence, nullptr); }
        inFlightFences_.clear();
        if (device_ != VK_NULL_HANDLE)
        {
            destroySwapchain();
            if (commandPool_ != VK_NULL_HANDLE)
            {
                vkDestroyCommandPool(device_, commandPool_, nullptr);
                commandPool_ = VK_NULL_HANDLE;
            }
            destroyRenderPass();
            vkDestroyDevice(device_, nullptr);
            device_ = VK_NULL_HANDLE;
        }
        if (debugMessenger_ != VK_NULL_HANDLE)
        {
            auto destroyFunction = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
            if (destroyFunction != nullptr) { destroyFunction(instance_, debugMessenger_, nullptr); }
            debugMessenger_ = VK_NULL_HANDLE;
        }
        if (surface_ != VK_NULL_HANDLE && ownsSurface_) { vkDestroySurfaceKHR(instance_, surface_, nullptr); }
        surface_ = VK_NULL_HANDLE;
        if (instance_ != VK_NULL_HANDLE && ownsInstance_) { vkDestroyInstance(instance_, nullptr); }
        instance_ = VK_NULL_HANDLE;
        physicalDevice_ = VK_NULL_HANDLE;
        framebufferResized_ = false;
        frameActive_ = false;
    }
} // namespace vstg::gfx::detail
