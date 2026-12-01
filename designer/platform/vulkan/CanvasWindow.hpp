// =============================================================================
// CanvasWindow — the ONLY Vulkan rendering surface of the Designer.
//
// Owns the QVulkanInstance surface handshake with the engine renderer:
//   * Qt owns VkInstance + VkSurfaceKHR (QVulkanInstance / surfaceForWindow).
//   * The engine owns VkDevice, swapchain, pipelines and everything drawn.
//   * The window drives a fixed 60 Hz preview clock and presents one frame per
//     QTimer tick. Modules never render directly: they implement PreviewScene
//     and are drawn by this window through CanvasManager.
// =============================================================================

#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWindow>

#include <memory>

#include <vulkan/vulkan.h>

#include "framework/canvas/PreviewScene.hpp"
#include "vstg/gfx/Font.hpp"
#include "vstg/gfx/Renderer.hpp"

class QMouseEvent;
class QVulkanInstance;
class QWheelEvent;
class QWidget;

namespace vstg::designer
{
    class CanvasManager;

    class CanvasWindow final : public QWindow
    {
        Q_OBJECT

    public:
        explicit CanvasWindow(QVulkanInstance *instance, QWidget *parent = nullptr);

        ~CanvasWindow() override;

        void setCanvasManager(CanvasManager *manager) { manager_ = manager; }

        [[nodiscard]] bool vulkanReady() const noexcept { return rendererReady_; }
        [[nodiscard]] QString lastError() const { return lastError_; }
        [[nodiscard]] vstg::gfx::Renderer2D *renderer() noexcept { return &renderer_; }
        [[nodiscard]] vstg::gfx::FontLibrary *fontLibrary() noexcept { return fonts_.get(); }
        [[nodiscard]] vstg::gfx::AssetManager *assetManager() noexcept { return assets_.get(); }
        [[nodiscard]] bool isRenderable() const noexcept { return rendererReady_; }

        // Scene attachment (CanvasManager owns the lifetime of the scene).
        void setScene(PreviewScene *scene, const PreviewServices &services);

        void setPreviewServices(const PreviewServices &services);

        void onProjectReloaded();

        // Playback control used by the canvas toolbar / global shortcuts.
        void setPaused(bool paused);

        [[nodiscard]] bool paused() const noexcept { return paused_; }

        void stepOnce();

        void restartPreview();

        void setSpeed(double multiplier);

        [[nodiscard]] double speed() const noexcept { return speed_; }
        [[nodiscard]] int previewTick() const noexcept { return tick_; }

        void seekToTick(int tick);

        // Captures the next presented frame into a PNG (resolution testing).
        bool captureScreenshot(const QString &path);

        // Content root for texture loading (project Content/ directory).
        void setContentRoot(const QString &contentRoot);

        // Applies canvas display settings (logical resolution, scaling mode, guides).
        void applyDisplaySettings();

        void requestFrame();

        signals:


        void statusChanged(const QString &status);

        void frameStats(double fps, int tick, quint32 drawCalls);

        void initialized(bool ok, const QString &error);

    protected:
        void exposeEvent(QExposeEvent *event) override;

        void resizeEvent(QResizeEvent *event) override;

        void showEvent(QShowEvent *event) override;

        void mousePressEvent(QMouseEvent *event) override;

        void mouseMoveEvent(QMouseEvent *event) override;

        void mouseReleaseEvent(QMouseEvent *event) override;

        void mouseDoubleClickEvent(QMouseEvent *event) override;

        void wheelEvent(QWheelEvent *event) override;

    private:
        bool ensureRenderer();

        void renderFrame();

        void updateSurfaceState();

        void drawOverlays(vstg::gfx::Renderer2D &renderer);

        [[nodiscard]] QSize surfacePixelSize() const;

        // Maps a window position into logical playfield space and forwards a pointer
        // event to the active PreviewScene (direct canvas manipulation).
        void sendPointer(QMouseEvent *event, bool press, bool release, bool doubleClick);

        void updateCanvasCursor();

        QVulkanInstance *instance_{nullptr};
        CanvasManager *manager_{nullptr};
        vstg::gfx::Renderer2D renderer_{};
        std::unique_ptr<vstg::gfx::AssetManager> assets_{};
        std::unique_ptr<vstg::gfx::FontLibrary> fonts_{};
        PreviewScene *scene_{nullptr};
        PreviewServices previewServices_{};
        QTimer frameTimer_{};
        QElapsedTimer clock_{};
        QString contentRoot_{};
        QString lastError_{};
        bool rendererReady_{false};
        bool initAttempted_{false};
        bool paused_{false};
        bool exposeSeen_{false};
        bool pointerDown_{false};
        Qt::MouseButton pointerButton_{Qt::LeftButton};
        double speed_{1.0};
        int tick_{0};
        double accumulator_{0.0};
        double fpsAccumulator_{0.0};
        int fpsFrames_{0};
        double fps_{0.0};
    };
} // namespace vstg::designer
