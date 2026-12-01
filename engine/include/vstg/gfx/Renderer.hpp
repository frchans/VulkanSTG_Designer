#pragma once

// Public 2D rendering facade. Vulkan objects stay behind a pimpl so editor and
// game code can include this header without <vulkan/vulkan.h>.
//
// Ownership model
//   * Standalone game: vstg::Application owns the GLFW window, the VkInstance,
//     the surface and the device. Renderer2D creates them internally.
//   * Qt Designer canvas: Qt owns the VkInstance + VkSurfaceKHR through
//     QVulkanInstance. The Designer passes them as an ExternalVulkanContext and
//     the engine creates (and destroys) only its own device, swapchain and
//     command objects.
//
// The engine never destroys host-owned Vulkan objects.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "vstg/core/Math.hpp"

namespace vstg
{
    class Application;

    namespace gfx
    {
        namespace detail
        {
            // Implementation types shared between the library translation units only.
            // Application/hosts reach them through private friend hooks; the editor
            // contract never names or includes raw Vulkan types.
            class TextureSink;
            class VulkanContext;
        } // namespace detail

        using TextureHandle = std::uint32_t;
        inline constexpr TextureHandle kInvalidTexture = 0;

        struct TextureInfo
        {
            int width{0};
            int height{0};
            std::string name{};
        };

        // -----------------------------------------------------------------------------
        // Host-owned Vulkan context (Qt Designer canvas / custom hosts)
        // -----------------------------------------------------------------------------

        // Opaque pointer aliases. The host fills these with VkInstance / VkSurfaceKHR /
        // PFN_vkGetInstanceProcAddr / PFN_vkGetDeviceProcAddr. Passing function pointers
        // guarantees the renderer uses the same Vulkan dispatcher that created the
        // instance (essential when Qt provides the instance).
        struct ExternalVulkanContext
        {
            void *instance{nullptr}; // VkInstance
            void *surface{nullptr}; // VkSurfaceKHR
            void *getInstanceProcAddr{nullptr}; // PFN_vkGetInstanceProcAddr
            void *getDeviceProcAddr{nullptr}; // PFN_vkGetDeviceProcAddr (optional)
            bool enableValidation{false}; // request validation layers if present
            std::string applicationName{"VulkanSTG Designer"};
        };

        // How the logical playfield is mapped into the swapchain image.
        enum class ContentScaling : std::uint8_t
        {
            Letterbox, // preserve aspect ratio, black bars (default)
            Stretch, // fill the whole swapchain (non-uniform)
            IntegerScale // aspect-preserving, integer scale factor (pixel-perfect)
        };

        // Surface state reported by the host before/after a swapchain-affecting change.
        struct SurfaceState
        {
            int pixelWidth{0};
            int pixelHeight{0};
            bool visible{true};
            float dpiScale{1.0f};
        };

        class Renderer2D;

        // Lazy texture cache rooted at <contentRoot>/textures. The built-in textures
        // "white" and "circle" are available even when no content root is set.
        class AssetManager
        {
        public:
            AssetManager();

            ~AssetManager();

            AssetManager(const AssetManager &) = delete;

            AssetManager &operator=(const AssetManager &) = delete;

            // Binds the asset manager to an initialized renderer and sets the content
            // root. This is the public host entry point used by the Qt Designer canvas
            // and by any other host that owns a Renderer2D (Application keeps its
            // internal fast path).
            bool initialize(Renderer2D &renderer, const std::filesystem::path &contentRoot,
                            std::string *error = nullptr);

            bool initialize(const std::filesystem::path &contentRoot, std::string *error = nullptr);

            void shutdown();

            bool setContentRoot(const std::filesystem::path &contentRoot, std::string *error = nullptr);

            [[nodiscard]] const std::filesystem::path &contentRoot() const noexcept;

            [[nodiscard]] bool ready() const noexcept;

            // Loads a PNG from textures/<name>.png (or a path containing '/' / '\\' or a
            // file extension, which is used relative to content root). Returns the
            // built-in "missing" texture on failure and logs the error. Safe to call
            // from onStart/onUi; the cached texture is uploaded immediately.
            TextureHandle load(std::string_view nameOrPath);

            [[nodiscard]] TextureHandle texture(std::string_view nameOrPath) { return load(nameOrPath); }

            [[nodiscard]] TextureHandle builtinWhite() const noexcept;

            [[nodiscard]] TextureHandle builtinCircle() const noexcept;

            [[nodiscard]] TextureHandle builtinMissing() const noexcept;

            [[nodiscard]] TextureInfo info(TextureHandle handle) const;

            [[nodiscard]] std::size_t loadedCount() const noexcept;

            void clearCache();

        private:
            friend class Renderer2D;
            friend class ::vstg::Application;

            // Host-only hook: attaches the GPU texture cache of the live renderer.
            bool initializeInternal(detail::TextureSink *sink, const std::filesystem::path &contentRoot,
                                    std::string *error);

            struct Impl;
            std::unique_ptr<Impl> impl_;
        };

        class Renderer2D
        {
        public:
            Renderer2D();

            ~Renderer2D();

            Renderer2D(const Renderer2D &) = delete;

            Renderer2D &operator=(const Renderer2D &) = delete;

            // --- Frame lifecycle (owned by Application / host) ---
            void beginFrame(Color clearColor);

            void endFrame();

            // --- Host-owned Vulkan surface (Qt Designer canvas) -----------------------
            // Creates device/swapchain/pipelines on top of a host-provided instance and
            // surface. The renderer never destroys `context.instance` or `context.surface`.
            bool initializeExternal(const ExternalVulkanContext &context, const SurfaceState &surface,
                                    int logicalWidth, int logicalHeight, bool vsync,
                                    std::string *error = nullptr);

