#include "vstg/gfx/Renderer.hpp"


#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "EmbeddedShaders.hpp"
#include "FontData.hpp"
#include "RendererInternal.hpp"
#include "VulkanContext.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::gfx
{
    namespace
    {
        constexpr int kFontAtlasColumns = 16;
        constexpr int kFontCellWidth = 6; // 5 glyph pixels + 1 spacing
        constexpr int kFontCellHeight = 9; // 8 glyph rows + 1 spacing
        constexpr int kFontGlyphWidth = 5;
        constexpr int kFontGlyphHeight = 8;
        constexpr int kFontAtlasWidth = kFontAtlasColumns * kFontCellWidth;
        constexpr int kFontAtlasHeight = 8 * kFontCellHeight;
        // Per-frame geometry is accumulated in CPU memory and uploaded once at
        // endFrame; every recorded draw indexes into that single buffer. 64k quads of
        // headroom covers the 16k bullet cap plus HUD/tiles/effects comfortably.
        constexpr std::size_t kInitialVertexCapacity = 1u << 20; // 1 MiB ~ 16k quads
        constexpr std::size_t kInitialIndexCapacity = 1u << 19; // 512 KiB ~ 21k quads

        std::uint32_t findMemoryType(VkPhysicalDevice physicalDevice, std::uint32_t typeBits,
                                     VkMemoryPropertyFlags properties)
        {
            VkPhysicalDeviceMemoryProperties memoryProperties{};
            vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
            for (std::uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i)
            {
                if ((typeBits & (1u << i)) != 0u &&
                    (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) { return i; }
            }
            return UINT32_MAX;
        }

        bool checkVk(VkResult result, std::string *error, const char *what)
        {
            if (result == VK_SUCCESS) { return true; }
            if (error != nullptr)
            {
                *error = std::string(what) + " failed (VkResult " + std::to_string(static_cast<int>(result)) + ")";
            }
            return false;
        }

        struct Vertex
        {
            float x;
            float y;
            float u;
            float v;
            float r;
            float g;
            float b;
            float a;
        };
    } // namespace

    // ===========================================================================
    // Renderer2D::Impl
    // ===========================================================================

    struct Renderer2D::Impl final : public detail::TextureSink
    {
        struct Texture
        {
            VkImage image{VK_NULL_HANDLE};
            VkDeviceMemory memory{VK_NULL_HANDLE};
            VkImageView view{VK_NULL_HANDLE};
            VkDescriptorSet descriptor{VK_NULL_HANDLE};
            int width{0};
            int height{0};
            std::string name{};
        };

        std::unique_ptr<detail::VulkanContext> context{};
        int logicalWidth{960};
        int logicalHeight{720};
        bool initialized{false};
        bool frameActive{false};
        std::uint32_t pipelineGeneration{0};

        // Pipeline resources.
        VkDescriptorSetLayout frameSetLayout{VK_NULL_HANDLE};
        VkDescriptorSetLayout textureSetLayout{VK_NULL_HANDLE};
        VkPipelineLayout pipelineLayout{VK_NULL_HANDLE};
        VkPipeline pipeline{VK_NULL_HANDLE};
        VkShaderModule vertexShader{VK_NULL_HANDLE};
        VkShaderModule fragmentShader{VK_NULL_HANDLE};
        VkSampler sampler{VK_NULL_HANDLE};

        // Frame constant buffers: one per frame in flight.
        std::array<VkBuffer, detail::kFramesInFlight> uniformBuffers{};
        std::array<VkDeviceMemory, detail::kFramesInFlight> uniformMemory{};
        std::array<void *, detail::kFramesInFlight> uniformMapped{};
        std::array<VkDescriptorSet, detail::kFramesInFlight> uniformSets{};
        VkDescriptorPool uniformPool{VK_NULL_HANDLE};

        VkDescriptorPool texturePool{VK_NULL_HANDLE};
        VkCommandPool uploadPool{VK_NULL_HANDLE};

        // Dynamic geometry buffers (persistently mapped, grown on demand).
        VkBuffer vertexBuffer{VK_NULL_HANDLE};
        VkDeviceMemory vertexMemory{VK_NULL_HANDLE};
        void *vertexMapped{nullptr};
        std::size_t vertexCapacity{0};
        VkBuffer indexBuffer{VK_NULL_HANDLE};
        VkDeviceMemory indexMemory{VK_NULL_HANDLE};
        void *indexMapped{nullptr};
        std::size_t indexCapacity{0};

        std::vector<Vertex> vertices{};
        std::vector<std::uint32_t> indices{};
        std::size_t batchStartIndex{0};
        bool overflowWarned{false};
        bool growPending{false};
        Vec2f drawOffset{};
        // Presentation transform (see Renderer2D::setContentTransform). Identity by
        // default: geometry is pushed unchanged unless a host opts in.
        Vec2f contentScale{1.0f, 1.0f};
        Vec2f contentOffset{};
        TextureHandle batchTexture{kInvalidTexture};
        std::uint32_t drawCalls{0};
        std::uint32_t vertexCount{0};

        // Textures: handle == index + 1.
        std::vector<Texture> textures{};
        std::unordered_map<std::string, TextureHandle> namedTextures{};
        TextureHandle whiteTexture{kInvalidTexture};
        TextureHandle circleTexture{kInvalidTexture};
        TextureHandle missingTexture{kInvalidTexture};
        TextureHandle fontTexture{kInvalidTexture};
        std::vector<std::uint8_t> fontPixels{};

        // ---- lifecycle --------------------------------------------------------
        void shutdown();

        bool createGraphicsPipelines(std::string *error);

        bool createFrameResources(std::string *error);

        bool createBuiltinTextures(std::string *error);

        void destroyTextures();

        void destroyDynamicBuffers();

        // ---- lifecycle --------------------------------------------------------
        bool initialize(void *nativeWindow, int width, int height, bool vsync, bool validation,
                        std::string *error);

        bool initializeExternal(const gfx::ExternalVulkanContext &vk, const gfx::SurfaceState &surface,
                                int width, int height, bool vsync, std::string *error);

        bool finalizeInitialization(std::string *error);

        // ---- batching ---------------------------------------------------------
        void beginFrame(Color clearColor);

        void endFrame();

        void flush();

        void ensureDynamicBuffers(std::size_t vertexBytes, std::size_t indexBytes);

        void addQuad(TextureHandle texture, const Vec2f corners[4], const Vec2f uvs[4],
                     const Color &c0, const Color &c1, const Color &c2, const Color &c3);

        void addTexturedRect(TextureHandle texture, const Rect &destination, const Rect &source,
                             Color tint, float rotation, Vec2f origin);

        [[nodiscard]] TextureInfo textureInfo(TextureHandle handle) const;

        [[nodiscard]] TextureHandle normalizeTexture(TextureHandle handle) const;

        // ---- textures ---------------------------------------------------------
        TextureHandle createTexture(const std::string &name, const std::uint8_t *rgba, int width,
                                    int height, std::string *error);

        bool updateTextureRegion(TextureHandle handle, int x, int y, int width, int height,
                                 const std::uint8_t *rgba, std::string *error);

        Texture *textureFor(TextureHandle handle);

        // ---- TextureSink ------------------------------------------------------
        TextureHandle uploadRgba(std::string_view name, const std::uint8_t *rgba, int width,
                                 int height) override;

        TextureHandle builtinWhite() override { return whiteTexture; }
        TextureHandle builtinCircle() override { return circleTexture; }
        TextureHandle builtinMissing() override { return missingTexture; }
        TextureInfo info(TextureHandle handle) const override { return textureInfo(handle); }
    };

    bool Renderer2D::Impl::finalizeInitialization(std::string *error)
    {
        if (!createGraphicsPipelines(error))
        {
            context->shutdown();
            context.reset();
            return false;
        }
        if (!createFrameResources(error))
        {
            shutdown();
            return false;
        }
        if (!createBuiltinTextures(error))
        {
            shutdown();
            return false;
        }
        ensureDynamicBuffers(kInitialVertexCapacity, kInitialIndexCapacity);
        if (vertexMapped == nullptr || indexMapped == nullptr)
        {
            if (error != nullptr) *error = "failed to allocate the dynamic sprite geometry buffers";
            shutdown();
            return false;
        }
        initialized = true;
        return true;
    }

    bool Renderer2D::Impl::initialize(void *nativeWindow, int width, int height, bool vsync,
                                      bool validation, std::string *error)
    {
        logicalWidth = std::max(1, width);
        logicalHeight = std::max(1, height);
        context = std::make_unique<detail::VulkanContext>();
        auto *window = static_cast<GLFWwindow *>(nativeWindow);
        if (!context->initialize(window, logicalWidth, logicalHeight, vsync, validation, error))
        {
            context.reset();
            return false;
        }
        return finalizeInitialization(error);
    }

    bool Renderer2D::Impl::initializeExternal(const gfx::ExternalVulkanContext &vk,
                                              const gfx::SurfaceState &surface, int width, int height,
                                              bool vsync, std::string *error)
    {
        logicalWidth = std::max(1, width);
        logicalHeight = std::max(1, height);
        if (surface.pixelWidth <= 0 || surface.pixelHeight <= 0)
        {
            if (error != nullptr)
            {
                *error = "the host Vulkan surface has no drawable size yet; retry after the first expose";
            }
            return false;
        }
        context = std::make_unique<detail::VulkanContext>();
        if (!context->initializeExternal(vk.instance, vk.surface, surface.pixelWidth,
                                         surface.pixelHeight, logicalWidth, logicalHeight, vsync))
        {
            context.reset();
            if (error != nullptr) *error = "failed to initialize the Vulkan context on the host surface";
            return false;
        }
        return finalizeInitialization(error);
    }

    bool Renderer2D::Impl::createGraphicsPipelines(std::string *error)
    {
        VkDevice device = context->device();

        const VkDescriptorSetLayoutBinding frameBinding{
            0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1,
            VK_SHADER_STAGE_VERTEX_BIT, nullptr
        };
        VkDescriptorSetLayoutCreateInfo frameLayoutInfo{};
        frameLayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        frameLayoutInfo.bindingCount = 1;
        frameLayoutInfo.pBindings = &frameBinding;
        if (vkCreateDescriptorSetLayout(device, &frameLayoutInfo, nullptr, &frameSetLayout) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateDescriptorSetLayout(frame)");
        }

        const VkDescriptorSetLayoutBinding textureBinding{
            0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
            VK_SHADER_STAGE_FRAGMENT_BIT, nullptr
        };
        VkDescriptorSetLayoutCreateInfo textureLayoutInfo{};
        textureLayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        textureLayoutInfo.bindingCount = 1;
        textureLayoutInfo.pBindings = &textureBinding;
        if (vkCreateDescriptorSetLayout(device, &textureLayoutInfo, nullptr, &textureSetLayout) !=
            VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateDescriptorSetLayout(texture)");
        }

        const VkDescriptorSetLayout layouts[] = {frameSetLayout, textureSetLayout};
        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.setLayoutCount = 2;
        layoutInfo.pSetLayouts = layouts;
        if (vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreatePipelineLayout");
        }

        VkShaderModuleCreateInfo shaderInfo{};
        shaderInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        shaderInfo.codeSize = embedded::kSpriteVert.wordCount * sizeof(std::uint32_t);
        shaderInfo.pCode = embedded::kSpriteVert.words;
        if (vkCreateShaderModule(device, &shaderInfo, nullptr, &vertexShader) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateShaderModule(vertex)");
        }
        shaderInfo.codeSize = embedded::kSpriteFrag.wordCount * sizeof(std::uint32_t);
        shaderInfo.pCode = embedded::kSpriteFrag.words;
        if (vkCreateShaderModule(device, &shaderInfo, nullptr, &fragmentShader) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateShaderModule(fragment)");
        }

        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertexShader;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragmentShader;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        VkVertexInputAttributeDescription attributes[3]{};
        attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, x)};
        attributes[1] = {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, u)};
        attributes[2] = {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, r)};

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = 3;
        vertexInput.pVertexAttributeDescriptions = attributes;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo rasterizer{};
        rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.cullMode = VK_CULL_MODE_NONE;
        rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterizer.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo colorBlending{};
        colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &blendAttachment;

        const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = 2;
        dynamicState.pDynamicStates = dynamicStates;

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisampling;
        pipelineInfo.pColorBlendState = &colorBlending;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = pipelineLayout;
        pipelineInfo.renderPass = context->renderPass();
        pipelineInfo.subpass = 0;
        if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) !=
            VK_SUCCESS) { return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateGraphicsPipelines"); }
        pipelineGeneration = context->renderPassGeneration();

        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        samplerInfo.anisotropyEnable = VK_FALSE;
        samplerInfo.borderColor = VK_BORDER_COLOR_INT_TRANSPARENT_BLACK;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        samplerInfo.minLod = 0.0f;
        samplerInfo.maxLod = 0.0f;
        if (vkCreateSampler(device, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateSampler");
        }
        return true;
    }

    bool Renderer2D::Impl::createFrameResources(std::string *error)
    {
        VkDevice device = context->device();
        VkPhysicalDevice physicalDevice = context->physicalDevice();

        VkDescriptorPoolSize uniformSize{};
        uniformSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        uniformSize.descriptorCount = detail::kFramesInFlight;
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = detail::kFramesInFlight;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &uniformSize;
        if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &uniformPool) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateDescriptorPool(frame)");
        }

        std::array<VkDescriptorSetLayout, detail::kFramesInFlight> layouts{};
        layouts.fill(frameSetLayout);
        VkDescriptorSetAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocateInfo.descriptorPool = uniformPool;
        allocateInfo.descriptorSetCount = detail::kFramesInFlight;
        allocateInfo.pSetLayouts = layouts.data();
        if (vkAllocateDescriptorSets(device, &allocateInfo, uniformSets.data()) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkAllocateDescriptorSets(frame)");
        }

        for (int i = 0; i < detail::kFramesInFlight; ++i)
        {
            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = sizeof(detail::FrameUniform);
            bufferInfo.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            if (vkCreateBuffer(device, &bufferInfo, nullptr, &uniformBuffers[i]) != VK_SUCCESS)
            {
                return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateBuffer(uniform)");
            }
            VkMemoryRequirements requirements{};
            vkGetBufferMemoryRequirements(device, uniformBuffers[i], &requirements);
            const std::uint32_t memoryType =
                    findMemoryType(physicalDevice, requirements.memoryTypeBits,
                                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            VkMemoryAllocateInfo memoryInfo{};
            memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            memoryInfo.allocationSize = requirements.size;
            memoryInfo.memoryTypeIndex = memoryType;
            if (memoryType == UINT32_MAX ||
                vkAllocateMemory(device, &memoryInfo, nullptr, &uniformMemory[i]) != VK_SUCCESS)
            {
                return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkAllocateMemory(uniform)");
            }
            vkBindBufferMemory(device, uniformBuffers[i], uniformMemory[i], 0);
            vkMapMemory(device, uniformMemory[i], 0, sizeof(detail::FrameUniform), 0,
                        &uniformMapped[i]);

            VkDescriptorBufferInfo bufferDescriptor{uniformBuffers[i], 0, sizeof(detail::FrameUniform)};
            VkWriteDescriptorSet write{};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = uniformSets[i];
            write.dstBinding = 0;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            write.pBufferInfo = &bufferDescriptor;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }

        VkDescriptorPoolSize textureSize{};
        textureSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        textureSize.descriptorCount = 4096;
        VkDescriptorPoolCreateInfo texturePoolInfo{};
        texturePoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        texturePoolInfo.maxSets = 4096;
        texturePoolInfo.poolSizeCount = 1;
        texturePoolInfo.pPoolSizes = &textureSize;
        if (vkCreateDescriptorPool(device, &texturePoolInfo, nullptr, &texturePool) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateDescriptorPool(texture)");
        }

        VkCommandPoolCreateInfo uploadPoolInfo{};
        uploadPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        uploadPoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        uploadPoolInfo.queueFamilyIndex = context->graphicsQueueFamily();
        if (vkCreateCommandPool(device, &uploadPoolInfo, nullptr, &uploadPool) != VK_SUCCESS)
        {
            return checkVk(VK_ERROR_INITIALIZATION_FAILED, error, "vkCreateCommandPool(upload)");
        }
        return true;
    }

    bool Renderer2D::Impl::createBuiltinTextures(std::string *error)
    {
        // 1x1 white.
        const std::uint8_t whitePixel[4] = {255, 255, 255, 255};
        whiteTexture = createTexture("__white", whitePixel, 1, 1, error);
        if (whiteTexture == kInvalidTexture) return false;

        // Anti-aliased circle.
        constexpr int circleSize = 64;
        std::vector<std::uint8_t> circle(static_cast<std::size_t>(circleSize) * circleSize * 4, 0);
        const float radius = circleSize * 0.5f;
        for (int y = 0; y < circleSize; ++y)
        {
            for (int x = 0; x < circleSize; ++x)
            {
                const float dx = (static_cast<float>(x) + 0.5f) - radius;
                const float dy = (static_cast<float>(y) + 0.5f) - radius;
                const float distance = std::sqrt(dx * dx + dy * dy);
                float alpha = 0.0f;
                if (distance <= radius - 1.0f) { alpha = 1.0f; } else if (distance < radius)
                {
                    alpha = radius - distance;
                }
                const std::size_t index = (static_cast<std::size_t>(y) * circleSize + x) * 4;
                circle[index + 0] = 255;
                circle[index + 1] = 255;
                circle[index + 2] = 255;
                circle[index + 3] = static_cast<std::uint8_t>(clamp(alpha, 0.0f, 1.0f) * 255.0f);
            }
        }
        circleTexture = createTexture("__circle", circle.data(), circleSize, circleSize, error);
        if (circleTexture == kInvalidTexture) return false;

        // Missing-texture checker.
        constexpr int missingSize = 32;
        std::vector<std::uint8_t> missing(static_cast<std::size_t>(missingSize) * missingSize * 4);
        for (int y = 0; y < missingSize; ++y)
        {
            for (int x = 0; x < missingSize; ++x)
            {
                const bool even = ((x / 8) + (y / 8)) % 2 == 0;
                const std::size_t index = (static_cast<std::size_t>(y) * missingSize + x) * 4;
                missing[index + 0] = even ? 255 : 24;
                missing[index + 1] = even ? 0 : 24;
                missing[index + 2] = even ? 255 : 24;
                missing[index + 3] = 255;
            }
        }
        missingTexture = createTexture("__missing", missing.data(), missingSize, missingSize, error);
        if (missingTexture == kInvalidTexture) return false;

        // Bitmap font atlas (5x7 glyphs inside 6x9 cells, 16x8 grid). The atlas is
        // indexed by (character - 0x20), matching drawText()'s lookup: cell 0 is
        // ASCII space, cell 95 is DEL. Storing by raw codepoint would offset every
        // glyph by 32 cells.
        fontPixels.assign(static_cast<std::size_t>(kFontAtlasWidth) * kFontAtlasHeight * 4, 0);
        for (int glyph = embedded::kFontFirstChar; glyph <= embedded::kFontLastChar; ++glyph)
        {
            const int index = glyph - embedded::kFontFirstChar;
            const int cellX = (index % kFontAtlasColumns) * kFontCellWidth;
            const int cellY = (index / kFontAtlasColumns) * kFontCellHeight;
            for (int column = 0; column < kFontGlyphWidth; ++column)
            {
                const std::uint8_t bits = embedded::kFontColumns[glyph][column];
                for (int row = 0; row < kFontGlyphHeight; ++row)
                {
                    if ((bits & (1u << row)) == 0u) { continue; }
                    const int x = cellX + column;
                    const int y = cellY + row;
                    const std::size_t index =
                            (static_cast<std::size_t>(y) * kFontAtlasWidth + static_cast<std::size_t>(x)) * 4;
                    fontPixels[index + 0] = 255;
                    fontPixels[index + 1] = 255;
                    fontPixels[index + 2] = 255;
                    fontPixels[index + 3] = 255;
                }
            }
        }
        fontTexture = createTexture("__font", fontPixels.data(), kFontAtlasWidth, kFontAtlasHeight, error);
        return fontTexture != kInvalidTexture;
    }

    void Renderer2D::Impl::destroyTextures()
    {
        if (context == nullptr || context->device() == VK_NULL_HANDLE)
        {
            textures.clear();
            return;
        }
        VkDevice device = context->device();
        for (Texture &texture: textures)
        {
            if (texture.view != VK_NULL_HANDLE) vkDestroyImageView(device, texture.view, nullptr);
            if (texture.image != VK_NULL_HANDLE) vkDestroyImage(device, texture.image, nullptr);
            if (texture.memory != VK_NULL_HANDLE) vkFreeMemory(device, texture.memory, nullptr);
        }
        textures.clear();
        namedTextures.clear();
        whiteTexture = circleTexture = missingTexture = fontTexture = kInvalidTexture;
    }

    void Renderer2D::Impl::destroyDynamicBuffers()
    {
        if (context == nullptr || context->device() == VK_NULL_HANDLE) { return; }
        VkDevice device = context->device();
        if (vertexMapped != nullptr) vkUnmapMemory(device, vertexMemory);
        vertexMapped = nullptr;
        if (vertexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, vertexBuffer, nullptr);
        if (vertexMemory != VK_NULL_HANDLE) vkFreeMemory(device, vertexMemory, nullptr);
        vertexBuffer = VK_NULL_HANDLE;
        vertexMemory = VK_NULL_HANDLE;
        vertexCapacity = 0;
        if (indexMapped != nullptr) vkUnmapMemory(device, indexMemory);
        indexMapped = nullptr;
        if (indexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, indexBuffer, nullptr);
        if (indexMemory != VK_NULL_HANDLE) vkFreeMemory(device, indexMemory, nullptr);
        indexBuffer = VK_NULL_HANDLE;
        indexMemory = VK_NULL_HANDLE;
        indexCapacity = 0;
    }

    void Renderer2D::Impl::shutdown()
    {
        if (context != nullptr)
        {
            context->waitIdle();
            destroyTextures();
            destroyDynamicBuffers();
            VkDevice device = context->device();
            if (pipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;
            if (pipelineLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
            pipelineLayout = VK_NULL_HANDLE;
            if (frameSetLayout != VK_NULL_HANDLE) vkDestroyDescriptorSetLayout(device, frameSetLayout, nullptr);
            frameSetLayout = VK_NULL_HANDLE;
            if (textureSetLayout != VK_NULL_HANDLE)
                vkDestroyDescriptorSetLayout(device, textureSetLayout, nullptr);
            textureSetLayout = VK_NULL_HANDLE;
            if (vertexShader != VK_NULL_HANDLE) vkDestroyShaderModule(device, vertexShader, nullptr);
            vertexShader = VK_NULL_HANDLE;
            if (fragmentShader != VK_NULL_HANDLE) vkDestroyShaderModule(device, fragmentShader, nullptr);
            fragmentShader = VK_NULL_HANDLE;
            if (sampler != VK_NULL_HANDLE) vkDestroySampler(device, sampler, nullptr);
            sampler = VK_NULL_HANDLE;
            if (uniformPool != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, uniformPool, nullptr);
            uniformPool = VK_NULL_HANDLE;
            if (texturePool != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, texturePool, nullptr);
            texturePool = VK_NULL_HANDLE;
            if (uploadPool != VK_NULL_HANDLE) vkDestroyCommandPool(device, uploadPool, nullptr);
            uploadPool = VK_NULL_HANDLE;
            for (int i = 0; i < detail::kFramesInFlight; ++i)
            {
                if (uniformMapped[i] != nullptr)
                {
                    vkUnmapMemory(device, uniformMemory[i]);
                    uniformMapped[i] = nullptr;
                }
                if (uniformBuffers[i] != VK_NULL_HANDLE)
                {
                    vkDestroyBuffer(device, uniformBuffers[i], nullptr);
                    uniformBuffers[i] = VK_NULL_HANDLE;
                }
                if (uniformMemory[i] != VK_NULL_HANDLE)
                {
                    vkFreeMemory(device, uniformMemory[i], nullptr);
                    uniformMemory[i] = VK_NULL_HANDLE;
                }
            }
            context->shutdown();
            context.reset();
        }
        initialized = false;
        frameActive = false;
    }

    // ---- batching -------------------------------------------------------------

    void Renderer2D::Impl::beginFrame(Color clearColor)
    {
        if (!initialized || context == nullptr)
        {
            frameActive = false;
            return;
        }
        if (growPending)
        {
            growPending = false;
            ensureDynamicBuffers(vertexCapacity * 2, indexCapacity * 2);
        }
        // Recreate the pipeline if the swapchain render pass was replaced.
        if (context->renderPassGeneration() != pipelineGeneration)
        {
            context->waitIdle();
            VkDevice device = context->device();
            if (pipeline != VK_NULL_HANDLE)
            {
                vkDestroyPipeline(device, pipeline, nullptr);
                pipeline = VK_NULL_HANDLE;
            }
            std::string error;
            if (!createGraphicsPipelines(&error))
            {
                VSTG_LOG_ERROR("renderer: pipeline recreation failed: %s", error.c_str());
                frameActive = false;
                return;
            }
        }
        if (!context->beginFrame(clearColor))
        {
            frameActive = false;
            return;
        }
        frameActive = true;
        vertices.clear();
        indices.clear();
        batchStartIndex = 0;
        overflowWarned = false;
        batchTexture = kInvalidTexture;
        drawCalls = 0;
        vertexCount = 0;

        const std::uint32_t frame = context->currentFrame();
        detail::FrameUniform uniform{};
        std::memset(&uniform, 0, sizeof(uniform));
        uniform.projection[0] = 2.0f / static_cast<float>(logicalWidth);
        uniform.projection[5] = 2.0f / static_cast<float>(logicalHeight);
        uniform.projection[10] = 1.0f;
        uniform.projection[12] = -1.0f;
        uniform.projection[13] = -1.0f;
        uniform.projection[15] = 1.0f;
        std::memcpy(uniformMapped[frame], &uniform, sizeof(uniform));
    }

    void Renderer2D::Impl::endFrame()
    {
        if (!initialized || context == nullptr) { return; }
        if (frameActive)
        {
            flush();
            // Upload the whole frame's geometry once. Draws were recorded earlier but
            // the GPU only executes them after submission, so all commands see this
            // final buffer content.
            if (!vertices.empty())
            {
                std::memcpy(vertexMapped, vertices.data(), vertices.size() * sizeof(Vertex));
                std::memcpy(indexMapped, indices.data(), indices.size() * sizeof(std::uint32_t));
            }
            context->endFrame();
            frameActive = false;
        }
    }

    void Renderer2D::Impl::ensureDynamicBuffers(std::size_t vertexBytes, std::size_t indexBytes)
    {
        if (context == nullptr) { return; }
        VkDevice device = context->device();
        VkPhysicalDevice physicalDevice = context->physicalDevice();
        const auto grow = [&](std::size_t needed, std::size_t &capacity, VkBuffer &buffer,
                              VkDeviceMemory &memory, void *&mapped, VkBufferUsageFlags usage)
        {
            if (needed <= capacity) { return; }
            std::size_t newCapacity = std::max<std::size_t>(
                needed, capacity == 0 ? kInitialVertexCapacity : capacity * 2);
            context->waitIdle();
            if (mapped != nullptr)
            {
                vkUnmapMemory(device, memory);
                mapped = nullptr;
            }
            if (buffer != VK_NULL_HANDLE) vkDestroyBuffer(device, buffer, nullptr);
            if (memory != VK_NULL_HANDLE) vkFreeMemory(device, memory, nullptr);
            buffer = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;

            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = newCapacity;
            bufferInfo.usage = usage;
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            if (vkCreateBuffer(device, &bufferInfo, nullptr, &buffer) != VK_SUCCESS) { return; }
            VkMemoryRequirements requirements{};
            vkGetBufferMemoryRequirements(device, buffer, &requirements);
            const std::uint32_t memoryType =
                    findMemoryType(physicalDevice, requirements.memoryTypeBits,
                                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                   VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            VkMemoryAllocateInfo memoryInfo{};
            memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            memoryInfo.allocationSize = requirements.size;
            memoryInfo.memoryTypeIndex = memoryType;
            if (vkAllocateMemory(device, &memoryInfo, nullptr, &memory) != VK_SUCCESS) { return; }
            vkBindBufferMemory(device, buffer, memory, 0);
            vkMapMemory(device, memory, 0, newCapacity, 0, &mapped);
            capacity = newCapacity;
        };
        grow(vertexBytes, vertexCapacity, vertexBuffer, vertexMemory, vertexMapped,
             VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        grow(indexBytes, indexCapacity, indexBuffer, indexMemory, indexMapped,
             VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    }

    void Renderer2D::Impl::flush()
    {
        if (!frameActive || context == nullptr || indices.size() <= batchStartIndex)
        {
            batchStartIndex = indices.size();
            return;
        }
        const TextureHandle drawTexture = normalizeTexture(batchTexture);
        if (drawTexture == kInvalidTexture || drawTexture > textures.size())
        {
            batchStartIndex = indices.size();
            return;
        }
        VkCommandBuffer commandBuffer = context->currentCommandBuffer();
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &offset);
        vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT32);
        const std::uint32_t frame = context->currentFrame();
        VkDescriptorSet sets[2] = {uniformSets[frame], VK_NULL_HANDLE};
        sets[1] = textures[drawTexture - 1].descriptor;
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 2,
                                sets, 0, nullptr);
        const auto firstIndex = static_cast<std::uint32_t>(batchStartIndex);
        const auto indexCount = static_cast<std::uint32_t>(indices.size() - batchStartIndex);
        vkCmdDrawIndexed(commandBuffer, indexCount, 1, firstIndex, 0, 0);
        ++drawCalls;
        batchStartIndex = indices.size();
    }

    void Renderer2D::Impl::addQuad(TextureHandle texture, const Vec2f corners[4], const Vec2f uvs[4],
                                   const Color &c0, const Color &c1, const Color &c2, const Color &c3)
    {
        if (!frameActive) { return; }
        texture = normalizeTexture(texture);
        if (texture == kInvalidTexture) { return; }
        if (vertices.size() + 4 > vertexCapacity / sizeof(Vertex) ||
            indices.size() + 6 > indexCapacity / sizeof(std::uint32_t))
        {
            if (!overflowWarned)
            {
                overflowWarned = true;
                VSTG_LOG_WARN("renderer: geometry overflow (verts %zu/%zu, indices %zu/%zu); "
                              "growing for the next frame",
                              vertices.size(), vertexCapacity / sizeof(Vertex), indices.size(),
                              indexCapacity / sizeof(std::uint32_t));
            }
            // Geometry cannot be grown while a command buffer is recording (the
            // recorded draws reference the old buffer), so grow before the next
            // beginFrame().
            growPending = true;
            return;
        }
        if (texture != batchTexture)
        {
            flush();
            batchTexture = texture;
        }
        const auto base = static_cast<std::uint32_t>(vertices.size());
        const Color colors[4] = {c0, c1, c2, c3};
        for (int i = 0; i < 4; ++i)
        {
            Vertex vertex{};
            vertex.x = (corners[i].x + drawOffset.x) * contentScale.x + contentOffset.x;
            vertex.y = (corners[i].y + drawOffset.y) * contentScale.y + contentOffset.y;
            vertex.u = uvs[i].x;
            vertex.v = uvs[i].y;
            vertex.r = colors[i].r;
            vertex.g = colors[i].g;
            vertex.b = colors[i].b;
            vertex.a = colors[i].a;
            vertices.push_back(vertex);
        }
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 0);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
        vertexCount += 4;
    }

    void Renderer2D::Impl::addTexturedRect(TextureHandle texture, const Rect &destination,
                                           const Rect &source, Color tint, float rotation, Vec2f origin)
    {
        const TextureInfo textureDescription = textureInfo(texture);
        const float textureWidth = std::max(1, textureDescription.width);
        const float textureHeight = std::max(1, textureDescription.height);
        Rect src = source;
        if (src.w <= 0.0f || src.h <= 0.0f) { src = Rect{0.0f, 0.0f, textureWidth, textureHeight}; }
        // Clamp the source rectangle into the atlas; U/Vs outside [0,1] are allowed
        // for tiling backgrounds.
        const float u0 = src.x / textureWidth;
        const float v0 = src.y / textureHeight;
        const float u1 = (src.x + src.w) / textureWidth;
        const float v1 = (src.y + src.h) / textureHeight;

        Vec2f local[4] = {
            {0.0f, 0.0f},
            {destination.w, 0.0f},
            {destination.w, destination.h},
            {0.0f, destination.h}
        };
        if (rotation != 0.0f)
        {
            const float c = std::cos(rotation);
            const float s = std::sin(rotation);
            for (Vec2f &point: local)
            {
                const Vec2f relative = point - origin;
                point = origin + Vec2f{relative.x * c - relative.y * s, relative.x * s + relative.y * c};
            }
        }
        Vec2f corners[4];
        for (int i = 0; i < 4; ++i) { corners[i] = Vec2f{local[i].x + destination.x, local[i].y + destination.y}; }
        const Vec2f uvs[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
        addQuad(texture, corners, uvs, tint, tint, tint, tint);
    }

    TextureInfo Renderer2D::Impl::textureInfo(TextureHandle handle) const
    {
        TextureInfo result;
        if (handle == kInvalidTexture || handle > textures.size()) { return result; }
        const Texture &texture = textures[handle - 1];
        result.width = texture.width;
        result.height = texture.height;
        result.name = texture.name;
        return result;
    }

    TextureHandle Renderer2D::Impl::normalizeTexture(TextureHandle handle) const
    {
        if (handle == kInvalidTexture || handle > textures.size())
        {
            return whiteTexture != kInvalidTexture ? whiteTexture : kInvalidTexture;
        }
        return handle;
    }

    // ---- textures -------------------------------------------------------------

    Renderer2D::Impl::Texture *Renderer2D::Impl::textureFor(TextureHandle handle)
    {
        if (handle == kInvalidTexture || handle > textures.size()) { return nullptr; }
        return &textures[handle - 1];
    }

    TextureHandle Renderer2D::Impl::createTexture(const std::string &name, const std::uint8_t *rgba,
                                                  int width, int height, std::string *error)
    {
        if (context == nullptr || rgba == nullptr || width <= 0 || height <= 0)
        {
            if (error != nullptr) *error = "invalid texture data";
            return kInvalidTexture;
        }
        if (textures.size() >= 4096)
        {
            if (error != nullptr) *error = "texture capacity exceeded (4096)";
            return kInvalidTexture;
        }
        VkDevice device = context->device();
        VkPhysicalDevice physicalDevice = context->physicalDevice();
        const VkDeviceSize imageSize =
                static_cast<VkDeviceSize>(width) * static_cast<VkDeviceSize>(height) * 4u;

        Texture texture;
        texture.width = width;
        texture.height = height;
        texture.name = name;

        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
        imageInfo.extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1};
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (vkCreateImage(device, &imageInfo, nullptr, &texture.image) != VK_SUCCESS)
        {
            if (error != nullptr) *error = "vkCreateImage failed";
            return kInvalidTexture;
        }
        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device, texture.image, &requirements);
        VkMemoryAllocateInfo memoryInfo{};
        memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        memoryInfo.allocationSize = requirements.size;
        memoryInfo.memoryTypeIndex =
                findMemoryType(physicalDevice, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (memoryInfo.memoryTypeIndex == UINT32_MAX ||
            vkAllocateMemory(device, &memoryInfo, nullptr, &texture.memory) != VK_SUCCESS)
        {
            vkDestroyImage(device, texture.image, nullptr);
            if (error != nullptr) *error = "vkAllocateMemory(image) failed";
            return kInvalidTexture;
        }
        vkBindImageMemory(device, texture.image, texture.memory, 0);

        // Staging buffer.
        VkBuffer stagingBuffer = VK_NULL_HANDLE;
        VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
        VkBufferCreateInfo stagingInfo{};
        stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        stagingInfo.size = imageSize;
        stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device, &stagingInfo, nullptr, &stagingBuffer) != VK_SUCCESS)
        {
            vkDestroyImage(device, texture.image, nullptr);
            vkFreeMemory(device, texture.memory, nullptr);
            if (error != nullptr) *error = "vkCreateBuffer(staging) failed";
            return kInvalidTexture;
        }
        vkGetBufferMemoryRequirements(device, stagingBuffer, &requirements);
        memoryInfo.allocationSize = requirements.size;
        memoryInfo.memoryTypeIndex = findMemoryType(physicalDevice, requirements.memoryTypeBits,
                                                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (memoryInfo.memoryTypeIndex == UINT32_MAX ||
            vkAllocateMemory(device, &memoryInfo, nullptr, &stagingMemory) != VK_SUCCESS)
        {
            vkDestroyBuffer(device, stagingBuffer, nullptr);
            vkDestroyImage(device, texture.image, nullptr);
            vkFreeMemory(device, texture.memory, nullptr);
            if (error != nullptr) *error = "vkAllocateMemory(staging) failed";
            return kInvalidTexture;
        }
        vkBindBufferMemory(device, stagingBuffer, stagingMemory, 0);
        void *mapped = nullptr;
        vkMapMemory(device, stagingMemory, 0, imageSize, 0, &mapped);
        std::memcpy(mapped, rgba, static_cast<std::size_t>(imageSize));
        vkUnmapMemory(device, stagingMemory);

        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        VkCommandBufferAllocateInfo commandAllocateInfo{};
        commandAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        commandAllocateInfo.commandPool = uploadPool;
        commandAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandAllocateInfo.commandBufferCount = 1;
        vkAllocateCommandBuffers(device, &commandAllocateInfo, &commandBuffer);
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);

        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture.image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        VkBufferImageCopy copyRegion{};
        copyRegion.bufferOffset = 0;
        copyRegion.bufferRowLength = 0;
        copyRegion.bufferImageHeight = 0;
        copyRegion.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copyRegion.imageOffset = {0, 0, 0};
        copyRegion.imageExtent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1};
        vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, texture.image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                             &barrier);
        vkEndCommandBuffer(commandBuffer);

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        vkQueueSubmit(context->graphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(context->graphicsQueue());

        vkFreeCommandBuffers(device, uploadPool, 1, &commandBuffer);
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = texture.image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
        viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        if (vkCreateImageView(device, &viewInfo, nullptr, &texture.view) != VK_SUCCESS)
        {
            vkDestroyImage(device, texture.image, nullptr);
            vkFreeMemory(device, texture.memory, nullptr);
            if (error != nullptr) *error = "vkCreateImageView failed";
            return kInvalidTexture;
        }

        VkDescriptorSetAllocateInfo descriptorAllocateInfo{};
        descriptorAllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        descriptorAllocateInfo.descriptorPool = texturePool;
        descriptorAllocateInfo.descriptorSetCount = 1;
        descriptorAllocateInfo.pSetLayouts = &textureSetLayout;
        if (vkAllocateDescriptorSets(device, &descriptorAllocateInfo, &texture.descriptor) != VK_SUCCESS)
        {
            vkDestroyImageView(device, texture.view, nullptr);
            vkDestroyImage(device, texture.image, nullptr);
            vkFreeMemory(device, texture.memory, nullptr);
            if (error != nullptr) *error = "vkAllocateDescriptorSets(texture) failed";
            return kInvalidTexture;
        }
        VkDescriptorImageInfo imageDescriptor{
            sampler, texture.view,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = texture.descriptor;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &imageDescriptor;
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

        textures.push_back(std::move(texture));
        const TextureHandle handle = static_cast<TextureHandle>(textures.size());
        if (!name.empty()) { namedTextures[name] = handle; }
        return handle;
    }

    TextureHandle Renderer2D::Impl::uploadRgba(std::string_view name, const std::uint8_t *rgba,
                                               int width, int height)
    {
        std::string error;
        const TextureHandle handle =
                createTexture(std::string(name), rgba, width, height, &error);
        if (handle == kInvalidTexture)
        {
            VSTG_LOG_ERROR("texture upload '%s' failed: %s", std::string(name).c_str(), error.c_str());
        }
        return handle;
    }

    bool Renderer2D::Impl::updateTextureRegion(TextureHandle handle, int x, int y, int width,
                                               int height, const std::uint8_t *rgba,
                                               std::string *error)
    {
        Texture *texture = textureFor(handle);
        if (texture == nullptr || rgba == nullptr)
        {
            if (error != nullptr) *error = "invalid texture handle or pixel data";
            return false;
        }
        if (x < 0 || y < 0 || width <= 0 || height <= 0 || x + width > texture->width ||
            y + height > texture->height)
        {
            if (error != nullptr) *error = "texture update outside the image bounds";
            return false;
        }
        if (context == nullptr)
        {
            if (error != nullptr) *error = "renderer is not initialized";
            return false;
        }
        VkDevice device = context->device();
        const VkDeviceSize imageSize =
                static_cast<VkDeviceSize>(width) * static_cast<VkDeviceSize>(height) * 4u;

        VkBuffer stagingBuffer = VK_NULL_HANDLE;
        VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
        VkBufferCreateInfo stagingInfo{};
        stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        stagingInfo.size = imageSize;
        stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(device, &stagingInfo, nullptr, &stagingBuffer) != VK_SUCCESS)
        {
            if (error != nullptr) *error = "vkCreateBuffer(update staging) failed";
            return false;
        }
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device, stagingBuffer, &requirements);
        VkMemoryAllocateInfo memoryInfo{};
        memoryInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        memoryInfo.allocationSize = requirements.size;
        memoryInfo.memoryTypeIndex = findMemoryType(
            context->physicalDevice(), requirements.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (memoryInfo.memoryTypeIndex == UINT32_MAX ||
            vkAllocateMemory(device, &memoryInfo, nullptr, &stagingMemory) != VK_SUCCESS)
        {
            vkDestroyBuffer(device, stagingBuffer, nullptr);
            if (error != nullptr) *error = "vkAllocateMemory(update staging) failed";
            return false;
        }
        vkBindBufferMemory(device, stagingBuffer, stagingMemory, 0);
        void *mapped = nullptr;
        vkMapMemory(device, stagingMemory, 0, imageSize, 0, &mapped);
        std::memcpy(mapped, rgba, static_cast<std::size_t>(imageSize));
        vkUnmapMemory(device, stagingMemory);

        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        VkCommandBufferAllocateInfo commandAllocateInfo{};
        commandAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        commandAllocateInfo.commandPool = uploadPool;
        commandAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandAllocateInfo.commandBufferCount = 1;
        vkAllocateCommandBuffers(device, &commandAllocateInfo, &commandBuffer);
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);

        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture->image;
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        VkBufferImageCopy copyRegion{};
        copyRegion.bufferOffset = 0;
        copyRegion.bufferRowLength = 0;
        copyRegion.bufferImageHeight = 0;
        copyRegion.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copyRegion.imageOffset = {x, y, 0};
        copyRegion.imageExtent = {
            static_cast<std::uint32_t>(width),
            static_cast<std::uint32_t>(height), 1
        };
        vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, texture->image,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                             &barrier);
        vkEndCommandBuffer(commandBuffer);

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        const bool submitted =
                vkQueueSubmit(context->graphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE) == VK_SUCCESS;
        if (submitted) { vkQueueWaitIdle(context->graphicsQueue()); }
        vkFreeCommandBuffers(device, uploadPool, 1, &commandBuffer);
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        if (!submitted && error != nullptr) *error = "vkQueueSubmit(texture update) failed";
        return submitted;
    }

    // ===========================================================================
    // Renderer2D public API
    // ===========================================================================

    Renderer2D::Renderer2D() : impl_(std::make_unique<Impl>()) {}

    Renderer2D::~Renderer2D() = default;

    bool Renderer2D::initializeInternal(void *nativeWindow, int logicalWidth, int logicalHeight,
                                        bool vsync, bool validation, std::string *error)
    {
        if (error != nullptr) error->clear();
        if (impl_->initialized) { return true; }
        return impl_->initialize(nativeWindow, logicalWidth, logicalHeight, vsync, validation, error);
    }

    void Renderer2D::shutdownInternal() { impl_->shutdown(); }

    bool Renderer2D::initializeExternal(const ExternalVulkanContext &context, const SurfaceState &surface,
                                        int logicalWidth, int logicalHeight, bool vsync,
                                        std::string *error)
    {
        if (error != nullptr) error->clear();
        if (impl_->initialized) return true;
        return impl_->initializeExternal(context, surface, logicalWidth, logicalHeight, vsync, error);
    }

    void Renderer2D::shutdownExternal() { impl_->shutdown(); }

    bool Renderer2D::externalInitialized() const noexcept
    {
        return impl_->initialized && impl_->context != nullptr && impl_->context->external();
    }

    bool Renderer2D::notifySurfaceResize(const SurfaceState &surface)
    {
        if (impl_->context == nullptr) return false;
        impl_->context->setSurfaceMetrics(surface.pixelWidth, surface.pixelHeight, surface.pixelWidth,
                                          surface.pixelHeight, surface.dpiScale);
        if (surface.pixelWidth <= 0 || surface.pixelHeight <= 0 || !surface.visible) { return false; }
        return true;
    }

    void Renderer2D::notifySurfaceHidden()
    {
        if (impl_->context != nullptr)
        {
            impl_->context->setSurfaceMetrics(0, 0, 0, 0, 1.0f);
            impl_->context->requestSwapchainRecreate();
        }
    }

    SurfaceState Renderer2D::surfaceState() const noexcept
    {
        SurfaceState state{};
        if (impl_->context != nullptr)
        {
            state.pixelWidth = impl_->context->framebufferWidth();
            state.pixelHeight = impl_->context->framebufferHeight();
        }
        return state;
    }

    void Renderer2D::setLogicalSize(int width, int height)
    {
        impl_->logicalWidth = std::max(1, width);
        impl_->logicalHeight = std::max(1, height);
        if (impl_->context != nullptr) { impl_->context->setLogicalSize(impl_->logicalWidth, impl_->logicalHeight); }
    }

    bool Renderer2D::frameActive() const noexcept { return impl_->frameActive; }

    bool Renderer2D::mapWindowToLogical(float windowX, float windowY, float devicePixelRatio,
                                        Vec2f *logical) const
    {
        if (logical == nullptr || impl_->context == nullptr || !impl_->initialized) { return false; }
        const float dpr = devicePixelRatio > 0.0f ? devicePixelRatio : 1.0f;
        const float pixelX = windowX * dpr;
        const float pixelY = windowY * dpr;
        const float scale = impl_->context->contentScale();
        if (!(scale > 0.0f)) { return false; }
        const Vec2f offset = impl_->context->contentOffset();
        logical->x = (pixelX - offset.x) / scale;
        logical->y = (pixelY - offset.y) / scale;
        // Undo the optional content transform so scenes hit-test the coordinates they
        // actually draw in (their authored logical size), not the simulated frame.
        const Vec2f contentScale = impl_->contentScale;
        if (!(contentScale.x > 0.0f) || !(contentScale.y > 0.0f)) { return false; }
        logical->x = (logical->x - impl_->contentOffset.x) / contentScale.x;
        logical->y = (logical->y - impl_->contentOffset.y) / contentScale.y;
        const float contentWidth = static_cast<float>(impl_->logicalWidth) / contentScale.x;
        const float contentHeight = static_cast<float>(impl_->logicalHeight) / contentScale.y;
        return logical->x >= 0.0f && logical->y >= 0.0f &&
               logical->x <= contentWidth && logical->y <= contentHeight;
    }

    void Renderer2D::setContentScaling(ContentScaling mode)
    {
        static_assert(static_cast<int>(ContentScaling::Letterbox) ==
                      static_cast<int>(detail::ViewportScaling::Letterbox),
                      "scaling enums must stay in sync");
        static_assert(static_cast<int>(ContentScaling::Stretch) ==
                      static_cast<int>(detail::ViewportScaling::Stretch),
                      "scaling enums must stay in sync");
        static_assert(static_cast<int>(ContentScaling::IntegerScale) ==
                      static_cast<int>(detail::ViewportScaling::IntegerScale),
                      "scaling enums must stay in sync");
        if (impl_->context != nullptr)
        {
            impl_->context->setContentScaling(static_cast<detail::ViewportScaling>(mode));
        }
    }

    ContentScaling Renderer2D::contentScaling() const noexcept
    {
        return impl_->context != nullptr
                   ? static_cast<ContentScaling>(impl_->context->contentScaling())
                   : ContentScaling::Letterbox;
    }

    TextureHandle Renderer2D::createTextureFromMemory(std::string_view name, const std::uint8_t *rgba,
                                                      int width, int height)
    {
        std::string error;
        const TextureHandle handle = impl_->createTexture(std::string(name), rgba, width, height, &error);
        if (handle == kInvalidTexture)
        {
            VSTG_LOG_ERROR("runtime texture '%s' failed: %s", std::string(name).c_str(), error.c_str());
        }
        return handle;
    }

    bool Renderer2D::updateTextureRegion(TextureHandle handle, int x, int y, int width, int height,
                                         const std::uint8_t *rgba)
    {
        std::string error;
        const bool ok = impl_->updateTextureRegion(handle, x, y, width, height, rgba, &error);
        if (!ok) { VSTG_LOG_ERROR("texture region update failed: %s", error.c_str()); }
        return ok;
    }

    gfx::detail::TextureSink *Renderer2D::textureSink() { return impl_.get(); }

    gfx::detail::VulkanContext *Renderer2D::vulkanContext() { return impl_->context.get(); }

    void Renderer2D::beginFrame(Color clearColor) { impl_->beginFrame(clearColor); }

    void Renderer2D::endFrame() { impl_->endFrame(); }

    void Renderer2D::drawSprite(TextureHandle texture, Rect destination, Rect source, Color tint,
                                float rotationRadians, Vec2f origin)
    {
        if (!impl_->frameActive) return;
        impl_->addTexturedRect(texture, destination, source, tint, rotationRadians, origin);
    }

    void Renderer2D::drawSprite(TextureHandle texture, Vec2f center, Vec2f size, Color tint,
                                float rotationRadians)
    {
        if (!impl_->frameActive) return;
        const Rect destination{center.x - size.x * 0.5f, center.y - size.y * 0.5f, size.x, size.y};
        impl_->addTexturedRect(texture, destination, Rect{0.0f, 0.0f, 0.0f, 0.0f}, tint, rotationRadians,
                               Vec2f{size.x * 0.5f, size.y * 0.5f});
    }

    void Renderer2D::drawRect(Rect rect, Color color)
    {
        if (!impl_->frameActive) return;
        impl_->addTexturedRect(impl_->whiteTexture, rect, Rect{0.0f, 0.0f, 1.0f, 1.0f}, color, 0.0f,
                               Vec2f{0.0f, 0.0f});
    }

    void Renderer2D::drawRectOutline(Rect rect, float thickness, Color color)
    {
        if (!impl_->frameActive) return;
        const float t = std::max(0.0f, thickness);
        drawRect(Rect{rect.x, rect.y, rect.w, t}, color);
        drawRect(Rect{rect.x, rect.y + rect.h - t, rect.w, t}, color);
        drawRect(Rect{rect.x, rect.y + t, t, std::max(0.0f, rect.h - 2.0f * t)}, color);
        drawRect(Rect{rect.x + rect.w - t, rect.y + t, t, std::max(0.0f, rect.h - 2.0f * t)}, color);
    }

    void Renderer2D::drawLine(Vec2f a, Vec2f b, float thickness, Color color)
    {
        if (!impl_->frameActive) return;
        const Vec2f delta = b - a;
        const float length = delta.length();
        if (length < 1.0e-5f) { return; }
        const Vec2f direction = delta / length;
        const Vec2f normal{-direction.y, direction.x};
        const float half = std::max(0.25f, thickness) * 0.5f;
        const Vec2f offset = normal * half;
        const Vec2f localCorners[4] = {a - offset, b - offset, b + offset, a + offset};
        const Vec2f uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        impl_->addQuad(impl_->whiteTexture, localCorners, uvs, color, color, color, color);
    }

    void Renderer2D::drawCircle(Vec2f center, float radius, Color tint, int segments)
    {
        (void) segments; // the built-in anti-aliased circle texture is segment-free
        if (!impl_->frameActive || radius <= 0.0f) return;
        drawSprite(impl_->circleTexture, center, Vec2f{radius * 2.0f, radius * 2.0f}, tint, 0.0f);
    }

    void Renderer2D::drawRing(Vec2f center, float radius, float thickness, Color color, int segments)
    {
        if (!impl_->frameActive || radius <= 0.0f) return;
        const int count = std::max(8, segments);
        Vec2f previous{center.x + radius, center.y};
        for (int i = 1; i <= count; ++i)
        {
            const float angle = kTau * static_cast<float>(i) / static_cast<float>(count);
            const Vec2f point{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
            drawLine(previous, point, thickness, color);
            previous = point;
        }
    }

    void Renderer2D::setDrawOffset(Vec2f offset) { impl_->drawOffset = offset; }

    Vec2f Renderer2D::drawOffset() const noexcept { return impl_->drawOffset; }

    void Renderer2D::setContentTransform(Vec2f scale, Vec2f offset)
    {
        // A degenerate scale would collapse every quad; fall back to identity.
        impl_->contentScale = Vec2f{
            scale.x > 0.0f ? scale.x : 1.0f,
            scale.y > 0.0f ? scale.y : 1.0f
        };
        impl_->contentOffset = offset;
    }

    void Renderer2D::resetContentTransform()
    {
        impl_->contentScale = Vec2f{1.0f, 1.0f};
        impl_->contentOffset = Vec2f{0.0f, 0.0f};
    }

    Vec2f Renderer2D::contentScale() const noexcept { return impl_->contentScale; }

    Vec2f Renderer2D::contentOffset() const noexcept { return impl_->contentOffset; }

    void Renderer2D::drawGradient(Rect rect, Color top, Color bottom)
    {
        if (!impl_->frameActive) return;
        const Vec2f corners[4] = {
            {rect.x, rect.y},
            {rect.x + rect.w, rect.y},
            {rect.x + rect.w, rect.y + rect.h},
            {rect.x, rect.y + rect.h}
        };
        const Vec2f uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        impl_->addQuad(impl_->whiteTexture, corners, uvs, top, top, bottom, bottom);
    }

    void Renderer2D::drawText(std::string_view text, Vec2f position, float scale, Color color,
                              bool shadow)
    {
        if (!impl_->frameActive || text.empty()) return;
        const float clampedScale = std::max(0.5f, scale);
        const float advance = static_cast<float>(kFontCellWidth) * clampedScale;
        const float lineHeight = static_cast<float>(kFontCellHeight) * clampedScale;
        const float glyphWidth = static_cast<float>(kFontGlyphWidth) * clampedScale;
        const float glyphHeight = static_cast<float>(kFontGlyphHeight) * clampedScale;
        const float atlasWidth = static_cast<float>(kFontAtlasWidth);
        const float atlasHeight = static_cast<float>(kFontAtlasHeight);

        const auto drawPass = [&](Vec2f origin, Color passColor)
        {
            float x = origin.x;
            float y = origin.y;
            for (char character: text)
            {
                if (character == '\n')
                {
                    x = origin.x;
                    y += lineHeight;
                    continue;
                }
                int glyph = static_cast<unsigned char>(character);
                if (glyph < 0x20 || glyph > 0x7F) { glyph = '?'; }
                const int index = glyph - 0x20;
                const int cellX = index % kFontAtlasColumns;
                const int cellY = index / kFontAtlasColumns;
                if (glyph != ' ')
                {
                    // Half-texel inset avoids linear-filter bleed between cells.
                    const float u0 = (static_cast<float>(cellX * kFontCellWidth) + 0.5f) / atlasWidth;
                    const float v0 = (static_cast<float>(cellY * kFontCellHeight) + 0.5f) / atlasHeight;
                    const float u1 = (static_cast<float>(cellX * kFontCellWidth + kFontGlyphWidth) - 0.5f) / atlasWidth;
                    const float v1 = (static_cast<float>(cellY * kFontCellHeight + kFontGlyphHeight) - 0.5f) /
                                     atlasHeight;
                    const Vec2f corners[4] = {
                        {x, y},
                        {x + glyphWidth, y},
                        {x + glyphWidth, y + glyphHeight},
                        {x, y + glyphHeight}
                    };
                    const Vec2f uvs[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
                    impl_->addQuad(impl_->fontTexture, corners, uvs, passColor, passColor, passColor,
                                   passColor);
                }
                x += advance;
            }
        };

        if (shadow)
        {
            drawPass(position + Vec2f{clampedScale, clampedScale},
                     Color{0.0f, 0.0f, 0.0f, color.a * 0.65f});
        }
        drawPass(position, color);
    }

    Vec2f Renderer2D::measureText(std::string_view text, float scale) const
    {
        const float clampedScale = std::max(0.5f, scale);
        const float advance = static_cast<float>(kFontCellWidth) * clampedScale;
        const float lineHeight = static_cast<float>(kFontCellHeight) * clampedScale;
        float width = 0.0f;
        float maxWidth = 0.0f;
        int lines = 1;
        for (char character: text)
        {
            if (character == '\n')
            {
                maxWidth = std::max(maxWidth, width);
                width = 0.0f;
                ++lines;
                continue;
            }
            width += advance;
        }
        maxWidth = std::max(maxWidth, width);
        return Vec2f{
            maxWidth > 0.0f ? maxWidth - clampedScale : 0.0f,
            static_cast<float>(lines) * lineHeight
        };
    }

    int Renderer2D::logicalWidth() const noexcept { return impl_->logicalWidth; }
    int Renderer2D::logicalHeight() const noexcept { return impl_->logicalHeight; }
    std::uint32_t Renderer2D::drawCalls() const noexcept { return impl_->drawCalls; }
    std::uint32_t Renderer2D::vertexCount() const noexcept { return impl_->vertexCount; }

    void Renderer2D::requestScreenshot(const std::filesystem::path &pngPath)
    {
        if (impl_->context != nullptr) { impl_->context->requestScreenshot(pngPath); } else
        {
            VSTG_LOG_WARN("screenshot: renderer is not initialized");
        }
    }
} // namespace vstg::gfx
