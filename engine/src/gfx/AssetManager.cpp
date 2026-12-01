#include "vstg/gfx/Renderer.hpp"

#include <string>
#include <unordered_map>

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

#include "RendererInternal.hpp"
#include "vstg/core/Log.hpp"

namespace vstg::gfx
{
    namespace
    {
        bool hasSeparator(std::string_view text)
        {
            return text.find('/') != std::string_view::npos || text.find('\\') != std::string_view::npos;
        }
    } // namespace

    struct AssetManager::Impl
    {
        detail::TextureSink *sink{nullptr};
        std::filesystem::path root{};
        std::unordered_map<std::string, TextureHandle> cache{};
        bool ready{false};

        [[nodiscard]] TextureHandle builtinFor(std::string_view name) const
        {
            if (sink == nullptr) { return kInvalidTexture; }
            if (name == "white") return sink->builtinWhite();
            if (name == "circle") return sink->builtinCircle();
            if (name == "missing") return sink->builtinMissing();
            return kInvalidTexture;
        }
    };

    AssetManager::AssetManager() : impl_(std::make_unique<Impl>()) {}

    AssetManager::~AssetManager() = default;

    bool AssetManager::initializeInternal(detail::TextureSink *sink,
                                          const std::filesystem::path &contentRoot,
                                          std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        if (sink == nullptr)
        {
            if (error != nullptr) { *error = "AssetManager requires an initialized Renderer2D"; }
            return false;
        }
        impl_->sink = sink;
        impl_->ready = true;
        if (!contentRoot.empty()) { impl_->root = contentRoot; }
        impl_->cache.clear();
        impl_->cache.emplace("white", sink->builtinWhite());
        impl_->cache.emplace("circle", sink->builtinCircle());
        impl_->cache.emplace("missing", sink->builtinMissing());
        return true;
    }

    bool AssetManager::initialize(Renderer2D &renderer, const std::filesystem::path &contentRoot,
                                  std::string *error)
    {
        return initializeInternal(renderer.textureSink(), contentRoot, error);
    }

    bool AssetManager::initialize(const std::filesystem::path &contentRoot, std::string *error)
    {
        if (impl_->sink == nullptr)
        {
            if (error != nullptr)
            {
                *error = "AssetManager::initialize must be called by Application or ToolApplication after "
                        "the Vulkan renderer is ready";
            }
            return false;
        }
        return setContentRoot(contentRoot, error);
    }

    void AssetManager::shutdown()
    {
        impl_->cache.clear();
        impl_->sink = nullptr;
        impl_->ready = false;
    }

    bool AssetManager::setContentRoot(const std::filesystem::path &contentRoot, std::string *error)
    {
        if (error != nullptr) { error->clear(); }
        if (impl_->sink == nullptr)
        {
            if (error != nullptr) { *error = "AssetManager is not attached to a renderer"; }
            return false;
        }
        impl_->root = contentRoot;
        impl_->cache.clear();
        impl_->cache.emplace("white", impl_->sink->builtinWhite());
        impl_->cache.emplace("circle", impl_->sink->builtinCircle());
        impl_->cache.emplace("missing", impl_->sink->builtinMissing());
        return true;
    }

    const std::filesystem::path &AssetManager::contentRoot() const noexcept { return impl_->root; }

    bool AssetManager::ready() const noexcept { return impl_->ready; }

    TextureHandle AssetManager::load(std::string_view nameOrPath)
    {
        if (nameOrPath.empty()) { return builtinWhite(); }
        if (impl_->sink == nullptr)
        {
            VSTG_LOG_WARN("assets: cannot load '%s'; renderer is not initialized",
                          std::string(nameOrPath).c_str());
            return kInvalidTexture;
        }
        if (const TextureHandle builtin = impl_->builtinFor(nameOrPath); builtin != kInvalidTexture) { return builtin; }
        const std::string key(nameOrPath);
        if (const auto cached = impl_->cache.find(key); cached != impl_->cache.end()) { return cached->second; }

        if (impl_->root.empty())
        {
            VSTG_LOG_WARN("assets: content root is not set; cannot load '%s'", key.c_str());
            return builtinMissing();
        }
        const std::filesystem::path namePath(key);
        const bool explicitPath = hasSeparator(key) || namePath.has_extension();
        const std::filesystem::path file =
                explicitPath
                    ? (impl_->root / namePath)
                    : (impl_->root / "textures" / (key + ".png"));

        int width = 0;
        int height = 0;
        int channels = 0;
        stbi_set_flip_vertically_on_load(0);
        unsigned char *pixels = stbi_load(file.string().c_str(), &width, &height, &channels, 4);
        if (pixels == nullptr)
        {
            VSTG_LOG_WARN("assets: failed to load texture '%s' (%s)", key.c_str(), file.string().c_str());
            return builtinMissing();
        }
        const TextureHandle handle =
                impl_->sink->uploadRgba(key, reinterpret_cast<const std::uint8_t *>(pixels), width, height);
        stbi_image_free(pixels);
        if (handle == kInvalidTexture) { return builtinMissing(); }
        impl_->cache.emplace(key, handle);
        return handle;
    }

    TextureHandle AssetManager::builtinWhite() const noexcept
    {
        return impl_->sink != nullptr ? impl_->sink->builtinWhite() : kInvalidTexture;
    }

    TextureHandle AssetManager::builtinCircle() const noexcept
    {
        return impl_->sink != nullptr ? impl_->sink->builtinCircle() : kInvalidTexture;
    }

    TextureHandle AssetManager::builtinMissing() const noexcept
    {
        return impl_->sink != nullptr ? impl_->sink->builtinMissing() : kInvalidTexture;
    }

    TextureInfo AssetManager::info(TextureHandle handle) const
    {
        if (impl_->sink == nullptr || handle == kInvalidTexture) { return TextureInfo{}; }
        return impl_->sink->info(handle);
    }

    std::size_t AssetManager::loadedCount() const noexcept { return impl_->cache.size(); }

    void AssetManager::clearCache()
    {
        // Grows only via re-loads; GPU textures stay resident for the renderer's
        // lifetime so existing handles remain valid.
        impl_->cache.clear();
        if (impl_->sink != nullptr)
        {
            impl_->cache.emplace("white", impl_->sink->builtinWhite());
            impl_->cache.emplace("circle", impl_->sink->builtinCircle());
            impl_->cache.emplace("missing", impl_->sink->builtinMissing());
        }
    }
} // namespace vstg::gfx
