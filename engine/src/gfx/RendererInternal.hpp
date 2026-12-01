#pragma once

// Internal interface between the renderer, the asset manager and the ImGui tool
// host. Never installed.

#include <cstdint>
#include <string_view>

#include "VulkanContext.hpp"
#include "vstg/gfx/Renderer.hpp"

namespace vstg::gfx::detail
{
    // GPU texture cache services needed by AssetManager. Implemented by
    // Renderer2D::Impl so both share one Vulkan device and descriptor layout.
    class TextureSink
    {
    public:
        virtual ~TextureSink() = default;

        virtual TextureHandle uploadRgba(std::string_view name, const std::uint8_t *rgba, int width,
                                         int height) = 0;

        virtual TextureHandle builtinWhite() = 0;

        virtual TextureHandle builtinCircle() = 0;

        virtual TextureHandle builtinMissing() = 0;

        virtual TextureInfo info(TextureHandle handle) const = 0;
    };
} // namespace vstg::gfx::detail