            // Destroys every Vulkan object the renderer owns. Host instance/surface stay alive.
            void shutdownExternal();

            [[nodiscard]] bool externalInitialized() const noexcept;

            // Called by the host whenever the native surface size/visibility changes.
            // Returns true when a frame can be rendered. The engine recreates the
            // swapchain lazily on the next beginFrame().
            bool notifySurfaceResize(const SurfaceState &surface);

            void notifySurfaceHidden();

            [[nodiscard]] SurfaceState surfaceState() const noexcept;

            // Logical playfield size. Changing it only updates the projection/letterbox,
            // never the swapchain. Used by the resolution simulation tools.
            void setLogicalSize(int width, int height);

            void setContentScaling(ContentScaling mode);

            [[nodiscard]] ContentScaling contentScaling() const noexcept;

            [[nodiscard]] int logicalWidth() const noexcept;

            [[nodiscard]] int logicalHeight() const noexcept;

            // --- Draw API, logical-pixel coordinates, origin top-left, +Y down ---
            void drawSprite(TextureHandle texture, Rect destination,
                            Rect source = Rect{0.0f, 0.0f, 0.0f, 0.0f},
                            Color tint = Color::White, float rotationRadians = 0.0f,
                            Vec2f origin = Vec2f{0.0f, 0.0f});

            void drawSprite(TextureHandle texture, Vec2f center, Vec2f size,
                            Color tint = Color::White, float rotationRadians = 0.0f);

            void drawRect(Rect rect, Color color);

            void drawRectOutline(Rect rect, float thickness, Color color);

            void drawLine(Vec2f a, Vec2f b, float thickness, Color color);

            void drawCircle(Vec2f center, float radius, Color tint, int segments = 0);

            void drawRing(Vec2f center, float radius, float thickness, Color color, int segments = 48);

            void drawGradient(Rect rect, Color top, Color bottom);

            // Global drawing offset in logical units, applied to every subsequent draw
            // call. Used to place the authored playfield inside a game screen layout
            // (e.g. a Touhou-style sidebar layout with the playfield at x=0 and the HUD
            // panel to the right, or a custom layout with a non-zero playfield origin).
            void setDrawOffset(Vec2f offset);

            [[nodiscard]] Vec2f drawOffset() const noexcept;

            // Presentation transform applied to every subsequent draw call on top of
            // the logical projection and the per-draw offset:
            //     vertex = (position + drawOffset) * contentScale + contentOffset
            // Identity by default, so the game and existing previews are unaffected.
            // A host uses it to present a scene authored at one logical size inside a
            // differently sized simulated frame (e.g. a 1280x720 game frame shown at
            // 1920x1080) without touching any scene coordinate. The transform scales
            // geometry only: measureText() still reports authored sizes, so scenes
            // keep laying out in their own units, and mapWindowToLogical() inverts the
            // transform so hit testing stays in authored coordinates too.
            void setContentTransform(Vec2f scale, Vec2f offset);

            void resetContentTransform();

            [[nodiscard]] Vec2f contentScale() const noexcept;

            [[nodiscard]] Vec2f contentOffset() const noexcept;

            // Embedded 5x7 pixel font. `scale` 2 => ~14 px tall glyphs.
            void drawText(std::string_view text, Vec2f position, float scale, Color color,
                          bool shadow = true);

            [[nodiscard]] Vec2f measureText(std::string_view text, float scale) const;

            [[nodiscard]] static float textLineHeight(float scale) { return 8.0f * scale; }

            [[nodiscard]] std::uint32_t drawCalls() const noexcept;

            [[nodiscard]] std::uint32_t vertexCount() const noexcept;

            // Maps a position in the host window (Qt logical pixel coordinates, with its
            // devicePixelRatio) into logical playfield coordinates using the same
            // letterbox transform the renderer uses for drawing. Returns false when the
            // position is outside the renderable surface.
            [[nodiscard]] bool mapWindowToLogical(float windowX, float windowY, float devicePixelRatio,
                                                  Vec2f *logical) const;

            // Last-good frame capture, for documentation screenshots and CI. Writes PNG
            // on next endFrame when supported.
            void requestScreenshot(const std::filesystem::path &pngPath);

            // --- Runtime texture upload (font atlases, generated previews) ----------
            // RGBA8, top-left origin, tightly packed. Returns kInvalidTexture on failure.
            TextureHandle createTextureFromMemory(std::string_view name, const std::uint8_t *rgba,
                                                  int width, int height);

            bool updateTextureRegion(TextureHandle handle, int x, int y, int width, int height,
                                     const std::uint8_t *rgba);

            [[nodiscard]] bool frameActive() const noexcept;

        private:
            friend class ::vstg::Application;
            friend class AssetManager;

            // Host-only hooks. `nativeWindow` is a GLFWwindow* (opaque here so public
            // headers never include GLFW/Vulkan).
            bool initializeInternal(void *nativeWindow, int logicalWidth, int logicalHeight, bool vsync,
                                    bool validation, std::string *error);

            void shutdownInternal();

            [[nodiscard]] detail::TextureSink *textureSink();

            [[nodiscard]] detail::VulkanContext *vulkanContext();

            struct Impl;
            std::unique_ptr<Impl> impl_;
        };
    } // namespace gfx
} // namespace vstg

namespace vstg
{
    using gfx::AssetManager;
    using gfx::Renderer2D;
    using gfx::TextureHandle;
    using gfx::TextureInfo;
} // namespace vstg
